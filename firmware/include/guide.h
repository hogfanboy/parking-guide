// Car detection and guidance logic (FSD section 6). No hardware calls, so it can be
// checked with scripted frames (tests/t9_logic).
#pragma once
#include <math.h>
#include <stdint.h>

namespace pg {

const int OBJECT_MM = 300;        // F-2: this much closer than the empty bay = object
const int MIN_CAR_COLS = 3;       // F-5: narrower than this is a person
const int APPROACH_MM = 610;      // F-11: more than 24 in to go
const int STOP_BAND_MM = 51;      // F-11: within +/- 2 in
const int HYSTERESIS_MM = 40;
const int FRAMES_TO_START = 3;    // car frames before guiding starts
const int FRAMES_TO_CLEAR = 15;   // empty frames (about 1 s) before back to idle
const uint32_t PARKED_AFTER_MS = 3000;   // F-12
const uint32_t TIMEOUT_MS = 90000;       // F-13

struct Frame {
  int16_t mm[64];
  bool ok[64];
};

struct Scene {
  bool car;
  int zones;      // object zones that belong to the car
  int cols;       // adjacent columns it fills
  float reach;    // rows covered, 0..8, averaged over those columns
  float rangeMm;  // mean distance to the car
  float offset;   // car centre minus view centre, in columns
};

// Zone index of (row, col) with the grid turned by rotation * 90 degrees.
// Row 0 is the side facing the door.
inline int zoneIndex(int row, int col, int rotation) {
  switch (rotation & 3) {
    case 1: return col * 8 + (7 - row);
    case 2: return (7 - row) * 8 + (7 - col);
    case 3: return (7 - col) * 8 + row;
    default: return row * 8 + col;
  }
}

inline Scene analyze(const Frame& f, const int16_t* background, int rotation) {
  int count[8] = {0};
  long sum[8] = {0};
  for (int c = 0; c < 8; c++) {
    for (int r = 0; r < 8; r++) {
      int z = zoneIndex(r, c, rotation);
      if (f.ok[z] && background[z] - f.mm[z] >= OBJECT_MM) {
        count[c]++;
        sum[c] += f.mm[z];
      }
    }
  }
  // widest run of neighbouring columns that see something
  int best = 0, bestStart = 0, run = 0;
  for (int c = 0; c < 8; c++) {
    run = count[c] ? run + 1 : 0;
    if (run > best) {
      best = run;
      bestStart = c - run + 1;
    }
  }
  Scene s = {false, 0, best, 0, 0, 0};
  long total = 0;
  float weighted = 0;
  for (int c = bestStart; c < bestStart + best; c++) {
    s.zones += count[c];
    total += sum[c];
    weighted += c * count[c];
  }
  if (s.zones == 0) return s;
  s.car = best >= MIN_CAR_COLS;
  s.reach = (float)s.zones / best;
  s.rangeMm = (float)total / s.zones;
  s.offset = weighted / s.zones - 3.5f;
  return s;
}

// Width on the target of one of the 8 zones (45 degree view).
inline float zonePitchMm(float rangeMm) { return rangeMm * 0.10355f; }

enum State { IDLE, APPROACH, CLOSE, STOP, TOO_FAR, PARKED };

inline const char* stateName(State s) {
  const char* names[] = {"idle", "approach", "close", "STOP", "TOO FAR", "parked"};
  return names[s];
}

inline State zoneFor(float toGoMm) {
  if (toGoMm > APPROACH_MM) return APPROACH;
  if (toGoMm > STOP_BAND_MM) return CLOSE;
  if (toGoMm >= -STOP_BAND_MM) return STOP;
  return TOO_FAR;
}

class Guide {
 public:
  float stopReach = 5.0f;  // taught rows covered when parked correctly
  State state = IDLE;
  float toGoMm = 0;

  void reset() {
    state = IDLE;
    seen = gone = filled = next = 0;
    stopSince = changedAt = 0;
    lastReach = 0;
  }

  // A car already there at power-up has parked: stay quiet.
  void setParked() { state = PARKED; }

  State update(const Scene& s, uint32_t now) {
    if (!s.car) {
      seen = 0;
      if (state != IDLE && ++gone >= FRAMES_TO_CLEAR) reset();
      return state;
    }
    gone = 0;
    history[next] = s.reach;
    next = (next + 1) % 5;
    if (filled < 5) filled++;
    if (state == PARKED) return state;  // F-10, F-12: silent until the car leaves

    if (state == IDLE) {
      if (++seen < FRAMES_TO_START) return state;
      changedAt = now;
      lastReach = median();
    }
    float reach = median();
    toGoMm = (stopReach - reach) * zonePitchMm(s.rangeMm);

    State want = zoneFor(toGoMm);
    // hysteresis: keep the current zone while still within HYSTERESIS_MM of it
    if (state != IDLE &&
        (zoneFor(toGoMm - HYSTERESIS_MM) == state || zoneFor(toGoMm + HYSTERESIS_MM) == state))
      want = state;
    if (want == STOP && state != STOP) stopSince = now;
    state = want;

    if (fabsf(reach - lastReach) > 0.25f) {
      lastReach = reach;
      changedAt = now;
    }
    if (state == STOP && now - stopSince >= PARKED_AFTER_MS) state = PARKED;
    if (now - changedAt >= TIMEOUT_MS) state = PARKED;
    return state;
  }

 private:
  float history[5] = {0};
  float lastReach = 0;
  int seen = 0, gone = 0, filled = 0, next = 0;
  uint32_t stopSince = 0, changedAt = 0;

  float median() const {
    float v[5];
    for (int i = 0; i < filled; i++) v[i] = history[i];
    for (int i = 1; i < filled; i++)
      for (int j = i; j > 0 && v[j - 1] > v[j]; j--) {
        float t = v[j];
        v[j] = v[j - 1];
        v[j - 1] = t;
      }
    return filled ? v[filled / 2] : 0;
  }
};

// Opener safety-beam line through the PC817C (FSD section 5). A clear beam pulses
// about every 6.4 ms. A broken beam holds the optocoupler on (pin LOW). With the
// line dead or unwired the pin stays HIGH.
enum Beam { BEAM_CLEAR, BEAM_BROKEN, BEAM_DEAD };
const uint32_t BEAM_GAP_US = 25000;

inline Beam beamState(uint32_t usSinceEdge, bool pinHigh) {
  if (usSinceEdge < BEAM_GAP_US) return BEAM_CLEAR;
  return pinHigh ? BEAM_DEAD : BEAM_BROKEN;
}

inline const char* beamName(Beam b) {
  const char* names[] = {"clear", "BROKEN", "dead/unwired"};
  return names[b];
}

}  // namespace pg
