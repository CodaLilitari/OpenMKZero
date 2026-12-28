// Sareena's special moves.
#include "specials.h"

TRY_AS(2, 3)

static bool strike_for(obj *o, s32 frames, u16 blow) {          // the blow counts for a while
    bool hit = false;
    for (s32 n = 0; n < frames; n++) {
        sleep(1);
        if (!hit) hit = hits_with(o, blow) == YES;
    }
    return hit;
}
static void play_slowly(obj *o, int pictures, s32 frames) { while (pictures--) { play(o); sleep(frames); } }

PORT(80071cc0) void flying_whirl(void) {
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 0);
    set_speed_to(self, o, 0x40000);
    bool hit = false;
    for (int n = 0; n < 20 && !hit; n++) {
        if (!(n & 7)) one_sound(0x17f, 3);
        play(o);
        sleep(1);
        if (n >= 5) hit = hits_with(o, 16) == YES;
    }
    stop(o);
    if (hit) play_slowly(o, 6, 2);
    end_of_script(65);
    play_on(4);
    sleep(4);
}
PORT(80071e14) void kick_and_step_back(void) {
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 1);
    set_speed_from(self, o, 0x10000);
    play_slowly(o, 6, 3);
    play(o);
    strike_for(o, 3, 18);
    end_of_script(66);
    play_on(4);
}
PORT(80071f1c) void kick_from_above(void) {
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 5);
    play_slowly(o, 3, 4);
    play(o);
    if (strike_for(o, 3, 19)) {
        shake_a_little();
        sleep(40);
        end_of_script(70);
        next_part();
    } else end_of_script(70);
    play_on(6);
}
TRY_WHEN(fly_as_her_shot, self->me->chr == SAREENA && has_file(0x800d81c8))
PORT(80072040) void fly_as_her_shot(void) {
    enum { HAND = 0x4600, FAST = 0x60000 };
    s32 slot;
    sound(0x12);
    make_shot_here(self->me->chr, 3, 70, 40, 40, &slot, 0x372f8);
    bool to_left = self->a3 == MIRRORED, hit = false, back = false;
    self->me->x += to_left ? -HAND : HAND;
    self->me->speed = to_left ? -FAST : FAST;
    self->me->y -= 0x1000;
    set_script(1, 3);
    u32 n = 0;
    do {
        if (!hit) hit = hits_with(self->me, 17) == YES;
        if (hit && blocked == 1 && !back) {
            self->me->speed >>= 2;
            self->me->speed = -self->me->speed;
            back = true;
            self->me->fall = -0x40000;
        }
        if (back) self->me->fall += 0xa000;
        n++;
        play(self->me);
        sleep(1);
        if (!(n & 7)) sound(2);
    } while (!is_leaving_view(self->me, 200));
    take_out(self->me, &scene);
    free_slot(slot);
    leave();
}
PORT(800722c8) void throw_her_shot(void) {
    obj *o = self->me;
    set_script(1, 2);
    play_slowly(o, 3, 4);
    play(o);
    spawn(SHOT, fly_as_her_shot);
    sleep(40);
    end_of_script(67);
    play_on(4);
}
PORT(80072360) void two_slow_kicks(void) {
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 6);
    play_slowly(o, 3, 4);
    play(o);
    hits_with(o, 22);
    sleep(4);
    voice(0, 2);
    end_of_script(71);
    play_slowly(o, 3, 4);
    play(o);
    bool hit = hits_with(o, 23) == YES;
    sleep(4);
    if (hit) sleep(30);
    end_of_script(71);
    next_part();
    play_on(8);
}
PORT(800724c8) void two_slow_blows_of_hers(void) {
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 4);
    play_slowly(o, 3, 4);
    play(o);
    hits_with(o, 20);
    sleep(4);
    voice(0, 2);
    end_of_script(69);
    play_slowly(o, 2, 4);
    play(o);
    hits_with(o, 21);
    sleep(4);
    end_of_script(69);
    next_part();
    play_on(4);
}
