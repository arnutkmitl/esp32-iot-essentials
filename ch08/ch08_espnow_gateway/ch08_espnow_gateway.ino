// code/ch08/ch08_espnow_gateway/ch08_espnow_gateway.ino
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>

const uint8_t ESPNOW_CHANNEL = 1;

typedef struct __attribute__((packed)) {
  uint32_t seq;
  int16_t tempCenti;
  uint16_t batteryMv;
  char node[12];
} SensorPacket;

struct RxItem {
  SensorPacket pkt;
  uint8_t mac[6];
  int8_t rssi;
};

QueueHandle_t rxQueue;

// Runs in the Wi-Fi task: copy the data and return quickly
void onReceive(const esp_now_recv_info_t* info, const uint8_t* data,
               int len) {
  if (len != sizeof(SensorPacket)) {
    return;   // ignore foreign or truncated frames
  }
  RxItem item;
  memcpy(&item.pkt, data, sizeof(SensorPacket));
  memcpy(item.mac, info->src_addr, 6);
  item.rssi = info->rx_ctrl->rssi;
  xQueueSend(rxQueue, &item, 0);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  rxQueue = xQueueCreate(16, sizeof(RxItem));
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }
  esp_now_register_recv_cb(onReceive);
  Serial.printf("Gateway MAC %s, channel %u\n",
                WiFi.macAddress().c_str(), ESPNOW_CHANNEL);
}

void loop() {
  RxItem item;
  if (xQueueReceive(rxQueue, &item, pdMS_TO_TICKS(100)) != pdTRUE) {
    return;
  }
  char node[13] = {};
  memcpy(node, item.pkt.node, sizeof(item.pkt.node));
  Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X %-10s seq %lu ",
                item.mac[0], item.mac[1], item.mac[2], item.mac[3],
                item.mac[4], item.mac[5], node,
                (unsigned long)item.pkt.seq);
  Serial.printf("%.2f C %u mV RSSI %d dBm\n",
                item.pkt.tempCenti / 100.0f, item.pkt.batteryMv,
                item.rssi);
}
