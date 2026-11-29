// code/ch12/ch12_espnow_mqtt_bridge/ch12_espnow_mqtt_bridge.ino
#include <WiFi.h>
#include <esp_now.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* MQTT_HOST = "192.168.1.10";
const char* MQTT_USER = "bridge01";
const char* MQTT_PASS = "change-me";

typedef struct __attribute__((packed)) {
  uint32_t seq;
  int16_t tempCenti;
  uint16_t batteryMv;
  char node[12];
} SensorPacket;          // same layout as the Chapter 8 sender

struct RxItem {
  SensorPacket pkt;
  int8_t rssi;
};

QueueHandle_t rxQueue;
WiFiClient net;
PubSubClient mqtt(net);
unsigned long lastAttemptMs = 0;

void onReceive(const esp_now_recv_info_t* info, const uint8_t* data,
               int len) {
  if (len != sizeof(SensorPacket)) {
    return;
  }
  RxItem item;
  memcpy(&item.pkt, data, sizeof(SensorPacket));
  item.rssi = info->rx_ctrl->rssi;
  xQueueSend(rxQueue, &item, 0);
}

void forward(const RxItem& item) {
  char node[13] = {};
  memcpy(node, item.pkt.node, sizeof(item.pkt.node));
  JsonDocument doc;
  doc["seq"] = item.pkt.seq;
  doc["temp_c"] = item.pkt.tempCenti / 100.0;
  doc["vbat_mv"] = item.pkt.batteryMv;
  doc["rssi"] = item.rssi;
  doc["via"] = "espnow";
  char buf[128];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  String topic = String("lab/") + node + "/telemetry";
  mqtt.publish(topic.c_str(), (const uint8_t*)buf, n);
  Serial.printf("%s seq %lu -> %s\n", node,
                (unsigned long)item.pkt.seq, topic.c_str());
}

void setup() {
  Serial.begin(115200);
  rxQueue = xQueueCreate(32, sizeof(RxItem));

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
  }
  // Sensors must send on this channel, chosen by the router
  Serial.printf("Bridge %s on channel %d\n", WiFi.macAddress().c_str(),
                (int)WiFi.channel());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }
  esp_now_register_recv_cb(onReceive);
  mqtt.setServer(MQTT_HOST, 1883);
}

void loop() {
  if (!mqtt.connected()) {
    if (millis() - lastAttemptMs > 5000) {
      lastAttemptMs = millis();
      mqtt.connect("espnow-bridge", MQTT_USER, MQTT_PASS,
                   "lab/espnow-bridge/status", 1, true, "offline");
      if (mqtt.connected()) {
        mqtt.publish("lab/espnow-bridge/status", "online", true);
      }
    }
  } else {
    mqtt.loop();
  }

  RxItem item;
  while (xQueueReceive(rxQueue, &item, 0) == pdTRUE) {
    if (mqtt.connected()) {
      forward(item);
    }
  }
  delay(10);
}
