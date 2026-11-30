// Automatic tests for the timer, run on the Mac with fake hardware (see fakes/).
// Each test sets up a situation (who breaks the beam when, how busy the box is) and
// checks what the timer makes of it. Run them with:  test/run_tests.sh
#include <cstdio>
#include <vector>
#include "fakes/fakes.h"
#include "config.h"
#include "settings.h"
#include "sensor.h"
#include "timer.h"
#include "results.h"
#include "link.h"
#include "buzzer.h"
#include "battery.h"

// ---------------- a tiny test framework ----------------
static int checks = 0, failures = 0;
static const char* currentTest = "";
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
  printf("  FAIL %s (%s:%d): %s\n", currentTest, __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { checks++; long long va = (long long)(a), vb = (long long)(b); if (va != vb) { failures++; \
  printf("  FAIL %s (%s:%d): %s == %lld, expected %lld\n", currentTest, __FILE__, __LINE__, #a, va, vb); } } while (0)
struct TestCase { const char* name; void (*fn)(); };
static std::vector<TestCase>& allTests() { static std::vector<TestCase> t; return t; }
struct Register { Register(const char* n, void (*f)()) { allTests().push_back({n, f}); } };
#define TEST(name) static void name(); static Register reg_##name(#name, name); static void name()

// ---------------- driving the box ----------------
// One pass of the box's main loop (the parts that matter for timing).
static void loopOnce() {
  handleLink(millis());
  if (cfg.mode == MODE_FINISH) updateFinish(millis());
  else updateLogic();
  updateBuzzer();
}
static void wait(uint32_t ms) { fakeNowUs += (int64_t)ms * 1000; }   // time passes, the loop doesn't run
static void waitUs(int64_t us) { fakeNowUs += us; }
static void run(uint32_t ms, uint32_t every = 1) {                    // the loop runs every `every` ms
  for (uint32_t t = 0; t < ms; t += every) { wait(every); loopOnce(); }
}
static void beam(bool blocked) { fakeSetPin(PIN_SENSOR, blocked ? LOW : HIGH); }
static void pass(uint32_t holdMs) { beam(true); run(holdMs); beam(false); }   // someone runs through
static bool buzzerOn() { return digitalRead(PIN_BUZZER) == (BUZZER_ACTIVE_HIGH ? HIGH : LOW); }

// A box that's been on a while, in this mode, ready for the next player.
static void fresh(Mode m, uint8_t gateMin = 3, uint8_t seconds = 5) {
  beam(false);
  setIdle();
  resetLink();
  cfg.mode = m;
  cfg.gateMinS = gateMin;
  cfg.durationS = seconds;
  cfg.ticks = true;
  cfg.buzzer = true;
  nRuns = 0;
  nextName[0] = 0;
  run(1500);
  setArmed();
  run(20);
}

// =====================================================================
// Sensor: when does a pass count, and at which moment
// =====================================================================

TEST(ready_only_after_sensor_clear_for_1s) {
  fresh(MODE_GATE);
  setIdle();
  pass(20);
  setArmed();
  run(900);
  CHECK(!ready);
  run(150);
  CHECK(ready);
}

TEST(glitch_shorter_than_5ms_is_ignored) {
  fresh(MODE_GATE);
  beam(true); wait(1); loopOnce(); wait(2); beam(false);   // 3 ms
  run(100);
  CHECK_EQ(state, ST_ARMED);
  beam(true); wait(3); beam(false);                         // 3 ms between two loops
  run(100);
  CHECK_EQ(state, ST_ARMED);
}

TEST(start_time_is_the_moment_of_the_break_even_when_the_box_is_busy) {
  fresh(MODE_GATE);
  wait(30);                         // the loop is busy
  int64_t breakAt = fakeNowUs;
  beam(true);
  wait(170);                        // ... for 170 ms more
  loopOnce();
  run(10);
  CHECK_EQ(state, ST_RUNNING);
  CHECK_EQ(runStartUs, breakAt);    // not the moment the loop noticed
}

TEST(finish_time_is_the_moment_of_the_break_even_when_the_box_is_busy) {
  fresh(MODE_GATE);
  int64_t start = fakeNowUs;
  pass(40);
  run(5000);
  int64_t fin = fakeNowUs;
  beam(true);
  wait(250);                         // a phone loads the page: the loop is away for 250 ms
  loopOnce();
  run(10);
  beam(false);
  CHECK_EQ(state, ST_DONE);
  CHECK_EQ(runs[0].ms, (fin - start + 500) / 1000);
}

TEST(quick_pass_between_two_loops_still_counts) {
  fresh(MODE_GATE);
  int64_t start = fakeNowUs;
  pass(40);
  run(3500);
  uint32_t caughtBefore = pulsesCaught;
  // the box is busy: 200 ms between two loops, and the player passes in 6 ms
  wait(50);
  int64_t fin = fakeNowUs;
  beam(true); wait(6); beam(false); wait(144);
  loopOnce();
  CHECK_EQ(state, ST_DONE);
  CHECK_EQ(nRuns, 1);
  CHECK_EQ(runs[0].ms, (fin - start + 500) / 1000);
  CHECK_EQ(pulsesCaught, caughtBefore + 1);
}

TEST(quick_pass_seen_once_but_over_before_5ms_still_counts) {
  fresh(MODE_GATE);
  int64_t breakAt = fakeNowUs;
  beam(true); wait(1); loopOnce();   // the loop sees it, but only 1 ms long so far
  wait(6); beam(false);              // 7 ms in all
  wait(3); loopOnce();
  CHECK_EQ(state, ST_RUNNING);
  CHECK_EQ(runStartUs, breakAt);
}

// =====================================================================
// Gate: the sensor is the start and the finish
// =====================================================================

TEST(gate_measures_time_between_two_breaks) {
  fresh(MODE_GATE);
  int64_t start = fakeNowUs;
  pass(40);
  CHECK_EQ(state, ST_RUNNING);
  CHECK_EQ(runStartUs, start);
  run(5713 - 40);
  pass(40);
  CHECK_EQ(state, ST_DONE);
  CHECK_EQ(nRuns, 1);
  CHECK_EQ(runs[0].ms, 5713);
  CHECK(strcmp(eventType, "finish") == 0);
}

TEST(gate_rounds_to_the_nearest_millisecond) {
  fresh(MODE_GATE);
  waitUs(400);
  pass(40);                          // start at x.4 ms
  run(5713 - 40);
  waitUs(200);
  pass(40);                          // finish 5713.2 ms later
  CHECK_EQ(runs[0].ms, 5713);
  fresh(MODE_GATE);
  pass(40);
  run(5713 - 40);
  waitUs(600);
  pass(40);                          // 5713.6 ms
  CHECK_EQ(runs[0].ms, 5714);
}

TEST(gate_ignores_a_pass_within_the_minimum_time) {
  fresh(MODE_GATE, 3);
  pass(40);
  run(2500);
  pass(40);                          // 2.5 s: too soon, someone walked past
  CHECK_EQ(state, ST_RUNNING);
  CHECK_EQ(nRuns, 0);
  run(1500);
  pass(40);                          // 4.1 s
  CHECK_EQ(state, ST_DONE);
  CHECK_EQ(runs[0].ms, 40 + 2500 + 40 + 1500);
}

TEST(gate_player_standing_in_the_beam_does_not_finish) {
  fresh(MODE_GATE, 3);
  beam(true);
  run(4000);                         // starts, then stays in front of the sensor
  CHECK_EQ(state, ST_RUNNING);
  beam(false); run(100);             // steps out for 100 ms only
  beam(true); run(50);
  CHECK_EQ(state, ST_RUNNING);       // the sensor must be clear 300 ms first
  beam(false); run(400);
  pass(40);
  CHECK_EQ(state, ST_DONE);
}

TEST(gate_shows_the_result_then_gets_ready_again) {
  fresh(MODE_GATE);
  pass(40); run(5000); pass(40);
  CHECK_EQ(state, ST_DONE);
  run(4400);
  CHECK_EQ(state, ST_DONE);
  run(200);
  CHECK_EQ(state, ST_ARMED);
}

TEST(gate_cancels_after_10_minutes) {
  fresh(MODE_GATE);
  pass(40);
  uint32_t ev = eventId;
  run(600000, 50);
  CHECK_EQ(state, ST_ARMED);
  CHECK(strcmp(eventType, "cancel") == 0);
  CHECK_EQ(eventId, ev + 1);
  CHECK_EQ(nRuns, 0);
}

TEST(gate_saves_the_runner_name) {
  fresh(MODE_GATE);
  strcpy(nextName, "Lena");
  pass(40);
  strcpy(nextName, "Tim");           // the next runner is entered while Lena runs
  run(5000); pass(40);
  CHECK(strcmp(runs[0].name, "Lena") == 0);
}

// =====================================================================
// Shot clock
// =====================================================================

TEST(shot_clock_time_up_after_the_seconds) {
  fresh(MODE_SHOT, 3, 5);
  pass(40);
  CHECK_EQ(state, ST_RUNNING);
  run(4900);
  CHECK_EQ(state, ST_RUNNING);
  run(150);
  CHECK_EQ(state, ST_DONE);
  CHECK(!scored);
  CHECK(strcmp(eventType, "timeout") == 0);
  CHECK(buzzerOn());                 // the horn
}

TEST(shot_clock_goal_stops_the_clock_without_horn) {
  fresh(MODE_SHOT, 3, 5);
  pass(40);
  run(2300 - 40);
  scoreGoal();
  CHECK_EQ(state, ST_DONE);
  CHECK(scored);
  CHECK_EQ(goalMs, 2300);
  CHECK(strcmp(eventType, "goal") == 0);
  run(3000);
  CHECK(!buzzerOn());
  CHECK(strcmp(eventType, "goal") == 0);   // no time-up afterwards
}

TEST(shot_clock_beeps_on_the_last_3_seconds) {
  fresh(MODE_SHOT, 3, 5);
  pass(40);
  run(1990 - 40);
  CHECK(!buzzerOn());
  run(20);                           // 2.01 s: 3 seconds left
  CHECK(buzzerOn());
  fresh(MODE_SHOT, 3, 5);
  cfg.ticks = false;
  pass(40);
  run(2010 - 40);
  CHECK(!buzzerOn());
}

TEST(shot_clock_gets_ready_again_after_2_5s) {
  fresh(MODE_SHOT, 3, 2);
  pass(40); run(2000);
  CHECK_EQ(state, ST_DONE);
  run(2600);
  CHECK_EQ(state, ST_ARMED);
}

TEST(goal_button_does_nothing_in_gate_mode) {
  fresh(MODE_GATE);
  pass(40); run(1000);
  scoreGoal();
  CHECK_EQ(state, ST_RUNNING);
}

// =====================================================================
// Results: leaderboard, Invalid, Clear + Undo, names
// =====================================================================

static uint32_t lastId() { return runs[nRuns - 1].id; }

TEST(leaderboard_best_valid_run_per_player) {
  nRuns = 0;
  addRun(12340, "Tim");
  addRun(11870, "Lena");
  addRun(13020, "");                 // no name: counts for the best time, not the leaderboard
  addRun(12900, "tim");              // the same player as "Tim"
  addRun(11000, "Lena");
  toggleInvalid(lastId());           // ... but this one was invalid
  Player lb[MAX_PLAYERS];
  uint8_t n;
  uint32_t best;
  buildLeaderboard(lb, n, best);
  CHECK_EQ(n, 2);
  CHECK(strcmp(lb[0].name, "Lena") == 0);
  CHECK_EQ(lb[0].best, 11870);
  CHECK_EQ(lb[0].runs, 1);
  CHECK(strcmp(lb[1].name, "Tim") == 0);
  CHECK_EQ(lb[1].best, 12340);
  CHECK_EQ(lb[1].runs, 2);
  CHECK_EQ(best, 11870);
  toggleInvalid(lastId());           // Undo: valid again
  buildLeaderboard(lb, n, best);
  CHECK_EQ(lb[0].best, 11000);
}

TEST(box_keeps_the_last_200_runs) {
  nRuns = 0;
  addRun(1000, "A");
  uint32_t firstId = lastId();
  for (int i = 1; i < 205; i++) addRun(1000 + i, "A");
  CHECK_EQ(nRuns, MAX_RUNS);
  CHECK_EQ(runs[0].id, firstId + 5);           // the 5 oldest dropped off
  CHECK_EQ(runs[MAX_RUNS - 1].ms, 1204);
}

TEST(clear_can_be_undone_within_a_minute) {
  nRuns = 0;
  addRun(5000, "A"); addRun(6000, "B"); addRun(7000, "C");
  clearResults();
  CHECK_EQ(nRuns, 0);
  wait(30000);
  restoreResults();
  CHECK_EQ(nRuns, 3);
  CHECK_EQ(runs[2].ms, 7000);
}

TEST(clear_cannot_be_undone_after_a_new_run) {
  nRuns = 0;
  addRun(5000, "A"); addRun(6000, "B");
  clearResults();
  addRun(8000, "C");
  restoreResults();
  CHECK_EQ(nRuns, 1);
  CHECK_EQ(runs[0].ms, 8000);
}

TEST(clear_cannot_be_undone_after_a_minute) {
  nRuns = 0;
  addRun(5000, "A");
  clearResults();
  wait(61000);
  restoreResults();
  CHECK_EQ(nRuns, 0);
}

static String clean(const char* s) {
  static char out[NAME_LEN + 1];
  cleanName(String(s), out);
  return String(out);
}
#define CHECK_NAME(in, expected) CHECK(strcmp(clean(in).c_str(), expected) == 0)

TEST(names_are_cleaned_but_keep_their_letters) {
  CHECK_NAME("José", "José");
  CHECK_NAME("  Tim  ", "Tim");
  CHECK_NAME("A\"B<c>&d\\e", "ABcde");                 // nothing that breaks the page
  CHECK_NAME("Ééééééééé", "Éééééééé");                 // 9 x 2 bytes: 8 fit in 16 bytes
  CHECK_NAME("abcdefghijklmnoé", "abcdefghijklmno");   // never half a letter
  CHECK_NAME("🏃🏃🏃🏃🏃", "🏃🏃🏃🏃");                       // 4-byte emoji: 4 fit
  CHECK_NAME("Line\nbreak", "Linebreak");
}

// =====================================================================
// Two boxes: clock sync and finishes over the radio
// =====================================================================

// The radio message, byte for byte as the boxes send it (must match link.cpp).
struct __attribute__((packed)) Msg {
  uint32_t magic;
  uint8_t type, box, flags;
  uint16_t seq;
  int64_t t1, t2, t3;
};
static const uint32_t MAGIC = 0x4B4E4C46;
enum { PING = 1, PONG, FIN, ACK };
static const uint8_t FINISH_MAC[6] = {2, 2, 2, 2, 2, 2};

// The simulated finish box: its clock runs `offsetUs` ahead of ours, and a message takes
// `delayUs` each way (+ `extraBackUs` on the way back, when the air is busy).
static int64_t offsetUs = 123456789, delayUs = 1500, extraBackUs = 0;
static size_t seenSent = 0;
static int pongs = 0;

static void answerPings() {
  while (seenSent < fakeSent.size()) {
    const auto& s = fakeSent[seenSent++];
    if (s.data.size() != sizeof(Msg)) continue;
    Msg m;
    memcpy(&m, s.data.data(), sizeof m);
    if (m.type != PING) continue;
    int64_t back = delayUs + ((pongs++ % 2) ? extraBackUs : 0);
    Msg r = {MAGIC, PONG, 1, 0, m.seq, m.t1, m.t1 + delayUs + offsetUs, m.t1 + delayUs + offsetUs + 200};
    fakeNowUs = m.t1 + delayUs + 200 + back;   // the answer arrives now
    fakeRadioReceive(FINISH_MAC, &r, sizeof r);
  }
}
static void runLinked(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t++) { wait(1); loopOnce(); answerPings(); }
}
// The finish box saw its beam break at this moment (on the start box's clock).
static void finishBeamAt(int64_t startClockUs, uint16_t seq) {
  Msg f = {MAGIC, FIN, 1, 0, seq, 0, startClockUs + offsetUs, 0};
  fakeRadioReceive(FINISH_MAC, &f, sizeof f);
}

static void freshTwoBoxes() {
  fresh(MODE_START, 3);
  seenSent = fakeSent.size();
  runLinked(1500);
}

TEST(two_boxes_get_ready_only_with_the_finish_box) {
  fresh(MODE_START, 3);
  run(1500);
  CHECK(!linkOk());
  CHECK(!ready);
  freshTwoBoxes();
  CHECK(linkOk());
  CHECK(ready);
  CHECK_EQ(peerBox, 1);
}

TEST(two_boxes_measure_time_across_different_clocks) {
  extraBackUs = 0;
  freshTwoBoxes();
  int64_t start = fakeNowUs;
  pass(40);
  CHECK_EQ(state, ST_RUNNING);
  runLinked(5000);
  finishBeamAt(start + 5713000, 7);
  loopOnce();
  CHECK_EQ(state, ST_DONE);
  CHECK_EQ(nRuns, 1);
  CHECK_EQ(runs[0].ms, 5713);
}

TEST(two_boxes_sync_ignores_slow_answers) {
  extraBackUs = 15000;               // every other answer is 15 ms late
  freshTwoBoxes();
  int64_t start = fakeNowUs;
  pass(40);
  runLinked(5000);
  finishBeamAt(start + 5713000, 8);
  loopOnce();
  CHECK_EQ(runs[0].ms, 5713);        // the quickest round trips are used
  extraBackUs = 0;
}

TEST(two_boxes_count_a_repeated_finish_once) {
  freshTwoBoxes();
  int64_t start = fakeNowUs;
  pass(40);
  runLinked(5000);
  finishBeamAt(start + 5000000, 9);
  finishBeamAt(start + 5000000, 9);  // the finish box repeats until it hears ACK
  loopOnce();
  CHECK_EQ(nRuns, 1);
  bool acked = false;
  for (const auto& s : fakeSent) {
    Msg m;
    memcpy(&m, s.data.data(), sizeof m);
    if (m.type == ACK && m.seq == 9) acked = true;
  }
  CHECK(acked);
}

TEST(two_boxes_ignore_a_finish_within_the_minimum_time) {
  freshTwoBoxes();
  int64_t start = fakeNowUs;
  pass(40);
  runLinked(1000);
  finishBeamAt(start + 1000000, 10);  // 1 s: someone walked past the finish
  loopOnce();
  CHECK_EQ(state, ST_RUNNING);
  CHECK_EQ(nRuns, 0);
}

// =====================================================================
// Battery (18650 cell)
// =====================================================================

TEST(battery_percentage_follows_the_li_ion_curve) {
  CHECK_EQ(batteryPercent(4250), 100);   // above full (just off the charger)
  CHECK_EQ(batteryPercent(4200), 100);
  CHECK_EQ(batteryPercent(3870), 50);
  CHECK_EQ(batteryPercent(3730), 15);
  CHECK_EQ(batteryPercent(3300), 0);
  CHECK_EQ(batteryPercent(3000), 0);     // below empty: the charger's protection cuts off soon
  CHECK_EQ(batteryPercent(3890), 55);    // between two points: in between
  int prev = -1;
  bool rising = true;
  for (int mv = 3000; mv <= 4300; mv += 5) {
    int p = batteryPercent(mv);
    if (p < prev || p < 0 || p > 100) rising = false;
    prev = p;
  }
  CHECK(rising);                         // more volts never means less charge
}

TEST(battery_is_measured_through_the_divider_and_smoothed) {
  fakeSetMilliVolts(PIN_BATTERY, 1955);  // the pin sees half the cell: 3.91 V
  batteryBegin();
  CHECK_EQ(batteryMv, 3910);
  CHECK_EQ(batteryPct, 60);
  fakeSetMilliVolts(PIN_BATTERY, 1800);  // a sudden dip to 3.60 V (the radio sends) ...
  wait(2000);
  updateBattery(millis());
  CHECK(batteryMv > 3800);               // ... only moves the number a little
  wait(1000);
  updateBattery(millis());               // and it measures only every 2 s
  uint16_t mv = batteryMv;
  wait(500);
  updateBattery(millis());
  CHECK_EQ(batteryMv, mv);
}

// ---------------------------------------------------------------------

int main() {
  sensorBegin();     // the parts of setup() that matter here
  buzzerBegin();
  sensorAttach();
  linkBegin();
  for (const auto& t : allTests()) {
    currentTest = t.name;
    int before = failures;
    t.fn();
    printf("%s %s\n", failures == before ? "ok  " : "FAIL", t.name);
  }
  printf("\n%zu tests, %d checks, %d failed\n", allTests().size(), checks, failures);
  return failures ? 1 : 0;
}
