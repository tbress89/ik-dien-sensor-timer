#pragma once
// The settings you change on the phone or with the knob, saved in flash.
#include "config.h"

struct Settings {
  uint8_t durationS = 5;
  bool ticks = true;     // beep on the last 3 seconds
  bool buzzer = true;    // buzzer on the device
  uint8_t mode = MODE_SHOT;
  uint8_t gateMinS = 3;  // gate: ignore the sensor this long after the start
};
extern Settings cfg;

void loadSettings();
void saveSettings();
