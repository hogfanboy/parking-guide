// Test 7: VL53L8CX ranging, 8x8 zones at 15 Hz, INT pin check.
// Beeps faster as something gets closer than 600 mm; silent otherwise.
#include <Arduino.h>
#include <Wire.h>
#include <vl53l8cx.h>
#include "pins.h"

const uint8_t RATE_HZ = 15;
const int BEEP_RANGE_MM = 600;

VL53L8CX sensor(&Wire, PIN_TOF_LPN);
VL53L8CX_ResultsData results;

volatile uint32_t intCount = 0;
void IRAM_ATTR onInt() { intCount++; }

void halt(const char* step, uint8_t status) {
  while (true) {
    Serial.printf("FAIL: %s returned %u. Press reset to retry.\n", step, status);
    delay(2000);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Test 7: VL53L8CX ranging");
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_TOF_INT, INPUT_PULLUP);
  Wire.begin(PIN_TOF_SDA, PIN_TOF_SCL, 400000);

  uint32_t t = millis();
  sensor.begin();
  uint8_t s = sensor.init();  // uploads the sensor firmware
  if (s) halt("init", s);
  if ((s = sensor.set_resolution(VL53L8CX_RESOLUTION_8X8))) halt("set_resolution", s);
  if ((s = sensor.set_ranging_frequency_hz(RATE_HZ))) halt("set_ranging_frequency_hz", s);
  attachInterrupt(digitalPinToInterrupt(PIN_TOF_INT), onInt, FALLING);
  if ((s = sensor.start_ranging())) halt("start_ranging", s);
  Serial.printf("Sensor started in %lu ms\n", millis() - t);
}

void loop() {
  static uint32_t frames = 0, lastReport = millis(), lastBeep = 0, reports = 0;
  static int nearest = -1, valid = 0;

  uint8_t ready = 0;
  if (sensor.check_data_ready(&ready) == 0 && ready && sensor.get_ranging_data(&results) == 0) {
    frames++;
    nearest = -1;
    valid = 0;
    for (int z = 0; z < 64; z++) {
      uint8_t st = results.target_status[z];
      if (results.nb_target_detected[z] == 0 || (st != 5 && st != 9)) continue;  // 5, 9 = good
      valid++;
      int d = results.distance_mm[z];
      if (nearest < 0 || d < nearest) nearest = d;
    }
  }

  uint32_t now = millis();
  if (nearest >= 0 && nearest < BEEP_RANGE_MM) {
    uint32_t gap = map(nearest, 0, BEEP_RANGE_MM, 80, 600);
    if (now - lastBeep >= gap) {
      lastBeep = now;
      tone(PIN_BUZZER, 2700, 40);
    }
  }

  if (now - lastReport >= 1000) {
    static uint32_t lastInt = 0;
    uint32_t ints = intCount;
    Serial.printf("%lu frames/s, %lu INT/s, nearest %d mm, %d/64 zones valid\n",
                  frames * 1000 / (now - lastReport), (ints - lastInt) * 1000 / (now - lastReport),
                  nearest, valid);
    lastInt = ints;
    frames = 0;
    lastReport = now;
    if (++reports % 5 == 0) {  // distance map in mm, "-" = no good target
      for (int z = 0; z < 64; z++) {
        uint8_t st = results.target_status[z];
        if (results.nb_target_detected[z] && (st == 5 || st == 9)) Serial.printf("%5d", results.distance_mm[z]);
        else Serial.print("    -");
        if (z % 8 == 7) Serial.println();
      }
    }
  }
  delay(2);
}
