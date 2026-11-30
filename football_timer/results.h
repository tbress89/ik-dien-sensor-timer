#pragma once
// Gate and two-box runs: the list, the leaderboard, and saving them in flash.
#include "config.h"

struct Run { uint32_t id; uint32_t ms; bool invalid; char name[NAME_LEN + 1]; };   // one run
struct Player { char name[NAME_LEN + 1]; uint32_t best; uint16_t runs; };          // leaderboard row

extern Run runs[MAX_RUNS];   // oldest first; the leaderboard is worked out from these
extern uint16_t nRuns;
extern bool runsDirty;       // runs changed and must be written to flash

void resultsBegin();                         // open the flash storage and load the saved runs
void addRun(uint32_t ms, const char* name);
void toggleInvalid(uint32_t id);
void clearResults();                         // keeps a copy for a minute ...
void restoreResults();                       // ... so this can undo it
void saveRuns();

// Each player's best valid run, fastest first, and the best valid time of all runs.
void buildLeaderboard(Player lb[MAX_PLAYERS], uint8_t& nLb, uint32_t& bestMs);

// Make a name safe for JSON and HTML (see results.cpp).
void cleanName(const String& in, char* out);
