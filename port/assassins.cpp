// Kia and Jataaka: her blades that come back, and her ball of light. Sareena has a file of her own.
#include "specials.h"

TRY_AS(2, 3)

// ---- Kia ----------------------------------------------------------------------------------------------------------------
enum { BLADE = 0x33edc, THROWN_SOUND = 0x182, SWING_SOUND = 0x17f };
static bool is_kia(void) { return self->me->chr == KIA && has_file(0x800d8154); }

TRY_WHEN(fly_as_blade, is_kia())
PORT(8006a0f8) void fly_as_blade(void) {                        // out in a wave, back over him, and out again
    struct leg { s16 frames, blow; s32 speed, pull, fall, sink; };      // speeds to the right
    static const leg legs[] = {
        {7, 17, 0xa0000, -0x7000, 0, 0}, {20, 17, 0, -0x7000, -0x30000, 0x2000},
        {20, 18, -0xa0000, 0x4000, 0x40000, -0x4000}, {20, 18, 0, 0x4000, -0x30000, 0x2000},
        {20, 17, 0xa0000, -0x4000, 0x48000, -0x4000}, {0, 17, 0, 0x4000, 0, 0},
    };
    enum { HAND = 0x5c00 };
    s32 slot;
    make_shot_here(self->me->chr, 1, 70, 30, 30, &slot, BLADE);
    go_behind();
    bool to_left = self->a3 == MIRRORED, hit = false;
    auto way = [&](s32 v) { return to_left ? -v : v; };
    self->me->x += way(HAND);
    set_script(1, 1);
    u32 beat = 1;
    for (const leg &l : legs) {
        if (l.speed) self->me->speed = way(l.speed);
        if (l.fall) self->me->fall = l.fall;
        for (s32 n = 0; !l.frames || n < l.frames; n++) {
            if (!(beat & 7)) one_sound(THROWN_SOUND, 3);
            if ((hit = hits_with(self->me, l.blow) == YES)) break;
            play(self->me);
            self->me->speed += way(l.pull);
            self->me->fall += l.sink;
            sleep(1);
            beat++;
            if (!l.frames && is_leaving_view(self->me, 160)) break;
        }
        if (hit) break;
    }
    if (hit && blocked != 1) {
        one_sound(0x185, 3);
        for (int n = 0; n < 40; n++) { play(self->me); sleep(1); }
    } else if (hit) {                                           // it springs back
        set_script(1, 1);
        self->me->speed >>= 2;
        self->me->speed = -self->me->speed;
        self->me->fall = -0x40000;
        for (int n = 0; n < 40; n++) { play(self->me); self->me->fall += 0xa000; sleep(1); }
    }
    vanish_from(slot);
}
PORT(8006a8cc) void throw_blade(void) {
    begin_move(self->me);
    one_sound(0x190, 2);
    set_script(1, 0);
    play_on(5);
    one_sound(THROWN_SOUND, 3);
    spawn(SHOT, fly_as_blade);
    play_on(5);
    sleep(60);
}
static bool strike_for(s32 frames, s32 blow) {                  // the blow counts for a while
    bool hit = false;
    for (s32 n = 0; n < frames; n++) {
        if (!hit) hit = hits(blow);
        sleep(1);
    }
    return hit;
}
PORT(8006a9c4) void slash(void) {
    begin_move(self->me);
    one_sound(SWING_SOUND, 3);
    voice(0, 2);
    set_script(1, 5);
    play_on(3);
    strike_for(5, 21);
    play_on(3);
}
PORT(8006aae0) void leap_and_slash(void) {
    obj *o = self->me;
    begin_move(o);
    play_voice(8, 0, my_side(), self->me->chr);
    set_script(1, 4);
    o->fall = -0x78000;
    o->gravity = 0x6000;
    self->in_air = 1;
    set_speed_to(self, o, 0x18000);
    bool hit = false;
    s32 floor;
    for (s32 n = 0;; n++) {
        if (n < 10) play(o);
        for (int i = 0; i < 2; i++) {
            sleep(1);
            if (n == 7) one_sound(SWING_SOUND, 3);
            if (n == 8 && !hit) hit = hits(18);
            if (n == 9 && !hit) hit = hits(16);
        }
        floor = self->ground;
        if (o->y >= floor) break;
    }
    o->y = floor;
    self->in_air = 0;
    stop(o);
    sleep(40);
    end_of_script(69);
    play_on(4);
}
PORT(8006acf8) void slash_twice(void) {
    begin_move(self->me);
    one_sound(SWING_SOUND, 3);
    voice(0, 2);
    set_script(1, 6);
    play_on(4);
    strike_for(5, 19);
    one_sound(SWING_SOUND, 3);
    voice(0, 2);
    play_on(4);
    strike_for(5, 20);
    sleep(30);
    play_on(4);
}

// ---- Jataaka ----------------------------------------------------------------------------------------------------------------
enum { LIGHT = 0x3ae84, HER_HAND_Y = 0x3700 };
static bool is_jataaka(void) { return self->me->chr == JATAAKA && has_file(0x800d81cc); }

PORT(8006aed8) void rings_of_jataaka(void) { spread_rings(0, 32, 64, 80, 13); leave(); }
TRY_WHEN(form_light, is_jataaka() && with(&proc::f380, self.at))
PORT(8006af14) void form_light(void) {
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 2, 108, 130, 60, &slot, LIGHT);
    give_part(he, slot);
    show_as_part(2);
}
static bool has_slot(void) { return (u16)self->me->f102 < 1300; }
TRY_WHEN(burst_as_light, has_slot())
PORT(8006afd0) void burst_as_light(void) {
    enum { BESIDE = 0x1e00 };
    self->me->x = hero->me->x + (self->me->flags & MIRRORED ? BESIDE : -BESIDE);
    spark_at(self->me->x, self->me->y - 0xd000, self->me->z, AT(rings_of_jataaka));
    sound(0x1af);
    end_of_script(66);
    play_on(2);
    vanish_from(self->me->f102);
}
TRY_WHEN(fly_as_light, has_slot())
PORT(8006b134) void fly_as_light(void) {
    enum { HAND = 0xc800, FAST = 0xa0000 };
    bool to_left = self->a3 == MIRRORED, hit = false;
    self->me->x += to_left ? -HAND : HAND;
    self->me->speed = to_left ? -FAST : FAST;
    self->me->y += HER_HAND_Y;
    set_script(1, 1);
    set_rate(3);
    do {
        animate();
        sleep(1);
        hit = hits(17);
    } while (!hit && !is_leaving_view(self->me, 160));
    stop(self->me);
    if (hit) { sound(0x1af); become(burst_as_light); }
    vanish_from(self->me->f102);
}
PORT(8006b384) void throw_light(void) {
    obj *o = self->me;
    begin_move(o);
    voice(0, 2);
    sound(0x1ae);
    set_script(1, 0);
    play(o);
    sleep(3);
    play(o);
    spawn(SHOT, form_light)->f380 = self.at;
    sleep(3);
    play_with_part(0, 0);
    sleep(3);
    bool hit = false;
    for (int n = 0; n < 4 && !hit; n++) {
        play_with_part(0, 0);
        sleep(1);
        hit = hits(22);
        if (!hit) sleep(3);
    }
    if (hit) self->part->y += HER_HAND_Y;
    drop_part_as(self->part->owner, hit ? AT(burst_as_light) : AT(fly_as_light));
    sleep(40);
    end_of_script(65);
    play_on(4);
}
