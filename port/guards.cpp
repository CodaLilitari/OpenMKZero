// The guards of the prison and the fortress: knives, a stamp that shakes the floor, and the cloaked ones with
// their fire. Some of these belong to others too.
#include "specials.h"

TRY_AS(2, 3)

// ---- the one with knives ----------------------------------------------------------------------------------------------------
enum { KNIFE = 0x25454, GUARD = 14 };
TRY_WHEN(fly_as_knife, self->me->chr == GUARD && has_file(0x800d7d20))
PORT(8006b6ac) void fly_as_knife(void) {                        // f398 lower than his hand
    enum { HAND = 0x5c00, FAST = 0x80000 };
    s32 slot;
    make_shot_here(self->me->chr, 2, 70, 40, 40, &slot, KNIFE);
    bool to_left = self->a3 == MIRRORED, hit = false, back = false;
    self->me->x += to_left ? -HAND : HAND;
    self->me->speed = to_left ? -FAST : FAST;
    self->me->y += self->f398.at;
    set_script(1, 2);
    u32 n = 0;
    do {
        if (!(n & 3)) sound(0x204);
        if (!hit) hit = hits_with(self->me, 16) == YES;
        if (hit && blocked == 1 && !back) {
            self->me->speed >>= 2;
            self->me->speed = -self->me->speed;
            back = true;
            self->me->fall = -0x40000;
            end_of_script(67);
        }
        if (back) self->me->fall += 0xa000;
        n++;
        play(self->me);
        sleep(1);
    } while (!is_leaving_view(self->me, 180));
    vanish_from(slot);
}
static void throw_knife(s16 script, s32 lower) {
    begin_move(self->me);
    voice(0, 2);
    set_script(1, script);
    play_on(5);
    spawn(SHOT, fly_as_knife)->f398.at = lower;
    play_on(5);
    sleep(30);
    play_on(4);
}
PORT(8006b568) void throw_knife_high(void) { throw_knife(0, 0); }
PORT(8006b608) void throw_knife_low(void) { throw_knife(1, 0x3000); }
PORT(8006b928) void leap_and_stab(void) {
    obj *o = self->me;
    begin_move(o);
    voice(0, 2);
    set_script(1, 0);
    o->fall = -0x60000;
    o->gravity = 0x6000;
    self->in_air = 1;
    set_speed_to(self, o, 0x26000);
    bool hit = false;
    s32 floor;
    for (s32 n = 0;; n++) {
        if (n < 7) play(o);
        for (int i = 0; i < 2; i++) {
            sleep(1);
            if (n == 5 && !hit) { sound(0x30); hit = hits_with(self->me, 14) == YES; }
            if (n == 6 && !hit) hit = hits_with(self->me, 15) == YES;
        }
        floor = self->ground;
        if (o->y >= floor) break;
    }
    o->y = floor;
    self->in_air = 0;
    stop(o);
    sleep(40);
    end_of_script(65);
    play_on(4);
}
static void slow_blow(s16 script, s32 noise, u16 blow, s32 wait) {
    begin_move(self->me);
    voice(0, 2);
    sound(noise);
    set_script(0, script);
    play_on(3);
    bool hit = false;
    for (int n = 0; n < 5; n++) {
        if (!hit) hit = hits_with(self->me, blow) == YES;
        sleep(1);
    }
    if (hit) sleep(wait);
    play_on(3);
}
PORT(8006bae4) void slow_blow_3(void) { slow_blow(15, 2, 3, 20); }
PORT(8006bbe0) void slow_blow_2(void) { slow_blow(14, 0x30, 2, 30); }
PORT(8006bcdc) void slow_blow_0(void) { slow_blow(17, 0x30, 0, 50); }

PORT(8006bde0) void nothing_special_1(void) {}
PORT(8006bde8) void nothing_special_2(void) {}
PORT(8006be18) void nothing_special_3(void) {}

PORT(8006be28) void stamp(void) {
    u16 harm = 15;
    begin_move(self->me);
    set_script(1, 8);
    play_on(8);
    sleep(20);
    play_on(5);
    sound(0x128);
    shake_a_little();
    if (hero_in_air() == NO) {
        play_one_voice(6, 2, 0, my_side(), hero->me->chr);
        take_health(hero, &harm);
        make_do(AT(be_touched), hero);
    }
    sleep(40);
    play_on(5);
}

// ---- the four with cloaks --------------------------------------------------------------------------------------------------------
enum { FIRST = 21, EARTHEN = 22, THIRD, ICY };
struct cast { s32 x, y, speed, fall, off_x, off_y, tilt, recoil, flash_x, flash_y; };       // for each of them
static_assert(sizeof(cast) == 40, "cast");
static bool has_cloak(void) { return self->me->chr >= FIRST && self->me->chr <= ICY && has_file(U32(0x800ae558 + self->me->chr * 4)); }

LIMITS(8006bf1c, 0: 1..5, 1: 0..0, 2: 0..2)
TRY_WITH(cast_at_hero, 1, 0x800aef28 + any(4) * 160)
TRY_WHEN(cast_at_hero, has_cloak())
PORT(8006bf1c) void cast_at_hero(s16 script, const cast *all, s32 blow) {
    obj *o = self->me;
    begin_move(o);
    set_script(1, script);
    for (int n = 0; n < 3; n++) { play(o); sleep(2); }
    const cast &c = all[self->me->chr - FIRST];
    self->a0 = c.flash_x;
    self->a1 = c.flash_y;
    self->a2 = self->me->chr;
    ptr<proc> shot = spawn(SHOT + 6, fly_as_spell);
    shot->f380 = c.x;
    shot->f384 = c.y;
    shot->f388 = c.speed;
    shot->each_frame = c.fall;
    shot->f390 = c.off_x;
    shot->f394 = c.off_y;
    shot->f39c = blow;
    shot->f398.at = c.tilt;
    s32 speed = c.recoil;
    for (int n = 0; n < 20; n++) {
        set_speed_from(self, o, speed);
        speed -= speed >> 2;
        if (speed < 0) speed = 0;
        sleep(1);
        if (n == 2 || n == 5) play(o);
    }
    for (int n = 0; n < 4; n++) sleep(1);
    play_on(4);
    if (o->chr == ICY && hero->action == FROZEN)                // he shows who he is
        become_another(o, 0x800d7ec4, 20, 0x19134, 0x800d7edc, 0, self->ground + 0xb900, true);
}
PORT(8006c218) void cast_ahead(void) { cast_at_hero(4, table<cast>(0x800aef28), 0); }
PORT(8006c244) void cast_low(void) { cast_at_hero(1, table<cast>(0x800aefc8), 0); }
PORT(8006c29c) void cast_up(void) { cast_at_hero(5, table<cast>(0x800af108), 1); }
PORT(8006c2c8) void cast_down(void) { cast_at_hero(3, table<cast>(0x800af1a8), 2); }

static bool one_casts(void) { self->a2 = FIRST + any(4); self->f39c = any(3); return has_file(U32(0x800ae558 + self->a2 * 4)); }
TRY_WHEN(fly_as_spell, one_casts())
PORT(8006c2f4) void fly_as_spell(void) {
    s32 chr = self->a2;
    u16 blow = self->f39c;
    const obj *he = self->me;
    if (chr == FIRST) sound(0x126);
    sound(chr == THIRD ? 0x22b : 0x22c);
    s32 dx = he->flags & MIRRORED ? -self->a0 : self->a0, dy = self->a1, z = self->me->z;
    s32 r = chr == EARTHEN ? 64 : 0, g = chr == EARTHEN ? 48 : chr == FIRST || chr == THIRD ? 64 : 0, b = r || g ? 0 : 64;
    S32(0x800d8218) = dx;
    S32(0x800d7ae4) = 0;
    S32(0x800d7ae0) = 2;
    S32(0x800d8228) = z;
    S32(0x800d8224) = dy;
    ring_grows(128, -8, 6, 4);
    S32(0x800d7dcc) = 24;
    auto start_ring = [&](addr ring, s32 y) {
        self->a0 = self->me->x + (dx << 8);
        self->a1 = y;
        self->a2 = z;
        self->a4 = r;
        self->a5 = g;
        self->a6 = b;
        spawn_at(ANYBODY, ring);
    };
    start_ring(AT(spread_flat_ring), self->me->y);
    sleep(1);
    ring_grows(128, -1, 6, 2);
    start_ring(AT(spread_upright_ring), self->me->y + (dy << 8));
    s32 slot;
    make_shot_here(chr, 6, 70, 90, 90, &slot, table<s32>(0x800af1f4)[chr]);
    obj *o = self->me;
    bool to_left = self->a3 == MIRRORED;
    auto way = [&](s32 v) { return to_left ? -v : v; };
    o->y = ((o->y >> 8) + self->f384) << 8;
    o->off_y = self->f394;
    o->depth = fighters_depth;
    o->fec = -1;
    o->speed = way(self->f388);
    o->x = ((o->x >> 8) + way(self->f380)) << 8;
    o->off_x = way(self->f390);
    S16(guest_of(o) + 0x4e) = way(self->f398.at);
    o->fall = self->each_frame;
    set_script(1, 6);
    bool hit = false;
    do {
        play(self->me);
        for (int n = 0; n < 2 && !hit; n++) {
            hit = hits_with(self->me, blow) == YES;
            if (!hit) sleep(1);
        }
    } while (!hit && !U8(0x800d7ad4) && !is_leaving_view(self->me, 200));
    if (hit) {
        if (chr == EARTHEN) stop_sound(0x127);
        sound(chr == ICY ? 1 : 0x128);
        stop(self->me);
        set_script(1, 7);
        play_on(4);
    }
    vanish_from(slot);
}

// ---- one takes the hero by his collar and kicks him away ----------------------------------------------------------------------------------
PORT(80064d34) void hold_and_kick(void) {
    enum { FOR_NOW = 3000 };
    static const struct { s16 side, down; s16 wait; } way[] = {{120, -16, 20}, {25, -40, 4}, {41, -24, 50}, {30, 0, 4}, {-52, 17, 4}, {-14, 32, 4}};
    obj *o = self->me;
    begin_move(o);
    play_voice(11, 0, my_side(), self->me->chr);
    set_script(1, 0);
    play_on(4);
    if (!hits(17)) { sleep(45); return; }
    stop(hero->me);
    if (blocked) { sleep(25); return; }
    not_pushed = FOR_NOW;
    {
        acting_as he(hero);
        hero_obj->look |= 0x80;
        set_script(0, 32);
        last_picture();
        play(hero->me);
    }
    put_with(o, hero->me);
    hero->in_air = 1;
    for (const auto &w : way) {
        bool first = &w == way;
        step(hero->me, w.side, w.down);
        if (first) { acting_as he(hero); face_foe(hero->me); }
        else play(o);
        sleep(w.wait);
    }
    voice(0, 2);
    play_on(4);
    hero_obj->look &= ~0x80;
    not_pushed = 0;
    hits(18);
    play_on(4);
    sleep(30);
    play_on(4);
}
