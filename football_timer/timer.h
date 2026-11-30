#pragma once
// The timer itself: shot clock and gate, from ready to start to finish.
#include "config.h"

enum State : uint8_t { ST_IDLE, ST_ARMED, ST_RUNNING, ST_DONE };

extern State state;
extern bool ready;            // armed AND sensor has been clear long enough
extern uint32_t runStart;     // ms
extern int64_t runStartUs;    // same moment in microseconds, for exact times
extern uint32_t doneAt;
extern bool scored;           // shot clock: the coach tapped Goal before time ran out
extern uint32_t goalMs;       // how long the player took to score

extern uint32_t eventId;      // the phone plays a sound when this changes
extern const char* eventType;

extern char nextName[NAME_LEN + 1];   // set on the phone: who runs next
extern char runName[NAME_LEN + 1];    // who is running now (copied from nextName at the start)

const char* stateName(State s);
bool gateLike();              // gate and two-box start work the same on this box
void fireEvent(const char* type);
void setArmed();
void setIdle();
void startAttempt(int64_t tUs);
void finishRun(uint32_t ms);  // gate / two boxes: save the run
void scoreGoal();
void updateLogic();           // call every loop (not on the finish box)
