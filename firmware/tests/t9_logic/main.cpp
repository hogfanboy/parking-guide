// Test 9: guidance logic self-test with scripted frames. Needs no sensor or opener.
#include <Arduino.h>
#include "guide.h"

using namespace pg;

int16_t background[64];
Guide guide;
uint32_t now;
int failures, checks;

void check(bool ok, const char* what) {
  checks++;
  if (!ok) failures++;
  Serial.printf("%s %s\n", ok ? "PASS" : "FAIL", what);
}

// A car covering `rows` rows (fractions fill that share of the columns) of `cols` columns.
Frame car(float rows, int cols = 6, int rotation = 0) {
  Frame f;
  for (int z = 0; z < 64; z++) {
    f.mm[z] = background[z];
    f.ok[z] = true;
  }
  int zones = lroundf(rows * cols);
  for (int i = 0; i < zones; i++) f.mm[zoneIndex(i / cols, 1 + i % cols, rotation)] = 1830;
  return f;
}

State feed(float rows, int frames, int cols = 6) {
  State s = guide.state;
  for (int i = 0; i < frames; i++) {
    now += 66;
    s = guide.update(analyze(car(rows, cols), background, 0), now);
  }
  return s;
}

void restart() {
  guide.reset();
  guide.stopReach = 5.0f;
  now = 1000;
}

void run() {
  failures = checks = 0;
  for (int z = 0; z < 64; z++) background[z] = 2845;  // 112 in ceiling

  restart();
  check(feed(0, 10) == IDLE, "empty bay is idle");
  check(feed(1, 2) == IDLE, "two frames do not start guiding");
  check(feed(1, 8) == APPROACH, "car far out is approach");
  check(feed(3, 8) == CLOSE, "nearer is close");
  check(feed(5, 8) == STOP, "at the taught spot is STOP");
  check(feed(5, 50) == PARKED, "3 s still in STOP is parked");
  check(feed(3, 20) == PARKED, "leaving stays quiet");
  check(feed(0, 20) == IDLE, "empty again is idle");

  restart();
  feed(3, 8);
  check(feed(6, 8) == TOO_FAR, "past the spot is TOO FAR");
  check(feed(5, 8) == STOP, "backing up returns to STOP");

  restart();
  check(feed(4, 20, 2) == IDLE, "2 columns wide (person) stays idle");

  restart();
  feed(3, 8);
  check(feed(6, 1) == CLOSE, "one glitch frame is filtered out");

  restart();
  feed(5, 8);
  float edge = 5.0f - 1.0f / 3;  // about 63 mm short of the spot
  check(feed(edge, 8) == STOP, "small jitter at the edge holds STOP");

  restart();
  feed(2, 8);
  check(feed(2, 1400) == PARKED, "90 s without movement times out");

  bool rotations = true;
  for (int r = 0; r < 4; r++) {
    Scene s = analyze(car(3, 6, r), background, r);
    rotations &= s.car && fabsf(s.reach - 3) < 0.01f;
  }
  check(rotations, "all four grid rotations read the same");

  check(beamState(3000, false) == BEAM_CLEAR, "pulses mean beam clear");
  check(beamState(30000, false) == BEAM_BROKEN, "steady LOW means beam broken");
  check(beamState(30000, true) == BEAM_DEAD, "steady HIGH means line dead");

  Serial.printf("RESULT: %d of %d passed\n", checks - failures, checks);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Test 9: guidance logic");
  run();
}

void loop() {
  delay(5000);
  Serial.printf("RESULT: %d of %d passed\n", checks - failures, checks);
}
