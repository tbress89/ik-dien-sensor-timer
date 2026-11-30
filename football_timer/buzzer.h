#pragma once
// Beeps on the box. Patterns play in the background, so the sensor and the web
// server keep running while it beeps.
#include "config.h"

struct Beep { uint16_t on, off; };   // ms on, then ms off

const Beep BEEP_START[]   = {{120, 0}};
const Beep BEEP_TICK[]    = {{60, 0}};
const Beep BEEP_TIMEOUT[] = {{1000, 0}};
const Beep BEEP_TEST[]    = {{80, 60}, {80, 60}, {300, 0}};
const Beep BEEP_ARMED[]   = {{40, 0}};
const Beep BEEP_CLICK[]   = {{8, 0}};
const Beep BEEP_FINISH[]  = {{100, 80}, {400, 0}};

void buzzerBegin();                          // set up the pin, buzzer off
void playPattern(const Beep* p, uint8_t n);  // at most 6 beeps
void stopBuzzer();                           // cut off whatever is beeping
void updateBuzzer();                         // call every loop
