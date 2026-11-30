#include "battery.h"

int16_t batteryPct = -1;
uint16_t batteryMv = 0;

static uint32_t lastReadAt = 0;
static float smoothMv = 0;

// Voltage -> charge for a typical 18650 Li-ion cell at a small load (the box uses ~150 mA).
// The curve is flat in the middle, so the percentage there moves slowly; that's the cell,
// not the measurement.
static const uint16_t CURVE_MV[]  = {3300, 3500, 3610, 3690, 3730, 3770, 3800, 3840, 3870, 3910,
                                     3950, 3980, 4020, 4080, 4110, 4150, 4200};
static const uint8_t  CURVE_PCT[] = {   0,    3,    5,   10,   15,   20,   30,   40,   50,   60,
                                        70,   75,   80,   85,   90,   95,  100};
static const int CURVE_N = sizeof(CURVE_MV) / sizeof(CURVE_MV[0]);

int batteryPercent(uint16_t mv) {
  if (mv <= CURVE_MV[0]) return 0;
  if (mv >= CURVE_MV[CURVE_N - 1]) return 100;
  int i = 1;
  while (mv > CURVE_MV[i]) i++;
  // straight line between the two nearest points of the curve
  return CURVE_PCT[i - 1] + (int)(mv - CURVE_MV[i - 1]) * (CURVE_PCT[i] - CURVE_PCT[i - 1]) /
                            (CURVE_MV[i] - CURVE_MV[i - 1]);
}

void batteryBegin() {
  if (!HAS_BATTERY) return;
  analogSetPinAttenuation(PIN_BATTERY, ADC_11db);   // measures up to ~2.5 V: the divider gives at most 2.1 V
  lastReadAt = 0;
  updateBattery(millis());
}

void updateBattery(uint32_t now) {
  if (!HAS_BATTERY) return;
  if (lastReadAt && now - lastReadAt < 2000) return;
  lastReadAt = now;
  // Average a few readings: the Wi-Fi radio makes the voltage dip for a moment when it sends.
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_BATTERY);
  float mv = sum / 8.0f * BATTERY_DIVIDER;
  smoothMv = smoothMv == 0 ? mv : smoothMv * 0.8f + mv * 0.2f;   // calm the number down
  batteryMv = (uint16_t)(smoothMv + 0.5f);
  batteryPct = batteryPercent(batteryMv);
}
