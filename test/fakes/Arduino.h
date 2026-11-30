#pragma once
// A fake Arduino for the tests: just enough to compile the timer code on a Mac.
// Time, pins and interrupts are controlled by the test (see fakes.cpp).
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <strings.h>
#include <string>
#include <algorithm>

#define IRAM_ATTR
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 3

using std::min;
using std::max;
template <class T> T constrain(T x, T lo, T hi) { return x < lo ? lo : x > hi ? hi : x; }

uint32_t millis();
void delay(uint32_t ms);
int digitalRead(int pin);
void digitalWrite(int pin, int level);
void pinMode(int pin, int mode);
inline int digitalPinToInterrupt(int pin) { return pin; }
void attachInterrupt(int pin, void (*isr)(), int mode);
inline void noInterrupts() {}
#define ADC_11db 3
inline void analogSetPinAttenuation(int, int) {}
uint32_t analogReadMilliVolts(int pin);   // the test sets the voltage with fakeSetMilliVolts
inline void interrupts() {}

class String {
 public:
  String() {}
  String(const char* c) : s(c) {}
  unsigned length() const { return (unsigned)s.size(); }
  char operator[](unsigned i) const { return s[i]; }
  const char* c_str() const { return s.c_str(); }
 private:
  std::string s;
};

struct FakeSerial {
  void printf(const char* fmt, ...);
  void println(const char* s);
};
extern FakeSerial Serial;

// FreeRTOS queue, as used by the radio link
typedef void* QueueHandle_t;
#define pdTRUE 1
QueueHandle_t xQueueCreate(int length, int itemSize);
int xQueueSend(QueueHandle_t q, const void* item, int wait);
int xQueueReceive(QueueHandle_t q, void* item, int wait);
