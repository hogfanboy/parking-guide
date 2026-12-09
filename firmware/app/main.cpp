// Parking guide main firmware (first skeleton of FSD sections 6, 7 and 11).
//
// Hold A 1 s: learn the empty bay (10 s to step away). Hold B 1 s: teach the stop spot.
// Tap A: print status and the distance map. Tap B: mute on/off.
// Serial keys: + / - tilt toward the door in 5 degree steps, s status, e learn empty, t teach stop, o rotate grid, m mute.
// Sound and LED tests: 1 approach, 2 close, 3 stop, 4 too far, 5 parked, l LED.
// The phone page (docs/index.html) sends the same letters over Bluetooth.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <vl53l8cx.h>
#include "ble.h"
#include "guide.h"
#include "packet.h"
#include "pins.h"

using namespace pg;

const uint8_t BAY = 1;
const uint8_t RATE_HZ = 15;
const int COUNTDOWN_S = 10;
const int LEARN_FRAMES = 30;

VL53L8CX sensor(&Wire, PIN_TOF_LPN);
VL53L8CX_ResultsData results;
Adafruit_NeoPixel rgb(1, PIN_ONBOARD_RGB, NEO_GRB + NEO_KHZ800);
Preferences prefs;
Guide guide;
Frame frame;
Scene scene;

int16_t background[64];
bool haveBackground = false, muted = false, radioOk = false;
int rotation = 0;
int tiltDeg = 0;  // sensor tilt toward the door, degrees
uint32_t lastFrameAt = 0;

// ---- sound: a small non-blocking sequencer ----
struct Note {
  uint16_t hz, ms;  // hz 0 = rest
};
const Note BOOT[] = {{2000, 60}, {0, 60}, {2700, 60}};
const Note PARKED_CHIRP[] = {{3200, 90}, {0, 60}, {2700, 90}, {0, 60}, {2000, 120}};
const Note SAVED[] = {{1500, 90}, {2000, 90}, {2500, 90}, {3000, 90}, {3500, 150}};
const Note FAULT[] = {{1000, 200}, {0, 150}, {1000, 200}, {0, 150}, {1000, 200}};
const Note TICK[] = {{2700, 40}};
const Note TEST_APPROACH[] = {{2700, 80}, {0, 720}, {2700, 80}, {0, 720}, {2700, 80}};
const Note TEST_CLOSE[] = {{2700, 60}, {0, 340}, {2700, 60}, {0, 240}, {2700, 60}, {0, 140},
                           {2700, 60}, {0, 80},  {2700, 60}, {0, 60},  {2700, 60}};
const Note TEST_STOP[] = {{3200, 2000}};
const Note TEST_TOO_FAR[] = {{3200, 100}, {2400, 100}, {3200, 100}, {2400, 100}, {3200, 100},
                             {2400, 100}, {3200, 100}, {2400, 100}, {3200, 100}, {2400, 100}};
uint32_t ledTestStarted = 0;
bool ledTesting = false;

const Note* tune = nullptr;
int tuneLength = 0, tuneAt = 0;
uint32_t noteEnds = 0;

template <int N>
void play(const Note (&notes)[N]) {
  tune = notes;
  tuneLength = N;
  tuneAt = 0;
  noteEnds = millis();
}

void sound(uint32_t now) {
  static uint32_t lastBeep = 0;
  static bool warble = false;
  if (tune) {
    if ((int32_t)(now - noteEnds) < 0) return;
    if (tuneAt >= tuneLength) {
      tune = nullptr;
      noTone(PIN_BUZZER);
      return;
    }
    const Note& n = tune[tuneAt++];
    if (n.hz) tone(PIN_BUZZER, n.hz, n.ms);
    noteEnds = now + n.ms;
    return;
  }
  if (muted) return;
  switch (guide.state) {
    case APPROACH:
      if (now - lastBeep >= 800) {
        lastBeep = now;
        tone(PIN_BUZZER, 2700, 80);
      }
      break;
    case CLOSE: {
      long mm = constrain((long)guide.toGoMm, (long)STOP_BAND_MM, (long)APPROACH_MM);
      if (now - lastBeep >= (uint32_t)map(mm, STOP_BAND_MM, APPROACH_MM, 120, 600)) {
        lastBeep = now;
        tone(PIN_BUZZER, 2700, 60);
      }
      break;
    }
    case STOP:  // steady: keep re-arming a short tone
      if (now - lastBeep >= 100) {
        lastBeep = now;
        tone(PIN_BUZZER, 3200, 120);
      }
      break;
    case TOO_FAR:
      if (now - lastBeep >= 100) {
        lastBeep = now;
        warble = !warble;
        tone(PIN_BUZZER, warble ? 3200 : 2400, 100);
      }
      break;
    default:
      break;
  }
}

// ---- opener safety-beam line ----
Beam beamNow = BEAM_DEAD;
volatile uint32_t lastEdgeUs = 0;
void IRAM_ATTR onOpenerEdge() { lastEdgeUs = micros(); }

void opener(uint32_t now) {
  static Beam last = BEAM_DEAD;
  static uint32_t armedAt = 0;
  static bool armed = false;
  uint32_t edge = lastEdgeUs;  // read before micros() so the age cannot go negative
  Beam beam = beamState(micros() - edge, digitalRead(PIN_OPENER_IN));
  beamNow = beam;
  if (beam != last) {
    say("opener beam %s", beamName(beam));
    if (last == BEAM_CLEAR && beam == BEAM_BROKEN) {  // F-7: a crossing arms for 60 s
      armed = true;
      armedAt = now;
      say("doorway crossed: armed");
    }
    last = beam;
  }
  if (armed && now - armedAt > 60000) armed = false;
}

// ---- settings ----
void loadSettings() {
  prefs.begin("parking", false);
  haveBackground = prefs.getBytes("bg", background, sizeof(background)) == sizeof(background);
  guide.stopMm = prefs.getFloat("stopmm", 0);
  tiltDeg = prefs.getInt("tilt", 0);
  rotation = prefs.getInt("rot", 0);
}

int medianRange(const int16_t* mm) {
  int16_t v[64];
  memcpy(v, mm, sizeof(v));
  for (int i = 1; i < 64; i++)
    for (int j = i; j > 0 && v[j - 1] > v[j]; j--) {
      int16_t t = v[j];
      v[j] = v[j - 1];
      v[j - 1] = t;
    }
  return v[32];
}

// ---- teaching (empty bay or stop spot) ----
enum Teach { TEACH_NONE, TEACH_EMPTY, TEACH_STOP };
Teach teaching = TEACH_NONE;
uint32_t teachStarted = 0;
int teachFrames = 0, teachCarFrames = 0;
long teachSum[64];
int teachCount[64];
float teachEdge = 0;

void startTeach(Teach what) {
  if (what == TEACH_STOP && !haveBackground) {
    say("Learn the empty bay first");
    play(FAULT);
    return;
  }
  teaching = what;
  teachStarted = millis();
  teachFrames = teachCarFrames = 0;
  teachEdge = 0;
  memset(teachSum, 0, sizeof(teachSum));
  memset(teachCount, 0, sizeof(teachCount));
  guide.reset();
  say("%s in %d s, step out of view",
      what == TEACH_EMPTY ? "Learning empty bay" : "Teaching stop spot", COUNTDOWN_S);
}

void teachFrame() {
  if (millis() - teachStarted < COUNTDOWN_S * 1000UL) return;
  teachFrames++;
  if (teaching == TEACH_EMPTY) {
    for (int z = 0; z < 64; z++)
      if (frame.ok[z]) {
        teachSum[z] += frame.mm[z];
        teachCount[z]++;
      }
  } else if (scene.car) {
    teachEdge += scene.edgeMm;
    teachCarFrames++;
  }
  if (teachFrames < LEARN_FRAMES) return;

  if (teaching == TEACH_EMPTY) {
    for (int z = 0; z < 64; z++)  // zones that never see anything count as 4 m
      background[z] = teachCount[z] ? teachSum[z] / teachCount[z] : 4000;
    prefs.putBytes("bg", background, sizeof(background));
    haveBackground = true;
    say("Saved empty bay. Typical distance %d mm", medianRange(background));
    play(SAVED);
  } else if (teachCarFrames > LEARN_FRAMES / 2) {
    guide.stopMm = teachEdge / teachCarFrames;
    prefs.putFloat("stopmm", guide.stopMm);
    say("Saved stop spot: front edge %.0f mm from straight below, tilt %d deg", guide.stopMm, tiltDeg);
    float h = scene.rangeMm;  // how far out the view reaches, for the warning below
    if (fabsf(guide.stopMm) > h * 0.3f)
      say("WARNING: stop spot is near the edge of the view");
    play(SAVED);
    guide.setParked();
  } else {
    say("No car seen, stop spot not changed");
    play(FAULT);
  }
  teaching = TEACH_NONE;
}

void printStatus() {
  Serial.printf("state %s, to go %.0f mm, zones %d, cols %d, edge %.0f mm (stop %.0f), tilt %d, "
                "offset %.1f, rotation %d, empty bay %s, %s\n",
                stateName(guide.state), guide.toGoMm, scene.zones, scene.cols, scene.edgeMm,
                guide.stopMm, tiltDeg, scene.offset, rotation * 90,
                haveBackground ? "learned" : "NOT learned", muted ? "muted" : "sound on");
  for (int r = 0; r < 8; r++) {  // row 0 = door side
    for (int c = 0; c < 8; c++) {
      int z = zoneIndex(r, c, rotation);
      if (frame.ok[z]) Serial.printf("%5d", frame.mm[z]);
      else Serial.print("    -");
    }
    Serial.println();
  }
}

void command(char key) {
  switch (key) {
    case 's': printStatus(); break;
    case 'e': startTeach(TEACH_EMPTY); break;
    case 't': startTeach(TEACH_STOP); break;
    case 'm':
      muted = !muted;
      noTone(PIN_BUZZER);
      say(muted ? "muted" : "sound on");
      break;
    case 'o':
      rotation = (rotation + 1) & 3;
      prefs.putInt("rot", rotation);
      guide.reset();
      say("grid rotation %d", rotation * 90);
      break;
    case '+':
    case '-':
      tiltDeg = constrain(tiltDeg + (key == '+' ? 5 : -5), -45, 60);
      prefs.putInt("tilt", tiltDeg);
      guide.reset();
      say("tilt %d deg toward the door. Teach the stop spot again.", tiltDeg);
      break;
    case '1': play(TEST_APPROACH); break;
    case '2': play(TEST_CLOSE); break;
    case '3': play(TEST_STOP); break;
    case '4': play(TEST_TOO_FAR); break;
    case '5': play(PARKED_CHIRP); break;
    case 'l':
      ledTesting = true;
      ledTestStarted = millis();
      say("LED test: red, green, blue");
      break;
  }
}

// ---- buttons: tap and 1 s hold ----
struct Button {
  uint8_t pin;
  char tap, hold;
  bool down, held;
  uint32_t since;
};
Button buttons[] = {{PIN_BTN1, 's', 'e'}, {PIN_BTN2, 'm', 't'}};

void readButtons(uint32_t now) {
  for (Button& b : buttons) {
    bool down = digitalRead(b.pin) == LOW;
    if (down && !b.down) {
      b.down = true;
      b.held = false;
      b.since = now;
    } else if (down && !b.held && now - b.since >= 1000) {
      b.held = true;
      say("button %s hold", b.pin == PIN_BTN1 ? "A" : "B");
      play(TICK);
      command(b.hold);
    } else if (!down && b.down && now - b.since >= 30) {
      b.down = false;
      if (!b.held) {
        say("button %s tap", b.pin == PIN_BTN1 ? "A" : "B");
        play(TICK);
        command(b.tap);
      }
    }
  }
}

// ---- status LED (FSD section 11) ----
void led(uint32_t now) {
  uint32_t color = rgb.Color(0, 40, 0);  // green = idle
  if (teaching != TEACH_NONE) color = (now / 250) % 2 ? rgb.Color(40, 40, 40) : 0;
  else if (!haveBackground) color = (now / 500) % 2 ? rgb.Color(60, 0, 0) : 0;
  else if (muted) color = rgb.Color(40, 30, 0);
  else if (guide.state != IDLE && guide.state != PARKED) color = rgb.Color(0, 0, 60);
  if (ledTesting) {
    uint32_t step = (now - ledTestStarted) / 1000;
    if (step >= 3) ledTesting = false;
    else color = rgb.Color(step == 0 ? 80 : 0, step == 1 ? 80 : 0, step == 2 ? 80 : 0);
  }
  static uint32_t last = 0xFFFFFFFF;
  if (color != last) {
    last = color;
    rgb.setPixelColor(0, color);
    rgb.show();
  }
}

// ---- ESP-NOW to a future display ----
const uint8_t EVERYONE[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void startRadio() {
  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(PG_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) return;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, EVERYONE, 6);
  peer.channel = PG_CHANNEL;
  radioOk = esp_now_add_peer(&peer) == ESP_OK;
}

void report(uint32_t now) {
  static uint32_t lastSend = 0, lastPrint = 0, seq = 0;
  static State last = IDLE;
  bool guiding = guide.state != IDLE && guide.state != PARKED;
  bool changed = guide.state != last;
  if (changed) {
    say("-> %s (to go %.0f mm, edge %.0f)", stateName(guide.state), guide.toGoMm, scene.edgeMm);
    if (guide.state == PARKED && !muted) play(PARKED_CHIRP);
    if (!guiding) noTone(PIN_BUZZER);
    last = guide.state;
  }
  if (radioOk && (changed || (guiding && now - lastSend >= 100))) {
    lastSend = now;
    int16_t offsetCm = scene.offset * zonePitchMm(scene.rangeMm) / 10;
    ParkingPacket p = {PG_MAGIC, ++seq,    BAY, (uint8_t)guide.state, (int16_t)(guide.toGoMm / 10),
                       offsetCm};
    esp_now_send(EVERYONE, (const uint8_t*)&p, sizeof(p));
  }
  if (guiding && now - lastPrint >= 500) {
    lastPrint = now;
    Serial.printf("%s: to go %.0f mm, edge %.0f, cols %d\n", stateName(guide.state), guide.toGoMm,
                  scene.edgeMm, scene.cols);
  }
}

// ---- live data for the phone page ----
void telemetry(uint32_t now) {
  static uint32_t last = 0;
  if (!bleConnected || now - last < 200) return;
  last = now;
  Telemetry t = {};
  t.version = 1;
  t.state = guide.state;
  t.flags = (haveBackground ? 1 : 0) | (muted ? 2 : 0) | (teaching == TEACH_EMPTY ? 4 : 0) |
            (teaching == TEACH_STOP ? 8 : 0);
  t.beam = beamNow;
  t.toGoMm = guide.toGoMm;
  t.edgeCm = scene.edgeMm / 10;
  t.stopCm = guide.stopMm / 10;
  t.tilt = tiltDeg;
  t.cols = scene.cols;
  if (teaching != TEACH_NONE) {
    long left = COUNTDOWN_S * 1000L - (long)(now - teachStarted);
    t.countdown = left > 0 ? (left + 999) / 1000 : 0;
  }
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) {
      int z = zoneIndex(r, c, rotation);
      t.mm[r * 8 + c] = frame.ok[z] ? frame.mm[z] : -1;
    }
  bleSend(t);
}

// ---- sensor ----
// A reset in the middle of a frame read can leave the sensor holding SDA low.
// Clock SCL until it lets go, then send a STOP.
void freeI2cBus() {
  pinMode(PIN_TOF_SDA, INPUT_PULLUP);
  pinMode(PIN_TOF_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 2000 && (i < 9 || digitalRead(PIN_TOF_SDA) == LOW); i++) {
    digitalWrite(PIN_TOF_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_TOF_SCL, HIGH);
    delayMicroseconds(5);
  }
  pinMode(PIN_TOF_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_TOF_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_TOF_SDA, HIGH);
  delayMicroseconds(5);
}

bool startSensor() {
  for (int attempt = 1; attempt <= 3; attempt++) {
    Wire.end();
    freeI2cBus();
    Wire.begin(PIN_TOF_SDA, PIN_TOF_SCL, 400000);
    sensor.begin();
    if (sensor.init() == 0 && sensor.set_resolution(VL53L8CX_RESOLUTION_8X8) == 0 &&
        sensor.set_ranging_frequency_hz(RATE_HZ) == 0 && sensor.start_ranging() == 0)
      return true;
    Serial.printf("sensor start attempt %d failed\n", attempt);
    delay(200);  // begin() pulses LPn again on the next attempt
  }
  return false;
}

bool readFrame() {
  uint8_t ready = 0;
  if (sensor.check_data_ready(&ready) != 0 || !ready) return false;
  if (sensor.get_ranging_data(&results) != 0) return false;
  for (int z = 0; z < 64; z++) {
    uint8_t status = results.target_status[z];
    frame.ok[z] = results.nb_target_detected[z] > 0 && (status == 5 || status == 9);
    frame.mm[z] = results.distance_mm[z];
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall when no PC is listening
  delay(1500);
  Serial.println("Parking guide firmware");
  rgb.begin();
  rgb.show();
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN1, INPUT_PULLUP);
  pinMode(PIN_BTN2, INPUT_PULLUP);
  pinMode(PIN_OPENER_IN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_OPENER_IN), onOpenerEdge, CHANGE);
  loadSettings();
  startRadio();
  bleStart(BAY == 1 ? "Parking Guide 1" : "Parking Guide 2");

  if (!startSensor()) {  // F-14: show the fault, then restart and try again
    Serial.println("FAULT: sensor did not start");
    rgb.setPixelColor(0, rgb.Color(60, 0, 0));
    rgb.show();
    for (int i = 0; i < 3; i++) {
      tone(PIN_BUZZER, 1000, 200);
      delay(350);
    }
    delay(30000);
    ESP.restart();
  }
  Serial.printf("sensor ok, radio %s, opener %s, empty bay %s, stop edge %.0f mm, tilt %d\n",
                radioOk ? "ok" : "FAILED", digitalRead(PIN_OPENER_IN) ? "HIGH" : "LOW",
                haveBackground ? "learned" : "NOT learned (hold A)", guide.stopMm, tiltDeg);
  play(BOOT);
  lastFrameAt = millis();
  enableLoopWDT();  // F-15
}

void loop() {
  uint32_t now = millis();
  if (readFrame()) {
    lastFrameAt = now;
    static int bootFrames = 0;
    if (haveBackground) {
      scene = analyze(frame, background, rotation, tiltDeg);
      if (teaching == TEACH_NONE) {
        if (bootFrames < 5 && scene.car) guide.setParked();  // car was already here
        guide.update(scene, now);
      }
    }
    if (bootFrames < 5) bootFrames++;
    if (teaching != TEACH_NONE) teachFrame();
  } else if (now - lastFrameAt > 3000) {
    Serial.println("FAULT: sensor stopped, restarting");
    delay(100);
    ESP.restart();
  }

  readButtons(now);
  while (Serial.available()) command(Serial.read());
  while (char key = bleCommand()) command(key);
  opener(now);
  report(now);
  sound(now);
  led(now);
  telemetry(now);
  delay(2);
}
