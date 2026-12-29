// The Fortress: lifts, three rooms with a guardian each, and the hall of Quan Chi and Shinnok. What becomes of Shinnok is
// in shinnok_giant.cpp.
#include "dust.h"
#include "giants.h"
#include "specials.h"

TRY_AS(1, 1)

enum : u32 { FINDS = 0x8013594c, SPARKS = 0x800bdb90, SCENE_FILE = 0x800d7fb0, KNIVES = 0x800d7d20, SMALL_GUARDS = 0x800d7de8, HER_FILE = 0x800d81c8 };
enum { STANDS = 0x303, FIRST_ROOM_STAGE = 2, HALL = 23, NO_LIMIT_LEFT = (s32)0x80010000, NO_LIMIT_RIGHT = 0x7fff0000 };
TABLE(cloud, mists, 0x80135c18, 2);                             // over the two gates of the hall
GLOBAL(s16, gate_wanted, 0x80135d8c);                           // whoever else comes through: 1
GLOBAL(s32, gate_x, 0x80135d90);                                // and where
GLOBAL(s16, gates_closed, 0x80135d94);                          // for ever
GLOBAL(s16, comes_from_below, 0x80135d96);
GLOBAL(u8, amulet_is_gone, 0x800d7678);

// ---- how the levels begin ------------------------------------------------------------------------------------------------------
TRY_WHEN(begin_grain_in_fortress, has_code_of("fortress"))
PORT(fortress, 80130ff8) void begin_grain_in_fortress(grain *g, const cloud *c) {
    g->speed_x = g->speed_z = g->pull_x = g->pull_y = g->pull_z = 0;
    g->speed_y = -dice(c->speed_y);
    g->x += give_or_take(480);
    g->z += give_or_take(480);
}
PORT(fortress, 80133380) void forget_finds_in_fortress(void) {
    find *finds = table<find>(FINDS);
    for (s32 n = 0; n < 9; n++) finds[n].taken = 0;
    opened = 0;
    taken_down = 0;
    comes_from_below = 1;
    for (s32 n = 0; n < 3; n++) finds[n].what |= 0x8000;        // the guardians have these
}
struct lift { s16 floor, wall, piece, upper, lower; };
TABLE(lift, all_lifts, 0x80135afc, 12);
struct room {
    s16 x, y;                                                   // its entrance
    s16 door, other_door, moves_like, other_moves_like;         // pieces
    s16 wall, file;
    u32 where;                                                  // the variable for that
    s16 waves, unused;
};
TABLE(room, rooms, 0x80135bd0, 3);
TABLE(s16, door_pieces, 0x80135bc4, 6);
static_assert(sizeof(room) == 24 && sizeof(lift) == 10, "fortress");
static void shut_doors(const room &r) { move_piece_back_like(r.door, r.moves_like); move_piece_back_like(r.other_door, r.other_moves_like); }
static void open_doors(const room &r) { move_piece_like(r.door, r.moves_like); move_piece_like(r.other_door, r.other_moves_like); }
NOT_TRIED(fortress, 801333fc, it needs a level that begins. port.py compare goes through it)
PORT(fortress, 801333fc) void begin_in_fortress(void) {
    enum : u32 { BLADES = 0x80135b74, OTHER_BLADES = 0x80135b9c };
    enum { WAY = 1325, LONGER_WAY = 1350, LONG_ONES = 9 };
    S32(0x800d7a9c) = 1;
    everything_there();
    opened_doors = 8;
    last_foe = nullptr;
    amulet_is_gone = 0;
    for (s32 n = 0; n < 12; n++) {                              // all lifts are down
        lift &l = all_lifts[n];
        s32 way = n < LONG_ONES ? WAY : LONGER_WAY;
        l.upper = floors[l.floor].y - 20;
        l.lower = floors[l.floor].y += way;
        wall &w = walls[l.wall];
        w.y += 19 + way;
        w.h -= 8;
        w.w += 30;
        meshes[l.piece].place.t[1] += way;
    }
    for (s32 n : door_pieces) { mesh &m = meshes[n]; m.f44 = 0; memcpy(m.f0c, m.place.t, sizeof m.f0c); }
    for (const room &r : rooms) shut_doors(r);
    for (s32 n : each(53, 52, 51)) wall_there[n] = 0;
    spawn(ANYBODY, work_lifts_of_fortress);
    self->a8 = BLADES;
    self->a9 = OTHER_BLADES;
    spawn(ANYBODY, swing_blades);
    spawn(ANYBODY, watch_fortress);
    spawn(ANYBODY, work_rooms);
    spawn(ANYBODY, work_keys);
    self->a0 = 9;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
    S32(0x800d7a9c) = 1;
}
NOT_TRIED(fortress, 80133274, it needs a level that begins. port.py compare goes through it)
PORT(fortress, 80133274) void begin_in_hall(void) {             // stages 8 and 9
    enum { AMULET = 35 };
    S32(0x800d7a9c) = 1;
    everything_there();
    last_foe = nullptr;
    amulet_taken = 0;
    amulet_is_gone = 0;
    spawn(ANYBODY, wait_for_end_of_sorcerer);
    if (comes_from_below) spawn(ANYBODY, watch_sorcerer);
    if (stage == 9) { drop_thing(AMULET); spawn(ANYBODY, work_gates_of_hall); }
    spawn(ANYBODY, watch_fortress);
}

// ---- what happens where ----------------------------------------------------------------------------------------------------------------
static void sky_or_not(void) { enum { ROOF = -0x139400 }; S32(0x800d7a9c) = hero_obj->y < ROOF ? 0 : 1; }
NOT_TRIED(fortress, 80134f14, it never ends)
PORT(fortress, 80134f14) void watch_fortress(void) { watch_places_with(0x80135d64, sky_or_not); }
TRY_WHEN(fall_in_fortress, has_code_of("fortress"))
LIMITS(fortress, 801351d4, 0: -2..28)
PORT(fortress, 801351d4) void fall_in_fortress(s32 n) { falls_sooner(n, *at_address<u16>(0x80135d84), *at_address<s16>(0x80135d86)); }
TRY_WHEN(make_room_for_head_in_hall, has_code_of("fortress"))
PORT(fortress, 80134274) void make_room_for_head_in_hall(void) {                // a wall stands where a guardian does, for the way it rolls
    s32 x = self->me->x >> 8;
    walls[HALL].w = 128;
    walls[HALL].h = 64;
    walls[HALL].x = self->me->flags & MIRRORED ? x - 58 : x + 58;
    walls[HALL].y = self->me->y >> 8;
}
PORT(fortress, 801342ec) void no_wall_in_hall(void) { wall_there[HALL] = 0; }

// The keys of the three guardians. The first two show another way, the last leads to the hall, if he has learned enough.
NOT_TRIED(fortress, 801337f8, it never ends)
PORT(fortress, 801337f8) void work_keys(void) {
    enum { FIRST = 1, SECOND = 2, THIRD = 4, ENOUGH = 0x13ec, SPARKS_Y = -0x160400 };
    s32 seen = opened >> 3 & 7, at_first = seen, bit = 2;
    for (s32 x = 0, y = 0;; sleep(4)) {
        s32 key;
        bool is_new = false;
        if (at_first) {                                         // those he had when he began
            key = at_first & 1 << bit;
            if (--bit < 0) at_first = 0;
        } else {
            if (seen == opened >> 3) continue;
            key = seen ^ (opened >> 3 & 7);
            is_new = true;
        }
        s32 sparks = -1;
        if (key == FIRST || key == SECOND) {
            sparks = key == FIRST ? 0 : 1;
            if (is_new) { stage = key == FIRST ? 5 : 6; spawn(ANYBODY, show_checkpoint); }
            x = key == FIRST ? 0xa8000 : 0x3c0000;
            y = SPARKS_Y;
        } else if (key == THIRD) {
            sparks = key;
            self->a0 = 0;
            loaded = 0;
            keeps_health = 1;
            stage = 8;
            S16(0x800d81d0) = hero->health;
            if (points < ENOUGH) { credits = 0; lives = 0; lose_life(); } else next_stage();
        }
        if (sparks != -1) { self->me = nullptr; show_burst(sparks, SPARKS, x, y, 0, 0); }
        seen = opened >> 3 & 7;
    }
}

// ---- lifts -------------------------------------------------------------------------------------------------------------------------------------
static void lifts_as_he_left_them(void) {
    struct row { u8 count, lifts[4]; };
    enum { STAGES = 5 };
    if (stage < FIRST_ROOM_STAGE || stage >= FIRST_ROOM_STAGE + STAGES) return;
    const row &r = table<row>(0x80135d48)[stage - FIRST_ROOM_STAGE];
    for (s32 n = 0; n < r.count; n++) {
        const lift &l = all_lifts[r.lifts[n]];
        floors[l.floor].y = l.upper;
        meshes[l.piece].place.t[1] -= l.lower - l.upper;
        walls[l.wall].h += l.lower - l.upper;
    }
}
static void ride(const lift &l, s16 by, s32 left, s32 right) {
    enum { MOVES = 20, BRAKES = 50 };
    foes_rest = 1;
    hero_waits = 1;
    set_may(hero_obj, NOTHING);
    busy = 1;
    hero->f3dc = 0;
    send(hero, AT(hero_control));
    eye.limited = 1;
    scene_has_camera = 1;
    eye.pace = 0;
    eye.left = eye.right = meshes[l.piece].place.t[0] << 8;
    play_sound(0x1ee, MOVES, 0x3f);
    platform &f = floors[l.floor];
    do {
        f.y += by;
        meshes[l.piece].place.t[1] += by;
        walls[l.wall].h -= by;
        eye.bottom = (f.y << 8) - eye_height - eye.off_y - (eye.calm_y << 7);
        s32 x = hero_obj->x >> 8, y = hero_obj->y >> 8;
        if ((left >= x || x >= right) && !hero->in_air) by = absolute(y - l.upper) < absolute(y - l.lower) ? -5 : 5;          // he got off
        sleep(2);
        if ((by == -5 && f.y == l.upper + BRAKES) || (by == 5 && f.y == l.lower - BRAKES)) { stop_channel(MOVES); play_sound(0x1ef, 0, 0x3f); }
    } while (f.y != l.upper && f.y != l.lower);
    stop_channel(MOVES);
    if (scene_has_camera) {
        eye.left = NO_LIMIT_LEFT;
        scene_has_camera = 0;
        eye.limited = 0;
        eye.right = eye.bottom = NO_LIMIT_RIGHT;
        eye.pace = 0;
    }
    hero_waits = 0;
    foes_rest = 0;
}
NOT_TRIED(fortress, 80133a54, it never ends)
PORT(fortress, 80133a54) void work_lifts_of_fortress(void) {
    enum { UP_BUTTONS = 0x22, DOWN_BUTTONS = 0x82 };
    lifts_as_he_left_them();
    for (;; sleep(2)) for (const lift &l : all_lifts) {
        const platform &f = floors[l.floor];
        s32 left = f.x + f.points[0].x, right = f.x + f.points[1].x, x = hero_obj->x >> 8;
        if (hero_obj->y >> 8 != f.y || left >= x || x >= right) continue;
        auto shares_it = [=](u16 pid) { proc *p = find_process(pid, 0xffff); return p && p->me->x >> 8 >= left && right >= p->me->x >> 8; };
        if (shares_it(2) || shares_it(3)) continue;
        s16 by = 0;
        u16 pad = *hero->buttons;
        if (hero->action == STANDS) {
            if ((pad & UP_BUTTONS) == UP_BUTTONS && f.y != l.upper) by = -5;
            if ((pad & DOWN_BUTTONS) == DOWN_BUTTONS && f.y != l.lower) by = 5;
        }
        if (by) ride(l, by, left, right);
    }
}

// ---- the three rooms -------------------------------------------------------------------------------------------------------------------------------
enum { ROOM = 1750, BEFORE_DOOR = 393 };
static bool enters(const room &r, s32 n) {                      // and nobody follows him
    s32 way = n < 2 ? 1 : -1, in = (r.x - (hero_obj->x >> 8)) * way;
    if (hero_obj->y >> 8 != r.y || in < 0 || in > ROOM || (n < 2 && hero->in_air)) return false;
    for (u16 pid = 2; pid < 4; pid++) {
        proc *p = find_process(pid, 0xffff);
        if (!p) continue;
        s32 his = (r.x - (p->me->x >> 8)) * way;
        if (his > -BEFORE_DOOR && his < ROOM) return false;
    }
    return true;
}
static void door_sound(const room &r, s32 n) { play_sound(n, 0, side_of_place(meshes[r.door].place.t[1])); }                  // from its height
static void take_away_fighters(void) { remove_fighters(); opened_doors = 0; }
static void bring_guardian(const room &r, s32 n) {              // the door shuts, and his files take the place of the small ones
    enum { SMALL_WAVES = 27 };
    hero_waits = 1;
    while (!stands_or_walks()) sleep(2);
    hero->f3dc = 0;
    send(hero, AT(hero_control));
    door_sound(r, 0x1f1);
    for (s32 i = 1; i < last_place(door_pieces[0]); i++) { shut_doors(r); sleep(2); }
    door_sound(r, 0x1f2);
    stop_all_tunes();
    U8(0x800d8292) = 1;
    take_away_fighters();
    sleep(4);
    kill_all(PLACER, 0xffff);
    spawn(ANYBODY, show_wait);
    sleep(4);
    free_from(U32(KNIVES));
    forget_waves(SMALL_WAVES);
    load_waves(r.waves, sound_mark);
    load_file_for(r.where, r.file);
    stop_channel(1);
    play_song(n != 2 ? 0x23d : 0x23e);
    show_loading = 0;
    spawn(PLACER, place_foes);
    hero_waits = 0;
}
static void bring_small_ones_back(const room &r) {
    enum { SMALL_WAVES = 27, SONG = 0x23c };
    stop_all_tunes();
    take_away_fighters();
    kill_all(PLACER, 0xffff);
    spawn(ANYBODY, show_wait);
    sleep(4);
    free_from(U32(r.where));
    forget_waves(r.waves);
    load_waves(SMALL_WAVES, sound_mark);
    load_file_for(KNIVES, 0x22);
    load_file_for(SMALL_GUARDS, 0x23);
    U8(0x800d8292) = 0;
    show_loading = 0;
    spawn(PLACER, place_foes);
    stop_channel(1);
    play_song(SONG);
    opened_doors = 8;
    hero_waits = 0;
    wall_there[r.wall] = 0;
    door_sound(r, 0x1f0);
    door_sound(r, 0x1f1);
    for (s32 i = 1; i < last_place(door_pieces[0]); i++) { open_doors(r); sleep(2); }
}
static void fight_guardian(const room &r, s32 n) {
    enum { THE_THIRD = 2, SONG = 0x23c, HER_HEAD = 0x800 };
    find &key = table<find>(FINDS)[n];
    wall_there[r.wall] = 1;
    if (stage != n + FIRST_ROOM_STAGE) bring_guardian(r, n); else open_doors(r);
    stage = n + FIRST_ROOM_STAGE;
    opened_doors = 1 << n;
    proc *p;
    while (!(p = find_process(2, 0xffff)) && !(p = find_process(3, 0xffff))) sleep(2);
    last_foe = p;
    while (find_process(p->pid, 0xffff)) {                      // the key lies where he falls
        key.x = p->me->x;
        if (!p->health) { last_foe = nullptr; key.what &= ~0x8000; }
        if (n == THE_THIRD && last_scene == THE_THIRD) break;
        sleep(2);
    }
    last_foe = nullptr;
    key.what &= ~0x8000;
    if (n == THE_THIRD) while (last_scene) sleep(2);
    else { stop_channel(1); play_song(SONG); }
    opened_doors = 0;
    taken_down |= 1 << n;
    do sleep(2); while (hero->in_air || (n < THE_THIRD ? r.x >= hero_obj->x >> 8 : hero_obj->x >> 8 >= r.x));
    if (n == THE_THIRD) {
        take_out(p->me, &scene);
        drop_palette(p->me->palette + 128);
        kill(p);
        his_head = nullptr;
    }
    hero_waits = 1;
    while (hero->action != STANDS && busy != 1) sleep(2);
    wait_till_gone(HER_HEAD);
    bring_small_ones_back(r);
}
NOT_TRIED(fortress, 801342fc, it waits for the hero)
PORT(fortress, 801342fc) void work_rooms(void) {
    enum { ALL = 7 };
    for (; taken_down != ALL; sleep(2))
        for (s32 n = 0; n < 3; n++) if (!(taken_down >> n & 1) && enters(rooms[n], n)) fight_guardian(rooms[n], n);
    leave();
}

// ---- the hall ------------------------------------------------------------------------------------------------------------------------------------------
static bool any_foe(void) { return find_process(2, 0xffff) || find_process(3, 0xffff); }
NOT_TRIED(fortress, 80131070, it waits for the end of a fight)
PORT(fortress, 80131070) void wait_for_end_of_sorcerer(void) {
    while (!any_foe()) sleep(2);
    while (any_foe()) sleep(2);
    if (stage != 8) return;
    self->a0 = 0;
    loaded = 0;
    stage = 9;
    keeps_health = 1;
    S16(0x800d81d0) = hero->health;
    next_stage();
}
NOT_TRIED(fortress, 80132dbc, it never ends)
PORT(fortress, 80132dbc) void wait_in_gate(void) { for (;;) sleep(2); }
struct gate_picture { u32 file, at; };
static void show_gate(gate_picture picture, s32 x) {
    enum { GATE_Y = -0xf358 };
    u32 own = U32(OWN);
    U32(OWN) = picture.file;
    self->me = nullptr;
    show_burst(2, picture.file + picture.at, x, GATE_Y, 0, 0);
    self->me->flags &= ~0x1000;
    U32(OWN) = own;
    sound(0x1e9);
}
static void go_through(s32 x, gate_picture picture) {           // in here, and out on the other side
    bool it_is_he = !gate_wanted;
    hero_obj->look |= 0x100;
    set_may(hero_obj, NOTHING);
    busy = 1;
    send(hero, AT(wait_in_gate));
    set_speed(hero_obj, 0);
    if (it_is_he) hero_obj->x = x;
    show_gate(picture, x);
    sleep(20);
    hero_obj->look |= HIDDEN;
    sleep(20);
    if (!gate_wanted) hero_obj->x = -x;
    show_gate(picture, -x);
    sleep(20);
    hero_obj->look &= ~HIDDEN;
    sleep(20);
    hero_obj->look &= ~0x100;
    set_may(hero_obj, MAY_STANDING);
    busy = 0;
    hero->f3dc = 0;
    send(hero, AT(hero_control));
}
NOT_TRIED(fortress, 80132de4, it waits for the hero)
PORT(fortress, 80132de4) void work_gates_of_hall(void) {
    enum { FOR_EVER = 0x7ff0ffff, OFTEN = 6, GATES_AT = 0x47e00, FROM = 0x45d01, WIDE = 0x41ff, SHUT_FOR = 240 };
    enum { IN_SCENE = 0x4ed18, IN_LEVEL = 0x15784 };
    const gate_picture picture = stage == 8 ? gate_picture{U32(SCENE_FILE), IN_SCENE} : gate_picture{U32(OWN), IN_LEVEL};
    gates_closed = 0;
    for (cloud &m : mists) {
        m.time = FOR_EVER;
        m.chance = OFTEN;
        self->a0 = guest_of(&m);
        spawn(ANYBODY, run_cloud);
    }
    while (!gates_closed) {
        sleep(2);
        s32 x = hero_obj->x;
        if (gate_wanted == 1) x = gate_x;
        else if (!stands_or_walks() && hero->action != doing::CROUCHES) continue;
        else if ((u32)(x - FROM) < WIDE) x = GATES_AT;
        else if ((u32)(x + FROM + WIDE - 1) < WIDE) x = -GATES_AT;
        else continue;
        go_through(x, picture);
        for (cloud &m : mists) m.chance = 0;
        gate_wanted = 0;
        sleep(SHUT_FOR);
        if (!gates_closed) for (cloud &m : mists) m.chance = OFTEN;
    }
    leave();
}

// ---- the end of Quan Chi: she comes back ------------------------------------------------------------------------------------------------------------------
enum { LOW = 90, IS_THROWN = 0x503, IS_DOWN = 0x507, FALLS_DOWN = 0x50b };
NOT_TRIED(fortress, 8013530c, it goes on as the sorcerer)
PORT(fortress, 8013530c) void stand_amazed(void) {
    stop(self->me);
    drop_parts();
    own_colours();
    self->me->look |= 0x100;
    if (self->action != STANDS) { set_script(0, 33); play_on(4); }
    self->action = STANDS;
    set_script(0, 0);
    play_on(6);
}
NOT_TRIED(fortress, 801353b4, it needs her file)
PORT(fortress, 801353b4) void come_and_hurl_him(void) {         // a process: f380 is his
    enum { COLOURS = 0x1a4, ABOVE_FLOOR = -0xe358, RUNS = 0x90000, REACHES = 0x6e01, MUSIC_STOPS = 0x51 };
    proc *him = at_address<proc>(self->f380);
    spawn(ANYBODY, work_gates_of_hall);
    gate_x = him->me->x < 0 ? 0x47e00 : -0x47e00;
    kill_all(MUSIC_STOPS, 0xffff);
    eye_distance = 512;
    scene_has_camera = 1;
    eye.limited = 1;
    gate_wanted = 1;
    eye.left = eye.right = gate_x;
    sleep(30);
    s32 *file = at_address<s32>(U32(HER_FILE));
    s16 palette = share_palette(U32(HER_FILE) + COLOURS, 256, 0);
    new_object(file, 0, file, 1);
    obj *o = self->me;
    self->script.at = U32(HER_FILE) + file[0];
    o->slot = reserve_slot(126, 128);
    o->x = gate_x;
    o->flags = STAYS_UPRIGHT;
    o->look = SHOWN | HAS_SHADOW;
    o->palette = palette - 128;
    o->chr = SAREENA;
    o->y = ABOVE_FLOOR;
    o->y = self->ground = floors[floor_under(48, o->x >> 8, -228)].y << 8;
    o->depth = 0;
    o->height = FEET;
    find_floor_below(o);
    insert(o, &scene);
    bool to_left = him->me->x < o->x;
    set_speed(o, to_left ? -RUNS : RUNS);
    if (to_left) o->flags |= MIRRORED;
    set_script(0, 43);
    set_rate(2);
    do { animate(); sleep(1); eye.left = eye.right = o->x; } while (absolute(o->x - him->me->x) >= REACHES);
    stop(o);
    set_script(0, 4);
    play_on(3);
    play_one_voice(0, 2, 0, my_side(), self->me->chr);
    set_script(0, 11);
    play_on(4);
    sound(0x185);
    if (him->me->x < o->x) him->me->flags &= ~MIRRORED; else him->me->flags |= MIRRORED;
    make_do(AT(be_hurled_away), him);
    shake_a_little();
    sleep(40);
    play_on(4);
    set_script(0, 0);
    play_on(8);
}
NOT_TRIED(fortress, 8013572c, it waits for the hero)
PORT(fortress, 8013572c) void hold_hero_in_hall(void) {
    hero->f3dc = 0;
    set_may(self->me, NOTHING);
    do sleep(1); while (hero->action != STANDS);
    drop_parts();
    own_colours();
    hero->f3dc = 0;
    hero_waits = 1;
    set_may(self->me, NOTHING);
    send(hero, AT(hero_control));
    leave();
}
NOT_TRIED(fortress, 801357fc, it waits for the end of a fight)
PORT(fortress, 801357fc) void watch_sorcerer(void) {
    for (;; sleep(1)) for (u16 pid = 2; pid < 6; pid++) {
        proc *p = find_process(pid, 0xffff);
        if (!p || p->me->chr != QUAN_CHI || p->health >= LOW) continue;
        spawn(ANYBODY, hold_hero_in_hall);
        p->me->look |= 0x100;
        do sleep(1); while (p->action == IS_THROWN || p->action == IS_DOWN || p->action == FALLS_DOWN);
        make_do(AT(stand_amazed), p);
        foe = self;
        foe_obj = self->me;
        spawn(ANYBODY, come_and_hurl_him)->f380 = guest_of(p);
        leave();
    }
}
