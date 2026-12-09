// Test 1: hello / power check + onboard RGB blink + buzzer beep.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "pins.h"

Adafruit_NeoPixel rgb(1, PIN_ONBOARD_RGB, NEO_GRB + NEO_KHZ800);

void setup() {
  Serial.begin(115200);
  delay(1500);  // let USB serial enumerate
  Serial.println("Parking guide test 1: hello");
  Serial.printf("Chip: %s rev %d, %d MHz\n", ESP.getChipModel(), ESP.getChipRevision(), ESP.getCpuFreqMHz());
  Serial.printf("Onboard RGB on GPIO%d, buzzer on GPIO%d\n", PIN_ONBOARD_RGB, PIN_BUZZER);
  rgb.begin();
  rgb.setBrightness(40);
  pinMode(PIN_BUZZER, OUTPUT);
}

void loop() {
  static uint32_t n = 0;
  const uint32_t colors[] = {0xFF0000, 0x00FF00, 0x0000FF};
  const char* names[] = {"red", "green", "blue"};
  rgb.setPixelColor(0, colors[n % 3]);
  rgb.show();
  tone(PIN_BUZZER, 2000, 100);  // short beep with each color
  Serial.printf("[%lu s] RGB %s + beep\n", millis() / 1000, names[n % 3]);
  delay(500);
  rgb.setPixelColor(0, 0);
  rgb.show();
  delay(500);
  n++;
}
