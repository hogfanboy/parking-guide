// Test 3: buzzer sweep and parking beep patterns. Runs once, button A replays.
#include <Arduino.h>
#include "pins.h"

void beeps(const char* label, int count, int onMs, int offMs) {
  Serial.printf("Pattern: %s\n", label);
  for (int i = 0; i < count; i++) {
    tone(PIN_BUZZER, 2700);
    delay(onMs);
    noTone(PIN_BUZZER);
    delay(offMs);
  }
  delay(700);
}

void run() {
  Serial.println("Sweep 500 to 4500 Hz");
  for (int hz = 500; hz <= 4500; hz += 100) {
    Serial.printf("%d Hz\n", hz);
    tone(PIN_BUZZER, hz);
    delay(120);
  }
  noTone(PIN_BUZZER);
  delay(700);
  beeps("far (slow)", 3, 100, 600);
  beeps("near (medium)", 5, 100, 250);
  beeps("close (fast)", 10, 60, 60);
  beeps("STOP (solid)", 1, 1500, 0);
  Serial.println("Done. Press button A to replay.");
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN1, INPUT_PULLUP);
  Serial.println("Test 3: buzzer");
  run();
}

void loop() {
  if (digitalRead(PIN_BTN1) == LOW) run();
  delay(20);
}
