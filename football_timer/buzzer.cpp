#include "buzzer.h"
#include "settings.h"

static Beep pattern[6];
static uint8_t patLen = 0, patIdx = 0;
static bool patOn = false;
static uint32_t patT = 0;

static void buzzerWrite(bool on) {
  if (!cfg.buzzer) on = false;
  digitalWrite(PIN_BUZZER, (on == BUZZER_ACTIVE_HIGH) ? HIGH : LOW);
}

void buzzerBegin() {
  pinMode(PIN_BUZZER, OUTPUT);
  buzzerWrite(false);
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

void stopBuzzer() {
  patIdx = patLen;
  buzzerWrite(false);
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
