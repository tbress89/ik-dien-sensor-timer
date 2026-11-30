#include "display.h"
#include "settings.h"
#include "timer.h"
#include "results.h"
#include "knob.h"
#include "link.h"

// Bits: 0=a 1=b 2=c 3=d 4=e 5=f 6=g
//    aaa
//   f   b
//    ggg
//   e   c
//    ddd

static const uint8_t DIGITS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static const uint8_t SEG_DASH  = 0x40;   // -
static const uint8_t SEG_P     = 0x73;   // P (paused)
static const uint8_t SEG_BLANK = 0x00;
static const uint8_t SEG_F     = 0x71;   // F (finish box: finish sent)
static const uint8_t SEG_G     = 0x3D;   // G (shot clock: goal)

static uint8_t shownSegs = 0xFF;

// On a battery box with a display, GPIO 8 drives segment a, so the LED can't show the state.
static const bool LED_FREE = !(HAS_BATTERY && HAS_DISPLAY);
static void setLed(bool on) { if (LED_FREE) digitalWrite(PIN_LED, on ? LOW : HIGH); }   // active LOW

static void showSegments(uint8_t segs) {
  if (!HAS_DISPLAY || segs == shownSegs) return;
  shownSegs = segs;
  for (int i = 0; i < 7; i++) {
    // common anode: LOW = segment on
    digitalWrite(PIN_SEG[i], (segs >> i) & 1 ? LOW : HIGH);
  }
}

void displayBegin() {
  if (LED_FREE) pinMode(PIN_LED, OUTPUT);
  if (HAS_DISPLAY) for (int i = 0; i < 7; i++) pinMode(PIN_SEG[i], OUTPUT);
  setLed(false);
}

void displaySelfTest() {
  if (!HAS_DISPLAY) return;
  for (int i = 0; i < 7; i++) {
    showSegments(1 << i);
    delay(150);
  }
  showSegments(0x7F);
  delay(400);
  showSegments(SEG_BLANK);
}

void updateDisplay() {
  uint32_t now = millis();
  bool blinkFast = (now / 150) % 2 == 0;
  bool blinkSlow = (now / 400) % 2 == 0;
  uint8_t segs;

  if (cfg.mode == MODE_FINISH) {
    // finish box: "F" just after a finish, "0" ready, "-" sensor blocked, blinking "-" = no start box
    if (finAckAt && now - finAckAt < 2000) segs = SEG_F;
    else if (!linkOk()) segs = blinkSlow ? SEG_DASH : SEG_BLANK;
    else if (peerStandby) segs = SEG_P;
    else segs = finReady ? DIGITS[0] : SEG_DASH;
    showSegments(segs);
    setLed(linkOk());
    return;
  }

  if (state != ST_RUNNING && adjustAt && now - adjustAt < ADJUST_SHOW_MS) {
    segs = blinkFast ? DIGITS[min(knobSetting(), (uint8_t)9)] : SEG_BLANK;   // setting seconds
  } else if (gateLike()) {
    switch (state) {
      case ST_IDLE:
        segs = SEG_P;
        break;
      case ST_ARMED:
        if (cfg.mode == MODE_START && !linkOk()) segs = blinkSlow ? SEG_DASH : SEG_BLANK;   // no finish box
        else segs = ready ? DIGITS[0] : SEG_DASH;               // "0" = ready to start
        break;
      case ST_RUNNING:
        segs = DIGITS[((now - runStart) / 1000) % 10];          // seconds counting up
        break;
      default: {  // ST_DONE: spell the whole seconds, e.g. 12.4 s -> "1", "2", pause
        char buf[8];
        int len = snprintf(buf, sizeof buf, "%lu", (unsigned long)(nRuns ? runs[nRuns - 1].ms / 1000 : 0));
        uint32_t p = (now - doneAt) % ((len + 1) * 650UL);
        int i = p / 650;
        segs = (i < len && p % 650 < 500) ? DIGITS[buf[i] - '0'] : SEG_BLANK;
        break;
      }
    }
  } else {
    switch (state) {
      case ST_IDLE:
        segs = SEG_P;
        break;
      case ST_ARMED:
        segs = ready ? DIGITS[min(cfg.durationS, (uint8_t)9)] : SEG_DASH;   // "-" = clear the sensor
        break;
      case ST_RUNNING: {
        uint32_t durMs = (uint32_t)cfg.durationS * 1000;
        uint32_t el = now - runStart;
        uint32_t rem = el >= durMs ? 0 : durMs - el;
        segs = DIGITS[min((uint32_t)9, (rem + 999) / 1000)];
        break;
      }
      default:  // ST_DONE
        if (scored) segs = SEG_G;                               // goal
        else segs = blinkSlow ? DIGITS[0] : SEG_BLANK;          // time up
        break;
    }
  }
  showSegments(segs);

  // onboard LED: solid while running, slow blink when ready
  bool led = state == ST_RUNNING || (state == ST_ARMED && ready && blinkSlow);
  setLed(led);
}
