#include "diag.h"
#include <Preferences.h>
#include "sensor.h"

uint32_t bootCount = 0;
const char* resetWhy = "";
uint32_t maxLoopGapMs = 0;
char maxLoopWhy[40] = "";
uint32_t maxLoopAtS = 0;
uint32_t slowLoops = 0;

static const uint32_t SLOW_LOOP_MS = 50;
static uint32_t lastLoopAt = 0;
static char loopWhy[40];          // slowest part of the loop that just ran
static uint32_t loopWhyMs = 0;

static const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_BROWNOUT: return "power dip (brownout)";
    case ESP_RST_PANIC:    return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog (froze)";
    case ESP_RST_SW:       return "software restart";
    case ESP_RST_EXT:      return "reset button";
    case ESP_RST_USB:      return "USB";
    default:               return "other";
  }
}

void countBoot() {
  resetWhy = resetReasonName(esp_reset_reason());
  Preferences prefs;
  prefs.begin("ftimer", false);
  bootCount = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", bootCount);
  prefs.end();
  Serial.printf("Start #%lu, reason: %s\n", (unsigned long)bootCount, resetWhy);
}

void resetBootCount() {
  Preferences prefs;
  prefs.begin("ftimer", false);
  prefs.putUInt("boots", 0);
  prefs.end();
  bootCount = 0;
}

void resetLoopStats() {
  maxLoopGapMs = 0; maxLoopWhy[0] = 0; maxLoopAtS = 0; slowLoops = 0; pulsesCaught = 0;
}

// Each part of the loop is timed, so a slow loop can name its cause.
void diagStep(uint32_t since, const char* why) {
  uint32_t d = millis() - since;
  if (d > loopWhyMs) { loopWhyMs = d; strlcpy(loopWhy, why, sizeof loopWhy); }
}

void diagLoopBegin() {
  uint32_t loopAt = millis();
  if (lastLoopAt) {
    uint32_t gap = loopAt - lastLoopAt;
    if (gap >= SLOW_LOOP_MS) slowLoops++;
    if (gap > maxLoopGapMs) {
      maxLoopGapMs = gap;
      maxLoopAtS = loopAt / 1000;
      // the part that took most of the gap; otherwise the Wi-Fi system held the chip
      strlcpy(maxLoopWhy, loopWhyMs * 2 >= gap ? loopWhy : "wifi", sizeof maxLoopWhy);
      Serial.printf("slowest loop so far: %lu ms (%s, longest part %lu ms)\n", (unsigned long)gap, maxLoopWhy, (unsigned long)loopWhyMs);
    }
  }
  lastLoopAt = loopAt;
  loopWhyMs = 0;
}
