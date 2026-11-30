#pragma once
// Everything you might want to change for your own box: pins, parts, timings.
#include <Arduino.h>

// Building more than one box? Give each its own number, so each makes its own Wi-Fi:
//   box 1 -> "FootballTimer", box 2 -> "FootballTimer2", box 3 -> "FootballTimer3" ...
// Change the number here before you upload to that box.
#ifndef BOX_NUMBER
#define BOX_NUMBER 1
#endif

const char* const AP_PASS = "goal12345";   // at least 8 characters

// ---- what's in this box ----
// HAS_BATTERY 1: runs on an 18650 cell with a TP4056 charger and a 5 V booster
//                (see BATTERY.md); the box measures the cell on GPIO 0 and shows it on the phone.
//             0: runs on a USB power bank (can't be measured).
// HAS_DISPLAY 1: the 7-segment display is fitted. 0: not fitted; the onboard LED shows the state.
// Build with e.g.  --build-property "compiler.cpp.extra_flags=-DBOX_NUMBER=2 -DHAS_BATTERY=1 -DHAS_DISPLAY=0"
#ifndef HAS_BATTERY
#define HAS_BATTERY 0
#endif
#ifndef HAS_DISPLAY
#define HAS_DISPLAY 1
#endif

// ---- pins (ESP32-C3 SuperMini) ----
const int PIN_SENSOR  = 3;               // E18-D80NK black wire (via divider)
const int PIN_BUZZER  = 4;               // buzzer module signal pin
const int PIN_LED     = 8;               // onboard blue LED (active LOW)
const int PIN_ENC_CLK = 10;              // encoder CLK
const int PIN_ENC_DT  = 2;               // encoder DT
const int PIN_ENC_SW  = 9;               // encoder SW (shared with the BOOT button)
const int PIN_BATTERY = 0;               // cell voltage via 100k / 100k divider (battery boxes only)

// 7-segment display, common anode: segment a, b, c, d, e, f, g.
// Every pin that can measure a voltage (GPIO 0-4) is in use, so on a battery box the cell
// takes GPIO 0 and segment a moves to GPIO 8, the onboard LED (which then follows segment a).
const int PIN_SEG[7] = {HAS_BATTERY ? 8 : 0, 1, 5, 6, 7, 20, 21};

// ---- battery (HAS_BATTERY boxes) ----
const float    BATTERY_DIVIDER   = 2.0;  // (100k + 100k) / 100k: the pin sees half the cell voltage
const uint8_t  BATTERY_LOW_PCT   = 15;   // the phone warns below this

// Otronic "Active Buzzer Module" beeps on HIGH  -> true
// TinyTronics "Active Buzzer Module 5V" beeps on LOW -> false
const bool BUZZER_ACTIVE_HIGH = true;

// false: you built the 10k / 20k voltage divider (default, safe)
// true : no divider, sensor has NO built-in pull-up (measured ~0V on black wire)
const bool SENSOR_USE_INTERNAL_PULLUP = false;

// Turning the knob goes the wrong way? Set this to true.
const bool ENCODER_REVERSE = false;

const uint8_t  MAX_SHOT_SECONDS  = 60;   // shot clock: 1..60 s (the 1-digit display shows 9 until it's below 10)
const uint8_t  MAX_GATE_MIN      = 9;    // gate: minimum time 1..9 s
const uint32_t TRIGGER_STABLE_MS = 5;    // sensor must see something this long
const uint32_t ARM_CLEAR_MS      = 1000; // sensor must be clear this long before it can trigger
const uint32_t REARM_DELAY_MS    = 2500; // after time up, wait this long, then get ready again
const uint32_t LONG_PRESS_MS     = 1000; // hold the knob this long = manual start
const uint32_t ADJUST_SHOW_MS    = 2000; // after turning the knob: blink, then save

// ---- gate mode ----
const uint32_t GATE_CLEAR_MS     = 300;  // after the start, the sensor must be clear this long before it can finish
const uint32_t GATE_MAX_MS       = 600000; // nobody came back after 10 min -> cancel
const uint32_t GATE_SHOW_MS      = 4500; // show the final time on the display this long, then get ready again
const uint8_t  MAX_RESULTS       = 10;   // the phone shows this many recent runs
const uint16_t MAX_RUNS          = 200;  // the box remembers this many runs (oldest drop off)
const uint8_t  MAX_PLAYERS       = 20;   // leaderboard size
const uint8_t  NAME_LEN          = 16;   // max bytes in a runner's name

// ---- two boxes ----
const uint8_t  WIFI_CHANNEL      = 1;    // both boxes must use the same channel for the radio link
const uint32_t PING_EVERY_MS     = 300;  // start box calls the finish box this often (also syncs the clocks)
const uint32_t LINK_LOST_MS      = 2000; // no answer this long = not connected
const uint32_t FINISH_REARM_MS   = 500;  // finish box: sensor must be clear this long before the next finish

// ---- modes ----
enum Mode : uint8_t { MODE_SHOT, MODE_GATE, MODE_START, MODE_FINISH };
