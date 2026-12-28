// The hero's special moves: the buttons that start them, what he must have learnt and how much power he needs,
// and the ones without ice: the slides and the run.
#include "specials.h"

TRY_AS(1, 1)

// ---- may he? Each move has a question of its own -------------------------------------------------------------------------
enum { ICE = 0x700, AFTER_IMAGES = 0x123, THROWS_ICE = 0x1a, TOO_FAST = 0xb4782 };
enum { SLIDES = 0x210, SLIDES_FAST = 0x215, RUNS = 0x1e, BLASTS = 0x1f, SWEPT = 0x30f };    // proc::action
GLOBAL(s16, ice_on_a_floor, 0x800d7d60);
GLOBAL(s32, last_slide, 0x800d8038);
static bool has_learnt(s32 moves) { return moves_for(points) >= moves; }
static bool can_form_ice(void) { return self->action != THROWS_ICE && !find_process(ICE, 0xffff) && !ice_on_a_floor; }

PORT(80072c4c) u16 looks_left(void) { return self->me->flags & MIRRORED ? YES : NO; }
PORT(80072c80) u16 does_look_right(void) { return self->me->flags & MIRRORED ? NO : YES; }
PORT(80072cb4) u16 may_leave_statue(void) {
    enum { COST = 96, PAUSE = 256 };
    if (hero_obj->fall > TOO_FAST || level == WIND) return NO;
    s32 slot = reserve_slot(128, 128);
    if (slot < 0) return NO;
    free_slot(slot);
    if (hero->f356 < COST || !has_learnt(5) || now - S32(0x800d7dd0) < PAUSE) return NO;
    hero->f356 -= COST;
    return YES;
}
PORT(80072d9c) u16 may_throw_ice(void) {
    enum { COST = 32 };
    if (hero_obj->fall > TOO_FAST || hero->on_rope || hero->me->path || hero->f356 < COST) return NO;
    bool in_air = hero->me->y < hero->ground;
    return can_form_ice() && has_learnt(in_air ? 4 : 1) ? YES : NO;
}
PORT(80072ef4) u16 may_throw_ice_up(void) { return can_form_ice() && has_learnt(3) ? YES : NO; }
PORT(800731e4) u16 is_somebody_frozen(void) {
    for (int n = 0; n < 4; n++) {
        const proc *p = find_process(2 + n, 0xffff);
        if (p && p->action == FROZEN) return YES;
    }
    return NO;
}
PORT(80072f68) u16 may_freeze_floor(void) {
    return is_somebody_frozen() != YES && !find_process(ICE, 0xffff) && !ice_on_a_floor && has_learnt(3) ? YES : NO;
}
PORT(80072fdc) u16 stands_one_dazed(void) {                     // right before him, face to face
    enum { NEAR = 0x8d00, FAR = 0xa400 };
    if (last_scene != DAZED) return NO;
    for (int n = 0; n < 4; n++) {
        proc *p = find_process(2 + n, 0xffff);
        if (!p || (p->me->chr != SCORPION && p->me->chr != SAREENA)) continue;
        const obj *o = p->me;
        s32 away = absolute(o->x - hero_obj->x);
        if ((o->flags & MIRRORED) == (hero_obj->flags & MIRRORED) || away < NEAR || away > FAR || o->y != hero_obj->y) return NO;
        dazed_one = p;
        return YES;
    }
    return NO;
}
PORT(8007310c) u16 may_blast(void) {
    enum { ALL = 166 };
    if (hero->f356 < ALL || !has_learnt(9)) return NO;
    hero->f356 -= ALL;
    return YES;
}
PORT(800774d8) u16 may_run(void) { return hero->f356 >= 128 && has_learnt(8) ? YES : NO; }
PORT(800734cc) void nothing_yet(void) {}

// ---- the buttons ------------------------------------------------------------------------------------------------------------------
struct special {                                                // an entry of a list on the disc
    u16 held, held_by_foe;      // no other buttons may be down
    s32 rule;                   // 0: not in the air. 1: not while he does something. Others: always
    addr when, what;
    u16 within, first[13];      // so many ticks. Then what he pressed before: six for each way he may face
};
static_assert(sizeof(special) == 0x2c && offsetof(special, within) == 0x10, "special");

PORT(80064a8c) u16 buttons_of(obj *o) { return (o != hero_obj ? U16(0x800d7f6e) : (u16)pad_now) & 0xfc; }
static bool is_the_foe(const obj *o) { return guest_of(o) == foe_obj.at; }
PORT(800649e4) u16 holds_just(obj *o, u16 by_hero, u16 by_foe) { return (is_the_foe(o) ? by_foe : by_hero) == buttons_of(o) ? YES : NO; }
PORT(80064a34) s32 holds_no_other(obj *o, u16 by_hero, u16 by_foe) { return ~(is_the_foe(o) ? by_foe : by_hero) & buttons_of(o) ? 2 : 1; }
TRY_WITH(was_pressed, 2, 0x80012b94 + 16 + any(2) * 44)
PORT(800728a0) u16 was_pressed(u16 held, u16 held_by_foe, const u16 *order) {
    enum { FOR_ONE_WAY = 6, NEW_ONES = 6 };
    s32 clock = now;
    if (holds_no_other(self->me, held, held_by_foe) == 2) return NO;
    u16 within = *order++;
    if (!within) return YES;
    bool to_left = looks_right(self->me) == NO;
    ptr<s32> list;
    s32 place = *order >= NEW_ONES ? buttons_when(&list) : buttons_down(&list);
    if (to_left) order += FOR_ONE_WAY;
    s32 press = 0;
    for (; *order; order++) {
        press = earlier_button(&place, list);
        if (*order != press >> 16) return NO;
    }
    return within < (u32)((clock & 0xffff) - (press & 0xffff)) ? NO : YES;
}
NOT_TRIED(8007272c, it is for a process that serves another one)
PORT(8007272c) void interrupt(u16 rule, addr func) {            // whoever stands in each_frame does this now
    proc *p = at_address<proc>(self->each_frame);
    if (rule == 0) {
        u16 in_air;
        {
            acting_as him(p);
            in_air = is_in_air();
            if (self->me == hero_obj) in_air = hero->f39c & 0x100 ? 0 : hero->in_air | hero->on_rope;
        }
        if (in_air) leave();
    } else if (rule == 1 && p->f3be & 0x1c) leave();
    send(p, func);
    leave();
}
NOT_TRIED(80072b4c, it is for a process that serves another one)
PORT(80072b4c) void look_for_special(const special *s) {        // a process
    for (; s->held; s++) {
        if (was_pressed(s->held, s->held_by_foe, &s->within) != YES) continue;
        if (s->when && guest<u16>(s->when) == NO) leave();
        if (s->rule == 0 || s->rule == 1) interrupt(s->rule, s->what);
    }
    leave();
}
static bool may_slide(s32 action, s32 moves, s32 buttons) {
    enum { PAUSE = 64 };
    if (holds_back(self) == NO || !has_learnt(moves) || holds_just(self->me, buttons, buttons) == NO) return false;
    u16 does = hero->action;
    return does != action && does != RUNS && does != BLASTS && does != SWEPT && busy != 1 && now - last_slide >= PAUSE;
}
PORT(80064708) void look_for_slide(void) {
    if (!may_slide(SLIDES, 2, 0xc8) || !hero->health) return;
    let_go(self);
    interrupt(0, AT(start_slide));
}
PORT(8006481c) void look_for_fast_slide(void) {
    if (!may_slide(SLIDES_FAST, 7, 0x98) || hero->f356 < 96) return;
    let_go(self);
    interrupt(0, AT(slide_fast));
}
PORT(8006454c) void specials_of_triangle(void) { look_for_special(table<special>(0x80012c20)); }
PORT(80064574) void specials_of_square(void) {
    if (busy) return;
    look_for_fast_slide();
    look_for_special(table<special>(0x80012cb0));
}
PORT(8006465c) void specials_of_circle(void) { look_for_slide(); look_for_special(table<special>(0x80012bf0)); leave(); }
PORT(80064694) void specials_of_block(void) { look_for_slide(); look_for_fast_slide(); leave(); }
PORT(800646c4) void specials_of_cross(void) {
    if (busy) return;
    look_for_slide();
    look_for_fast_slide();
    look_for_special(table<special>(0x80012b94));
}

// ---- what they start -----------------------------------------------------------------------------------------------------------------------------
PORT(80075fd4) void no_special(void) { leave(); }
PORT(80075ff4) void begin_numbered(u16 n) {
    enum { COUNT = 22 };
    if (n >= COUNT) { end_move(self->me); return; }
    become_at(table<u32>(0x800af28c)[n]);
}
PORT(80064c60) void turn_and_end_1(void) { turn_standing(); end_move(self->me); }
PORT(80064c98) void turn_and_end_2(void) { turn_standing(); end_move(self->me); }
PORT(80064cd0) void start_statue(void) { begin_numbered(4); }
PORT(80064cf0) void start_slide(void) { busy = 1; sound(0x1f); begin_numbered(16); }
PORT(80072608) void start_uppercut(void) {
    set_may(self->me, NOTHING);
    uppercut();
    end_move(hero_obj);
}

// ---- slides ------------------------------------------------------------------------------------------------------------------------------------------
enum { SLIDE_SPEED = 0xacccc };
PORT(8007725c) void rise_from_slide(obj *o) {
    play_from2(1, 2);
    sleep(4);
    play_from2(0, 2);
    sleep(4);
    last_slide = now;
    end_move(o);
}
static void begin_slide(void) {
    set_speed(self->me, ahead(self->me, SLIDE_SPEED));
    set_script(1, 2);
    set_rate(2);
}
PORT(80076a7c) void slide(void) {
    obj *o = self->me;
    self->action = SLIDES;
    begin_move(o);
    begin_slide();
    self->a8 = 28;
    do {
        sleep(1);
        animate();
        if (self->a8 < 21 && strike(blow_of(o, 16), 0) == YES) {
            if (blocked) break;
            play_from2(2, 2);
            set_speed(o, o->speed >> 1);
            sleep(3);
            stop(o);
            sleep(16);
            rise_from_slide(o);
        }
    } while (--self->a8 && o->speed);
    stop(o);
    o->look = (o->look & ~8) | 4;
    self->action = 0x613;
    sleep(22);
    rise_from_slide(o);
}
PORT(80076c50) void leave_after_images(void) {                  // a process: for a0 ticks
    enum { COUNT = 8 };
    ptr<obj> images[COUNT] = {};
    u32 n = 0;
    do for (int i = 0; i < COUNT; i++) {
        if (!images[i]) {
            obj *o = new_blank();
            images[i] = o;
            memcpy((void *)o, (const void *)(const obj *)hero->me, sizeof *o);
            o->next = nullptr;
            o->flags |= 0x2000;
            o->look |= 0x2000;
            o->look &= ~HAS_SHADOW;
            o->speed = 0;
            o->fall = 0;
            o->depth = 0;
            o->tint_r = o->tint_g = o->tint_b = 128;
            insert(o, &scene);
        }
        for (ptr<obj> &image : images) {                        // they fade
            if (!image) continue;
            image->tint_r -= 20;
            image->tint_g -= 20;
            image->tint_b -= 20;
            if (image->tint_r < 0) { take_out(image, &scene); image = nullptr; }
        }
        n++;
        sleep(1);
    } while (n < (u32)self->a0);
    for (ptr<obj> &image : images) if (image) take_out(image, &scene);
    leave();
}
PORT(800770b4) void slide_fast(void) {
    obj *o = self->me;
    self->action = SLIDES_FAST;
    begin_move(o);
    hero->f356 -= 96;
    begin_slide();
    sound(0x4e);
    not_pushed = 40;
    self->a8 = 34;
    int n = 0;
    do {
        sleep(1);
        animate();
        if (n++ == 4) { self->a0 = 30; spawn(AFTER_IMAGES, leave_after_images); }
        if (self->a8 < 33) strike(blow_of(o, 16), 0);
    } while (--self->a8 && o->speed);
    rise_from_slide(o);
}

// ---- the run: he freezes whoever he touches ------------------------------------------------------------------------------------------------------------------
static void break_ice_here(void) {
    self->a0 = self->me->x;
    self->a1 = self->me->y + 0x5000;
    self->a2 = self->me->z;
    spawn(EFFECT, break_ice);
}
PORT(800772c0) void run_as_ice(void) {
    enum { HELD = 0x10, LONG = 30 };
    self->action = RUNS;
    begin_move(self->me);
    hero->f356 -= 128;
    sound(0x4c);
    break_ice_here();
    self->a0 = 27;
    spawn(AFTER_IMAGES, leave_after_images);
    start_run();
    not_pushed = 30;
    self->action = RUNS;
    other_colours();
    int n = 0;
    while (pad_now & HELD && n < LONG) {
        animate();
        if (hits(20)) break_ice_here();
        sleep(1);
        n++;
    }
    if (n != LONG) if (proc *p = find_process(AFTER_IMAGES, 0xffff)) p->a0 = 0;
    own_colours();
    end_move(self->me);
}
