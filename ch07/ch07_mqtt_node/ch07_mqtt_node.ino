// code/ch07/ch07_mqtt_node/ch07_mqtt_node.ino
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* MQTT_HOST = "192.168.1.10";   // broker IP or host name
const uint16_t MQTT_PORT = 1883;
const char* MQTT_USER = "node01";
const char* MQTT_PASS = "change-me";
const int LED_PIN = 26;

WiFiClient net;
PubSubClient mqtt(net);

String nodeId;       // esp32-xxxxxx from the MAC address
String topicBase;    // lab/esp32-xxxxxx
uint32_t publishSec = 10;
bool ledOn = false;
unsigned long lastPublishMs = 0;
unsigned long lastAttemptMs = 0;
unsigned long retryWaitMs = 2000;

String topicFor(const char* leaf) {
  return topicBase + "/" + leaf;
}

void publishState() {
  JsonDocument doc;
  doc["led"] = ledOn ? "on" : "off";
  doc["interval_s"] = publishSec;
  char buf[64];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topicFor("state").c_str(), (const uint8_t*)buf, n, true);
}

void onMessage(char* topic, byte* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, len)) {
    Serial.println("Ignored command: not JSON");
    return;
  }
  const char* led = doc["led"] | "";
  if (strcmp(led, "on") == 0) {
    ledOn = true;
  } else if (strcmp(led, "off") == 0) {
    ledOn = false;
  } else if (strcmp(led, "toggle") == 0) {
    ledOn = !ledOn;
  }
  uint32_t sec = doc["interval_s"] | 0;
  if (sec >= 2 && sec <= 3600) {
    publishSec = sec;
  }
  digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  Serial.printf("Command on %s -> led=%s interval=%lu s\n", topic,
                ledOn ? "on" : "off", (unsigned long)publishSec);
  publishState();
}

bool connectMqtt() {
  String status = topicFor("status");
  // Last Will: broker publishes "offline" (retained) if we vanish
  bool ok = mqtt.connect(nodeId.c_str(), MQTT_USER, MQTT_PASS,
                         status.c_str(), 1, true, "offline");
  if (!ok) {
    Serial.printf("MQTT connect failed, state %d\n", mqtt.state());
    return false;
  }
  mqtt.publish(status.c_str(), "online", true);
  mqtt.subscribe(topicFor("cmd").c_str(), 1);
  publishState();
  Serial.printf("MQTT connected as %s\n", nodeId.c_str());
  return true;
}

void publishTelemetry() {
  JsonDocument doc;
  float tempC = 24.0f + random(-15, 16) / 10.0f;  // replace with BME280
  doc["temp_c"] = serialized(String(tempC, 1));
  doc["rssi"] = WiFi.RSSI();
  doc["heap"] = ESP.getFreeHeap();
  char buf[128];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topicFor("telemetry").c_str(), (const uint8_t*)buf, n);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(LED_PIN, OUTPUT);

  WiFi.mode(WIFI_STA);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char id[16];
  snprintf(id, sizeof(id), "esp32-%02x%02x%02x", mac[3], mac[4], mac[5]);
  nodeId = id;
  topicBase = String("lab/") + id;
  WiFi.begin(WIFI_SSID, WIFI_PASS);   // auto-reconnect stays on

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(512);   // default 256 bytes includes the topic
  mqtt.setKeepAlive(30);
  mqtt.setCallback(onMessage);
  Serial.printf("Node %s, topics under %s/\n", id, topicBase.c_str());
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    return;   // Chapter 5 shows a full reconnect manager
  }
  if (!mqtt.connected()) {
    if (millis() - lastAttemptMs >= retryWaitMs) {
      lastAttemptMs = millis();
      if (connectMqtt()) {
        retryWaitMs = 2000;
      } else {
        retryWaitMs = min(retryWaitMs * 2, 60000UL);
      }
    }
    return;
  }
  mqtt.loop();

  if (millis() - lastPublishMs >= publishSec * 1000UL) {
    lastPublishMs = millis();
    publishTelemetry();
  }
}
