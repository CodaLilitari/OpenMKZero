// What the Wind level and its god share. See wind.cpp.
#pragma once
#include "dust.h"
#include "specials.h"

enum { MIDDLE = 64, OFTEN = 7, OF_GATE = 0 };                   // a sound's side; a cloud's chance; the first cloud
enum { DUST_MAKER = 0x49, DUST_LEADER = 0x4c, ZOOM = 0x4d };    // pids
enum : u32 { PILLAR = 0x8013c4f4, WHIRLWIND = 0x8013be94 };     // lists of the pieces of two whirlwinds: the god's, and that in the level
TABLE(cloud, dust, 0x8013c14c, 7);                              // one at the gate, then two columns of three
GLOBAL(s8, wind_blows, 0x800d7d86);                             // the god's
GLOBAL(s8, hangs, 0x800d7d6c);                                  // the hero, from a post
GLOBAL(s8, at_post, 0x800d8024);                                // 1: right of him, -1: left
GLOBAL(s16, in_pillar, 0x8013bf4a);
GLOBAL(s16, glow_of_wind, 0x800d7638);                          // of 128: how bright the pieces of both are

inline void dust_at(s32 column, s32 x, s32 y, s32 z) {          // whole dots
    for (s32 n = 1 + column * 3; n < 4 + column * 3; n++) { cloud &c = dust[n]; c.x = x; c.y = y; c.z = z; c.chance = OFTEN; }
}
void start_dust(void);                                          // the processes that blow it
inline void no_dust(void) { for (s32 n = 1; n < 7; n++) dust[n].chance = 0; }
inline void begin_own_song(s32 number) {                        // without a change to what the others are begun with
    on_stack<request> how;
    how->which = 256;
    how->echo = 1;
    play_tune(number, 1, (request *)how);
}
