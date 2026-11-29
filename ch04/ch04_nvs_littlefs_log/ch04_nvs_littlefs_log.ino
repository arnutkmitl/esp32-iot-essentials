// code/ch04/ch04_nvs_littlefs_log/ch04_nvs_littlefs_log.ino
#include <FS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>

const char* CFG_PATH = "/config.json";
const char* LOG_PATH = "/sensor.jsonl";
const char* LOG_PREV = "/sensor.prev.jsonl";
const size_t MAX_LOG_BYTES = 16384;

Preferences prefs;
String nodeId = "esp32-node-01";
int sampleSec = 10;
uint32_t bootCount = 0;
unsigned long lastSampleMs = 0;

bool saveConfigAtomic(const String& id, int sec) {
  JsonDocument doc;
  doc["node_id"] = id;
  doc["sample_sec"] = sec;

  String out;
  serializeJson(doc, out);

  String tmp = String(CFG_PATH) + ".tmp";
  File f = LittleFS.open(tmp, FILE_WRITE);
  if (!f) {
    return false;
  }
  size_t n = f.print(out);
  f.close();
  if (n != out.length()) {
    LittleFS.remove(tmp);
    return false;
  }
  LittleFS.remove(CFG_PATH);
  return LittleFS.rename(tmp, CFG_PATH);
}

void loadOrInitConfig() {
  if (!LittleFS.exists(CFG_PATH)) {
    Serial.println("No config found; creating default.");
    saveConfigAtomic(nodeId, sampleSec);
    return;
  }
  File f = LittleFS.open(CFG_PATH, FILE_READ);
  if (!f) {
    return;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    Serial.printf("Config corrupt (%s); resetting.\n", err.c_str());
    saveConfigAtomic(nodeId, sampleSec);
    return;
  }
  nodeId = doc["node_id"] | "esp32-node-01";
  sampleSec = doc["sample_sec"] | 10;
}

void appendLogLine(float tempC) {
  if (LittleFS.exists(LOG_PATH)) {
    File check = LittleFS.open(LOG_PATH, FILE_READ);
    size_t sz = check ? check.size() : 0;
    if (check) {
      check.close();
    }
    if (sz >= MAX_LOG_BYTES) {
      LittleFS.remove(LOG_PREV);
      LittleFS.rename(LOG_PATH, LOG_PREV);
      Serial.println("Rotated sensor log.");
    }
  }

  JsonDocument rec;
  rec["boot"] = bootCount;
  rec["ms"] = millis();
  rec["temp_c"] = serialized(String(tempC, 2));

  File f = LittleFS.open(LOG_PATH, FILE_APPEND);
  if (f) {
    serializeJson(rec, f);
    f.println();
    f.close();
  }
}

void dumpLog() {
  Serial.println("--- Stored JSONL Records ---");
  File f = LittleFS.open(LOG_PATH, FILE_READ);
  if (!f) {
    Serial.println("(empty)");
    return;
  }
  while (f.available()) {
    Serial.write(f.read());
  }
  f.close();
  Serial.printf("Flash used: %u / %u bytes\n",
                (unsigned)LittleFS.usedBytes(),
                (unsigned)LittleFS.totalBytes());
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  prefs.begin("storage-lab", false);
  bootCount = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", bootCount);
  prefs.end();

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed!");
    return;
  }
  loadOrInitConfig();
  Serial.printf("Boot #%lu | Node: %s | Sample: %d s\n",
                (unsigned long)bootCount, nodeId.c_str(), sampleSec);
  Serial.println("Commands: 'dump', 'clear', or 'interval <sec>'");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "dump") {
      dumpLog();
    } else if (cmd == "clear") {
      LittleFS.remove(LOG_PATH);
      LittleFS.remove(LOG_PREV);
      Serial.println("Logs cleared.");
    } else if (cmd.startsWith("interval ")) {
      int sec = cmd.substring(9).toInt();
      if (sec >= 2 && sec <= 3600) {
        sampleSec = sec;
        saveConfigAtomic(nodeId, sampleSec);
        Serial.printf("Updated sample_sec to %d\n", sampleSec);
      }
    }
  }

  if (millis() - lastSampleMs >= (unsigned long)sampleSec * 1000UL) {
    lastSampleMs = millis();
    float simTemp = 24.5f + (random(-20, 21) / 10.0f);
    appendLogLine(simTemp);
    Serial.printf("Logged sample: %.2f C\n", simTemp);
  }
}
