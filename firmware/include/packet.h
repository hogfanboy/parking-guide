// ESP-NOW packet from a ceiling unit to a future display (FSD section 12).
#pragma once
#include <stdint.h>

const uint32_t PG_MAGIC = 0x31444750;  // "PGD1"
const uint8_t PG_CHANNEL = 1;

struct __attribute__((packed)) ParkingPacket {
  uint32_t magic;
  uint32_t seq;
  uint8_t bay;    // 1 or 2
  uint8_t state;  // pg::State
  int16_t toGoCm;
  int16_t offsetCm;
};
