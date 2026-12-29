// What the special moves share. The enemies' stand in files of their own, by who has them.
#pragma once
#include "effects.h"
#include "reactions.h"

enum { SHOT = 0x800, EFFECT = 0x100, MUSIC_OF_FIGHT = 0x51 };   // proc::pid
GLOBAL(s16, not_pushed, 0x800d7db0);                            // so long the two may stand in each other
GLOBAL(u16, blocked, 0x800d8004);                               // the last blow that hit was: 1

struct acting_as {                                              // some routines do things for self
    ptr<proc> was;
    acting_as(proc *p) : was(self) { self = p; }
    ~acting_as() { self = was; }
};
inline s32 ahead(const obj *o, s32 by) { return o->flags & MIRRORED ? -by : by; }
inline s32 ahead_of(const obj *o, s32 by) { return o->x + ahead(o, by); }
inline void vanish_from(s32 slot) { free_slot(slot); take_out(self->me, &scene); leave(); }

// Two rings of light around a place, one of them on the floor there: for a process that does nothing else
inline void spark_at(s32 x, s32 y, s32 z, addr rings) {
    S32(0x800d8218) = x;
    S32(0x800d8224) = y;
    S32(0x800d8228) = z;
    ptr<proc> p = spawn_at(EFFECT, rings);
    p->a0 = x;
    p->a1 = y;
    p->a2 = z;
}

// Something he forms and throws: first a process shows it where he holds it, as his part, and sleeps. Then it
// is sent on.
enum { LONG_ENOUGH = 5000 };
inline void give_part(proc *he, s32 slot) {
    he->part = self->me;
    self->me->owner = self;
    self->me->f102 = slot;
}
inline void show_as_part(s16 script) {
    set_script(1, script);
    play(self->me);
    sleep(LONG_ENOUGH);
}
inline void drop_part_as(ptr<proc> maker, addr func) { self->part = nullptr; send(maker, func); }

// Beside the hero, but not into a wall
inline void appear_beside_hero(obj *o) {
    enum { NEAR_WALL = 500, BESIDE = 0xaa00 };
    s32 left, right;
    room_beside(hero->me, &left, &right);
    bool to_right = o->x < hero->me->x ? right > NEAR_WALL : left <= NEAR_WALL;
    o->x = hero->me->x + (to_right ? BESIDE : -BESIDE);
    face_foe(o);
}
