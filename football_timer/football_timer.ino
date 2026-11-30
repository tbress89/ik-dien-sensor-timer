/*
  Football Timer — ESP32-C3 SuperMini
  -----------------------------------
  Two modes (pick one on the phone page):
    Shot clock  A player dribbles past the E18-D80NK sensor -> a countdown starts.
                Score before it hits zero.
    Gate        The sensor is the start AND the finish line. First pass starts the
                clock, the next pass stops it. Good for a run around a cone and back.
    Two boxes   One box is the start, a second box is the finish (sprints, one-way
                courses). The boxes talk by radio (ESP-NOW); the phone connects to
                the start box.

  On the box:
    - 1-digit 7-segment display: countdown (shot clock) / seconds counting up and
      the final time digit by digit (gate)
    - Rotary encoder: turn = shot clock seconds (1-60) or gate minimum time (1-9),
      press = standby / ready, hold 1 s = start by hand (for testing)
  On the phone (optional):
    - Connect to Wi-Fi "FootballTimer", open http://192.168.4.1
    - Mode, live clock, settings, results, sound

  Board:  "ESP32C3 Dev Module" (esp32 by Espressif), USB CDC On Boot: Enabled
  No extra libraries needed.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_timer.h>
#include "page.h"      // the page as you edit it (only used for the check below)
#include "page_gz.h"   // the same page, compressed: this is what the box sends
static_assert(sizeof(PAGE) - 1 == PAGE_SRC_LEN,
              "page.h changed: run  python3 tools/make_page.py  to update page_gz.h");
#include "icons.h"

// ============================ CONFIG ============================

// Building more than one box? Give each its own number, so each makes its own Wi-Fi:
//   box 1 -> "FootballTimer", box 2 -> "FootballTimer2", box 3 -> "FootballTimer3" ...
// Change the number here before you upload to that box.
#ifndef BOX_NUMBER
#define BOX_NUMBER 1
#endif

const char* AP_PASS = "goal12345";       // at least 8 characters

// ---- pins (ESP32-C3 SuperMini) ----
const int PIN_SENSOR  = 3;               // E18-D80NK black wire (via divider)
const int PIN_BUZZER  = 4;               // buzzer module signal pin
const int PIN_LED     = 8;               // onboard blue LED (active LOW)
const int PIN_ENC_CLK = 10;              // encoder CLK
const int PIN_ENC_DT  = 2;               // encoder DT
const int PIN_ENC_SW  = 9;               // encoder SW (shared with the BOOT button)

// 7-segment display, common anode: segment a, b, c, d, e, f, g
const int PIN_SEG[7] = {0, 1, 5, 6, 7, 20, 21};

// Otronic "Active Buzzer Module" beeps on HIGH  -> true
// TinyTronics "Active Buzzer Module 5V" beeps on LOW -> false
const bool BUZZER_ACTIVE_HIGH = true;

// false: you built the 10k / 20k voltage divider (default, safe)
// true : no divider, sensor has NO built-in pull-up (measured ~0V on black wire)
const bool SENSOR_USE_INTERNAL_PULLUP = false;

// Turning the knob goes the wrong way? Set this to true.
const bool ENCODER_REVERSE = false;

const uint8_t  MAX_SHOT_SECONDS  = 60;   // shot clock: 1..60 s (the 1-digit display shows 9 until it's below 10)
const uint8_t  MAX_GATE_MIN      = 9;    // gate: minimum time 1..9 s
const uint32_t TRIGGER_STABLE_MS = 5;    // sensor must see something this long
const uint32_t ARM_CLEAR_MS      = 1000; // sensor must be clear this long before it can trigger
const uint32_t REARM_DELAY_MS    = 2500; // after time up, wait this long, then get ready again
const uint32_t LONG_PRESS_MS     = 1000; // hold the knob this long = manual start
const uint32_t ADJUST_SHOW_MS    = 2000; // after turning the knob: blink, then save

// ---- gate mode ----
const uint32_t GATE_CLEAR_MS     = 300;  // after the start, the sensor must be clear this long before it can finish
const uint32_t GATE_MAX_MS       = 600000; // nobody came back after 10 min -> cancel
const uint32_t GATE_SHOW_MS      = 4500; // show the final time on the display this long, then get ready again
const uint8_t  MAX_RESULTS       = 10;   // the phone shows this many recent runs
const uint16_t MAX_RUNS          = 200;  // the box remembers this many runs (oldest drop off)
const uint8_t  MAX_PLAYERS       = 20;   // leaderboard size
const uint8_t  NAME_LEN          = 16;   // max bytes in a runner's name

// ---- two boxes ----
const uint8_t  WIFI_CHANNEL      = 1;    // both boxes must use the same channel for the radio link
const uint32_t PING_EVERY_MS     = 300;  // start box calls the finish box this often (also syncs the clocks)
const uint32_t LINK_LOST_MS      = 2000; // no answer this long = not connected
const uint32_t FINISH_REARM_MS   = 500;  // finish box: sensor must be clear this long before the next finish

// ================================================================

WebServer server(80);
void noteUri();          // diagnostics: remember which address the web server is answering
DNSServer dnsServer;   // answers every name with the box's own address (captive portal)
Preferences prefs;

enum State : uint8_t { ST_IDLE, ST_ARMED, ST_RUNNING, ST_DONE };
enum Mode : uint8_t { MODE_SHOT, MODE_GATE, MODE_START, MODE_FINISH };

// Radio message between the start box and the finish box. Times are esp_timer microseconds
// on the clock of the box that wrote them.
enum MsgType : uint8_t { MSG_PING = 1, MSG_PONG, MSG_FIN, MSG_ACK };
struct __attribute__((packed)) LinkMsg {
  uint32_t magic;
  uint8_t type, box, flags;   // flags bit 0 = finish box sensor blocked, bit 1 = start box in standby
  uint16_t seq;
  int64_t t1, t2, t3;
};
struct RxItem { LinkMsg m; uint8_t mac[6]; int64_t at; };
struct Run { uint32_t id; uint32_t ms; bool invalid; char name[NAME_LEN + 1]; };  // one run
struct Player { char name[NAME_LEN + 1]; uint32_t best; uint16_t runs; };  // leaderboard row
struct Beep { uint16_t on, off; };   // declared up here for Arduino's auto-prototypes

const char* stateName(State s) {
  switch (s) {
    case ST_IDLE:    return "idle";
    case ST_ARMED:   return "armed";
    case ST_RUNNING: return "running";
    default:         return "done";
  }
}

// ---- settings (saved in flash) ----
struct Settings {
  uint8_t durationS = 5;
  bool ticks = true;     // beep on the last 3 seconds
  bool buzzer = true;    // buzzer on the device
  uint8_t mode = MODE_SHOT;
  uint8_t gateMinS = 3;  // gate: ignore the sensor this long after the start
} cfg;

// ---- state ----
State state = ST_IDLE;
bool ready = false;          // armed AND sensor has been clear long enough
uint32_t runStart = 0;
int64_t runStartUs = 0;          // same moment in microseconds, for exact times
uint32_t doneAt = 0;
uint32_t lastTickSec = 99;
bool scored = false;         // shot clock: the coach tapped Goal before time ran out
uint32_t goalMs = 0;         // how long the player took to score

// gate mode
bool gateLeft = false;       // sensor has been clear since the start (player went through)
Run runs[MAX_RUNS];          // oldest first; the leaderboard is worked out from these
uint16_t nRuns = 0;
uint32_t nextRunId = 1;
bool runsDirty = false;      // runs changed and must be written to flash

// two boxes: the other box
QueueHandle_t rxQ;                 // radio messages, handed from the Wi-Fi task to loop()
const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
uint8_t peerMac[6];
bool havePeer = false;
uint32_t lastHeardAt = 0;
uint8_t peerBox = 0;
bool peerSensor = false;           // start box: is the finish box's sensor blocked?
bool peerStandby = false;          // finish box: the start box is in standby, so we are too
// start box: clock sync with the finish box
struct SyncSample { int64_t rtt, offset; };
SyncSample syncs[8];
uint8_t nSync = 0, syncIdx = 0;
int64_t clockOffset = 0;           // finish clock minus start clock, in us
int64_t linkRtt = 0;
uint32_t lastPingAt = 0;
uint16_t pingSeq = 0;
uint16_t lastFinSeq = 0xFFFF;
// finish box
bool finReady = false;             // sensor has been clear long enough for the next finish
bool finPending = false;           // a finish was sent but not confirmed yet
uint16_t finSeq = 0;
int64_t finAtUs = 0;
uint32_t finFirstAt = 0, finSentAt = 0, finAckAt = 0;
char nextName[NAME_LEN + 1] = "";   // set on the phone: who runs next
char runName[NAME_LEN + 1] = "";    // who is running now (copied from nextName at the start)

bool sensorRaw = false;      // true = sensor sees something
uint32_t detectStart = 0;
int64_t detectStartUs = 0;
volatile int64_t sensorFallUs = 0;   // set by the interrupt the moment the beam breaks
volatile int64_t sensorRiseUs = 0;   // set by the interrupt the moment the beam clears again
volatile uint32_t sensorFalls = 0;   // counts every break, so a short one between two loops isn't lost
uint32_t seenFalls = 0;
bool sensorPulse = false;    // a whole pass (break + clear) happened between two loops
uint32_t clearStart = 0;
uint32_t lastReadAt = 0;
uint32_t pulsesCaught = 0;   // diagnostics: passes only the interrupt saw
uint32_t lastLoopAt = 0;
uint32_t maxLoopGapMs = 0;   // diagnostics: longest time the loop didn't look at the sensor
char maxLoopWhy[40] = "";    // what the box was doing then, e.g. "web:/" or "save"
uint32_t maxLoopAtS = 0;     // when it happened (seconds since start)
uint32_t slowLoops = 0;      // loops that took longer than SLOW_LOOP_MS
const uint32_t SLOW_LOOP_MS = 50;

uint32_t eventId = 0;
const char* eventType = "";

// ============================ BUZZER ============================
// Non-blocking beep patterns so the web server and sensor keep running.

Beep pattern[6];
uint8_t patLen = 0, patIdx = 0;
bool patOn = false;
uint32_t patT = 0;

void buzzerWrite(bool on) {
  if (!cfg.buzzer) on = false;
  digitalWrite(PIN_BUZZER, (on == BUZZER_ACTIVE_HIGH) ? HIGH : LOW);
}

void playPattern(const Beep* p, uint8_t n) {
  if (n > 6) n = 6;
  memcpy(pattern, p, n * sizeof(Beep));
  patLen = n;
  patIdx = 0;
  patOn = true;
  patT = millis();
  buzzerWrite(true);
}

void updateBuzzer() {
  if (patIdx >= patLen) return;
  uint32_t now = millis();
  if (patOn) {
    if (now - patT >= pattern[patIdx].on) {
      buzzerWrite(false);
      patOn = false;
      patT = now;
    }
  } else if (now - patT >= pattern[patIdx].off) {
    patIdx++;
    if (patIdx < patLen) {
      buzzerWrite(true);
      patOn = true;
      patT = now;
    }
  }
}

const Beep BEEP_START[]   = {{120, 0}};
const Beep BEEP_TICK[]    = {{60, 0}};
const Beep BEEP_TIMEOUT[] = {{1000, 0}};
const Beep BEEP_TEST[]    = {{80, 60}, {80, 60}, {300, 0}};
const Beep BEEP_ARMED[]   = {{40, 0}};
const Beep BEEP_CLICK[]   = {{8, 0}};
const Beep BEEP_FINISH[]  = {{100, 80}, {400, 0}};

// ============================ DISPLAY ===========================
// Bits: 0=a 1=b 2=c 3=d 4=e 5=f 6=g
//    aaa
//   f   b
//    ggg
//   e   c
//    ddd

const uint8_t DIGITS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
const uint8_t SEG_DASH  = 0x40;   // -
const uint8_t SEG_P     = 0x73;   // P (paused)
const uint8_t SEG_BLANK = 0x00;
const uint8_t SEG_F     = 0x71;   // F (finish box: finish sent)
const uint8_t SEG_G     = 0x3D;   // G (shot clock: goal)
const uint32_t LINK_MAGIC = 0x4B4E4C46;   // "FLNK": ignore radio messages from anything else

uint8_t shownSegs = 0xFF;

void showSegments(uint8_t segs) {
  if (segs == shownSegs) return;
  shownSegs = segs;
  for (int i = 0; i < 7; i++) {
    // common anode: LOW = segment on
    digitalWrite(PIN_SEG[i], (segs >> i) & 1 ? LOW : HIGH);
  }
}

// Lights a, b, c ... g one after another so you can check the wiring.
void displaySelfTest() {
  for (int i = 0; i < 7; i++) {
    showSegments(1 << i);
    delay(150);
  }
  showSegments(0x7F);
  delay(400);
  showSegments(SEG_BLANK);
}

// ============================ ENCODER ===========================

volatile uint8_t encPrev = 3;
volatile int8_t encAcc = 0;
volatile int16_t encSteps = 0;

// Valid quadrature transitions: +1 / -1, invalid (bounce) = 0
const int8_t ENC_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

void IRAM_ATTR onEncoder() {
  uint8_t cur = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  if (cur == encPrev) return;
  encAcc += ENC_TABLE[(encPrev << 2) | cur];
  encPrev = cur;
  if (cur == 3) {                 // back in the rest position = one click
    if (encAcc >= 2) encSteps = encSteps + 1;
    else if (encAcc <= -2) encSteps = encSteps - 1;
    encAcc = 0;
  }
}

bool btnDown = false;
bool btnLongFired = false;
uint32_t btnChangeAt = 0;
uint32_t btnDownAt = 0;

uint32_t adjustAt = 0;            // last time the knob was turned
bool adjustPending = false;       // settings changed but not saved yet

// ============================ LOGIC =============================

void saveSettings();

void fireEvent(const char* type) {
  eventId++;
  eventType = type;
  Serial.printf("[event %lu] %s\n", (unsigned long)eventId, type);
}

void setArmed() {
  state = ST_ARMED;
  ready = false;   // becomes true once the sensor is clear for ARM_CLEAR_MS
}

void setIdle() {
  state = ST_IDLE;   // cancels a running attempt without recording it
  ready = false;
}

// Gate and two-box start work the same on this box: start here, results and leaderboard here.
bool gateLike() { return cfg.mode == MODE_GATE || cfg.mode == MODE_START; }

// tUs = the moment the player broke the beam (or now, when started by hand)
void startAttempt(int64_t tUs) {
  state = ST_RUNNING;
  runStartUs = tUs;
  runStart = (uint32_t)(tUs / 1000);
  lastTickSec = 99;
  scored = false;
  gateLeft = false;
  strcpy(runName, nextName);   // the phone can already enter the next runner while this one runs
  adjustAt = 0;
  fireEvent("start");
  playPattern(BEEP_START, 1);
}

// Keep a name safe for JSON and HTML: no quotes, slashes or control characters,
// at most NAME_LEN bytes without cutting a multi-byte letter (é, ö ...) in half.
void cleanName(const String& in, char* out) {
  int n = 0;
  unsigned i = 0;
  while (i < in.length()) {
    uint8_t c = in[i];
    unsigned len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (len == 1 && (c < 0x20 || c >= 0x80 || c == '"' || c == '\\' || c == '<' || c == '>' || c == '&' ||
                     (n == 0 && c == ' '))) {   // skip unsafe bytes and leading spaces
      i++;
      continue;
    }
    if (n + len > NAME_LEN || i + len > in.length()) break;   // whole letters only
    for (unsigned k = 0; k < len; k++) out[n++] = in[i + k];
    i += len;
  }
  while (n > 0 && out[n - 1] == ' ') n--;     // no trailing spaces
  out[n] = 0;
}

void finishRun(uint32_t ms) {   // gate / two boxes: save the run
  state = ST_DONE;
  doneAt = millis();
  if (nRuns == MAX_RUNS) {   // full: forget the oldest run
    memmove(runs, runs + 1, (MAX_RUNS - 1) * sizeof(Run));
    nRuns--;
  }
  Run& run = runs[nRuns++];
  run.id = nextRunId++;
  run.ms = ms;
  run.invalid = false;
  strcpy(run.name, runName);
  runsDirty = true;
  Serial.printf("gate time: %lu ms (%s)\n", (unsigned long)ms, runName[0] ? runName : "no name");
  fireEvent("finish");
  playPattern(BEEP_FINISH, 2);
}

// Invalid runs stay in the list (crossed out) but don't count for the leaderboard.
// Tapping again makes the run valid again.
void toggleInvalid(uint32_t id) {
  for (int i = 0; i < nRuns; i++) {
    if (runs[i].id == id) {
      runs[i].invalid = !runs[i].invalid;
      runsDirty = true;
      Serial.printf("run %lu %s\n", (unsigned long)id, runs[i].invalid ? "invalid" : "valid again");
      return;
    }
  }
}

// Clearing keeps a copy in memory for a minute, so the phone can offer "Undo".
const uint32_t UNDO_CLEAR_MS = 60000;
Run clearedRuns[MAX_RUNS];
uint16_t nCleared = 0;
uint32_t clearedAt = 0;

void clearResults() {
  if (nRuns) {
    memcpy(clearedRuns, runs, nRuns * sizeof(Run));
    nCleared = nRuns;
    clearedAt = millis();
  }
  nRuns = 0;
  runsDirty = true;
}

// Undo a clear: only within the minute, and only while no new run was saved.
void restoreResults() {
  if (!nCleared || nRuns || millis() - clearedAt > UNDO_CLEAR_MS) return;
  memcpy(runs, clearedRuns, nCleared * sizeof(Run));
  nRuns = nCleared;
  nCleared = 0;
  runsDirty = true;
  Serial.printf("restored %u runs\n", nRuns);
}

// The knob sets the countdown in shot clock mode and the minimum time in gate mode.
uint8_t& knobSetting() {
  return gateLike() ? cfg.gateMinS : cfg.durationS;
}
uint8_t knobMax() { return gateLike() ? MAX_GATE_MIN : MAX_SHOT_SECONDS; }

// Shot clock: the coach saw a goal and tapped Goal on the phone. Stop the clock
// without the time-up horn.
void scoreGoal() {
  if (state != ST_RUNNING || cfg.mode != MODE_SHOT) return;
  goalMs = millis() - runStart;
  scored = true;
  state = ST_DONE;
  doneAt = millis();
  patIdx = patLen;           // cut off a tick that may be beeping
  buzzerWrite(false);
  fireEvent("goal");
}

void finishAttempt() {   // shot clock: time is up
  state = ST_DONE;
  doneAt = millis();
  scored = false;
  fireEvent("timeout");
  playPattern(BEEP_TIMEOUT, 1);
}

// The interrupt notes the exact moment the beam breaks, so the time doesn't depend on
// how busy the main loop is (the web server can hold it up for a few ms).
void IRAM_ATTR onSensorEdge() {
  int64_t t = esp_timer_get_time();
  if (digitalRead(PIN_SENSOR) == LOW) {
    sensorFallUs = t;
    sensorFalls++;
  } else {
    sensorRiseUs = t;
  }
}

// ============================ TWO BOXES =========================
// The start box calls (PING) every 300 ms; the finish box answers (PONG). From the
// timestamps the start box works out the difference between the two clocks, like NTP.
// When the finish beam breaks, the finish box sends that moment (FIN) until the start box
// confirms it (ACK). So a lost message only delays the result, it never changes the time.

void onLinkRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len != sizeof(LinkMsg)) return;
  RxItem it;
  it.at = esp_timer_get_time();          // arrival time, as early as possible
  memcpy(&it.m, data, sizeof(LinkMsg));
  if (it.m.magic != LINK_MAGIC) return;
  memcpy(it.mac, info->src_addr, 6);
  xQueueSend(rxQ, &it, 0);
}

void sendMsg(const uint8_t* mac, uint8_t type, uint16_t seq, int64_t t1, int64_t t2, int64_t t3, uint8_t flags) {
  LinkMsg m = {LINK_MAGIC, type, (uint8_t)BOX_NUMBER, flags, seq, t1, t2, t3};
  esp_now_send(mac, (const uint8_t*)&m, sizeof m);
}

void addPeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;              // the channel we're on
  p.ifidx = WIFI_IF_AP;
  p.encrypt = false;
  esp_now_add_peer(&p);
}

bool linkOk() { return havePeer && millis() - lastHeardAt < LINK_LOST_MS; }

// Stick with one other box; switch to a new one only after the old one has been gone a while.
bool acceptPeer(const uint8_t* mac) {
  if (havePeer && memcmp(mac, peerMac, 6) == 0) return true;
  if (havePeer && millis() - lastHeardAt < 3 * LINK_LOST_MS) return false;
  memcpy(peerMac, mac, 6);
  havePeer = true;
  addPeer(mac);
  nSync = 0;
  return true;
}

void resetLink() {
  havePeer = false;
  nSync = 0;
  finPending = false;
  finReady = false;
  peerStandby = false;
}

void remoteFinish(int64_t tUs) {   // start box: finish moment, already on our clock
  if (state != ST_RUNNING || cfg.mode != MODE_START) return;
  int64_t us = tUs - runStartUs;
  if (us < (int64_t)cfg.gateMinS * 1000000) return;   // too soon: someone walked past the finish
  finishRun((uint32_t)((us + 500) / 1000));
}

void handleLink(uint32_t now) {
  RxItem it;
  while (xQueueReceive(rxQ, &it, 0) == pdTRUE) {
    const LinkMsg& m = it.m;
    if (cfg.mode == MODE_START) {
      if (m.type == MSG_PONG && acceptPeer(it.mac)) {
        lastHeardAt = now;
        peerBox = m.box;
        peerSensor = m.flags & 1;
        // t1 = we sent, t2 = finish received, t3 = finish answered, it.at = we received
        int64_t rtt = (it.at - m.t1) - (m.t3 - m.t2);
        if (rtt >= 0 && rtt < 50000) {
          syncs[syncIdx] = {rtt, ((m.t2 - m.t1) + (m.t3 - it.at)) / 2};
          syncIdx = (syncIdx + 1) % 8;
          if (nSync < 8) nSync++;
          int b = 0;   // trust the quickest round trip of the last 8: least delay, best estimate
          for (int i = 1; i < nSync; i++) if (syncs[i].rtt < syncs[b].rtt) b = i;
          clockOffset = syncs[b].offset;
          linkRtt = syncs[b].rtt;
        }
      } else if (m.type == MSG_FIN && havePeer && memcmp(it.mac, peerMac, 6) == 0) {
        lastHeardAt = now;
        sendMsg(peerMac, MSG_ACK, m.seq, 0, 0, 0, 0);
        if (m.seq != lastFinSeq) {     // the finish box repeats until we confirm; count it once
          lastFinSeq = m.seq;
          if (nSync) remoteFinish(m.t2 - clockOffset);
        }
      }
    } else if (cfg.mode == MODE_FINISH) {
      if (m.type == MSG_PING && acceptPeer(it.mac)) {
        lastHeardAt = now;
        peerBox = m.box;
        peerStandby = m.flags & 2;
        sendMsg(peerMac, MSG_PONG, m.seq, m.t1, it.at, esp_timer_get_time(), sensorRaw ? 1 : 0);
      } else if (m.type == MSG_ACK && havePeer && memcmp(it.mac, peerMac, 6) == 0 && finPending && m.seq == finSeq) {
        finPending = false;
        finAckAt = now;
        playPattern(BEEP_START, 1);
      }
    }
  }

  if (cfg.mode == MODE_START && now - lastPingAt >= PING_EVERY_MS) {
    lastPingAt = now;
    sendMsg(BCAST, MSG_PING, pingSeq++, esp_timer_get_time(), 0, 0, state == ST_IDLE ? 2 : 0);
  }
}

// Finish box: no clock, no results. It only watches its beam and tells the start box.
void updateFinish(uint32_t now) {
  readSensor(now);
  bool detected = sensorDetected(now);
  uint32_t clearFor = sensorRaw ? 0 : now - clearStart;
  if (peerStandby && linkOk()) finReady = false;   // start box in standby: don't send finishes
  else if (!finReady && !sensorRaw && clearFor >= FINISH_REARM_MS) finReady = true;
  if (finReady && detected && linkOk()) {
    finReady = false;
    finSeq++;
    finAtUs = detectStartUs;
    finPending = true;
    finFirstAt = now;
    finSentAt = 0;
  }
  if (finPending) {
    if (now - finFirstAt > 3000) finPending = false;   // start box never confirmed: give up
    else if (finSentAt == 0 || now - finSentAt >= 40) {
      sendMsg(peerMac, MSG_FIN, finSeq, 0, finAtUs, 0, 0);
      finSentAt = now;
    }
  }
}

// A fast player can break the beam for only 10-30 ms. If the loop is busy (the web
// server sends the page, flash is written) the whole pass can fall between two looks
// at the pin. The interrupt saw it anyway, so we take it from there.
bool sensorDetected(uint32_t now) {
  return sensorPulse || (sensorRaw && now - detectStart >= TRIGGER_STABLE_MS);
}

void readSensor(uint32_t now) {
  bool raw = digitalRead(PIN_SENSOR) == LOW;   // NPN output pulls LOW on detection
  noInterrupts();
  int64_t fall = sensorFallUs, rise = sensorRiseUs;
  uint32_t falls = sensorFalls;
  interrupts();
  bool newFall = falls != seenFalls;
  seenFalls = falls;
  sensorPulse = false;
  int64_t t = esp_timer_get_time();

  if (raw && !sensorRaw) {
    detectStartUs = (fall && t - fall < 100000) ? fall : t;   // fall back to "now" if the edge was missed
    detectStart = (uint32_t)(detectStartUs / 1000);
  } else if (!raw && !sensorRaw && newFall && rise > fall && t - fall < 1000000 &&
             rise - fall >= (int64_t)TRIGGER_STABLE_MS * 1000) {
    // blocked and clear again since the last look: a whole pass we would have missed
    detectStartUs = fall;
    detectStart = (uint32_t)(fall / 1000);
    clearStart = (uint32_t)(rise / 1000);
    sensorPulse = true;
    pulsesCaught++;
  }
  if (!raw && sensorRaw) {
    clearStart = now;
    // seen blocked last time, but too briefly to count yet, and now it's over
    if (lastReadAt - detectStart < TRIGGER_STABLE_MS && rise > fall &&
        rise - fall >= (int64_t)TRIGGER_STABLE_MS * 1000) {
      clearStart = (uint32_t)(rise / 1000);
      sensorPulse = true;
      pulsesCaught++;
    }
  }
  sensorRaw = raw;
  lastReadAt = now;
}

void handleInputs(uint32_t now) {
  // ---- knob rotation: change seconds (not while the clock runs) ----
  noInterrupts();
  int16_t steps = encSteps;
  encSteps = 0;
  interrupts();
  if (ENCODER_REVERSE) steps = -steps;

  if (steps != 0 && state != ST_RUNNING) {
    uint8_t& setting = knobSetting();
    int v = constrain((int)setting + steps, 1, (int)knobMax());
    if (v != setting) {
      setting = v;
      adjustPending = true;
      playPattern(BEEP_CLICK, 1);
    }
    adjustAt = now;
  }
  if (adjustPending && now - adjustAt >= ADJUST_SHOW_MS) {
    saveSettings();             // save once you stop turning (spares the flash)
    adjustPending = false;
  }

  // ---- knob button: short = pause/arm, long = manual start ----
  bool down = digitalRead(PIN_ENC_SW) == LOW;
  if (down != btnDown && now - btnChangeAt > 30) {   // 30 ms debounce
    btnDown = down;
    btnChangeAt = now;
    if (down) {
      btnDownAt = now;
      btnLongFired = false;
    } else if (!btnLongFired) {                       // short press released
      if (state == ST_IDLE) setArmed();
      else setIdle();
    }
  }
  if (btnDown && !btnLongFired && now - btnDownAt >= LONG_PRESS_MS) {
    btnLongFired = true;
    if (state != ST_RUNNING) startAttempt(esp_timer_get_time());
  }
}

void updateLogic() {
  uint32_t now = millis();
  readSensor(now);
  handleInputs(now);

  bool detected = sensorDetected(now);
  uint32_t clearFor = sensorRaw ? 0 : now - clearStart;

  switch (state) {
    case ST_IDLE:
      break;

    case ST_ARMED:
      if (ready && cfg.mode == MODE_START && !linkOk()) ready = false;   // no finish box, no start
      if (!ready && !sensorRaw && clearFor >= ARM_CLEAR_MS && (cfg.mode != MODE_START || linkOk())) {
        ready = true;
        playPattern(BEEP_ARMED, 1);
      }
      if (ready && detected) startAttempt(detectStartUs);
      break;

    case ST_RUNNING: {
      if (gateLike()) {
        uint32_t el = now - runStart;
        if (cfg.mode == MODE_GATE) {   // two boxes: the finish comes from the other box (handleLink)
          if (!sensorRaw && clearFor >= GATE_CLEAR_MS) gateLeft = true;
          if (gateLeft && detected && detectStart - runStart >= (uint32_t)cfg.gateMinS * 1000) {
            finishRun((uint32_t)((detectStartUs - runStartUs + 500) / 1000));
            break;
          }
        }
        if (el >= GATE_MAX_MS) {
          fireEvent("cancel");
          setArmed();
        }
        break;
      }
      uint32_t durMs = (uint32_t)cfg.durationS * 1000;
      uint32_t elapsed = now - runStart;
      if (elapsed >= durMs) {
        finishAttempt();
        break;
      }
      uint32_t remaining = durMs - elapsed;
      uint32_t sec = (remaining + 999) / 1000;   // 3, 2, 1
      if (sec < lastTickSec) {
        if (cfg.ticks && sec <= 3 && elapsed > 200) playPattern(BEEP_TICK, 1);
        lastTickSec = sec;
      }
      break;
    }

    case ST_DONE:
      if (now - doneAt >= (gateLike() ? GATE_SHOW_MS : REARM_DELAY_MS)) setArmed();
      break;
  }
}

void updateDisplay() {
  uint32_t now = millis();
  bool blinkFast = (now / 150) % 2 == 0;
  bool blinkSlow = (now / 400) % 2 == 0;
  uint8_t segs;

  if (cfg.mode == MODE_FINISH) {
    // finish box: "F" just after a finish, "0" ready, "-" sensor blocked, blinking "-" = no start box
    if (finAckAt && now - finAckAt < 2000) segs = SEG_F;
    else if (!linkOk()) segs = blinkSlow ? SEG_DASH : SEG_BLANK;
    else if (peerStandby) segs = SEG_P;
    else segs = finReady ? DIGITS[0] : SEG_DASH;
    showSegments(segs);
    digitalWrite(PIN_LED, linkOk() ? LOW : HIGH);
    return;
  }

  if (state != ST_RUNNING && adjustAt && now - adjustAt < ADJUST_SHOW_MS) {
    segs = blinkFast ? DIGITS[min(knobSetting(), (uint8_t)9)] : SEG_BLANK;   // setting seconds
  } else if (gateLike()) {
    switch (state) {
      case ST_IDLE:
        segs = SEG_P;
        break;
      case ST_ARMED:
        if (cfg.mode == MODE_START && !linkOk()) segs = blinkSlow ? SEG_DASH : SEG_BLANK;   // no finish box
        else segs = ready ? DIGITS[0] : SEG_DASH;               // "0" = ready to start
        break;
      case ST_RUNNING:
        segs = DIGITS[((now - runStart) / 1000) % 10];          // seconds counting up
        break;
      default: {  // ST_DONE: spell the whole seconds, e.g. 12.4 s -> "1", "2", pause
        char buf[8];
        int len = snprintf(buf, sizeof buf, "%lu", (unsigned long)(nRuns ? runs[nRuns - 1].ms / 1000 : 0));
        uint32_t p = (now - doneAt) % ((len + 1) * 650UL);
        int i = p / 650;
        segs = (i < len && p % 650 < 500) ? DIGITS[buf[i] - '0'] : SEG_BLANK;
        break;
      }
    }
  } else {
    switch (state) {
      case ST_IDLE:
        segs = SEG_P;
        break;
      case ST_ARMED:
        segs = ready ? DIGITS[min(cfg.durationS, (uint8_t)9)] : SEG_DASH;   // "-" = clear the sensor
        break;
      case ST_RUNNING: {
        uint32_t durMs = (uint32_t)cfg.durationS * 1000;
        uint32_t el = now - runStart;
        uint32_t rem = el >= durMs ? 0 : durMs - el;
        segs = DIGITS[min((uint32_t)9, (rem + 999) / 1000)];
        break;
      }
      default:  // ST_DONE
        if (scored) segs = SEG_G;                               // goal
        else segs = blinkSlow ? DIGITS[0] : SEG_BLANK;          // time up
        break;
    }
  }
  showSegments(segs);

  // onboard LED: solid while running, slow blink when ready
  bool led = state == ST_RUNNING || (state == ST_ARMED && ready && blinkSlow);
  digitalWrite(PIN_LED, led ? LOW : HIGH);
}

// ============================ SETTINGS ==========================

void loadSettings() {
  prefs.begin("ftimer", true);
  cfg.durationS = prefs.getUChar("dur", 5);
  cfg.ticks     = prefs.getBool("ticks", true);
  cfg.buzzer    = prefs.getBool("buzz", true);
  cfg.mode      = prefs.getUChar("mode", MODE_SHOT);
  cfg.gateMinS  = prefs.getUChar("gmin", 3);
  prefs.end();
  if (cfg.durationS < 1 || cfg.durationS > MAX_SHOT_SECONDS) cfg.durationS = 5;
  if (cfg.mode > MODE_FINISH) cfg.mode = MODE_SHOT;
  if (cfg.gateMinS < 1 || cfg.gateMinS > MAX_GATE_MIN) cfg.gateMinS = 3;
}

void saveSettings() {
  prefs.begin("ftimer", false);
  prefs.putUChar("dur", cfg.durationS);
  prefs.putBool("ticks", cfg.ticks);
  prefs.putBool("buzz", cfg.buzzer);
  prefs.putUChar("mode", cfg.mode);
  prefs.putUChar("gmin", cfg.gateMinS);
  prefs.end();
}

// ============================ RUNS IN FLASH =====================
// The runs live in a small file, so they survive turning the box off.
// File: header (magic, version, run size, next id, count) + the runs, oldest first.

const char*    RUNS_FILE  = "/runs.bin";
const uint32_t RUNS_MAGIC = 0x464E5552;   // "RUNF"
const uint8_t  RUNS_VER   = 1;

struct RunsHeader { uint32_t magic; uint8_t ver; uint8_t runSize; uint16_t count; uint32_t nextId; };

bool fsOk = false;

// ---- restart diagnostics: how often the box started, and why it last did ----
uint32_t bootCount = 0;
const char* resetWhy = "";

const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_BROWNOUT: return "power dip (brownout)";
    case ESP_RST_PANIC:    return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog (froze)";
    case ESP_RST_SW:       return "software restart";
    case ESP_RST_EXT:      return "reset button";
    case ESP_RST_USB:      return "USB";
    default:               return "other";
  }
}

void countBoot() {
  resetWhy = resetReasonName(esp_reset_reason());
  prefs.begin("ftimer", false);
  bootCount = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", bootCount);
  prefs.end();
  Serial.printf("Start #%lu, reason: %s\n", (unsigned long)bootCount, resetWhy);
}

void loadRuns() {
  File f = LittleFS.open(RUNS_FILE, "r");
  if (!f) return;
  RunsHeader h;
  if (f.read((uint8_t*)&h, sizeof h) == sizeof h && h.magic == RUNS_MAGIC && h.ver == RUNS_VER &&
      h.runSize == sizeof(Run) && h.count <= MAX_RUNS &&
      f.read((uint8_t*)runs, h.count * sizeof(Run)) == h.count * sizeof(Run)) {
    nRuns = h.count;
    nextRunId = h.nextId;
    for (int i = 0; i < nRuns; i++) runs[i].name[NAME_LEN] = 0;   // never trust a string from flash
    Serial.printf("Loaded %u runs from flash\n", nRuns);
  } else {
    Serial.println("Runs file unreadable, starting empty");
  }
  f.close();
}

// Write to a temp file first and then swap it in, so a power cut mid-write can't
// destroy the saved runs.
void saveRuns() {
  runsDirty = false;
  if (!fsOk) return;
  File f = LittleFS.open("/runs.tmp", "w");
  if (!f) return;
  RunsHeader h = { RUNS_MAGIC, RUNS_VER, (uint8_t)sizeof(Run), nRuns, nextRunId };
  bool ok = f.write((uint8_t*)&h, sizeof h) == sizeof h &&
            f.write((uint8_t*)runs, nRuns * sizeof(Run)) == nRuns * sizeof(Run);
  f.close();
  if (ok) {
    LittleFS.remove(RUNS_FILE);
    LittleFS.rename("/runs.tmp", RUNS_FILE);
  }
}

// ============================ WEB ===============================

void sendJson(const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

String stateJson() {
  uint32_t now = millis();
  uint32_t durMs = (uint32_t)cfg.durationS * 1000;
  uint32_t rem = durMs;
  if (state == ST_RUNNING) {
    uint32_t el = now - runStart;
    rem = el >= durMs ? 0 : durMs - el;
  }

  uint32_t el = state == ST_RUNNING ? now - runStart : 0;

  String j;
  // leaderboard: each player's best valid run, fastest first
  Player lb[MAX_PLAYERS];
  uint8_t nLb = 0;
  uint32_t bestMs = 0;
  for (int i = 0; i < nRuns; i++) {
    const Run& r = runs[i];
    if (r.invalid) continue;
    if (bestMs == 0 || r.ms < bestMs) bestMs = r.ms;
    if (!r.name[0]) continue;
    int k = 0;
    while (k < nLb && strcasecmp(lb[k].name, r.name) != 0) k++;   // "tim" and "Tim" are the same player
    if (k == nLb) {
      if (nLb >= MAX_PLAYERS) continue;   // leaderboard full
      strcpy(lb[k].name, r.name);
      lb[k].best = r.ms;
      lb[k].runs = 0;
      nLb++;
    }
    lb[k].runs++;
    if (r.ms < lb[k].best) lb[k].best = r.ms;
  }
  for (int i = 1; i < nLb; i++) {   // sort by best time
    Player p = lb[i];
    int k = i;
    while (k > 0 && lb[k - 1].best > p.best) { lb[k] = lb[k - 1]; k--; }
    lb[k] = p;
  }
  int shown = min((int)nRuns, (int)MAX_RESULTS);

  j.reserve(600 + (shown + nLb) * 56);
  j += "{\"box\":"; j += BOX_NUMBER;
  j += ",\"up\":"; j += millis() / 1000;
  j += ",\"boots\":"; j += bootCount;
  j += ",\"why\":\""; j += resetWhy; j += "\"";
  j += ",\"clients\":"; j += WiFi.softAPgetStationNum();
  j += ",\"gap\":"; j += maxLoopGapMs;
  j += ",\"gapwhy\":\""; for (const char* c = maxLoopWhy; *c; c++) if (*c != '"' && *c != '\\') j += *c; j += "\"";
  j += ",\"gapat\":"; j += maxLoopAtS;
  j += ",\"slow\":"; j += slowLoops;
  j += ",\"caught\":"; j += pulsesCaught;
  static const char* const MODE_NAMES[] = {"shot", "gate", "start", "finish"};
  j += ",\"mode\":\""; j += MODE_NAMES[cfg.mode];
  j += "\",\"st\":\""; j += stateName(state);
  j += "\",\"ready\":"; j += ready ? "true" : "false";
  j += ",\"sensor\":";  j += sensorRaw ? "true" : "false";
  j += ",\"rem\":";     j += rem;
  j += ",\"el\":";      j += el;
  j += ",\"goal\":";    j += scored ? "true" : "false";
  j += ",\"gt\":";      j += goalMs;
  j += ",\"best\":";    j += bestMs;
  j += ",\"res\":[";
  for (int i = 0; i < shown; i++) {   // newest first
    const Run& r = runs[nRuns - 1 - i];
    if (i) j += ',';
    j += "{\"id\":"; j += r.id; j += ",\"t\":"; j += r.ms;
    j += ",\"x\":"; j += r.invalid ? "true" : "false";
    j += ",\"n\":\""; j += r.name; j += "\"}";
  }
  j += "],\"runs\":"; j += nRuns;
  j += ",\"lb\":[";
  for (int i = 0; i < nLb; i++) {
    const Player& p = lb[i];
    if (i) j += ',';
    j += "{\"n\":\""; j += p.name; j += "\",\"t\":"; j += p.best; j += ",\"r\":"; j += p.runs; j += "}";
  }
  j += "],\"next\":\""; j += nextName;
  j += "\",\"run\":\""; j += runName; j += "\"";
  j += ",\"link\":{\"ok\":"; j += linkOk() ? "true" : "false";
  j += ",\"box\":"; j += peerBox;
  j += ",\"sensor\":"; j += peerSensor ? "true" : "false";
  j += ",\"standby\":"; j += peerStandby ? "true" : "false";
  j += ",\"rtt\":"; j += (int32_t)linkRtt;
  j += "}";
  j += ",\"dur\":";     j += durMs;
  j += ",\"max\":";     j += MAX_SHOT_SECONDS;
  j += ",\"gmax\":";    j += MAX_GATE_MIN;
  j += ",\"ev\":";      j += eventId;
  j += ",\"evt\":\"";   j += eventType;
  j += "\",\"set\":{\"dur\":"; j += cfg.durationS;
  j += ",\"ticks\":";   j += cfg.ticks ? "true" : "false";
  j += ",\"buzz\":";    j += cfg.buzzer ? "true" : "false";
  j += ",\"gmin\":";    j += cfg.gateMinS;
  j += "}}";
  return j;
}

void handleCmd() {
  noteUri();
  String c = server.arg("c");
  if (c == "start") {
    if (state != ST_RUNNING) startAttempt(millis());
  } else if (c == "arm") {
    if (state != ST_RUNNING) setArmed();
  } else if (c == "pause") {
    setIdle();
  } else if (c == "goal") {
    scoreGoal();
  } else if (c == "invalid") {
    toggleInvalid(server.arg("id").toInt());
  } else if (c == "boots") {   // reset the restart counter
    prefs.begin("ftimer", false);
    prefs.putUInt("boots", 0);
    prefs.end();
    bootCount = 0;
  } else if (c == "clear") {
    clearResults();
  } else if (c == "diagreset") {   // start measuring the loop again (e.g. at the start of a training)
    maxLoopGapMs = 0; maxLoopWhy[0] = 0; maxLoopAtS = 0; slowLoops = 0; pulsesCaught = 0;
  } else if (c == "restore") {   // undo "clear"
    restoreResults();
  } else if (c == "test") {
    playPattern(BEEP_TEST, 3);
  } else {
    server.send(400, "text/plain", "unknown command");
    return;
  }
  sendJson(stateJson());
}

void handleSettings() {
  noteUri();
  if (state == ST_RUNNING) {          // don't change the clock mid-attempt
    sendJson(stateJson());
    return;
  }
  if (server.hasArg("dur"))   cfg.durationS = constrain(server.arg("dur").toInt(), 1, (long)MAX_SHOT_SECONDS);
  if (server.hasArg("ticks")) cfg.ticks     = server.arg("ticks") == "1";
  if (server.hasArg("buzz"))  cfg.buzzer    = server.arg("buzz") == "1";
  if (server.hasArg("gmin"))  cfg.gateMinS  = constrain(server.arg("gmin").toInt(), 1, (long)MAX_GATE_MIN);
  if (server.hasArg("mode")) {
    String a = server.arg("mode");
    uint8_t m = a == "gate" ? MODE_GATE : a == "start" ? MODE_START : a == "finish" ? MODE_FINISH : MODE_SHOT;
    if (m != cfg.mode) {
      cfg.mode = m;
      resetLink();
      if (state != ST_IDLE) setArmed();   // start fresh in the new mode
    }
  }
  saveSettings();
  sendJson(stateJson());
}

// ============================ SETUP / LOOP ======================

void setup() {
  Serial.begin(115200);

  pinMode(PIN_SENSOR, SENSOR_USE_INTERNAL_PULLUP ? INPUT_PULLUP : INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  for (int i = 0; i < 7; i++) pinMode(PIN_SEG[i], OUTPUT);

  buzzerWrite(false);
  digitalWrite(PIN_LED, HIGH);
  loadSettings();
  countBoot();
  fsOk = LittleFS.begin(true);   // the very first start formats the storage (takes a few seconds)
  if (fsOk) {
    if (!LittleFS.exists(RUNS_FILE) && LittleFS.exists("/runs.tmp")) LittleFS.rename("/runs.tmp", RUNS_FILE);
    loadRuns();
  } else {
    Serial.println("No flash storage: runs won't survive a restart");
  }
  displaySelfTest();

  encPrev = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), onSensorEdge, CHANGE);

  String ssid = "FootballTimer";
  if (BOX_NUMBER > 1) ssid += BOX_NUMBER;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid.c_str(), AP_PASS, WIFI_CHANNEL);
  // Many SuperMini boards have a weak antenna design and drop Wi-Fi at full power.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  // radio link to the other box (two-box mode)
  rxQ = xQueueCreate(16, sizeof(RxItem));
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(onLinkRecv);
    addPeer(BCAST);
  } else {
    Serial.println("ESP-NOW failed: two-box mode won't work");
  }

  server.on("/", HTTP_GET, [] { noteUri();   // no-store: after a firmware update the phone must not keep the old page
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Content-Encoding", "gzip");   // a third of the size: the box is busy for a shorter time
    server.send_P(200, "text/html", (const char*)PAGE_GZ, PAGE_GZ_LEN);
  });
  server.on("/state", HTTP_GET, [] { noteUri(); sendJson(stateJson()); });
  // home-screen app: icons and the web app manifest
  auto icon = [](const uint8_t* png, size_t len) {
    server.sendHeader("Cache-Control", "max-age=86400");
    server.send_P(200, "image/png", (const char*)png, len);
  };
  server.on("/icon-180.png", HTTP_GET, [icon] { noteUri(); icon(ICON_180, ICON_180_LEN); });
  server.on("/apple-touch-icon.png", HTTP_GET, [icon] { noteUri(); icon(ICON_180, ICON_180_LEN); });
  server.on("/icon-192.png", HTTP_GET, [icon] { noteUri(); icon(ICON_192, ICON_192_LEN); });
  server.on("/favicon.ico", HTTP_GET, [icon] { noteUri(); icon(ICON_192, ICON_192_LEN); });
  server.on("/icon-512.png", HTTP_GET, [icon] { noteUri(); icon(ICON_512, ICON_512_LEN); });
  server.on("/logo.png", HTTP_GET, [icon] { noteUri(); icon(LOGO, LOGO_LEN); });
  server.on("/manifest.json", HTTP_GET, [] { noteUri();
    String name = BOX_NUMBER > 1 ? "Football Timer " + String(BOX_NUMBER) : String("Football Timer");
    String m = "{\"name\":\"" + name + "\",\"short_name\":\"Timer" + (BOX_NUMBER > 1 ? " " + String(BOX_NUMBER) : String("")) +
               "\",\"start_url\":\"/\",\"display\":\"standalone\",\"background_color\":\"#4E2F75\",\"theme_color\":\"#4E2F75\","
               "\"icons\":[{\"src\":\"/icon-192.png\",\"sizes\":\"192x192\",\"type\":\"image/png\",\"purpose\":\"any maskable\"},"
               "{\"src\":\"/icon-512.png\",\"sizes\":\"512x512\",\"type\":\"image/png\",\"purpose\":\"any maskable\"}]}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/manifest+json", m);
  });
  server.on("/cmd", HTTP_POST, handleCmd);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/name", HTTP_POST, [] { noteUri();   // next runner; allowed while someone is running
    cleanName(server.arg("n"), nextName);
    sendJson(stateJson());
  });
  // Captive portal: the DNS server sends every name to the box, so the phone's "is there
  // internet?" check (captive.apple.com, connectivitycheck.gstatic.com, msftconnecttest.com)
  // lands here. It gets a redirect instead of the answer it expects, so the phone decides
  // this network needs a sign-in page and opens the timer by itself.
  // Any other URL ends up here too: back to the main page.
  server.onNotFound([] { noteUri();
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
    server.sendHeader("Cache-Control", "no-store");
    server.send(302, "text/plain", "");
  });
  server.begin();
  dnsServer.start(53, "*", WiFi.softAPIP());
  // http://timer.local (box 1), http://timer2.local (box 2), ... as an easy address to type
  String host = BOX_NUMBER > 1 ? "timer" + String(BOX_NUMBER) : String("timer");
  if (MDNS.begin(host.c_str())) MDNS.addService("http", "tcp", 80);

  clearStart = millis();
  setArmed();
  Serial.printf("Box %d: Wi-Fi \"%s\" up. Open http://%s or http://%s.local\n", BOX_NUMBER, ssid.c_str(),
                WiFi.softAPIP().toString().c_str(), host.c_str());
}

// The web server forgets the address once a request is done, so handlers note it here.
static char webUri[24] = "";
void noteUri() { strlcpy(webUri, server.uri().c_str(), sizeof webUri); }

// Diagnostics: each part of the loop is timed, so a slow loop can name its cause.
static char loopWhy[40];        // slowest part of the loop that just ran
static uint32_t loopWhyMs = 0;
static inline void stepDone(uint32_t since, const char* why) {
  uint32_t d = millis() - since;
  if (d > loopWhyMs) { loopWhyMs = d; strlcpy(loopWhy, why, sizeof loopWhy); }
}

void loop() {
  uint32_t loopAt = millis();
  if (lastLoopAt) {
    uint32_t gap = loopAt - lastLoopAt;
    if (gap >= SLOW_LOOP_MS) slowLoops++;
    if (gap > maxLoopGapMs) {
      maxLoopGapMs = gap;
      maxLoopAtS = loopAt / 1000;
      // the part that took most of the gap; otherwise the Wi-Fi system held the chip
      strlcpy(maxLoopWhy, loopWhyMs * 2 >= gap ? loopWhy : "wifi", sizeof maxLoopWhy);
      Serial.printf("slowest loop so far: %lu ms (%s, longest part %lu ms)\n", (unsigned long)gap, maxLoopWhy, (unsigned long)loopWhyMs);
    }
  }
  lastLoopAt = loopAt;
  loopWhyMs = 0;
  uint32_t t = millis();
  handleLink(millis());                                stepDone(t, "link");
  t = millis();
  if (cfg.mode == MODE_FINISH) updateFinish(millis());
  else updateLogic();                                  stepDone(t, "logic");
  // Save between runs, never while the clock runs: writing flash takes a moment
  // and would make the finish time late.
  t = millis();
  if (runsDirty && state != ST_RUNNING) saveRuns();    stepDone(t, "save");
  t = millis();
  updateBuzzer();
  updateDisplay();                                     stepDone(t, "display");
  t = millis();
  dnsServer.processNextRequest();                      stepDone(t, "dns");
  t = millis();
  webUri[0] = 0;
  server.handleClient();
  if (millis() - t > loopWhyMs) {                      // name the page or file it was sending
    char why[32];
    snprintf(why, sizeof why, "web:%s", webUri);
    stepDone(t, why);
  }
}
