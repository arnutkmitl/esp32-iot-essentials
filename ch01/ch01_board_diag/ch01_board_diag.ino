#include <WiFi.h>

void printChipInfo() {
  Serial.println("=== ESP32 Hardware Summary ===");
  Serial.printf("Chip model    : %s (rev %d)\n",
                ESP.getChipModel(), ESP.getChipRevision());
  Serial.printf("CPU cores     : %d @ %lu MHz\n",
                ESP.getChipCores(),
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash size    : %lu MB\n",
                (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)));
  Serial.printf("Free heap     : %lu KB\n",
                (unsigned long)(ESP.getFreeHeap() / 1024));
  Serial.printf("MAC address   : %s\n",
                WiFi.macAddress().c_str());
}

void scanNetworks() {
  Serial.println("\nScanning 2.4 GHz Wi-Fi networks...");
  // async = false (wait for results), show_hidden = true
  int count = WiFi.scanNetworks(false, true);

  if (count == 0) {
    Serial.println("No networks found.");
  } else {
    Serial.printf("Found %d networks:\n", count);
    for (int i = 0; i < count; ++i) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) {
        ssid = "<hidden>";
      }
      const char* auth = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN)
                             ? "OPEN"
                             : "SECURED";
      Serial.printf("  %2d: %-24s  %4d dBm  Ch %2d  [%s]\n",
                    i + 1, ssid.c_str(), (int)WiFi.RSSI(i),
                    (int)WiFi.channel(i), auth);
    }
  }
  WiFi.scanDelete();
}

void setup() {
  Serial.begin(115200);
  delay(1000);  // Give USB CDC or serial monitor time to attach
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  printChipInfo();
  scanNetworks();
}

void loop() {
  delay(10000);
  scanNetworks();
}
