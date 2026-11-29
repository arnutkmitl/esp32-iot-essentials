// code/ch08/ch08_ble_env_sensor/ch08_ble_env_sensor.ino
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>

// Environmental Sensing service and Temperature characteristic
BLEUUID ENV_SERVICE((uint16_t)0x181A);
BLEUUID TEMP_CHAR((uint16_t)0x2A6E);
// Custom 128-bit UUID for a writable LED switch
const char* LED_CHAR = "6e400101-b5a3-f393-e0a9-e50e24dcca9e";
const int LED_PIN = 26;

BLECharacteristic* tempChar = nullptr;
volatile bool clientConnected = false;
unsigned long lastNotifyMs = 0;

class ServerEvents : public BLEServerCallbacks {
  void onConnect(BLEServer* server) override {
    clientConnected = true;
    Serial.println("Client connected");
  }
  void onDisconnect(BLEServer* server) override {
    clientConnected = false;
    Serial.println("Client disconnected; advertising again");
    BLEDevice::startAdvertising();
  }
};

class LedWrite : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    String v = c->getValue();
    bool on = v.length() > 0 && v[0] != 0 && v[0] != '0';
    digitalWrite(LED_PIN, on ? HIGH : LOW);
    Serial.printf("LED write: %s\n", on ? "on" : "off");
  }
};

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  BLEDevice::init("ESP32-Env");
  BLEServer* server = BLEDevice::createServer();
  server->setCallbacks(new ServerEvents());

  BLEService* env = server->createService(ENV_SERVICE);
  tempChar = env->createCharacteristic(
      TEMP_CHAR, BLECharacteristic::PROPERTY_READ |
                 BLECharacteristic::PROPERTY_NOTIFY);
  tempChar->addDescriptor(new BLE2902());  // CCCD (Bluedroid)

  BLECharacteristic* led = env->createCharacteristic(
      LED_CHAR, BLECharacteristic::PROPERTY_WRITE);
  led->setCallbacks(new LedWrite());
  env->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(ENV_SERVICE);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.println("Advertising as ESP32-Env");
}

void loop() {
  if (millis() - lastNotifyMs < 2000) {
    return;
  }
  lastNotifyMs = millis();
  float tempC = 24.0f + random(-15, 16) / 10.0f;  // replace with BME280
  // 0x2A6E: signed 16-bit, resolution 0.01 degC, little-endian
  int16_t centi = (int16_t)lroundf(tempC * 100.0f);
  uint8_t raw[2] = {(uint8_t)(centi & 0xFF), (uint8_t)(centi >> 8)};
  tempChar->setValue(raw, sizeof(raw));
  if (clientConnected) {
    tempChar->notify();
  }
  Serial.printf("Temperature %.2f C (raw bytes %02X %02X)\n", tempC,
                raw[0], raw[1]);
}
