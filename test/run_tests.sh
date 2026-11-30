#!/bin/sh
# Builds the timer code for the Mac with fake hardware and runs the tests.
# Usage (from anywhere):  test/run_tests.sh
set -e
cd "$(dirname "$0")/.."
OUT="${TMPDIR:-/tmp}/football_timer_tests"
c++ -std=c++17 -Wall -Wextra -O1 \
  -Itest/fakes -Ifootball_timer \
  football_timer/sensor.cpp football_timer/timer.cpp football_timer/results.cpp \
  football_timer/settings.cpp football_timer/buzzer.cpp football_timer/knob.cpp \
  football_timer/link.cpp test/fakes/fakes.cpp test/test_timing.cpp \
  -o "$OUT"
"$OUT"
