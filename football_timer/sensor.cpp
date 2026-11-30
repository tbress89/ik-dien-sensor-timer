#include "sensor.h"
#include <esp_timer.h>

bool sensorRaw = false;
uint32_t detectStart = 0;
int64_t detectStartUs = 0;
uint32_t clearStart = 0;
uint32_t pulsesCaught = 0;

static volatile int64_t sensorFallUs = 0;   // set by the interrupt the moment the beam breaks
static volatile int64_t sensorRiseUs = 0;   // set by the interrupt the moment the beam clears again
static volatile uint32_t sensorFalls = 0;   // counts every break, so a short one between two loops isn't lost
static uint32_t seenFalls = 0;
static bool sensorPulse = false;            // a whole pass (break + clear) happened between two loops
static uint32_t lastReadAt = 0;

// The interrupt notes the exact moment the beam breaks, so the time doesn't depend on
// how busy the main loop is (the web server can hold it up for a few ms).
static void IRAM_ATTR onSensorEdge() {
  int64_t t = esp_timer_get_time();
  if (digitalRead(PIN_SENSOR) == LOW) {
    sensorFallUs = t;
    sensorFalls = sensorFalls + 1;
  } else {
    sensorRiseUs = t;
  }
}

void sensorBegin() {
  pinMode(PIN_SENSOR, SENSOR_USE_INTERNAL_PULLUP ? INPUT_PULLUP : INPUT);
}

void sensorAttach() {
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), onSensorEdge, CHANGE);
}

// A fast player can break the beam for only 10-30 ms. If the loop is busy (the web
// server sends the page, flash is written) the whole pass can fall between two looks
// at the pin. The interrupt saw it anyway, so we take it from there.
bool sensorDetected(uint32_t now) {
  return sensorPulse || (sensorRaw && now - detectStart >= TRIGGER_STABLE_MS);
}

void readSensor(uint32_t now) {
  bool raw = digitalRead(PIN_SENSOR) == LOW;   // NPN output pulls LOW on detection
  noInterrupts();
  int64_t fall = sensorFallUs, rise = sensorRiseUs;
  uint32_t falls = sensorFalls;
  interrupts();
  bool newFall = falls != seenFalls;
  seenFalls = falls;
  sensorPulse = false;
  int64_t t = esp_timer_get_time();

  if (raw && !sensorRaw) {
    // The interrupt's moment, however long the loop was busy; "now" only if it missed the edge.
    detectStartUs = (newFall && fall) ? fall : t;
    detectStart = (uint32_t)(detectStartUs / 1000);
  } else if (!raw && !sensorRaw && newFall && rise > fall && t - fall < 1000000 &&
             rise - fall >= (int64_t)TRIGGER_STABLE_MS * 1000) {
    // blocked and clear again since the last look: a whole pass we would have missed
    detectStartUs = fall;
    detectStart = (uint32_t)(fall / 1000);
    clearStart = (uint32_t)(rise / 1000);
    sensorPulse = true;
    pulsesCaught++;
  }
  if (!raw && sensorRaw) {
    clearStart = now;
    // seen blocked last time, but too briefly to count yet, and now it's over
    if (lastReadAt - detectStart < TRIGGER_STABLE_MS && rise > fall &&
        rise - fall >= (int64_t)TRIGGER_STABLE_MS * 1000) {
      clearStart = (uint32_t)(rise / 1000);
      sensorPulse = true;
      pulsesCaught++;
    }
  }
  sensorRaw = raw;
  lastReadAt = now;
}
