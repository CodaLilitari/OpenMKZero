// The god of water: he comes up where he likes, throws water, and rises out of it under the hero.
#include "specials.h"

TRY_AS(2, 3)

enum { COLUMN = 0x35ec0, JET = 0x35e44, FALLS = 0x7851 };       // palettes in his file

static bool is_he(void) { return self->me->chr == WATER_GOD && has_file(0x800ae558 + WATER_GOD * 4) && has_file(U32(0x800ae558 + WATER_GOD * 4)); }

// ---- splashes ----------------------------------------------------------------------------------------------------------------
// Picture n of the water, so big, at a place beside his own; twice, once turned, if both_ways
static bool splash_beside(s32 w, s32 h, s32 dx, s32 dy, s32 n, bool both_ways) {
    s16 slot = reserve_slot(w, h);
    if (slot <= 0) return false;
    self->a0 = self->me->x + dx;
    self->a1 = self->me->y + dy;
    self->a3 = both_ways ? MIRRORED : 0;
    self->a4 = n;
    self->a5 = 1;
    self->a6 = slot;
    self->a2 = self->me->z;
    spawn(EFFECT, splash_there);
    if (both_ways) {
        self->a3 = 0;
        spawn(EFFECT, splash_there);
    }
    return true;
}
PORT(80065c38) void splash_round_hero(void) {
    s16 slot = reserve_slot(76, 64);
    if (slot <= 0) return;
    s32 kept = self->a6;
    self->a3 = MIRRORED;
    self->a4 = 3;
    self->a5 = 1;
    self->a6 = slot;
    spawn(EFFECT, splash_at_hero);
    self->a3 = 0;
    spawn(EFFECT, splash_at_hero);
    self->a6 = kept;
}
PORT(80065cdc) void burst_over_hero(void) {
    s32 kept = self->a6;
    splash_beside(64, 70, 0, -0x5000, 6, true);
    s16 slot = reserve_slot(68, 64);
    if (slot > 0) {
        self->a0 = self->me->x;
        self->a1 = self->me->y - 0x9600;
        self->a3 = MIRRORED;
        self->a4 = 5;
        self->a5 = 1;
        self->a6 = slot;
        self->a2 = self->me->z;
        spawn(EFFECT, splash_there);
    }
    s32 now_kept = self->a6;
    if (splash_beside(64, 64, 0, -0x8200, 2, true)) kept = now_kept;
    self->a6 = kept;
}
static void drops(s32 count, s32 up, s32 aside, bool about) {
    for (s32 n = 0; n < count; n++) {
        self->a0 = self->me->x + (about ? (dice(30) - 15) << 8 : 0);
        self->a1 = self->me->y - (about ? (dice(96) << 8) + 0x5a00 : up);
        self->a2 = self->me->z;
        self->a3 = (dice(2 * aside) - aside) << 8;
        self->a4 = (dice(aside) - aside / 2) << 8;
        spawn(EFFECT, fly_as_big_drop);
    }
}
PORT(80066298) void bubble(void) {
    s16 slot = reserve_slot(36, 32);
    if (slot > 0) {
        s32 kept = self->a6;
        self->a0 = self->me->x + ((dice(30) - 15) << 8);
        self->a1 = self->me->y - (dice(96) << 8) - 0x4600;
        self->a4 = 4;
        self->a3 = 0;
        self->a5 = 1;
        self->a6 = slot;
        self->a2 = self->me->z;
        spawn(EFFECT, splash_there);
        self->a6 = kept;
        one_sound(0xf8, 2);
    }
    drops(4, 0, 0x800, true);
}

// ---- his moves -------------------------------------------------------------------------------------------------------------------
PORT(800660cc) void sink(void) { sound(0xf7); set_script(1, 0); play_on(2); }
PORT(80066110) void come_up_elsewhere(void) {
    s32 far_ = (dice(300) + 100) << 8;
    face_foe(self->me);
    obj *o = self->me;
    o->x = hero->me->x + (o->flags & MIRRORED ? far_ : -far_);
    if (o->x < 0x5d00) o->x += 0x32000;
    if (o->x > 0x333cb) o->x -= 0x32000;
    set_script(1, 13);
    sound(0xf7);
    for (int n = 0; n < 16; n++) {
        play(self->me);
        sleep(1);
        if (n >= 6) react();
    }
    done();
}
TRY_WHEN(spray_jet, is_he())
PORT(80065f74) void spray_jet(void) {                           // a process
    s32 slot;
    make_shot_here(self->me->chr, 0, 140, 0, 0, &slot, JET);
    self->me->gravity = FALLS;
    sound(0xf1);
    set_script(1, 3);
    play_on(3);
    for (int n = 0; n < 3; n++) {
        play(self->me);
        sleep(4);
        if (hits(17)) break;
    }
    play_on(3);
    take_out(self->me, &scene);
    leave();
}
PORT(80065ee4) void spit(void) {
    one_sound(0x107, 5);
    set_script(1, 2);
    play_on(3);
    spawn(SHOT, spray_jet);
    set_script(1, 2);
    next_part();
    play_on(3);
    play_from2(8, 2);
    sleep(30);
    done();
}
PORT(8006569c) void rise_under_hero(void) {
    self->me->x = hero->me->x;
    splash_round_hero();
    sound(0xf7);
    set_script(1, 1);
    play_on(2);
    hits(19);
    play_from2(6, 1);
    self->a6 = 0;
    jump(self->me, 0, -0x70000, FALLS, 4, -1);
    s32 skill = difficulty + self->f3d0;
    if (skill >= 4 && (skill >= 7 || chance(500) != NO) && chance(700) != NO) {
        if (faces_hero() == NO) turn_round(self->me);
        play_from(2, 0);
        sleep(4);
        spit();
    }
}
PORT(8006706c) void rise_and_strike(void) {
    face_foe(self->me);
    self->me->x = hero->me->x + (self->me->flags & MIRRORED ? 100 : -100);
    splash_round_hero();
    sound(0xf7);
    attack_22();
    done();
}

// A column of water where the hero stands
static void burst(proc *maker, s32 slot) {
    burst_over_hero();
    maker->a1 = 1;                                              // it hit him: another one
    vanish_from(slot);
}
TRY_WHEN(rise_as_column, is_he() && with(&proc::a0, hero.at))
PORT(8006592c) void rise_as_column(void) {
    proc *maker = at_address<proc>(self->a0);
    s32 slot;
    self->a0 = hero->me->x;
    self->a1 = self->me->y;
    self->a2 = hero->me->z - 0x100;
    make_shot(self->me->chr, 12, 110, 90, 126, &slot, COLUMN);
    self->me->gravity = FALLS;
    splash_round_hero();
    sound(0xef);
    set_script(1, 12);
    play(self->me);
    sleep(4);
    for (int n = 0; n < 6; n++) {
        if (n >= 3 && hits(18)) burst(maker, slot);
        play(self->me);
        sleep(4);
    }
    set_script(1, 12);
    next_part();
    self->me->y -= 0x1e00;
    for (int n = 0; n < 60; n++) {
        self->me->gravity = FALLS;
        self->me->fall = -0xb47ae;
        if (hits(18)) burst(maker, slot);
        sleep(1);
    }
    vanish_from(slot);
}
static void one_column(void) { self->a0 = self.at; spawn(SHOT, rise_as_column); }
PORT(8006582c) void raise_columns(void) {
    set_script(1, 6);
    play_on(5);
    self->a1 = 0;
    one_column();
    set_script(1, 6);
    next_part();
    play_on(4);
    play_from2(8, 6);
    sleep(30);
    if (self->a1 != 1) { sleep(15); return; }
    self->a1 = 0;
    one_column();
    sleep(40);
    if (self->a1 != 1) return;
    one_column();
    sleep(60);
}

// ---- a ball of water -----------------------------------------------------------------------------------------------------------------
// He forms it between his hands and lets it go: f384 says whether he throws it at the ground.
enum { STANDING_X = 0x6e00, LOW_X = 0x2300, LOW_Y = 0x2800 };
TRY_WHEN(form_ball, is_he() && with(&proc::f380, self.at))
PORT(80067130) void form_ball(void) {                           // a process: f380 is he
    proc *he = at_address<proc>(self->f380);
    s32 slot, dx, dy;
    make_shot_here(self->me->chr, 5, 75, 160, 40, &slot, JET);
    s16 &tilt = S16(guest_of((obj *)self->me) + 0x4e);
    if (!self->f384) {
        self->me->off_x = 0;
        self->me->off_y = 0;
        dx = STANDING_X;
        dy = 0;
        tilt = 0;
    } else {
        self->me->off_x = -108;
        self->me->off_y = 0;
        dx = LOW_X;
        dy = LOW_Y;
        tilt = -512;
    }
    if (self->a3 == MIRRORED) {
        self->me->x -= dx;
        self->me->off_x = -self->me->off_x;
        tilt = -tilt;
    } else self->me->x += dx;
    self->me->y += dy;
    give_part(he, slot);
    show_as_part(5);
}
static bool has_ball(void) { return (u16)self->me->f102 < 1300; }
TRY_WHEN(burst_as_ball, has_ball())
PORT(80067300) void burst_as_ball(void) {
    s32 kept = self->a6;
    s16 slot = reserve_slot(68, 64);
    if (slot > 0) {
        self->a0 = hero->me->x + (self->me->flags & MIRRORED ? 0xf00 : -0xf00);
        self->a1 = self->me->y - (self->f384 ? 0xdc00 : 0x9600);
        self->a3 = MIRRORED;
        self->a4 = 5;
        self->a5 = 1;
        self->a6 = slot;
        self->a2 = self->me->z;
        spawn(EFFECT, splash_there);
        self->a6 = kept;
    }
    for (int n = 0; n < 20; n++) {
        self->a0 = hero->me->x + (self->me->flags & MIRRORED ? 0xf00 : -0xf00);
        self->a1 = self->me->y - 0x9600;
        self->a2 = self->me->z;
        self->a3 = (dice(0x2000) - 0x1000) << 8;
        self->a4 = (dice(0x1000) - 0x800) << 8;
        spawn(EFFECT, fly_as_big_drop);
    }
    sound(0xfd);
    end_of_script(70);
    play_on(3);
    vanish_from(self->me->f102);
}
TRY_WHEN(fly_as_ball, has_ball())
PORT(800675bc) void fly_as_ball(void) {
    bool low = self->f384;
    s32 speed = low ? 0x60000 : 0x80000, fall = low ? -0x60000 : 0;
    u16 blow = low ? 21 : 20, hit = NO;
    sound(0xf0);
    for (int n = 0; n < 5; n++) { play(self->me); sleep(2); }
    self->me->speed = self->a3 == MIRRORED ? -speed : speed;
    self->me->fall = fall;
    do {
        hit = hits_with(self->me, blow);
        if (hit == YES) { stop(self->me); become(burst_as_ball); }
        play(self->me);
        sleep(1);
    } while (!is_leaving_view(self->me, 300));
    vanish_from(self->me->f102);
}
static void throw_ball(int first, bool low, int wait, int frames, s32 blow, s32 after, s32 after_hit, s16 last) {
    obj *o = self->me;
    s32 dx = low ? LOW_X : STANDING_X, dy = low ? LOW_Y : 0;
    begin_move(o);
    set_script(1, low ? 9 : 10);
    for (int n = 0; n < first; n++) { play(o); sleep(wait); }
    play(o);
    proc *p = spawn(SHOT, form_ball);
    p->f384 = low;
    p->f380 = self.at;
    sleep(2);
    obj *ball = self->part;
    { acting_as it(ball->owner); set_script(1, 5); }
    for (int n = 0; n < 4; n++) { play_with_part(dx, dy); sleep(frames); }
    bool hit = hits(blow);
    if (!hit) {
        play_with_part(dx, dy);
        sleep(frames);
        hit = hits(blow);
    }
    self->part = nullptr;
    send(ball->owner, hit ? AT(burst_as_ball) : AT(fly_as_ball));
    sleep(hit ? after_hit : after);
    end_of_script(last);
    play_on(6);
}
PORT(80067818) void throw_ball_ahead(void) { throw_ball(2, false, 6, 2, 14, 60, 30, 75); }
PORT(80067a24) void throw_ball_down(void) { throw_ball(3, true, 2, 1, 13, 50, 20, 74); }

// ---- his end -----------------------------------------------------------------------------------------------------------------------------
// He boils: first up and down, and then away.
static void sway_up(int count, s32 frames, s32 big_x = 0, s32 big_y = 0) {
    for (int n = 0; n < count; n++) {
        play(self->me);
        sleep(frames);
        if (n & 1) bubble();
        if (n != 3 || !big_y) continue;
        s32 kept = self->a6;
        if (splash_beside(96, 96, big_x, big_y, 5, false)) { self->a6 = kept; one_sound(0xf8, 2); }
    }
}
static void sway_down(int count, s32 frames) {                  // the same pictures backwards
    for (int n = 0; n < count; n++) {
        self->script += -1;
        play(self->me);
        self->script += -1;
        sleep(frames);
        if (n & 1) bubble();
    }
}
PORT(80066468) void boil_away(void) {
    enum { HISS = 0x100, HISS_2 = 0x101 };
    spawn(ANYBODY, hold_hero);
    r800a3c08(1);
    kill_all(MUSIC_OF_FIGHT, 0xffff);
    self->a0 = 1000;
    self->a2 = -0x20000;
    self->a3 = 0x20000;
    self->a1 = self->me.at;
    spawn(ANYBODY, look_at_somebody);
    S32(0x800ecb28) = 256;
    U8(0x800ecb33) = 1;
    play_song(0x227);
    if (self->me->look & HIDDEN) {
        self->me->look &= ~HIDDEN;
        face_foe(self->me);
        self->me->x = hero->me->x + (self->me->flags & MIRRORED ? 0xfa00 : -0xfa00);
        set_script(1, 13);
        sound(0xf7);
        play_on(2);
    }
    sound(HISS);
    set_script(0, 50);
    sway_up(6, 8);
    sound(HISS);
    sway_down(5, 8);
    sway_up(6, 8);
    sound(HISS_2);
    sway_down(5, 8);
    sway_up(6, 6, 0xf00, -0x6000);
    sound(HISS_2);
    sway_down(4, 6);
    sway_up(4, 6, -0x800, -0x9000);
    sound(HISS);
    sway_down(3, 6);
    sway_up(3, 6);
    sound(HISS_2);
    sway_down(2, 6);
    sway_up(2, 6);
    sound(HISS);
    sway_down(1, 6);
    sound(HISS);
    for (bool first = true; *self->script; first = false) {
        if (first) {
            sound(0xfd);
            sound(HISS_2);
            sound(0xf1);
            for (int n = 0; n < 3; n++) {
                s16 slot = reserve_slot(68, 64);
                if (slot <= 0) continue;
                s32 kept = self->a6;
                self->a0 = self->me->x + ((dice(30) - 15) << 8);
                self->a1 = self->me->y - 0x3000 * (n + 1);
                self->a4 = 5;
                self->a3 = 0;
                self->a5 = 1;
                self->a6 = slot;
                self->a2 = self->me->z;
                spawn(EFFECT, splash_there);
                self->a6 = kept;
                one_sound(0xf8, 2);
            }
            drops(15, 0x3c00, 0x1000, false);
            drops(15, 0xbe00, 0x1000, false);
        }
        play(self->me);
        sleep(4);
    }
    sleep(10);
    take_out(self->me, &scene);
    leave();
}
