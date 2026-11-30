#include "results.h"
#include <LittleFS.h>

Run runs[MAX_RUNS];
uint16_t nRuns = 0;
bool runsDirty = false;

static uint32_t nextRunId = 1;

void addRun(uint32_t ms, const char* name) {
  if (nRuns == MAX_RUNS) {   // full: forget the oldest run
    memmove(runs, runs + 1, (MAX_RUNS - 1) * sizeof(Run));
    nRuns--;
  }
  Run& run = runs[nRuns++];
  run.id = nextRunId++;
  run.ms = ms;
  run.invalid = false;
  strcpy(run.name, name);
  runsDirty = true;
}

// Invalid runs stay in the list (crossed out) but don't count for the leaderboard.
// Tapping again makes the run valid again.
void toggleInvalid(uint32_t id) {
  for (int i = 0; i < nRuns; i++) {
    if (runs[i].id == id) {
      runs[i].invalid = !runs[i].invalid;
      runsDirty = true;
      Serial.printf("run %lu %s\n", (unsigned long)id, runs[i].invalid ? "invalid" : "valid again");
      return;
    }
  }
}

// Clearing keeps a copy in memory for a minute, so the phone can offer "Undo".
static const uint32_t UNDO_CLEAR_MS = 60000;
static Run clearedRuns[MAX_RUNS];
static uint16_t nCleared = 0;
static uint32_t clearedAt = 0;

void clearResults() {
  if (nRuns) {
    memcpy(clearedRuns, runs, nRuns * sizeof(Run));
    nCleared = nRuns;
    clearedAt = millis();
  }
  nRuns = 0;
  runsDirty = true;
}

// Undo a clear: only within the minute, and only while no new run was saved.
void restoreResults() {
  if (!nCleared || nRuns || millis() - clearedAt > UNDO_CLEAR_MS) return;
  memcpy(runs, clearedRuns, nCleared * sizeof(Run));
  nRuns = nCleared;
  nCleared = 0;
  runsDirty = true;
  Serial.printf("restored %u runs\n", nRuns);
}

void buildLeaderboard(Player lb[MAX_PLAYERS], uint8_t& nLb, uint32_t& bestMs) {
  nLb = 0;
  bestMs = 0;
  for (int i = 0; i < nRuns; i++) {
    const Run& r = runs[i];
    if (r.invalid) continue;
    if (bestMs == 0 || r.ms < bestMs) bestMs = r.ms;
    if (!r.name[0]) continue;
    int k = 0;
    while (k < nLb && strcasecmp(lb[k].name, r.name) != 0) k++;   // "tim" and "Tim" are the same player
    if (k == nLb) {
      if (nLb >= MAX_PLAYERS) continue;   // leaderboard full
      strcpy(lb[k].name, r.name);
      lb[k].best = r.ms;
      lb[k].runs = 0;
      nLb++;
    }
    lb[k].runs++;
    if (r.ms < lb[k].best) lb[k].best = r.ms;
  }
  for (int i = 1; i < nLb; i++) {   // sort by best time
    Player p = lb[i];
    int k = i;
    while (k > 0 && lb[k - 1].best > p.best) { lb[k] = lb[k - 1]; k--; }
    lb[k] = p;
  }
}

// Keep a name safe for JSON and HTML: no quotes, slashes or control characters,
// at most NAME_LEN bytes without cutting a multi-byte letter (é, ö ...) in half.
void cleanName(const String& in, char* out) {
  int n = 0;
  unsigned i = 0;
  while (i < in.length()) {
    uint8_t c = in[i];
    unsigned len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (len == 1 && (c < 0x20 || c >= 0x80 || c == '"' || c == '\\' || c == '<' || c == '>' || c == '&' ||
                     (n == 0 && c == ' '))) {   // skip unsafe bytes and leading spaces
      i++;
      continue;
    }
    if (n + len > NAME_LEN || i + len > in.length()) break;   // whole letters only
    for (unsigned k = 0; k < len; k++) out[n++] = in[i + k];
    i += len;
  }
  while (n > 0 && out[n - 1] == ' ') n--;     // no trailing spaces
  out[n] = 0;
}

// ---------------- saved in flash ----------------
// The runs live in a small file, so they survive turning the box off.
// File: header (magic, version, run size, next id, count) + the runs, oldest first.

static const char*    RUNS_FILE  = "/runs.bin";
static const uint32_t RUNS_MAGIC = 0x464E5552;   // "RUNF"
static const uint8_t  RUNS_VER   = 1;

struct RunsHeader { uint32_t magic; uint8_t ver; uint8_t runSize; uint16_t count; uint32_t nextId; };

static bool fsOk = false;

static void loadRuns() {
  File f = LittleFS.open(RUNS_FILE, "r");
  if (!f) return;
  RunsHeader h;
  if (f.read((uint8_t*)&h, sizeof h) == sizeof h && h.magic == RUNS_MAGIC && h.ver == RUNS_VER &&
      h.runSize == sizeof(Run) && h.count <= MAX_RUNS &&
      f.read((uint8_t*)runs, h.count * sizeof(Run)) == h.count * sizeof(Run)) {
    nRuns = h.count;
    nextRunId = h.nextId;
    for (int i = 0; i < nRuns; i++) runs[i].name[NAME_LEN] = 0;   // never trust a string from flash
    Serial.printf("Loaded %u runs from flash\n", nRuns);
  } else {
    Serial.println("Runs file unreadable, starting empty");
  }
  f.close();
}

void resultsBegin() {
  fsOk = LittleFS.begin(true);   // the very first start formats the storage (takes a few seconds)
  if (fsOk) {
    if (!LittleFS.exists(RUNS_FILE) && LittleFS.exists("/runs.tmp")) LittleFS.rename("/runs.tmp", RUNS_FILE);
    loadRuns();
  } else {
    Serial.println("No flash storage: runs won't survive a restart");
  }
}

// Write to a temp file first and then swap it in, so a power cut mid-write can't
// destroy the saved runs.
void saveRuns() {
  runsDirty = false;
  if (!fsOk) return;
  File f = LittleFS.open("/runs.tmp", "w");
  if (!f) return;
  RunsHeader h = { RUNS_MAGIC, RUNS_VER, (uint8_t)sizeof(Run), nRuns, nextRunId };
  bool ok = f.write((uint8_t*)&h, sizeof h) == sizeof h &&
            f.write((uint8_t*)runs, nRuns * sizeof(Run)) == nRuns * sizeof(Run);
  f.close();
  if (ok) {
    LittleFS.remove(RUNS_FILE);
    LittleFS.rename("/runs.tmp", RUNS_FILE);
  }
}
