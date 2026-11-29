const int BTN_PIN = 27;  // Wired between GPIO 27 and GND
const int LED_PIN = 26;  // Wired via 220-ohm resistor to GND

bool ledState = false;
int lastReading = HIGH;
int stableState = HIGH;
unsigned long lastBounceMs = 0;
const unsigned long DEBOUNCE_MS = 30;

void setup() {
  Serial.begin(115200);
  pinMode(BTN_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
}

void loop() {
  int reading = digitalRead(BTN_PIN);

  if (reading != lastReading) {
    lastBounceMs = millis();
  }

  if ((millis() - lastBounceMs) > DEBOUNCE_MS) {
    if (reading != stableState) {
      stableState = reading;
      if (stableState == LOW) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        Serial.printf("Button pressed -> LED %s\n",
                      ledState ? "ON" : "OFF");
      }
    }
  }

  lastReading = reading;
}
