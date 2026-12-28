// How the hero comes to a bad end: a long fall, and what stands below.
#include "level.h"
#include "effects.h"

enum { KEEPS_AWAY = -1 };

// Only between these two sides, as long as he falls
static bool knows_a_place(void) { self->a8 = any(place_count); return place_count > 0; }
TRY_WHEN(keep_over_place, knows_a_place())
PORT(80051e50) void keep_over_place(void) {
    const s32 *place = (const s32 *)&places[self->a8];
    s32 left = (place[0] - (place[3] >> 1)) << 8, right = left + (place[3] << 8);
    while (hero_obj->gravity) {
        s32 by = left - left_edge(hero_obj);
        if (by > 0) hero_obj->x += by;
        by = right - right_edge(hero_obj);
        if (by < 0) hero_obj->x += by;
        sleep(2);
    }
    leave();
}

static void splinter(s32 colours, s32 x, s32 last) {
    x += give_or_take(15) << 8;
    show_burst(3, colours, x, hero_obj->y + (give_or_take(15) << 8), 0, last);
}
NOT_TRIED(80051f5c, it ends in a new life. port.py compare goes through it)
PORT(80051f5c) void fall_to_death(void) {
    enum { FALLS = 0x50a, DEAD = 0x502, IN_LEAP = 0x308, FROM_LEAP = 0x4600, APART = 0x3c00 };
    set_may(self->me, NOTHING);
    busy = 1;
    play_sound(0xaa, 2, my_side());
    hero_obj->look |= 0x4000;
    if (level == TEMPLE) U8(0x80128be9) = 0;
    if (level == EARTH) set_speed(hero_obj, 0);
    if (self->a8 != -1) spawn(ANYBODY, keep_over_place);
    if (self->action == IN_LEAP) {
        set_script(0, 46);
        self->script += 2;
        play_on(2);
        set_script(0, 30);
        self->script += 4;
        play(self->me);
        sleep(2);
    } else {
        s16 at = place_in_script(hero, 0, 30, 5);
        if (at <= 0) { set_script(0, 30); self->script++; at = 1; }
        for (; at < 5; at++) { play(self->me); sleep(2); }
    }
    self->action = FALLS;
    set_script(1, 8);
    set_rate(2);
    do { animate(); sleep(1); } while (hero_obj->y < self->ground && self->in_air);
    hero_obj->gravity = 0;
    stop(hero_obj);
    if (self->ground < 0x7530) hero_obj->y = self->ground;
    stop_channel(2);
    play_sound(0x10, 0, my_side());
    s32 way = hero_obj->flags & MIRRORED ? 1 : -1;
    s32 colours = self->a8 == -1 ? 0x800be99c : 0x800be960;
    self->me = nullptr;
    splinter(colours, hero_obj->x + way * FROM_LEAP, 48);
    self->a8 = self->next.at;
    for (s32 x = 0; x <= 2 * APART; x += APART) splinter(colours, hero_obj->x - x * way, 0);
    swap_turns(at_address<proc>(self->a8), self->next);
    self->me.at = 1;
    self->a8 = 1;
    spawn(ANYBODY, shake);
    self->me = hero_obj;
    set_script(0, 30);
    self->script += 7;
    play(self->me);
    self->action = DEAD;
    self->health = 0;
    self->in_air = 0;
    hero->f3dc = 0;
    sleep(120);
    lose_life();
    for (;;) sleep(1);
}
PORT(80054470) void watch_his_fall(void) {                      // a process: when he falls too fast, it is over
    for (;; sleep(2)) {
        if (hero_obj->fall <= 0x180000 || (level == WIND && S32(0x8013bf54))) continue;
        hero_obj->speed = 0;
        hero->a8 = -1;
        hero->func = AT(fall_to_death);
        hero->in_air = 1;
        make_do(AT(fall_to_death), hero);
        S16(0x800d7ac6) = S16(0x800d7ac4) = 0;
        leave();
    }
}
// Whatever he does, he does this now.
NOT_TRIED(8003fda0, it is given an address to go on at)
PORT(8003fda0) void make_do(addr func, proc *p) {
    enum { WIND_GOD = 8, UNSEEN = 10 };
    if (p->me->chr == UNSEEN || p->me->chr == WIND_GOD) p->me->look &= ~(0x2000 | HIDDEN);
    send(p, func);
    p->f3be |= 4;
}

// Something heavy comes down on him: piece a9 of the level, till it is at a8.
static bool has_piece(void) { hero->a9 = any(mesh_count); if (any(2)) hero->a8 = meshes[hero->a9].place.t[1]; return true; }
TRY_WHEN(be_crushed, has_piece())
PORT(800525b8) void be_crushed(void) {
    self->action = 0x502;
    self->health = 0;
    self->f39c = 0xdeadbeef;
    set_may(self->me, NOTHING);
    stop(self->me);
    play_sound(0x1a, 0, my_side());
    while (meshes[hero->a9].place.t[1] != hero->a8) sleep(1);
    s16 palette = share_palette(0x800bd600, 256, 0);
    hero_obj->palette = palette - 128;
    hero_obj->look &= ~HAS_SHADOW;
    hero_obj->y = hero->a8 << 8;
    if (palette >= 0) {
        u32 file = U32(WEAPONS);
        self->script.at = file + U32(file + 0xfb0);
        play(hero_obj);
        sleep(8);
        play_on(8);
    }
    sleep(10000);
}

// ---- blades that swing ------------------------------------------------------------------------------------------------------
NOT_TRIED(800570b0, it ends in a new life)
PORT(800570b0) void be_cut_to_pieces(void) {
    self->action = 0x502;
    self->health = 0;
    self->f39c = 0xdeadbeef;
    set_may(self->me, NOTHING);
    stop(self->me);
    play_sound(0x1a, 0, my_side());
    sleep(12);
    hero_obj->look = (hero_obj->look & ~HAS_SHADOW) | HIDDEN;
    fly_apart(hero_obj, hero->ground);
    sleep(60);
    lose_life();
}

static bool near_blade(const mesh &m, s32 far_) {
    return absolute((hero_obj->y >> 8) - m.place.t[1]) < 901 && absolute((hero_obj->x >> 8) - m.place.t[0]) < far_;
}
static void blade_sound(const mesh &m, s32 loud_as, s32 sound, s32 away) {
    s32 loud = own_loudness(loud_as), here = (loud * 4 - (away - 150)) >> 2;
    if (loud < here) here = loud;
    play_sound_at(sound, 0, side_of_place(m.place.t[0]), here);
}
static void remember_home(mesh &m) { memcpy(m.f0c, m.place.t, 12); }

NOT_TRIED(800572b0, it needs the lists of a level. port.py compare goes through it)
PORT(800572b0) void swing_blades(void) {                        // a8: a list of blades. a9: what hangs with them, if anything
    const s16 *blades = table<s16>(self->a8), *others = at_address<s16>(self->a9);
    u16 hurts = (difficulty + 2) * 2;
    for (s32 n = 1; n <= blades[0]; n++) {
        mesh &m = meshes[blades[n]];
        m.f44 = dice(meshes[blades[1]].frame_count - 1);
        remember_home(m);
        if (!others) continue;
        meshes[others[n]].f44 = m.f44;
        remember_home(meshes[others[n]]);
    }
    for (;;) {
        for (s32 n = 1; !near_blade(meshes[blades[n]], 686);) if (++n > blades[0]) { n = 1; sleep(2); }
        for (s32 n = 1; n <= blades[0]; n++) {
            const mesh &m = meshes[blades[n]];
            s32 at_picture = move_piece_like(blades[n], blades[1]);
            if (others) move_piece_like(others[n], others[1]);
            if (absolute((hero_obj->y >> 8) - m.place.t[1]) >= 901) continue;
            s32 away = absolute(m.place.t[0] - (hero_obj->x >> 8));
            if (away < own_loudness(0x30) * 4 + 150 && at_picture == 9) blade_sound(m, 0x30, 0x30, away);
            if (away < own_loudness(0x1d) * 4 + 150 && at_picture == 29) blade_sound(m, 0x1d, 0xab, away);
            bool low = at_picture == 9 || at_picture == 10 || at_picture == 29 || at_picture == 30;
            if (!low || away >= 250 || hero->action == 0x502) continue;
            if ((m.place.t[1] << 8) + 0x124f8 >= bottom_edge(hero_obj) - 0xd800) continue;
            if (right_edge(hero_obj) < m.place.t[0] << 8 || m.place.t[0] << 8 < left_edge(hero_obj)) continue;
            if (away < 20 || !hero->health) {
                hero_obj->depth = fighters_depth + 1;
                self->a5 = 18;
                self->a4 = hero_obj->z;
                self->a0 = left_edge(hero_obj);
                self->a1 = right_edge(hero_obj);
                self->a2 = top_edge(hero_obj);
                self->a3 = bottom_edge(hero_obj);
                spawn(ANYBODY, shed_blood)->me = hero_obj;
                send(hero, AT(be_cut_to_pieces));
            } else {
                take_health(hero, &hurts);
                hero->func = 0x80059174;
                hero->a8 = m.place.t[0] << 8;
                make_do(0x80059174, hero);
            }
        }
        sleep(2);
    }
}
PORT(8005798c) void land_softly(void) {
    self->action = 0x304;
    play_sound(chance(500) == YES ? 0x36 : 0x37, 0, my_side());
    set_script(0, 26);
    play(self->me);
    sleep(3);
}
NOT_TRIED(80057d80, it ends in the next level)
PORT(80057d80) void wait_for_victory(void) {                    // a process: until the last one of a level is beaten
    sleep(60);
    proc *p;
    while (!(p = find_process(2, 0xffff))) sleep(2);
    while (p->health) sleep(2);
    for (int i = 0; i < 5; i++) sleep(120);
    self->a0 = 1;
    sleep(300);
    next_level();
    leave();
}

// Each level counts for itself how long he has been falling at a place that kills. Whether it is over now.
// Below -1: he looked down before, and falls at once.
bool falls_to_his_death(s32 place, s32 &last, s16 &times, s16 long_enough) {
    if (!last) last = now - 4;
    if (hero->on_rope || !hero->in_air || hero->func == AT(fall_to_death)) return false;
    if (place >= -1 && times < long_enough) {
        times = now - last < 3 ? times + 1 : 0;
        last = now;
        return false;
    }
    hero_obj->speed = 0;
    hero->a8 = place < -1 ? -1 : place;
    hero->func = AT(fall_to_death);
    send(hero, AT(fall_to_death));
    times = 0;
    last = now - 4;
    return true;
}
void falls_sooner(s32 place, u16 &last, s16 &times) {           // in the levels of the last games written: with a shorter clock
    enum { LONG_ENOUGH = 11 };
    if (!last) last = now - 4;
    s32 when = last;
    falls_to_his_death(place, when, times, LONG_ENOUGH);
    last = when;
}
