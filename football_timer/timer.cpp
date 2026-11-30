#include "timer.h"
#include <esp_timer.h>
#include "settings.h"
#include "sensor.h"
#include "buzzer.h"
#include "results.h"
#include "knob.h"
#include "link.h"

State state = ST_IDLE;
bool ready = false;
uint32_t runStart = 0;
int64_t runStartUs = 0;
uint32_t doneAt = 0;
bool scored = false;
uint32_t goalMs = 0;

uint32_t eventId = 0;
const char* eventType = "";

char nextName[NAME_LEN + 1] = "";
char runName[NAME_LEN + 1] = "";

static uint32_t lastTickSec = 99;
static bool gateLeft = false;   // gate: sensor has been clear since the start (player went through)

const char* stateName(State s) {
  switch (s) {
    case ST_IDLE:    return "idle";
    case ST_ARMED:   return "armed";
    case ST_RUNNING: return "running";
    default:         return "done";
  }
}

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

void finishRun(uint32_t ms) {   // gate / two boxes: save the run
  state = ST_DONE;
  doneAt = millis();
  addRun(ms, runName);
  Serial.printf("gate time: %lu ms (%s)\n", (unsigned long)ms, runName[0] ? runName : "no name");
  fireEvent("finish");
  playPattern(BEEP_FINISH, 2);
}

// Shot clock: the coach saw a goal and tapped Goal on the phone. Stop the clock
// without the time-up horn.
void scoreGoal() {
  if (state != ST_RUNNING || cfg.mode != MODE_SHOT) return;
  goalMs = millis() - runStart;
  scored = true;
  state = ST_DONE;
  doneAt = millis();
  stopBuzzer();              // cut off a tick that may be beeping
  fireEvent("goal");
}

static void finishAttempt() {   // shot clock: time is up
  state = ST_DONE;
  doneAt = millis();
  scored = false;
  fireEvent("timeout");
  playPattern(BEEP_TIMEOUT, 1);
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
        if (cfg.mode == MODE_GATE) {   // two boxes: the finish comes from the other box (link.cpp)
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
