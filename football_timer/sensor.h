#pragma once
// The E18-D80NK sensor: is something in front of it, and since when exactly.
#include "config.h"

extern bool sensorRaw;          // true = sensor sees something (as of the last readSensor)
extern uint32_t detectStart;    // when the current/last pass started, ms
extern int64_t detectStartUs;   // the same moment in microseconds, from the interrupt
extern uint32_t clearStart;     // when the sensor last became clear, ms
extern uint32_t pulsesCaught;   // diagnostics: passes only the interrupt saw

void sensorBegin();             // set up the pin
void sensorAttach();            // start the interrupt
void readSensor(uint32_t now);  // call once per loop, before sensorDetected()
bool sensorDetected(uint32_t now);
