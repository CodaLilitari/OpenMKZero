// OpenMKZero port: trying routines out, one at a time, beside the originals. See trials.cpp.
#pragma once
#include "registry.h"

enum ending { RETURNED, SLEPT, LEFT, WENT_ON, WAITED, STOPPED, CRASHED, HUNG };

extern bool trying;                                    // a trial is under way
void trial_sleep(s16 frames);                          // in a trial a sleep returns at once
[[noreturn]] void trial_over(ending how, u32 detail);  // the routine does not go on from here
void run_trials(const char *folder);                   // --option try=FOLDER
void run_probe(const char *path);                      // --option probe=FILE
void trial_call(u32 entry, u32 a, u32 b);              // a routine that is not native is called, by either
