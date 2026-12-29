// The Fire level: jets and walls of flame, lifts with levers, platforms, spikes, and a door with three locks. The arena
// uses some of it too. Its god is in fire_god.cpp.
#include "dust.h"
#include "specials.h"

TRY_AS(1, 1)

enum : u32 { FINDS = 0x80135bc8, SPARKS = 0x800be924 };
TABLE(cloud, flames, 0x801359c8, 3);
GLOBAL(s16, hot_wall, 0x801360c8);                              // he is where the wall burns
GLOBAL(s16, burning_jets, 0x801360cc);                          // a bit each
GLOBAL(s16, jets_play, 0x801360d0);                             // which of three patterns, where he is. 0: none
TABLE(s16, jet_places, 0x801360d4, 3);
GLOBAL(s16, burning_wall, 0x801360dc);                          // which part of it
struct wall_part { s16 places[3]; };
TABLE(wall_part, wall_parts, 0x80135f64, 4);
GLOBAL(s16, in_heat, 0x80136128);
enum lift_state { RESTS, GO, GOES };                            // 0 again when it is back
TABLE(s32, lifts, 0x8013612c, 3);
GLOBAL(s32, door, 0x801360f0);
GLOBAL(request, lift_sound, 0x801360f8);
GLOBAL(s32, levers_pulled, 0x800d8270);                         // a bit each
enum { FLAME = 0x144, IGNITES = 0x142, HEARD = 128, STOPS = 3 };                         // sounds. What end_sound says while one plays
LEFT_OVER(fire, 0x801360da, 0x801360dc, what a place says about its jets)

// ---- how the level begins --------------------------------------------------------------------------------------------------------
static void start_platform(u16 pid, s32 floor, u32 height, u32 pieces, s32 speed, s32 its_wall, s32 n) {
    self->a0 = floor;
    self->a1 = height;
    self->a2 = pieces;
    self->a3 = speed;
    self->a4 = its_wall;
    self->a5 = n;
    spawn(pid, move_platform_of_fire);
}
NOT_NEEDED(fire, 801310c0, a part of begin_in_fire)
NOT_NEEDED(fire, 80131144, a part of begin_in_fire)
NOT_NEEDED(fire, 80131190, a part of begin_in_fire)
NOT_NEEDED(fire, 801313d8, a part of begin_in_fire)
NOT_TRIED(fire, 80131064, it needs a level that begins. port.py compare goes through it)
PORT(fire, 80131064) void begin_in_fire(void) {
    enum : u32 { HEIGHTS = 0x801360e0, PIECES = 0x80136000, LIFT_GROUPS = 0x80135fb8, DOOR_GROUP = 0x80135fe8 };
    enum { FLAME_COLOURS = 0x24d4, ROPE_COLOURS = 0x8f, FIRST_AT = -0x4fe, SECOND_AT = -0x1fe };
    most_view_y = most_view_x = 0x7ff00000;
    S32(0x800d7aa0) = S32(0x800d7aac) = 256;
    least_view_y = least_view_x = 0x80100000;
    S32(0x800d7ab0) = S32(0x800d7abc) = 512;
    S32(0x800d7aa4) = S32(0x800d7aa8) = S32(0x800d7ab4) = S32(0x800d7ab8) = 0;
    S16(0x80136114) = 0;
    S32(0x800d7d24) = 0;
    s32 *heights = table<s32>(HEIGHTS);
    heights[0] = heights[2] = FIRST_AT;
    heights[1] = SECOND_AT;
    for (s32 &l : lifts) l = RESTS;
    door = RESTS;
    if (!loaded) { stage++; forget_finds_in_fire(); }
    opened = 0;
    loaded++;
    load_file_for(OWN, 0x3b);
    everything_there();
    if (rope_count > 0) {
        u32 file = U32(WEAPONS), palette = file + U32(file + U32(file + 0xf74) + 12);
        put_palette(palette + 4, *at_address<s32>(palette), ROPE_COLOURS);
    }
    hang_ropes();
    S32(0x801360ec) = 0;
    S32(0x80136110) = 0;
    spawn(0x23, work_jets);
    s16 colours = share_palette(U32(OWN) + FLAME_COLOURS, 256, 0);
    for (cloud &c : flames) c.palette = colours;
    for (s32 n = 0; n < 3; n++) { self->a0 = guest_of(&flames[n]); spawn(0x16 + n, run_cloud); }
    self->a0 = 19;
    self->a1 = FINDS;
    spawn(0x19, show_finds);
    start_platform(0x1a, 15, HEIGHTS, PIECES, -4, 36, 0);
    start_platform(0x1b, 31, HEIGHTS + 4, PIECES + 16, 4, 37, 1);
    start_platform(0x1c, 16, HEIGHTS + 8, PIECES + 32, -4, 38, 2);
    self->a0 = LIFT_GROUPS;
    spawn(0x1d, work_lifts_of_fire);
    self->a0 = DOOR_GROUP;
    spawn(0x1e, work_door_of_fire);
    spawn(0x1f, watch_fire);
    spawn(0x20, zoom);
    spawn(0x21, move_machines);
    spawn(0x22, spike_hero);
    spawn(0x23, spike_foe);
    spawn(0x24, burn_hero_in_fire);
    spawn(0x25, burn_foe_in_fire);
    spawn(0x26, light_hot_wall);
    load_file_for(0x800d8200, 0x28);
    load_file_for(0x800d81ec, 0x20);
    S16(0x800d7830) = 1;
}
PORT(fire, 801357ac) void forget_finds_in_fire(void) { for (s32 n = 0; n < 19; n++) table<find>(FINDS)[n].taken = 0; }
TRY_WHEN(find_in_fire, has_code_of("fire"))
LIMITS(fire, 80135730, 0: 0..1, 1: 0..3)
PORT(fire, 80135730) void find_in_fire(s32 how, s32 which) {
    if (how) return;
    spawn(ANYBODY, show_checkpoint);
    take_thing(which + 23);
    stage = which + 2;
    play_sound(0x3b, 0, side_of_x(self->me->x));
}

// ---- jets of flame --------------------------------------------------------------------------------------------------------------------------------
static void light(cloud &c, const spot &s) { c.x = s.x; c.y = s.y; c.at_once = 6; c.z = s.z; }
static void smoke_over(const cloud &c) { smoke_within((c.x - 16) << 8, (c.x + 16) << 8, (c.y - 32) << 8, c.y << 8); }
static void hear_flame(request *how, s32 which, s32 x) {        // that many dots away
    how->side = side_of_x(x << 8);
    s32 away = (s16)absolute(x - (hero_obj->x >> 8)) >> 3;
    how->loud = away >= HEARD ? 0 : HEARD - 1 - away;
    change_tune(which, how);
}
struct jets { s16 on[3], wait, goes_on; };                      // a step of a pattern
NOT_TRIED(fire, 80131694, it never ends)
PORT(fire, 80131694) void work_jets(void) {
    enum { SONG = 0x22b, ROARS = 9 };
    static const u32 patterns[] = {0x80136030, 0x80136044, 0x80136078};
    on_stack<request> how;
    burning_jets = 0;
    jets_play = 0;
    no_music();
    begin_song(SONG);
    bool is_heard = false, goes_on = false;
    const jets *step = nullptr;
    auto quiet = [&] { if (is_heard) stop_sound(FLAME); is_heard = false; };
    for (;; sleep(2)) {
        burning_jets = 0;
        if (!jets_play) {
            goes_on = false;
            quiet();
            if (!hot_wall) for (s32 n = 0; n < 2; n++) { if (flames[n].at_once) smoke_over(flames[n]); flames[n].at_once = 0; }
            continue;
        }
        if (!goes_on) step = table<jets>(patterns[jets_play == 1 ? 0 : jets_play == 2 ? 1 : 2]);
        for (s32 n = 0; n < 2; n++) flames[n].at_once++;        // those that burned before have more now, unless they go on
        s32 middle = 0, count = 0;
        for (s32 n = 0; n < 3; n++) {
            if (!step->on[n]) continue;
            cloud &c = flames[n ? 1 : 0];
            light(c, places[jet_places[n]]);
            s32 x = c.x;
            sleep(10);
            count++;
            play_sound(IGNITES, 0, side_of_place(n == 1 ? x : (s32)c.x));
            middle += n == 1 ? x : (s32)c.x;
            burning_jets |= 1 << n;
        }
        if (count) middle /= count;
        if (!burning_jets) quiet();
        else if (is_heard) hear_flame(how, ROARS, middle);
        else { is_heard = true; play_kept_sound(FLAME, ROARS, 0, how); }
        for (s32 n = 0; n < 2; n++) if (flames[n].at_once > 6) smoke_over(flames[n]);
        for (s32 n = 0; n < 2; n++) if (flames[n].at_once != 6) flames[n].at_once = 0;
        goes_on = step->goes_on;
        for (s32 n = step++->wait; n > 0; n--) { if (burning_jets) hear_flame(how, ROARS, middle); sleep(2); }
    }
}

// ---- the wall that burns, part after part -----------------------------------------------------------------------------------------------------
static void flame_is(cloud &c, s32 at_once, s16 rises, s16 comes, s16 size, s32 life) {
    c.at_once = at_once;
    c.speed_y = rises;
    c.speed_z = comes;
    c.size[1] = size;
    c.life = life;
}
NOT_TRIED(fire, 801350d4, it never ends)
PORT(fire, 801350d4) void light_hot_wall(void) {
    enum { ROARS = 10, PARTS = 4, LONG_ENOUGH = 9 };
    on_stack<request> how;
    bool burns = false, by_twos = false;
    s32 since = 0;
    auto put = [](s32 n) { const spot &s = places[wall_parts[burning_wall].places[n]]; flames[n].x = s.x; flames[n].y = s.y; };
    auto hear = [&] { how->side = side_of_place(flames[1].x); change_tune(ROARS, (request *)how); };
    burning_wall = 0;
    for (;; sleep(4)) {
        if (hot_wall && !burns) {
            s32 which_way = dice(32);
            for (s32 n = 0; n < 3; n++) {
                if (n == 2) {
                    by_twos = which_way < 17;
                    play_sound(IGNITES, 0, side_of_place(flames[1].x));
                    play_kept_sound(FLAME, ROARS, 0, how);
                    burns = true;
                    hear();
                }
                flame_is(flames[n], 5, -50, -500, 64, 8);
                put(n);
                flames[n].z = places[wall_parts[burning_wall].places[n]].z;
            }
        } else if (hot_wall && ++since >= LONG_ENOUGH) {
            for (cloud &c : flames) { self->me = nullptr; show_burst(3, SPARKS, c.x << 8, c.y << 8, 15, 0); }
            since = 0;
            burning_wall += by_twos ? 2 : 1;                    // 0, 1, 2, 3, then 0, 2, 1, 3
            if (burning_wall >= PARTS) {
                if (!by_twos) { by_twos = true; burning_wall = 0; }
                else if (burning_wall & 1) { by_twos = false; burning_wall = 0; }
                else burning_wall = 1;
            }
            for (s32 n = 0; n < 3; n++) put(n);
            play_sound(IGNITES, 0, side_of_place(flames[1].x));
            hear();
        }
        if (hot_wall || !burns) continue;
        stop_sound(FLAME);
        burns = false;
        since = 0;
        burning_wall = 0;
        for (cloud &c : flames) flame_is(c, 0, -120, 0, 40, 12);
    }
}

// ---- what they do to people ----------------------------------------------------------------------------------------------------------------------
struct box { s32 left, right, top, bottom; };                   // whole dots
static box box_of_body(obj *o) {
    enum { HALF = 0x1800 };
    s32 left = o->x - HALF, right = o->x + HALF, top = top_edge(o) - (o->height << 9), bottom = bottom_edge(o) - (o->height << 9);
    return {left >> 8, right >> 8, top >> 8, bottom >> 8};
}
static box around(const spot &s, s32 half, s32 above, s32 below) { return {s.x - half, s.x + half, s.y - above, s.y + below}; }
static bool meet(const box &a, const box &b) { return a.right >= b.left && b.right >= a.left && a.bottom >= b.top && b.bottom >= a.top; }
static void smoke_from(const box &b) { smoke_within((b.left + 16) << 8, (b.right - 16) << 8, (b.top + 16) << 8, (b.bottom - 16) << 8); }
static bool in_burning_wall(const box &b) { return hot_wall && meet(b, around(places[wall_parts[burning_wall].places[1]], 128, 192, 192)); }
static bool in_jet(const box &b, s32 n) { return burning_jets >> n & 1 && meet(b, around(places[jet_places[n]], 40, 192, 0)); }
static void hurt_hero_with(u16 *hurt, bool &died) {
    died = take_health(hero, hurt) == YES;
    if (!died) return;
    send(hero, hero->in_air ? AT(fall_back) : AT(hero_control));
    sleep(1000);
}
static void cry(void) { s32 n = dice(3) + 0x146; play_sound(n, 0, 0x40); }
NOT_TRIED(fire, 8013423c, it never ends)
PORT(fire, 8013423c) void burn_hero_in_fire(void) {
    u16 in_wall = 14, in_flame = 3;
    for (s32 times = 0;; sleep(2)) {
        box b = box_of_body(hero_obj);
        bool died;
        if (in_burning_wall(b) && hero->health) {
            hurt_hero_with(&in_wall, died);
            if (!died) { sleep(8); smoke_from(b); cry(); }
            sleep(10);
        }
        if (jets_play && burning_jets) for (s32 n = 0; n < 3; n++) {
            if (!in_jet(b, n) || !hero->health) continue;
            if (!(++times & 7)) { smoke_from(b); cry(); }
            hurt_hero_with(&in_flame, died);
        }
    }
}
NOT_TRIED(fire, 80134a24, it never ends)
PORT(fire, 80134a24) void burn_foe_in_fire(void) {
    enum { FROZEN = 0x610 };
    u16 in_wall = 36, in_flame = 2;
    for (s32 times = 0;; sleep(2)) {
        proc *p = find_process(2, 0xffff);
        if (!p) continue;
        box b = box_of_body(p->me);
        if (in_burning_wall(b) && p->health) {
            take_health(p, &in_wall);
            make_do(AT(stop_and_reel), p);
            sleep(8);
            smoke_from(b);
            sleep(160);
        }
        if (jets_play && burning_jets) for (s32 n = 0; n < 3; n++) {
            if (!in_jet(b, n) || !p->health) continue;
            if (!(++times & 7)) smoke_from(b);
            if (p->action == FROZEN) make_do(AT(thaw), p);
            take_health(p, &in_flame);
        }
    }
}
TABLE(s16, spiked_walls, 0x80135950, 7);
enum { HALF_SPIKES = 42 };
static bool spiked(proc *p, const box &b, const wall &w, u16 *hurt) {          // he is thrown back, and further from the side
    enum { MIDDLE = 24 };
    box spikes = {w.x - HALF_SPIKES, w.x + HALF_SPIKES, w.y - HALF_SPIKES, w.y};
    if (!meet(b, spikes) || !p->health) return false;
    bool from_above = (b.bottom >= spikes.bottom && spikes.top >= b.top) || spikes.bottom < b.top;
    if (b.left + MIDDLE < w.x) p->me->flags &= ~MIRRORED; else p->me->flags |= MIRRORED;
    take_health(p, hurt);
    if (p->me.at == hero_obj.at) set_may(hero->me, NOTHING);
    make_do(from_above ? AT(be_blown_back) : AT(fly_off_far), p);
    play_sound(0x146, 0, 0x40);
    self->a5 = 8;
    self->a4 = 0;
    self->a0 = spikes.left << 8;
    self->a1 = spikes.right << 8;
    self->a2 = (spikes.top << 8) + 0xd800;
    self->a3 = (spikes.bottom << 8) + 0xd800;
    spawn(0x35, shed_blood)->me = hero_obj;                     // of the hero, even when he is not the one
    sleep(60);
    return true;
}
NOT_TRIED(fire, 80133500, it never ends)
PORT(fire, 80133500) void spike_hero(void) {
    enum { FAR_AWAY = 28000, GRINDS = 0x17a, KEPT = 17 };
    on_stack<request> how;
    u16 hurt = 12;
    for (;; sleep(2)) {
        box b = box_of_body(hero_obj);
        s32 nearest = FAR_AWAY;
        for (s16 n : spiked_walls) {
            const wall &w = walls[n];
            wall_there[n] = 1;
            s32 away = absolute(w.x - HALF_SPIKES - b.left);
            if (away < nearest) nearest = away;
            if (meet(b, {w.x - HALF_SPIKES, w.x + HALF_SPIKES, w.y - HALF_SPIKES, w.y}) && hero->health) wall_there[n] = 0;
            spiked(hero, b, w, &hurt);
        }
        nearest >>= 4;
        s32 loud = nearest >= HEARD ? 0 : HEARD - 1 - nearest;
        if (loud > 0) {
            if (end_sound(GRINDS) != STOPS) play_kept_sound(GRINDS, KEPT, 0, how);
            how->loud = loud;
            change_tune(KEPT, (request *)how);
        } else if (end_sound(GRINDS) == STOPS) stop_sound(GRINDS);
    }
}
NOT_TRIED(fire, 80133b40, it never ends)
PORT(fire, 80133b40) void spike_foe(void) {
    u16 hurt = 12;
    for (;; sleep(2)) {
        proc *p = find_process(2, 0xffff);
        if (!p) continue;
        box b = box_of_body(p->me);
        for (s16 n : spiked_walls) spiked(p, b, walls[n], &hurt);
    }
}

// ---- what moves ------------------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(fire, 80133fbc, it never ends)
PORT(fire, 80133fbc) void move_machines(void) {                 // two kinds of them, each like its first
    const s16 *kinds[2] = {table<s16>(0x80135960), table<s16>(0x80135990)};
    for (const s16 *all : kinds) for (; *all != -1; all++) { mesh &m = meshes[*all]; m.f44 = 1; memcpy(m.f0c, m.place.t, sizeof m.f0c); }
    for (;; sleep(2)) {
        self->a0 = self->a1 = self->a2 = self->a3 = 0xdeaf;
        for (const s16 *all : kinds) move_piece(all[0]);
        for (const s16 *all : kinds) for (const s16 *n = all + 1; *n != -1; n++) move_piece_like(*n, all[0]);
    }
}
NOT_TRIED(fire, 80131ce4, it never ends)
PORT(fire, 80131ce4) void move_platform_of_fire(void) {         // a process: a0 a floor, a1 its height, a2 pieces, a3 speed, a4 a wall, a5 which
    enum { HUMS = 0x17b, KEPT = 32, HIGHEST = -0x500, WAY = 0x300, WALL_BELOW = 63 };
    s32 &height = *at_address<s32>(self->a1);
    const s16 *pieces = table<s16>(self->a2);
    s32 floor = self->a0, its_wall = self->a4, sound = self->a5 + KEPT;
    on_stack<request> how;
    sleep(12);
    play_kept_sound(HUMS, sound, 0, how);
    how->loud = 0;
    change_tune(sound, (request *)how);
    s32 by = self->a3, home = floors[floor].y, y = home + height;
    for (const s16 *n = pieces; *n != -1; n++) ((s32 *)meshes[*n].f0c)[1] = meshes[*n].place.t[1];
    for (;; sleep(2)) {
        height += by;
        y += by;
        if ((u32)(height - HIGHEST) > WAY) { by = -by; height += by; y += by; }
        for (const s16 *n = pieces; *n != -1; n++) meshes[*n].place.t[1] = ((s32 *)meshes[*n].f0c)[1] + height;
        platform &f = floors[floor];
        s32 away = absolute(f.x - (hero_obj->x >> 8)) >> 4;
        how->side = side_of_place(f.x);
        how->loud = away >= HEARD ? 0 : HEARD - 1 - away;
        change_tune(sound, (request *)how);
        f.y = y;
        walls[its_wall].y = y + WALL_BELOW;
        f.slack = by;
        f.kind |= 0x77;
    }
}
struct group { u32 pieces, floors, walls; };                    // lists
static void start_groups(u32 list, u16 pid, ptr<proc> *all) {
    for (const group *g = at_address<group>(list); g->pieces; g++) {
        self->a0 = self->a1 = self->a2 = 0;
        self->a3 = g->pieces;
        self->a4 = g->floors;
        self->a5 = g->walls;
        self->a6 = -3;
        *all++ = spawn(pid, move_together);
    }
}
static void show_lift(proc *lift, bool from_far, u16 pid, s32 left, s32 above) {
    const platform &f = floors[*table<s16>(lift->a4)];
    self->a0 = 30;
    self->a1 = (f.x << 8) - left;
    self->a3 = from_far;
    self->a2 = (f.y << 8) - above;
    spawn(pid, look_there);
}
static void move_lift(proc *lift, s32 which, s32 least, s32 most, s32 speed, s32 sound, u16 pid, addr how) {
    enum { MOVES = 0xa7, KEPT = 19 };
    play_kept_sound(MOVES, KEPT + sound, 0, &lift_sound);
    lifts[which] = GOES;
    self->a0 = guest_of(lift);
    self->a1 = least;
    self->a2 = most;
    self->a3 = speed;
    self->a4 = guest_of(&lifts[which]);
    self->a5 = sound;
    spawn_at(pid, how);
}
NOT_TRIED(fire, 80131f68, it never ends)
PORT(fire, 80131f68) void work_lifts_of_fire(void) {            // a process: a0 their groups
    enum { MOVES = 0xa7 };
    ptr<proc> all[3] = {};
    start_groups(self->a0, 0x28, all);
    if (S32(0x800d7d24)) {                                      // in the arena one goes down once, with the fighters
        lifts[0] = GOES;
        self->a1 = self->a2 = 256;
        self->a3 = 12;
        self->a0 = all[0].at;
        self->a4 = guest_of(&lifts[0]);
        spawn(0x29, go_down_and_up);
        sleep(300);
        hero_waits = 0;
        may_begin = 1;
        sleep(1500);
        leave();
    }
    auto wait_for = [](s32 which) { while (lifts[which]) sleep(2); stop_sound(MOVES); };
    for (;; sleep(2)) {
        if (lifts[0] == GO) {
            show_lift(all[0], true, 0x2a, 0, 0);
            move_lift(all[0], 0, 0, 640, 5, 0, 0x2b, AT(go_down_and_up));
            wait_for(0);
        }
        if (lifts[1] == GO) {
            show_lift(all[1], false, 0x2c, 0, 0);
            move_lift(all[1], 1, 0, 800, 4, 0, 0x2d, AT(go_down_and_up));
            wait_for(1);
        }
        if (lifts[2] == GO) {                                   // both, but he is shown the third
            move_lift(all[1], 1, 0, 800, 3, 0, 0x2e, AT(go_down_and_up));
            show_lift(all[2], true, 0x2f, 0x6000, 0xa000);
            move_lift(all[2], 2, -400, 0, 1, 1, 0x30, AT(go_up_and_down));
            wait_for(2);
        }
    }
}
NOT_TRIED(fire, 801357d0, it looks for a while)
PORT(fire, 801357d0) void look_there(void) {                    // a process: a0 how long, a1 and a2 where, a3 from farther away
    enum { FARTHER = 750 };
    s32 level_ = eye.f34, pace = eye.pace, left = eye.left, right = eye.right, distance = eye_distance, sky = S32(0x800d7a9c), limited = eye.limited;
    for (s32 n = self->a0; n >= 0; n--) {
        if (self->a3) eye_distance = FARTHER;
        eye.limited = eye.f34 = 1;
        eye.left = eye.right = self->a1;
        S32(0x800d7a9c) = 0;
        hero_waits = 1;
        eye.pace = 0x400;
        eye.top = eye.bottom = self->a2;
        sleep(2);
    }
    S32(0x800d7a9c) = sky;
    eye.limited = limited;
    eye.f34 = level_;
    eye.pace = pace;
    eye.left = left;
    eye.right = right;
    hero_waits = 0;
    eye_distance = distance;
    leave();
}
NOT_TRIED(fire, 801324d8, it waits for the locks)
PORT(fire, 801324d8) void work_door_of_fire(void) {
    enum { UP = -640 };
    ptr<proc> all[1] = {};
    start_groups(self->a0, 0x32, all);
    while (door != GO) sleep(2);
    play_sound(0x3c, 0, 0x40);
    door = GOES;
    self->a3 = 6;
    self->a0 = all[0].at;
    self->a1 = self->a2 = UP;
    self->a4 = guest_of(&door);
    spawn(0x34, go_up_and_down);
    leave();
}
// Levers, processes: a0 its number. The second and the third move the same lift.
static void pull_lever(s32 lift) {
    auto busy_one = [lift] { return lift ? lifts[1] > 0 || lifts[2] > 0 : lifts[0] > 0; };
    if (lift && busy_one()) leave();
    lifts[lift] = GO;
    levers_pulled |= 1 << self->a0;
    play_on(4);
    while (busy_one()) sleep(2);
    play_on(4);
    levers_pulled &= ~(1 << self->a0);
    leave();
}
NOT_TRIED(fire, 80133050, it waits for the lift)
PORT(fire, 80133050) void pull_first_lever(void) { pull_lever(0); }
NOT_TRIED(fire, 80133110, it waits for the lift)
PORT(fire, 80133110) void pull_second_lever(void) { pull_lever(1); }
NOT_TRIED(fire, 80133200, it waits for the lift)
PORT(fire, 80133200) void pull_third_lever(void) { pull_lever(2); }

// ---- what happens where ----------------------------------------------------------------------------------------------------------------------------------
static void be_in_heat(void) {                                  // it takes his health, a point at a time
    GLOBAL(u16, turns, 0x8013610c);
    in_heat = 1;
    turns++;
    if (!(turns & 3) && dice(128) >= 70) {
        self->me = nullptr;
        s32 how = dice(21) & 3 ? 48 : 0;
        play_sound(0x145, 0, 0x40);
        s32 x = hero_obj->x + (give_or_take(32) << 8);
        s32 y = hero_obj->y - (dice(16) << 8);
        show_burst(3, SPARKS, x, y, hero_obj->depth - 1, how);
    }
    if (turns & 7 || !hero->health || hero->state & 0x4000 || --hero->health) return;
    send(hero, AT(hero_control));
    sleep(1000);
}
NOT_NEEDED(fire, 801329b8, it does nothing)
NOT_NEEDED(fire, 80133048, the end of cameras_of_fire)
NOT_TRIED(fire, 801329c0, a place can end the stage)
TRY_WITH(something_happens_in_fire, 0, guest_of(&places[any(place_count)]))
PORT(fire, 801329c0) void something_happens_in_fire(spot *s) {
    switch (number_of(*s)) {
    case 0: S32(0x800d7a9c) = 1; break;
    case 1: at_lock = 7; if (opened == 7) { door = GO; s->there = 0; } break;
    case 2:
        self->a0 = 0;
        stage = 5;
        keeps_health = 1;
        S16(0x800d81d0) = hero->health;
        next_stage();
        send(hero, AT(hero_control));
        s->there = 0;
        break;
    case 3: for (s32 n = 0; n < 3; n++) jet_places[n] = s->more[n + 1]; jets_play = s->more[0]; break;
    case 4: be_in_heat(); break;
    case 5: hot_wall = 1; break;
    case 6: S32(0x800d7a9c) = -1; break;
    }
}
static void rule_of_fire(const spot &s) {
    enum { FROM_FLOOR = 16, UNDER_FLOOR = 18 };
    s32 n = number_of(s);
    const platform &f = floors[s.more[0]];
    if (n == FROM_FLOOR) {
        if (hero->on_rope) return;
        eye.f34 = 1;
        eye.top = eye.bottom = ((f.y - s.more[1]) << 8) - (S32(0x800d7a8c) << 8);
        eye.least_angle = s.more[6];
        eye.most_angle = s.more[7];
    } else if (n == UNDER_FLOOR) {
        s32 x = hero_obj->x >> 8;
        if (hero_obj->y >> 8 == f.y && x >= f.x + f.points[0].x && f.x + f.points[1].x >= x) { eye.pace = 0; eye.top = s.more[1]; }
    } else if (n < UNDER_FLOOR) camera_does(s);
}
TRY_WITH(cameras_of_fire, 0, guest_of(&places[any(place_count)]))
PORT(fire, 80132c80) void cameras_of_fire(const spot *s) { rule_of_fire(*s); }
static bool is_as_deep(const spot &s, const obj *o) {           // this level turns, so places have a depth: as much as they are high or wide
    enum { ROUND = 0x50 };
    s32 half = (s.kind & 0xfff) == ROUND ? (s.w >= s.h ? s.w : s.h) >> 1 : (s.h >= s.w ? s.w : s.h) >> 1;
    return half >= absolute((o->z >> 8) - s.z);
}
NOT_TRIED(fire, 80132608, it never ends)
PORT(fire, 80132608) void watch_fire(void) {
    enum { FALLEN = 0x40000, FALLS = 5 };
    for (;;) {
        sleep(2);
        if (hero_obj && most_view_y + FALLEN < hero_obj->y) film_and_on(FALLS);
        s32 was_limited = eye.limited, was_level = eye.f34;
        at_lock = 0;
        in_heat = 0;
        hot_wall = 0;
        jets_play = 0;
        eye.limited = eye.f34 = 0;
        S32(0x800d7aa4) = S32(0x800d7ab4) = S32(0x800d7a9c) = 0;
        eye.left = least_view_x;
        eye.right = most_view_x;
        eye.top = least_view_y;
        eye.bottom = most_view_y;
        for (s32 n = 0; n < place_count; n++) {
            spot &s = places[n];
            if (!s.there || !s.kind || !hero || !is_as_deep(s, hero->me) || !is_in(s, hero->me)) continue;
            u32 what = s.kind & WHAT_CAMERA_DOES;
            if (what == WHAT_HAPPENS) something_happens_in_fire(&s);
            else if (what == WHAT_CAMERA_DOES) cameras_of_fire(&s);
        }
        if (was_limited != eye.limited && eye.pace == 0x400 && eye.limited == 1) eye.pace = 0;
        if (was_level != eye.f34 && eye.f34 == 1 && eye.pace > 0x300) eye.pace = 0;
        if (!in_heat && S16(0x80136114)) S16(0x80136114) = 0;
    }
}
