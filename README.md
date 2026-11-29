# ESP32 IoT Essentials: companion code

Arduino sketches for the book *ESP32 IoT Essentials: Build Reliable IoT
Systems with Wi-Fi, MQTT, and BLE* by Arnut Ruttanatirakul (SysAdmin
Knowledge Press, 2026).

Each chapter has its own folder, and each sketch sits in a folder of the
same name, as the Arduino IDE expects. Open the `.ino` file with
**File > Open** in the Arduino IDE.

| Folder | Sketch | Book |
|---|---|---|
| `ch01/` | `ch01_board_diag` | Lab 1.1: Board Verification and Wi-Fi Network Scanner |
| `ch02/` | `ch02_debounce`, `ch02_pwm_adc_dimmer` | Chapter 2, Lab 2.1: Interrupt-Driven PWM Dimmer |
| `ch03/` | `ch03_i2c_scanner`, `ch03_bme280_oled` | Chapter 3, Lab 3.1: Desktop Environmental Monitor on OLED |
| `ch04/` | `ch04_nvs_prefs`, `ch04_nvs_littlefs_log` | Chapter 4, Lab 4.1: Persistent Boot Counter and JSON Sensor Log |
| `ch05/` | `ch05_wifi_events_ntp`, `ch05_softap_setup` | Lab 5.1: Self-Healing Wi-Fi Node, setup portal |
| `ch06/` | `ch06_http_tls_webserver` | Lab 6.1: HTTPS API Client and Local Web Telemetry Endpoint |
| `ch07/` | `ch07_mqtt_node` | Lab 7.1: MQTT Telemetry Node with Presence and Remote Control |
| `ch08/` | `ch08_ble_env_sensor`, `ch08_espnow_sender`, `ch08_espnow_gateway` | Chapter 8, Lab 8.1: Two-Board ESP-NOW Sensor Link |
| `ch09/` | `ch09_rtos_timer` | Lab 9.1: 100 Hz Sampling with a Hardware Timer and FreeRTOS Tasks |
| `ch10/` | `ch10_deep_sleep_logger` | Lab 10.1: Deep-Sleep Logger with Timer and Button Wake |
| `ch11/` | `ch11_ota_rollback` | Lab 11.1: Pull Updates with Automatic Rollback |
| `ch12/` | `ch12_smart_sensor_node`, `ch12_espnow_mqtt_bridge` | Lab 12.1: Build, Deploy, and Update the Smart Sensor Node |

## Requirements

- Arduino IDE 2.3 or later
- Arduino-ESP32 core 3.x (board package "esp32" by Espressif Systems).
  The sketches were compiled against 3.3.11 with `--warnings all`. They do
  not compile on core 2.x.
- Board: ESP32-WROOM-32 DevKit (`esp32:esp32:esp32`); the book notes the
  changes for the ESP32-S3 and ESP32-C3.

Libraries (install with **Tools > Manage Libraries**); the versions are
the ones used for compiling:

| Library | Version | Used in |
|---|---|---|
| Adafruit BME280 Library (with Adafruit Unified Sensor, Adafruit BusIO) | 2.3.0 | ch03, ch12 |
| Adafruit SSD1306 (with Adafruit GFX Library) | 2.5.18 | ch03 |
| ArduinoJson | 7.4.3 | ch04 onward |
| PubSubClient by Nick O'Leary | 2.8 | ch07, ch12 |

Everything else (Wi-Fi, BLE, ESP-NOW, Preferences, LittleFS, HTTPClient,
ArduinoOTA) ships with the Arduino-ESP32 core.

## Before you upload

Sketches that join a network hold placeholders near the top:

```cpp
const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
```

Replace them with your own values, and change every `change-me` password
(MQTT, OTA, setup portal). Do not commit your real credentials to a public
fork.

## License

The code is released under the MIT License (see `LICENSE`). You may use it
in your own projects, commercial or not.
