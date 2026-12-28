// What is seen for a moment: blood, splinters, smoke, fire and rings of light. Each is a process that makes an
// object, plays its pictures and takes it away again. Where it appears stands in the process that starts it.
#pragma once
#include "play.h"

enum : u32 {                                                    // variables with files, and palettes in the program
    WATER_FILE = 0x800d7f04, BOMB_FILE = 0x800d7fe4,
    BLOOD = 0x800bd90c, DARK_BLOOD = 0x800bd950, WHITE = 0x800bd9e4, RINGS = 0x800bd748, SMOKE = 0x800be924
};
enum { WATER_COLOURS = 0x8738, STAYS_UPRIGHT = 0x1040, GLOWS = 0x2002, PLAIN = 2, FEET = 108 };

GLOBAL(ptr<proc>, in_pieces, 0x800d7b00);                       // whoever falls to pieces just now: one at a time

// A palette and a place in video memory, or nothing at all
bool find_room(u32 colours, s32 w, s32 h, s16 &palette, s16 &slot);
// An object with the picture that stands at a place in a file, and self->script at the same place
obj *object_from(u32 file, s32 place);
inline void look_like(obj *o, const obj *other) { memcpy((u8 *)o + 4, (const u8 *)other + 4, sizeof(obj) - 4); }    // but the list it is in
inline void light_up(obj *o, u8 light) { colour(o, light, light, light); }

inline void place_here(const obj *o) { self->a0 = o->x; self->a1 = o->y; self->a2 = o->z; }
inline addr blow_of(const obj *o, s32 n) { return U32(U32(0x80010fc8 + o->chr * 4) + n * 4); }
inline bool hits(s32 n) { return strike(blow_of(self->me, n), 0) == YES; }          // with his blow n
void fly_apart(obj *o, s32 ground, s32 rise = 0);               // arms, legs and head: he himself is no longer seen then
void ring_grows(s32 size, s32 by, s32 frames, s32 brighter);     // what the next ring of light is to do

// A ring in two halves, each a quad: see spread_upright_ring
struct face; struct lights; struct mesh;
void shape_ring(face *halves, s16 size, bool flat);
void light_ring(lights &l, u8 r, u8 g, u8 b);
void make_ring(mesh *m, face *faces, lights *colours, s16 size, s16 palette, bool flat);

// For the trials: that a file is in memory, and what one of the variables of the process is to hold
void flash_in(s32 one_colour, s32 other_colour);
inline bool has_file(u32 variable) { return U32(variable) >> 24 == 0x80; }
inline bool with(s32 proc::*field, u32 what) { self->*field = what; return true; }
