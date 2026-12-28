// Shinnok as he is at the end: he hovers, throws light and has an arm with a will of its own. Nobody can beat
// him with blows. The hero has to freeze him and take the amulet from him.
#include "specials.h"
#include "level.h"

TRY_AS(2, 3)

enum { HIS_LIGHT = 0x2e66c, TALL = 126, THROWS = 0x21, ARM = 0x40 };        // proc::action, obj::tag
GLOBAL(s16, amulet_taken, 0x800d7ad6);
static bool is_he(void) { return self->me->chr == SHINNOK && has_file(0x800d7fe8); }
static s32 far_from(const obj *o) { return absolute(o->x - hero->me->x) >> 8; }

PORT(8006faa4) void rings_of_shinnok(void) { spread_rings(64, 0, 48, 90, 13); leave(); }
static void spark(s32 x, const obj *o, s32 up) { spark_at(x, o->y - up, o->z, AT(rings_of_shinnok)); }
static void noise_of_hit(void) { sound(blocked == 1 ? 0x1ca : 0x1cb); }
static void play_for(int pictures, s32 frames) { while (pictures--) { play(self->me); sleep(frames); } }

// ---- hovering: up and down around the height y ------------------------------------------------------------------------------
static void play_hovering(s32 *speed, s32 y, int pictures, s32 frames_) {
    while (pictures--) { play(self->me); bob(speed, y, frames_); }
}
PORT(800713fc) u16 hover_and_turn(s32 *speed, s32 y) {          // NO if he looks at the hero already
    u16 right = foe_on_right(self);
    if (!right) return YES;
    if ((right == YES ? 0 : MIRRORED) == (self->me->flags & MIRRORED)) return NO;
    set_script(0, 3);
    play_hovering(speed, y, 3, 2);
    set_script(0, 0);
    return YES;
}
PORT(800714ec) void hover_at_distance(s32 *speed, s32 y) {      // neither far nor near
    enum { FAR = 341, NEAR = 250, NEAR_ENOUGH = 261, FAR_ENOUGH = 400, FAST = 0x18000 };
    obj *o = self->me;
    s32 away = far_from(o);
    bool come = away >= FAR;
    if (come || away < NEAR) {
        set_script(0, come ? 1 : 2);
        if (come) set_speed_to(self, o, FAST); else set_speed_from(self, o, FAST);
        do {
            play(o);
            if (hover_and_turn(speed, y) == YES) break;
            bob(speed, y, 2);
        } while (come ? far_from(o) >= NEAR_ENOUGH : far_from(o) < FAR_ENOUGH);
    }
    stop(o);
    set_script(0, 0);
}
PORT(800716ac) void hover_and_mock(s32 *speed, s32 y) {
    one_sound(0x1d7, 3);
    for (int n = 0; n < 30; n++) { hover_and_turn(speed, y); play_hovering(speed, y, 1, 3); }
}
PORT(8006fc60) void hover_and_laugh(s32 *speed, s32 y) {
    static const u8 pictures[] = {4, 4, 3};
    one_sound(0x1da, 2);
    set_script(1, 0);
    play_hovering(speed, y, 5, 4);
    for (int part = 0; part < 3; part++) {
        end_of_script(65);
        for (int n = 0; n < part; n++) next_part();
        play_hovering(speed, y, pictures[part], 4);
    }
    set_script(0, 0);
}

// ---- light that falls before him ---------------------------------------------------------------------------------------------
TRY_WHEN(form_falling_light, is_he() && with(&proc::f380, self.at))
PORT(8006fdb0) void form_falling_light(void) {
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 2, TALL, 40, 40, &slot, HIS_LIGHT);
    self->me->x += ahead(self->me, -0x200);
    self->me->y += 0x200;
    give_part(he, slot);
    show_as_part(2);
}
TRY_WHEN(fall_as_light, is_he())
PORT(8006febc) void fall_as_light(void) {
    enum { BELOW = 0xa000 };
    s32 floor = floors[floor_under(48, self->me->x >> 8, self->me->y >> 8)].y << 8, slot;
    make_shot_here(self->me->chr, 2, TALL, 40, 40, &slot, HIS_LIGHT);
    self->me->x += ahead(self->me, -0x200);
    set_speed(self->me, ahead(self->me, 0x80000));
    self->me->y += 0x200;
    self->me->fall = 0x80000;
    end_of_script(67);
    set_rate(3);
    do {
        if (hits(16)) break;
        animate();
        sleep(1);
    } while (self->me->y < floor + BELOW);
    stop(self->me);
    spark(self->me->x, self->me, 0xc000);
    sound(0x1cb);
    set_script(1, 6);
    self->me->y += 0x3c00;
    play_on(2);
    take_out(self->me, &scene);
    free_slot(slot);
    leave();
}
PORT(800701b4) void throw_light_down(void) {
    stop(self->me);
    self->action = THROWS;
    set_script(1, 1);
    play(self->me);
    sound(0x1e4);
    spawn(SHOT, form_falling_light)->f380 = self.at;
    sleep(2);
    { acting_as it(self->part->owner); set_script(1, 2); }
    set_script(1, 1);
    for (int n = 0; n < 7; n++) { play_with_part(-0x200, 0x200); sleep(2); }
    spawn(SHOT, fall_as_light)->f380 = self.at;
    play_with_part(-0x200, 0x200);
    self->action = 0;
    sleep(24);
    drop_parts();
    sleep(3);
    end_of_script(66);
    play_on(4);
    set_script(0, 0);
}

// ---- three beams, one of which stays away --------------------------------------------------------------------------------------------
TRY_WHEN(form_beam, is_he() && with(&proc::f380, self.at))
PORT(8007031c) void form_beam(void) {                           // f384 before him and f388 lower
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 4, TALL, 100, 40, &slot, HIS_LIGHT);
    self->me->x += ahead(self->me, self->f384);
    self->me->y += self->f388;
    give_part(he, slot);
    show_as_part(4);
}
static bool has_slot(void) { return (u16)self->me->f102 < 1300; }
TRY_WHEN(burst_as_beam, has_slot())
PORT(80070430) void burst_as_beam(void) {
    enum { BESIDE = 0x1e00 };
    obj *o = self->me;
    noise_of_hit();
    stop(o);
    set_script(1, 6);
    o->x = hero->me->x + (o->flags & MIRRORED ? BESIDE : -BESIDE);
    spark(o->x, o, 0x10000);
    play_on(2);
    vanish_from(o->f102);
}
TRY_WHEN(fly_as_beam, has_slot())
PORT(800705a0) void fly_as_beam(void) {
    obj *o = self->me;
    o->speed = ahead(o, 0x60000);
    set_rate(3);
    do {
        if (strike(blow_of(o, 23), 0) == YES) burst_as_beam();
        animate();
        sleep(1);
    } while (!is_leaving_view(o, 70));
    vanish_from(o->f102);
}
PORT(800706a0) void throw_two_beams(void) {
    static const struct { s32 before, lower; s32 blow; } beams[] = {{0x3200, 0x9000, 17}, {0x5000, 0x6400, 19}, {0x5a00, 0x3a00, 21}};
    obj *o = self->me;
    stop(o);
    self->action = THROWS;
    int left_out = dice(1000) < 500 ? 0 : 2;
    set_script(1, 3);
    play_for(3, 3);
    play(o);
    for (int n = 0; n < 3; n++) {
        if (n == left_out) play_for(1, 3);
        else {
            const auto &b = beams[n];
            sound(0x1e7);
            proc *p = spawn(SHOT, form_beam);
            p->f384 = b.before;
            p->f388 = b.lower;
            p->f380 = self.at;
            sleep(2);
            ptr<proc> maker = self->part->owner;
            { acting_as it(maker); set_script(1, 4); }
            for (int i = 0; i < 3; i++) { play_with_part(b.before, b.lower); sleep(1); }
            for (int i = 0; i < 2; i++) { play_with_part(b.before, b.lower); sleep(2); }
            bool hit = hits(b.blow);
            if (!hit) { play_with_part(b.before, b.lower); sleep(2); hit = hits(b.blow + 1); }
            drop_part_as(maker, hit ? AT(burst_as_beam) : AT(fly_as_beam));
        }
        sleep(4);
        next_part();
        play(o);
    }
    self->action = 0;
    sleep(2);
    end_of_script(68);
    next_part();
    next_part();
    play_on(4);
    set_script(0, 0);
}

// ---- a comet --------------------------------------------------------------------------------------------------------------------------------
TRY_WHEN(gleam, is_he())
PORT(8006fae0) void gleam(void) {
    s32 slot;
    make_shot_here(self->me->chr, 6, TALL, 40, 40, &slot, HIS_LIGHT);
    self->me->y += 0x5400;
    set_script(1, 4);
    play_for(3, 4);
    vanish_from(slot);
}
PORT(8006fbf4) void hover_and_gleam(s32 *speed, s32 y) { spawn(SHOT, gleam); for (int n = 0; n < 5; n++) bob(speed, y, 2); }
TRY_WHEN(stay_behind_comet, is_he())
PORT(80070a30) void stay_behind_comet(void) {
    s32 slot;
    make_shot_here(self->me->chr, 6, TALL, 40, 40, &slot, HIS_LIGHT);
    stop(self->me);
    set_script(1, 6);
    play_on(1);
    vanish_from(slot);
}
TRY_WHEN(fly_as_comet, is_he())
PORT(80070ae4) void fly_as_comet(void) {
    enum { BESIDE = 0x1400 };
    s32 slot;
    make_shot_here(self->me->chr, 6, TALL, 40, 40, &slot, HIS_LIGHT);
    self->me->y += 0x5400;
    set_script(1, 4);
    play_for(3, 4);
    set_speed(self->me, ahead(self->me, 0x90000));
    for (int n = 0;;) {
        sleep(1);
        n++;
        if (hits(12)) {
            stop(self->me);
            noise_of_hit();
            spark(hero->me->x + (self->me->flags & MIRRORED ? BESIDE : -BESIDE), self->me, 0x10000);
            spawn(SHOT, stay_behind_comet);
            break;
        }
        if (n == 3) { spawn(SHOT, stay_behind_comet); n = 0; }
        if (is_leaving_view(self->me, 150)) break;
    }
    vanish_from(slot);
}
PORT(80070e18) void throw_comet(void) {
    obj *o = self->me;
    stop(o);
    self->action = THROWS;
    set_script(1, 7);
    play_for(4, 3);
    play(o);
    sound(0x1e3);
    spawn(SHOT, fly_as_comet);
    sleep(40);
    self->action = 0;
    sleep(40);
    end_of_script(72);
    play_on(3);
    set_script(0, 0);
}

// ---- the arm: a process with an object of its own -----------------------------------------------------------------------------------------------------
// f394 is he, f398 his object. It comes out when the hero is near or has thrown something.
static bool is_arm(void) { self->f394 = self.at; self->f398 = self->me; return is_he(); }
TRY_WHEN(reach_out_with_arm, is_arm())
PORT(80070efc) void reach_out_with_arm(void) {
    enum { REACH = 300, HERO_SHOT = 0x700, AWAY = -0x25800, HUM = 0x1e6 };
    obj *arm = self->me;
    proc *he = at_address<proc>(self->f394);
    const obj *body = self->f398;
    for (;;) {
        arm->y = body->y + AWAY;
        proc *shot;
        do {
            do {
                sleep(1);
                s32 away = far_from(body);
                shot = find_process(HERO_SHOT, 0xffff);
                if (away < REACH || shot) break;
            } while (true);
        } while (he->action == THROWS || amulet_taken);
        set_script(1, 5);
        if (shot) self->script += 2;
        sound(HUM);
        set_rate(3);
        s32 pause = 0, n = 0;
        do {
            self->in_air = 1;
            arm->flags = body->flags & ~0x1000;
            arm->x = body->x + (body->flags & MIRRORED ? -0x1c00 : 0x1c00);
            arm->y = body->y - 0xa00;
            arm->z = body->z - 1;
            animate();
            sleep(1);
            if (pause) pause--;
            else if (strike(blow_of(arm, 24), 0) == YES) {
                pause = 10;
                sound(0x1e5);
                he->f384 = 1;                                   // he laughs about it
            }
            n++;
        } while ((far_from(body) < REACH || find_process(HERO_SHOT, 0xffff) || n < 20) && he->action != THROWS && !amulet_taken);
        stop_sound(HUM);
        end_of_script(70);
        play_on(3);
    }
}
TRY_WHEN(be_the_arm, is_he())
PORT(800711d4) void be_the_arm(void) {
    ptr<obj> body = self->me;
    s32 slot;
    make_shot_here(body->chr, 5, TALL, 40, 100, &slot, HIS_LIGHT);
    self->health = 166;
    self->in_air = 1;
    self->me->tag = ARM;
    self->f398 = body;
    self->me->flags &= ~0x1000;
    light_up(self->me, 128);
    become(reach_out_with_arm);
}

// ---- what he does ----------------------------------------------------------------------------------------------------------------------------------------------
PORT(80071748) void hover_and_fight(void) {
    obj *o = self->me;
    s32 speed = -0x2800, patience = table<u16>(0x800af258)[difficulty];
    s32 y = (floors[floor_under(48, o->x >> 8, o->y >> 8)].y << 8) - 0x400;
    begin_move(o);
    self->in_air = 1;
    self->f384 = 0;
    set_script(0, 0);
    self->action = 0;
    for (bool mocks = true;;) {
        if (mocks) hover_and_mock(&speed, y);
        mocks = false;
        u32 away = far_from(o);
        hover_and_turn(&speed, y);
        play_hovering(&speed, y, 1, 3);
        if (self->f384 == 1) {
            if (dice(1000) < 500) hover_and_laugh(&speed, y);
            self->f384 = 0;
        }
        switch (dice(9)) {
        case 1: case 2: case 3: if (away < 250 || away > 400) hover_at_distance(&speed, y); break;
        case 4: case 5: if (away >= 1 && away < 240) throw_light_down(); break;
        case 6: if (away > 200 && away < 600) throw_two_beams(); break;
        case 7:
            if (away > 200 && away < 600 && !find_process(SHOT, 0xffff)) { hover_and_gleam(&speed, y); throw_comet(); }
            break;
        case 8: mocks = dice(1000) < 400; break;
        default: {
            s32 n = 0;
            do play_hovering(&speed, y, 1, 3); while (++n < patience && !self->f384);
        }
        }
    }
}

// Frozen: now the hero can take the amulet.
NOT_TRIED(80071a10, it ends in the fortress)
PORT(80071a10) void fall_without_amulet(void) {
    obj *o = self->me;
    sound(0x1d6);
    set_script(1, 8);
    while ((play(o) & 3) != 2) { set_speed(o, 0); sleep(13); }
    guest<>(0x8013193c, o);
}
PORT(80071a9c) void wait_frozen(void) {
    enum { ACTION = 2, NEAR = 0x6e00, REACHES = 0x30c, AMULET = 35 };
    const obj *o = self->me;
    s32 thaws = table<u16>(0x800af26c)[difficulty], n = 0;
    bool takes = false;
    do {
        if (*hero->buttons & ACTION && absolute(hero->me->x - o->x) < NEAR && hero_in_air() == NO) takes = true;
        n++;
        sleep(1);
    } while (n < thaws && !takes);
    if (!takes) return;
    kill_all(MUSIC_OF_FIGHT, 0xffff);
    eye_distance = 512;
    reaching = REACHES;
    S16(0x800d7a94) = 0;
    eye.limited = 0;
    hero->f3dc = 0x16;
    send(hero, AT(hero_control));
    amulet_taken = 1;
    take_thing(AMULET);
    self->f3b8 = 0;
    self->me->look |= 0x100;
    own_colours();
    thud();
    lie(3, 1);
    sleep(4);
    hero_waits = 1;
    become(fall_without_amulet);
}
