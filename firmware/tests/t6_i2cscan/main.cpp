// Test 6: I2C scan, LPN check and ToF sensor identification.
#include <Arduino.h>
#include <Wire.h>
#include "pins.h"

const uint8_t TOF_ADDR = 0x29;

bool ack(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

bool writeReg(uint16_t reg, uint8_t value) {
  Wire.beginTransmission(TOF_ADDR);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

int readReg(uint16_t reg) {
  Wire.beginTransmission(TOF_ADDR);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(TOF_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_TOF_LPN, OUTPUT);
  digitalWrite(PIN_TOF_LPN, HIGH);
  delay(10);
  Wire.begin(PIN_TOF_SDA, PIN_TOF_SCL, 100000);
  Serial.println("Test 6: I2C scan");
}

void loop() {
  digitalWrite(PIN_TOF_LPN, HIGH);
  delay(10);
  Serial.printf("Scanning SDA=GPIO%d SCL=GPIO%d\n", PIN_TOF_SDA, PIN_TOF_SCL);
  int found = 0;
  for (uint8_t a = 0x08; a < 0x78; a++) {
    if (ack(a)) {
      Serial.printf("  device at 0x%02X\n", a);
      found++;
    }
  }
  Serial.printf("  %d device(s)\n", found);

  if (ack(TOF_ADDR)) {
    // VL53L5CX / L7CX / L8CX keep their ID in page 0
    writeReg(0x7FFF, 0x00);
    int id = readReg(0x0000), rev = readReg(0x0001);
    writeReg(0x7FFF, 0x02);
    Serial.printf("  ID 0x%02X revision 0x%02X: ", id, rev);
    if (id == 0xF0 && rev == 0x02) Serial.println("VL53L5CX or VL53L7CX");
    else if (id == 0xF0 && rev == 0x0C) Serial.println("VL53L8CX");
    else Serial.println("not a VL53L5/L7/L8CX");

    digitalWrite(PIN_TOF_LPN, LOW);
    delay(10);
    Serial.printf("  LPN low: sensor %s\n",
                  ack(TOF_ADDR) ? "still answers (check LPN wiring)" : "silent (LPN wiring OK)");
  }
  delay(3000);
}
