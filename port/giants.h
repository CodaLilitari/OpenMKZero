// Enemies too big to be pictures: they are made of meshes, like the level. See giants.cpp.
#pragma once
#include "level.h"
#include "specials.h"

struct pose { u8 turned[12]; s16 x, y, z; };                    // of one piece: nine numbers of ten bits, and its place
struct motion { s32 pieces, frames; pose first[1]; };           // all poses of a piece stand together
struct reach { s32 piece, left, top, right, bottom, ahead; };   // the part of a giant's piece that hurts: from its middle
struct blow;

GLOBAL(ptr<proc>, giant, 0x800d7e1c);
GLOBAL(ptr<obj>, giant_obj, 0x800d8088);
GLOBAL(ptr<mesh>, giant_pieces, 0x800d81e4);
TABLE(s16, health_at_first, 0x800ac8f8, 40);                    // by character

inline s16 &tilt(obj *o) { return ((s16 *)(s32 *)&o->turn_z)[1]; }
inline bool slides(s32 action) { return action == 0x210 || action == 0x215; }           // the hero, on the ground
inline const motion *now_playing(void) { return (const motion *)(const s32 *)self->script; }
inline u8 giants_side(void) { return side_of_x(giant_obj->x); }
inline void loud_from_giant(s32 n) {                            // louder than usual
    last_request.which = 0x100;
    last_request.f0b = 1;
    play_kept_sound(n, 0, giants_side(), &last_request);
}
inline void sound_from_giant(s32 n, s32 how = 0) { play_sound(n, how, giants_side()); }
inline void one_from_giant(s32 one, s32 other, s32 how) { s32 n = chance(500) == YES ? one : other; sound_from_giant(n, how); }

void stamp(s32 foot);                                           // the stone one

// What a giant does to the hero: this, for the health it costs
inline void hurt_hero(u16 health, addr reaction, s32 from_x) {
    u16 hurt = health;
    take_health(hero, &hurt);
    hero->func = reaction;
    hero->a8 = from_x;
    make_do(reaction, hero);
}
