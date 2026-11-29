// code/ch11/ch11_ota_rollback/ch11_ota_rollback.ino
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <esp_ota_ops.h>

#define FW_VERSION "1.0.0"
#define SIMULATE_BAD_BUILD 0   // set to 1 to test rollback

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* HOSTNAME = "esp32-lab";
const char* OTA_PASSWORD = "change-me-ota";
// http:// for a LAN test server, https:// with ROOT_CA in production
const char* MANIFEST_URL = "http://192.168.1.10:8000/manifest.json";
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
REPLACE_WITH_ROOT_CA_OF_YOUR_UPDATE_SERVER
-----END CERTIFICATE-----
)EOF";

const unsigned long CHECK_EVERY_MS = 6UL * 60UL * 60UL * 1000UL;
const unsigned long HEALTHY_AFTER_MS = 60000;   // 1 min of good health

bool pendingVerify = false;
unsigned long lastCheckMs = 0;
bool firstCheckDone = false;

// Stop the core from marking a new image valid before setup() runs
bool verifyRollbackLater() {
  return true;
}

const char* resetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "crash (panic)";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    default:                return "other";
  }
}

// true if version a (x.y.z) is newer than version b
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
  bool tls = strncmp(MANIFEST_URL, "https://", 8) == 0;
  WiFiClientSecure secure;
  WiFiClient plain;
  if (tls) {
    secure.setCACert(ROOT_CA);
  }
  NetworkClient& net = tls ? (NetworkClient&)secure
                           : (NetworkClient&)plain;

  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(net, MANIFEST_URL)) {
    return;
  }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("Manifest request failed: %d\n", code);
    http.end();
    return;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  String latest = doc["version"] | "";
  String url = doc["url"] | "";
  if (err || url.isEmpty() || !isNewer(latest.c_str(), FW_VERSION)) {
    Serial.printf("No update (running %s, latest %s)\n", FW_VERSION,
                  latest.c_str());
    return;
  }

  Serial.printf("Updating %s -> %s\n", FW_VERSION, latest.c_str());
  httpUpdate.rebootOnUpdate(true);
  t_httpUpdate_return r = httpUpdate.update(net, url);
  if (r == HTTP_UPDATE_FAILED) {
    Serial.printf("Update failed (%d): %s\n", httpUpdate.getLastError(),
                  httpUpdate.getLastErrorString().c_str());
  }
}

void confirmIfHealthy() {
  if (!pendingVerify || millis() < HEALTHY_AFTER_MS) {
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    esp_ota_mark_app_valid_cancel_rollback();
    pendingVerify = false;
    Serial.println("New firmware confirmed; rollback cancelled");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    pendingVerify = true;
  }
  Serial.printf("Firmware %s on %s%s, last reset: %s\n", FW_VERSION,
                running->label, pendingVerify ? " (pending verify)" : "",
                resetReasonName());

  enableLoopWDT();   // a hung loop() resets, and a reset rolls back

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    Serial.println("ArduinoOTA: receiving new firmware");
  });
  ArduinoOTA.onError([](ota_error_t e) {
    Serial.printf("ArduinoOTA error %u\n", e);
  });
}

void loop() {
  static bool otaStarted = false;
  if (WiFi.status() == WL_CONNECTED && !otaStarted) {
    ArduinoOTA.begin();   // needs an IP address first
    otaStarted = true;
    Serial.printf("Online at %s\n", WiFi.localIP().toString().c_str());
  }
  if (otaStarted) {
    ArduinoOTA.handle();
  }
  confirmIfHealthy();

#if SIMULATE_BAD_BUILD
  if (millis() > 20000) {
    Serial.println("Bad build: crashing on purpose");
    abort();
  }
#endif

  bool due = !firstCheckDone ? millis() > 30000
                             : millis() - lastCheckMs >= CHECK_EVERY_MS;
  if (WiFi.status() == WL_CONNECTED && due) {
    firstCheckDone = true;
    lastCheckMs = millis();
    checkForUpdate();
  }
  delay(10);
}
