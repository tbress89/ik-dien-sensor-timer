#pragma once
// The box's own Wi-Fi and the phone page: captive portal, timer.local, the page and its
// status and buttons.
#include "config.h"

void wifiBegin();   // start the box's Wi-Fi (before the radio link to the other box)
void webBegin();    // web server, captive portal and timer.local
void webLoop();     // call every loop: answers the phones
void printWelcome(); // "Box 2: Wi-Fi ... up" on the USB serial port
