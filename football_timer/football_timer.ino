/*
  Football Timer — ESP32-C3 SuperMini
  -----------------------------------
  Modes (pick one on the phone page):
    Shot clock  A player dribbles past the E18-D80NK sensor -> a countdown starts.
                Score before it hits zero.
    Gate        The sensor is the start AND the finish line. First pass starts the
                clock, the next pass stops it. Good for a run around a cone and back.
    Two boxes   One box is the start, a second box is the finish (sprints, one-way
                courses). The boxes talk by radio (ESP-NOW); the phone connects to
                the start box.

  On the box:
    - 1-digit 7-segment display: countdown (shot clock) / seconds counting up and
      the final time digit by digit (gate)
    - Rotary encoder: turn = shot clock seconds (1-60) or gate minimum time (1-9),
      press = standby / ready, hold 1 s = start by hand (for testing)
  On the phone:
    - Join the Wi-Fi "FootballTimer" (or scan the sticker): the timer opens by itself
    - Mode, live clock, settings, results, sound

  Board:  "ESP32C3 Dev Module" (esp32 by Espressif), USB CDC On Boot: Enabled
  No extra libraries needed.

  The code, one job per file:
    config.h     pins, parts and timings: the things you might change
    settings     settings saved in flash (seconds, mode, sounds)
    sensor       the sensor and its interrupt: exactly when the beam broke
    timer        shot clock and gate: ready, start, finish
    results      runs, leaderboard, saving them in flash
    link         two boxes: the radio link and clock sync
    knob         the rotary knob
    buzzer       beeps
    display      the 7-segment display and the LED
    web          the box's Wi-Fi and the phone page
    battery      the 18650 cell's charge (battery boxes, see BATTERY.md)
    diag         restart count and loop timing for the Device card
    page.h       the phone page (run tools/make_page.py after editing it)
*/

#include "config.h"
#include "settings.h"
#include "sensor.h"
#include "timer.h"
#include "results.h"
#include "link.h"
#include "knob.h"
#include "buzzer.h"
#include "display.h"
#include "web.h"
#include "diag.h"
#include "battery.h"

void setup() {
  Serial.begin(115200);

  sensorBegin();
  buzzerBegin();
  displayBegin();
  knobBegin();
  loadSettings();
  countBoot();
  resultsBegin();
  batteryBegin();
  displaySelfTest();

  knobAttach();
  sensorAttach();

  wifiBegin();
  linkBegin();   // radio link to the other box (two-box mode), needs the Wi-Fi up
  webBegin();

  clearStart = millis();
  setArmed();
  printWelcome();
}

void loop() {
  diagLoopBegin();
  uint32_t t = millis();
  handleLink(millis());                                diagStep(t, "link");
  t = millis();
  if (cfg.mode == MODE_FINISH) updateFinish(millis());
  else updateLogic();                                  diagStep(t, "logic");
  // Save between runs, never while the clock runs: writing flash takes a moment
  // and would make the finish time late.
  t = millis();
  if (runsDirty && state != ST_RUNNING) saveRuns();    diagStep(t, "save");
  t = millis();
  updateBuzzer();
  updateDisplay();                                     diagStep(t, "display");
  t = millis();
  updateBattery(millis());                             diagStep(t, "battery");
  webLoop();                                           // times itself ("dns", "web:/...")
}
