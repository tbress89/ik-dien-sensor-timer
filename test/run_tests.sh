#!/bin/sh
# Builds the timer code for the Mac with fake hardware and runs the tests.
# Usage (from anywhere):  test/run_tests.sh
set -e
cd "$(dirname "$0")/.."
OUT="${TMPDIR:-/tmp}/football_timer_tests"
# Built as a battery box (HAS_BATTERY=1), so the battery code is tested too.
c++ -std=c++17 -Wall -Wextra -O1 -DHAS_BATTERY=1 \
  -Itest/fakes -Ifootball_timer \
  football_timer/sensor.cpp football_timer/timer.cpp football_timer/results.cpp \
  football_timer/settings.cpp football_timer/buzzer.cpp football_timer/knob.cpp \
  football_timer/link.cpp football_timer/battery.cpp test/fakes/fakes.cpp test/test_timing.cpp \
  -o "$OUT"
"$OUT"
