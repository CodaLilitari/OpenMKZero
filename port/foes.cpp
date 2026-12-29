// What the computer's fighters decide: how to come near, what to do at which distance, and how to answer
// what the hero does. The choices for each character are lists on the disc. Its special moves have files of
// their own.
#include "mkz.h"
#include "play.h"
#include "level.h"

TRY_AS(2, 3)

GLOBAL(u16, still_waiting, 0x800d7dec);

// What a character cannot do, and how it comes: proc::state
enum : u16 { RUNS_UP = 2, NO_CROUCH = 8, NO_LEAP = 0x10, NO_LOW_BLOW = 0x20, NO_SWEEP = 0x40, NO_BLOCK = 0x80,
    ONE_FLOOR = 0x400, BLOCKS_LEAPS = 0x800, OUT_OF_IT = 0x1000 };
enum { BLOCKS_LOW = 0x40 };

// Lists by character: a number of routines, then their addresses. One is taken by chance.
enum : u32 { FROM_FAR = 0x800bc1a8, FROM_MIDDLE = 0x800bc3bc, FROM_NEAR = 0x800bc600, FROM_CLOSE = 0x800bc83c,
    AFTER_RUN = 0x800bcbd0, AFTER_RUN_SKILLED = 0x800bcd8c, AFTER_SWEEP = 0x800bcf50 };
static u32 of_mine(u32 lists) { return U32(lists + self->me->chr * 4); }

static s32 away(void) { return absolute((self->me->x >> 8) - (hero->me->x >> 8)); }
static s32 skill(void) { return difficulty + self->f3d0; }
static bool can(u16 what) { return !(self->state & what); }
#define at_work(routine) (self->func = AT(routine))

// ---- the end of anything ---------------------------------------------------------------------------------------
PORT(8001e83c) void done(void) { end_move(self->me); }
PORT(8001e868) void foe_nothing_here(void) {}
PORT(8001e8ac) void foe_nothing_there(void) {}
PORT(8001afac) void begin_again(void) {
    clear_move();
    self->f3a4 = 0;
}

// ---- chance ------------------------------------------------------------------------------------------------------
// Ten chances of a thousand, by how good he is
LIMITS(8001a398, 0: 0x800abf1c..0x800abf30)
PORT(8001a398) u16 chance_by_skill(const u16 *chances) {
    s16 n = skill();
    return chance(chances[n >= 10 ? 9 : n < 0 ? 0 : n]);
}
NOT_TRIED(8001a414, its list has to be one of them. what_next tries it)
PORT(8001a414) void do_one_of(const u16 *list) {
    guest<>(U32(guest_of(list) + (dice(*list) & 0xffff) * 4));
    end_move(self->me);
}
static void do_one(u32 list) { do_one_of(table<u16>(list)); }
NOT_TRIED(8001a478, it goes on at an address of the list. guard_or_not tries it)
PORT(8001a478) void perhaps(const u32 *what) {
    if (chance((u16)what[0]) != NO) become_at(what[1]);
}

// ---- what he looks at ------------------------------------------------------------------------------------------------
PORT(8001e870) u16 hero_in_air(void) { return hero && hero->me->y < hero->ground ? YES : NO; }
PORT(8001b258) s32 hero_falls(void) { return self->a0 = self->foe_obj->fall; }
PORT(8001b2d0) u16 not_yet(void) { return NO; }
PORT(8001b728) u16 not_that(void) { return NO; }
PORT(8001b36c) u16 hero_reels(void) { return hero_does(self) == 0x503 ? YES : NO; }
PORT(8001b3d8) u16 hero_attacks(void) {
    u16 what = hero_does(self) & 0xff00;
    return what == 0x100 || what == 0x200 ? YES : NO;
}
PORT(8001d7ac) u16 hero_attacks_in_air(void) { return (hero_does(self) & 0xff00) == 0x200 ? YES : NO; }
PORT(8001b44c) u16 hero_comes(void) {
    s32 speed = hero->me->f58;
    if (speed > 0) return foe_on_right(self) == YES ? NO : YES;
    return speed < 0 ? foe_on_right(self) == YES ? YES : NO : NO;
}
// Would what the hero is doing hit him? For the question he takes the hero's place.
PORT(8001b4d8) u16 would_hit(void) {
    proc *me = self;
    ptr<obj> o = me->me;
    self = (proc *)hero;
    u16 answer = strike(U32(U32(0x80010fc8 + hero->me->chr * 4) + hero->blow * 4), 1);
    self = me;
    me->me = o;
    return answer;
}
PORT(8001b560) u16 near_enough(void) { return hero_attacks_in_air() == NO || away() < 110 ? YES : NO; }
PORT(8001b5e0) u16 nearly_near(void) { return hero_attacks_in_air() == NO || away() < 150 ? YES : NO; }

// Is there still floor before him, so far from its end? (The first number does nothing.)
PORT(8001edbc) s32 floor_ahead(s32, s32 margin) {
    const platform *g = &floors[self->f3d2];
    s32 x = self->me->x >> 8;
    if (self->me->flags & MIRRORED) return x >= g->x + g->points[0].x + margin;
    return x <= g->x + g->points[g->count - 1].x - margin;
}

// Something the hero has thrown
PORT(8001cba8) proc *hero_shot(void) {
    self->a1 = 0x700;
    proc *p = first_process;
    while (p && (p->pid & 0xff00) != 0x700) p = p->next;
    return p;
}
PORT(8001c9a8) u16 no_shot(void) { return hero_shot() ? NO : YES; }
struct shape { u16 reach, pad, speed; };                       // of what is thrown
static shape shape_of(const proc *shot) {                       // while it is being made it has none yet: neither reach nor speed
    return shot->buttons ? *(const shape *)(u16 *)shot->buttons : shape{};
}
PORT(8001cee8) s32 shot_soon_at(void) {
    proc *p = hero_shot();
    if (!p) return 10000;
    const shape s = shape_of(p);
    self->a3 = p->me->x;
    self->a2 = s.reach << 8;
    self->a4 = s.speed << 8;
    if (p->me->flags & MIRRORED) { self->a2 = -self->a2; self->a4 = -self->a4; }
    self->a3 += self->a2;
    return self->a3 += self->a4;
}
PORT(8001ce88) u16 shot_is_near(void) { return absolute(shot_soon_at() - self->me->x) <= 0x1a400 ? YES : NO; }

// How often the hero has done this of late
PORT(80060bb8) void find_moves(obj *o) { self->a0 = hero_obj == o ? 0x80108c48 : 0x80109388; }
NOT_TRIED(8001e79c, its place has to be in the list. count_moves tries it)
PORT(8001e79c) void count_move(u16 what) {
    if (U16(self->a0) == what) self->a3++;
    self->a0 += 2;
}
PORT(8001e708) s32 count_moves(u16 what) {
    find_moves(self->me);
    self->a3 = 0;
    for (int i = 0; i < 6; i++) count_move(what);
    return self->a3 ? 1 : 2;
}

// ---- answers --------------------------------------------------------------------------------------------------------------
// Whatever he does, he looks once a frame at what the hero does. A new thing may have an answer in his
// character's lists, one for each kind of action. An answer that comes to nothing lets him go on.
PORT(8001b780) void react(void) {
    self->func |= 0x40000000;
    if (demo || foes_rest || !self->health || hero->state & OUT_OF_IT || U16(0x800d8254)) return;
    u16 what = hero_does(self);
    if (!what || self->f3a4 == what || (self->state & ONE_FLOOR && self->f3d2 != hero->f3d2)) return;
    self->f3a4 = what;
    u32 kind = U32(U32(0x800bd254 + self->me->chr * 4) + (what >> 8) * 4);
    if (!kind) return;
    self->func = 0xdead;
    addr answer = U32(kind + (what & 0xff) * 4);
    if (!answer) return;
    self->func = 0xdeadbeef;
    self->f398.at = self->a8;
    self->f394 = self->a9;
    self->func = answer;
    guest<>(answer, self->a9, (proc *)self, kind + (what & 0xff) * 4, what);
    self->func = 0xabcdef;
}
static void as_before(void) { self->a8 = self->f398.at; self->a9 = self->f394; }

// One of two answers: the better one if he can. What the hero does often he sees coming.
NOT_TRIED(8001e608, it calls what the list has. The answers try it)
PORT(8001e608) void answer_with(u16 what, const u32 *two) {
    s32 n = skill();
    n = n > 9 ? 9 : n < 0 ? 0 : n;
    count_moves(what);
    if (self->a3 < U16(0x800ac080 + n * 2)) {
        if (chance(U16(0x800ac06c + n * 2)) == NO) { as_before(); return; }
        if (chance_by_skill(table<u16>(0x800ac058)) == NO) { guest<>(two[0]); return; }
    }
    guest<>(two[1]);
}
static void answer(u16 what, u32 two) { answer_with(what, table<u32>(two)); }

// ---- standing about ----------------------------------------------------------------------------------------------------------
// Stops, and goes on standing from where he was if he stood already
PORT(8001afd4) void stand_waiting(void) {
    enum { AGAIN = 1, IF_CHARACTER = 8 };
    stop(self->me);
    self->a5 = self->script.at;
    stand();
    play(self->me);
    self->script += -1;
    while (*self->script == IF_CHARACTER) self->script += 5;
    self->a4 = self->script.at;
    while (S32(self->a4) != AGAIN) self->a4 += 4;
    self->a4 -= 4;
    if ((u32)self->a5 >= self->script.at && (u32)self->a4 >= (u32)self->a5) self->script.at = self->a5;
}
PORT(8001a798) void turn_to_hero(void) {
    at_work(turn_to_hero);
    if (faces_hero() == YES) return;
    stop(self->me);
    set_script(0, 3);
    set_rate(2);
    do { sleep(1); react(); animate(); } while (*self->script);
}
PORT(8001a770) void turn_and_think(void) { turn_to_hero(); done(); }

PORT(800187f8) void wait_about(s32 frames) {
    at_work(wait_about);
    stand_waiting();
    u16 left = frames;
    do {
        animate();
        if (!self->f3ac) react();
        if (faces_hero() == NO) become(turn_and_think);
        sleep(1);
    } while (--left);
}
PORT(80018768) void wait_a_moment(void) {
    s32 frames = 1200;
    if (!self->f3ac && !demo && !foes_rest) {
        still_waiting--;
        frames = (dice(64) + 47) & 0xffff;
    }
    wait_about(frames);
    done();
}
// Until something is so, for so many frames
NOT_TRIED(8001892c, it calls what it is given. keep_off and the like try it)
PORT(8001892c) u16 wait_until(s32 frames, addr so) {
    at_work(wait_until);
    stand_waiting();
    u16 left = frames;
    do {
        animate();
        sleep(1);
        react();
        left--;
        if (guest<u16>(so) == YES) return YES;
    } while (left);
    return NO;
}
NOT_TRIED(800189c8, it calls what it is given. block_shot tries it)
PORT(800189c8) u16 wait_while(s32 frames, addr so) {
    at_work(wait_while);
    stand_waiting();
    u16 left = frames;
    do {
        animate();
        react();
        if (guest<u16>(so) == NO) return YES;
        sleep(1);
    } while (--left);
    return NO;
}
NOT_TRIED(80018aac, it calls what it is given. block_shot tries it)
PORT(80018aac) u16 stay_until(s32 frames, addr so) {
    u16 left = frames;
    do {
        sleep(1);
        left--;
        if (guest<u16>(so) == YES) return YES;
    } while (left);
    return NO;
}
PORT(8001a560) void stay_while_attacked(s32 frames) {
    u16 left = frames;
    do sleep(1); while (--left && hero_attacks() == YES);
}
PORT(8001a5c0) void stay_while_in_air(s32 frames) {
    u16 left = frames;
    do sleep(1); while (--left && hero_in_air() == YES);
}

// ---- coming and going --------------------------------------------------------------------------------------------------------------
static void start_walk(void) {
    set_rate(self->a0);
    set_speed(self->me, self->a1);
    set_script(0, self->a2);
}
PORT(8001b170) void go_forward(void) { walk_forward(); start_walk(); }
PORT(8001b104) void go_back(void) { walk_back(); start_walk(); }
PORT(800176b4) s32 end_walk(void) { stop(self->me); return 2; }

static void frame_of_walk(void) {
    if (faces_hero() == NO) become(turn_and_think);
    sleep(1);
    animate();
    react();
}
static void frame_of_approach(void) {
    frame_of_walk();
    if (S16(0x800d7d60)) { sleep(1); done(); }
}
// Up to so near, or for so many frames, or to the end of the floor
PORT(8001717c) s32 walk_up(u16 *frames, s16 near_) {
    at_work(walk_up);
    face_foe(self->me);
    if (floor_ahead(-self->f3a0, 96)) {
        go_forward();
        do frame_of_approach(); while (floor_ahead(-self->f3a0, 96) && away() >= near_ && --*frames);
    }
    return end_walk() & 0xffff;
}
PORT(8001736c) s32 run_up(s32 frames, s16 near_) {
    at_work(run_up);
    u16 left = frames;
    if (floor_ahead(-self->f3a0, 96)) {
        start_run();
        do frame_of_approach(); while (floor_ahead(-self->f3a0, 96) && away() >= near_ && --left);
    }
    return end_walk() & 0xffff;
}
PORT(8001753c) s32 back_off(s32 frames, s16 far_) {
    at_work(back_off);
    face_foe(self->me);
    go_back();
    u16 left = frames;
    do frame_of_walk(); while (far_ >= away() && --left);
    return end_walk() & 0xffff;
}
NOT_TRIED(800186a4, it calls what it is given. back_from_leap tries it)
PORT(800186a4) void back_until(s32 frames, addr so) {
    at_work(back_until);
    face_foe(self->me);
    go_back();
    u16 left = frames;
    do {
        if (faces_hero() == NO) turn_and_think();
        sleep(1);
        animate();
        react();
        left--;
    } while (guest<u16>(so) != YES && left);
}
PORT(80017778) void back_a_step(void) { back_off(64, 115); done(); }
PORT(800177a4) void go_far_back(void) { back_off(128, 230); done(); }

// ---- leaps -----------------------------------------------------------------------------------------------------------------------------
static void leap_numbers(bool right) {
    self->a6 = right ? 0x64ccc : -0x64ccc;
    self->a1 = right ? 26 : 27;
    self->a9 = right ? 0x39999 : -0x39999;
    self->a0 = right ? 27 : 26;
}
PORT(800184b0) void leap_to_hero(void) { leap_numbers(foe_on_right(self) == YES); }
PORT(80018544) void leap_from_hero(void) { leap_numbers(foe_on_right(self) == NO); }

// a6 is called every frame of it
PORT(800181ac) void leap_over_with(void) {
    s32 each = self->a6;
    leap_to_hero();
    self->f380 = each;
    leap(self->a0, self->a1, self->a9, self->a6);
}
PORT(80018184) void leap_over(void) { self->a6 = 0; leap_over_with(); }
PORT(80018128) void leap_off_with(void) {
    s32 each = self->a6;
    leap_from_hero();
    self->a6 = self->f380 = each;
    leap(self->a0, self->a1, self->a9, self->a6);
}
PORT(80018100) void leap_off(void) { self->a6 = 0; leap_off_with(); }
PORT(80017f80) void get_away(void) { leap_from_hero(); leap_off(); }
PORT(800180d8) void leap_and_think(void) { leap_over_with(); done(); }

PORT(80018b8c) void punch_when_above(void) { if (away() < 161) { leap_punch(); done(); } }
PORT(800193b0) void punch_soon(void) { if (away() < 300) { leap_punch(); done(); } }
PORT(80018460) void kick_in_leap(void) { leap_kick(); done(); }
PORT(80018488) void punch_in_leap(void) { leap_punch(); done(); }
PORT(80018314) void attack_in_leap(void) {
    if (away() >= 181) return;
    if (hero_in_air() == YES) become(kick_in_leap);
    become(punch_in_leap);
}
PORT(80019238) void punch_when_past(void) {
    self->a1 = self->me->x >> 8;
    self->a2 = hero->me->x >> 8;
    if (self->me->speed > 0 ? (u32)self->a1 < (u32)self->a2 : (u32)self->a2 < (u32)self->a1) return;
    leap_punch();
    done();
}
PORT(800194a0) void kick_in_jump(void) { if (away() < 371) air_attack(1); }

PORT(800182ac) void leap_at_hero(void) {
    leap_to_hero();
    if (skill() < 4) { leap_over(); return; }
    self->a6 = AT(attack_in_leap);
    leap_over_with();
}
PORT(80018204) void maybe_leap(void) {
    if (!can(NO_LEAP) || self->me->flags & 0x100 || !floor_ahead(-self->f3a0, 160)) done();
    leap_at_hero();
    done();
}
PORT(800178b0) void leap_with_punch(void) {
    if (!can(NO_LEAP)) { sleep(1); done(); }
    leap_to_hero();
    self->a6 = AT(punch_soon);
    leap_over_with();
    done();
}
PORT(80019320) void leap_and_punch(void) { self->a6 = AT(punch_soon); become(leap_and_think); }
PORT(800192cc) void leap_over_shot(void) {
    if (!can(NO_LEAP)) { sleep(2); done(); }
    leap_and_punch();
    done();
}
PORT(8001941c) void jump_and_kick(void) {
    if (self->me->flags & 0x100 || !can(NO_LEAP)) done();
    jump_up(AT(kick_in_jump));
    done();
}

// ---- blocking and crouching ---------------------------------------------------------------------------------------------------------------
PORT(8001add4) void block_attack(void) {
    if (can(NO_BLOCK)) { face_foe(self->me); block(); }
    stay_while_attacked(128);
    done();
}
PORT(8001ae48) void block_leap(void) {
    if (!can(NO_BLOCK)) { stay_while_attacked(128); done(); }
    face_foe(self->me);
    block();
    stay_while_in_air(256);
    done();
}
PORT(8001aebc) void block_crouching(void) {
    stop(self->me);
    face_foe(self->me);
    set_script(0, 6);
    self->action = 0x701;
    play_on(3);
    stay_while_attacked(128);
    done();
}
PORT(8001af34) void block_shot(void) {
    if (!can(NO_BLOCK)) stay_while_attacked(5);
    else {
        wait_while(48, AT(no_shot));
        block();
        stay_until(80, AT(no_shot));
    }
    done();
}
PORT(80017ed0) void leap_or_block(void) {
    if (!can(NO_LEAP)) become(block_attack);
    get_away();
    done();
}
PORT(80018d0c) void rise(void) {                                // the pictures of crouching, backwards
    at_work(rise);
    self->action = 0x301;
    set_script(0, 4);
    self->a8 = self->script.at;
    self->script += 2;
    play(self->me);
    sleep(2);
    react();
    self->script.at = self->a8 + 4;
    play(self->me);
    sleep(2);
    react();
    self->script.at = self->a8;
    play(self->me);
    sleep(2);
}
PORT(80018ce4) void rise_and_think(void) { rise(); done(); }
PORT(8001ab58) void duck(void) {
    self->action = doing::CROUCHES;
    stop(self->me);
    face_foe(self->me);
    set_script(0, 4);
    play(self->me);
    sleep(1);
    play(self->me);
    play_on(1);
}
PORT(8001a620) void lower_guard(void) {
    at_work(lower_guard);
    self->action = 0;
    set_script(0, is_low() == NO ? 12 : 6);
    self->a8 = self->script.at;
    self->script++;
    play(self->me);
    sleep(3);
    react();
    self->script.at = self->a8;
    play(self->me);
    sleep(3);
    if (is_low() == YES) become(rise_and_think);
    done();
}

// ---- blows --------------------------------------------------------------------------------------------------------------------------------------
static u16 strikes(u16 blow, s32 how = 0) { return strike(U32(U32(0x80010fc8 + self->me->chr * 4) + blow * 4), how); }
static bool swing_at(u16 frames, u16 blow) {
    swish();
    play_one_voice(0, 2, 0, my_side(), self->me->chr);
    play_on(frames);
    return strikes(blow) == YES;
}
static void begin_blows(u16 rate, s16 script) {
    self->rate = rate;
    begin_move(self->me);
    set_script(0, script);
}
// Something else instead, if this blow would hit
NOT_TRIED(8001acec, it goes on at the address it is given. The answers try it)
PORT(8001acec) void if_blow_hits(u16 blow, addr then) { if (strikes(blow, 1) != NO) become_at(then); }

PORT(80019850) void do_23(void) { attack_23(); done(); }
PORT(800195e0) void do_22(void) { attack_22(); done(); }
PORT(80019608) void do_16(void) { attack_16(); done(); }
PORT(800190a8) void do_17(void) { attack_17(); done(); }
PORT(8001acc4) void uppercut_if_near(void) { if_blow_hits(8, AT(do_22)); }

PORT(80019504) void sweep_and_go_on(void) {
    u32 list = of_mine(AFTER_SWEEP);
    attack_18();
    done();
    if (hero_reels() == NO) done();
    do_one(list);
}

PORT(80019630) void three_punches(void) {
    begin_move(self->me);
    play_sound(0x30, 0, my_side());
    play_one_voice(0, 2, 0, my_side(), self->me->chr);
    start_script(14);
    sleep(4);
    play(self->me);
    sleep(4);
    bool hit = strikes(0) == YES;
    sleep(4);
    if (hit) { play_on(4); sleep(16); }
    if (!hit) {
        play(self->me);
        hit = strikes(0) == YES;
        if (hit) { play_on(4); sleep(16); }
        else sleep(4);
    }
    if (!hit) {
        play(self->me);
        hit = strikes(0) == YES;
        sleep(hit ? 16 : 4);
    }
    play_on(4);
    if (hit) wait_about(240);
    done();
}

LIMITS(80019a68, 0: 1..6, 2: 0..27, 3: 0..40)
PORT(80019a68) void blows_while_they_hit(s32 n, u16 rate, s32 blow, s16 script) {
    begin_blows(rate, script);
    u16 left = n;
    for (bool second = false;; second = !second) {
        play_on(3);
        left--;
        if (strikes(blow) == NO || !left) {
            end_of_script(script);
            if (second) next_part();
            break;
        }
        sleep(self->rate);
    }
    next_part();
    next_part();
    play_on(3);
}
LIMITS(80019c0c, 1: 0..27, 3: 0..40)
PORT(80019c0c) void two_blows(u16 rate, u16 blow, s32, s16 script) {
    begin_blows(rate, script);
    sleep(swing_at(rate, blow) ? 8 : 4);
    sleep(swing_at(rate, blow) ? 8 : 4);
    play_on(rate);
}
LIMITS(80019f64, 1: 0..27, 2: 0..40)
PORT(80019f64) void two_slow_blows(u16 rate, u16 blow, s16 script) {
    begin_blows(rate, script);
    sleep(swing_at(rate, blow) ? 10 : 6);
    sleep(swing_at(rate, blow) ? 10 : 6);
    play_on(rate);
}
LIMITS(8001a0f8, 1: 0..27, 2: 0..27, 3: 0..40)
PORT(8001a0f8) void blow_and_turn(u16 rate, u16 first, u16 second, s16 script) {
    begin_blows(rate, script);
    sleep(swing_at(rate, first) ? 10 : 6);
    go_behind();
    sleep(swing_at(rate, second) ? 14 : rate);
}
LIMITS(8001a294, 1: 0..27, 2: 0..40)
PORT(8001a294) void one_blow(u16 rate, u16 blow, s16 script) {
    begin_blows(rate, script);
    sleep(swing_at(3, blow) ? 8 : 12);
    next_part();
    next_part();
    play_on(2);
}
PORT(80019878) void two_punches(void) { two_slow_blows(3, 2, 14); done(); }
PORT(80019a40) void two_punches_then_think(void) { two_punches(); done(); }
PORT(800198dc) void heavy_punch(void) { one_blow(16, 2, 14); done(); }
PORT(8001990c) void heavy_high_punch(void) { one_blow(16, 3, 15); done(); }
PORT(8001993c) void quick_punches(void) { two_blows(4, 2, 2, 14); done(); }
PORT(80019970) void punch_and_turn(void) { blow_and_turn(4, 3, 3, 15); done(); }
PORT(800199a4) void quick_claws(void) { two_blows(4, 26, 2, 14); done(); }
PORT(80019a0c) void high_punches_up(void) { blows_while_they_hit(4, 4, 3, 15); done(); }
PORT(80018dd8) void punch_back(void) {
    if (not_yet() == YES || hero_in_air() == YES) become(two_punches_then_think);
    done();
}
PORT(80018ff4) void close_blow_or_punches(void) {
    if (hero_in_air() == YES) become(high_punches_up);
    close_blow();
    done();
}
PORT(80018e9c) void close_blows(void) {
    if (hero_in_air() == YES) become(high_punches_up);
    if (hero_is_low() == YES && can(NO_LOW_BLOW)) become(close_blow_or_punches);
    other_close_blow();
    done();
}

// ---- coming near, and then ... -----------------------------------------------------------------------------------------------------------------------
static void walk_near(s16 near_) { u16 frames = 0x1900; walk_up(&frames, near_); }
static void maybe_over(void) { if (hero->state & OUT_OF_IT) wait_a_moment(); }

// Sometimes he keeps his guard, and the more so the better he is.
static u16 guards(void) { return hero_in_air() == NO ? NO : chance_by_skill(table<u16>(0x800abf1c)); }
PORT(800170b4) u16 foresees_leap(void) { return guards(); }

TRY_WHEN(walk_to_near, self->me->chr != SHINNOK)                // his list leads back here. He never asks it
PORT(800177d0) void walk_to_near(void) {
    if (S16(0x800d7d60)) { sleep(1); done(); }
    walk_near(90);
    from_near();
}
PORT(80017820) void leap_or_walk(void) {
    if (away() < 120 || away() > 300) walk_to_near();
    leap_to_hero();
    self->a6 = AT(punch_when_above);
    leap_over_with();
    done();
}
PORT(8001791c) void come_near(void) {
    if (S16(0x800d7d60)) { sleep(1); done(); }
    if (skill() < 4 && can(NO_LEAP)) become(leap_or_walk);
    become(run_to_near);
}
PORT(80017a50) void run_to_near(void) {
    u32 list = of_mine(AFTER_RUN);
    run_up(64, 70);
    maybe_over();
    if (skill() >= 5) become(after_run_skilled);
    if (hero_is_low() == YES && can(NO_LOW_BLOW)) become(close_blow_or_punches);
    s16 low;
    if (hero_blocks(&low, 0) == NO && chance(200) == YES && can(NO_SWEEP)) become(sweep_and_go_on);
    do_one(list);
}
PORT(80017cc4) void after_run_skilled(void) { do_one(of_mine(AFTER_RUN_SKILLED)); }

// Something to throw, if he has it
PORT(80017e38) void throw_something(void) {
    self->a0 = S16(0x800bc03c + self->me->chr * 2);
    if (self->a0 < 0) walk_to_near();
    else throw_ice(self->a0 & 0xffff);
}
PORT(80017e9c) u16 may_throw(void) { return skill() >= 2 ? YES : NO; }
TRY_WHEN(walk_instead, self->me->chr != SHINNOK)
PORT(80017da4) void walk_instead(void) { walk_to_near(); }
PORT(80017dc4) void answer_from_afar(void) {
    if (self->me->flags & 0x100) { sleep(1); done(); }
    if (may_throw() == NO) walk_instead();
    throw_something();
}

PORT(800190d0) void sneak_up(void) {
    u16 frames = 64;
    walk_up(&frames, 70);
    if (!frames) done();
    leap_past();
}
PORT(8001911c) void leap_past(void) {
    if (!can(NO_LEAP)) become(block_attack);
    self->a6 = AT(punch_when_past);
    become(leap_and_think);
}
PORT(8001aa08) void leap_and_away(void) { leap_at_hero(); leap_or_block(); }
PORT(8001a8f8) void leap_or_away(void) {
    if (foe_on_right(self) == YES) become(leap_and_away);
    become(leap_or_block);
}
PORT(8001aa38) void duck_and_rise(void) { duck(); stay_while_attacked(128); rise_and_think(); }
PORT(8001aa68) void duck_and_strike(void) {
    if (!can(NO_CROUCH)) become(block_attack);
    duck();
    if (faces_hero() == NO) { set_script(0, 5); play_on(4); }
    stay_while_attacked(256);
    uppercut_if_near();
    by_distance();
}
PORT(80019584) void sweep_or_duck(void) {
    if (can(NO_SWEEP)) sweep_and_go_on();
    else if (can(NO_CROUCH)) block_attack();
    duck_and_strike();
}

// ---- what next? ------------------------------------------------------------------------------------------------------------------------------------------
PORT(80018bf8) void guard_or_not(void) {
    s32 n = skill();
    u32 list;
    if (self->f3ac || demo || foes_rest) list = 0x800d75d8;
    else if (n >= 7) return;
    else list = n < 0 ? 0x800d75d0 : n < 2 ? 0x800d75c8 : n < 4 ? 0x800d75c0 : n < 6 ? 0x800d75b8 : 0x800d75b0;
    perhaps(table<u32>(list));
}
PORT(800176e0) void while_hero_reels(void) {
    if (away() < 120 && !(self->me->flags & 0x100)) { back_a_step(); return; }
    wait_while(96, AT(hero_reels));
    done();
}

// Everything he does ends here.
static bool knows_his_rope(void) { self->f39c = any(2) ? 0x8000 | any(8) : 0; return true; }
TRY_WHEN(what_next, knows_his_rope())
PORT(800163d0) void what_next(void) {
    enum { BIG_ONE = 29 };
    if (self->me->chr == BIG_ONE) {
        if (self->me->tag == 0x40) become(reach_out_with_arm);
        become(hover_and_fight);
    }
    at_work(what_next);
    if (self->f39c) {                                           // he is off the rope
        self->f39c &= 0x7fff;
        ropes[self->f39c].kind &= ~0x4000;
        self->f39c = 0;
    }
    begin_again();
    first_moves();
    see_if_beaten();
    react();
    stand();
    if (!(hero->state & OUT_OF_IT) && faces_hero() == NO) become(turn_and_think);
    if (is_low() == YES) rise();
    guard_or_not();
    if (hero_reels() == YES) become(while_hero_reels);
    if (hero->action == 0x502) { wait_a_moment(); return; }
    by_distance();
}
PORT(80016714) void by_distance(void) {
    at_work(by_distance);
    maybe_over();
    if (!hero->health) wait_a_moment();
    if (self->state & ONE_FLOOR && self->f3d2 != hero->f3d2) wait_a_moment();
    if (absolute(self->me->y - hero->me->y) > 0x6e00) wait_a_moment();
    turn_to_hero();
    s32 far_ = self->a3 = away();
    if (far_ < 120) become(from_close);
    if (far_ < 140) become(from_near);
    if (far_ < 300) become(from_middle);
    become(from_far);
}
PORT(80016a70) void from_far(void) {
    maybe_over();
    u32 list = of_mine(FROM_FAR);
    if (foresees_leap() == NO) { do_one(list); return; }
    become(answer_from_afar);
}
PORT(80016b80) void from_middle(void) {
    maybe_over();
    u32 list = of_mine(FROM_MIDDLE);
    if (foresees_leap() == NO || !can(NO_LEAP)) { do_one(list); return; }
    become(maybe_leap);
}
static void against_crouching(void) {                           // one of them has something of his own for it
    if (self->me->chr != 11 || hero_is_low() != YES) return;
    s32 n = skill();
    if (n >= 8 || (n >= 4 && chance_by_skill(table<u16>(0x800ac06c)) == YES)) do_columns();
    else back_a_step();
}
PORT(80016ca4) void from_near(void) {
    maybe_over();
    against_crouching();
    u32 list = of_mine(FROM_NEAR);
    if (foresees_leap() == NO || !can(NO_LEAP)) { do_one(list); return; }
    if (hero_comes() == YES) become(jump_and_kick);
    become(leap_over_shot);
}
PORT(80016ef0) void from_close(void) {
    maybe_over();
    against_crouching();
    u32 list = of_mine(FROM_CLOSE);
    if (foresees_leap() == NO || !can(NO_LEAP)) { do_one(list); return; }
    become(jump_and_kick);
}

// ---- how they come ------------------------------------------------------------------------------------------------------------------------------------------
PORT(8001b730) void take_abilities(void) {
    self->f3be &= 0xfffe;
    still_waiting = 2;
    self->state |= U32(0x800abe7c + self->me->chr * 4);
}
static void two_in_view(s32 least, s32 most) {                  // a camera that keeps both of them in the picture
    ptr<proc> p = spawn(0x51, show_both);
    p->f380 = least;
    p->f384 = most;
}
PORT(8001e8b4) void announce(void) {
    enum { FIRE_GOD = 12, BIG_ONE = 29 };
    if (self->me->chr == FIRE_GOD) {
        stop_sound(0x14a);
        play_sound(0x14a, 0, my_side());
        two_in_view(600, 750);
    }
    if (self->me->chr == BIG_ONE)
        for (u16 pid = 2; pid < 4; pid++)
            if (!find_process(pid, 0xffff) && self->pid != pid) { spawn(pid, be_the_arm)->f394 = guest_of(self); break; }
    u16 chr = self->me->chr;
    if (chr == 11 || chr == 27 || chr == BIG_ONE) two_in_view(512, 800);
    chr = self->me->chr;
    if (chr == 13 || chr == 28 || chr == 19) two_in_view(512, 600);
}
PORT(80016344) void begin_thinking(void) { become(what_next); }
PORT(800162ac) void begin_as_foe(void) { take_abilities(); become(begin_thinking); }
PORT(80016184) void foe_arrives(void) {
    announce();
    if (self->me->chr == 7) become(circle_hero);
    become(begin_as_foe);
}

// One who hangs on a rope until the hero is below
TRY_WHEN(wait_on_rope, knows_his_rope())
PORT(80015ec0) void wait_on_rope(void) {
    announce();
    take_abilities();
    begin_again();
    if (faces_hero() == NO) become(turn_and_think);
    stop(self->me);
    if (self->ground < 0x7530) self->me->y = self->ground;
    ropes[self->f39c & 0x7fff].kind |= 0x4000;
    start_script(40);
    play(self->me);
    s32 far_;
    do {
        sleep(2);
        rope *r = &ropes[self->f39c & 0x7fff];
        r->kind |= 0x4000;
        r->kind |= self->f39c & 0x7fff;
        s32 x = (hero->me->x >> 8) - (self->me->x >> 8), y = (hero->me->y >> 8) - (self->me->y >> 8);
        far_ = hero ? x * x + y * y : 100000;
    } while (far_ > 0x4000);
    play(self->me);
    sleep(6);
    become(what_next);
}

// One who flies round and round him, and drops something when he is right above
PORT(8001ea88) void circle_hero(void) {
    GLOBAL(s32, counting, 0x800d7b1c);
    GLOBAL(s32, turns, 0x800d7b20);
    enum { FAST = 0xc0000 };
    take_abilities();
    begin_again();
    stand();
    self->me->look &= ~HAS_SHADOW;
    play(self->me);
    for (s32 speed = FAST, wait = 64;; wait -= wait > 0) {
        sleep(2);
        self->me->flags = speed > 0 ? self->me->flags | MIRRORED : self->me->flags & ~MIRRORED;
        self->me->speed = speed;
        self->me->z = hero->me->z;
        s32 above = (self->me->y - hero_obj->y) >> 8;
        self->me->fall = above < -340 ? step_up(self->me->fall, 0x8000, FAST)
                                      : step_down(self->me->fall, 0x8000, above >= -191 ? -FAST : 0);
        s32 x = self->me->x >> 8, his = hero_obj->x >> 8;
        if (his + 2048 < x || x < his - 2048) {
            speed = his + 2048 < x ? -FAST : FAST;
            if (counting) turns++;
        }
        s32 beside = (self->me->x >> 8) - (hero_obj->x >> 8);
        if (beside * beside < 2048 && !wait && absolute((self->me->z >> 8) - (hero->me->z >> 8)) < 64) {
            self->a0 = self->me->x;
            self->a1 = self->me->y - 0x6c00;
            self->a2 = self->me->z;
            wait = 64;
            self->a3 = self->me->speed >> 3;
            spawn(0x15, throw_bomb);
        }
    }
}

// Before anything else: some come running from behind, and one shows himself
PORT(8001efd4) void run_up_first(void) {
    if (faces_hero() == YES) {
        stop(self->me);
        set_script(0, 3);
        set_rate(1);
        do { sleep(1); react(); animate(); } while (*self->script);
    }
    s32 far_ = dice(600) + 199;
    start_run();
    do {
        sleep(1);
        animate();
        react();
    } while (floor_ahead(-self->f3a0, 96) && far_ >= away());
    if (is_out_of_view(self->me) && chance(500) == YES)
        self->me->x = hero->me->x + (self->me->x < hero->me->x ? 0x1c200 : -0x1c200);
    done();
}
PORT(8001ef5c) void maybe_run_up(void) {
    bool runs = self->state & RUNS_UP && self->me->chr == 10;
    self->state &= ~RUNS_UP;
    if (runs) run_up_first();
}
PORT(8001ee64) void first_moves(void) {
    obj *o = self->me;
    if (o->chr == 10) maybe_run_up();
    else if (o->chr == 11 && o->look & HIDDEN) {
        o->look &= ~HIDDEN;
        if (difficulty < 3) become(come_up_elsewhere);
        do_one(0x800ac094);
    }
}

// ---- his answers to what the hero does -----------------------------------------------------------------------------------------------------------------------
// They stand in the characters' lists by the hero's action.
PORT(8001b920) void answer_leap(void) {
    if ((difficulty && U16(0x800d8160) >= 11) || chance_by_skill(table<u16>(0x800abf30)) != NO) {
        if (hero_comes() == YES) meet_leap();
        else if (!can(NO_LEAP)) { if (away() < 130) become(block_leap); }
        else if (away() < 86) leap_with_punch();
    }
    as_before();
}
PORT(8001bb20) void meet_leap(void) {
    if (hero_falls() <= 0) {
        addr own = U32(0x800abf44 + self->me->chr * 4);
        if (!can(NO_LEAP) && !can(BLOCKS_LEAPS)) {
            if (!own) become(block_leap);
            guest<>(own, (proc *)self);
        }
        if (away() < 120) {
            if (!can(BLOCKS_LEAPS)) become(block_leap);
            become(do_16);
        }
        s32 far_ = away();
        if (far_ < 280) sleep(1);
        else {
            if (far_ < 380) {
                if (!can(NO_LEAP)) become(block_leap);
                become(jump_and_kick);
            }
            if (far_ < 530) {
                if (!can(NO_LEAP)) become(block_leap);
                become(leap_with_punch);
            }
            if (own) guest<>(own);
            else sleep(1);
        }
    }
    as_before();
}
PORT(8001c128) u16 hero_lands(void) {
    if (hero_falls() < 0) return NO;
    return self->foe->ground - S16(guest_of((obj *)self->foe_obj) + 0x32) < 106 ? YES : NO;
}
PORT(8001c088) void back_from_leap(void) { back_until(64, AT(hero_lands)); become(answer_from_afar); }
PORT(8001c7d8) void wait_for_landing(void) {
    u16 frames = 48;
    if (away() >= 201) leap_at_hero();
    walk_up(&frames, 57);
    if (hero_in_air() == NO) from_close();
    if (self->foe->ground - S16(guest_of((obj *)self->foe_obj) + 0x32) < 15) do_22();
    jump_and_kick();
}

// What he throws
static void block_or_sweep(void) {
    if (!can(NO_SWEEP)) become(block_shot);
    if_blow_hits(4, AT(sweep_and_go_on));
}
PORT(8001c18c) void answer_shot(void) { answer(hero_does(self), 0x800abfbc); }
PORT(8001c1c4) void run_into_shot(void) {
    block_or_sweep();
    wait_while(48, AT(no_shot));
    come_near();
}
PORT(8001c28c) void leap_shot(void) { block_or_sweep(); over_shot(); }
PORT(8001c344) void crouch_under_shot(void) { block_or_sweep(); under_shot(); }
static void quan_chi_answers(void) {
    if (self->me->chr == 27 && chance_by_skill(table<u16>(0x800abf30)) == YES && absolute(self->me->x - hero->me->x) > 0x12c00)
        become(do_go_and_come);
}
PORT(8001c3fc) void answer_shot_2(void) { quan_chi_answers(); answer(hero_does(self), 0x800abfc4); }
PORT(8001c524) void answer_shot_3(void) { quan_chi_answers(); answer(hero_does(self), 0x800abfcc); }
PORT(8001c64c) void answer_low_shot(void) {
    if (skill() >= 3) {
        block_or_sweep();
        if (hero_shot()) become(block_shot);
    }
    as_before();
}
PORT(8001cdb0) void leap_shot_later(void) {
    sleep(6);
    wait_until(32, AT(shot_is_near));
    become(leap_over_shot);
}
PORT(8001cbfc) void over_shot(void) {
    if (away() < 289 || self->me->chr == 3 || !can(NO_LEAP)) become(block_shot);
    become(leap_shot_later);
}
PORT(8001c9d8) void wait_for_shot(void) {
    self->a8 = 32;
    do {
        sleep(1);
        if (!--self->a8 || find_process(0x700, 0xf00)) return;
        self->a1 = hero_does(self);
    } while (self->a1 && self->a1 != 0x604 && self->a1 < 0x100);
}
PORT(8001ca78) void let_shot_pass(void) {                       // it goes over his head
    for (;;) {
        sleep(1);
        proc *p = hero_shot();
        if (!p) return;
        const shape s = shape_of(p);
        bool left = p->me->flags & MIRRORED;
        self->a0 = p->buttons.at;
        self->a2 = left ? -s.reach : s.reach;
        self->a4 = left ? -(s.speed * 3) : s.speed * 3;
        self->a3 = (p->me->x >> 8) + self->a2 - self->a4;
        self->a2 = self->me->x >> 8;
        if (left) {
            self->a1 = self->a2;
            self->a2 = self->a3;
            self->a3 = self->a1;
        }
        if ((u32)self->a3 >= (u32)self->a2) { p->action = 0x505; return; }
    }
}
PORT(8001c8a8) void under_shot(void) {
    if (!can(NO_CROUCH)) become(block_shot);
    crouch();
    wait_for_shot();
    let_shot_pass();
    rise_and_think();
}

// Blows
PORT(8001e5e0) u16 forgets(void) { return chance_by_skill(table<u16>(0x800ac058)); }
PORT(8001d2f0) u16 thinks_of_it(void) { return forgets() == NO ? YES : NO; }
static void strike_if_near(void) {
    if_blow_hits(8, AT(do_22));
    block_or_sweep();
}
PORT(8001cfa4) void answer_throw(void) {
    if (thinks_of_it() == YES) { as_before(); return; }
    strike_if_near();
    if (away() >= 130) answer_from_afar();
    done();
}
PORT(8001d0f4) void answer_slide(void) {
    if (thinks_of_it() == YES) { as_before(); return; }
    strike_if_near();
    do_one(0x800abfd4);
}
PORT(8001d324) void answer_jump_kick(void) { answer(hero_does(self), 0x800abfe0); }
PORT(8001d35c) void block_jump_kick(void) {
    if (hero_comes() == NO) { as_before(); return; }
    wait_until(48, AT(near_enough));
    become(block_attack);
}
PORT(8001d434) void answer_jump_punch(void) { answer(hero_does(self), 0x800abfe8); }
PORT(8001d46c) void block_jump_punch(void) {
    if (hero_comes() == NO) {
        if (away() < 57) become(block_attack);
        if (would_hit() == YES) become(block_attack);
    } else if (would_hit() != YES) {
        if (away() < 144) become(block_attack);
        if (chance(500) == NO) become(leap_or_block);
        wait_until(48, AT(nearly_near));
        if (away() >= 144) done();
        become(block_attack);
    }
    as_before();
}
PORT(8001d7e8) void answer_if_it_hits(void) {
    if (would_hit() == NO) { as_before(); return; }
    answer(hero_does(self), 0x800abff0);
}
PORT(8001d858) void duck_and_uppercut(void) {
    if (self->me->chr >= 21 && self->me->chr < 25) do_cast_low();
    if (!can(NO_CROUCH)) become(block_attack);
    duck();
    stay_while_attacked(128);
    strike_if_near();
    done();
}
PORT(8001d9f8) void answer_near(void) {
    if (away() < 87) answer(hero_does(self), 0x800abff8);
    as_before();
}
PORT(8001da84) void block_if_it_hits(void) {
    if (would_hit() == NO) { as_before(); return; }
    block_attack();
}
PORT(8001dbe8) void answer_sweep(void) { sweep_too(); answer(hero_does(self), 0x800ac010); }
PORT(8001dc28) void punch_or_block(void) {
    if (chance_by_skill(table<u16>(0x800ac018)) == NO) become(block_attack);
    if (away() < 66) become(punch_back);
    become(block_attack);
}
PORT(8001dde0) void sweep_too(void) {
    if (skill() < 2 || self->action != 0x309) return;
    if (away() < 64) punch_back();
    else sweep_and_go_on();
}
PORT(8001de84) void answer_low_kick(void) {
    if (skill() >= 3 && (self->action == 0x507 || self->action == 0x309)) get_low_or_away();
    if (would_hit() == YES) answer(hero_does(self), 0x800ac02c);
    as_before();
}
PORT(8001df34) void get_low_or_away(void) {
    if (not_that() == YES) become(block_crouching);
    become(leap_or_block);
}
PORT(8001e080) void answer_punch(s32 what) {
    if (hero_faces_me() != NO) {
        s32 far_ = away();
        if (far_ >= 201) { self->f3a4 = 0; as_before(); return; }
        if (far_ < 180) block_attack();
        answer(what, 0x800ac034);
    }
    as_before();
}
PORT(8001e040) void answer_punch_1(void) { answer_punch(doing::PUNCH); }
PORT(8001e060) void answer_punch_2(void) { answer_punch(doing::OTHER_PUNCH); }
PORT(8001e1ac) void answer_kick(s32 what) {
    if (would_hit() == YES) answer(what, 0x800ac03c);
    if (away() < 170) {
        if (!can(NO_SWEEP)) become(block_attack);
        sweep_and_go_on();
    }
    as_before();
}
PORT(8001e14c) void answer_kick_5(void) { answer_kick(doing::ROUNDHOUSE); }
PORT(8001e16c) void answer_kick_3(void) { answer_kick(doing::CROUCHING_PUNCH); }
PORT(8001e18c) void answer_kick_4(void) { answer_kick(doing::LOW_BLOW); }
PORT(8001e2e4) void duck_or_sweep(void) {
    if (hero_does(self) == 0x104) become(block_attack);
    if (strikes(8, 1) == YES) { if (can(NO_CROUCH)) become(duck_and_strike); }
    else if (can(NO_SWEEP)) become(sweep_and_go_on);
    become(block_attack);
}
