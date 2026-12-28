// The god of fire: what he throws, breathes and burns with, and how he burns out. And flames for others.
#include "specials.h"

TRY_AS(2, 3)

enum { BLAZES = 0x6af44, FLAMES = 0x6afc8 };      // palettes in his file

// ---- flames on somebody -----------------------------------------------------------------------------------------------------
static void one_of_three_flames(void) {
    s32 n = dice(4) - 1;
    set_script(1, n == 0 ? 16 : n == 1 ? 17 : 18);
}
static bool his_file_is_here(void) { return has_file(0x800ae558 + FIRE_GOD * 4) && has_file(U32(0x800ae558 + FIRE_GOD * 4)); }
TRY_WHEN(rise_as_flame, his_file_is_here())
PORT(80067c44) void rise_as_flame(void) {
    s32 slot;
    make_shot(FIRE_GOD, 16, 60, 50, 58, &slot, FLAMES);
    one_of_three_flames();
    if (dice(1000) < 500) { s32 speed = dice(0x1c000); set_speed(self->me, speed); }
    else { s32 speed = -dice(0x1c000); set_speed(self->me, speed); }
    self->me->fall = -0x10000 - dice(0x30000);
    play_on(4);
    vanish_from(slot);
}
static bool on_somebody(void) { self->f384 = hero.at; self->f380 &= 15; return true; }
TRY_WHEN(burn_him, on_somebody())
PORT(80067d94) void burn_him(void) {                            // f380 flames on f384
    proc *he = at_address<proc>(self->f384);
    for (u32 n = 0; n < (u32)self->f380; n++) {
        proc *p = spawn(0x28, rise_as_flame);
        p->a0 = he->me->x;
        p->a1 = he->me->y;
        p->a2 = he->me->z;
        sleep(9);
    }
    leave();
}
TRY_WHEN(burn_where_he_was, on_somebody())
PORT(80067e4c) void burn_where_he_was(void) {
    const obj *o = at_address<proc>(self->f384)->me;
    s32 x = o->x, z = o->z, y = o->y + self->f388;
    for (u32 n = 0; n < (u32)self->f380; n++) {
        if (proc *p = spawn(0x28, rise_as_flame)) {
            p->a0 = x;
            p->a1 = y;
            p->a2 = z;
        }
        sleep(9);
    }
    leave();
}
TRY_WHEN(stay_as_flame, his_file_is_here())
PORT(80067f0c) void stay_as_flame(void) {
    s32 slot;
    place_here(self->me);
    make_shot(FIRE_GOD, 16, 20, 50, 58, &slot, FLAMES);
    one_of_three_flames();
    play_on(3);
    vanish_from(slot);
}
PORT(80068008) void leave_flames(void) {
    for (int n = 0; n < 6; n++) { spawn(0x28, stay_as_flame); sleep(4); }
    leave();
}

// ---- his moves ------------------------------------------------------------------------------------------------------------------------
PORT(8006817c) s32 is_laughing(void) {
    bool heard = false;
    for (s32 n = 0x164; n <= 0x168; n++) if (r800ab940(n) == 3) heard = true;
    return heard;
}
static void laugh(void) { if (!is_laughing()) one_sound(0x164, 5); }

PORT(8006805c) void burning_uppercut(void) {
    obj *o = self->me;
    begin_move(o);
    one_sound(0x14b, 2);
    voice(0, 2);
    start_script(75);
    sleep(1);
    play(o);
    sleep(1);
    self->blow = 12;
    attack(0, 2, 0x10e, 75, 1, 12);
    self->action = 0x603;
    if (blocked == 1) sleep(10);
    self->action = 0x603;
    play_on(4);
    clear_move();
}
TRY_WHEN(burst_ahead, his_file_is_here() && self->me->chr == FIRE_GOD)
PORT(800682c4) void burst_ahead(void) {                         // a process
    s32 slot;
    make_shot_here(self->me->chr, 13, 114, 140, 120, &slot, BLAZES);
    self->me->x += self->a3 == MIRRORED ? -0x5000 : 0x5000;
    set_script(1, 13);
    play_on(4);
    set_rate(3);
    bool hit = false;
    for (int n = 0; n < 13; n++) {
        animate();
        sleep(1);
        if (!hit) hit = hits(15);
    }
    vanish_from(slot);
}
PORT(8006820c) void make_burst_ahead(void) {
    begin_move(self->me);
    sound(0x151);
    laugh();
    spawn(SHOT, burst_ahead);
    for (int n = 0; n < 3; n++) { set_script(1, 12); play_on(5); }
    sleep(7);
}
PORT(80068444) void rise_and_come_down(void) {                  // up out of the picture, and down behind the hero
    obj *o = self->me;
    begin_move(o);
    self->me->speed = 0;
    self->me->fall = -0x80000;
    self->me->gravity = -0x10000;
    self->f394 = o->y;
    sound(0x152);
    laugh();
    spawn(EFFECT, leave_flames);
    for (int n = 0; n < 4; n++) { set_script(1, 11); play_on(6); }
    sleep(40);
    stop(o);
    o->y = self->f394;
    appear_beside_hero(o);
    set_script(0, 33);
    play_on(1);
}
PORT(800686a4) void hold_and_burn(void) {
    u16 harm = 30;
    thrown = hero;
    take_hold(self->me);
    self->a9 = script_for_thrown(1, 10);
    take_health(hero, &harm);
    play_voice(11, 0, my_side(), self->me->chr);
    sound(0x144);
    set_script(1, 0);
    play_on(3);
    sleep(3);
    go_in_front();
    play_both_on(7);
    self->a9 = script_for_thrown(0, 32) + 0x1c;
    sound(0x15e);
    proc *flames = spawn(EFFECT, burn_him);
    flames->f380 = 20;
    flames->f384 = hero.at;
    for (int n = 0; n < 3; n++) {
        set_script(1, 0);
        next_part();
        next_part();
        for (int i = 0; i < 5; i++) { play_both(); sleep(7); }
    }
    let_fly(AT(be_thrown_away_burnt));
    sleep(30);
    stop_sound(0x144);
    play_on(8);
    sleep(30);
}

// He breathes fire
enum { MOUTH = 0x5c00 };
static bool he_breathes(void) { return his_file_is_here() && self->me->chr == FIRE_GOD && with(&proc::f380, self.at); }
TRY_WHEN(hold_as_breath, he_breathes())
PORT(80068a4c) void hold_as_breath(void) {                      // a process: f380 is he
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 3, 70, 100, 40, &slot, BLAZES);
    give_part(he, slot);
    self->me->x += self->a3 == MIRRORED ? -MOUTH : MOUTH;
    show_as_part(3);
}
PORT(80068860) void breathe_fire(void) {
    begin_move(self->me);
    laugh();
    set_script(1, 2);
    play_on(5);
    spawn(SHOT, hold_as_breath)->f380 = self.at;
    sleep(2);
    sound(0x153);
    { acting_as it(self->part->owner); set_script(1, 3); }
    bool hit = false;
    for (int n = 0; n < 20 && !hit; n++) {
        play_with_part(MOUTH, 0);
        for (int i = 0; i < 2; i++) {
            if ((hit = hits(14))) break;
            sleep(1);
        }
    }
    if (hit) for (int n = 0; n < 6; n++) { play_with_part(MOUTH, 0); sleep(4); }
    drop_parts();
    end_of_script(67);
    next_part();
    play_on(5);
}

// ---- his end ---------------------------------------------------------------------------------------------------------------------------------
PORT(80068d94) void hold_hero(void) {                           // a process: once he stands, he watches
    enum { STANDS = 0x303 };
    do sleep(1); while (hero->action != STANDS || hero->in_air);
    hero_waits = 1;
    hero->f3dc = 0;
    own_colours();
    drop_parts();
    send(hero, AT(hero_control));
    leave();
}
TRY_WHEN(fly_as_ember, his_file_is_here())
PORT(80068b48) void fly_as_ember(void) {                        // f380: 1 to the right, -1 to the left
    s32 slot;
    make_shot_here(FIRE_GOD, 19, 0, 48, 48, &slot, BLAZES);
    self->a6 = AT(tumble);
    self->f384 = self->me->y + 0x5a00;
    self->me->flags = self->f380 == -1 ? self->me->flags | MIRRORED : self->me->flags & ~MIRRORED;
    s32 speed = (dice(0x30000) + 0x8000) * self->f380, fall = -0x70000 - dice(0x70000);
    set_script(1, 19);
    play(self->me);
    self->in_air = 1;
    set_speed(self->me, speed);
    self->me->fall = fall;
    sleep(4);
    end_of_script(84);
    play_on(3);
    vanish_from(slot);
}
PORT(80068ce0) void throw_embers(void) {
    for (int n = 0; n < 10; n++)
        for (s32 way = -1; way <= 1; way += 2) {
            proc *p = spawn(ANYBODY, fly_as_ember);
            p->f380 = way;
            p->me = self->me;
            sleep(2);
        }
    leave();
}
TRY_WHEN(blaze, his_file_is_here())
PORT(80069100) void blaze(void) {
    s32 slot;
    make_shot_here(FIRE_GOD, 15, 0, 140, 110, &slot, BLAZES);
    self->me->y += self->f380;
    set_script(1, 15);
    play_on(11);
    vanish_from(slot);
}
PORT(80068e24) void burn_out(void) {
    obj *o = self->me;
    spawn(ANYBODY, hold_hero);
    kill_all(MUSIC_OF_FIGHT, 0xffff);
    self->a0 = 1000;
    self->a2 = -0x20000;
    self->a1 = guest_of(o);
    self->a3 = 0x20000;
    spawn(ANYBODY, look_at_somebody);
    r800a3c08(1);
    S32(0x800ecb28) = 256;
    U8(0x800ecb33) = 1;
    play_song(0x22d);
    begin_move(o);
    one_sound(0x14b, 2);
    set_script(0, 33);
    play_on(2);
    sound(0x144);
    for (int n = 0; n < 4; n++) { set_script(1, 4); play_on(4); voice(2, 4); }
    sound(0x15e);
    play_voice(12, 0, my_side(), self->me->chr);
    static const s32 heights[] = {-0x5000, -0x2800, -0x7800};
    for (s32 height : heights) { sleep(1); spawn(ANYBODY, blaze)->f380 = height; }
    for (int n = 0; n < 5; n++) { set_script(1, 4); play_on(4); }
    sound(0x16d);
    spawn(ANYBODY, throw_embers)->me = self->me;
    proc *flames = spawn(0x28, burn_where_he_was);
    flames->f380 = 14;
    flames->f388 = -0xa00;
    flames->f384 = self.at;
    shake_a_little();
    set_script(1, 5);
    play_on(10);
    shake_a_little();
    stop_sound(0x144);
    take_out(self->me, &scene);
    leave();
}
