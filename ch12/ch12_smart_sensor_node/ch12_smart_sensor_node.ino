// code/ch12/ch12_smart_sensor_node/ch12_smart_sensor_node.ino
#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <esp_ota_ops.h>
#include <esp_sleep.h>
#include <time.h>

#define FW_VERSION "1.2.0"

// ---- Site settings (move to NVS with the Chapter 5 portal) ----
const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* MQTT_HOST = "192.168.1.10";
const uint16_t MQTT_PORT = 1883;
const char* MQTT_USER = "node01";
const char* MQTT_PASS = "change-me";
const char* MANIFEST_URL = "http://192.168.1.10:8000/manifest.json";
const char* TZ_INFO = "UTC0";

// ---- Behavior ----
const uint32_t SAMPLE_EVERY_S = 300;      // wake every 5 minutes
const uint8_t BATCH = 6;                  // upload every 30 minutes
const uint32_t OTA_CHECK_EVERY_S = 86400; // once a day
const uint32_t AWAKE_BUDGET_MS = 25000;   // hard limit per wake
const int SDA_PIN = 21;
const int SCL_PIN = 22;
const int VBAT_PIN = 35;                  // 1M/1M divider + 100 nF

struct Reading {
  uint32_t epoch;       // 0 until the clock has been set once
  int16_t tempCenti;
  uint16_t rhCenti;
  uint32_t pressPa;
};

RTC_DATA_ATTR uint32_t bootCount = 0;
RTC_DATA_ATTR uint8_t stored = 0;
RTC_DATA_ATTR Reading readings[BATCH];
RTC_DATA_ATTR uint8_t failedUploads = 0;
RTC_DATA_ATTR bool clockSet = false;
RTC_DATA_ATTR uint32_t lastOtaCheck = 0;

Adafruit_BME280 bme;
WiFiClient net;
PubSubClient mqtt(net);
char nodeId[16];
unsigned long wakeMs = 0;

bool verifyRollbackLater() {
  return true;   // confirm the image only after a full good cycle
}

bool budgetLeft() {
  return millis() - wakeMs < AWAKE_BUDGET_MS;
}

void goToSleep() {
  uint32_t awakeS = (millis() - wakeMs) / 1000;
  uint32_t sleepS = SAMPLE_EVERY_S > awakeS ? SAMPLE_EVERY_S - awakeS
                                            : SAMPLE_EVERY_S;
  Serial.printf("Awake %lu ms, sleeping %lu s\n", millis() - wakeMs,
                (unsigned long)sleepS);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)sleepS * 1000000ULL);
  esp_deep_sleep_start();
}

bool readSensor(Reading& r) {
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!bme.begin(0x76, &Wire)) {
    return false;
  }
  // Forced mode: one measurement, then the sensor sleeps (~0.1 uA)
  bme.setSampling(Adafruit_BME280::MODE_FORCED,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::FILTER_OFF);
  if (!bme.takeForcedMeasurement()) {
    return false;
  }
  r.epoch = clockSet ? (uint32_t)time(nullptr) : 0;
  r.tempCenti = (int16_t)lroundf(bme.readTemperature() * 100.0f);
  r.rhCenti = (uint16_t)lroundf(bme.readHumidity() * 100.0f);
  r.pressPa = (uint32_t)lroundf(bme.readPressure());
  return true;
}

void storeReading(const Reading& r) {
  if (stored == BATCH) {   // buffer full after failed uploads
    memmove(&readings[0], &readings[1], sizeof(Reading) * (BATCH - 1));
    stored--;              // drop the oldest reading
  }
  readings[stored++] = r;
}

uint32_t batteryMv() {
  return analogReadMilliVolts(VBAT_PIN) * 2;   // undo the divider
}

const char* resetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_PANIC:     return "panic";
    case ESP_RST_TASK_WDT:  return "task-wdt";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_SW:        return "software";
    default:                return "other";
  }
}

bool connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(nodeId);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - t0 > 10000 || !budgetLeft()) {
      return false;
    }
    delay(50);
  }
  return true;
}

void syncClock() {
  configTzTime(TZ_INFO, "pool.ntp.org", "time.nist.gov");
  struct tm t;
  if (getLocalTime(&t, 5000)) {
    clockSet = true;   // RTC keeps counting through deep sleep
  }
}

bool publishBatch() {
  String base = String("lab/") + nodeId;
  String status = base + "/status";
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(1024);
  if (!mqtt.connect(nodeId, MQTT_USER, MQTT_PASS, status.c_str(), 1,
                    true, "offline")) {
    Serial.printf("MQTT connect failed, state %d\n", mqtt.state());
    return false;
  }
  JsonDocument doc;
  doc["fw"] = FW_VERSION;
  doc["boot"] = bootCount;
  doc["reset"] = resetReasonName();
  doc["vbat_mv"] = batteryMv();
  doc["rssi"] = WiFi.RSSI();
  JsonArray arr = doc["readings"].to<JsonArray>();
  for (uint8_t i = 0; i < stored; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["t"] = readings[i].epoch;
    o["temp_c"] = readings[i].tempCenti / 100.0;
    o["rh"] = readings[i].rhCenti / 100.0;
    o["hpa"] = readings[i].pressPa / 100.0;
  }
  char buf[900];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  bool ok = mqtt.publish((base + "/telemetry").c_str(),
                         (const uint8_t*)buf, n);
  // A sleeping node is not "online": say so before a clean disconnect
  mqtt.publish(status.c_str(), "asleep", true);
  mqtt.loop();
  delay(100);
  mqtt.disconnect();
  return ok;
}

bool isNewer(const char* a, const char* b) {
  int a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0;
  if (sscanf(a, "%d.%d.%d", &a1, &a2, &a3) != 3) {
    return false;
  }
  sscanf(b, "%d.%d.%d", &b1, &b2, &b3);
  if (a1 != b1) return a1 > b1;
  if (a2 != b2) return a2 > b2;
  return a3 > b3;
}

void checkForUpdate() {
  HTTPClient http;
  http.setTimeout(5000);
  if (!http.begin(net, MANIFEST_URL) || http.GET() != HTTP_CODE_OK) {
    http.end();
    return;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  String latest = doc["version"] | "";
  String url = doc["url"] | "";
  if (err || url.isEmpty() || !isNewer(latest.c_str(), FW_VERSION)) {
    return;
  }
  Serial.printf("OTA %s -> %s\n", FW_VERSION, latest.c_str());
  httpUpdate.rebootOnUpdate(true);
  httpUpdate.update(net, url);   // reboots into the new image on success
}

void setup() {
  wakeMs = millis();
  Serial.begin(115200);
  bootCount++;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(nodeId, sizeof(nodeId), "esp32-%02x%02x%02x", mac[3], mac[4],
           mac[5]);

  Reading r;
  if (readSensor(r)) {
    storeReading(r);
    Serial.printf("Boot %lu: %.2f C, %.2f %%RH, %u stored\n",
                  (unsigned long)bootCount, r.tempCenti / 100.0,
                  r.rhCenti / 100.0, stored);
  } else {
    Serial.println("BME280 not found at 0x76");
  }

  bool due = stored >= BATCH || !clockSet;
  // After repeated failures, retry only every fourth wake
  if (due && failedUploads >= 3 && bootCount % 4 != 0) {
    due = false;
  }
  if (!due) {
    goToSleep();
  }

  if (!connectWiFi()) {
    failedUploads++;
    Serial.println("Wi-Fi failed; keeping readings");
    goToSleep();
  }
  if (!clockSet) {
    syncClock();
  }
  if (publishBatch()) {
    stored = 0;
    failedUploads = 0;
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(running, &st) == ESP_OK &&
        st == ESP_OTA_IMG_PENDING_VERIFY) {
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.println("Firmware " FW_VERSION " confirmed");
    }
  } else {
    failedUploads++;
  }

  uint32_t now = clockSet ? (uint32_t)time(nullptr) : 0;
  if (clockSet && budgetLeft() && now - lastOtaCheck >= OTA_CHECK_EVERY_S) {
    lastOtaCheck = now;
    checkForUpdate();
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  goToSleep();
}

void loop() {
  // never reached
}
