#include <Wire.h>

const int I2C_SDA = 21;  // Use GPIO 8 on many ESP32-S3 boards
const int I2C_SCL = 22;  // Use GPIO 9 on many ESP32-S3 boards

void setup() {
  Serial.begin(115200);
  delay(1000);
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000);  // Start conservatively at 100 kHz
  Serial.println("Scanning I2C bus...");
}

void loop() {
  int found = 0;

  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();

    if (err == 0) {
      Serial.printf("Found device at 0x%02X\n", addr);
      found++;
    } else if (err == 4) {
      Serial.printf("Unknown bus error at 0x%02X\n", addr);
    }
  }

  if (found == 0) {
    Serial.println("No I2C devices found. Check SDA/SCL/3V3.");
  } else {
    Serial.printf("Scan complete: %d device(s) detected.\n\n", found);
  }
  delay(5000);
}
