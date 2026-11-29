// code/ch05/ch05_softap_setup/ch05_softap_setup.ino
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

const char* AP_SSID = "esp32-setup";
const char* AP_PASS = "change-me-123";   // 8-63 characters
const int   SETUP_PIN = 0;               // BOOT button on DevKit

Preferences prefs;
WebServer server(80);
bool portalActive = false;

const char FORM_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Setup</title></head>
<body style="font-family:sans-serif;max-width:360px;margin:2rem auto">
<h2>Wi-Fi setup</h2>
<form method="POST" action="/save">
<p>Network name (SSID)<br><input name="ssid" maxlength="32" required></p>
<p>Password<br><input name="pass" type="password" maxlength="63"></p>
<p><button type="submit">Save and restart</button></p>
</form></body></html>
)HTML";

bool joinSavedNetwork() {
  prefs.begin("wifi", true);
  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  prefs.end();
  if (ssid.isEmpty()) {
    return false;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  Serial.printf("Joining saved network %s", ssid.c_str());
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  return WiFi.status() == WL_CONNECTED;
}

void handleForm() {
  server.send_P(200, "text/html", FORM_HTML);
}

void handleSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.isEmpty() || ssid.length() > 32 || pass.length() > 63) {
    server.send(400, "text/plain", "Invalid SSID or password length");
    return;
  }
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  server.send(200, "text/plain", "Saved. Restarting...");
  delay(1000);
  ESP.restart();
}

void startPortal() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  server.on("/", HTTP_GET, handleForm);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
  portalActive = true;
  Serial.printf("Setup portal: join '%s', open http://%s/\n",
                AP_SSID, WiFi.softAPIP().toString().c_str());
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(SETUP_PIN, INPUT_PULLUP);

  bool forcePortal = (digitalRead(SETUP_PIN) == LOW);
  if (forcePortal || !joinSavedNetwork()) {
    startPortal();
  } else {
    Serial.printf("Online: %s\n", WiFi.localIP().toString().c_str());
  }
}

void loop() {
  if (portalActive) {
    server.handleClient();
  }
}
