#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const int LED_PIN = 26;

// GTS Root R4 PEM from https://pki.goog/repository/
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
REPLACE_WITH_GTS_ROOT_R4_PEM
-----END CERTIFICATE-----
)EOF";

WebServer server(80);
bool ledOn = false;

const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head><meta charset="utf-8"><title>ESP32 Node</title></head>
<body style="font-family:sans-serif;max-width:480px;margin:2rem auto;">
  <h2>ESP32 Local Control</h2>
  <p id="info">Loading...</p>
  <button onclick="toggleLed()">Toggle LED</button>
  <script>
    async function refresh() {
      const r = await fetch('/api/status');
      document.getElementById('info').textContent = await r.text();
    }
    async function toggleLed() {
      await fetch('/api/led?state=toggle', {method: 'POST'});
      refresh();
    }
    refresh();
  </script>
</body>
</html>
)HTML";

String buildStatusJson() {
  JsonDocument doc;
  doc["uptime_s"] = millis() / 1000;
  doc["rssi_dbm"] = WiFi.RSSI();
  doc["free_heap"] = ESP.getFreeHeap();
  doc["led"] = ledOn ? "ON" : "OFF";
  String out;
  serializeJson(doc, out);
  return out;
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  server.send(200, "application/json", buildStatusJson());
}

void handleLed() {
  String st = server.arg("state");
  if (st == "on") {
    ledOn = true;
  } else if (st == "off") {
    ledOn = false;
  } else {
    ledOn = !ledOn;
  }
  digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  server.send(200, "application/json", buildStatusJson());
}

void fetchPublicIp() {
  WiFiClientSecure client;
  if (strstr(ROOT_CA, "REPLACE_WITH") != nullptr) {
    Serial.println("Paste valid Root CA PEM into ROOT_CA first.");
    return;
  }
  client.setCACert(ROOT_CA);

  HTTPClient http;
  http.setTimeout(5000);
  if (http.begin(client, "https://api.ipify.org?format=json")) {
    int code = http.GET();
    Serial.printf("HTTPS GET code: %d\n", code);
    if (code > 0) {
      Serial.println(http.getString());
    } else {
      Serial.printf("Error: %s\n", http.errorToString(code).c_str());
    }
    http.end();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
  }
  Serial.printf("Connected: http://%s\n",
                WiFi.localIP().toString().c_str());
  if (MDNS.begin("esp32-lab")) {
    Serial.println("mDNS ready: http://esp32-lab.local");
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/led", HTTP_POST, handleLed);
  server.begin();
  Serial.println("Type 'ip' in Serial Monitor to test HTTPS GET.");
}

void loop() {
  server.handleClient();
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "ip") {
      fetchPublicIp();
    }
  }
}
