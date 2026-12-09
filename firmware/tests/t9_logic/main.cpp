// Test 9: guidance logic self-test with scripted frames. Needs no sensor or opener.
// The scripted car comes from the door side (grid row 0) and its front moves away from the door.
#include <Arduino.h>
#include "guide.h"

using namespace pg;

const float HOOD_MM = 1830;   // depth of the hood top below the sensor
const float FLOOR_MM = 2845;  // depth of the floor (112 in ceiling)

int16_t background[64];
Guide guide;
uint32_t now;
int failures, checks;
float tilt = 0;

void check(bool ok, const char* what) {
  checks++;
  if (!ok) failures++;
  Serial.printf("%s %s\n", ok ? "PASS" : "FAIL", what);
}

void makeBackground() {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++)
      background[zoneIndex(r, c, 0)] = FLOOR_MM / cosf(rowAngleDeg(r, tilt) * 0.0174533f);
}

// A car whose front reaches grid row `frontRow` (rows 0..frontRow are covered), `cols` wide.
Frame car(int frontRow, int cols = 6, int rotation = 0) {
  Frame f;
  for (int z = 0; z < 64; z++) {
    f.mm[z] = background[z];
    f.ok[z] = true;
  }
  for (int r = 0; r <= frontRow; r++)
    for (int c = 1; c <= cols; c++)
      f.mm[zoneIndex(r, c, rotation)] = HOOD_MM / cosf(rowAngleDeg(r, tilt) * 0.0174533f);
  return f;
}

float edgeOfRow(int row) { return HOOD_MM * tanf(rowAngleDeg(row, tilt) * 0.0174533f); }

State feed(int frontRow, int frames, int cols = 6) {
  State s = guide.state;
  for (int i = 0; i < frames; i++) {
    now += 66;
    s = guide.update(analyze(car(frontRow, cols), background, 0, tilt), now);
  }
  return s;
}

State feedEdge(float edgeMm, int frames) {
  Scene s = {true, 36, 6, 6, 1830, 0, edgeMm};
  State st = guide.state;
  for (int i = 0; i < frames; i++) {
    now += 66;
    st = guide.update(s, now);
  }
  return st;
}

void restart(int stopRow) {
  guide.reset();
  guide.stopMm = edgeOfRow(stopRow);
  now = 1000;
}

// Walk a car in: far, near, at the stop row, past it. Rows are listed from the door.
void drive(const char* label, int stopRow, int approachRow, int closeRow, int pastRow) {
  char text[80];
  restart(stopRow);
  check(feed(0, 10) != STOP || approachRow == 0, "start");  // car far from the stop row
  snprintf(text, sizeof(text), "%s: approach", label);
  check(feed(approachRow, 8) == APPROACH, text);
  snprintf(text, sizeof(text), "%s: close", label);
  check(feed(closeRow, 8) == CLOSE, text);
  snprintf(text, sizeof(text), "%s: STOP at the taught row", label);
  check(feed(stopRow, 8) == STOP, text);
  snprintf(text, sizeof(text), "%s: 3 s still is parked", label);
  check(feed(stopRow, 50) == PARKED, text);
  restart(stopRow);
  feed(closeRow, 8);
  snprintf(text, sizeof(text), "%s: past the spot is TOO FAR", label);
  check(feed(pastRow, 8) == TOO_FAR, text);
}

void run() {
  failures = checks = 0;

  tilt = 0;  // straight down
  makeBackground();
  restart(4);
  check(feed(0, 1) == IDLE, "empty-looking start is idle");
  guide.reset();
  check(feed(-1, 10) == IDLE, "empty bay is idle");
  drive("straight", 4, 0, 2, 5);

  tilt = 30;  // tilted 30 degrees toward the door
  makeBackground();
  check(edgeOfRow(0) > edgeOfRow(7), "tilt: row 0 looks farther toward the door");
  drive("tilt 30", 5, 2, 4, 6);

  tilt = 0;
  makeBackground();
  restart(4);
  feed(2, 8);
  check(feed(5, 1) == CLOSE, "one glitch frame is filtered out");
  restart(4);
  check(feed(3, 20, 2) == IDLE, "2 columns wide (person) stays idle");

  restart(4);
  feed(2, 8);
  check(feed(2, 1400) == PARKED, "90 s without movement times out");

  // hysteresis: sit in STOP, then wobble 60 mm toward the door; still STOP
  restart(4);
  feedEdge(guide.stopMm + 600, 8);
  check(feedEdge(guide.stopMm, 8) == STOP, "edge at the stop spot is STOP");
  check(feedEdge(guide.stopMm + 60, 8) == STOP, "60 mm short stays STOP");
  check(feedEdge(guide.stopMm + 200, 8) == CLOSE, "200 mm short is close");
  check(feedEdge(guide.stopMm + 80, 8) == CLOSE, "80 mm short stays close until clearly in");

  bool rotations = true;
  for (int r = 0; r < 4; r++) {
    Scene s = analyze(car(3, 6, r), background, r, tilt);
    rotations &= s.car && fabsf(s.edgeMm - edgeOfRow(3)) < 1;
  }
  check(rotations, "all four grid rotations read the same edge");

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
