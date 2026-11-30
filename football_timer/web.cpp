#include "web.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include "page.h"      // the page as you edit it (only used for the check below)
#include "page_gz.h"   // the same page, compressed: this is what the box sends
static_assert(sizeof(PAGE) - 1 == PAGE_SRC_LEN,
              "page.h changed: run  python3 tools/make_page.py  to update page_gz.h");
#include "icons.h"
#include "settings.h"
#include "timer.h"
#include "results.h"
#include "sensor.h"
#include "buzzer.h"
#include "link.h"
#include "diag.h"
#include "battery.h"

static WebServer server(80);
static DNSServer dnsServer;   // answers every name with the box's own address (captive portal)

// The web server forgets the address once a request is done, so handlers note it here
// for the loop diagnostics.
static char webUri[24] = "";
static void noteUri() { strlcpy(webUri, server.uri().c_str(), sizeof webUri); }

static String ssidName() {
  String ssid = "FootballTimer";
  if (BOX_NUMBER > 1) ssid += BOX_NUMBER;
  return ssid;
}
static String hostName() { return BOX_NUMBER > 1 ? "timer" + String(BOX_NUMBER) : String("timer"); }

static void sendJson(const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

static String stateJson() {
  uint32_t now = millis();
  uint32_t durMs = (uint32_t)cfg.durationS * 1000;
  uint32_t rem = durMs;
  if (state == ST_RUNNING) {
    uint32_t el = now - runStart;
    rem = el >= durMs ? 0 : durMs - el;
  }

  uint32_t el = state == ST_RUNNING ? now - runStart : 0;

  String j;
  Player lb[MAX_PLAYERS];
  uint8_t nLb;
  uint32_t bestMs;
  buildLeaderboard(lb, nLb, bestMs);
  int shown = min((int)nRuns, (int)MAX_RESULTS);

  j.reserve(600 + (shown + nLb) * 56);
  j += "{\"box\":"; j += BOX_NUMBER;
  j += ",\"up\":"; j += millis() / 1000;
  j += ",\"boots\":"; j += bootCount;
  j += ",\"why\":\""; j += resetWhy; j += "\"";
  j += ",\"clients\":"; j += WiFi.softAPgetStationNum();
  j += ",\"gap\":"; j += maxLoopGapMs;
  j += ",\"gapwhy\":\""; for (const char* c = maxLoopWhy; *c; c++) if (*c != '"' && *c != '\\') j += *c; j += "\"";
  j += ",\"gapat\":"; j += maxLoopAtS;
  j += ",\"slow\":"; j += slowLoops;
  j += ",\"caught\":"; j += pulsesCaught;
  j += ",\"bat\":"; j += batteryPct;      // -1 = no battery to measure (power bank)
  j += ",\"batmv\":"; j += batteryMv;
  static const char* const MODE_NAMES[] = {"shot", "gate", "start", "finish"};
  j += ",\"mode\":\""; j += MODE_NAMES[cfg.mode];
  j += "\",\"st\":\""; j += stateName(state);
  j += "\",\"ready\":"; j += ready ? "true" : "false";
  j += ",\"sensor\":";  j += sensorRaw ? "true" : "false";
  j += ",\"rem\":";     j += rem;
  j += ",\"el\":";      j += el;
  j += ",\"goal\":";    j += scored ? "true" : "false";
  j += ",\"gt\":";      j += goalMs;
  j += ",\"best\":";    j += bestMs;
  j += ",\"res\":[";
  for (int i = 0; i < shown; i++) {   // newest first
    const Run& r = runs[nRuns - 1 - i];
    if (i) j += ',';
    j += "{\"id\":"; j += r.id; j += ",\"t\":"; j += r.ms;
    j += ",\"x\":"; j += r.invalid ? "true" : "false";
    j += ",\"n\":\""; j += r.name; j += "\"}";
  }
  j += "],\"runs\":"; j += nRuns;
  j += ",\"lb\":[";
  for (int i = 0; i < nLb; i++) {
    const Player& p = lb[i];
    if (i) j += ',';
    j += "{\"n\":\""; j += p.name; j += "\",\"t\":"; j += p.best; j += ",\"r\":"; j += p.runs; j += "}";
  }
  j += "],\"next\":\""; j += nextName;
  j += "\",\"run\":\""; j += runName; j += "\"";
  j += ",\"link\":{\"ok\":"; j += linkOk() ? "true" : "false";
  j += ",\"box\":"; j += peerBox;
  j += ",\"sensor\":"; j += peerSensor ? "true" : "false";
  j += ",\"standby\":"; j += peerStandby ? "true" : "false";
  j += ",\"rtt\":"; j += (int32_t)linkRtt;
  j += "}";
  j += ",\"dur\":";     j += durMs;
  j += ",\"max\":";     j += MAX_SHOT_SECONDS;
  j += ",\"gmax\":";    j += MAX_GATE_MIN;
  j += ",\"ev\":";      j += eventId;
  j += ",\"evt\":\"";   j += eventType;
  j += "\",\"set\":{\"dur\":"; j += cfg.durationS;
  j += ",\"ticks\":";   j += cfg.ticks ? "true" : "false";
  j += ",\"buzz\":";    j += cfg.buzzer ? "true" : "false";
  j += ",\"gmin\":";    j += cfg.gateMinS;
  j += "}}";
  return j;
}

static void handleCmd() {
  noteUri();
  String c = server.arg("c");
  if (c == "start") {
    if (state != ST_RUNNING) startAttempt(millis());
  } else if (c == "arm") {
    if (state != ST_RUNNING) setArmed();
  } else if (c == "pause") {
    setIdle();
  } else if (c == "goal") {
    scoreGoal();
  } else if (c == "invalid") {
    toggleInvalid(server.arg("id").toInt());
  } else if (c == "boots") {   // reset the restart counter
    resetBootCount();
  } else if (c == "clear") {
    clearResults();
  } else if (c == "diagreset") {   // start measuring the loop again (e.g. at the start of a training)
    resetLoopStats();
  } else if (c == "restore") {   // undo "clear"
    restoreResults();
  } else if (c == "test") {
    playPattern(BEEP_TEST, 3);
  } else {
    server.send(400, "text/plain", "unknown command");
    return;
  }
  sendJson(stateJson());
}

static void handleSettings() {
  noteUri();
  if (state == ST_RUNNING) {          // don't change the clock mid-attempt
    sendJson(stateJson());
    return;
  }
  if (server.hasArg("dur"))   cfg.durationS = constrain(server.arg("dur").toInt(), 1, (long)MAX_SHOT_SECONDS);
  if (server.hasArg("ticks")) cfg.ticks     = server.arg("ticks") == "1";
  if (server.hasArg("buzz"))  cfg.buzzer    = server.arg("buzz") == "1";
  if (server.hasArg("gmin"))  cfg.gateMinS  = constrain(server.arg("gmin").toInt(), 1, (long)MAX_GATE_MIN);
  if (server.hasArg("mode")) {
    String a = server.arg("mode");
    uint8_t m = a == "gate" ? MODE_GATE : a == "start" ? MODE_START : a == "finish" ? MODE_FINISH : MODE_SHOT;
    if (m != cfg.mode) {
      cfg.mode = m;
      resetLink();
      if (state != ST_IDLE) setArmed();   // start fresh in the new mode
    }
  }
  saveSettings();
  sendJson(stateJson());
}

static void sendIcon(const uint8_t* png, size_t len) {
  server.sendHeader("Cache-Control", "max-age=86400");
  server.send_P(200, "image/png", (const char*)png, len);
}

void wifiBegin() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssidName().c_str(), AP_PASS, WIFI_CHANNEL);
  // Many SuperMini boards have a weak antenna design and drop Wi-Fi at full power.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
}

void webBegin() {
  server.on("/", HTTP_GET, [] { noteUri();   // no-store: after a firmware update the phone must not keep the old page
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Content-Encoding", "gzip");   // a third of the size: the box is busy for a shorter time
    server.send_P(200, "text/html", (const char*)PAGE_GZ, PAGE_GZ_LEN);
  });
  server.on("/state", HTTP_GET, [] { noteUri(); sendJson(stateJson()); });
  // home-screen app: icons and the web app manifest
  server.on("/icon-180.png", HTTP_GET, [] { noteUri(); sendIcon(ICON_180, ICON_180_LEN); });
  server.on("/apple-touch-icon.png", HTTP_GET, [] { noteUri(); sendIcon(ICON_180, ICON_180_LEN); });
  server.on("/icon-192.png", HTTP_GET, [] { noteUri(); sendIcon(ICON_192, ICON_192_LEN); });
  server.on("/favicon.ico", HTTP_GET, [] { noteUri(); sendIcon(ICON_192, ICON_192_LEN); });
  server.on("/icon-512.png", HTTP_GET, [] { noteUri(); sendIcon(ICON_512, ICON_512_LEN); });
  server.on("/logo.png", HTTP_GET, [] { noteUri(); sendIcon(LOGO, LOGO_LEN); });
  server.on("/manifest.json", HTTP_GET, [] { noteUri();
    String name = BOX_NUMBER > 1 ? "Football Timer " + String(BOX_NUMBER) : String("Football Timer");
    String m = "{\"name\":\"" + name + "\",\"short_name\":\"Timer" + (BOX_NUMBER > 1 ? " " + String(BOX_NUMBER) : String("")) +
               "\",\"start_url\":\"/\",\"display\":\"standalone\",\"background_color\":\"#4E2F75\",\"theme_color\":\"#4E2F75\","
               "\"icons\":[{\"src\":\"/icon-192.png\",\"sizes\":\"192x192\",\"type\":\"image/png\",\"purpose\":\"any maskable\"},"
               "{\"src\":\"/icon-512.png\",\"sizes\":\"512x512\",\"type\":\"image/png\",\"purpose\":\"any maskable\"}]}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/manifest+json", m);
  });
  server.on("/cmd", HTTP_POST, handleCmd);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/name", HTTP_POST, [] { noteUri();   // next runner; allowed while someone is running
    cleanName(server.arg("n"), nextName);
    sendJson(stateJson());
  });
  // Captive portal: the DNS server sends every name to the box, so the phone's "is there
  // internet?" check (captive.apple.com, connectivitycheck.gstatic.com, msftconnecttest.com)
  // lands here. It gets a redirect instead of the answer it expects, so the phone decides
  // this network needs a sign-in page and opens the timer by itself.
  // Any other URL ends up here too: back to the main page.
  server.onNotFound([] { noteUri();
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
    server.sendHeader("Cache-Control", "no-store");
    server.send(302, "text/plain", "");
  });
  server.begin();
  dnsServer.start(53, "*", WiFi.softAPIP());
  // http://timer.local (box 1), http://timer2.local (box 2), ... as an easy address to type
  if (MDNS.begin(hostName().c_str())) MDNS.addService("http", "tcp", 80);
}

void webLoop() {
  uint32_t t = millis();
  dnsServer.processNextRequest();                      diagStep(t, "dns");
  t = millis();
  webUri[0] = 0;
  server.handleClient();
  char why[32];                                        // name the page or file it was sending
  snprintf(why, sizeof why, "web:%s", webUri);
  diagStep(t, why);
}

void printWelcome() {
  Serial.printf("Box %d: Wi-Fi \"%s\" up. Open http://%s or http://%s.local\n", BOX_NUMBER, ssidName().c_str(),
                WiFi.softAPIP().toString().c_str(), hostName().c_str());
}
