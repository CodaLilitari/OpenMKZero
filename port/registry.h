// OpenMKZero port: the native routines and who runs them: routines.cpp, registry.cpp (the checker) and alone.cpp (the native player).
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
enum : u32 { LEVEL_CODE = 0x80130FF8 };       // where a level's own routines are loaded
void list_routines(void);
const routine *routine_at(unsigned module, u32 address);

enum { FIRST_CODE_FILE = 0x87 };              // on the disc: the levels' own routines, in the order above

bool port_native(void);                       // whether the native routines are in use
void port_waits(u32 where);                   // a routine is about to wait: a comparison cannot follow it there

// For the trials
bool port_uses(unsigned n);                   // whether routines[n] is one of those asked for
psx_func port_original(const routine &r);     // the recompiled original
void port_side(bool native);                  // which of the two is running
