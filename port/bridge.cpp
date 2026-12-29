// The Bridge: three big guards (big_guards.cpp) and a machine, each between two barriers; spikes, crushers and a lift.
#include "dust.h"
#include "giants.h"

TRY_AS(1, 1)

TABLE(s16, barriers, 0x80136a4c, 8);                            // two around each of them: see work_barriers
enum barrier_state { UP, FLICKERS, DOWN };
GLOBAL(u8, beaten, 0x80136a68);                                 // a bit each
GLOBAL(u8, which_guard, 0x80136a6c);
GLOBAL(s16, lift_is_called, 0x80136a60);
GLOBAL(u16, crushers_near, 0x80136a6a);                         // a bit each
GLOBAL(s32, guard_fights, 0x800d7674);
enum : u32 { SMALL_ONES = 0x800d7ec4, SMALL_ONES_TOO = 0x800d7ed8 };        // files of the enemies between them
enum { KEEPER = 0x18, WAITS_FOR_THEM = 0x50 };

// ---- how it begins --------------------------------------------------------------------------------------------------------
NOT_TRIED(bridge, 80131078, it waits for two seconds)
PORT(bridge, 80131078) void begin_its_song(void) {
    enum { WIND_BLOWS = 0x238 };
    on_stack<request> how;
    sleep(120);
    how->which = 0x100;
    how->echo = 1;
    play_tune(WIND_BLOWS, 1, (request *)how);
    leave();
}
NOT_TRIED(bridge, 80131790, it reads the disc)
PORT(bridge, 80131790) void bring_small_ones(void) {
    sleep(6);
    sleep(30);
    spawn(PLACER, place_foes);
    spawn(0x6f, remove_far_ones);
    load_file_for(SMALL_ONES, 0x97);
    load_file_for(SMALL_ONES_TOO, 0x9a);
    leave();
}
static void start_barriers(s32 n) {                             // around number n
    self->a0 = guest_of(&barriers[2 * n]);
    self->a1 = 0x80136960 + 8 * n;
    self->a2 = 0x80136964 + 8 * n;
    self->a3 = n;
    spawn(ANYBODY, work_barriers);
}
NOT_NEEDED(bridge, 80131144, a part of begin_on_bridge)
NOT_NEEDED(bridge, 80131190, a part of begin_on_bridge)
NOT_NEEDED(bridge, 801313d8, a part of begin_on_bridge)
NOT_NEEDED(bridge, 801316a4, a part of begin_on_bridge)
NOT_NEEDED(bridge, 801316e8, a part of begin_on_bridge)
NOT_TRIED(bridge, 801310c0, it needs a level that begins. port.py compare goes through it)
PORT(bridge, 801310c0) void begin_on_bridge(void) {
    enum : u32 { FOES = 0x80010d58, FINDS = 0x80136780, SMOKE_CLOUD = 0x80136700 };
    enum { DISTANCE = 645, NEAR_EDGE = (s32)0x80100000, FAR_EDGE = 0x7ff00000, SMOKE_COLOURS = 0x42b0 };
    S32(0x800d7670) = 0;
    opened = 0;
    lightning.life = 0;
    U32(SMALL_ONES_TOO) = U32(SMALL_ONES) = 0;
    static const s16 at_first[8] = {DOWN, UP, DOWN, UP, UP, UP, UP, DOWN};
    memcpy(&barriers, at_first, sizeof at_first);
    if (stage != 5 && stage != 6) change_guns();
    S32(0x800d7abc) = eye_distance = DISTANCE;
    eye.calm_x = 64;
    least_view_x = least_view_y = NEAR_EDGE;
    most_view_x = most_view_y = FAR_EDGE;
    enemies_from(FOES);
    nothing_placed();
    if (!loaded) { opened = 0; beaten = 0; stage++; }
    loaded++;
    static const u8 calls[4] = {18, 20, 31, 33};                // the places that wake them
    for (s32 n = 0; n < 4; n++) {
        if (!(beaten >> n & 1)) continue;
        places[calls[n]].there = 0;
        if (n == 3) { U8(0x800d7eee) = 0; take_out(at_address<obj>(U32(0x800d81f4)), &scene); }
        barriers[2 * n + 1] = DOWN;
    }
    S32(0x800d7a9c) = 0;
    S32(0x800d82e8) = 0;
    giant_obj->x = 0x154a79;
    giant_obj->y = -0x500;
    load_file_for(OWN, 0x2a);
    everything_there();
    hang_ropes();
    spawn(ANYBODY, begin_its_song);
    spawn(ANYBODY, watch_bridge);
    spawn(ANYBODY, work_spikes);
    spawn(ANYBODY, work_crushers);
    spawn(ANYBODY, move_bridges_pieces);
    self->a0 = 10;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
    for (s32 n = 0; n < 4; n++) start_barriers(n);
    cloud *smoke = table<cloud>(SMOKE_CLOUD);
    U32(SMOKE_CLOUD + 12) = share_palette(U32(OWN) + SMOKE_COLOURS, 256, 0);
    smoke->pictures.at = 0x801366d8;
    self->a0 = SMOKE_CLOUD;
    spawn(0x16, run_cloud);
    spawn(ANYBODY, work_lift);
    spawn(WAITS_FOR_THEM, bring_small_ones);
    spawn(0x4d, zoom);
}

// ---- what happens where ------------------------------------------------------------------------------------------------------------
static void set_bands(const spot &s, s16 one, s16 two, s16 three) {
    const s16 bands[] = {one, two, three};
    for (s32 n = 0; n < 6; n++) meshes[s.more[n]].band = bands[n % 3];
}
static void put_guard_at(s32 x, s32 y) { giant_obj->x = x; giant_obj->y = y; }
static void wake(spot &s, s32 number, s16 now_, s32 chr, s32 x, s32 y) {
    stage = now_;
    which_guard = number;
    put_guard_at(x, y);
    if (number < 3) barriers[2 * number - 2] = UP; else walls[5].h += 320;
    self->a0 = chr;
    spawn(ANYBODY, wake_guard_of_bridge);
    s.there = 0;
}
PORT(bridge, 80131ad8) void nothing_happens(void) {}
NOT_TRIED(bridge, 80131ae0, a place can end the level or start a fight)
TRY_WITH(something_happens, 0, guest_of(&places[any(place_count)]))
PORT(bridge, 80131ae0) void something_happens(spot *s) {
    enum { FIRST_X = 0x154a79, SECOND_X = 0x2e18c6, THIRD_X = 0x40cb36, FIRST_Y = -0x500, SECOND_Y = 0x400, THIRD_Y = 0x3b900 };
    enum { FIRE_THROWER = 32, LIGHTNING };
    auto over = [](s32 n) { return !guard_fights && beaten >> n & 1; };
    switch (number_of(*s)) {
    case 0: S32(0x800d7a9c) = 1; break;
    case 1: set_bands(*s, 4, 18, 19); break;
    case 2: set_bands(*s, 21, 22, 23); break;
    case 3: wake(*s, 1, 3, LIGHTNING, FIRST_X, FIRST_Y); break;
    case 4:
        if (!over(0)) break;
        barriers[0] = barriers[1] = DOWN;
        s->there = 0;
        change_guns();
        put_guard_at(SECOND_X, SECOND_Y);
        break;
    case 5: wake(*s, 2, 5, FIRE_THROWER, SECOND_X, SECOND_Y); break;
    case 6:
        if (!over(1)) break;
        change_guns();
        put_guard_at(THIRD_X, THIRD_Y);
        barriers[2] = barriers[3] = DOWN;
        s->there = 0;
        break;
    case 7: if (over(2)) { walls[5].h -= 320; barriers[5] = DOWN; s->there = 0; } break;
    case 8: lift_is_called = 1; s->there = 0; break;
    case 9:
        at_lock = 7;
        if ((opened & 7) != 7) break;
        spawn(ANYBODY, open_big_door);
        s->there = 0;
        spawn(ANYBODY, lower_step);
        break;
    case 10: wake(*s, 3, 7, LIGHTNING, THIRD_X, THIRD_Y); break;
    case 11: next_level(); break;
    case 12: stage = 9; barriers[7] = UP; spawn(ANYBODY, wake_machine); s->there = 0; break;
    case 13: if (beaten & 8) { barriers[7] = DOWN; s->there = 0; } break;
    }
}
TRY_WITH(cameras_of_bridge, 0, guest_of(&places[any(place_count)]))
PORT(bridge, 80131f7c) void cameras_of_bridge(const spot *s) { camera_does(*s); }
NOT_TRIED(bridge, 80131828, it never ends)
PORT(bridge, 80131828) void watch_bridge(void) {
    enum { ABYSS = 0xbb800, FALLEN = 0x10000, FALLS = 1 };
    most_view_y = ABYSS;
    for (;;) {
        sleep(2);
        if (hero_obj && most_view_y + FALLEN < hero_obj->y) { U16(0x800d7840) = 0; film_and_on(FALLS); }
        s32 was_limited = eye.limited, was_level = eye.f34;
        at_lock = 0;
        eye.limited = 0;
        eye.f34 = 0;
        S32(0x800d7aa4) = 0;
        S32(0x800d7ab4) = 0;
        eye.left = least_view_x;
        eye.right = most_view_x;
        eye.top = least_view_y;
        eye.bottom = most_view_y;
        for (s32 n = 0; n < place_count; n++) {
            spot &s = places[n];
            if (!s.there || !s.kind || !hero || !is_in(s, hero->me)) continue;
            u32 what = s.kind & WHAT_CAMERA_DOES;
            if (what == 0) nothing_happens();
            else if (what == WHAT_HAPPENS) something_happens(&s);
            else if (what == WHAT_CAMERA_DOES) cameras_of_bridge(&s);
        }
        if (was_limited != eye.limited && eye.pace == 0x400 && eye.limited == 1) eye.pace = 0;
        if (was_level != eye.f34 && eye.f34 == 1 && eye.pace > 0x300) eye.pace = 0;
    }
}
PORT(bridge, 801334ac) void find_key_on_bridge(s32 how, s32 which) {
    if (how) return;
    take_thing(which + 29);
    play_sound(0x3b, 0, 0x40);
}

// ---- spikes and crushers -------------------------------------------------------------------------------------------------------------------
struct box { s32 left, right, top, bottom; };                   // whole dots
static box box_around(const spot &s, s32 more) { return {s.x - (s.w >> 1) - more, s.x + (s.w >> 1) + more, s.y - s.h, s.y}; }
static box box_of_body(obj *o) {
    enum { HALF = 0x1800 };
    return {(o->x - HALF) >> 8, (o->x + HALF) >> 8, (top_edge(o) - (o->height << 9)) >> 8, (bottom_edge(o) - (o->height << 9)) >> 8};
}
static bool meet(const box &a, const box &b) { return a.right >= b.left && b.right >= a.left && a.bottom >= b.top && b.bottom >= a.top; }
static void hurt_there(proc *p, u16 *hurt, addr reaction, const box &b, u32 blood_of) {
    p->me->flags &= ~MIRRORED;
    take_health(p, hurt);
    set_may(hero->me, NOTHING);
    make_do(reaction, p);
    self->a5 = 8;
    self->a4 = 0;
    self->a0 = b.left << 8;
    self->a1 = b.right << 8;
    self->a2 = (b.top << 8) + 0xd800;
    self->a3 = (b.bottom << 8) + 0xd800;
    spawn(ANYBODY, shed_blood)->me.at = blood_of;
    sleep(60);
}
NOT_TRIED(bridge, 801322a8, it never ends)
PORT(bridge, 801322a8) void work_spikes(void) {
    TABLE(s16, where, 0x801369b0, 10);
    u16 hurt = 12;
    for (;; sleep(2)) for (s16 n : where) {
        box b = box_around(places[n], 24);
        if (meet(box_of_body(hero_obj), b) && hero->health) hurt_there(hero, &hurt, AT(be_blown_back), b, hero.at);       // the wrong one: he does not bleed
        for (s32 i = 0; i < 2; i++) {
            proc *p = find_process(2 + i, 0xffff);
            if (p && meet(box_of_body(p->me), b) && p->health) hurt_there(p, &hurt, AT(take_roundhouse), b, p->me.at);
        }
    }
}
TABLE(s16, crushers, 0x801369cc, 3);                            // pieces, and where they come down
TABLE(s16, under_crushers, 0x801369c4, 3);
NOT_TRIED(bridge, 801328b4, it never ends)
PORT(bridge, 801328b4) void work_crushers(void) {
    enum { DOWN_FROM = 35, DOWN_TO = 38, NEAR = 200 };
    u16 hurt = 48;
    for (;; sleep(2)) {
        crushers_near = 0;
        const box his = box_of_body(hero_obj);                  // for all three, even when the first has thrown him back
        for (s32 n = 0; n < 3; n++) {
            const spot &s = places[under_crushers[n]];
            if (absolute((hero_obj->x >> 8) - s.x) < NEAR) crushers_near |= 1 << n;
            s32 at_ = meshes[crushers[n]].f44;
            if (at_ < DOWN_FROM || at_ >= DOWN_TO) continue;
            box b = box_around(s, 0);
            if (meet(his, b) && hero->health) hurt_there(hero, &hurt, AT(be_blown_back), b, hero_obj.at);
        }
    }
}
static void at_home(s32 piece) {
    mesh &m = meshes[piece];
    m.f44 = 1;
    memcpy(m.f0c, m.place.t, sizeof m.f0c);
}
NOT_TRIED(bridge, 80132d5c, it never ends)
PORT(bridge, 80132d5c) void move_bridges_pieces(void) {         // lists of pieces: the first of each has a way, the others go like it
    enum { ONE = 144, OTHER, HEARD = 512 };
    const s16 *ones = table<s16>(0x80136980), *others = table<s16>(0x80136998);
    const s16 *in_crusher[3] = {table<s16>(0x801369d4), table<s16>(0x801369e8), table<s16>(0x801369fc)};
    for (const s16 *n = ones; *n != -1; n++) at_home(*n);
    for (const s16 *n = others; *n != -1; n++) at_home(*n);
    for (s32 n = 0; in_crusher[0][n] != -1; n++) for (const s16 *list : in_crusher) at_home(list[n]);
    for (;; sleep(2)) {
        move_piece(ONE);
        move_piece(OTHER);
        for (const s16 *n = ones + 1; *n != -1; n++) {
            const mesh &m = meshes[*n];
            if (m.f44 == 1 && absolute((hero_obj->x >> 8) - m.place.t[0]) < HEARD) play_sound(0x222, 0, side_of_place(m.place.t[0]));
            move_piece_like(*n, ONE);
        }
        for (const s16 *n = others + 1; *n != -1; n++) move_piece_like(*n, OTHER);
        for (s32 n = 0; in_crusher[0][n] != -1; n++) {
            auto is_near = [](s32 i) { return crushers_near >> i & 1; };
            for (s32 i = 0; i < 3; i++) {
                const mesh &m = meshes[in_crusher[i][n]];
                if (is_near(i) && m.f44 == 1) play_sound(0x206, 0, side_of_place(m.place.t[0]));
            }
            if (meshes[in_crusher[0][n]].f44 >= 2 || is_near(0)) move_piece(in_crusher[0][n]);
            for (s32 i = 1; i < 3; i++) if (meshes[in_crusher[i][n]].f44 >= 2 || is_near(i)) move_piece_like(in_crusher[i][n], in_crusher[0][n]);
        }
    }
}

// ---- barriers of lightning ---------------------------------------------------------------------------------------------------------------------
enum { FLICKER = 0x4f, OUT_OF_SIGHT = 10000 };
NOT_TRIED(bridge, 801334e0, it never ends)
PORT(bridge, 801334e0) void work_barriers(void) {               // two: a0 how they are to be, a1 their pieces, a2 their walls, a3 a sound of their own
    enum { FAR = 400000, SAME_HEIGHT = 300, BESIDE = 0x6400, HUM = 0x30 };
    u16 hurt = 1;
    on_stack<request> hum;
    play_kept_sound(0x116, self->a3 + HUM, 0, hum);
    hum->loud = hum->side = 0;
    change_tune(self->a3 + HUM, (request *)hum);
    const s16 *want = at_address<s16>(self->a0), *pieces = at_address<s16>(self->a1), *its_walls = at_address<s16>(self->a2);
    s16 is[2] = {want[0], want[1]};
    s32 nearest = 0, touched = 0, home = meshes[pieces[0]].place.t[1];
    for (s32 n = 0; n < 2; n++) if (want[n] == DOWN) meshes[pieces[n]].place.t[1] += OUT_OF_SIGHT;
    for (;; sleep(2)) {
        s32 least = FAR;
        for (s32 n = 0; n < 2; n++) {
            s32 *at_ = meshes[pieces[n]].place.t, away = absolute(at_[0] - (hero_obj->x >> 8));
            if (away < least) { least = away; nearest = n; }
            if (want[n] != is[n]) {
                if (want[n] == UP) { is[n] = UP; at_[1] -= OUT_OF_SIGHT; }
                else if (want[n] == DOWN) {
                    if (is[n] != FLICKERS) {
                        is[n] = FLICKERS;
                        self->a0 = n;
                        self->a1 = guest_of(pieces);
                        self->a2 = guest_of(its_walls);
                        spawn(FLICKER, flicker);
                    } else if (!find_process(FLICKER, 0xffff)) { is[n] = want[n]; at_[1] += OUT_OF_SIGHT; }
                }
            }
            if (is[n] == UP) wall_there[its_walls[n]] = 1;
            else if (is[n] == DOWN) wall_there[its_walls[n]] = 0;
        }
        if (is[nearest] == DOWN) hum->loud = hum->side = 0;
        else {
            const s32 *at_ = meshes[pieces[nearest]].place.t;
            s32 quiet = least >> 2 >= 128 ? 127 : least >> 2;
            hum->loud = absolute(at_[1] - (hero_obj->y >> 8)) > SAME_HEIGHT ? 0 : 127 - quiet;
            hum->side = side_of_place(at_[0]);
        }
        change_tune(self->a3 + HUM, (request *)hum);
        for (s32 n = 0; n < 2; n++) {
            const s32 *at_ = meshes[pieces[n]].place.t;
            const wall &w = walls[its_walls[n]];
            bool touches = at_[1] == home && wall_there[its_walls[n]] && (w.y - w.h) << 8 < hero_obj->y && right_edge(hero_obj) >= at_[0] << 8 &&
                           at_[0] << 8 >= left_edge(hero_obj) && hero->action != DEAD && hero->action != LIES;
            if (!touches) { if (touched == n + 1) touched = 0; continue; }
            if (touched) continue;
            touched = n + 1;
            play_sound(0x117, 0, side_of_place(at_[0]));
            take_health(hero, &hurt);
            s32 from = at_[0] << 8;
            if (guard_fights || U8(0x800d7eee)) from += n == 0 ? -BESIDE : BESIDE;               // back to the fight
            hero->a8 = from;
            hero->func = AT(be_cut_by_spikes);
            make_do(hero->func, hero);
        }
    }
}
NOT_TRIED(bridge, 80133b7c, it needs one of the barriers)
PORT(bridge, 80133b7c) void flicker(void) {                     // and out: a0 which of the two, a1 the pieces, a2 the walls
    static const u8 times[][2] = {{5, 10}, {10, 20}, {10, 120}, {5, 10}, {10, 20}, {120, 0}};    // out, and on again
    const s16 *pieces = at_address<s16>(self->a1), *its_walls = at_address<s16>(self->a2);
    auto show = [&](bool on) { meshes[pieces[self->a0]].place.t[1] += on ? -1000 : 1000; wall_there[its_walls[self->a0]] = on; };
    for (const u8 (&t)[2] : times) {
        show(false);
        sleep(t[0]);
        show(true);
        if (t[1]) sleep(t[1]);
    }
    leave();
}

// ---- the lift and two doors --------------------------------------------------------------------------------------------------------------------------
enum { LIFT = 31, LIFT_PIECE = 567, LIFT_PIECE_TOO = 732, LIFT_RUNS = 0x225 };
static bool stands_on_lift(void) {
    const platform &f = floors[LIFT];
    s32 x = hero_obj->x >> 8;
    return hero_obj->y >> 8 == f.y && x >= f.x + f.points[0].x && f.x + f.points[1].x >= x;
}
static void run_lift(s32 by, s32 view, request *r) {
    enum { DOTS = 192, CHANNEL = 0x13 };
    platform &f = floors[LIFT];
    for (s32 n = 0; n < DOTS; n++) {
        s32 quiet = absolute(meshes[LIFT_PIECE].place.t[0] - (hero_obj->x >> 8)) >> 2;
        r->loud = 127 - (quiet >= 128 ? 127 : quiet);
        r->side = side_of_place(meshes[LIFT_PIECE].place.t[0]);
        change_tune(CHANNEL, r);
        meshes[LIFT_PIECE_TOO].place.t[1] += by;
        meshes[LIFT_PIECE].place.t[1] += by;
        f.y += by;
        if (stands_on_lift()) { eye.bottom = (hero_obj->y >> 8 << 8) - view; eye.top = (f.y << 8) - view; }
        f.slack = by;
        f.kind |= 0x77;
        sleep(2);
    }
}
NOT_TRIED(bridge, 801340ec, it never ends)
PORT(bridge, 801340ec) void work_lift(void) {
    on_stack<request> how;
    s32 by = -4;
    lift_is_called = 0;
    for (;;) {
        if (!lift_is_called) { sleep(8); continue; }
        if (!stands_on_lift()) { sleep(2); continue; }
        sleep(12);
        play_kept_sound(LIFT_RUNS, 0x13, 0, how);
        run_lift(by, 0x20000, how);
        sleep(240);
        run_lift(-by, 0x14000, how);
        lift_is_called = 0;
        floors[LIFT].slack = 0;
        places[23].there = 1;
        stop_sound(LIFT_RUNS);
    }
}
NOT_TRIED(bridge, 80134518, it goes through a motion)
PORT(bridge, 80134518) void open_big_door(void) {
    enum { DOOR = 560 };
    play_sound(0x207, 0, 0x40);
    for (s32 n = 0; n < meshes[DOOR].frame_count; n++) { move_piece(DOOR); walls[7].x += 8; sleep(2); }
    walls[7].x += 160;
    leave();
}
PORT(bridge, 80136650) void lower_step(void) {
    enum { BY = 174 };
    meshes[686].place.t[1] += BY;
    meshes[687].place.t[1] += BY;
    floors[46].y += BY;
    walls[54].y += BY;
    leave();
}
