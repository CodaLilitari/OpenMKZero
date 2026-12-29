// Scorpion: his spear, and the leap out of one side of the picture and in again at the other.
#include "specials.h"

TRY_AS(2, 3)

enum { SPEAR = 0x3fa40, SHADOW = 0x3f988 };                     // palettes in his file
static bool is_he(void) { return self->me->chr == SCORPION && has_file(0x800d81d8); }

// ---- the leap ---------------------------------------------------------------------------------------------------------
NOT_TRIED(800691b0, it goes on in the middle of a jump)
PORT(800691b0) void strike_from_above(void) {                   // every frame of the jump, once he is back
    enum { CLOSE = 0x3c00 };
    obj *o = self->me;
    if (hits(24) == false) return;
    last_picture();
    play(o);
    if (blocked) {
        o->x = hero->me->x + (o->speed < 0 ? CLOSE : -CLOSE);
        o->y = hero->me->y;
        face_foe(o);
        self->a6 = 0;
        jump(o, 0xe666, -0x7851e, 0x5a3d, 2, 26);
        become(land_and_end);
    }
    stop(o);
    if (foe_in_air() == NO) { self->a8 = 6; self->a9 = 0x7851; }
    else { self->a8 = 4; self->a9 = 0xb47a; }
    sleep(self->a8);
    self->a6 = 0;
    jump(o, 0, 0xf0a3, self->a9, 30, -1);
    end_move(o);
}
PORT(800693fc) void go_round(void) {                            // every frame until he is out of the picture
    enum { ROUND = 0x2bc00 };
    obj *o = self->me;
    if (!is_out_of_view(o)) return;
    o->x += o->x < hero->me->x ? ROUND : -ROUND;
    self->each_frame = AT(strike_from_above);
}
TRY_WHEN(leave_shadow, is_he())
PORT(80069dc4) void leave_shadow(void) {                        // a process
    s32 slot;
    make_shot_here(self->me->chr, 1, self->me->height, 100, 100, &slot, SHADOW);
    set_script(1, 1);
    play(self->me);
    sleep(20);
    for (int n = 0; n < 4; n++) {
        self->me->look = n & 1 ? self->me->look & ~HIDDEN : self->me->look | HIDDEN;
        sleep(4);
    }
    vanish_from(slot);
}
PORT(80069d14) void leap_round(void) {
    obj *o = self->me;
    begin_special(o);
    face_foe(o);
    turn_round(o);
    sound(0x13f);
    spawn(SHOT, leave_shadow);
    self->a6 = AT(go_round);
    jump(o, 0x90000, -0x4b333, 0x4b33, 3, 65);
    end_move(o);
}

// ---- the spear --------------------------------------------------------------------------------------------------------------
PORT(8006948c) void quiver(void) {
    static const s16 by[] = {0x100, -0x100, -0x100, 0x100};
    for (int n = 0; n < 12; n++) { sleep(1); self->me->y += by[n & 3]; }
}
enum { AT_WORK = 0x1d, PULLS = 0x11a };                         // proc::action of the two
enum { WAITS, OVER, CAUGHT };                                   // f380 of the spear
static bool he_throws(void) { return is_he() && with(&proc::f384, self.at); }
TRY_WHEN(fly_as_spear, he_throws())
PORT(80069560) void fly_as_spear(void) {                        // a process: f384 has thrown it
    enum { HAND = 0x1400, MOST = 253, FAR = 0x1f400, LONG_ONE = 23, SHORT_ONE = 22 };
    proc *he = at_address<proc>(self->f384);
    s32 slot;
    make_shot_here(self->me->chr, 3, self->me->height, 254, 24, &slot, SPEAR);
    go_behind();
    self->me->look |= 0x40;
    s32 hand = self->me->flags & MIRRORED ? -HAND : HAND;
    set_speed(self->me, self->me->flags & MIRRORED ? -0xa0000 : 0xa0000);
    self->me->x += hand;
    self->me->y += 0x3000;
    sound(0x13e);
    set_script(1, 3);
    set_rate(3);
    auto distance = [&] { return absolute(self->me->x - (he->me->x + hand)); };
    auto stretch = [&](bool least) {                            // the rope is as long as he is away
        s32 far_ = distance();
        self->me->f104 = far_ >> 9;
        if (least && self->me->f104 < 0) self->me->f104 = 0;
        if (self->me->f104 > MOST) self->me->f104 = MOST;
        return far_;
    };
    bool hit = false;
    for (s32 blow = SHORT_ONE;;) {
        s32 far_ = stretch(false);
        animate();
        sleep(1);
        if (far_ > FAR || he->action == FROZEN) blow = LONG_ONE;
        hit = hits(blow);
        if (!hit) {
            if (is_leaving_view(self->me, 700)) break;
            continue;
        }
        stop(self->me);
        if (blocked == 1 || blow == LONG_ONE) {
            self->me->x = hero->me->x + (self->me->flags & MIRRORED ? HAND : -HAND);
            stretch(false);
            quiver();
            break;
        }
        self->me->x = hero->me->x + (self->me->flags & MIRRORED ? -HAND : HAND);
        stretch(false);
        self->action = PULLS;
        end_of_script(68);
        play(self->me);
        one_sound(0x140, 2);                                    // "Come here!"
        quiver();
        self->f380 = CAUGHT;
        do {
            stretch(true);
            sleep(1);
        } while (self->action == PULLS && he->action == AT_WORK && !(he->f3be & 4) && he->health);
        if (he->action == FROZEN || he->f3be & 4 || !he->health) hero->in_air = 1;
        self->action = 0;
        break;
    }
    self->f380 = OVER;
    free_slot(slot);
    take_out(self->me, &scene);
    sleep(50);
    leave();
}
PORT(80069b54) void throw_spear(void) {
    enum { NEAR = 60 };
    obj *o = self->me;
    begin_move(o);
    self->action = AT_WORK;
    go_in_front();
    set_script(1, 2);
    play_on(3);
    ptr<proc> spear = spawn(SHOT, fly_as_spear);
    spear->f380 = WAITS;
    spear->f384 = self.at;
    do sleep(1); while (spear->f380 == WAITS);
    if (spear->f380 == CAUGHT) {
        play(o);
        sleep(6);
        set_speed(spear->me, spear->me->flags & MIRRORED ? 0x60000 : -0x60000);
        set_rate(3);
        do { animate(); sleep(1); } while (absolute(hero->me->x - o->x) >> 8 > NEAR);
    }
    spear->action = 0;
    self->action = 0;
    if (spear->f380 == CAUGHT) become(by_distance);
}
