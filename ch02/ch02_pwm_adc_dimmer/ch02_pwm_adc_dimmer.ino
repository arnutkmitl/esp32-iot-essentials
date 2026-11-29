const int BTN_PIN = 27;
const int LED_PIN = 26;
const int POT_PIN = 34;  // Use GPIO 4 on ESP32-S3

volatile bool autoMode = false;
volatile uint32_t lastIsrMs = 0;

unsigned long lastLogMs = 0;
unsigned long lastFadeMs = 0;
int fadeDuty = 0;
int fadeStep = 5;

void ARDUINO_ISR_ATTR modeIsr() {
  uint32_t now = millis();
  if (now - lastIsrMs > 180) {
    autoMode = !autoMode;
    lastIsrMs = now;
  }
}

uint32_t readAvgMilliVolts(int pin, int samples = 16) {
  uint32_t total = 0;
  for (int i = 0; i < samples; i++) {
    total += analogReadMilliVolts(pin);
  }
  return total / samples;
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BTN_PIN), modeIsr, FALLING);

  ledcAttach(LED_PIN, 5000, 8);
  analogReadResolution(12);
  Serial.println("PWM + ADC1 Dimmer Ready");
}

void loop() {
  noInterrupts();
  bool isAuto = autoMode;
  interrupts();

  uint32_t mv = readAvgMilliVolts(POT_PIN);
  int duty = 0;

  if (!isAuto) {
    // Map 0..3300 mV cleanly onto 8-bit duty cycle 0..255
    duty = map(constrain((long)mv, 0L, 3300L), 0, 3300, 0, 255);
    ledcWrite(LED_PIN, duty);
  } else {
    if (millis() - lastFadeMs >= 20) {
      lastFadeMs = millis();
      fadeDuty += fadeStep;
      if (fadeDuty >= 255 || fadeDuty <= 0) {
        fadeStep = -fadeStep;
        fadeDuty = constrain(fadeDuty, 0, 255);
      }
      ledcWrite(LED_PIN, fadeDuty);
    }
    duty = fadeDuty;
  }

  if (millis() - lastLogMs >= 250) {
    lastLogMs = millis();
    Serial.printf("Mode: %-6s | ADC1: %4lu mV | Duty: %3d/255\n",
                  isAuto ? "AUTO" : "MANUAL",
                  (unsigned long)mv, duty);
  }
}
