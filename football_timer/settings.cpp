#include "settings.h"
#include <Preferences.h>

Settings cfg;

static Preferences prefs;

void loadSettings() {
  prefs.begin("ftimer", true);
  cfg.durationS = prefs.getUChar("dur", 5);
  cfg.ticks     = prefs.getBool("ticks", true);
  cfg.buzzer    = prefs.getBool("buzz", true);
  cfg.mode      = prefs.getUChar("mode", MODE_SHOT);
  cfg.gateMinS  = prefs.getUChar("gmin", 3);
  prefs.end();
  if (cfg.durationS < 1 || cfg.durationS > MAX_SHOT_SECONDS) cfg.durationS = 5;
  if (cfg.mode > MODE_FINISH) cfg.mode = MODE_SHOT;
  if (cfg.gateMinS < 1 || cfg.gateMinS > MAX_GATE_MIN) cfg.gateMinS = 3;
}

void saveSettings() {
  prefs.begin("ftimer", false);
  prefs.putUChar("dur", cfg.durationS);
  prefs.putBool("ticks", cfg.ticks);
  prefs.putBool("buzz", cfg.buzzer);
  prefs.putUChar("mode", cfg.mode);
  prefs.putUChar("gmin", cfg.gateMinS);
  prefs.end();
}
