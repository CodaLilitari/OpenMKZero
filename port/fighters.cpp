// What every fighter does: standing, turning, jumping and landing, crouching, and the start and end of a move.
// Special moves, reactions and the computer's decisions have files of their own.
#include "mkz.h"
#include "play.h"

TRY_AS(1, 3)

enum : s32 { NO_GROUND = 0x7530, KEEP = 13 };

static void allow(u32 list) { (self->me == hero_obj ? hero_may : foe_may).at = list; }
static void grunt(void) { play_one_voice(0, 2, 0, my_side(), self->me->chr); }

// Puts him on what is below. From NO_GROUND on there is nothing.
static void settle(obj *o) { if (self->ground < NO_GROUND) o->y = self->ground; }

// ---- speed ----------------------------------------------------------------------------------------------------
PORT(8003cd74) void stop(obj *o) {
    o->fall = o->speed = o->gravity = 0;
    set_speed(o, 0);
}
PORT(8003cda0) void set_speed(obj *o, s32 speed) { o->f58 = o->speed = speed; }
PORT(80047628) void slow_down(obj *o, s32 by) {
    s32 v = o->speed;
    if (v < 0) { if ((v += by) > 0) v = 0; }
    else if ((v -= by) < 0) v = 0;
    o->speed = o->f58 = v;
}
PORT(80047978) s32 step_up(s32 v, s32 by, s32 most) { return v + by > most ? most : v + by; }
PORT(80047994) s32 step_down(s32 v, s32 by, s32 least) { return v - by < least ? least : v - by; }

// ---- where the other one is ---------------------------------------------------------------------------------------
PORT(80043f80) proc *nearest_foe(void) {
    proc *found = nullptr;
    s32 near_ = 0x7fffffff;
    for (u16 pid = 2; pid < 4; pid++) {
        proc *p = find_process(pid, 0xffff);
        if (!p) continue;
        s32 away = absolute(p->me->x - hero->me->x);
        if (away < near_) { near_ = away; found = p; }
    }
    return found;
}

// YES if the one he fights is to the right. The hero may have only a boss to look at, or nobody.
static u16 foe_is_right(proc *p) {
    if (p != hero) return p->me->x < hero->me->x ? YES : NO;
    if (proc *foe = nearest_foe()) return p->me->x < foe->me->x ? YES : NO;
    if (U8(0x800d7eee)) return hero->me->x < table<ptr<obj>>(0x800d81f4)[0]->x ? YES : NO;
    if (S32(0x800d7674)) return hero->me->x < table<ptr<obj>>(0x800d8088)[0]->x ? YES : NO;
    return NEITHER;
}
PORT(80044030) u16 foe_on_right(proc *p) { return foe_is_right(p); }
PORT(80044128) u16 foe_on_left(proc *p) { return foe_is_right(p) == YES ? NO : YES; }

PORT(80044238) void face_foe(obj *o) {
    u16 right = foe_is_right(self);
    if (right == NEITHER) return;
    if ((right == YES ? 0 : MIRRORED) != (o->flags & MIRRORED)) turn_round(o);
}
PORT(80044394) void face_place(obj *o, s32 x) {
    if (x != o->x && (o->x >= x ? MIRRORED : 0) != (o->flags & MIRRORED)) turn_round(o);
}
PORT(80043f28) void set_speed_to(proc *p, obj *o, s32 speed) { set_speed(o, foe_on_right(p) == NO ? -speed : speed); }
PORT(80044c10) void set_speed_from(proc *p, obj *o, s32 speed) { set_speed(o, foe_is_right(p) == YES ? -speed : speed); }

PORT(80046e18) u16 faces_hero(void) {
    obj *o = self->me;
    s32 way = self->state & 1 ? (hero_obj->along < o->along) * MIRRORED : hero_obj->x < o->x ? MIRRORED : 0;
    return (o->flags & MIRRORED) == way ? YES : NO;
}
PORT(80046e9c) u16 hero_faces_me(void) {
    return (hero_obj->flags & MIRRORED) != (hero_obj->x < self->me->x) * MIRRORED ? YES : NO;
}
PORT(80046edc) u16 faces(obj *o, obj *other) {
    s32 way = o->path && other->path ? (other->along < o->along) * MIRRORED : other->x < o->x ? MIRRORED : 0;
    return (o->flags & MIRRORED) == way ? YES : NO;
}
PORT(80046f50) u16 looks_right(obj *o) { return o->flags & MIRRORED ? NO : YES; }

PORT(80046d58) u16 hero_faces_nearest(void) {
    s32 near_ = 0x20000;
    u16 answer = YES;
    for (proc *p = first_process; p; p = p->next)
        for (u16 pid = 2; pid < 6; pid++) {
            if (p->pid != pid || p->action == 0x502) continue;
            s32 away = absolute(hero_obj->x - p->me->x);
            if (away >= near_) continue;
            near_ = away;
            answer = (hero_obj->flags & MIRRORED) == (p->me->x < hero_obj->x) * MIRRORED ? YES : NO;
        }
    return answer;
}

// Turns to a foe who is near, or who always wants to be looked at
static void turn_if_near(obj *o) {
    proc *foe = nearest_foe();
    if (foe && (absolute(foe->me->x - hero->me->x) <= 0x18fff || foe->state & 0x200)) face_foe(o);
}

// A character's blows, by number. An entry can be empty.
static addr blow_of(obj *o, u16 n) { return U32(U32(0x80010fc8 + o->chr * 4) + n * 4); }

// ---- the pad ---------------------------------------------------------------------------------------------------------
PORT(8003cdac) s32 leap_wanted(void) {                          // 1 to the right, 2 to the left
    u16 b = *self->buttons;
    return (b & 0x3000) == 0x3000 ? 1 : (b & 0x9000) == 0x9000 ? 2 : 0;
}
PORT(8003cdf0) s32 leap_wanted_soon(void) {
    for (s32 n = 3; n > 0; n--) {
        if (s32 way = leap_wanted()) return way;
        sleep(1);
    }
    return 0;
}
PORT(8003d38c) u16 holds(proc *p, s32 bits) { return *p->buttons & bits ? YES : NO; }
PORT(8003d304) u16 holds_to_foe(proc *p) { return holds(p, foe_on_right(p) == YES ? 0x2000 : 0x8000); }
PORT(8003d34c) u16 holds_back(proc *p) { return holds(p, p->me->flags & MIRRORED ? 0x2000 : 0x8000); }

// The last 22 changes of a button, newest where the list's first word says
NOT_TRIED(8004539c, its place has to be in the list. last_button tries it)
PORT(8004539c) s32 earlier_button(s32 *place, const s32 *list) {
    if (!--*place) *place = 22;
    return list[*place];
}
PORT(800453d4) s32 buttons_down(ptr<s32> *list) {
    list->at = self->me == hero_obj ? 0x800f8b98 : 0x800f8bf8;
    return **list;
}
PORT(80045414) s32 buttons_when(ptr<s32> *list) {
    list->at = self->me == hero_obj ? 0x800f8c58 : 0x800f8cb8;
    return **list;
}
PORT(8003d68c) s32 last_button(void) {
    ptr<s32> list;
    s32 place = buttons_down(&list);
    return earlier_button(&place, list);
}
LIMITS(8003cc88, 0: 0..20)
PORT(8003cc88) s16 try_blow(s16 n) {
    return strike(blow_of(self->me, n), 0) == NO ? n : -1;
}
LIMITS(8003d5f8, 1: -1..20)
PORT(8003d5f8) u16 wait_for_button(s32 frames, s32 blow) {
    do {
        sleep(1);
        if (blow >= 0) blow = try_blow(blow);
        self->a0 = last_button();
        if (self->a0 != self->f388) return YES;
    } while (--frames & 0xffff);
    return NO;
}

// ---- who is drawn in front ------------------------------------------------------------------------------------------------
PORT(8003d3b4) void go_in_front(void) {
    if (self == hero) {
        for (u16 pid = 2; pid < 4; pid++) {
            proc *p = find_process(pid, 0xffff);
            if (p && p->action != 0x502) { p->me->depth = fighters_depth; p->me->fec = 1; }
        }
        self->me->depth = fighters_depth;
        return;
    }
    if (hero && !hero->on_rope) { hero->me->depth = fighters_depth; hero->me->fec = 1; }
    self->me->depth = fighters_depth;
    self->me->fec = 0;
}
PORT(8003d508) void go_behind(void) {
    if (self == hero) {
        for (u16 pid = 2; pid < 6; pid++)
            if (proc *p = find_process(pid, 0xffff)) { p->me->depth = fighters_depth; p->me->fec = 0; }
    } else if (hero) { hero->me->depth = fighters_depth; hero->me->fec = 0; }
    self->me->depth = fighters_depth;
    self->me->fec = 1;
}

// ---- beginning a move, and ending one -----------------------------------------------------------------------------------------
PORT(80044e40) void begin_move(obj *o) {
    stop(o);
    settle(o);
    o->look |= 4;
    go_in_front();
    self->f3be |= 0x10;
    allow(NOTHING);
}

PORT(8004524c) void let_go(proc *p) {
    self->ground = 0x1000000;
    if (p->on_rope && p->held) { S32(p->held.at + 0x344) = 0; p->f3ec = 12; }
    if (p == hero) p->f39c = 0;
    p->held = nullptr;
    p->on_rope = 0;
}

PORT(800454bc) void clear_move(void) {
    if (!self->health) return;
    if (self == hero) U16(0x800d7fa8) = 0;
    if (self->hits >= 2 && self != hero) {                      // he has been hit in a row: points, and a word about it
        kill_all(0x4e, 0xffff);
        give_points(self, self->hits * 2 & 0xfffe);
        if (S32(0x800d7dc4) < table<s16>(0x800ad200)[level]) {
            ptr<proc> p = spawn(0x4e, show_two_counts);
            p->a9 = self->hits;
            p->a8 = self->f3c6;
        }
    }
    u16 action = self->action;
    self->hits = self->f3c6 = self->f3ca = self->f3c8 = 0;
    if (action != 0x700 && action != 0x701 && action != 0x30f) self->action = 0;
    obj *o = self->me;
    self->blow = 0;
    o->look &= ~0xd0c;
    busy = 0;
    if (!(o->look & HIDDEN)) o->look |= HAS_SHADOW;
    o->flags &= ~UPSIDE_DOWN;
    self->f3be &= 0xffe1;
}

PORT(80045018) void end_move(obj *o) {
    if (self->in_air) drop_down();
    stop(o);
    clear_move();
    busy = 0;
    if (self == hero && S32(0x800d8084)) { self->f3dc = 0; become(hero_control); }
    if (self->f3be & 1) {
        let_go(self);
        self->f3dc = 1;
        become(hero_control);
    }
    stand_dazed();
    if (!self->health) { fall_beaten(); return; }
    become(what_next);
}

// Another process goes on somewhere else at once
PORT(80045454) void send(proc *p, addr func) {
    p->sleep = 1;
    p->sp = p->fp = guest_of(p) + 0x32c;
    p->pc = func;
    p->f3de = 0;
}

PORT(80045474) void allow_landing(void) { allow(MAY_STANDING); }

PORT(80046fac) void wait_forever(void) { for (;;) sleep(0x1000); }
PORT(80046fc4) void do_nothing(void) {}

static void drop_part(obj *part, bool own_slot) {
    if (part->f102 && own_slot) free_slot(part->f102);
    take_out(part, &scene);
}
PORT(80046fd4) void drop_parts(void) {
    if (obj *part = self->part) {
        drop_part(part, true);
        self->part = nullptr;
        if (part->owner) kill(part->owner);
    }
    if (obj *part = at_address<obj>(self->f34c)) {
        drop_part(part, !(part->flags & 0x80));
        self->f34c = 0;
        if (part->owner) kill(part->owner);
    }
}

// ---- colours ----------------------------------------------------------------------------------------------------------------------
PORT(8004719c) void colour(obj *o, s32 r, s32 g, s32 b) {
    for (int i = 0; i < 4; i++) { o->r[i] = r; o->g[i] = g; o->b[i] = b; }
}
static void use_palette(obj *o, u32 list) {
    o->palette = share_palette(o->file.at + table<s32>(list)[o->chr] + 4, 256, 0) - 128;
    o->clut = palettes[128 + o->palette].clut;
    colour(o, 0x80, 0x80, 0x80);
}
PORT(800470dc) void own_colours(void) {
    self->me->flags |= 0x1000;
    use_palette(self->me, 0x8009034c);
}
PORT(800471c8) void other_colours(void) {
    self->me->flags &= 0xefff;
    use_palette(self->me, 0x800903c4);
}

// ---- small answers ---------------------------------------------------------------------------------------------------------------------
PORT(8003d2dc) u16 is_in_air(void) { return self->in_air ? YES : NO; }
PORT(80047550) u16 is_low(void) { return absolute(top_of(self->me) - bottom_of(self->me)) < 0x50 ? YES : NO; }
PORT(800475c8) void find_top(void) { top_of(self->me); }
PORT(800474f0) u16 hero_is_low(void) {
    proc *was = self;
    self = hero;
    u16 answer = is_low();
    self = was;
    return answer;
}
PORT(800475f4) u16 hero_does(proc *p) { return p != hero && hero ? hero->action : 0; }

// Whether the hero blocks, and low. A computer's fighter asks before he strikes.
PORT(8004736c) u16 hero_blocks(s16 *low, s32 how) {
    *low = 0;
    if (U16(0x800d805c) || self == hero || hero_in_air() == YES || self->foe_obj->look & 4) return NO;
    u16 b = *self->foe->buttons;
    if (!(b & 8)) return NO;
    if (b & 0x4000) { *low = 1; return YES; }
    return how & 2 ? NO : YES;
}
PORT(8004748c) u16 is_blocking(proc *p, s16 *low) {
    *low = 0;
    if (U16(0x800d805c) || p == hero) return NO;
    if (p->action == 0x701) *low = 1;
    return p->action == 0x700 || p->action == 0x701 ? YES : NO;
}

PORT(80046f70) s32 make_part(s32 *file) {
    new_object(at_address<s32>(guest_of(file) + *self->script), 0, file, 1);
    return 0;
}

// ---- crouching and blocking ------------------------------------------------------------------------------------------------------------------
static void stand_still(void) {
    S16(0x800d813e) = S16(0x800d811c) = 0;
    stop(self->me);
}
PORT(8003ce78) void stand_up(void) {
    self->action = 0x301;
    play_script_back(2, 4);
}
PORT(8003ceac) void crouch(void) {
    stand_still();
    set_script(0, 4);
    self->action = doing::CROUCHES;
    play_on(2);
}
PORT(80043e74) void turn_standing(void) {
    stand_still();
    allow(NOTHING);
    set_script(0, 3);
    play_on(2);
}
PORT(80043efc) void turn_crouching(void) { set_script(0, 5); play_on(2); }
PORT(80044dd4) void block(void) {
    S16(0x800d813e) = S16(0x800d811c) = 0;
    let_go(self);
    stop(self->me);
    set_script(0, 12);
    self->action = 0x700;
    play_on(3);
}
PORT(80044d48) void end_block(void) {
    self->action = 0;
    set_script(0, 12);
    last_picture();
    ptr<s32> last = self->script;
    self->script.at = last.at - 4;
    play(self->me);
    sleep(4);
    self->script.at = last.at - 8;
    play(self->me);
    sleep(4);
}
PORT(8003cf04) void block_low(void) {
    stop(self->me);
    set_script(0, 6);
    self->action = 0x701;
    play_on(3);
}

// ---- running -------------------------------------------------------------------------------------------------------------------------------------
static void run(s32 script, s32 speed) {
    set_script(0, script);
    set_rate(2);
    set_speed(self->me, self->me->flags & MIRRORED ? -speed : speed);
}
PORT(800409a8) void start_run(void) {
    s32 speed = 0x90000;
    if (self->me->chr == 10) {
        speed = 0xb0000;
        play_one_of(0x17d, 1, 0, my_side());
    }
    self->action = 0x30e;
    run(0x2b, speed);
}
PORT(80040a5c) void start_dash(void) { run(16, self->me->chr == 10 ? 0xb0000 : 0x90000); }
PORT(80040960) u16 run_wanted(void) { return U16(self->pid == 1 ? 0x800d7f6c : 0x800d7f6e) & 4 ? YES : NO; }

// ---- jumping ---------------------------------------------------------------------------------------------------------------------------------------
static void steer(obj *o, s32 by) { o->speed += by; o->f58 += by; }

// Up, and down again to what is below. KEEP leaves a number as it was. The left and right buttons steer the
// hero, and a6 is called every frame.
LIMITS(80044610, 5: -1..40)
PORT(80044610) void jump(obj *o, s32 speed, s32 rise, s32 gravity, u16 rate, s32 script) {
    s32 side = turns_asked;
    self->in_air = 0;
    if (rise != KEEP) o->fall = rise;
    if (gravity != KEEP) o->gravity = gravity;
    if (speed != KEEP) set_speed_from(self, o, speed);
    s32 most = speed != KEEP ? absolute(speed) : 0;
    if (most < 0x60000) most = 0x60000;
    if (script >= 0) set_script(script >> 16 != 0, script >> 16 ? script : script & 0xfff);
    if (rate != KEEP) set_rate(rate);
    self->each_frame = self->a6;
    if (self->ground < o->y) o->y = self->ground;
    do {
        self->in_air++;
        sleep(1);
        if (o == hero_obj && hero_may.at != NOTHING) {
            if (side != turns_asked) { side = turns_asked; o->flags ^= MIRRORED; }
            if (*self->buttons & 0x8000) steer(o, -0x8000);
            if (*self->buttons & 0x2000) steer(o, 0x8000);
        }
        if (o->speed > most) o->speed = o->f58 = most;
        if (o->speed < -most) o->speed = o->f58 = -most;
        if (self->each_frame) guest<>(self->each_frame);
        animate();
        if (self->me->chr == 8 && (u32)self->me->y > 0xfff5f900u) become_at(0x8013b934);
    } while (o->y < self->ground && self->in_air && !self->on_rope);
    o->gravity = 0;
    stop(o);
    settle(o);
    self->in_air = 0;
}

// The same without an end to it: ninety frames, whatever is below
LIMITS(80044a38, 5: -1..40)
PORT(80044a38) void fly(obj *o, s32 speed, s32 rise, s32 gravity, u16 rate, s32 script) {
    self->in_air = 1;
    if (rise != KEEP) o->fall = rise;
    if (gravity != KEEP) o->gravity = gravity;
    if (speed != KEEP) set_speed_from(self, o, speed);
    if (script >= 0) set_script(script >> 16 != 0, script >> 16 ? script : script & 0xfff);
    if (rate != KEEP) set_rate(rate);
    self->each_frame = self->a6;
    if (self->ground < o->y) o->y = self->ground;
    for (int i = 0; i < 90; i++) {
        sleep(1);
        if (S32(0x800d7694)) { if (rise != KEEP) o->fall = rise; }
        else if (self->each_frame) guest<>(self->each_frame);
        animate();
    }
    o->gravity = 0;
    stop(o);
    settle(o);
    self->in_air = 0;
}

static void landing_sound(void) {
    s32 n = 0xe9;                                               // on metal
    if (!S16(0x800d80b0)) n = chance(500) == YES ? 0x36 : 0x37;
    play_sound(n, 0, my_side());
}
PORT(800444d4) void land(void) {
    self->action = 0x304;
    landing_sound();
    set_script(0, 22);
    self->a8 = self->script.at;
    play(self->me);
    sleep(3);
    self->script.at = self->a8;
    set_script(0, 22);
    show(self->me, at_address<s32>(self->me->file.at + next_word(self)));
    sleep(3);
    proc *foe = nearest_foe();
    if (foe && foe->state & 0x200) face_foe(self->me);
}
PORT(800452ac) void land_from_leap(void) {
    self->action = 0x304;
    proc *foe = nearest_foe();
    if (foe && foe->state & 0x200) face_foe(self->me);
    landing_sound();
    set_script(0, 26);
    allow_landing();
    play(self->me);
    sleep(3);
}

PORT(800443dc) void jump_up(addr each_frame) {
    play_sound(0x13, 0, my_side());
    play_voice(8, 0, my_side(), self->me->chr);
    self->action = 0x30a;
    set_script(0, 22);
    self->script++;
    play(self->me);
    self->a6 = each_frame;
    jump(self->me, 0, -0xb47ae, 0x7851, 4, -1);
    land();
    end_move(self->me);
}

// The somersault, which he can also do out of a run
LIMITS(8003cf54, 0: 0..40, 1: 0..40)
PORT(8003cf54) void leap(s32 mirrored_script, s32 script, s32 speed, s32 running_speed) {
    obj *o = self->me;
    self->a5 = self->script.at;
    set_script(0, 0x2b);
    self->a7 = self->script.at;
    last_picture();
    if ((u32)self->a5 >= (u32)self->a7 && (u32)self->a5 < self->script.at && S16(0x800d8138)) speed = running_speed;
    play_sound(0x13, 0, my_side());
    play_voice(8, 0, my_side(), self->me->chr);
    if (!(o->flags & MIRRORED)) mirrored_script = script;
    stop(o);
    allow(NOTHING);
    if (self->action != 0x30d) allow(IN_LEAP);
    self->action = 0x308;
    if (foe_on_right(self) == YES) speed = -speed;
    self->a6 = AT(in_leap);
    self->a9 = 5;
    jump(o, speed, -0xb47ae, 0x7851, 2, mirrored_script & 0xffff);
    land_from_leap();
    end_move(o);
}
PORT(8003d28c) void whirl(void) {
    if (--self->a9) return;
    self->a9 = 8;
    play_sound(0x13, 0, my_side());
}
PORT(8003d1a0) void in_leap(void) {
    if (is_played() == NO) {
        if (self->f380) guest<>(self->f380);
        return;
    }
    whirl();
    obj *o = self->me;
    if (o->fall > 0 && absolute(self->ground - S16(guest_of(o) + 0x32)) < 20) {
        allow(NOTHING);
        self->each_frame = 0;
    }
}

PORT(80046b68) void fall_down(obj *o) {
    self->in_air = 1;
    do {
        sleep(1);
        if (self->each_frame) guest<>(self->each_frame);
        animate();
        if (!*self->script && level == 1 && self->f3d4) {       // the wind carries him on
            self->action = 0x308;
            set_script(0, 26);
            self->script++;
            play(self->me);
            self->a6 = 0;
            allow(IN_LEAP);
            jump(self->me, KEEP, KEEP, KEEP, 2, -1);
            land();
            end_move(self->me);
        }
    } while (o->y < self->ground && self->in_air && !self->on_rope);
    self->in_air = 0;
    o->gravity = 0;
    stop(o);
    settle(o);
}
PORT(80046b38) void stop_and_wait(obj *o, u16 frames) { stop(o); sleep(frames); }

// ---- blows ---------------------------------------------------------------------------------------------------------------------------------------------
// The answer everywhere: YES if it has hit
PORT(8003d6bc) u16 strike(addr blow, s32 how) {
    S16(0x800d82b0) = -1;
    if (S32(0x800d7670) || S32(0x800d7674) || U8(0x800d7eee)) return U16(0x800d829c) = strikes(blow, how & 0xffff);
    {
        fast_stack here;
        U16(0x800d829c) = strikes(blow, how & 0xffff);
    }
    if (S16(0x800d82b0) >= 0) play_sound(S16(0x800d82b0), 0, 0x40);
    return U16(0x800d829c);
}


PORT(800460fc) void act(u16 action, u16 frames) {
    self->action = action;
    play_on(frames);
}

LIMITS(80040700, 0: 0..3, 3: -1..40, 4: 1..20, 5: 0..13)
PORT(80040700) u16 attack(u16 how, u16 frames, u16 action, s16 script, u16 last, u16 blow) {
    obj *o = self->me;
    if (how <= 3) begin_move(o);
    if (how == 1) go_behind();
    if (how == 3) set_script(1, script);
    else if ((how == 1 || how == 2) && script >= 0) set_script(0, script);
    self->action = action;
    play_on(frames);
    do {
        if (strike(blow_of(o, blow), 0) == YES) return YES;
        sleep(1);
    } while (--last);
    return NO;
}

// For a hit in the air the two hang there for a moment. NO if he is still up afterwards.
PORT(800463c4) u16 hang(obj *o, s32 frames) {
    self->in_air = 1;
    if (o->y < self->ground && !self->on_rope) {
        s32 n = frames >> 1;
        do { sleep(2); n--; } while (o->y < self->ground && !self->on_rope && n);
        if (!n && o->y < self->ground) return NO;
    }
    self->in_air = 0;
    o->gravity = 0;
    stop(o);
    settle(o);
    return YES;
}

LIMITS(80046950, 0: 0..13, 4: 0..40)
PORT(80046950) u16 strike_in_air(u16 blow, s32 frames, s32 rate, s32 gravity, s32 script) {
    obj *o = self->me;
    o->gravity = gravity;
    self->f384 = self->a4;
    set_rate(rate & 1 ? rate - 1 : rate);
    set_script(0, script);
    if (o->y < self->ground) do {
        sleep(1);
        animate();
        if (!*self->script) {
            if (o->y >= self->ground) break;
            if (strike(blow_of(o, blow), 0) == YES) return YES;
        }
        if (!(--frames & 0xffff)) {
            self->each_frame = 0;
            self->script++;
            fall_down(o);
            return NO;
        }
    } while (o->fall < 0 || o->y < self->ground);               // on his way up it does not matter where the ground is
    self->in_air = 0;
    stop(o);
    settle(o);
    return NO;
}

PORT(80046128) void air_attack(u16 kick) {                       // out of a jump straight up
    obj *o = self->me;
    u16 hit = NO;
    if (kick <= 1) {
        self->action = kick ? doing::KICK_IN_JUMP : doing::PUNCH_IN_JUMP;
        turn_if_near(o);
        whoosh();
        grunt();
        self->blow = kick ? 10 : 9;
        self->a4 = 4;
        hit = strike_in_air(kick ? 10 : 9, kick ? 16 : 15, 3, 0x7851, kick ? 23 : 24);
    }
    if (hit == YES) {
        self->action = 0x609;
        s32 gravity = o->gravity, fall = o->fall;
        o->fall = o->gravity = 0;
        if (hang(o, 8) == NO) {
            o->gravity = gravity;
            o->fall = fall;
            self->each_frame = 0;
            self->script++;
            o->gravity = 0xd28f;
            fall_down(o);
        }
    }
    land();
    end_move(o);
}

static void fall_from_hit(obj *o) {
    self->action = 0x60c;
    stop(o);
    if (hang(o, 8) != NO) return;
    self->each_frame = 0;
    o->gravity = 0xb47a;
    fall_down(o);
}
PORT(80046518) void leap_punch(void) {
    obj *o = self->me;
    turn_if_near(o);
    whoosh();
    grunt();
    self->blow = 11;
    self->action = doing::LEAP_PUNCH;
    self->a4 = 4;
    if (strike_in_air(11, 15, 3, 0x7851, 25) == YES) {
        go_in_front();
        fall_from_hit(o);
    }
    land_from_leap();
}
PORT(800467d0) void leap_kick(void) {
    obj *o = self->me;
    turn_if_near(o);
    swish();
    grunt();
    self->blow = 12;
    self->action = doing::LEAP_KICK;
    self->a4 = 4;
    if (strike_in_air(12, 16, 3, 0x7851, 24) == YES) fall_from_hit(o);
    self->action = 0x60c;
    land_from_leap();
}

// ---- blows from the ground: which one is a number in a list ----------------------------------------------------------------------------------------------------
LIMITS(80045798, 0: 0..23)
PORT(80045798) void start_attack(s32 n) {
    u32 routine = table<u32>(0x800acd00)[n & 0xffff];
    if (!routine) for (;;) sleep(1);                            // the original hangs here
    guest<>(routine);
}
PORT(80045678) void attack_11(void) { start_attack(11); }
PORT(80045698) void attack_16(void) { start_attack(16); }
PORT(800456b8) void attack_23(void) { start_attack(23); }
PORT(800456d8) void attack_22(void) { start_attack(22); }
PORT(800456f8) void attack_21(void) { start_attack(21); }
PORT(80045718) void attack_20(void) { start_attack(20); }
PORT(80045738) void attack_19(void) { start_attack(19); }
PORT(80045758) void attack_18(void) { start_attack(18); }
PORT(80045778) void attack_17(void) { start_attack(17); }

LIMITS(80046094, 2: 0..40, 3: 0..13)
PORT(80046094) void simple_attack(u16 frames, u16 action, u16 script, u16 blow) {
    if (attack(2, frames, action, script, 6, blow) == YES) sleep(24);
    act(0x60b, 3);
}
PORT(80041ae4) void low_punch(void) {
    begin_move(self->me);
    self->blow = 1;
    simple_attack(1, doing::LOW_BLOW, 14, 1);
}
PORT(80045ad8) void crouching_kick(void) {
    begin_move(self->me);
    whoosh();
    grunt();
    self->blow = 1;
    simple_attack(1, doing::LOW_BLOW, 18, 1);
}
PORT(80045b64) void crouching_punch(void) {
    begin_move(self->me);
    self->blow = 0;
    whoosh();
    grunt();
    simple_attack(1, doing::CROUCHING_PUNCH, 17, 0);
}
PORT(800457f4) void elbow(void) {
    obj *o = self->me;
    swish();
    grunt();
    begin_move(o);
    self->blow = 5;
    attack(2, 3, doing::ELBOW, 8, 1, 5);
    act(0, 3);
}
PORT(800458a4) void high_kick(void) {
    obj *o = self->me;
    whoosh();
    grunt();
    begin_move(o);
    self->blow = 6;
    self->a0 = attack(2, 3, doing::HIGH_KICK, 9, 5, 6);
}
PORT(80045958) void low_kick(void) {
    obj *o = self->me;
    whoosh();
    grunt();
    begin_move(o);
    self->blow = 7;
    attack(2, 2, doing::LOW_KICK, 10, 2, 7);
}
PORT(800459fc) void sweep(void) {
    begin_move(self->me);
    play_sound(0x12, 0, my_side());
    grunt();
    self->blow = 4;
    s32 frames = 5;
    if (attack(1, 4, doing::SWEEP, 20, 1, 4) == YES) { sleep(8); frames = 7; }
    act(0x600, frames);
}
PORT(80045be8) void roundhouse(void) {
    obj *o = self->me;
    begin_move(o);
    play_sound(0x12, 0, my_side());
    grunt();
    self->blow = 13;
    if (attack(2, table<u16>(0x800acd84)[o->chr], doing::ROUNDHOUSE, 21, 3, 13) == YES) sleep(10);
    act(0, 4);
}
PORT(80041a18) void high_punches(void) {
    set_script(0, 14);
    for (int i = 0; i < 2; i++) {
        swish();
        grunt();
        self->action = doing::PUNCH;
        play_on(4);
    }
}
