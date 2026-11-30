#include "link.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_timer.h>
#include "settings.h"
#include "sensor.h"
#include "buzzer.h"
#include "timer.h"

// The start box calls (PING) every 300 ms; the finish box answers (PONG). From the
// timestamps the start box works out the difference between the two clocks, like NTP.
// When the finish beam breaks, the finish box sends that moment (FIN) until the start box
// confirms it (ACK). So a lost message only delays the result, it never changes the time.

static const uint32_t LINK_MAGIC = 0x4B4E4C46;   // "FLNK": ignore radio messages from anything else

// Radio message between the start box and the finish box. Times are esp_timer microseconds
// on the clock of the box that wrote them.
enum MsgType : uint8_t { MSG_PING = 1, MSG_PONG, MSG_FIN, MSG_ACK };
struct __attribute__((packed)) LinkMsg {
  uint32_t magic;
  uint8_t type, box, flags;   // flags bit 0 = finish box sensor blocked, bit 1 = start box in standby
  uint16_t seq;
  int64_t t1, t2, t3;
};
struct RxItem { LinkMsg m; uint8_t mac[6]; int64_t at; };

uint8_t peerBox = 0;
bool peerSensor = false;
bool peerStandby = false;
int64_t linkRtt = 0;
bool finReady = false;
uint32_t finAckAt = 0;

static QueueHandle_t rxQ;     // radio messages, handed from the Wi-Fi task to loop()
static const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t peerMac[6];
static bool havePeer = false;
static uint32_t lastHeardAt = 0;
// start box: clock sync with the finish box
struct SyncSample { int64_t rtt, offset; };
static SyncSample syncs[8];
static uint8_t nSync = 0, syncIdx = 0;
static int64_t clockOffset = 0;   // finish clock minus start clock, in us
static uint32_t lastPingAt = 0;
static uint16_t pingSeq = 0;
static uint16_t lastFinSeq = 0xFFFF;
// finish box
static bool finPending = false;   // a finish was sent but not confirmed yet
static uint16_t finSeq = 0;
static int64_t finAtUs = 0;
static uint32_t finFirstAt = 0, finSentAt = 0;

static void onLinkRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len != sizeof(LinkMsg)) return;
  RxItem it;
  it.at = esp_timer_get_time();          // arrival time, as early as possible
  memcpy(&it.m, data, sizeof(LinkMsg));
  if (it.m.magic != LINK_MAGIC) return;
  memcpy(it.mac, info->src_addr, 6);
  xQueueSend(rxQ, &it, 0);
}

static void sendMsg(const uint8_t* mac, uint8_t type, uint16_t seq, int64_t t1, int64_t t2, int64_t t3, uint8_t flags) {
  LinkMsg m = {LINK_MAGIC, type, (uint8_t)BOX_NUMBER, flags, seq, t1, t2, t3};
  esp_now_send(mac, (const uint8_t*)&m, sizeof m);
}

static void addPeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;              // the channel we're on
  p.ifidx = WIFI_IF_AP;
  p.encrypt = false;
  esp_now_add_peer(&p);
}

void linkBegin() {
  rxQ = xQueueCreate(16, sizeof(RxItem));
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(onLinkRecv);
    addPeer(BCAST);
  } else {
    Serial.println("ESP-NOW failed: two-box mode won't work");
  }
}

bool linkOk() { return havePeer && millis() - lastHeardAt < LINK_LOST_MS; }

// Stick with one other box; switch to a new one only after the old one has been gone a while.
static bool acceptPeer(const uint8_t* mac) {
  if (havePeer && memcmp(mac, peerMac, 6) == 0) return true;
  if (havePeer && millis() - lastHeardAt < 3 * LINK_LOST_MS) return false;
  memcpy(peerMac, mac, 6);
  havePeer = true;
  addPeer(mac);
  nSync = 0;
  return true;
}

void resetLink() {
  havePeer = false;
  nSync = 0;
  finPending = false;
  finReady = false;
  peerStandby = false;
}

static void remoteFinish(int64_t tUs) {   // start box: finish moment, already on our clock
  if (state != ST_RUNNING || cfg.mode != MODE_START) return;
  int64_t us = tUs - runStartUs;
  if (us < (int64_t)cfg.gateMinS * 1000000) return;   // too soon: someone walked past the finish
  finishRun((uint32_t)((us + 500) / 1000));
}

void handleLink(uint32_t now) {
  RxItem it;
  while (xQueueReceive(rxQ, &it, 0) == pdTRUE) {
    const LinkMsg& m = it.m;
    if (cfg.mode == MODE_START) {
      if (m.type == MSG_PONG && acceptPeer(it.mac)) {
        lastHeardAt = now;
        peerBox = m.box;
        peerSensor = m.flags & 1;
        // t1 = we sent, t2 = finish received, t3 = finish answered, it.at = we received
        int64_t rtt = (it.at - m.t1) - (m.t3 - m.t2);
        if (rtt >= 0 && rtt < 50000) {
          syncs[syncIdx] = {rtt, ((m.t2 - m.t1) + (m.t3 - it.at)) / 2};
          syncIdx = (syncIdx + 1) % 8;
          if (nSync < 8) nSync++;
          int b = 0;   // trust the quickest round trip of the last 8: least delay, best estimate
          for (int i = 1; i < nSync; i++) if (syncs[i].rtt < syncs[b].rtt) b = i;
          clockOffset = syncs[b].offset;
          linkRtt = syncs[b].rtt;
        }
      } else if (m.type == MSG_FIN && havePeer && memcmp(it.mac, peerMac, 6) == 0) {
        lastHeardAt = now;
        sendMsg(peerMac, MSG_ACK, m.seq, 0, 0, 0, 0);
        if (m.seq != lastFinSeq) {     // the finish box repeats until we confirm; count it once
          lastFinSeq = m.seq;
          if (nSync) remoteFinish(m.t2 - clockOffset);
        }
      }
    } else if (cfg.mode == MODE_FINISH) {
      if (m.type == MSG_PING && acceptPeer(it.mac)) {
        lastHeardAt = now;
        peerBox = m.box;
        peerStandby = m.flags & 2;
        sendMsg(peerMac, MSG_PONG, m.seq, m.t1, it.at, esp_timer_get_time(), sensorRaw ? 1 : 0);
      } else if (m.type == MSG_ACK && havePeer && memcmp(it.mac, peerMac, 6) == 0 && finPending && m.seq == finSeq) {
        finPending = false;
        finAckAt = now;
        playPattern(BEEP_START, 1);
      }
    }
  }

  if (cfg.mode == MODE_START && now - lastPingAt >= PING_EVERY_MS) {
    lastPingAt = now;
    sendMsg(BCAST, MSG_PING, pingSeq++, esp_timer_get_time(), 0, 0, state == ST_IDLE ? 2 : 0);
  }
}

// Finish box: no clock, no results. It only watches its beam and tells the start box.
void updateFinish(uint32_t now) {
  readSensor(now);
  bool detected = sensorDetected(now);
  uint32_t clearFor = sensorRaw ? 0 : now - clearStart;
  if (peerStandby && linkOk()) finReady = false;   // start box in standby: don't send finishes
  else if (!finReady && !sensorRaw && clearFor >= FINISH_REARM_MS) finReady = true;
  if (finReady && detected && linkOk()) {
    finReady = false;
    finSeq++;
    finAtUs = detectStartUs;
    finPending = true;
    finFirstAt = now;
    finSentAt = 0;
  }
  if (finPending) {
    if (now - finFirstAt > 3000) finPending = false;   // start box never confirmed: give up
    else if (finSentAt == 0 || now - finSentAt >= 40) {
      sendMsg(peerMac, MSG_FIN, finSeq, 0, finAtUs, 0, 0);
      finSentAt = now;
    }
  }
}
