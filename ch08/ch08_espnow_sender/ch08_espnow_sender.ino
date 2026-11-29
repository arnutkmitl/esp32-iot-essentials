// code/ch08/ch08_espnow_sender/ch08_espnow_sender.ino
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>

// Paste the MAC address the gateway prints at boot
uint8_t GATEWAY_MAC[6] = {0x24, 0x6F, 0x28, 0x00, 0x00, 0x00};
const uint8_t ESPNOW_CHANNEL = 1;   // must match the gateway

typedef struct __attribute__((packed)) {
  uint32_t seq;
  int16_t tempCenti;     // degC x 100
  uint16_t batteryMv;
  char node[12];
} SensorPacket;          // 20 bytes, well under the 250-byte limit

SensorPacket pkt = {};
volatile bool lastSendOk = false;

// Arduino-ESP32 3.3 (ESP-IDF 5.5) send callback signature
void onSent(const esp_now_send_info_t* info,
            esp_now_send_status_t status) {
  lastSendOk = (status == ESP_NOW_SEND_SUCCESS);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }
  esp_now_register_send_cb(onSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, GATEWAY_MAC, 6);
  peer.channel = ESPNOW_CHANNEL;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Adding gateway peer failed");
    return;
  }
  strncpy(pkt.node, "garden-01", sizeof(pkt.node) - 1);
  Serial.printf("Sender %s on channel %u\n",
                WiFi.macAddress().c_str(), ESPNOW_CHANNEL);
}

void loop() {
  pkt.seq++;
  pkt.tempCenti = 2400 + random(-150, 151);
  pkt.batteryMv = 3700 + random(-50, 51);
  lastSendOk = false;
  esp_err_t err = esp_now_send(GATEWAY_MAC, (uint8_t*)&pkt,
                               sizeof(pkt));
  delay(50);   // give the MAC layer time to report the ACK
  Serial.printf("seq %lu: %s, delivery %s\n", (unsigned long)pkt.seq,
                esp_err_to_name(err), lastSendOk ? "ACK" : "no ACK");
  delay(2000);
}
