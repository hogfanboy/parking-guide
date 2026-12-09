// Test 8: ESP-NOW. Flash the same sketch on two boards: each broadcasts 10 packets a
// second and counts what it hears. One board alone only proves that it transmits.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "packet.h"

const uint8_t EVERYONE[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
volatile uint32_t sentOk = 0, sentFail = 0, received = 0, lost = 0, lastSeq = 0;
volatile int lastRssi = 0;

void onSent(const wifi_tx_info_t*, esp_now_send_status_t status) {
  if (status == ESP_NOW_SEND_SUCCESS) sentOk++;
  else sentFail++;
}

void onReceived(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  ParkingPacket p;
  if (len != sizeof(p)) return;
  memcpy(&p, data, sizeof(p));
  if (p.magic != PG_MAGIC) return;
  if (received && p.seq > lastSeq + 1) lost += p.seq - lastSeq - 1;
  lastSeq = p.seq;
  lastRssi = info->rx_ctrl->rssi;
  received++;
}

void fail(const char* what) {
  while (true) {
    Serial.printf("FAIL: %s\n", what);
    delay(2000);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Test 8: ESP-NOW");
  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(PG_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) fail("esp_now_init");
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceived);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, EVERYONE, 6);
  peer.channel = PG_CHANNEL;
  if (esp_now_add_peer(&peer) != ESP_OK) fail("esp_now_add_peer");
  Serial.printf("This board %s, channel %d\n", WiFi.macAddress().c_str(), PG_CHANNEL);
}

void loop() {
  static uint32_t seq = 0;
  ParkingPacket p = {PG_MAGIC, ++seq, 1, 0, 0, 0};
  esp_now_send(EVERYONE, (const uint8_t*)&p, sizeof(p));
  delay(100);
  if (seq % 20 == 0)
    Serial.printf("sent ok %lu fail %lu | received %lu, lost %lu, signal %d dBm\n", sentOk,
                  sentFail, received, lost, lastRssi);
}
