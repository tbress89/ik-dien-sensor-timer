#pragma once
// The 18650 cell (HAS_BATTERY boxes): its voltage and how full it is.
#include "config.h"

extern int16_t batteryPct;    // 0-100, or -1 when this box has no battery to measure
extern uint16_t batteryMv;    // cell voltage in millivolts (0 = not measured yet)

void batteryBegin();
void updateBattery(uint32_t now);   // call every loop; measures every 2 s

// How full a Li-ion cell is at this voltage (resting, small load), 0-100.
int batteryPercent(uint16_t mv);
