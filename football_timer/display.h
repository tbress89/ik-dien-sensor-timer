#pragma once
// The 1-digit 7-segment display and the onboard LED.
#include "config.h"

void displayBegin();       // set up the pins, LED off
void displaySelfTest();    // lights a, b, c ... g one after another (to check the wiring)
void updateDisplay();      // call every loop
