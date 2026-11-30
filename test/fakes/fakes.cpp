// The fake hardware behind the tests: a clock the test moves forward, pins the test
// sets, interrupts the test fires, and a radio that records what was sent.
#include "fakes.h"
#include "Arduino.h"
#include "esp_timer.h"
#include "esp_now.h"
#include "LittleFS.h"
#include <deque>
#include <vector>

FakeSerial Serial;
FakeFS LittleFS;

int64_t fakeNowUs = 1000000;   // start at 1 s, like a box that just booted
static int pinLevel[32];
static void (*pinIsr[32])() = {};
static bool pinsReady = false;
bool fakeSerialEcho = false;

static void initPins() {
  if (pinsReady) return;
  for (int& l : pinLevel) l = HIGH;   // inputs with pull-ups read HIGH: sensor clear, knob not pressed
  pinsReady = true;
}

uint32_t millis() { return (uint32_t)(fakeNowUs / 1000); }
int64_t esp_timer_get_time() { return fakeNowUs; }
void delay(uint32_t ms) { fakeNowUs += (int64_t)ms * 1000; }
int digitalRead(int pin) { initPins(); return pinLevel[pin]; }
void digitalWrite(int pin, int level) { initPins(); pinLevel[pin] = level; }
void pinMode(int, int) { initPins(); }
void attachInterrupt(int pin, void (*isr)(), int) { pinIsr[pin] = isr; }
static uint32_t pinMv[32];
uint32_t analogReadMilliVolts(int pin) { return pinMv[pin]; }
void fakeSetMilliVolts(int pin, uint32_t mv) { pinMv[pin] = mv; }

void fakeSetPin(int pin, int level) {
  initPins();
  if (pinLevel[pin] == level) return;
  pinLevel[pin] = level;
  if (pinIsr[pin]) pinIsr[pin]();   // the interrupt fires at the exact moment of the change
}

void FakeSerial::printf(const char* fmt, ...) {
  if (!fakeSerialEcho) return;
  va_list a;
  va_start(a, fmt);
  vprintf(fmt, a);
  va_end(a);
}
void FakeSerial::println(const char* s) { if (fakeSerialEcho) puts(s); }

// ---- FreeRTOS queue ----
struct FakeQueue { int size; std::deque<std::vector<uint8_t>> items; };
QueueHandle_t xQueueCreate(int, int itemSize) { return new FakeQueue{itemSize, {}}; }
int xQueueSend(QueueHandle_t q, const void* item, int) {
  auto* fq = (FakeQueue*)q;
  fq->items.emplace_back((const uint8_t*)item, (const uint8_t*)item + fq->size);
  return pdTRUE;
}
int xQueueReceive(QueueHandle_t q, void* item, int) {
  auto* fq = (FakeQueue*)q;
  if (fq->items.empty()) return 0;
  memcpy(item, fq->items.front().data(), fq->size);
  fq->items.pop_front();
  return pdTRUE;
}

// ---- ESP-NOW ----
static esp_now_recv_cb_t recvCb = nullptr;
std::vector<FakeSent> fakeSent;
esp_err_t esp_now_init() { return ESP_OK; }
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t cb) { recvCb = cb; return ESP_OK; }
esp_err_t esp_now_send(const uint8_t* mac, const uint8_t* data, size_t len) {
  FakeSent s;
  memcpy(s.mac, mac, 6);
  s.data.assign(data, data + len);
  fakeSent.push_back(s);
  return ESP_OK;
}
bool esp_now_is_peer_exist(const uint8_t*) { return false; }
esp_err_t esp_now_add_peer(const esp_now_peer_info_t*) { return ESP_OK; }

void fakeRadioReceive(const uint8_t mac[6], const void* data, int len) {
  esp_now_recv_info_t info = {};
  uint8_t src[6];
  memcpy(src, mac, 6);
  info.src_addr = src;
  if (recvCb) recvCb(&info, (const uint8_t*)data, len);
}
