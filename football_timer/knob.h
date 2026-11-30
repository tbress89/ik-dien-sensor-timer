#pragma once
// The rotary knob on the box: turn = seconds, press = standby / ready, hold = start by hand.
#include "config.h"

extern uint32_t adjustAt;     // last time the knob was turned (0 = not recently)

void knobBegin();             // set up the pins
void knobAttach();            // start the interrupts
void handleInputs(uint32_t now);
uint8_t& knobSetting();       // shot clock seconds, or the gate's minimum time
uint8_t knobMax();
