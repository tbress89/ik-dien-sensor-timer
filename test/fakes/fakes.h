#pragma once
// What the tests can do with the fake hardware.
#include <cstdint>
#include <vector>

extern int64_t fakeNowUs;        // the clock, in microseconds: move it forward to let time pass
extern bool fakeSerialEcho;      // true = print the box's serial messages (for debugging a test)

void fakeSetPin(int pin, int level);   // change a pin; its interrupt fires immediately
void fakeSetMilliVolts(int pin, uint32_t mv);   // the voltage an analog pin reads

struct FakeSent { uint8_t mac[6]; std::vector<uint8_t> data; };
extern std::vector<FakeSent> fakeSent;  // every radio message the box sent
void fakeRadioReceive(const uint8_t mac[6], const void* data, int len);  // a message arrives now
