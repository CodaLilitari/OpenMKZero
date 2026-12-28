// The things that lie about in a level: they float and turn until the hero bends down for one.
#include "level.h"
#include "play.h"

struct find {
    s32 x, y, z, depth;
    s32 kind;                   // 10: see below
    s32 what;                   // for its routine. Bit 15: it is not there yet
    addr taken_by;              // 18: called when he has it
    s32 w, h, picture, palette;
    s32 taken;                  // 2c
};
enum { NEEDS_NO_ROOM = 2, PLAIN = 3, STANDS_STILL = 4 };
enum { BENDS_DOWN = 0x30c, CROUCHES = 0x303, NOT_THERE = 0x8000 };
GLOBAL(u16, reaching, 0x800d7fa8);

namespace {
struct floating {               // what an animation needs between two turns
    ptr<obj> me;
    ptr<s32> script;
    u16 left;
    s16 slot, palette;
};
}

static void take_up(const floating &f) { self->me = f.me; self->script = f.script; self->rate_left = f.left; }
static void put_down(floating &f) { f.left = self->rate_left; f.script = self->script; }
static void bob(obj *o) {                                       // up and down
    o->fall += o->gravity;
    if (absolute(o->fall) == 0xc800) o->gravity = -o->gravity;
}
static void float_all(const find *finds, floating *shown, s32 count) {
    for (s32 n = 0; n < count; n++) {
        if (finds[n].taken) continue;
        take_up(shown[n]);
        if (finds[n].kind != STANDS_STILL) animate();
        put_down(shown[n]);
        bob(self->me);
    }
}
static bool in_reach(const obj *o) {
    s32 above = o->y - hero_obj->y, away = absolute(o->x - hero_obj->x);
    if (S32(0x800d7fb8) >= above || above >= S32(0x800d7fc0)) return false;
    bool behind = hero_obj->flags & MIRRORED ? hero_obj->x < o->x : o->x < hero_obj->x;
    return away < (behind ? 0x2c01 : 0x7e01);
}

NOT_TRIED(8005499c, it needs the list of a level. port.py compare goes through it)
PORT(8005499c) void show_finds(void) {                          // a process: a0 how many, a1 the list
    U32(0x800d8270) = 0;
    s32 wrong_sound = level == FORTRESS && stage >= 8 ? S16(0x800adb0c) : S16(0x800adaf8 + level * 2);
    s32 count = self->a0;
    find *finds = at_address<find>(self->a1);
    floating shown[24];
    set_rate(4);
    for (s32 n = 0; n < count; n++) {
        const find &f = finds[n];
        if (f.taken) continue;
        s16 slot = reserve_slot(f.w, f.h);
        shown[n].slot = slot;
        if (slot & 0x8000) { give_up(0x8001501c); return; }
        shown[n].palette = share_palette(f.palette + 4, 256, 0);
        s32 *picture = table<s32>(U32(OWN) + f.picture * 4);
        new_object(picture, 0, at_address<s32>(U32(OWN)), 1);
        obj *o = self->me;
        o->slot = shown[n].slot;
        o->x = f.x;
        o->y = f.y;
        o->z = f.z;
        o->depth = f.depth;
        o->height = 108;
        o->flags = 0x40;
        if (f.kind != PLAIN && (level != FORTRESS || f.kind)) o->flags |= 0x1000;
        o->look = f.what & NOT_THERE ? 0x2002 | HIDDEN : 0x2002;
        o->palette = shown[n].palette - 128;
        self->script.at = U32(OWN) + *picture;
        insert(self->me, &scene);
        shown[n].me = self->me;
        shown[n].script = self->script;
        self->me->fall = 0;
        self->me->gravity = 0x1400;
        shown[n].left = self->rate_left;
        if (f.kind == STANDS_STILL) play(self->me);
        sleep(2);
    }
    S32(0x800d7a90) = 0;
    s32 wanted = -1;                                            // the one he bends down for
    for (;;) {
        s32 got = -1;
        for (s32 n = 0; n < count; n++) {
            const find &f = finds[n];
            if (f.taken) continue;
            obj *o = shown[n].me;
            if (o->look & HIDDEN && !(f.what & NOT_THERE)) { o->look &= ~HIDDEN; o->x = f.x; o->y = f.y; }
            take_up(shown[n]);
            if (!is_out_of_view(self->me) && f.kind != STANDS_STILL) animate();
            put_down(shown[n]);
            bob(self->me);
            if (!(shown[n].me->look & HIDDEN) && wanted == -1 && hero->action == CROUCHES && *hero->buttons & 2 && in_reach(self->me)) {
                wanted = n;
                reaching = BENDS_DOWN;
                hero->f3dc = 0x16;
                send(hero, AT(hero_control));
            }
            if (wanted == n && reaching != BENDS_DOWN) wanted = -1;
            if (absolute((self->me->x >> 8) - (hero->me->x >> 8)) < 128 && absolute((self->me->y >> 8) - (hero->me->y >> 8)) < 128 &&
                wanted == n && hero->action == BENDS_DOWN) { wanted = -1; got = n; }
        }
        if (got == -1) { sleep(2); continue; }
        find &f = finds[got];
        for (;;) {                                              // until his hand is there
            float_all(finds, shown, count);
            s32 x = shown[got].me->x;
            if (hero_obj->flags & MIRRORED ? left_edge(hero_obj) < x : x < right_edge(hero_obj)) break;
            sleep(2);
            if (hero->action != BENDS_DOWN) break;
        }
        s32 kind = f.kind, have = count_things();
        bool room = have < 10;
        if ((kind != PLAIN && kind != STANDS_STILL && room) || kind == NEEDS_NO_ROOM || kind == PLAIN) {
            take_out(shown[got].me, &scene);
            free_slot(shown[got].slot);
            drop_palette(shown[got].palette);
        }
        if (!room && kind != PLAIN && kind != STANDS_STILL && kind != NEEDS_NO_ROOM) r800ab8d8(wrong_sound);
        take_up(shown[got]);
        reaching = 0;
        wanted = -1;
        if ((kind != STANDS_STILL && room) || kind == PLAIN || kind == STANDS_STILL || kind == NEEDS_NO_ROOM)
            guest<>(f.taken_by, f.kind, f.what & ~NOT_THERE);
        if ((f.kind != STANDS_STILL && room) || f.kind == NEEDS_NO_ROOM || f.kind == PLAIN) f.taken = 1;
        while (hero->action == BENDS_DOWN) { float_all(finds, shown, count); sleep(2); }
    }
}
PORT(80054928) void find_power(void) { hero->f356 = 166; play_sound(0x3b, 0, 0x40); }
PORT(80054960) void find_strength(void) {
    take_thing(11);
    stage = 11;
    spawn(ANYBODY, show_checkpoint);
}
