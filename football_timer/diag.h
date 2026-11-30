#pragma once
// Diagnostics for the Device card: restarts, and how long the box looked away from the sensor.
#include "config.h"

extern uint32_t bootCount;      // how often the box started
extern const char* resetWhy;    // why it last started, in words
extern uint32_t maxLoopGapMs;   // longest time the loop didn't look at the sensor
extern char maxLoopWhy[40];     // what the box was doing then, e.g. "web:/" or "save"
extern uint32_t maxLoopAtS;     // when it happened (seconds since start)
extern uint32_t slowLoops;      // loops that took longer than 50 ms

void countBoot();               // once, at start-up
void resetBootCount();
void resetLoopStats();          // "Reset measurements" on the phone

// Time the main loop: call diagLoopBegin() first, then diagStep() after each part.
void diagLoopBegin();
void diagStep(uint32_t since, const char* why);
