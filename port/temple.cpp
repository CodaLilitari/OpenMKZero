// The Temple: four doors that open by themselves, blades that fall, a gate with a lever, and Scorpion.
#include "level.h"
#include "dust.h"
#include "specials.h"

TRY_AS(1, 1)

TABLE(piece_door, doors, 0x80135a20, 4);
GLOBAL(s16, opened_doors, 0x800d7e0c);                          // a bit each
GLOBAL(s16, lowest_view, 0x80135a48);                           // for the first scene. 0: none
GLOBAL(s16, was_up_there, 0x80135a4c);
enum { SCORPIONS_DOOR = 3, BEHIND_IT = -0x177000 };             // x
enum { BEAM = 13, STOPS_HERO = 28, SCROLL = 0, HOLE = 22, OTHER_HOLE = 27 };             // places

NOT_NEEDED(temple, 80131064, the rest of make_room_for_head)
PORT(temple, 80130ff8) void forget_clouds(void) {
    enum { CLOUDS = 7, SIZE = 0x30 };
    for (s32 n = 0; n < CLOUDS; n++) S32(0x8013587c + n * SIZE) = 0;
    was_up_there = 0;
}
TRY_WHEN(make_room_for_head, has_code_of("temple"))
PORT(temple, 80131024) void make_room_for_head(void) {          // a wall stands where Scorpion does, for the way it rolls
    walls[21].h -= 900;
    floor_there[3] = 1;
    walls[5].w = 128;
    walls[5].h = 64;
    s32 x = self->me->x >> 8;
    walls[5].x = self->me->flags & MIRRORED ? x - 58 : x + 58;
    stage = 4;
    walls[5].y = self->me->y >> 8;
}
PORT(temple, 801310c0) void no_wall_there(void) { wall_there[5] = 0; }

// ---- doors ----------------------------------------------------------------------------------------------------------------
static bool stands_or_walks(void) { u16 a = hero->action; return a == 0x303 || a == 0x305 || a == 0x307 || a == 0x30e; }
static void stop_hero(void) { hero_waits = 1; hero->f3dc = 0; send(hero, AT(hero_control)); }
enum { DOOR_MOVES = 10 };                                       // which sound: to stop it
static void door_sound(const piece_door &d) { play_sound(0x3c, DOOR_MOVES, side_of_place(meshes[d.piece].place.t[0])); }
static void open_door(const piece_door &d) {
    if (last_place(d.like) > 0) { s32 n; do { n = move_piece_like(d.piece, d.like); sleep(2); } while (n < last_place(d.like)); }
    r800a3c08(DOOR_MOVES);
    wall_there[d.wall] = 0;
}
static void leave_open(const piece_door &d) { move_piece_back_like(d.piece, d.like); wall_there[d.wall] = 0; }
static void hero_plays(s32 n, u16 rate) {                       // a script of his own file, whatever he does
    hero->rate = rate;
    hero->rate_left = 1;
    hero->script.at = U32(WEAPONS) + table<u32>(U32(WEAPONS))[n];
}
static proc *scorpion(void) {
    for (int n = 2; n < 4; n++) if (proc *p = find_process(n, 0xffff)) if (p->me->chr == SCORPION) return p;
    return nullptr;
}
NOT_TRIED(temple, 801310d0, it waits for the hero)
PORT(temple, 801310d0) void meet_scorpion(void) {               // a process: the hero walks in, and the door closes behind him
    enum { MIDDLE = -0x1a5b00 };
    const piece_door &d = doors[SCORPIONS_DOOR];
    while (stage != 3 && !(hero_obj->x <= BEHIND_IT && stands_or_walks())) {
        if (stage == 2 && hero_obj->x <= BEHIND_IT && !hero->in_air) hero_waits = 1;
        sleep(2);
    }
    hero_waits = 1;
    opened_doors |= 1 << SCORPIONS_DOOR;
    places[STOPS_HERO].there = 0;
    hero->f3dc = 0;
    send(hero, AT(hero_control));
    walls[21].h += 900;
    floor_there[3] = 0;
    if (stage != 3) {
        door_sound(d);
        if (meshes[d.piece].f44 >= 2) { s32 n; do { n = move_piece_back_like(d.piece, d.like); sleep(2); } while (n >= 2); }
        r800a3c08(DOOR_MOVES);
        wall_there[d.wall] = 1;
        if (!(hero_obj->flags & MIRRORED)) { hero_plays(3, 1); sleep(8); }
        hero_plays(1, 3);
        set_speed(hero_obj, -0x2ecc0);
        while (hero_obj->x > MIDDLE) sleep(2);
        places[STOPS_HERO].there = 1;
        eye.pace = 0;
        eye.pace_step = 8;
    }
    hero_plays(0, 3);
    set_speed(hero_obj, 0);
    proc *p;
    while (!(p = scorpion())) sleep(2);
    last_foe = p;
    if (stage != 3) {
        sleep(60);
        play_sound(0x44, 0, side_of_x(p->me->x));
        sleep(180);
    }
    play_sound(0x3f, 0, 0x3f);
    sleep(60);
    stage = 3;
    in_pieces.at = 1;                                           // nobody falls to pieces here
    hero_waits = 0;
    places[STOPS_HERO].there = 0;
    eye.pace = 0;
    eye.pace_step = 64;
    while (last_scene) sleep(2);
    sleep(240);
    while (hero_obj->x > BEHIND_IT || !stands_or_walks()) sleep(2);
    last_foe = nullptr;
    stop_hero();
    door_sound(d);
    meshes[d.piece].f44 = 0;
    open_door(d);
    hero_waits = 0;
    in_pieces = nullptr;
    leave();
}
NOT_TRIED(temple, 8013174c, it never ends)
PORT(temple, 8013174c) void watch_doors(void) {
    enum { NEAR = 100, FOES_THERE = 8 };
    opened_doors = 0;
    last_scene = 0;
    dazed_one = nullptr;
    for (s32 n = 3; n >= 0; n--) meshes[doors[n].piece].f44 = 0;
    if (stage >= 3) {
        leave_open(doors[2]);
        if (stage >= 4) {
            leave_open(doors[SCORPIONS_DOOR]);
            places[STOPS_HERO].there = 0;
            leave();
        }
        last_scene = 1;
        meet_scorpion();
    }
    for (s32 n = 0;;) {
        const piece_door &d = doors[n];
        const matrix &at = meshes[d.piece].place;
        if (!last_scene && !(opened_doors >> n & 1) && absolute(at.t[0] - (hero_obj->x >> 8)) < NEAR &&
            absolute(at.t[1] - (hero_obj->y >> 8)) < NEAR && stands_or_walks()) {
            if (n == SCORPIONS_DOOR && (find_process(2, 0xffff) || find_process(3, 0xffff))) { n = 0; continue; }
            door_sound(d);
            stop_hero();
            open_door(d);
            hero_waits = 0;
            if (n == SCORPIONS_DOOR) {
                spawn(ANYBODY, meet_scorpion);
                last_scene = 1;
                for (s32 i = 0; i < FOES_THERE; i++) standings[i].left = 0;
                remove_fighters();
                leave();
            }
            opened_doors |= 1 << n;
        }
        sleep(2);
        n = (n + 1) & 3;
    }
}

// ---- the first scene: he leaps in from above, and another one of his clan goes on ahead -----------------------------------------------
NOT_TRIED(temple, 80131bc8, it is a scene)
PORT(temple, 80131bc8) void comrade_leaves(void) {
    enum { HIS_COLOURS = 0x39584, PLACE = 16, TALKS = 30 };
    GLOBAL(s16, which_word, 0x800d7662);
    GLOBAL(request, runs, 0x80135a80);
    sleep(60);
    places[PLACE].there = 1;
    eye.pace = 0;
    eye.pace_step = 8;
    s32 *file = at_address<s32>(U32(WEAPONS));
    s16 palette = share_palette(U32(WEAPONS) + HIS_COLOURS, 256, 0);
    new_object(file, 0, file, 1);
    self->script.at = U32(WEAPONS) + *file;
    self->me->slot = 33;
    self->me->palette = palette - 128;
    self->me->flags = 0x50;
    self->me->look = 0x12;
    self->me->x = -0x1a7300;
    self->me->y = 0;
    self->me->depth = 0;
    self->me->height = FEET;
    insert(self->me, &scene);
    set_rate(3);
    for (s32 n = 0; n < 90; n++) {
        if (n == TALKS) {
            if (which_word == 0) sound(0x41);
            if (which_word == 1) sound(0x42);
            if (++which_word >= 2) which_word = 0;
        }
        animate();
        sleep(2);
    }
    play_kept_sound(0x43, 3, my_side(), &runs);
    self->script.at = U32(WEAPONS) + table<u32>(U32(WEAPONS))[3];
    play_on(2);
    self->script.at = U32(WEAPONS) + table<u32>(U32(WEAPONS))[43];
    set_rate(2);
    set_speed(self->me, 0x90000);
    for (s32 n = 0; n < 30; n++) {
        runs.loud -= 3;
        runs.side = my_side();
        r800a37a0(3, &runs);
        animate();
        sleep(2);
    }
    take_out(self->me, &scene);
    drop_palette(self->me->palette + 128);
    places[PLACE].there = 0;
    eye.pace = 0;
    do sleep(2); while (eye.pace < 0x100);
    eye.pace = 0x400;
    eye.pace_step = 64;
    lowest_view = 0;
    hero_waits = 0;
    free_from(U32(0x800d7f80));
    leave();
}
NOT_TRIED(temple, 80131f5c, it is a scene)
PORT(temple, 80131f5c) void leap_in(void) {
    enum : u32 { DUST = 0x801359a0 };
    set_may(self->me, 0x800acb80);
    self->action = 0x308;
    self->a6 = AT(in_leap);
    self->a9 = 5;
    table<cloud>(DUST)->time = 32;
    self->a0 = DUST;
    spawn(ANYBODY, run_cloud);
    sound(0x34);
    jump(hero_obj, 0xd28f5, -0xb47ae, 0x7851, 2, 26);
    land_softly();
    hero_obj->look &= ~0x8000;
    spawn(ANYBODY, comrade_leaves);
    stop(hero_obj);
    self->f3dc = 0;
    become(hero_control);
}
NOT_TRIED(temple, 801320e0, it is a scene)
PORT(temple, 801320e0) void first_scene_begins(void) {
    hero_obj->x = -0x1ffb00;
    lowest_view = -158;
    hero_obj->y = hero_obj->was_y = -0x5000;
    hero_obj->look = (hero_obj->look & ~HIDDEN) | 0x8000;
    hero->in_air = 1;
    sleep(60);
    hero->func = AT(leap_in);
    send(hero, AT(leap_in));
    leave();
}

// ---- a beam over a hole: he hangs there after a leap, and it gives way when he goes on ----------------------------------------------------
LIMITS(temple, 801338a0, 0: 0..28)
PORT(temple, 801338a0) s32 hero_is_at(s32 n) {
    const spot &s = places[n];
    return s.there && is_in(s, hero_obj->x >> 8, (bottom_edge(hero_obj) >> 8) - 2 * FEET);
}
PORT(temple, 80132274) s32 hero_is_at_beam(void) { return hero_is_at(BEAM); }
PORT(temple, 80132358) void beam_can_be_caught_again(void) {
    do sleep(1); while (hero->in_air);
    places[BEAM].there = 1;
    leave();
}
NOT_TRIED(temple, 80132170, it waits for the hero)
PORT(temple, 80132170) void watch_beam(void) {
    enum { NEAR = 0x4df97 };
    floor_there[9] = 0;
    floor_there[1] = 0;
    for (;; sleep(1)) {
        s32 does = hero->action;
        bool leaps = does == 0x308 || does == 0x30a || does == 0x200 || does == 0x201;
        if (hero_obj->x > NEAR && leaps && hero_obj->speed > 0 && hero_is_at_beam()) break;
    }
    hero_obj->gravity = 0;
    stop(hero_obj);
    hero->func = AT(hang_on_beam);
    send(hero, AT(hang_on_beam));
    leave();
}
NOT_TRIED(temple, 801323a4, the player ends it)
PORT(temple, 801323a4) void hang_on_beam(void) {
    enum { RIGHT = 0x2000, ON_BEAM = 0x30d, SPLASH = 0x800be99c };
    set_may(self->me, 0x800acb80);
    busy = 1;
    floor_there[1] = 1;
    self->action = 0x304;
    sound_either(0x36, 0x37);
    self->action = ON_BEAM;
    hero->in_air = 0;
    hero_obj->y = places[BEAM].y << 8;
    hero_obj->x = places[BEAM].x << 8;
    hero_obj->fall = 0;
    hero_obj->gravity = 0;
    hero_obj->was_y = hero_obj->y;
    hero_obj->was_x = hero_obj->x;
    self->ground = hero_obj->y;
    self->action = ON_BEAM;
    self->in_air = 0;
    places[BEAM].there = 0;
    set_script(1, 7);
    set_rate(3);
    for (s32 n = 0; n < 10; n++) { animate(); sleep(2); }
    for (; *self->script; sleep(1)) {
        animate();
        if (leap_wanted() == 2) {
            busy = 0;
            self->action = 0x303;
            spawn(ANYBODY, beam_can_be_caught_again);
            spawn(ANYBODY, watch_beam);
            sound(0x2c);
            count_leap();
            leap(26, 27, -0x39999, -0x64ccc);
        }
        if (!(*hero->buttons & RIGHT)) continue;
        places[HOLE].there = 0;                                 // he drops onto the raft
        places[OTHER_HOLE].there = 0;
        floor_there[9] = 1;
        floors[9].y += 55;
        sound(0x2c);
        s32 script = hero_obj->flags & MIRRORED ? 27 : 26;
        hero->action = 0x308;
        hero_obj->look &= ~0x10;
        spawn(ANYBODY, raft_sways);
        hero->a6 = AT(in_leap);
        hero->a9 = 5;
        set_speed(hero_obj, 0x19333);
        jump(hero_obj, 13, -0xb47ae, 0x7851, 2, script);
        sound(0x233);
        sound(0x2c);
        set_speed(hero_obj, 0x39999);
        jump(hero_obj, 13, -0xb47ae, 0x7851, 2, -1);
        hero_obj->look |= 0x10;
        sound(0x35);
        land_softly();
        self->me = nullptr;
        show_burst(5, SPLASH, hero_obj->x - 0x1e00, hero_obj->y, 0, 16);
        self->me = nullptr;
        show_burst(5, SPLASH, hero_obj->x + 0x1e00, hero_obj->y, 0, 16);
        busy = 0;
        stage = 2;
        self->me = hero_obj;
        places[19].there = 0;
        spawn(ANYBODY, show_checkpoint);
        standings[1].left = 0;
        end_move(hero_obj);
    }
}
NOT_TRIED(temple, 80134df4, it waits for the hero)
PORT(temple, 80134df4) void raft_sways(void) {                  // between the shapes of two other meshes, till it is still
    enum { DOWN_THERE = 0x3fb87, SWAYS = 325, ONE_WAY, OTHER_WAY = 320, WHOLE = 256, STEP = 48 };
    while (hero_obj->y <= DOWN_THERE) {
        if (hero->action == REELS) { places[OTHER_HOLE].there = 1; places[HOLE].there = 1; }
        sleep(2);
    }
    s32 count = meshes[SWAYS].count, part = 0, by = STEP;
    face *drawn = meshes[SWAYS].faces;
    const face *one = meshes[ONE_WAY].faces, *other = meshes[OTHER_WAY].faces;
    if (count != meshes[ONE_WAY].count || count != meshes[OTHER_WAY].count) leave();
    for (s32 times = 3;;) {
        part += by;
        if (part < 0 || part > WHOLE) { by = -by; times--; part += by; }
        s32 p = part & 0xff;
        auto between = [p](s32 a, s32 b) { return (s16)(((WHOLE - p) * a + p * b) >> 8); };
        for (s32 n = 0; n < count; n++) for (s32 i = 0; i < 4; i++) {
            const svec &a = one[n].at[i], &b = other[n].at[i];
            svec &v = drawn[n].at[i];
            v.x = between(a.x, b.x);
            v.y = between(a.y, b.y);
            v.z = between(a.z, b.z);
        }
        if (!times) leave();
        if (part == STEP) sleep(2);
        sleep(2);
    }
}

// ---- the scroll he has come for ----------------------------------------------------------------------------------------------------------------
GLOBAL(s32, sounds_of_scroll, 0x80135a78);                      // 1: they are heard. -1: it is taken
GLOBAL(request, hum, 0x80135a50);
GLOBAL(request, water_sound, 0x80135a64);
TRY_WHEN(scroll_is_heard, has_code_of("temple"))
PORT(temple, 80132bd4) void scroll_is_heard(void) {             // the louder the nearer
    enum { DEEP = 0x493df, NEAR = -0x1afc00, HUM = 8, WATER_RUNS };
    const s32 &x = eye.x;
    auto is_there = [] { return places[SCROLL].kind & LEVER && places[SCROLL].there; };
    if (stage < 2) return;
    if (!sounds_of_scroll) { if (eye.y <= DEEP) return; }
    else if (!is_there() && hum.side != 127) {
        hum.side = 127;
        r800a3c08(HUM);
        r800a3c08(WATER_RUNS);
        sounds_of_scroll = -1;
    }
    if (sounds_of_scroll == -1) {
        if (x > NEAR) return;
        play_kept_sound(0x3a, WATER_RUNS, 0, &water_sound);
        sounds_of_scroll = 1;
    }
    if (!sounds_of_scroll && x <= NEAR) {
        if (is_there()) play_kept_sound(0x39, HUM, 0, &hum);
        play_kept_sound(0x3a, WATER_RUNS, 0, &water_sound);
        sounds_of_scroll = 1;
        return;
    }
    if (sounds_of_scroll != 1) return;
    if (x > NEAR) {
        r800a3c08(HUM);
        r800a3c08(WATER_RUNS);
        sounds_of_scroll = 0;
        return;
    }
    u8 loud = 105 - ((x + 0x1e4100) >> 11);
    if (is_there()) {
        hum.side = side_of_x(self->me->x);
        hum.loud = loud;
        r800a37a0(HUM, &hum);
    }
    water_sound.side = 0;
    water_sound.loud = loud;
    r800a37a0(WATER_RUNS, &water_sound);
}
NOT_TRIED(temple, 80132ea4, it never ends)
PORT(temple, 80132ea4) void show_scroll(void) {                 // it hovers until it is taken
    enum { COLOURS = 0xd2f0, FASTEST = 0xc800, ENDS = 2, SCROLL_ITSELF = 13 };
    if (places[SCROLL].kind & LEVER) {
        s32 palette = new_palette(U32(OWN) + COLOURS, 256), slot = reserve_slot(32, 36);
        if (slot < 0) return;
        s32 *file = at_address<s32>(U32(OWN));
        new_object(file, 0, file, 1);
        self->me->slot = slot;
        self->me->x = -0x1f20c0;
        self->me->y = 0x704e0;
        self->me->depth = fighters_depth + 1;
        self->me->height = FEET;
        self->me->flags = 0x40;
        self->me->look = 2;
        self->me->palette = palette - 128;
        self->script.at = U32(OWN) + *file;
        insert(self->me, &scene);
        self->me->fall = 0;
        sounds_of_scroll = 0;
        self->me->gravity = 0x1400;
        while ((play(self->me) & 3) != ENDS && places[SCROLL].kind & LEVER && places[SCROLL].there)
            for (s32 n = 0; n < 2; n++) {
                self->me->fall += self->me->gravity;
                if (absolute(self->me->fall) == FASTEST) self->me->gravity = -self->me->gravity;
                scroll_is_heard();
                sleep(2);
            }
        take_thing(SCROLL_ITSELF);
        take_out(self->me, &scene);
        free_slot(slot);
        free_palette(palette);
    }
    for (;; sleep(2)) scroll_is_heard();
}
static void lift_gate(s32 by) {
    walls[16].y -= by;
    meshes[296].place.t[1] -= by;
    meshes[330].place.t[1] -= by;
}
enum { GATE_HEIGHT = 870 };
NOT_TRIED(temple, 80133cbc, it waits for the hero)
PORT(temple, 80133cbc) void watch_scroll(void) {                // when he takes it, the gate goes up far above
    enum { TAKES = 0x30c, L1 = 2 };
    for (;;) {
        sleep(6);
        const spot &s = places[SCROLL];
        if (!(s.kind & LEVER) || !s.there || !is_in(s, hero->me) || !(hero_obj->flags & MIRRORED)) continue;
        if (hero->action == TAKES) break;
        if (hero->action == 0x303 && *hero->buttons & L1) {
            reaching = TAKES;
            hero->f3dc = 0x16;
            send(hero, AT(hero_control));
        }
    }
    sleep(12);
    places[SCROLL].kind &= ~LEVER;
    s32 x = eye.x, y = eye.y;
    S16(0x800d7a94) = 1;
    hero_waits = 1;
    eye.limited = 1;
    eye.left = eye.right = eye.x = -0xd8000;
    eye.f34 = 1;
    eye.bottom = eye.top = eye.y = -0xb3a00;
    hero->f3dc = 0;
    send(hero, AT(hero_control));
    play_sound(0x38, 0, 0x3f);
    for (s32 n = 0; n < 10; n++) { lift_gate(14); sleep(4); }
    lift_gate(GATE_HEIGHT - 140);
    sleep(60);
    S16(0x800d7a94) = 0;
    eye.limited = 0;
    S16(0x800d81d2) = 0;
    eye.left = eye.right = eye.x = x;
    eye.f34 = 0;
    S16(0x800d81d4) = 0;
    eye.bottom = eye.top = eye.y = y;
    hero_waits = 0;
    spawn(ANYBODY, watch_way_out);
    stage = 5;
    leave();
}
static obj *light_of_way_out(void) {
    enum { COLOURS = 0xce5c, DIM = 64 };
    s16 palette = share_palette(U32(OWN) + COLOURS, 256, 0);
    if (palette < 0) return nullptr;
    s32 slot = reserve_slot(182, 38);
    if (slot < 0) { drop_palette(palette); return nullptr; }
    s32 *file = at_address<s32>(U32(OWN));
    new_object(file + 6, 0, file, 1);
    self->script.at = U32(OWN) + file[6];
    self->me->slot = slot;
    self->me->palette = palette - 128;
    self->me->x = -0xd8000;
    self->me->y = -0xe6f50;
    self->me->depth = 0;
    self->me->height = FEET;
    self->me->flags = 0x40;
    self->me->look = 2;
    light_up(self->me, DIM);
    insert(self->me, &scene);
    play(self->me);
    return self->me;
}
NOT_TRIED(temple, 801339a4, its file is only there at the end of the level)
PORT(temple, 801339a4) obj *show_way_out(void) { return light_of_way_out(); }
NOT_TRIED(temple, 80133b80, it waits for the hero)
PORT(temple, 80133b80) void watch_way_out(void) {
    enum { UNDER_GATE = 6, IN_LIGHT = 1, LEAPS = 0x308 };
    for (;;) {
        while (!hero_is_at(UNDER_GATE)) sleep(60);
        obj *light = show_way_out();
        while ((!hero_is_at(IN_LIGHT) || hero->action != LEAPS) && hero_is_at(UNDER_GATE)) sleep(2);
        if (hero_is_at(UNDER_GATE)) break;
        if (!light) continue;
        take_out(light, &scene);
        free_slot(light->slot);
        free_palette(light->palette + 128);
        drop_palette(light->palette + 128);
    }
    sleep(10);
    self->a0 = 0;
    spawn(ANYBODY, next_level);
    leave();
}

// ---- blades --------------------------------------------------------------------------------------------------------------------------------------
LIMITS(temple, 80134c38, 0: 311..314)
PORT(temple, 80134c38) void dust_under_blade(s32 piece) {
    enum : u32 { DUST = 0x800be960 };
    static const struct { s32 x, y; } to[] = {{0x4000, 0xe00}, {0, 0x1800}, {-0x4000, 0xe00}, {0x8000, 0}};
    const s32 *at = meshes[piece].place.t;
    self->me = nullptr;
    show_burst(3, DUST, (at[0] << 8) - 0x8000, at[1] << 8, 0, 0x30);
    ptr<obj> first = self->me;
    self->a8 = self->next.at;
    for (const auto &off : to) {
        self->me = first;
        show_burst(3, DUST, (at[0] << 8) + off.x, (at[1] << 8) + off.y, 0, 0);
    }
    swap_turns(at_address<proc>(self->a8), self->next);
}
enum { HALF_BLADE = 100, EDGE = 0xd800 };
static bool blade_meets(s32 piece, const wall &w, obj *o) {
    s32 x = meshes[piece].place.t[0];
    return right_edge(o) >= (x - HALF_BLADE) << 8 && (x + HALF_BLADE) << 8 >= left_edge(o) && w.y << 8 >= top_edge(o) - EDGE &&
           bottom_edge(o) - EDGE >= (w.y - w.h) << 8;
}
static bool is_under(s32 piece, const obj *o) { return absolute(meshes[piece].place.t[0] - (o->x >> 8)) < HALF_BLADE; }
static void bleed(obj *o, s32 drops) {
    self->a5 = drops;
    self->a4 = o->z;
    box_of(o);
    spawn(ANYBODY, shed_blood)->me = o;
}
static void only_cut(proc *p, u16 *hurt, const wall &w) {
    take_health(p, hurt);
    p->func = AT(be_cut_by_blade);
    p->a8 = w.x << 8;
    make_do(p->func, p);
}
static void cut_hero_to_pieces(s32 piece, s32 floor_y) {
    hero_obj->look |= 0x8000;
    bleed(hero_obj, 18);
    s32 both = top_edge(hero_obj);
    both += bottom_edge(hero_obj);
    s32 half = both >> 1;
    self->a0 = 0;
    self->a9 = half + (both >> 2);
    S32(0x800d7da0) = hero->ground;
    auto limbs = [](addr func) {
        self->a8 = hero_obj->x - 0x1400;
        spawn_at(ANYBODY, func);
        self->a8 = hero_obj->x + 0x1400;
        spawn_at(ANYBODY, func);
    };
    limbs(AT(fly_as_limb_2));
    self->a9 -= half;
    limbs(AT(fly_as_limb_1));
    self->a8 = hero_obj->x;
    self->a9 = top_edge(hero_obj);
    spawn(ANYBODY, fly_as_bit);
    hero->a8 = floor_y;
    hero->a9 = piece;
    send(hero, AT(be_crushed));
}
NOT_TRIED(temple, 80133fe8, it never ends)
PORT(temple, 80133fe8) void work_blade(void) {                  // a process: a8 the piece, a9 how high it hangs, script its first wait, me the others
    enum { FIRST_BLADE = 311, ITS_WALL = 22, FAR = 255, NEAR = 101, SPEED_UP = 16, STRUGGLES = 0x504 };
    u16 hurt = (difficulty + 2) * 4;
    s32 piece = self->a8, height = self->a9, pause = self->me.at, wait = self->script.at;
    s32 &y = meshes[piece].place.t[1];
    const s32 &x = meshes[piece].place.t[0];
    s32 floor_y = y, n = ITS_WALL + piece - FIRST_BLADE;
    wall &w = walls[n];
    bool hero_dies = false;
    w.y = y = floor_y - height;
    wall_there[n] = 1;
    auto beside = [&x] {                                        // how far the hero is from its middle
        return hero_obj->x >> 8 < x ? x - (right_edge(hero_obj) >> 8) : (left_edge(hero_obj) >> 8) - x;
    };
    for (;; wait = 2) {
        sleep(wait);
        s32 away;
        do {
            sleep(1);
            away = FAR;
            if (hero->action != DEAD && absolute(floor_y - (hero_obj->y >> 8)) < 4) away = absolute(beside());
        } while (away >= NEAR);
        sleep(10);
        u32 were_cut = 0;
        bool hero_was_cut = false;
        s32 speed = SPEED_UP;
        do {
            y += speed;
            w.y += speed;
            if (floor_y < y) w.y = y = floor_y;
            for (s32 i = 0; i < 4; i++) {
                proc *p = find_process(2 + i, 0xffff);
                if (!p || guest_of(p) == in_pieces.at || !blade_meets(piece, w, p->me) || p->action == STRUGGLES || p->action == DEAD) continue;
                if (p->f39c) {                                  // he hangs on a rope no more
                    p->f39c &= 0x7fff;
                    ropes[p->f39c].kind &= ~0x4000;
                }
                if (is_under(piece, p->me)) {
                    bleed(p->me, 9);
                    play_sound(0x1a, 0, side_of_x(p->me->x));
                    standings[p->me->ff8].now--;
                    remove_fighter(p);
                } else if (!(were_cut >> i & 1)) { were_cut |= 1 << i; only_cut(p, &hurt, w); }
            }
            if (hero && hero->action != DEAD && hero->action != LIES && hero->health && blade_meets(piece, w, hero_obj)) {
                if (is_under(piece, hero->me)) { cut_hero_to_pieces(piece, floor_y); hero_dies = true; }
                else if (!hero_was_cut) { hero_was_cut = true; only_cut(hero, &hurt, w); }
            }
            sleep(1);
            speed += SPEED_UP;
        } while (y < floor_y);
        dust_under_blade(piece);
        self->me.at = 1;
        self->a8 = 1;
        play_sound(0x16, 0, side_of_place(x));
        spawn(ANYBODY, shake);
        w.y = y = floor_y;
        if (hero_dies) { sleep(210); lose_life(); sleep(2); }
        sleep(pause);
        play_sound(0x15, 0, side_of_place(x));
        do {
            sleep(1);
            away = hero_obj->y >> 8 >= y ? beside() : FAR;
        } while (away < HALF_BLADE);
        while (y >= floor_y - height) { y -= 8; w.y -= 8; sleep(2); }
        w.y = y = floor_y - height;
    }
}

// ---- falling, and what happens at the places ---------------------------------------------------------------------------------------------------------------
GLOBAL(s32, last_fall, 0x80135a38);
GLOBAL(s16, falls_so_long, 0x80135a40);
LIMITS(temple, 801355c4, 0: -2..28)
PORT(temple, 801355c4) void fall_in_temple(s32 n) {                 // at place n. Below -1: he looked down before, and falls at once
    enum { LONG_ENOUGH = 21 };
    if (!last_fall) last_fall = now - 4;
    if (hero->on_rope || !hero->in_air || hero->func == AT(fall_to_death)) return;
    if (n >= -1 && falls_so_long < LONG_ENOUGH) {
        falls_so_long = now - last_fall < 3 ? falls_so_long + 1 : 0;
        last_fall = now;
        return;
    }
    hero_obj->speed = 0;
    hero->a8 = n < -1 ? -1 : n;
    hero->func = AT(fall_to_death);
    send(hero, AT(fall_to_death));
    falls_so_long = 0;
    last_fall = now - 4;
}
static void view_closer(void) {                                 // the hero comes into the middle of the picture
    enum { STEP = 0x800 };
    S16(0x800d767a) = 0;
    eye.off_x = eye.off_x < -STEP ? eye.off_x + STEP : eye.off_x > STEP ? eye.off_x - STEP : 0;
    eye.calm_x = eye.calm_x > 8 ? eye.calm_x - 8 : 0;
}
static s32 view_above(s32 floor) { return (floors[floor].y << 8) - eye_height - 0x1200; }
NOT_TRIED(temple, 80133300, it never ends)
PORT(temple, 80133300) void watch_places(void) {
    enum { RAFT = 26, HIGH_UP = 6, LAST_ROOM = 3, BEHIND_HOLE = 20, HIGHEST = -0xa6200, FASTER = 0x59999 };
    bool ended = false, began = false, did_end = false, did_begin = false;
    last_fall = 0;
    eye.f34 = 0;
    eye.limited = 0;
    S16(0x800d82bc) = 0;
    S16(0x800d82ba) = 0;
    for (;;) {
        sleep(2);
        S32(0x800d7a9c) = 0;
        S16(0x800d767a) = 1;
        if (!S16(0x800d7a94)) {
            did_end = ended;
            did_begin = began;
            ended = began = false;
            S16(0x800d81d2) = eye.limited;
            S16(0x800d81d4) = eye.f34;
            eye.right = 0x7fff0000;
            eye.left = 0x80010000;
            eye.limited = 0;
            eye.top = 0x80010000;
            eye.bottom = lowest_view ? lowest_view << 8 : 0x7fff0000;
            eye.f34 = 0;
        }
        for (s32 n = 0; n < place_count; n++) {
            const spot &s = places[n];
            if (n == HOLE) for (s32 i = 0; i < 4; i++) {        // who falls into it goes behind its edge
                proc *p = find_process(2 + i, 0xffff);
                if (!p || !p->in_air) continue;
                s32 x = p->me->x >> 8, y = p->me->y >> 8;
                if (y < s.y && s.y - s.h < y && s.x - (s.w >> 1) < x && x < s.x + (s.w >> 1)) p->me->depth = BEHIND_HOLE;
            }
            if (!s.there || !s.kind || !hero || !is_in(s, hero->me)) continue;
            if (n == HIGH_UP && hero_obj->y <= HIGHEST) was_up_there = 1;
            if (s.kind & NO_SKY) S32(0x800d7a9c) = 1;
            else if (s.kind & DEADLY) {
                if ((n == HOLE || n == OTHER_HOLE) && hero->func != AT(fall_to_death)) {
                    fall_in_temple(place_in_script(hero, 0, 30, 5) != -1 ? -2 : -1);
                    if (hero->func == AT(fall_to_death) && hero_obj->speed < FASTER) hero_obj->f58 = hero_obj->speed = FASTER;
                } else fall_in_temple(n);
            } else if (S16(0x800d7a94)) continue;
            else if (s.kind & VIEW_AT_FLOOR) { eye.f34 = 1; eye.top = eye.bottom = view_above(s.more[0]); }
            else if (s.kind & VIEW_BEGINS) {
                camera_from_here(n);
                if (did_end) eye.pace = 0;
                began = true;
                if (n == LAST_ROOM) eye.bottom = view_above(4);
            } else if (s.kind & VIEW_ENDS) {
                camera_to_here(n);
                ended = true;
                if (did_begin) eye.pace = 0;
            } else if (s.kind & VIEW_STAYS) camera_only_here(n);
            else if (s.kind & VIEW_CLOSER && (n != RAFT || hero->on_rope)) view_closer();
        }
    }
}

// ---- how the level begins --------------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(temple, 8013319c, it waits for the hero)
PORT(temple, 8013319c) void change_when_he_is_down(void) {      // nobody sees that these are drawn in another order from now on
    static const struct { s16 piece, band; } bands[] = {{299, 0}, {300, 0}, {301, 2}, {302, 1}, {303, 0}, {304, 1}, {240, 1}, {241, 1},
        {247, 1}, {248, 1}, {249, 1}, {255, 1}, {265, 1}};
    U32(0x800d7f94) = 0;
    do sleep(180); while (!hero || (hero->me->y <= 0x7000 && stage < 2));
    ropes[0].there = 1;
    drawn_ropes[0].there = 1;
    drawn_ropes[0].band = 2;
    for (s32 n : each(15, 14, 7, 6)) wall_there[n] = 1;
    floor_there[6] = 0;
    U32(0x800d7f94) = 0x78300;
    for (const auto &b : bands) meshes[b.piece].band = b.band;
    for (s32 n : each(226, 221, 225)) meshes[n].band += 3;
    places[14].there = 1;
    places[19].there = 0;
    leave();
}
static void start_blade(s32 piece, s32 wait) {
    self->me.at = 60;
    self->script.at = wait;
    self->a8 = piece;
    self->a9 = 324;
    spawn(ANYBODY, work_blade);
}
NOT_TRIED(temple, 80132854, it needs a level that begins. port.py compare goes through it)
PORT(temple, 80132854) void begin_in_temple(void) {
    enum : u32 { FINDS = 0x80135850 };
    enum { FOES_THERE = 8, HIS_COLOURS = 0xd1a4 };
    last_scene = 0;
    S32(0x800d7ac0) = 0;
    everything_there();
    wall_there[13] = 0;
    wall_there[12] = 0;
    nothing_placed();
    if (first_scene) S32(0x801359ac) = share_palette(U32(OWN) + HIS_COLOURS, 256, 0);
    if (stage >= 2) { standings[1].left = 0; places[19].there = 0; }
    if (stage >= 3) for (s32 n = 0; n < FOES_THERE; n++) standings[n].left = 0;
    if (stage == 5) {
        places[SCROLL].kind &= ~LEVER;
        lift_gate(GATE_HEIGHT);
        spawn(ANYBODY, watch_way_out);
    }
    wall_there[16] = 1;
    for (s32 n : each(15, 14, 7, 6)) wall_there[n] = 0;
    for (s32 n = 0; n < 4; n++) start_blade(311 + n, n ? 60 : 0);
    hang_ropes();
    spawn(ANYBODY, show_scroll);
    spawn(ANYBODY, watch_scroll);
    spawn(ANYBODY, watch_places);
    if (stage == 1) spawn(ANYBODY, watch_beam);
    else S16(0x800d7a94) = 0;
    spawn(ANYBODY, watch_doors);
    self->a0 = difficulty <= 0 ? 7 : 4;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
}
static s16 out_from(s16 v, s32 least) { s32 by = dice(absolute(v)) + least; return v > 0 ? by : v < 0 ? -by : 0; }
TRY_WHEN(begin_grain_in_temple, has_code_of("temple"))
PORT(temple, 801356fc) void begin_grain_in_temple(grain *g, const cloud *c) {
    g->speed_x = out_from(c->speed_x, 50);
    g->speed_y = give_or_take(c->speed_y);
    g->speed_z = give_or_take(c->speed_z);
    g->pull_x = out_from(c->pull_x, 0);
    g->pull_y = c->pull_y;
    g->pull_z = c->pull_z;
}
LIMITS(temple, 801357d8, 1: 0..3)
PORT(temple, 801357d8) void find_icon_in_temple(s32, s32 which) { play_sound(0x3b, 0, 0x40); take_thing(which + 36); }
