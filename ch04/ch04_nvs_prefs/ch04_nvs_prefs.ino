#include <Preferences.h>

Preferences prefs;

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Namespace max 15 chars; false = read-write mode
  if (!prefs.begin("node-cfg", false)) {
    Serial.println("Failed to open NVS namespace");
    return;
  }

  uint32_t boots = prefs.getUInt("boot_count", 0) + 1;
  prefs.putUInt("boot_count", boots);

  // Store a default calibration offset only if missing
  if (!prefs.isKey("temp_offset")) {
    prefs.putFloat("temp_offset", -0.45f);
  }
  float offset = prefs.getFloat("temp_offset", 0.0f);

  Serial.printf("Boot count  : %lu\n", (unsigned long)boots);
  Serial.printf("Temp offset : %.2f C\n", offset);

  prefs.end();
}

void loop() {
}
