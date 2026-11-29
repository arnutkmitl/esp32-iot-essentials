// code/ch05/ch05_wifi_events_ntp/ch05_wifi_events_ntp.ino
#include <WiFi.h>
#include <ESPmDNS.h>
#include <time.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* HOSTNAME  = "esp32-lab";
// POSIX TZ string; Bangkok example: "<+07>-7"
const char* TZ_INFO   = "UTC0";

const unsigned long BACKOFF_MIN_MS = 2000;
const unsigned long BACKOFF_MAX_MS = 60000;

// Written by the Wi-Fi event task, read by loop()
volatile bool wifiOnline = false;
volatile bool needReconnect = false;
volatile bool gotNewIp = false;
volatile uint8_t lastReason = 0;
volatile unsigned long droppedAtMs = 0;

unsigned long backoffMs = BACKOFF_MIN_MS;
unsigned long lastStatusMs = 0;
bool ntpConfigured = false;
bool mdnsStarted = false;

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      wifiOnline = true;
      needReconnect = false;
      gotNewIp = true;
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      wifiOnline = false;
      lastReason = info.wifi_sta_disconnected.reason;
      if (!needReconnect) {
        droppedAtMs = millis();
        needReconnect = true;
      }
      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
      wifiOnline = false;
      break;
    default:
      break;
  }
}

void startWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);     // before WiFi.begin()
  WiFi.setAutoReconnect(false);   // we manage retries ourselves
  WiFi.onEvent(onWiFiEvent);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("Connecting to %s...\n", WIFI_SSID);
}

void handleNetworkServices() {
  if (gotNewIp) {
    gotNewIp = false;
    backoffMs = BACKOFF_MIN_MS;
    Serial.printf("Wi-Fi connected | IP: %s | RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());

    if (!ntpConfigured) {
      configTzTime(TZ_INFO, "pool.ntp.org", "time.nist.gov");
      ntpConfigured = true;
      Serial.println("NTP sync requested.");
    }
    if (!mdnsStarted && MDNS.begin(HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
      mdnsStarted = true;
      Serial.printf("mDNS active: http://%s.local\n", HOSTNAME);
    }
  }

  // Subtraction keeps this correct across the millis() rollover
  if (needReconnect && millis() - droppedAtMs >= backoffMs) {
    uint8_t r = lastReason;
    Serial.printf("Disconnected (reason %u: %s); retry after %lu ms\n",
                  r, WiFi.disconnectReasonName((wifi_err_reason_t)r),
                  backoffMs);
    needReconnect = false;
    backoffMs = min(backoffMs * 2, BACKOFF_MAX_MS);
    WiFi.disconnect(false);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  startWiFi();
}

void loop() {
  handleNetworkServices();

  if (millis() - lastStatusMs >= 5000) {
    lastStatusMs = millis();
    struct tm t;
    if (wifiOnline && getLocalTime(&t, 50)) {
      char buf[28];
      strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
      Serial.printf("[ONLINE ] %s | RSSI %d dBm\n", buf, WiFi.RSSI());
    } else if (wifiOnline) {
      Serial.println("[ONLINE ] Waiting for NTP time sync...");
    } else {
      Serial.printf("[OFFLINE] Local loop running (uptime %lu s)\n",
                    millis() / 1000);
    }
  }
}
