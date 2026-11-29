// code/ch09/ch09_rtos_timer/ch09_rtos_timer.ino
#include <Arduino.h>
#include <atomic>

const int ADC_PIN = 34;      // ADC1 pin, safe with Wi-Fi on
const int LED_PIN = 26;
const uint32_t SAMPLE_HZ = 100;

struct Sample {
  uint32_t tUs;
  uint16_t raw;
};

hw_timer_t* sampleTimer = nullptr;
TaskHandle_t samplerHandle = nullptr;
TaskHandle_t reporterHandle = nullptr;
TaskHandle_t blinkHandle = nullptr;
QueueHandle_t sampleQueue = nullptr;
SemaphoreHandle_t serialLock = nullptr;
std::atomic<uint32_t> dropped{0};   // shared by two tasks

// Timer ISR: no ADC reads, no Serial, just wake the sampler task
void ARDUINO_ISR_ATTR onSampleTimer() {
  BaseType_t woke = pdFALSE;
  vTaskNotifyGiveFromISR(samplerHandle, &woke);
  portYIELD_FROM_ISR(woke);
}

void samplerTask(void* arg) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    Sample s = {(uint32_t)micros(), (uint16_t)analogRead(ADC_PIN)};
    if (xQueueSend(sampleQueue, &s, 0) != pdTRUE) {
      dropped.fetch_add(1);   // reporter fell behind; never block
    }
  }
}

void reporterTask(void* arg) {
  uint32_t sum = 0;
  uint32_t count = 0;
  uint32_t firstUs = 0;
  Sample s;
  for (;;) {
    if (xQueueReceive(sampleQueue, &s, portMAX_DELAY) != pdTRUE) {
      continue;
    }
    if (count == 0) {
      firstUs = s.tUs;
    }
    sum += s.raw;
    count++;
    if (count == SAMPLE_HZ) {          // one second of samples
      uint32_t spanUs = s.tUs - firstUs;
      xSemaphoreTake(serialLock, portMAX_DELAY);
      Serial.printf("avg %4lu | span %lu us | dropped %lu\n",
                    (unsigned long)(sum / count),
                    (unsigned long)spanUs, (unsigned long)dropped.load());
      xSemaphoreGive(serialLock);
      sum = 0;
      count = 0;
    }
  }
}

void blinkTask(void* arg) {
  bool on = false;
  for (;;) {
    on = !on;
    digitalWrite(LED_PIN, on ? HIGH : LOW);
    vTaskDelay(pdMS_TO_TICKS(500));    // yields; never busy-wait
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(LED_PIN, OUTPUT);
  analogReadResolution(12);

  sampleQueue = xQueueCreate(32, sizeof(Sample));
  serialLock = xSemaphoreCreateMutex();

  // Stack sizes are in bytes on ESP32 (not words)
  xTaskCreatePinnedToCore(samplerTask, "sampler", 3072, nullptr, 5,
                          &samplerHandle, ARDUINO_RUNNING_CORE);
  xTaskCreatePinnedToCore(reporterTask, "reporter", 4096, nullptr, 2,
                          &reporterHandle, ARDUINO_RUNNING_CORE);
  xTaskCreate(blinkTask, "blink", 2048, nullptr, 1, &blinkHandle);

  // Arduino-ESP32 v3 timer API: 1 MHz tick, alarm every 10,000 us
  sampleTimer = timerBegin(1000000);
  timerAttachInterrupt(sampleTimer, &onSampleTimer);
  timerAlarm(sampleTimer, 1000000 / SAMPLE_HZ, true, 0);
  Serial.println("Sampling ADC at 100 Hz from a hardware timer");
}

void loop() {
  static unsigned long lastMs = 0;
  if (millis() - lastMs >= 10000) {
    lastMs = millis();
    xSemaphoreTake(serialLock, portMAX_DELAY);
    Serial.printf("stack free (bytes): sampler %u reporter %u ",
                  uxTaskGetStackHighWaterMark(samplerHandle),
                  uxTaskGetStackHighWaterMark(reporterHandle));
    Serial.printf("blink %u loop %u\n",
                  uxTaskGetStackHighWaterMark(blinkHandle),
                  uxTaskGetStackHighWaterMark(nullptr));
    xSemaphoreGive(serialLock);
  }
  vTaskDelay(pdMS_TO_TICKS(100));
}
