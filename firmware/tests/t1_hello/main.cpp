// Test 1: hello / power check + first pixel blink.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "pins.h"

#define NUM_PIXELS 1  // only the first pixel is lit

Adafruit_NeoPixel strip(NUM_PIXELS, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);

void setup() {
  Serial.begin(115200);
  delay(1500);  // let USB serial enumerate
  Serial.println("Parking guide test 1: hello");
  Serial.printf("Chip: %s rev %d, %d MHz\n", ESP.getChipModel(), ESP.getChipRevision(), ESP.getCpuFreqMHz());
  Serial.printf("LED_DATA on GPIO%d\n", PIN_LED_DATA);
  strip.begin();
  strip.setBrightness(40);
}

void loop() {
  static uint32_t n = 0;
  const uint32_t colors[] = {0xFF0000, 0x00FF00, 0x0000FF};
  const char* names[] = {"red", "green", "blue"};
  strip.setPixelColor(0, colors[n % 3]);
  strip.show();
  Serial.printf("[%lu s] pixel %s\n", millis() / 1000, names[n % 3]);
  delay(500);
  strip.setPixelColor(0, 0);
  strip.show();
  delay(500);
  n++;
}
