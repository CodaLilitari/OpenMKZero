// What a blow does to a fighter: how he reels, falls, lies and gets up. What a character does of its own
// comes from lists on the disc. The hero and the others share all of this.
#include "reactions.h"
#include "level.h"

TRY_AS(1, 3)

enum : u32 { NOTHING = 0x800acb80 };                            // for hero_may
enum { GUST = 4, WATER_GOD = 11, WIND_GOD = 8, FIRE_GOD = 12, SCORPION_ = 18, QUAN_CHI = 27, SHINNOK_ = 28, BIG_ONE = 29 };
enum { IS_HEAVY = 0x200 };                                      // proc::state

PORT(80060bfc) u16 is_played(void) { return self->f3be & 1 ? YES : NO; }

// ---- sounds ---------------------------------------------------------------------------------------------------------
static void either(s32 a) { s32 n = a + 1; if (chance(500) == YES) n = a; sound(n); }
PORT(800628a0) void sound_of_fist(void) { either(5); }
PORT(800626c0) void sound_of_blow(void) { either(7); }
PORT(80062760) void sound_of_kick(void) { either(11); }
PORT(800627b0) void sound_of_fall(void) { either(37); }
PORT(80062800) void hero_cries(void) { either(39); }
PORT(800628f0) void sound_of_block(void) { sound(0x49); }
PORT(8005f0d0) void thud(void) {
    if (self->me->chr == WATER_GOD || self->me->chr == BIG_ONE) return;
    sound(0x10);
    play_voice(10, 0, my_side(), self->me->chr);
}
PORT(800601c0) void shake_a_little(void) {
    ptr<obj> me = self->me;
    s32 a8 = self->a8, a9 = self->a9;
    self->me.at = 1;
    self->a8 = 1;
    self->a9 = 1;
    if (!find_process(0x103, 0xffff)) spawn(0x103, shake_by);
    self->me = me;
    self->a8 = a8;
    self->a9 = a9;
}

// ---- those who are not what they look like --------------------------------------------------------------------------------
// Some carry something, and some wear a cloak: at the first blow it flies off, and somebody else goes on.
static s32 floor_below(const obj *o) { return floors[floor_under(48, o->x >> 8, o->y >> 8)].y << 8; }
static void become_another(obj *o, u32 file, s32 chr, s32 what, u32 from, s32 how, s32 falls_to) {
    o->file.at = U32(file);
    self->me->chr = chr;
    set_script(0, 0);
    o->shown = self->script;
    self->a8 = self->me->x;
    self->a9 = self->me->y;
    proc *p = spawn(ANYBODY, fly_off_him);
    p->f388 = what;
    p->f384 = U32(from);
    p->each_frame = how;
    p->f390 = 0;
    p->f380 = falls_to;
    o->flags &= ~0x100;
    self->state = (self->state & 1) | U32(0x800abe7c + self->me->chr * 4);
}
PORT(8006206c) void drop_load(obj *o) {
    if (o->chr == 2) become_another(o, 0x800d7f98, 1, 0x22ad8, 0x800d7f98, 1, self->ground + 0xc300);
    else if (o->chr == 5) become_another(o, 0x800d7fac, 26, 0xa264, 0x800d7fb4, 0, self->ground + 0xac00);
}
PORT(80062244) void drop_form(obj *o) {
    enum : u32 { ASSASSIN = 0x800d7ec4 };
    switch (o->chr) {
    case 21: become_another(o, ASSASSIN, 20, 0x1b7dc, 0x800d7ed0, 0, self->ground + 0xac00); break;
    case 22: become_another(o, ASSASSIN, 20, 0x1c418, 0x800d7ed4, 0, self->ground + 0xbe00); break;
    case 23: become_another(o, ASSASSIN, 20, 0x1306c, 0x800d7ed8, 0, self->ground + 0xc800); break;
    case 24: become_another(o, ASSASSIN, 20, 0x19134, 0x800d7edc, 0, self->ground + 0xb900); break;
    case 15: become_another(o, 0x800d7d20, 14, 0x1c6ac, 0x800d7de8, 1, floor_below(self->me) + 0xac00);
    }
}

// ---- what every blow does ----------------------------------------------------------------------------------------------------
PORT(8005e020) void note_blow(void) {                           // the last six he has taken
    u16 *list = table<u16>(self->me == hero_obj ? 0x80108c48 : 0x80109388);
    memmove(list + 1, list, 10);
    list[0] = self->f3c4;
}
PORT(8005de24) void lose_hold(void) {
    enum { TINTED = 0x1000 };
    obj *o = self->me;
    if (o->chr == GUST) S16(0x800d813e) = S16(0x800d811c) = 0;
    self->hits++;
    o->gravity = 0;
    if (self->f3be & 8) S16(0x800d7d9a) = 1;
    self->f3be |= 4;
    if (hero->state & TINTED) {                                 // the Eye loses its power
        hero->state &= ~TINTED;
        hero->me->flags &= ~0x4000;
        hero->me->look &= ~0x2000;
        hero->me->tint_r = hero->me->tint_g = hero->me->tint_b = 128;
        U16(0x800d7840) &= ~1;
    }
    drop_parts();
    o->look = (o->look & ~0x1a4) | 0x18;
    self->blow = 0;
    self->f3c8 = 0;
    stop(o);
    set_may(self->me, NOTHING);
    busy = 1;
    note_blow();
}
PORT(8005df98) void lose_hold_to_foe(void) { obj *o = self->me; lose_hold(); face_foe(o); }
PORT(8005dfd4) void lose_hold_to_place(void) { obj *o = self->me; lose_hold(); face_place(o, self->a8); }

NOT_TRIED(8005d8cc, it calls what it is given. The reactions try it)
PORT(8005d8cc) void take_hit(u16 how, addr if_in_air, u16 more, addr then) {
    s32 chr = self->me->chr;
    if (chr == WIND_GOD) for (u32 a = 0x8013c210; a <= 0x8013c490; a += 0x80) S32(a) = 0;
    if (chr == QUAN_CHI) stop_sound(0x1c9);
    if (self == hero) stop_sound(0x4a);
    if (self->on_rope) let_go(self);
    addr own = 0;
    if (how == BLOCKED) {
        if_in_air = 0;
        lose_hold_to_foe();
        self->hits = 0;
        self->f3ca++;
        own = U32(0x800ae3ac + self->me->chr * 4);
    } else if (how == HIT || how == KNOCKED) {
        self->action = REELS;
        if (how == HIT) lose_hold_to_foe(); else lose_hold_to_place();
        own = U32(0x800ae424 + self->me->chr * 4);
    }
    if (own) guest<>(own);
    if (more && self->me->chr == BIG_ONE) {
        self->hits--;
        guest<>(U32(0x800ae380 + more * 4), (proc *)self);
        if (self->me->chr != BIG_ONE || self->me->tag != 0x40) own_colours();
    } else if (more || self->me->chr != BIG_ONE || self->me->tag != 0x40) own_colours();
    if (if_in_air && is_in_air() == YES) guest<>(if_in_air);
    if (then) guest<>(then);
}

// ---- on the ground, and up again -------------------------------------------------------------------------------------------------
LIMITS(8005f208, 0: 1..10, 1: 1..4)
PORT(8005f208) void lie(u16 rate, u16 times) {
    end_of_script(30);
    self->a9 = self->script.at;
    do { self->script.at = self->a9; play_on(rate); } while (--times);
}
static void count_beaten(void) {
    if (self == last_foe) last_foe = nullptr;
    self->action = DEAD;
    points += U32(0x800ac9b8 + self->me->chr * 4) * 12 >> 8;
}
PORT(8005e98c) void see_if_beaten(void) {
    if (self == hero || self->health || self->me->chr == SCORPION_ || self->me->chr == SHINNOK_) return;
    count_beaten();
    become(be_beaten);
}
LIMITS(8005eb7c, 0: 30..40)
PORT(8005eb7c) void get_up(s16 script) {
    enum { CROUCH = 0x4000, JUMP = 0x1000, FROM_TRIP = 34 };
    self->a9 = 0x800ae49c;
    if (self == hero && !self->health) { self->action = LIES; end_move(self->me); }
    if (self->me->chr != SCORPION_ && self->me->chr != SHINNOK_ && !self->health) {
        end_of_script(30);
        play_on(4);
        be_beaten();
    }
    if (self->me->chr == FIRE_GOD) one_sound(0x14b, 2);
    clear_move();
    if (is_played() == NO) {
        set_script(0, script);
        set_rate(2);
        for (; *self->script; sleep(1)) {
            if (self->me->chr != BIG_ONE) react();
            animate();
        }
        stand_dazed();
        sleep(2);
        become(what_next);
    }
    if (*self->buttons & CROUCH) {
        clear_move();
        set_script(0, 4);
        last_picture();
        play(self->me);
        self->f3dc = 0x12;
        become(hero_control);
    }
    set_script(0, script);
    set_rate(2);
    for (;; sleep(1)) {
        animate();
        if (!*self->script) { sleep(2); end_move(self->me); }
        if ((u16)script == FROM_TRIP) continue;
        if (*self->buttons & CROUCH) { self->f3dc = 0x11; become(hero_control); }
        if (*self->buttons & JUMP) { self->f3dc = 0x10; become(hero_control); }
    }
}
PORT(8005eab4) void land_on_back(void) {
    thud();
    end_of_script(30);
    play_on(4);
    sleep(3);
    if (self == hero && !self->health) { self->action = LIES; end_move(hero_obj); }
    see_if_beaten();
    get_up(33);
}
PORT(8005eb38) void lie_and_get_up(void) {
    thud();
    lie(3, 1);
    sleep(4);
    see_if_beaten();
    get_up(33);
}
PORT(8005e680) void drop_down(void) {
    drop_form(self->me);
    fly_off(0, 0, 0x7851);
    if (self->me->chr != BIG_ONE) land_on_back();
}
PORT(8005c6a4) void fall_on_back(void) {
    fly_off(0x2b333, -0x7851e, 0x7851);
    thud();
    end_of_script(30);
    if (is_played() == YES) { play_on(5); sleep(4); }
    else { sleep(1); sleep(1); sleep(1); }
    get_up(33);
}
PORT(8005ddb8) void slide_back(void) {                          // a0 so fast
    drop_load(self->me);
    set_speed_from(self, self->me, self->a0);
    play_script(6, 32);
    end_move(self->me);
}
static void slow_to_stop(obj *o, s32 frames, s32 part) {
    self->a8 = frames;
    do {
        sleep(1);
        s32 speed = absolute(o->speed);
        set_speed_from(self, o, speed - (speed >> part));
    } while (--self->a8);
    stop(o);
}

// ---- walls behind him -----------------------------------------------------------------------------------------------------------------
static u16 wall_nearer_than(proc *p, s32 far_, u16 to_right) {
    s32 left, right;
    room_beside(self->me, &left, &right);
    s32 room = foe_on_right(p) == to_right ? right : left;
    self->a0 = 0x40000;
    return room >= far_ ? NO : YES;
}
PORT(8005cfe4) u16 wall_behind(proc *p, s32 far_) { return wall_nearer_than(p, far_, NO); }
PORT(8005d070) u16 wall_between_us(proc *p, s32 far_) { return wall_nearer_than(p, far_, YES); }

static void part_goes_along(void) {
    obj *part = self->part;
    if (!part) return;
    part->speed = self->me->speed;
    part->fall = self->me->fall;
    put_with(self->me, part);
}
PORT(8005d868) void move_part(void) { part_goes_along(); }
PORT(8005d724) void be_pushed_off(void) {                       // whoever strikes one at a wall slides back himself
    obj *o = self->me;
    if (is_in_air() == YES) {
        self->a6 = 0;
        jump(o, 0x32666, -0x5a3d7, 0x7851, 5, 30);
        lie_and_get_up();
    } else {
        set_speed_from(self, o, 0x73333);
        self->a9 = 10;
        do { sleep(1); move_part(); } while (--self->a9);
    }
    s32 speed;
    do {
        sleep(1);
        move_part();
        set_speed_from(self, o, absolute(o->speed >> 1));
        speed = absolute(o->speed >> 1);
    } while (speed > 0x1000);
    move_part();
    end_move(o);
}
PORT(8005cf50) void push_foe_off(u16 after) {
    if (wall_behind(self, self->me->chr == WATER_GOD ? 260 : 130) == YES && self->hits >= after) send(self->foe, AT(be_pushed_off));
}
PORT(8005d704) void push_foe_off_1(void) { push_foe_off(1); }
PORT(80060a80) void push_after_blocks(u16 after) {
    u16 kept = self->hits;
    self->hits = self->f3ca;
    push_foe_off(after);
    self->hits = kept;
}
PORT(8005d6e4) void push_after_1(void) { push_after_blocks(1); }
PORT(80060a60) void push_after_3(void) { push_after_blocks(3); }
PORT(8005f02c) void go_back_at(s32 speed) { set_speed_from(self, self->me, speed); }
PORT(8005d6bc) void go_back_fast(void) { go_back_at(0x30000); }

// Many light blows in a row end like this
PORT(8005e3d0) void end_blocking(void) {
    self->hits = 0;
    self->f3ca = 0;
    self->f3c6 = 0;
    clear_move();
    if (is_played() == NO) become(lower_guard);
    self->f3dc = is_low() == YES ? 0x14 : 0x15;
    become(hero_control);
}
PORT(8005d5ec) void enough_of_it(u16 if_steered, u16 after) {
    if (is_played() == YES && holds_back(self) == NO) after = if_steered;
    if (self->f3ca < after) return;
    if (wall_behind(self, 130) == NO) { self->a0 = 0x34333; slide_back(); return; }
    r80078a38(0, AT(be_pushed_off));
    end_blocking();
}
PORT(8005d5a4) void enough_6_4(void) { enough_of_it(6, 4); }
PORT(8005d5c8) void enough_5_3(void) { enough_of_it(5, 3); }

// ---- blocked -----------------------------------------------------------------------------------------------------------------------------------
PORT(8005e620) void guard_picture(u16 frames) {
    play(self->me);
    self->f3de = 0x12;
    sleep(frames);
    self->f3de = 0;
}
LIMITS(8005e558, 0: 0..40, 1: 1..5)
PORT(8005e558) void shake_guard(s16 script, u16 times, u16 frames) {
    enum { CLOAKED = 21 };
    obj *o = self->me;
    set_script(0, script);
    self->script++;
    if (self->me->chr == CLOAKED) self->script++;
    do {
        guard_picture(frames);
        guard_picture(frames);
        self->script += -2;
    } while (--times);
    stop(o);
}
PORT(8005e524) s32 guard_script(void) { return is_low() == YES ? 6 : 12; }
LIMITS(8005e384, 0: 1..5)
PORT(8005e384) void hold_guard(u16 times, s32 frames) { shake_guard(guard_script(), times, frames * 2 & 0xfffe); end_blocking(); }

// Each: how fast it moves him, how long he shakes, and what else
static void block_blow(s32 speed, u16 times, u16 frames, addr then = 0, addr if_in_air = 0) {
    take_hit(BLOCKED, if_in_air, 0, then);
    if (speed) set_speed_from(self, self->me, speed);
    hold_guard(times, frames);
}
PORT(8005e080) void block_e080(void) { sound_of_block(); block_blow(0x48000, 4, 2, AT(push_foe_off_1)); }
PORT(8005e1d0) void block_some(addr then) { block_blow(0x2b333, 3, 2, then); }
PORT(8005e1b0) void block_plain(void) { block_some(0); }
PORT(8005e158) void block_and_push(void) { sound_of_block(); block_some(AT(push_after_1)); }
PORT(8005e188) void block_light(void) { sound_of_block(); block_plain(); }
PORT(8005e224) void block_drawn_near(void) { sound_of_block(); block_blow(-0x2b333, 3, 2); }
PORT(8005e280) void block_standing(void) { sound_of_block(); block_blow(0, 3, 2); }
PORT(8005e2c0) void block_short(void) { sound_of_block(); block_blow(0, 1, 2, AT(push_foe_off_1)); }
PORT(8005e304) void block_short_unheard(void) { block_blow(0, 1, 2, AT(push_foe_off_1)); }
PORT(8005e340) void block_fast(void) { sound_of_block(); block_blow(0, 2, 2, AT(go_back_fast)); }
PORT(80060878) void block_strong(void) { sound_of_block(); block_blow(0x44666, 3, 2, AT(push_after_1)); }
PORT(800607ec) void block_strong_too(void) { become(block_strong); }
PORT(80060a00) void block_third(void) { sound_of_block(); block_blow(0x2b333, 3, 2, AT(push_after_3)); }
static void block_heard_after(s32 speed, u16 frames, addr if_in_air, addr then) {
    take_hit(BLOCKED, if_in_air, 0, then);
    sound_of_block();
    set_speed_from(self, self->me, speed);
    hold_guard(3, frames);
}
PORT(800608d8) void block_heavy(void) { block_heard_after(0x52ccc, 3, 0, AT(push_after_1)); }
PORT(80060938) void block_kick(void) { block_heard_after(0x2b333, 2, AT(drop_all_and_fall), AT(push_after_1)); }
PORT(8006099c) void block_kick_too(void) { block_heard_after(0x2b333, 2, AT(drop_all_and_fall), AT(push_after_1)); }
PORT(80060acc) void block_and_slide(void) { sound_of_block(); self->a0 = 0x39999; slide_back(); }
PORT(8005e0e0) void block_e0e0(void) {
    take_hit(BLOCKED, 0, 0, 0);
    sound_of_block();
    set_speed_from(self, self->me, 0x64ccc);
    shake_guard(12, 3, 2);
    self->a0 = 0x39999;
    slide_back();
}
PORT(80062b80) void block_fire(void) {
    take_hit(BLOCKED, 0, 0, 0);
    sound_of_block();
    proc *p = spawn(0x100, r80067d94);
    p->f380 = 5;
    p->f384 = guest_of((proc *)hero);
    set_speed_from(self, self->me, 0x64ccc);
    shake_guard(12, 3, 2);
    self->a0 = 0x39999;
    slide_back();
}

// ---- in the air when it hits him --------------------------------------------------------------------------------------------------------------
PORT(8005dd00) void fall_back(void) {
    if (self->state & IS_HEAVY && self->hits >= 4) fly_off(0x32666, -0xf0a3, 0xf0a3);
    else fly_off(0x32666, -0x5a3d7, 0x7851);
    lie_and_get_up();
}
PORT(8005dcb4) void drop_all_and_fall(void) { shed(); fall_back(); }
PORT(8005dc74) void push_and_fall(void) { push_foe_off(1); drop_load(self->me); drop_all_and_fall(); }
PORT(8005dbdc) void be_kicked_in_air(void) {
    drop_load(self->me);
    sound_of_fist();
    if (self != hero) sound_of_blow();
    fly_off(0x48000, -0x2d1eb, 0x7851);
    lie_and_get_up();
}
PORT(8005ce18) void be_struck_in_air(void) {
    sound_of_fist();
    if (self != hero) sound_of_blow();
    shed();
    self->action = 0x619;
    push_foe_off(2);
    if (self->state & IS_HEAVY && self->hits >= 4) fly_off(0x32666, -0xf0a3, 0xf0a3);
    else fly_off(0x2b333, -0x5a3d7, 0x6947);
    lie_and_get_up();
}

static void bleed(s32 lower = 0) {
    at_me();
    self->a9 += lower;
    spawn(ANYBODY, bleed_out);
}

// ---- blows that make him reel ---------------------------------------------------------------------------------------------------------------------
static s16 reeling(void) { return is_low() == YES ? 7 : 29; }
PORT(8005a684) void reel_far(void) {
    one_sound(3, 2);
    voice(4, 2);
    drop_load(self->me);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed_from(self, self->me, 0x48000);
    if (is_low() == YES) play_script(4, 7);
    play_script(4, 29);
    end_move(self->me);
}
PORT(8005a77c) void reel_back(void) {
    his_voice(19, 2);
    voice(4, 2);
    drop_load(self->me);
    take_hit(HIT, AT(be_thrown_down), 1, AT(push_foe_off_1));
    set_speed_from(self, self->me, 0x48000);
    play_script(3, reeling());
    stop(self->me);
    end_move(self->me);
    if (is_played() == YES) end_move(self->me);
}
PORT(8005a9d0) void reel(void) {
    one_sound(3, 2);
    voice(4, 2);
    drop_load(self->me);
    take_hit(HIT, AT(drop_all_and_fall), 1, AT(push_foe_off_1));
    set_speed_from(self, self->me, 0x4f333);
    play_script(3, reeling());
    stop(self->me);
    end_move(self->me);
}
PORT(8005aae4) void reel_a_little(void) {
    one_sound(3, 2);
    voice(4, 2);
    drop_load(self->me);
    take_hit(HIT, AT(push_and_fall), 1, AT(push_foe_off_1));
    set_speed_from(self, self->me, 0x39999);
    play_script(3, is_low() == NO ? 29 : 7);
    stop(self->me);
    end_move(self->me);
    if (is_played() == YES) end_move(self->me);
}
PORT(8005ccac) void take_punch(void) {
    self->f3ca++;
    his_voice(19, 2);
    voice(4, 2);
    take_hit(HIT, AT(be_struck_in_air), 1, AT(enough_5_3));
    if (self->me->chr == WATER_GOD) {
        at_me();
        self->a9 = self->me->y + 0x3c00;
        spawn(ANYBODY, splash);
    }
    bool low = is_low() == YES;
    play_script(low ? 3 : 4, low ? 7 : 29);
    end_move(self->me);
}
PORT(8005c750) void take_body_blow(void) {
    self->f3ca++;
    sound_of_fist();
    voice(2, 2);
    if (self->f3ca >= 3) drop_load(self->me);
    take_hit(HIT, AT(be_struck_in_air), 1, AT(enough_6_4));
    at_me();
    bleed_or_splash();
    play_script(4, 28);
    end_move(self->me);
}
static void knock_about(s32 speed) {
    obj *o = self->me;
    self->f3ca++;
    take_hit(HIT, AT(be_struck_in_air), 1, AT(enough_6_4));
    either(50);
    if (self != hero) sound_of_kick(); else hero_cries();
    bleed();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    self->action = 0;
    set_speed_from(self, o, speed);
    set_script(0, 28);
    play(o);
    sleep(2);
    play(o);
    sleep(4);
    slow_to_stop(o, 4, 4);
    self->action = 0;
    set_script(0, 28);
    self->script++;
    play_on(4);
    end_move(o);
}
PORT(8005c86c) void be_knocked_about(void) { knock_about(0x48000); }
PORT(8005ca8c) void be_knocked_far(void) { knock_about(0xacccc); }
PORT(80058aec) void take_kick(void) {
    obj *o = self->me;
    self->script.at = foe_on_right(self);
    at_place(o);
    bleed_or_splash();
    sound(0x14);
    voice(2, 2);
    take_hit(HIT, AT(drop_all_and_fall), 2, 0);
    set_speed_from(self, o, 0x4f333);
    set_script(0, 28);
    play(o);
    sleep(2);
    play(o);
    sleep(6);
    slow_to_stop(o, 10, 6);
    end_move(o);
}
PORT(8005bdac) void sway(void) {
    take_hit(HIT, AT(drop_all_and_fall), 0, 0);
    self->me->look |= 4;
    set_speed_from(self, self->me, 0x1cccc);
    play_script(4, 28);
    end_move(self->me);
}
PORT(8005bcb8) void sway_hissing(void) { one_sound(0x185, 3); voice(4, 2); sway(); }
PORT(8005bd28) void sway_crying(void) { play_voice(21, 0, my_side(), self->me->chr); voice(4, 2); sway(); }
PORT(8005be34) void take_low_punch(void) {
    play_voice(21, 0, my_side(), self->foe_obj->chr);
    voice(2, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    self->me->look |= 4;
    set_speed_from(self, self->me, 0x1cccc);
    play_script(4, 28);
    end_move(self->me);
}
PORT(8005b79c) void be_pushed_back(void) {
    his_voice(13, 3);
    voice(6, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    self->a0 = 0x39999;
    slide_back();
}
PORT(8005b954) void stop_and_reel(void) {
    take_hit(HIT, 0, 0, 0);
    sleep(4);
    drop_load(self->me);
    play_script(6, 32);
    end_move(self->me);
}
static void slide_away(s32 speed) {
    self->a0 = backwards(self->me, speed);
}
PORT(8005b9c4) void be_blown_back(void) {
    if (level == BRIDGE) play_voice(16, 0, my_side(), self->me->chr); else voice(4, 2);
    take_hit(HIT, AT(drop_all_and_fall), 0, 0);
    sleep(8);
    slide_away(0x56666);
    drop_load(self->me);
    set_speed(self->me, self->a0);
    play_script(6, 32);
    end_move(self->me);
}
PORT(8005b84c) void be_let_go(void) {
    obj *o = self->me;
    drop_load(o);
    drop_form(self->me);
    stop(o);
    set_may(self->me, NOTHING);
    busy = 1;
    o->gravity = 0;
    sleep(30);
    slide_away(0x39999);
    set_speed(self->me, self->a0);
    play_script(6, 32);
    end_move(self->me);
}
PORT(8005bb0c) void lie_for_good(void) {
    take_hit(HIT, 0, 1, 0);
    start_script(30);
    for (int i = 0; i < 3; i++) { sleep(4); play(self->me); }
    sleep(12000);
    end_move(self->me);
}

// ---- blows that throw him down -----------------------------------------------------------------------------------------------------------------------
PORT(8005ac28) void blood_or_water(void) {
    if (self->me->chr == WATER_GOD) {
        at_me();
        self->a9 = self->me->y + 0x1900;
        spawn(ANYBODY, splash);
    } else if (self->me->chr != FIRE_GOD) bleed();
}
PORT(8005a8d8) void be_thrown_down(void) {
    his_voice(13, 3);
    voice(4, 2);
    push_foe_off(3);
    shed();
    fly_off(0x32666, -0x5a3d7, 0x7851);
    lie_and_get_up();
}
PORT(8005ad00) void fly_high(void) {
    play_voice(16, 0, my_side(), self->foe_obj->chr);
    voice(6, 2);
    blood_or_water();
    shed();
    self->me->look |= 0x800;
    take_hit(HIT, 0, 4, 0);
    fly_off(0xe666, -0xb47ae, 0x5a3d);
    land_on_back();
}
PORT(8005ae20) void take_uppercut_bleeding(void) {
    his_voice(13, 3);
    voice(6, 2);
    blood_or_water();
    shed();
    self->me->look |= 0x800;
    become(take_uppercut);
}

// Frozen, and the hero has learnt enough: he breaks into pieces.
static bool shatters(bool from_below) {
    if (self->action != FROZEN || S32(0x800d7b00) || self == hero || U8(0x800ae38c + self->me->chr) != 1) return false;
    if (!(moves_for(points) >= 6 && self->f3b8 > 0) && self->me->chr != WATER_GOD) return false;
    self->a8 = guest_of((proc *)self);
    spawn(ANYBODY, fall_to_pieces);
    standings[self->me->ff8].now--;
    ptr<s32> script = self->script;
    self->script.at = 0xf74;
    self->a9 = 7;
    self->a8 = U32(WEAPONS);
    S32(0x800d8218) = self->me->x;
    S32(0x800d8224) = self->me->y;
    if (from_below) S32(0x800d8228) = self->me->z;
    spawn(ANYBODY, burst_open);
    self->script = script;
    sleep(1);
    if (!from_below) S32(0x800d7dcc) = 64;
    s32 a6 = self->a6;
    self->a0 = self->me->x;
    self->a1 = self->me->y - 0xd600;
    S32(0x800d7db4) = 2;
    S32(0x800d7db8) = -1;
    S32(0x800d7dc0) = 128;
    S32(0x800d7dc8) = 13;
    self->a5 = 32;
    self->a4 = 0;
    self->a6 = 64;
    self->a2 = self->me->z;
    spawn(ANYBODY, spread_upright_ring);
    if (from_below) self->a6 = a6;
    if (self->me->chr == WATER_GOD) {
        own_colours();
        step_back();
        sleep(150);
        end_move(self->me);
    } else {
        standings[self->me->ff8].now--;
        sleep(10000);
    }
    return true;
}
PORT(8005af68) void take_uppercut(void) {
    enum { NO_PUSH = 0xedb00, PRISONER = 15 };
    shed();
    if (!U8(0x800d7ad0)) {
        if (self->me->chr == WATER_GOD) play_voice(16, 0, my_side(), self->me->chr);
        else if (self->foe_obj->chr == PRISONER) one_sound(0x185, 3);
        else play_voice(16, 0, my_side(), self->foe_obj->chr);
    }
    U8(0x800d7ad0) = 0;
    voice(6, 2);
    shake_a_little();
    shatters(true);
    take_hit(HIT, 0, 2, self->a8 == NO_PUSH ? 0 : AT(push_foe_off_1));
    at_me();
    if (self->me->chr != WATER_GOD) spawn(ANYBODY, bleed_both_ways);
    fly_off(0x1cccc, -0xf0a3d, 0x8ee1, 4);
    land_on_back();
}
PORT(8005d0fc) void take_roundhouse(void) {
    shed();
    sound(0x1e);
    voice(6, 2);
    shatters(false);
    at_me();
    bleed_or_splash();
    take_hit(HIT, 0, 2, AT(push_foe_off_1));
    fly_off(0x56666, -0x875c2, 0x8ee1);
    lie_and_get_up();
}
static void be_hurled(s32 speed, s32 rise) {
    one_sound(0xf4, 3);
    his_voice(13, 3);
    shake_a_little();
    take_hit(HIT, 0, 4, 0);
    at_me();
    self->me->look |= 0x800;
    fly_off(speed, rise, 0x8ee1, 4);
    land_on_back();
}
PORT(8005b460) void be_hurled_up(void) { be_hurled(0x24000, -0xf0a3d); }
PORT(8005b570) void be_hurled_higher(void) { be_hurled(0x1cccc, -0x10eb85); }
PORT(8005b680) void be_spun_up(void) {
    his_voice(13, 3);
    voice(6, 2);
    shake_a_little();
    take_hit(HIT, 0, 4, 0);
    at_me();
    fly_off(0, -0xf0a3d, 0x8ee1, 3, 49);
    shake_a_little();
    land_on_back();
}
PORT(8005bbc0) void fly_off_far(void) {
    voice(4, 2);
    take_hit(HIT, 0, 0, 0);
    fly_off(0x64ccc, -0xb47ae, 0x8ee1, 4);
    land_on_back();
}
PORT(8005c474) void take_throw(void) {
    shed();
    at_me();
    bleed_or_splash();
    sound(0x14);
    voice(2, 2);
    take_hit(HIT, AT(drop_all_and_fall), 2, 0);
    self->me->look |= 0x800;
    self->action = 0x507;
    fall_on_back();
}
PORT(8005c594) void be_dropped(void) {
    sound(0x14);
    voice(6, 2);
    shake_a_little();
    take_hit(HIT, AT(drop_all_and_fall), 0, 0);
    self->action = 0x507;
    fall_on_back();
}

// His legs are swept away.
PORT(8005c04c) void be_swept(void) {
    if (self->me->chr == WIND_GOD || (self != hero && !self->health)) become(be_swept_away);
    if (self->action == 0x30f) become(be_swept_from_edge);
    if (self->foe_obj->chr == 15) one_sound(0x185, 3); else one_sound(3, 2);
    play_voice(9, 0, my_side(), self->me->chr);
    shed();
    take_hit(HIT, AT(drop_all_and_fall), 2, 0);
    become(fall_from_sweep);
}
PORT(8005c2e0) void fall_from_sweep(void) {
    if (self->me->chr == WATER_GOD) {
        s16 slot = reserve_slot(64, 64);
        if (slot > 0) {
            self->a0 = self->me->x;
            self->a1 = self->me->y;
            self->a3 = 16;
            self->a4 = 3;
            self->a5 = 1;
            self->a6 = slot;
            self->a2 = self->me->z;
            spawn(0x100, splash_there);
            self->a3 = 0;
            spawn(0x100, splash_there);
        }
    }
    play_script(5, 31);
    thud();
    if (is_played() == NO) {
        self->f3a4 = 0;
        if (self->me->chr == WATER_GOD) { play_on(3); end_move(self->me); }
        for (int i = 0; i < 3; i++) { react(); sleep(1); }
    } else play_on(4);
    see_if_beaten();
    get_up(34);
}
PORT(8005886c) void be_swept_away(void) {
    obj *o = self->me;
    drop_load(o);
    drop_form(self->me);
    his_voice(19, 2);
    play_voice(9, 0, my_side(), self->me->chr);
    take_hit(HIT, 0, 2, 0);
    self->action = 0x50b;
    set_speed_from(self, o, 0x39999);
    self->a6 = 0;
    jump(o, 0x32666, -0x5a3d7, 0x5a3d, 4, 30);
    lie_and_get_up();
}
PORT(80058990) void be_swept_from_edge(void) {
    obj *o = self->me;
    if (o->grip) {
        o->grip = 0;
        self->me->y += 0x800;
        self->me->was_y += 0x800;
    }
    his_voice(19, 2);
    play_voice(9, 0, my_side(), self->me->chr);
    self->a8 = o->flags & MIRRORED ? o->x - 1 : o->x + 1;
    take_hit(KNOCKED, 0, 0, 0);
    o->look |= 0x100;
    self->a6 = 0;
    jump(o, 0x59999, -0x5a3d7, 0x5a3d, 4, 30);
    lie_and_get_up();
}

// Down on his face or away from it, with splinters: by what some of the hero's own moves do to others
static void before_smash(s32 first, s32 count) {
    his_voice(first, count);
    voice(2, 2);
    blood_or_water();
    shake_a_little();
    take_hit(HIT, AT(be_kicked_in_air), 2, 0);
    self->me->look |= 4;
}
static void double_up(void) {
    set_script(0, 28);
    self->a8 = self->script.at;
    self->script += 3;
    play(self->me);
    sleep(3);
    self->script.at = self->a8;
    play_on(4);
    end_move(self->me);
}
PORT(8005faa8) void double_up_sliding(void) { set_speed_from(self, self->me, 0x2b333); double_up(); }
PORT(8005f5a0) void take_knee(void) {
    blood_or_water();
    shake_a_little();
    his_voice(17, 2);
    voice(2, 2);
    take_hit(HIT, AT(be_kicked_in_air), 0, 0);
    self->me->look |= 4;
    double_up();
}
PORT(8005f6d8) void take_smash(void) { before_smash(13, 3); become(double_up_sliding); }
PORT(8005f810) void take_smash_too(void) { before_smash(13, 3); become(double_up_sliding); }
PORT(8005f948) void take_smash_loudly(void) {
    if (self->foe_obj->chr == QUAN_CHI) one_sound(0x185, 3); else sound(0x14);
    voice(2, 2);
    blood_or_water();
    shake_a_little();
    take_hit(HIT, AT(be_kicked_in_air), 2, 0);
    self->me->look |= 4;
    become(double_up_sliding);
}
PORT(8005fb48) void take_smash_down(void) { before_smash(13, 3); become(fall_far); }
PORT(8005fc80) void take_smash_down_loudly(void) {
    if (self->foe_obj->chr == QUAN_CHI) one_sound(0x185, 3); else sound(0x14);
    voice(6, 2);
    blood_or_water();
    shake_a_little();
    take_hit(HIT, AT(be_kicked_in_air), 2, AT(push_foe_off_1));
    self->me->look |= 4;
    become(fall_far);
}
PORT(8005fde4) void fall_far(void) {
    self->me->look |= 0x800;
    fly_off(0x39999, -0x7851e, 0x7851);
    lie_and_get_up();
}
PORT(8005fe50) void take_last_blow(void) {
    blood_or_water();
    shake_a_little();
    his_voice(13, 3);
    voice(6, 2);
    take_hit(HIT, AT(be_kicked_in_air), 2, AT(push_foe_off_1));
    self->me->look |= 4;
    self->me->look |= 0x800;
    fly_off(0x1cccc, -0x90000, 0x7851);
    lie_and_get_up();
}
PORT(8005fff4) void take_last_kick(void) {
    shed();
    self->me->look |= 0x800;
    become(fly_farthest);
}
PORT(800600c8) void fly_farthest(void) {
    blood_or_water();
    shake_a_little();
    his_voice(17, 2);
    voice(6, 2);
    take_hit(HIT, 0, 2, 0);
    self->me->look |= 4;
    fly_off(0x90000, -0x7851e, 0x7851);
    lie_and_get_up();
}
static void be_hit_by_shot(s32 speed) {
    one_sound(0x185, 3);
    voice(6, 2);
    bleed();
    take_hit(HIT, 0, 1, 0);
    fly_off(speed, -0x5a3d7, 0x8ee1);
    lie_and_get_up();
}
PORT(80062920) void be_shot_back(void) { be_hit_by_shot(0x39999); }
PORT(80062a30) void be_shot_forward(void) { be_hit_by_shot(-0x39999); }

// ---- by the specials of the others ---------------------------------------------------------------------------------------------------------------------
enum { PRISONER_ = 15, GUARD = 14 };
static void fire_on_him(s32 what) {
    proc *p = spawn(0x100, r80067d94);
    p->f380 = what;
    p->f384 = guest_of((proc *)hero);
}
static void grunt_of(s32 quiet_one) {                           // one of them has no voice of his own
    if (self->foe_obj->chr == quiet_one) one_sound(0x185, 3); else his_voice(13, 3);
}
PORT(80062c18) void burn_standing(void) {
    obj *o = self->me;
    fire_on_him(10);
    one_sound(0x154, 3);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_script(0, 32);
    set_speed_from(self, o, 0x10000);
    for (int i = 0; i < 12; i++) { play(o); sleep(5); }
    stop(o);
    end_move(o);
}
PORT(80062cf4) void be_kicked_high(void) {
    obj *o = self->me;
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    his_voice(13, 3);
    voice(6, 2);
    shake_a_little();
    set_speed_from(self, o, 0x60000);
    fly_off(13, -0xa570a, 0x8ee1);
    shake_a_little();
    lie_and_get_up();
}
PORT(80062e00) void not_at_all(void) {}
PORT(80062e08) void be_stabbed(void) {
    grunt_of(GUARD);
    voice(6, 2);
    bleed();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    self->a0 = 0x39999;
    slide_back();
}
PORT(80062f50) void be_shoved(void) {
    his_voice(13, 3);
    voice(4, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    self->a0 = 0x39999;
    slide_back();
}
PORT(80063000) void be_struck_by_tool(void) {
    grunt_of(PRISONER_);
    voice(6, 2);
    bleed();
    shake_a_little();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed_from(self, self->me, 0x39999);
    play_script(4, 29);
    self->a0 = 0x2b333;
    slide_back();
}
PORT(80063178) void be_struck_low_by_tool(void) {
    grunt_of(PRISONER_);
    voice(6, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    bleed(0x2800);
    set_speed_from(self, self->me, 0x56666);
    play_script(4, 29);
    self->a0 = 0x1cccc;
    slide_back();
}
PORT(800632ec) void drop_for_good(void) {
    take_hit(HIT, 0, 1, 0);
    voice(6, 2);
    set_script(0, 30);
    play_on(1);
    play_on(1);
    for (;;) sleep(256);
}
static s32 his_way(s32 speed) { return self->foe_obj->flags & MIRRORED ? -speed : speed; }
PORT(80063378) void be_carried_along(void) {
    obj *o = self->me;
    voice(4, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed(o, his_way(0x2b333));
    play_script(4, 29);
    set_speed(o, his_way(0x1cccc));
    play_script(6, 32);
    end_move(self->me);
}
PORT(800634a8) void be_run_over(void) {
    obj *o = self->me;
    voice(6, 2);
    shake_a_little();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed(o, his_way(0x48000));
    fly_off(13, -0x4b333, 0x6947);
    shake_a_little();
    land_on_back();
}
PORT(800635a8) void be_driven_back(void) {
    obj *o = self->me;
    sound(0x1cb);
    voice(6, 2);
    shake_a_little();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed(o, his_way(0x39999));
    play_script(4, 29);
    set_speed(o, his_way(0x48000));
    play_script(6, 32);
    end_move(self->me);
}
PORT(800636f0) void be_touched(void) {
    obj *o = self->me;
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    set_speed_from(self, self->me, 0x28000);
    play_script(4, 32);
    end_move(o);
}
PORT(80063764) void be_held(void) { take_hit(HIT, 0, 1, 0); for (;;) sleep(1); }
PORT(800637a0) void be_slammed(void) {                          // to the ground, and up from it once more
    take_hit(HIT, 0, 1, 0);
    play_voice(16, 0, my_side(), self->foe_obj->chr);
    voice(6, 2);
    fly_off(0xacccc, 0x4b333, 0x7851);
    shake_a_little();
    fly_off(0x48000, -0x5a3d7, 0x7851, 5, 74);
    get_up(33);
}
PORT(800638b0) void fly_burning(void) {
    his_voice(13, 3);
    voice(6, 2);
    take_hit(HIT, 0, 1, 0);
    shake_a_little();
    fire_on_him(7);
    sound(0x143);
    fly_off(0x1cccc, -0x10eb85, 0x7851);
    shake_a_little();
    stop_sound(0x143);
    land_on_back();
}
PORT(800639d4) void be_jolted(void) {
    his_voice(13, 3);
    voice(2, 2);
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    shake_a_little();
    self->a0 = 0x2b333;
    slide_back();
}
PORT(80063a8c) void be_cut_down(void) {
    play_voice(16, 0, my_side(), self->foe_obj->chr);
    voice(6, 2);
    bleed();
    shake_a_little();
    take_hit(HIT, 0, 2, AT(push_foe_off_1));
    fly_off(0x56666, -0x875c2, 0x8ee1);
    lie_and_get_up();
}
PORT(80063bbc) void take_quick_cut(void) {
    take_hit(HIT, AT(be_struck_in_air), 0, AT(enough_5_3));
    his_voice(19, 2);
    voice(4, 2);
    bleed(0x2800);
    set_speed_from(self, self->me, 0x2b333);
    play_script(4, 29);
    end_move(self->me);
}
PORT(80063cf0) void be_pulled_near(void) {
    shake_a_little();
    his_voice(19, 2);
    voice(4, 2);
    take_hit(HIT, 0, 1, 0);
    self->action = 0x61e;
    fly_off(-0x32666, -0x7851e, 0x5a3d, 4, 46);
    self->action = 0;
    lie_and_get_up();
}
PORT(80063ddc) void be_blown_along(void) {
    voice(6, 2);
    take_hit(HIT, 0, 1, 0);
    self->action = 0x61d;
    end_of_script(32);
    set_speed_from(self, self->me, 0x30000);
    set_rate(3);
    for (int i = 0; i < 20; i++) { animate(); sleep(1); }
    self->action = 0;
    stop(self->me);
    end_move(self->me);
}
PORT(80063eb8) void be_whirled_up(void) {                       // and held there for a while
    enum { HIGH = 0xd200, LONG = 58 };
    obj *o = self->me;
    s32 floor = floor_below(o), n = 0;
    play_voice(9, 0, my_side(), self->me->chr);
    take_hit(HIT, 0, 1, 0);
    self->action = 0x61e;
    set_script(0, 49);
    set_rate(2);
    o->fall = -0x70000;
    o->gravity = 0x1800;
    self->in_air = 1;
    do { n++; animate(); sleep(1); } while (o->y > floor - HIGH);
    stop(o);
    s32 bob = 0x2000;
    for (s32 i = 0; i < LONG - n; i++) {
        if (!(i & 7)) bob = -bob;
        o->fall = bob;
        animate();
        sleep(1);
    }
    self->in_air = 0;
    self->action = 0;
    drop_down();
}
PORT(80064060) void be_quaked(void) {
    sound(0x1e5);
    voice(6, 2);
    shake_a_little();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    fly_off(0x48000, -0x4b333, 0x6947);
    shake_a_little();
    land_on_back();
}
PORT(8006412c) void big_one_reels(void) {
    obj *o = self->me;
    take_hit(HIT, 0, 0, AT(enough_6_4));
    at_me();
    bleed_or_splash();
    set_speed_from(self, o, 0x1cccc);
    play_script(4, 28);
    end_move(o);
}
PORT(800641e4) void big_one_slides(void) {
    obj *o = self->me;
    self->script.at = foe_on_right(self);
    at_place(o);
    bleed_or_splash();
    take_hit(HIT, 0, 0, 0);
    set_speed_from(self, o, 0x4f333);
    set_script(0, 28);
    play(o);
    sleep(2);
    play(o);
    sleep(6);
    self->a8 = 10;
    do {
        sleep(1);
        s32 speed = absolute(o->speed);
        set_speed_from(self, o, speed - (speed >> 6));
    } while (--self->a8);
    end_move(o);
}
PORT(8006430c) void be_pinned(void) {                           // he goes where the other one drags him
    enum { DRAGS = 0x11a };
    obj *o = self->me;
    proc *other = self->foe;
    s32 floor = floor_below(o);
    bleed();
    shake_a_little();
    his_voice(13, 3);
    voice(6, 2);
    take_hit(HIT, 0, 0, 0);
    o->y = floor;
    set_script(0, 32);
    last_picture();
    play(o);
    sleep(1);
    do { self->me->x = other->me->x; sleep(1); } while (self->foe->action == DRAGS);
    end_move(o);
}

// ---- by things in the level ----------------------------------------------------------------------------------------------------------------------------
static void turn_as_he_is(obj *o) {                             // take_hit turns him to a8
    self->a8 = o->flags & MIRRORED ? o->x - 1 : o->x + 1;
    take_hit(KNOCKED, 0, 0, 0);
}
PORT(800586b4) void touch_sparks(void) {
    obj *o = self->me;
    turn_as_he_is(o);
    sound(0xc7);
    self->a0 = 3;
    self->a1 = self->me.at;
    spawn_at(ANYBODY, 0x801397a8);
    if (!self->in_air) play_script(2, 32);
    else {
        for (int i = 0; i < 3; i++) { sleep(2); sleep(2); }
        set_speed(o, backwards(o, 0x39999));
        fly_off(13, -0xb47ae, 0x8ee1, 4);
        land_on_back();
    }
    end_move(o);
}
PORT(80058c6c) void be_thrown_off(void) {
    obj *o = self->me;
    take_hit(KNOCKED, 0, 0, 0);
    set_speed(o, backwards(o, 0x4f333));
    play_script(6, 32);
    end_move(o);
}
PORT(80058cf8) void burn(void) {                                // about the place a9
    enum { WAY = 0x7333 };
    obj *o = self->me;
    s16 n = self->a8;
    s32 fire = self->a9;
    drop_load(o);
    drop_form(self->me);
    turn_as_he_is(o);
    self->action = 0x624;
    self->hits--;
    set_speed(o, fire < o->x ? WAY : -WAY);
    set_script(0, 32);
    for (s16 other = 0; n < 188; n++) {
        s32 away = o->x - fire;
        if (absolute(away) > 0x4800) set_speed(o, away < 0 ? WAY : -WAY);
        other ^= 1;
        if (other && (play(o) & 3) == 2) { set_script(0, 32); play(o); }
        sleep(2);
    }
    end_move(o);
}
// By something that cuts: blood, a cry, and off he goes
static void be_cut(s32 noise, s32 speed) {
    obj *o = self->me;
    u32 stays = o->look & 0x100;
    take_hit(KNOCKED, 0, 0, 0);
    self->me->look |= stays;
    at_back(o);
    self->a0 = self->me->z;
    spawn(ANYBODY, bleed_out);
    sound(noise);
    if (self != hero) sound_of_blow(); else hero_cries();
    shed();
    if (self->in_air) {
        set_speed(o, backwards(o, 0x39999));
        fly_off(13, -0xb47ae, 0x8ee1, 4);
        land_on_back();
        return;
    }
    if (self->me->grip < 0) {                                   // off the edge he hangs from
        set_speed(o, 0);
        self->me->y += 0x800;
        self->me->was_y += 0x800;
        self->me->grip = 0;
        make_do(AT(lose_footing), hero);
        return;
    }
    set_speed(o, backwards(o, speed));
    play_script(6, 32);
    end_move(o);
}
PORT(80058ec0) void be_cut_by_blade(void) { be_cut(level != EARTH ? 0x14 : 0xa3, 0x4f333); }
PORT(80058ea0) void be_cut_by_spikes(void) { be_cut_by_blade(); }
PORT(80059174) void be_cut_by_pendulum(void) { be_cut(0xa3, 0x2b333); }

static void bleed_flying(void) {
    self->script.at = self->me->speed;
    at_place(self->me);
    spawn(ANYBODY, bleed_out);
}
static void land_or_drown(void) {
    if (S32(0x800d7670)) spawn(ANYBODY, r800891fc);
    land_on_back();
}
PORT(80059404) void be_struck_by_stone(void) {
    obj *o = self->me;
    take_hit(KNOCKED, 0, 0, 0);
    sound(0x14);
    hero_cries();
    set_speed(o, backwards(o, 0x39999));
    bleed_flying();
    if (self->in_air) {
        fly_off(13, -0xb47ae, 0x8ee1, 4);
        land_or_drown();
        return;
    }
    play_script(6, 32);
    end_move(o);
}
PORT(80059570) void be_tossed_by_stone(void) {
    take_hit(KNOCKED, 0, 0, 0);
    sound(0x1e);
    hero_cries();
    set_speed(self->me, backwards(self->me, 0x39999));
    bleed_flying();
    fly_off(13, -0xb47ae, 0x8ee1, 4);
    land_or_drown();
}
PORT(800596b0) void be_smashed_down(void) {
    obj *o = self->me;
    take_hit(KNOCKED, 0, 0, 0);
    sound(0x1e);
    hero_cries();
    set_speed(o, backwards(o, 0x39999));
    s32 part = bottom_edge(hero_obj);
    part = (part - top_edge(hero_obj)) >> 2;
    self->a5 = 8;
    self->a4 = hero_obj->z;
    self->a0 = left_edge(hero_obj);
    self->a1 = right_edge(hero_obj);
    self->a2 = top_edge(hero_obj) + part;
    self->a3 = bottom_edge(hero_obj) - part;
    spawn(ANYBODY, shed_blood);
    set_script(0, 30);
    self->script += 3;
    set_rate(1);
    if (self->in_air) fly_off(13, 0x875c2, 0x8ee1, 13, -1);
    else play_on(2);
    set_speed(o, 0);
    if (!hero->health) {
        thud();
        end_of_script(30);
        play_on(1);
        hero->action = DEAD;
        set_may(self->me, NOTHING);
        busy = 1;
        for (;;) sleep(2);
    }
    land_on_back();
}
PORT(80059910) void be_blown_up(void) {
    obj *o = self->me;
    take_hit(KNOCKED, 0, 0, 0);
    if (level != BRIDGE) { sound(0xb9); sound(0xa8); }
    hero_cries();
    set_speed(o, backwards(o, 0x56666));
    if (level == BRIDGE) {
        self->a4 = o->z;
        self->a5 = 15;
        box_of(o);
        spawn(ANYBODY, shed_blood);
    } else bleed_flying();
    fly_off(13, -0xb47ae, 0x8ee1, 4);
    land_or_drown();
}
PORT(80059b0c) void be_struck_hard(void) {                      // a9: by what
    enum { BY_FIST = 1 };
    obj *o = self->me;
    s32 by = self->a9;
    take_hit(KNOCKED, 0, 0, 0);
    if (by == BY_FIST) sound(0x130);
    else { sound(0xb9); sound(0xa8); }
    hero_cries();
    bool plain = !(s16)by;
    set_speed(o, backwards(o, plain ? 0x73333 : 0x56666));
    if (plain) {
        at_back(o);
        self->a0 = self->me->z;
        spawn(ANYBODY, bleed_out);
    } else
        for (int i = 0; i < 4; i++) {
            at_back(o);
            self->a1 = dice(7) << 16;
            self->a2 = give_or_take(5) << 16;
            spawn(ANYBODY, bleed_as_told);
        }
    fly_off(13, (s16)by == BY_FIST ? -0xb47ae : -0xc3851, 0x8ee1, 4);
    land_on_back();
}
PORT(80059d4c) void bleed_in_turns(void) {                      // a process: a0 times, a1 ticks between
    s16 left = self->a0;
    s32 wait = self->a1;
    obj *o = self->me;
    while (left > 0) {
        at_back(o);
        self->a8 = o->flags & MIRRORED ? o->x - 0xa00 : o->x + 0xa00;
        self->a1 = dice(7) << 16;
        self->a2 = give_or_take(5) << 16;
        spawn(ANYBODY, bleed_as_told);
        if (wait) {                                             // as long as the one who holds him has him
            if (S32(U32(0x800d8314) + 0x44) == 19 || hero->action == DEAD) break;
            sleep(wait);
        } else left--;
    }
    leave();
}
PORT(80059eb0) void be_pierced(void) {
    enum { DEEP = 13 };
    obj *o = self->me;
    s16 how = self->a9;
    take_hit(KNOCKED, 0, 0, 0);
    sound(0x131);
    hero_cries();
    if (how < DEEP) {
        set_speed(o, backwards(o, 0x39999));
        self->a0 = 4;
        self->a1 = 0;
    } else {
        set_speed(o, 0);
        self->a0 = 1;
        self->a1 = self->health ? 2 : 8;
    }
    spawn(ANYBODY, bleed_in_turns);
    play_script(6, 32);
    if (!self->health) {
        hero_obj->depth = fighters_depth + 1;
        self->a5 = 18;
        self->a4 = hero_obj->z;
        box_of(hero_obj);
        spawn(ANYBODY, shed_blood);
        become(be_cut_to_pieces);
    }
    if (how >= DEEP) {
        set_speed(o, backwards(o, 0x39999));
        play_script(6, 32);
    }
    end_move(o);
}
PORT(8005a464) void be_hit_from(void) {                         // from the side a8 says
    obj *o = self->me;
    if (!self->health) end_move(o);
    take_hit(KNOCKED, 0, 0, 0);
    hero_cries();
    bool in_air = is_in_air() == YES, left = self->a8 > 0;
    s32 speed = in_air ? 0x32666 : 0x1cccc;
    o->flags = left ? o->flags | MIRRORED : o->flags & ~MIRRORED;
    set_speed(o, left ? speed : -speed);
    self->script.at = self->a8;
    self->a8 = o->flags & MIRRORED ? o->x - 0x1e00 : o->x + 0x1e00;
    self->a0 = o->z;
    self->a1 = 0;
    self->a2 = 0;
    spawn(ANYBODY, bleed_as_told);
    if (in_air) { fly_off(13, -0x5a3d7, 0x7851); lie_and_get_up(); }
    else play_script(4, 32);
    end_move(o);
}

// ---- frozen -------------------------------------------------------------------------------------------------------------------------------------------------
static void lighten(obj *o, s32 by) { for (int i = 0; i < 12; i++) o->r[i] += by; }

PORT(80060718) void thaw(void) {
    self->me->flags |= 0x1000;
    self->f3b8 = 0;
    own_colours();
    if (is_in_air() == NO) { end_move(self->me); return; }
    self->action = REELS;
    drop_form(self->me);
    fly_off(0, 0xf0a3, 0x7851);
    lie_and_get_up();
}
PORT(8006032c) void freeze(void) {
    obj *o = self->me;
    if (o->chr == QUAN_CHI) stop_sound(0x1c9);
    self->f3c4 = 26;
    lose_hold();
    self->hits--;
    other_colours();
    if (self->action == FROZEN && self->me->chr != BIG_ONE) {   // for the second time: the ice is thicker
        if (self->f3b8++ >= 9) self->f3b8 = 8;
        if (self->me->b[0] < 224) lighten(self->me, 16);
        for (s32 n = 0; n < self->f3b8 * 16; n++) { sleep(48); lighten(self->me, -1); }
        thaw();
    }
    stop(o);
    o->look |= 4;
    go_behind();
    self->action = FROZEN;
    self->f3b8 = 0;
    o->look &= ~8;
    if (o->chr == BIG_ONE) r80071a9c(); else sleep(256);
    thaw();
}
PORT(8006030c) void be_frozen(void) { freeze(); }

// ---- beaten ----------------------------------------------------------------------------------------------------------------------------------------------------
static void vanish(obj *o) { standings[o->ff8].now--; }
PORT(8005e708) void burn_up(void) {
    obj *o = self->me;
    sleep(60);
    s16 palette = share_palette(0x800be9dc, 256, 0);
    o->palette = palette - 128;
    o->file.at = U32(OWN);
    self->script.at = U32(OWN) + U32(U32(OWN) + 0x28);
    sound(0x47);
    play_on(6);
    vanish(o);
    drop_palette(palette);
    take_out(o, &scene);
    leave();
}
PORT(8005e7ec) void fade_away(void) {
    obj *o = self->me;
    s32 chr = o->chr;
    if (chr == 9 || chr == 10 || chr == 20 || chr == 13 || chr == 19 || chr == 17 || chr == 14) {
        sleep(60);
        o->palette = share_palette(o->file.at + S32(0x800904b4 + o->chr * 4) + 4, 256, 0) - 128;
        set_script(0, 50);
        if (o->chr == 17) { r800a3c08(1); r800a350c(0x233, 1, 0x800ecb28); }
        sound(0x47);
        play_on(6);
    } else sound(0x47);
    vanish(o);
    take_out(o, &scene);
    leave();
}
PORT(80061a78) void be_beaten(void) {
    if (self == last_foe) last_foe = nullptr;
    switch (self->me->chr) {
    case FIRE_GOD: become(r80068e24);
    case WATER_GOD: become(r80066468);
    case WIND_GOD: become_at(0x801375e4);
    case QUAN_CHI: become(r8006cd3c);
    }
    s32 chr = self->me->chr;
    bool own_end = chr == SCORPION_ || (chr >= 8 && chr <= 10) || chr == 13 || chr == 14 || chr == 17 || (chr >= 19 && chr <= 24) || chr == SHINNOK_;
    if (!own_end && level != ARENA && level != FORTRESS) burn_up();
    else fade_away();
    sleep(900);
    self->action = REELS;
    self->health = 41;
    get_up(33);
}
PORT(80061dbc) void fall_beaten(void) {
    shed();
    take_hit(HIT, AT(drop_all_and_fall), 1, 0);
    if (self->me->chr == WATER_GOD) { count_beaten(); become(be_beaten); }
    play_script(5, 30);
    count_beaten();
    thud();
    lie(3, 1);
    become(be_beaten);
}

// ---- the two may not stand in each other ----------------------------------------------------------------------------------------------------------------------------
PORT(800580c4) void set_both_speeds(obj *a, obj *b) { a->speed = self->a6; b->speed = self->a7; }
PORT(800580e8) void set_his_speed(obj *o) { o->speed = self->a7; }
PORT(80058578) void find_height(obj *o) { self->a6 = top_of(o); self->a7 = bottom_of(o); }
PORT(800585e4) void find_distance(obj *a, obj *b) {
    self->a4 = (s16)absolute((a->y >> 8) - (b->y >> 8));
    self->a5 = (s16)absolute((a->x >> 8) - (b->x >> 8));
}
static void keep_apart(proc *p, s32 *pushed) {
    enum { FEET = 43, TOUCHING = 72, NEAR = 75, PUSH = 0x10000 };
    obj *o = p->me;
    find_height(o);
    self->a7 -= FEET;
    bool beside = (s16)self->a5 >= (s16)self->a6 && self->a7 >= (s16)self->a4;
    find_distance(hero_obj, o);
    s32 speed = hero->me->f58;
    if (!beside) {
        self->a6 = speed;
        ++*pushed;
        self->a7 = o->f58;
        set_both_speeds(hero_obj, o);
    } else if ((s16)self->a5 < TOUCHING) {
        bool right = o->x >= hero_obj->x;
        self->a7 = p->f3ae ? 0 : right ? PUSH : -PUSH;
        self->a6 = hero->f3ae ? 0 : right ? -PUSH : PUSH;
        set_both_speeds(hero_obj, o);
        ++*pushed;
        return;
    } else {
        self->a6 = speed;
        if (speed && (s16)self->a5 < NEAR && (speed > 0 ? hero_obj->x < o->x : o->x < hero_obj->x)) {
            if (speed > 0 ? o->f58 < 0 : o->f58 > 0) {          // both come: they stop each other
                ++*pushed;
                o->speed = 0;
                hero_obj->speed = 0;
                return;
            }
            self->a6 = self->a7 = p->action == FROZEN ? speed : speed >> 1;      // he pushes him along
            S16(0x800d813e)++;
            ++*pushed;
            set_both_speeds(hero_obj, o);
            return;
        }
    }
    self->a7 = o->f58;
    if (!*pushed) set_both_speeds(hero_obj, o); else set_his_speed(o);
}
PORT(80058100) void push_apart(void) {                          // a process
    GLOBAL(s16, not_yet_, 0x800d7db0);
    for (;;) {
        sleep(1);
        if (!hero || hero_obj->look & 0x100) continue;
        if (not_yet_) not_yet_--;
        s32 waits = not_yet_, pushed = 0;
        for (u16 n = 0; n < 2; n++) {
            find_height(hero_obj);
            self->a4 = (s16)self->a6;
            self->a5 = self->a7 - 43;
            proc *p = find_process(2 + n, 0xffff);
            if (!p || !p->me || p->me->look & 0x100) continue;
            if (waits) {
                self->a6 = hero->me->f58;
                self->a7 = p->me->f58;
                set_both_speeds(hero_obj, p->me);
            } else keep_apart(p, &pushed);
        }
    }
}
PORT(80058648) void only_wait(void) { for (;;) sleep(1); }
