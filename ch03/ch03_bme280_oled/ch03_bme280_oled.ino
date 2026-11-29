#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const int I2C_SDA = 21;  // Use GPIO 8 on ESP32-S3
const int I2C_SCL = 22;  // Use GPIO 9 on ESP32-S3
const uint8_t OLED_ADDR = 0x3C;
const uint8_t BME_ADDR = 0x76;  // Change to 0x77 if scanner reports it

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_BME280 bme;

unsigned long lastReadMs = 0;
const unsigned long INTERVAL_MS = 2000;

void drawScreen(float tempC, float hum, float presHpa) {
  float tempF = tempC * 1.8f + 32.0f;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 2);
  display.print("ESP32 ENV MONITOR");
  display.drawFastHLine(0, 14, 128, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 20);
  display.printf("%.1f C", tempC);

  display.setTextSize(1);
  display.setCursor(86, 24);
  display.printf("%.0f F", tempF);

  display.setCursor(0, 42);
  display.printf("Humidity : %.1f %%", hum);
  display.setCursor(0, 54);
  display.printf("Pressure : %.1f hPa", presHpa);

  display.display();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(I2C_SDA, I2C_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("SSD1306 allocation or I2C init failed");
    while (true) {
      delay(100);
    }
  }

  if (!bme.begin(BME_ADDR, &Wire)) {
    Serial.println("BME280 not found. Check address 0x76/0x77.");
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 20);
    display.println("BME280 NOT FOUND");
    display.display();
    while (true) {
      delay(100);
    }
  }

  // Forced mode prevents self-heating between 2-second readings
  bme.setSampling(Adafruit_BME280::MODE_FORCED,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::FILTER_OFF);

  Serial.println("BME280 + OLED Monitor Ready");
}

void loop() {
  if (millis() - lastReadMs >= INTERVAL_MS) {
    lastReadMs = millis();

    bme.takeForcedMeasurement();
    float tempC = bme.readTemperature();
    float hum = bme.readHumidity();
    float presHpa = bme.readPressure() / 100.0F;

    if (isnan(tempC) || isnan(hum) || isnan(presHpa)) {
      Serial.println("Sensor read error (NaN)");
      return;
    }

    Serial.printf("Temp: %.2f C | Hum: %.2f %% | Pres: %.2f hPa\n",
                  tempC, hum, presHpa);
    drawScreen(tempC, hum, presHpa);
  }
}
