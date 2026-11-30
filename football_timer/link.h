#pragma once
// Two boxes: the radio link (ESP-NOW) between the start box and the finish box.
#include "config.h"

extern uint8_t peerBox;       // number of the other box
extern bool peerSensor;       // start box: is the finish box's sensor blocked?
extern bool peerStandby;      // finish box: the start box is in standby, so we are too
extern int64_t linkRtt;       // start box: round trip of the best clock sample, us
extern bool finReady;         // finish box: sensor has been clear long enough for the next finish
extern uint32_t finAckAt;     // finish box: when the start box last confirmed a finish

void linkBegin();             // after Wi-Fi is up
bool linkOk();
void resetLink();             // forget the other box (when the mode changes)
void handleLink(uint32_t now);    // call every loop
void updateFinish(uint32_t now);  // call every loop on the finish box (instead of updateLogic)
