#pragma once
// Live pin map for the parking guide board (ESP32-C3 Zero).
#define PIN_TOF_INT   0   // VL53 interrupt
#define PIN_TOF_LPN   1   // VL53 reset / low-power
#define PIN_TOF_SCL   2   // I2C clock (sensor module has its own pull-ups)
#define PIN_TOF_SDA   3   // I2C data
#define PIN_BTN1      4   // button A (confirmed on the board)
#define PIN_BTN2      5   // button B
#define PIN_LED_DATA  6   // addressable LED strip data
#define PIN_BUZZER    7   // passive buzzer (via transistor)
#define PIN_OPENER_IN 20  // garage opener optocoupler input
#define PIN_ONBOARD_RGB 10 // ESP32-C3 Zero onboard WS2812 RGB LED
