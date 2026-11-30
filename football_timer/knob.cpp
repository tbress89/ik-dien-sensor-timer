#include "knob.h"
#include <esp_timer.h>
#include "settings.h"
#include "buzzer.h"
#include "timer.h"

uint32_t adjustAt = 0;

static volatile uint8_t encPrev = 3;
static volatile int8_t encAcc = 0;
static volatile int16_t encSteps = 0;

static bool btnDown = false;
static bool btnLongFired = false;
static uint32_t btnChangeAt = 0;
static uint32_t btnDownAt = 0;
static bool adjustPending = false;   // settings changed but not saved yet

// Valid quadrature transitions: +1 / -1, invalid (bounce) = 0
static const int8_t ENC_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static void IRAM_ATTR onEncoder() {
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

void knobBegin() {
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
}

void knobAttach() {
  encPrev = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), onEncoder, CHANGE);
}

// The knob sets the countdown in shot clock mode and the minimum time in gate mode.
uint8_t& knobSetting() {
  return gateLike() ? cfg.gateMinS : cfg.durationS;
}
uint8_t knobMax() { return gateLike() ? MAX_GATE_MIN : MAX_SHOT_SECONDS; }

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
