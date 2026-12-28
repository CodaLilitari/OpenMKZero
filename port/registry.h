// OpenMKZero port: which routines are native, and what is done with them. See registry.cpp.
#pragma once
#include "guest.h"

enum { MAIN, BRIDGE, EARTH, FIRE, FORTRESS, PRISON, TEMPLE, WATER, WIND, MODULES };

struct routine {
    u32 address;
    u8 module, result, argument_count;
    const u8 *arguments;
    void (*call)(psx_cpu *c);
    const char *name, *file;
};
extern const routine routines[];
extern const unsigned routine_count;

bool port_native(void);                       // whether the native routines are in use
bool port_leftover(u32 at);                   // a word where the original leaves something of its registers
void port_waits(u32 where);                   // a routine is about to wait: a comparison cannot follow it there
void port_trace(u32 process, u32 function);   // a process has had its turn

// For the trials
bool port_uses(unsigned n);                   // whether routines[n] is one of those asked for
psx_func port_original(const routine &r);     // the recompiled original
void port_side(bool native);                  // which of the two is running
