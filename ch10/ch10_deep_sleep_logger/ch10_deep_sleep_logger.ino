// code/ch10/ch10_deep_sleep_logger/ch10_deep_sleep_logger.ino
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";

const uint32_t SLEEP_SECONDS = 60;
const gpio_num_t WAKE_BUTTON = GPIO_NUM_33;   // RTC GPIO, button to GND
const int SENSOR_PIN = 34;                    // ADC1 input
const uint8_t BATCH_SIZE = 10;

struct Reading {
  uint32_t boot;
  uint16_t raw;
};

// RTC slow memory survives deep sleep (not power loss or reset)
RTC_DATA_ATTR uint32_t bootCount = 0;
RTC_DATA_ATTR uint8_t stored = 0;
RTC_DATA_ATTR Reading buffer[BATCH_SIZE];

const char* wakeCauseName(esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_TIMER:     return "timer";
    case ESP_SLEEP_WAKEUP_EXT0:      return "button (ext0)";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "power-on or reset";
    default:                         return "other";
  }
}

void uploadBatch() {
  // Stand-in for MQTT (Chapter 7): measure the cost of joining Wi-Fi
  unsigned long t0 = millis();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
    delay(50);
  }
  bool up = (WiFi.status() == WL_CONNECTED);
  Serial.printf("Wi-Fi %s after %lu ms; %u readings to send\n",
                up ? "up" : "FAILED", millis() - t0, stored);
  for (uint8_t i = 0; i < stored; i++) {
    Serial.printf("  boot %lu raw %u\n", (unsigned long)buffer[i].boot,
                  buffer[i].raw);
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  if (up) {
    stored = 0;   // keep the data if the upload failed
  }
}

void setup() {
  Serial.begin(115200);
  bootCount++;
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  Serial.printf("\nBoot %lu, woke by %s\n", (unsigned long)bootCount,
                wakeCauseName(cause));

  if (stored < BATCH_SIZE) {
    buffer[stored].boot = bootCount;
    buffer[stored].raw = analogRead(SENSOR_PIN);
    stored++;
  }
  Serial.printf("Stored %u of %u readings\n", stored, BATCH_SIZE);

  if (stored >= BATCH_SIZE || cause == ESP_SLEEP_WAKEUP_EXT0) {
    uploadBatch();
  }

  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_SECONDS * 1000000ULL);
  rtc_gpio_pullup_en(WAKE_BUTTON);     // keep the input high in sleep
  rtc_gpio_pulldown_dis(WAKE_BUTTON);
  esp_sleep_enable_ext0_wakeup(WAKE_BUTTON, 0);   // wake on LOW

  Serial.printf("Awake %lu ms; sleeping %lu s\n", millis(),
                (unsigned long)SLEEP_SECONDS);
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {
  // never reached: deep sleep restarts the chip from setup()
}
