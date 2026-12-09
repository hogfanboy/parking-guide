// Test 4: onboard RGB colors and brightness ramp.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "pins.h"

Adafruit_NeoPixel rgb(1, PIN_ONBOARD_RGB, NEO_GRB + NEO_KHZ800);

struct Color {
  const char* name;
  uint8_t r, g, b;
};

const Color colors[] = {{"red", 255, 0, 0},      {"yellow", 255, 160, 0}, {"green", 0, 255, 0},
                        {"cyan", 0, 255, 255},   {"blue", 0, 0, 255},     {"magenta", 255, 0, 255},
                        {"white", 255, 255, 255}};

void setup() {
  Serial.begin(115200);
  delay(1500);
  rgb.begin();
  Serial.println("Test 4: onboard RGB");
}

void loop() {
  for (const Color& c : colors) {
    Serial.printf("%s: ramp up and down\n", c.name);
    for (int i = -80; i <= 80; i += 2) {
      int level = 80 - abs(i);  // 0..80 of 255
      rgb.setPixelColor(0, c.r * level / 255, c.g * level / 255, c.b * level / 255);
      rgb.show();
      delay(20);
    }
    delay(200);
  }
}
