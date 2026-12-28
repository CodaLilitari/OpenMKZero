// What fighters do when something hits them. The number of a blow picks one of these; see reactions.cpp.
#pragma once
#include "play.h"

enum { HIT, BLOCKED, KNOCKED };                                 // take_hit
enum { REELS = 0x503, DEAD = 0x502, LIES = 0x509, FROZEN = 0x610 };         // proc::action

inline void sound(s32 n) { play_sound(n, 0, my_side()); }
inline void sound_either(s32 one, s32 other) { s32 n = chance(500) == YES ? one : other; sound(n); }
inline void one_sound(s32 first, s32 count) { play_one_of(first, count, 0, my_side()); }
inline void voice(s32 first, s32 count) { play_one_voice(first, count, 0, my_side(), self->me->chr); }
inline void his_voice(s32 first, s32 count) { play_one_voice(first, count, 0, my_side(), self->foe_obj->chr); }
inline void shed(void) { drop_load(self->me); drop_form(self->me); }        // whatever is hidden in him comes out

// Where something is to appear: a8, a9 and a0 say it to the process that is started next
inline void at_place(const obj *o) { self->a8 = o->x; self->a9 = o->y; self->a0 = o->z; }
inline void at_me(void) { self->script.at = foe_on_right(self); at_place(self->me); }
// The same with the way he looks: away from the blow
inline void at_back(const obj *o) { self->script.at = o->flags & MIRRORED ? NO : YES; at_place(o); }

inline void fly_off(s32 speed, s32 rise, s32 gravity, u16 rate = 5, s32 script = 30) {
    self->a6 = 0;
    jump(self->me, speed, rise, gravity, rate, script);
}
inline s32 backwards(const obj *o, s32 speed) { return o->flags & MIRRORED ? speed : -speed; }
inline void box_of(const obj *o) {                              // for what covers all of him
    self->a0 = left_edge((obj *)o);
    self->a1 = right_edge((obj *)o);
    self->a2 = top_edge((obj *)o);
    self->a3 = bottom_edge((obj *)o);
}
void become_another(obj *o, u32 file, s32 chr, s32 what, u32 from, s32 how, s32 falls_to, bool drops = false);    // his cloak falls off
