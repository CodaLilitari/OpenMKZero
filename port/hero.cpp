// The hero, under the player's hands. Whatever he does ends in end_move, which starts this routine again.
// The button lists (hero_may) start it with f3dc set to one of the states below.
#include "mkz.h"
#include "play.h"

TRY_AS(1, 3)
#include "level.h"

enum pad { TURN_BUTTON = 1, BLOCK_BUTTON = 8, UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000 };
enum { KEEP = 13 };

enum state {
    ARRIVE, STAND, LEAP_KICK, LEAP_PUNCH, ATTACK_22, ATTACK_19, BLOCK_LOW, ATTACK_20, ATTACK_21, HIGH_PUNCH, LOW_PUNCH,
    BLOCK, KICK, HIGH_KICK, AIR_PUNCH, AIR_KICK, JUMP, CROUCH, CROUCHED, STAND_UP, BLOCKING_LOW, BLOCKING, HELD,
    TURN_STANDING, TURN_CROUCHING,
    WAIT, WALK_LEFT, WALK_RIGHT, PUSH, RUN, LEAP_LEFT, LEAP_RIGHT, HANG, GRIP, DONE,
    PUNCH, PUNCH_AGAIN, OTHER, OTHER_AGAIN, END_COMBO, END_LONG_COMBO
};

PORT(8003cbd0) void set_may(obj *o, u32 list) { (o == hero_obj ? hero_may : foe_may).at = list; }
PORT(8003cd04) u16 holds_block(void) { return *self->buttons & BLOCK_BUTTON ? YES : NO; }
PORT(8003cd38) u16 foe_holds_block(void) { return *self->foe->buttons & BLOCK_BUTTON ? YES : NO; }
PORT(8003cc58) u16 am_i(s32 chr) { return self->me->chr == chr ? YES : NO; }
PORT(8003cc04) void count_leap(void) {                          // two leaps within a second
    GLOBAL(s32, last_leap, 0x800d8010);
    if (S32(0x800d8284) - last_leap < 65) U16(0x800d8160)++;
    last_leap = S32(0x800d8284);
}

// ---- standing about -------------------------------------------------------------------------------------------
PORT(8003a510) void wait_for_start(void) {
    stop(self->me);
    stand();
    if (S32(0x800d8084)) {
        set_may(self->me, NOTHING);
        busy = 1;
    }
    do { sleep(1); animate(); } while (!S16(0x800d8082) || S32(0x800d8084));
    set_may(self->me, MAY_STANDING);
    busy = 0;
}
PORT(8003a5dc) void begin_hero(void) {
    announce();
    self->f3dc = 0;
    become(hero_control);
}

// The breath animation, from the picture nearest to the one he shows
static void find_picture_again(s32 n) {
    self->action = 0x303;
    self->a5 = self->script.at;
    set_script(0, n);
    self->a7 = self->script.at;
    set_rate(table<u8>(0x800aca44)[self->me->chr] >> 1);
    while (S32(self->a7) == 8) self->a7 = S32(self->a7 + 4);
    self->a7 += 24;
    while (S32(self->a7) != 1) self->a7 += 4;
    if ((u32)self->a7 >= (u32)self->a5 && (u32)self->a5 >= self->script.at) self->script.at = self->a5;
}
PORT(80041e8c) void stand(void) { find_picture_again(0); }
PORT(80041fd8) void stand_guarded(void) { find_picture_again(13); }

static void die(obj *o) {
    if (self->action != 0x509) {
        drop_load(self->me);
        drop_form(self->me);
        self->action = 0x502;
        stop(o);
        self->a5 = self->script.at;
        set_script(0, 42);
        play_on(5);
        play_on(5);
        play_sound(16, 0, my_side());
        play_voice(10, 0, my_side(), self->me->chr);
    }
    self->action = 0x502;
    if (self == hero) lose_life();
    for (;;) sleep(1);
}

static state do_stand(obj *o) {
    if (self->action == 0x502) for (;;) sleep(1);
    set_may(self->me, MAY_STANDING);
    if (!self->health && !self->on_rope && !self->in_air) die(o);
    if (self->on_rope) return HANG;
    if (self->me->grip < 0 && hero_may.at != NOTHING) return GRIP;
    if (*self->buttons & DOWN) return CROUCH;
    self->f3c0 = 0;
    stand();
    for (;;) {
        if (!S16(0x800d8082)) return WAIT;
        sleep(1);
        if (holds_block() == YES) return BLOCK;
        u16 b = *self->buttons;
        if (b & RIGHT) return WALK_RIGHT;
        if (b & LEFT) return WALK_LEFT;
        if (b & UP) return JUMP;
        if (b & DOWN) return CROUCH;
        animate();
    }
}

// ---- walking and running -------------------------------------------------------------------------------------------
// How fast, and which way for the way he faces: into a0 and a1
PORT(80042124) s32 walk_forward(void) {
    obj *o = self->me;
    const s16 *speed = &table<s16>(0x800aca64)[o->chr * 2];
    self->a0 = speed[0];
    self->a1 = (o->flags & MIRRORED ? -speed[1] : speed[1]) * 16;
    self->action = 0x305;
    return self->a2 = 1;
}
PORT(800421d8) s32 walk_back(void) {
    obj *o = self->me;
    const s16 *speed = &table<s16>(0x800acadc)[o->chr * 2];
    self->a0 = speed[0];
    self->a1 = (o->flags & MIRRORED ? speed[1] : -speed[1]) * 16;
    self->action = 0x307;
    return self->a2 = 2;
}

static bool hits_wall(s16 since) { return S16(0x800d813e) >= since || S16(0x800d811c) >= since; }
static bool wants_leap(state *next) {
    s32 way = leap_wanted();
    if (way == 1) *next = LEAP_RIGHT;
    if (way == 2) *next = LEAP_LEFT;
    return way != 0;
}
static state come_to_rest(obj *o) { stop(o); return DONE; }
static s32 words_into_script(void) { return absolute((s32)(self->f37c - self->script.at) >> 2); }

static state walk(obj *o, u16 way) {
    obj *me = self->me;
    state next;
    if (me == hero_obj && !S32(0x800d7674) && !S32(0x800d7670)) { me->fec = 0; me->depth = fighters_depth; }
    self->each_frame = way;
    self->a4 = (o->flags & MIRRORED) ^ (way == LEFT ? MIRRORED : 0);
    self->action = 0;
    if (self->on_rope) {                                       // along the edge he holds
        while (self->each_frame & *self->buttons && self->f378 > 0) {
            sleep(1);
            if (wants_leap(&next)) return next;
            self->held->f35c += self->each_frame == LEFT ? -0xc000 : 0xc000;
            self->f378 -= 8;
        }
        return DONE;
    }
    self->action = 0x305;
    self->script.at = 1;
    s32 script;
    if (self->a4) script = walk_back();
    else if (run_wanted() == YES) return RUN;
    else script = walk_forward();
    self->script.at = script;
    set_rate(self->a0);
    set_speed(o, self->a1);
    self->f380 = self->script.at;
    self->f37c = guest_of(set_script(0, self->script.at));
    do {
        if (hits_wall(13)) return PUSH;
        sleep(1);
        if (self->f380 == 1 && run_wanted() == YES) return RUN;
        if (wants_leap(&next)) return next;
        animate();
    } while (self->each_frame & *self->buttons);
    self->a0 = words_into_script();
    return come_to_rest(o);
}

static state push(obj *o) {                                     // against something that may move
    state next;
    self->action = 0x305;
    set_script(1, 39);
    set_rate(4);
    obj *me = self->me;
    if (me->speed < 0) me->flags |= MIRRORED;
    else me->flags &= ~MIRRORED;
    set_speed(self->me, me->speed < 0 ? -0x34000 : 0x34000);
    for (;;) {
        sleep(1);
        if (wants_leap(&next)) return next;
        animate();
        proc *foe = nearest_foe();
        if (!foe || absolute(foe->me->x - hero->me->x) > 0x6400 || absolute(foe->me->y - hero->me->y) > 0x1e00) break;
        if (!(self->each_frame & *self->buttons) || !hits_wall(13)) break;
    }
    S16(0x800d813e) = S16(0x800d811c) = 0;
    self->a0 = words_into_script();
    return come_to_rest(o);
}

static state do_run(obj *o) {
    state next;
    start_run();
    for (;;) {
        if (hits_wall(17)) return PUSH;
        sleep(1);
        if (wants_leap(&next)) return next;
        animate();
        self->a5 = -0x73333;
        u16 b = *self->buttons;
        if (!(b & RIGHT)) {
            if (!(b & LEFT)) break;
            self->a5 = 0x73333;
        }
        if (o->speed == self->a5 || !(self->each_frame & *self->buttons)) break;
    }
    return come_to_rest(o);
}

// ---- up and down --------------------------------------------------------------------------------------------------------
static void swing(s32 by) {                                     // up or down the rope he holds
    proc *rope = self->held;
    rope->f36c = rope->f368;
    self->held->f368 += by;
}

static state do_jump(obj *o) {
    state next;
    if (self->on_rope) {
        self->script.at = 40;
        set_rate(4);
        set_speed(o, 0);
        self->f380 = self->script.at;
        self->f37c = guest_of(set_script(0, self->script.at));
        self->each_frame = UP;
        do {
            o->fall = o->speed = 0;
            swing(-6);
            animate();
            sleep(1);
        } while (self->each_frame & *self->buttons);
        o->fall = 0;
        return come_to_rest(o);
    }
    set_may(self->me, NOTHING);
    if (wants_leap(&next)) return next;
    set_may(o, MAY_JUMPING);
    self->a8 = S16(0x800d81c6) - S16(guest_of(o) + 0x32);
    jump_up(0);
    end_move(o);
    set_script(0, 4);
    self->script += 2;
    play(o);
    return CROUCHED;
}

static state do_crouch(obj *o) {
    if (self->on_rope) {
        self->each_frame = DOWN;
        do {
            o->fall = o->speed = 0;
            swing(6);
            sleep(1);
        } while (self->each_frame & *self->buttons);
        o->fall = 0;
        return come_to_rest(o);
    }
    set_may(self->me, NOTHING);
    crouch();
    return CROUCHED;
}
static state stay_crouched(obj *o) {
    set_may(o, MAY_CROUCHED);
    do {
        self->action = doing::CROUCHES;
        sleep(1);
        self->f3c0++;
        if (holds_block() == YES) return BLOCK_LOW;
    } while (*self->buttons & DOWN);
    return STAND_UP;
}
static state crouched_or_up(void) { return *self->buttons & DOWN ? CROUCHED : STAND_UP; }

// While he blocks, a press of the turn button turns him round.
static void turn_on_press(bool *held) {
    if (!(*self->buttons & TURN_BUTTON)) { *held = false; return; }
    if (!*held) self->me->flags ^= MIRRORED;
    *held = true;
}
static state stay_blocking_low(obj *o, bool *held) {
    do {
        sleep(1);
        turn_on_press(held);
        if (!(*self->buttons & DOWN)) return STAND_UP;
        self->action = 0x701;
        self->f3c0++;
    } while (holds_block() == YES);
    self->action = doing::CROUCHES;
    play_script_back(3, 6);
    set_script(0, 4);
    last_picture();
    play(o);
    return CROUCHED;
}
static state stay_blocking(bool *held) {
    do {
        sleep(1);
        if (*self->buttons & DOWN) return CROUCH;
        turn_on_press(held);
    } while (holds_block() == YES);
    end_block();
    return DONE;
}

static state do_leap(bool right) {
    S16(0x800d813e) = S16(0x800d811c) = 0;
    let_go(self);
    self->me->was_x = self->me->x;
    self->me->was_y = self->me->y;
    count_leap();
    s32 speed = run_wanted() == YES ? 0x64ccc : 0x39999;
    if (right) leap(27, 26, speed, 0x64ccc);
    else leap(26, 27, -speed, -0x64ccc);
    return DONE;
}

static state do_held(obj *o) {                                   // somebody else has him, and says for how long
    GLOBAL(u16, held_how, 0x800d7fa8);
    if (!held_how) return STAND;
    set_may(self->me, NOTHING);
    go_in_front();
    stop(o);
    if (held_how != 0x30c) return DONE;
    set_script(1, 3);
    self->action = 0x30c;
    while (held_how && (play(o) & 3) != 2) sleep(6);
    sleep(6);
    self->script += -2;                                          // and back again
    while ((play(o) & 3) != 2) { self->script += -2; sleep(6); }
    return DONE;
}

// ---- punches in a row: two kinds, and either may follow the other --------------------------------------------------------------
// Which one was pressed next stands in the upper half of a0.
static s16 pressed(void) { return self->a0 >> 16; }

static bool punch(bool other, bool count_blow_later) {
    self->f388 = last_button();
    if (count_blow_later) { swish(); }
    else { self->blow = other ? 3 : 2; swish(); }
    play_one_voice(0, 2, 0, my_side(), self->me->chr);
    if (count_blow_later) self->blow = other ? 3 : 2;
    self->action = other ? doing::OTHER_PUNCH : doing::PUNCH;
    play_on(3);
    return !S16(0x800d7d9a);
}
static state follow(s32 script, s32 parts, state next) {
    end_of_script(script);
    while (parts--) next_part();
    return next;
}
static addr blow_of(obj *o, s32 n) { return U32(U32(0x80010fc8 + o->chr * 4) + n * 4); }
static bool next_press(obj *o, s32 blow, s32 later) {
    return wait_for_button(5, strike(blow_of(o, blow), 0) != NO ? -1 : later) != NO;
}

static state combo(obj *o, state now, s32 *script) {
    switch (now) {
    case PUNCH:
        *script = 14;
        if (!punch(false, false)) return END_COMBO;
        self->a8 = 0;
        if (wait_for_button(5, try_blow(2)) == NO) return END_COMBO;
        if (pressed() == 1) return follow(14, 4, OTHER_AGAIN);
        return pressed() ? END_COMBO : PUNCH_AGAIN;
    case PUNCH_AGAIN:
        *script = 14;
        if (!punch(false, true) || !next_press(o, 2, 2)) return END_LONG_COMBO;
        if (pressed() == 1) return follow(14, 5, OTHER);
        return pressed() ? END_LONG_COMBO : PUNCH;
    case OTHER:
        *script = 15;
        if (!punch(true, false)) return END_COMBO;
        self->a8 = 1;
        if (!next_press(o, 3, 3)) return END_COMBO;
        if (!pressed()) return follow(15, 4, PUNCH_AGAIN);
        return pressed() == 1 ? OTHER_AGAIN : END_COMBO;
    default:
        *script = 15;
        if (!punch(true, false) || !next_press(o, 3, 2)) return END_LONG_COMBO;
        if (!pressed()) return follow(15, 5, PUNCH);
        return pressed() == 1 ? OTHER : END_LONG_COMBO;
    }
}

// ---- hanging on a rope ------------------------------------------------------------------------------------------------------------
PORT(8004802c) void picture_below(s32 first) {
    self->script += -6;
    if ((s32)self->script.at < first) self->script.at = first + 21 * 4;
    play(self->me);
}

static state climb(s32 by, u16 button, u32 pictures, u16 *turned) {
    s32 n = 0;
    for (; n < 4; n++) {
        u16 b = *self->buttons;
        if (!(b & button)) break;
        if (!*turned && b & TURN_BUTTON) return OTHER;          // turn round first
        for (int step = 0; step < 4; step++) {
            swing(by);
            if (!step) { if (button == UP) play(self->me); else picture_below(pictures); }
            if (step == 3) { if (n != 3) sleep(1); break; }
            sleep(1);
            b = *self->buttons;
            if (b == RIGHT) return LEAP_RIGHT;
            if (b == LEFT) return LEAP_LEFT;
            if (!*turned && b & TURN_BUTTON) return OTHER;
        }
    }
    if (n == 4) return DONE;
    for (n = 4 - n; n > 0; n--) { if (button == UP) play(self->me); else picture_below(pictures); }
    sleep(1);
    return DONE;
}

static state hang_on(obj *o) {
    if (place_in_script(self, 0, 40, 8) == -1) {
        set_may(o, MAY_HANGING);
        self->script.at = 40;
        set_rate(2);
        set_speed(o, 0);
        self->f380 = self->script.at;
        self->f37c = guest_of(set_script(0, self->script.at));
        next_part();
        play(self->me);
        sleep(2);
        play(self->me);
        next_part();
    }
    u16 turned = 0;
    u32 pictures = self->script.at;
    animate();
    for (;;) {
        while (S32(0x800d8084)) sleep(1);
        sleep(1);
        set_may(o, MAY_HANGING);
        turned &= *self->buttons;
        if (self->f39c & 0x100) {                               // the rope is gone
            self->held->f36c = self->held->f368;
            self->f39c = 0;
            u16 b = *self->buttons;
            if (b & (LEFT | RIGHT)) {
                self->held->held = nullptr;
                if (self->on_rope) self->f3ec = 12;
                self->held = nullptr;
                self->f39c = 0;
                self->on_rope = 0;
                hero_obj->x += hero_obj->flags & MIRRORED ? 0x2800 : -0x2800;
                hero_obj->depth = fighters_depth;
                hero_obj->was_x = hero_obj->x;
                stand();
                play(self->me);
                return DONE;
            }
            if (!(b & UP)) continue;
        }
        u16 b = *self->buttons & 0xf000;
        if (b == RIGHT) return LEAP_RIGHT;
        if (b == LEFT) return LEAP_LEFT;
        if (ropes[self->held->f380].kind & 0x8000) continue;
        for (state next = OTHER; next == OTHER;) {
            if (!turned && *self->buttons & TURN_BUTTON) {
                start_script(41);
                sleep(4);
                play(o);
                sleep(4);
                play(o);
                sleep(4);
                turn_round(o);
                set_script(0, 40);
                next_part();
                next_part();
                play(o);
                turned = *self->buttons & TURN_BUTTON;
            }
            next = DONE;
            if (*self->buttons & UP) next = climb(-8, UP, pictures, &turned);
            if (next == DONE && *self->buttons & DOWN) next = climb(10, DOWN, pictures, &turned);
            if (next == LEAP_LEFT || next == LEAP_RIGHT) return next;
        }
    }
}

// Holding on to an edge with his feet in the air: up to swing onto it, down to drop
static state grip(obj *o) {
    self->me->look &= ~0x100;
    set_may(o, MAY_HANGING);
    set_script(0, 70);
    start_script(70);
    self->action = 0x30f;
    set_speed(o, 0);
    sleep(4);
    play_on(4);
    set_rate(4);
    for (;;) {
        busy = 1;
        self->action = 0x30f;
        sleep(2);
        animate();
        set_may(o, MAY_HANGING);
        u16 b = *self->buttons;
        if (b & UP) break;
        if (!(b & DOWN)) continue;
        self->action = 0x30a;
        self->ground = 0x7d0000;
        self->me->grip = 0;
        self->me->y += 0x800;
        self->me->was_y += 0xc00;
        self->a6 = 0;
        jump(self->me, KEEP, 0, 0x7851, 4, 22);
        end_move(self->me);
    }
    play_sound(0xa0, 0, my_side());
    play_voice(8, 0, my_side(), self->me->chr);
    set_speed(o, self->me->flags & MIRRORED ? -0x1cccc : 0x1cccc);
    self->me->grip = 0;
    self->action = 0x308;
    set_script(0, 26);
    self->script++;
    play(self->me);
    self->a6 = 0;
    set_may(self->me, IN_LEAP);
    busy = 0;
    jump(self->me, KEEP, -0xf0a3d, 0x7851, 2, -1);
    land();
    end_move(self->me);
    return DONE;
}

// ---- all of it -------------------------------------------------------------------------------------------------------------------------
TRY_WHEN(hero_control, self.at == hero.at && !self->on_rope == !self->held)
PORT(8003a674) void hero_control(void) {
    obj *o = self->me;
    bool turn_held = false;
    s32 script = 0;
    state next = ARRIVE;
    if (!S32(0x800d8084)) {
        if (self->on_rope) next = HANG;
        else { next = (state)self->f3dc; self->f3dc = 0; }
    }
    for (;;) switch (next) {
    case ARRIVE:
        set_may(o, MAY_STANDING);
        self->f3be |= 1;
        if (!S32(0x800d8084)) sleep(1);
        // falls through
    case WAIT: wait_for_start(); // falls through
    case STAND: next = do_stand(o); break;
    case WALK_LEFT: next = walk(o, LEFT); break;
    case WALK_RIGHT: next = walk(o, RIGHT); break;
    case PUSH: next = push(o); break;
    case RUN: next = do_run(o); break;
    case JUMP: next = do_jump(o); break;
    case CROUCH: next = do_crouch(o); break;
    case CROUCHED: next = stay_crouched(o); break;
    case STAND_UP: set_may(self->me, NOTHING); stand_up(); next = DONE; break;
    case BLOCK_LOW: set_may(self->me, NOTHING); block_low(); // falls through
    case BLOCKING_LOW: next = stay_blocking_low(o, &turn_held); break;
    case BLOCK: set_may(self->me, NOTHING); block(); // falls through
    case BLOCKING: next = stay_blocking(&turn_held); break;
    case LEAP_LEFT: next = do_leap(false); break;
    case LEAP_RIGHT: next = do_leap(true); break;
    case HELD: next = do_held(o); break;
    case HANG: next = hang_on(o); break;
    case GRIP: next = grip(o); break;
    case TURN_STANDING: set_may(self->me, NOTHING); turn_standing(); next = DONE; break;
    case TURN_CROUCHING: set_may(self->me, NOTHING); turn_crouching(); next = crouched_or_up(); break;
    case LEAP_KICK: set_may(self->me, NOTHING); leap_kick(); next = DONE; break;
    case LEAP_PUNCH: set_may(self->me, NOTHING); leap_punch(); next = DONE; break;
    case AIR_PUNCH: set_may(self->me, NOTHING); air_attack(0); next = DONE; break;
    case AIR_KICK: set_may(self->me, NOTHING); air_attack(1); next = DONE; break;
    case ATTACK_22: set_may(self->me, NOTHING); attack_22(); next = DONE; break;
    case ATTACK_19: set_may(self->me, NOTHING); attack_19(); next = crouched_or_up(); break;
    case ATTACK_20:
        attack_20();
        self->action = 0x60b;
        sleep((u16)self->a0 == YES ? 16 : 8);
        act(0, 4);
        self->f3c0 += 38;
        next = crouched_or_up();
        break;
    case ATTACK_21:
        attack_21();
        self->action = 0x60b;
        sleep(10);
        act(0, 2);
        self->f3c0 += 8;
        next = crouched_or_up();
        break;
    case KICK:
        set_may(self->me, NOTHING);
        if (holds_back(self) == YES) attack_23();
        else if (foe_near_for_throw() == YES) close_blow();
        else attack_16();
        next = DONE;
        break;
    case HIGH_KICK:
        set_may(self->me, NOTHING);
        if (foe_near_for_throw() == YES) close_blow();
        else if (holds_back(self) == YES) attack_18();
        else attack_17();
        next = DONE;
        break;
    case HIGH_PUNCH:
        set_may(self->me, NOTHING);
        go_in_front();
        if (foe_near_for_blow() == YES) { other_close_blow(); next = DONE; break; }
        stop(o);
        set_script(0, 14);
        next = PUNCH;
        break;
    case LOW_PUNCH:
        stop(o);
        set_may(self->me, NOTHING);
        if (can_throw(o, 80) == YES) become(start_throw);
        go_in_front();
        set_script(0, 15);
        next = OTHER;
        break;
    case PUNCH: case PUNCH_AGAIN: case OTHER: case OTHER_AGAIN: next = combo(o, next, &script); break;
    case END_LONG_COMBO:
    case END_COMBO:
        end_of_script(script);
        if (next == END_LONG_COMBO) next_part();
        next_part();
        next_part();
        play_on(2);
        // falls through
    default:
        end_move(o);
        return;
    }
}

// ---- how near the others are -----------------------------------------------------------------------------------------------------------------
static s32 rows_apart(obj *a, obj *b) { return absolute((a->y >> 8) - (b->y >> 8)); }
static s32 points_apart(obj *a, obj *b) { return absolute((a->x >> 8) - (b->x >> 8)); }

static u16 one_stands_near(void) {
    for (u16 pid = 2; pid < 4; pid++) {
        proc *p = find_process(pid, 0xffff);
        if (!p || p->action == 0x502 || !p->health) continue;
        obj *me = self->me, *o = p->me;
        if (rows_apart(me, o) <= 128 && points_apart(me, o) <= 80 && faces(me, o) != NO && o->y >= p->ground) return YES;
    }
    return NO;
}
PORT(80040030) u16 foe_near_for_blow(void) { return one_stands_near(); }
PORT(80040150) u16 foe_near_for_throw(void) { return one_stands_near(); }


PORT(80040270) u16 can_throw(obj *o, u16 within) {
    if (U16(0x800d820c) || wall_behind(self, 200) == YES) return NO;
    if (self != hero) {
        if (hero->f3d2 != self->f3d2) return NO;
        if (points_apart(self->me, hero->me) < within) { thrown = hero; return YES; }
    }
    for (u16 pid = 2; pid < 4; pid++) {
        proc *p = find_process(pid, 0xffff);
        if (!p || hero->f3d2 != p->f3d2) continue;
        obj *it = p->me, *me = self->me;
        if (it->look & 0x108 || p->action == 0x502 || p->action == 0x304 || it->y < p->ground || rows_apart(me, it) > 128) continue;
        s32 away = points_apart(me, it);
        if (o->path && it->path)
            away = (absolute(me->along - it->along) << 8) / paths[o->path - 1].pace[(u8)(o->along >> 16)] >> 4;
        if (within < away || faces(me, it) == NO || faces(it, me) == NO) continue;
        if (wall_between(it, me)) return NO;
        if (self == hero) counter_throw(p);
        if (p->f3c4 == 0x504 || p->me->chr == 11 || p->me->chr == 29) continue;
        thrown = p;
        p->f3c4 = 0x504;
        return YES;
    }
    return NO;
}

// Some of them are quicker, the more often the harder the game is.
PORT(800405f8) void counter_throw(proc *p) {
    if (!(p->state & 0x100) || chance(table<u16>(0x800acc74)[difficulty]) == NO || p->action == 0x610 || wall_behind(p, 200) == YES) return;
    thrown = hero;
    make_do(AT(start_throw), p);
    sleep(8);
    end_move(self->me);
}
PORT(800406c8) void start_throw(void) {
    throw_him();
    end_move(self->me);
}

// ---- being hit: what is left --------------------------------------------------------------------------------------------------------------------
PORT(8003ff30) u16 take_health(proc *p, u16 *points) {           // YES if that was all he had
    if (p->me->look & 0x800) *points >>= 1;
    if (p->state & 0x2000) *points >>= 1;
    if (p->state & 0x4000 || p->me->chr == 29) *points = 0;
    s16 left = p->health - *points;
    p->health = left > 0 ? left : 0;
    return left > 0 ? NO : YES;
}
PORT(8003ffe4) void nothing_to_do(void) {}
PORT(8003ffec) void narrow(s32 *left, s32 *right, s32 width, s32 how) {
    if (!(how & 1)) return;
    s32 v = (s16)width, by = ((v >> 2) + (v >> 3)) >> 1;
    *left += by;
    *right -= by;
}

// ---- sounds ------------------------------------------------------------------------------------------------------------------------------------------
PORT(8003a31c) void script_rate(void) { self->rate = self->rate_left = next_word(self); }
TRY_WHEN(script_sound, *self->script >= 0 && *self->script < 0x200)
PORT(8003a34c) void script_sound(void) {
    s32 n = next_word(self);
    play_sound(n, 0, self->me->flags & MIRRORED ? 0 : 0x7f);
}
static void one_or_other(s32 a, s32 b) { play_sound(chance(500) == YES ? b : a, 0, my_side()); }
PORT(8003a39c) void swish(void) { one_or_other(29, 2); }
PORT(8003a3ec) void whoosh(void) { one_or_other(28, 27); }
PORT(8003a43c) void step_sound(void) { play_sound(dice(3) + 44, 0, my_side()); }
PORT(8003a47c) void hero_step_sound(void) { one_or_other(33, 32); }
PORT(8003a4cc) void any_step_sound(void) { if (self == hero) hero_step_sound(); else step_sound(); }

// Dust, from the level's own file
TRY_WHEN(puff, U32(0x800d7f7c) >> 24 == 0x80)
PORT(8003a124) void puff(void) {
    self->a0 = self->me->x;
    self->a1 = self->me->y;
    self->a2 = self->me->z;
    ptr<s32> file = {U32(0x800d7f7c)};
    s16 palette = share_palette(file.at + 0x6af48, 256, 0);
    s32 script = dice(1000) < 500 ? 8 : 9;
    new_object(at_address<s32>(file.at + file[script + 65]), 0, file, 1);
    s32 slot = reserve_slot(44, 90);
    if (slot < 0) leave();
    obj *o = self->me;
    o->slot = slot;
    o->x = self->a0;
    o->y = self->a1;
    o->z = self->a2 + 1;
    self->ground = 0;
    o->path = o->speed = o->fall = 0;
    o->flags = 0x40;
    o->look = 0x2002;
    o->height = -10;
    o->palette = palette - 128;
    o->gravity = 0;
    insert(o, &scene);
    set_script(1, script);
    play_on(3);
    play_on(8);
    take_out(self->me, &scene);
    free_slot(slot);
    leave();
}

// ---- blows that need the other one near -------------------------------------------------------------------------------------------------------------------
PORT(80038b10) void close_blow(void) {
    obj *o = self->me;
    begin_move(o);
    u16 hit = attack(2, 1, doing::CLOSE_BLOW, 19, 1, 14);
    if (U32(0x800ac840 + o->chr * 4) && !S16(0x800d7eec)) {
        go_in_front();
        chain(at_address<link>(U32(0x800ac840 + o->chr * 4)));
    }
    self->action = 0x601;
    if (hit == YES) sleep(15);
    act(0, 6);
}
PORT(80038c0c) void act_later(u16 frames) { sleep(16); act(0, frames); }
PORT(80038c44) void other_close_blow(void) {
    obj *o = self->me;
    begin_move(o);
    u8 script = table<u8>(0x800ac8b8)[o->chr];
    self->script = set_script(script >> 7, script & 127);
    if (attack(2, 1, doing::OTHER_CLOSE_BLOW, -1, 5, 15) == YES) {
        go_in_front();
        u32 list = table<u32>(0x800ac7c8)[o->chr];
        if (list && !S16(0x800d7eec)) chain(at_address<link>(list));
        else { self->action = 0x60a; sleep(10); }
    }
    act(0x60a, 3);
}

// A chain of blows: each says which button leads to it, and how long there is to press it
struct link {
    u8 frames, last;            // how long there is; bit 7 in the last one of a group
    u16 script;                 // list (bit 15), number, part
    u8 button, rate;
    u16 after;                  // the script when the chain ends here
    u8 test, blow;
    u16 f0a;
    s32 next;                   // address of the next group, or how long to wait at the end
};
static_assert(sizeof(link) == 16, "link");
static const u32 press_counts[5] = {0x800d8244, 0x800d8250, 0x800d7ff4, 0x800d8234, 0x800d8240};     // by button, for each of the two

PORT(8003935c) void forget_presses(void) {
    s32 who = self->a0 = hero_obj != self->me;
    for (u32 list : press_counts) table<u16>(list)[who] = 0;
}

static void script_part(u16 code) {
    set_script(code >> 15, code >> 8 & 127);
    skip_parts(code & 255);
}
LIMITS(80039308, 0: 0x1001..0x1003)
PORT(80039308) void start_part(u16 code) { script_part(code); }

// Whether the button for one of the group has been pressed, and no other
PORT(80039054) u16 pressed_for(ptr<link> *place) {
    for (ptr<link> l = *place;; l += 1) {
        s32 button = self->a10 = l->button & 15;
        const u16 *when = at_address<u16>(U32(0x800ac76c + button * 8));
        if (when[foe_obj == self->me]) {
            self->a2 = 0;
            self->a1 = hero_obj != self->me;
            for (s32 i = 0; i < 5; i++) if (table<u16>(press_counts[i])[self->a1] && self->a8 != i) self->a2++;
            if (self->a2 < 2) {
                self->a0 = l->test;
                if (!self->a0) { *place = l; return YES; }
                self->a0--;
                if ((u16)guest<u32>(table<u32>(0x800ac8d8)[self->a0], self, self) != NO) { *place = l; return YES; }
            }
        }
        if (l->last & 0x80) return NO;
    }
}

NOT_TRIED(80038d64, close_blow and other_close_blow have the lists for it)
PORT(80038d64) void chain(link *l) {
    ptr<link> now;
    now = l;
    self->a8 = 0;
    self->action = 0x116;
    forget_presses();
    s32 wait;
    for (;;) {
        self->a0 = now->frames;
        if (is_played() == NO) sleep(4);
        else {
            self->rate_left = self->a0;
            sleep(3);
            self->rate_left -= 3;
            bool out = false;
            do {
                sleep(1);
                if (pressed_for(&now) == YES) break;
                self->rate_left -= 3;
                out = !self->rate_left;
            } while (!out);
            if (out) { wait = 5; break; }
        }
        if (foe_in_air() == NO) stop(self->foe_obj);
        forget_presses();
        self->a8 = self->a10;
        if (now->script == 0x1111) guest<>(now->next, now);
        start_part(now->script);
        play_on(now->rate);
        if (strike(table<u32>(0x800129d0)[now->blow], 0) != YES) { sleep(16); wait = 5; break; }
        self->a7 = now.at;
        if (now->next >= 0) { wait = now->next & 0xffff; break; }
        now.at = now->next;
    }
    sleep(wait);
    start_part(now->after);
    if (wall_between_us(self, 210) == YES) become(be_pushed_off);
    play_on(4);
    end_move(self->me);
}

// What a link can ask for beside its button
PORT(800393f8) void note_self(void) { self->each_frame = self.at; }
PORT(80039408) u16 never(void) { return NO; }
PORT(80039410) u16 with_back(void) { return holds_back(self); }
PORT(80039438) u16 with_up(void) { return holds(self, UP); }
PORT(80039460) u16 with_down(void) { return holds(self, DOWN); }
PORT(80039488) u16 with_forward(void) { return holds_to_foe(self); }
PORT(800394b0) u16 half_after_three(void) {
    if (self->foe->hits >= 3) self->foe_obj->look |= 0x800;
    return YES;
}
PORT(800394f8) u16 half_points(void) { self->foe_obj->look |= 0x800; return YES; }
PORT(80039524) u16 foe_in_air(void) { return self->foe_obj->y < self->foe->ground ? YES : NO; }

// ---- for scenes ------------------------------------------------------------------------------------------------------------------
bool stands_or_walks(void) { u16 a = hero->action; return a == 0x303 || a == 0x305 || a == 0x307 || a == 0x30e; }
void stop_hero(void) { hero_waits = 1; hero->f3dc = 0; send(hero, AT(hero_control)); }
void hero_plays(s32 script, u16 rate) {
    hero->rate = rate;
    hero->rate_left = 1;
    hero->script.at = U32(WEAPONS) + table<u32>(U32(WEAPONS))[script];
}
