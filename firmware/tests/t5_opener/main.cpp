// Test 5: garage opener optocoupler input. With nothing connected it should idle HIGH.
#include <Arduino.h>
#include "pins.h"

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_OPENER_IN, INPUT_PULLUP);
  Serial.println("Test 5: opener input (HIGH = optocoupler off, LOW = optocoupler on)");
}

void loop() {
  static int last = -1;
  static uint32_t lastPrint = 0, changes = 0;
  int level = digitalRead(PIN_OPENER_IN);
  if (level != last) {
    if (last != -1) changes++;
    last = level;
    lastPrint = 0;  // print right away
  }
  if (lastPrint == 0 || millis() - lastPrint >= 1000) {
    lastPrint = millis();
    Serial.printf("OPENER_IN (GPIO%d) = %s, changes = %lu\n", PIN_OPENER_IN,
                  level ? "HIGH" : "LOW", changes);
  }
  delay(5);
}
