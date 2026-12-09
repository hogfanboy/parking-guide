// Minimal Bluetooth link for the phone test page (docs/index.html).
//   DATA notify: a Telemetry struct, 5 times a second
//   LOG  notify: text lines (events)
//   CMD  write:  one command letter per byte (same letters as the serial keys)
// No pairing yet: anyone in Bluetooth range can connect.
#pragma once
#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <stdarg.h>

#define PG_SERVICE_UUID "7b1d0001-5f0a-4c2e-9d3a-2f6b8c4e9a10"
#define PG_DATA_UUID    "7b1d0002-5f0a-4c2e-9d3a-2f6b8c4e9a10"
#define PG_LOG_UUID     "7b1d0003-5f0a-4c2e-9d3a-2f6b8c4e9a10"
#define PG_CMD_UUID     "7b1d0004-5f0a-4c2e-9d3a-2f6b8c4e9a10"

struct __attribute__((packed)) Telemetry {
  uint8_t version, state, flags, beam;
  int16_t toGoMm;
  int16_t edgeCm, stopCm;  // front edge and taught stop, toward the door from straight below
  uint8_t cols, countdown;
  int16_t mm[64];  // row 0 = door side, -1 = no reading
  int8_t tilt;     // degrees toward the door
};

BLECharacteristic *bleData = nullptr, *bleLog = nullptr;
volatile bool bleConnected = false;
volatile char bleQueue[8];
volatile uint8_t bleHead = 0, bleTail = 0;

class PgServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { bleConnected = true; }
  void onDisconnect(BLEServer*) override {
    bleConnected = false;
    BLEDevice::startAdvertising();
  }
};

class PgCommandCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    String v = c->getValue();
    for (size_t i = 0; i < v.length(); i++) {
      uint8_t next = (bleHead + 1) % 8;
      if (next == bleTail) break;  // queue full
      bleQueue[bleHead] = v[i];
      bleHead = next;
    }
  }
};

// Next command from the phone, or 0. Called from loop().
char bleCommand() {
  if (bleTail == bleHead) return 0;
  char c = bleQueue[bleTail];
  bleTail = (bleTail + 1) % 8;
  return c;
}

void bleStart(const char* name) {
  BLEDevice::init(name);
  BLEDevice::setMTU(517);
  BLEServer* server = BLEDevice::createServer();
  server->setCallbacks(new PgServerCallbacks());
  BLEService* service = server->createService(PG_SERVICE_UUID);
  bleData = service->createCharacteristic(PG_DATA_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  bleData->addDescriptor(new BLE2902());
  bleLog = service->createCharacteristic(PG_LOG_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  bleLog->addDescriptor(new BLE2902());
  BLECharacteristic* cmd =
      service->createCharacteristic(PG_CMD_UUID, BLECharacteristic::PROPERTY_WRITE);
  cmd->setCallbacks(new PgCommandCallbacks());
  service->start();
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(PG_SERVICE_UUID);
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();
}

// Print a line on USB serial and send it to the phone.
void say(const char* format, ...) {
  char line[180];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  Serial.println(line);
  if (bleConnected && bleLog) {
    bleLog->setValue((const uint8_t*)line, strlen(line));
    bleLog->notify();
  }
}

void bleSend(const Telemetry& t) {
  if (!bleConnected || !bleData) return;
  bleData->setValue((const uint8_t*)&t, sizeof(t));
  bleData->notify();
}
