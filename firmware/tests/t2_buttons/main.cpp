// Test 2: buttons A/B press, release and long press.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "pins.h"

const uint32_t DEBOUNCE_MS = 20;
const uint32_t LONG_MS = 800;

struct Button {
  const char* name;
  uint8_t pin;
  uint16_t hz;
  bool down, raw, longSent;
  uint32_t changedAt, pressedAt, presses;
};

Button buttons[] = {{"A", PIN_BTN1, 2000}, {"B", PIN_BTN2, 3000}};
Adafruit_NeoPixel rgb(1, PIN_ONBOARD_RGB, NEO_GRB + NEO_KHZ800);

void show(uint32_t color) {
  rgb.setPixelColor(0, color);
  rgb.show();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  rgb.begin();
  rgb.setBrightness(40);
  show(0);
  pinMode(PIN_BUZZER, OUTPUT);
  for (Button& b : buttons) pinMode(b.pin, INPUT_PULLUP);
  Serial.println("Test 2: buttons. Press and release A and B; hold one for a long press.");
}

void loop() {
  uint32_t now = millis();
  for (Button& b : buttons) {
    bool raw = digitalRead(b.pin) == LOW;  // pressed = LOW
    if (raw != b.raw) {
      b.raw = raw;
      b.changedAt = now;
    }
    if (raw != b.down && now - b.changedAt >= DEBOUNCE_MS) {
      b.down = raw;
      if (raw) {
        b.pressedAt = now;
        b.longSent = false;
        b.presses++;
        Serial.printf("Button %s (GPIO%d) PRESS\n", b.name, b.pin);
        tone(PIN_BUZZER, b.hz, 60);
        show(b.pin == PIN_BTN1 ? 0x00FF00 : 0x0000FF);
      } else {
        Serial.printf("Button %s RELEASE after %lu ms\n", b.name, now - b.pressedAt);
        show(0);
      }
    }
    if (b.down && !b.longSent && now - b.pressedAt >= LONG_MS) {
      b.longSent = true;
      Serial.printf("Button %s LONG PRESS\n", b.name);
      tone(PIN_BUZZER, 1000, 300);
      show(0xFF0000);
    }
  }

  static uint32_t last = 0;
  if (now - last >= 5000) {
    last = now;
    Serial.printf("idle levels A=%d B=%d, presses A=%lu B=%lu\n", digitalRead(PIN_BTN1),
                  digitalRead(PIN_BTN2), buttons[0].presses, buttons[1].presses);
  }
}
