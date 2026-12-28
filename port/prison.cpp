// The Prison: doors that slide, lifts with buttons, crushers, a beam where the guards catch the hero, and the window he
// leaves through. Its two giants are in big_guards.cpp.
#include "dust.h"
#include "giants.h"
#include "specials.h"

TRY_AS(1, 1)

enum : u32 { SCENE_FILE = 0x800d7fb0, GUARDS_FILE = 0x800d7ed0, SMALL_GUARD = 0x800d7ec4, KNIFE_FILE = 0x800d7d20, OTHER_GUARD = 0x800d7ed4,
    FAR_GUARD = 0x800d816c };
enum : u32 { FINDS = 0x801365ac, DUST_COLOURS = 0x800be960 };
enum { DEAD_STILL = 0x502, BURNS = 0x504, FALLEN = 0x509, RUNS_ON = 43 };                   // proc::action. A script of the hero's
GLOBAL(s32, guard_fights, 0x800d7674);
GLOBAL(s16, strength, 0x800d82aa);
GLOBAL(u8, view_is_kept, 0x80136ac4);                           // by the scene at the window
static bool in_prison(void) { return has_code_of("prison"); }
static void sound_from_piece(s32 n, s32 piece) { play_sound(n, 0, side_of_place(meshes[piece].place.t[0])); }

// ---- doors: a0 the piece, a1 its wall, a2 a place that goes with it -------------------------------------------------------------
enum { FIRST_DOOR = 14, SECOND_DOOR = 225, THIRD_DOOR = 76, LAST_DOOR = 135, WAY = 218 };
static void start_door(s32 piece, s32 wall, s32 place) {
    self->a0 = piece;
    self->a1 = wall;
    self->a2 = place;
    spawn(ANYBODY, work_door_of_prison);
}
template <class F> static void slide_door(s32 piece, s32 way, F at_each_step) {              // faster and faster
    sound_from_piece(0x12b, piece);
    for (s32 step = 2, moved = 0; moved != WAY; step += 2) {
        at_each_step(moved);
        if (moved + step > WAY) step = WAY - moved;
        moved += step;
        meshes[piece].place.t[2] += way * step;
        sleep(2);
    }
    stop_tune(0x6b);
}
static bool stands_before(const wall &w, u16 pid) { proc *p = find_process(pid, 0xffff); return p && w.x >= p->me->x >> 8; }
static void load_what_is_behind(s16 piece) {
    auto begin = [](u32 from) { spawn(ANYBODY, show_wait); sleep(4); free_from(U32(from)); };
    if (piece == FIRST_DOOR || piece == THIRD_DOOR) {
        begin(piece == FIRST_DOOR ? SCENE_FILE : KNIFE_FILE);
        load_file_for(GUARDS_FILE, 0x98);
        load_file_for(SMALL_GUARD, 0x97);
        show_loading = 0;
        opened_doors = piece == FIRST_DOOR ? 2 : 8;
        stage = piece == FIRST_DOOR ? 2 : 4;
    }
    if (piece == SECOND_DOOR) {
        U8(0x800d8292) = 1;
        opened_doors = 0;
        sleep(4);
        begin(GUARDS_FILE);
        load_file_for(KNIFE_FILE, 0x22);
        show_loading = 0;
        opened_doors = 0;
        U8(0x800d8292) = 0;
    }
    if (piece == LAST_DOOR) {
        if (other_prison) {
            begin(FAR_GUARD);
            load_file_for(OTHER_GUARD, 0x99);
            load_file_for(SMALL_GUARD, 0x97);
            show_loading = 0;
            other_prison = 0;
        }
        opened_doors = 0x40;
    }
}
NOT_NEEDED(prison, 80131024, a part of work_door_of_prison)
NOT_NEEDED(prison, 80131064, a part of work_door_of_prison)
NOT_NEEDED(prison, 801310c0, a part of work_door_of_prison)
NOT_NEEDED(prison, 80131144, a part of work_door_of_prison)
NOT_NEEDED(prison, 80131190, a part of work_door_of_prison)
NOT_NEEDED(prison, 801313d8, a part of work_door_of_prison)
NOT_TRIED(prison, 80130ff8, it waits for the hero)
PORT(prison, 80130ff8) void work_door_of_prison(void) {         // opens for him when nobody is left before it
    enum { NEAR = 203, ANOTHER_ONE = 0x806, WELL_BEHIND = 0x25fa9b, HALF_OPEN = 108, SHUTS_AT = 101 };
    s16 piece = self->a0, its_wall = self->a1, place = self->a2;
    wall &w = walls[its_wall];
    do sleep(2); while (hero_obj->x >> 8 < w.x - NEAR || hero->in_air || stands_before(w, 2) || stands_before(w, 3) || find_process(ANOTHER_ONE, 0xffff));
    load_what_is_behind(piece);
    slide_door(piece, 1, [&](s32 moved) { if (moved >= HALF_OPEN) { wall_there[its_wall] = 0; places[place].there = 0; eye.pace = 0; } });
    if (piece == FIRST_DOOR) start_door(SECOND_DOOR, 17, 4);
    if (piece == SECOND_DOOR) {                                 // it shuts behind him
        while (hero_obj->x <= WELL_BEHIND) sleep(2);
        wall_there[its_wall] = 1;
        w.x -= SHUTS_AT;
        places[5].there = 1;
        slide_door(piece, -1, [](s32) {});
        opened_doors = 4;
        start_door(THIRD_DOOR, 18, 6);
        stage = 3;
        spawn(ANYBODY, show_checkpoint);
    }
    leave();
}

// ---- how the level begins ---------------------------------------------------------------------------------------------------------
PORT(prison, 801316a4) void forget_finds_in_prison(void) {
    find *finds = table<find>(FINDS);
    for (s32 n = 0; n < 10; n++) finds[n].taken = 0;
    opened = 0;
    strength = 0;
    finds[2].what |= 0x8000;
}
static void swap_arena(void) {                                  // what holds the hero while he fights the first giant
    for (s32 n : each(30, 31)) wall_there[n] ^= 1;
    for (s32 n : each(18, 19)) places[n].there ^= 1;
}
PORT(prison, 801316e8) void arena_begins_or_ends(void) { swap_arena(); }
NOT_TRIED(prison, 80131734, it waits for the hero)
PORT(prison, 80131734) void wait_for_first_giant(void) {
    enum { HE_STANDS_AT = 0x8c7bff, HIGH_UP = -0x2cff };
    while ((hero_obj->x <= HE_STANDS_AT || hero_obj->y >= HIGH_UP) && stage != 9) sleep(4);
    swap_arena();
    spawn(ANYBODY, wake_guard_of_prison);
    leave();
}
NOT_TRIED(prison, 8013180c, it goes on as the hero)
PORT(prison, 8013180c) void leap_out_of_nowhere(void) {
    set_may(self->me, NOTHING);
    hero_obj->look &= ~HIDDEN;
    self->action = 0x308;
    self->a6 = AT(in_leap);
    self->a9 = 5;
    set_script(0, 26);
    self->script++;
    play(self->me);
    jump(hero_obj, 0x4b333, -0xb47ae, 0x7851, 2, -1);
    land_softly();
    hero_obj->look &= ~0x8000;
    stop(hero_obj);
    self->f3dc = 0;
    become(hero_control);
}
NOT_TRIED(prison, 8013197c, its file belongs to a scene. The menus route compares it)
PORT(prison, 8013197c) void show_gate_of_sorcerer(void) {       // it opens, and shuts again
    enum { GATE_COLOURS = 0x1cd38, SIZE = 448, GOES_ON = 18 };
    u32 own = U32(OWN);
    U32(OWN) = U32(SCENE_FILE);
    self->me = nullptr;
    show_burst(1, U32(SCENE_FILE) + GATE_COLOURS, -0x28d00, -0x3358, 0, 0);
    U32(OWN) = own;
    kill(self->me->owner);
    u32 first = self->script.at;
    set_rate(1);
    self->me->scale_x = self->me->scale_y = SIZE;
    play_sound(0x1ea, GOES_ON, 0);
    for (int n = 0; n < 60; n++) { animate(); sleep(2); }
    stop_channel(GOES_ON);
    play_sound(0x22f, 0, 0);
    self->script.at -= 8;
    while (first < self->script.at) { play(self->me); self->script.at -= 8; sleep(2); }        // backwards
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    leave();
}
NOT_TRIED(prison, 80131b90, its file belongs to a scene. The menus route compares it)
PORT(prison, 80131b90) void be_brought_here(void) {             // the sorcerer brings the hero, and goes
    enum { HIS_COLOURS = 0x1ce3c, FLOOR_Y = 0xc000 };
    s32 *file = at_address<s32>(U32(SCENE_FILE));
    s16 palette = share_palette(U32(SCENE_FILE) + HIS_COLOURS, 256, 0);
    new_object(file, 0, file, 1);
    self->script.at = U32(SCENE_FILE) + file[0];
    obj *o = self->me;
    o->slot = 33;
    o->palette = palette - 128;
    o->flags = STAYS_UPRIGHT | MIRRORED;
    o->look = SHOWN | HAS_SHADOW;
    o->chr = QUAN_CHI;
    o->x = -0xa100;
    o->y = FLOOR_Y;
    self->ground = FLOOR_Y;
    o->depth = 0;
    o->height = FEET;
    find_floor_below(o);
    insert(self->me, &scene);
    set_rate(3);
    spawn(ANYBODY, show_gate_of_sorcerer);
    for (int n = 0; n < 30; n++) { animate(); sleep(2); }
    send(hero, AT(leap_out_of_nowhere));
    for (int n = 0; n < 30; n++) { animate(); sleep(2); }
    go_and_come();
    take_out(self->me, &scene);
    drop_palette(self->me->palette + 128);
    spawn(PLACER, place_foes);
    sleep(2);
    hero_waits = 0;
    stage = 2;
    leave();
}

// ---- lifts --------------------------------------------------------------------------------------------------------------------------------
struct lift {
    s32 piece, other_piece, floor, wall;
    s32 colours;                                                // of the button for where it is
    struct { s32 picture, dx, dy, needs; } buttons[3];          // -1: none. The lock that has to be open
    s32 stops[3];                                               // y
    s32 at, speed;
};
static const u32 all_lifts[] = {0x8013681c, 0x801368cc, 0x80136874, 0x80136924, 0x8013697c};
enum { FIRST_BUTTON = 4, STOPS = 3, LIFT_MOVES = 20 };          // among the pictures. Which sound: to change it
TABLE(s16, button_slot, 0x80136a8c, 4);                         // the first with a picture draws it, the others show the same: it is below 0 then
TABLE(ptr<obj>, first_button, 0x80136a94, 4);
struct lift_buttons { ptr<obj> there[STOPS]; s16 lit, off; };
static void make_buttons(const lift &l, lift_buttons &b) {
    enum { LIT_COLOURS = 0x320, TO_THE_RIGHT = 60 };
    b.off = share_palette(U32(OWN) + l.colours + 4, 256, 0);
    b.lit = share_palette(U32(OWN) + LIT_COLOURS, 256, 0);
    for (s32 n = 0; n < STOPS; n++) {
        const auto &which = l.buttons[n];
        b.there[n] = nullptr;
        if (which.picture == -1) continue;
        s32 *file = at_address<s32>(U32(OWN)), kind = which.picture - FIRST_BUTTON;
        new_object(at_address<s32>(U32(OWN) + *at_address<s32>(U32(OWN) + file[which.picture])), 0, file, 1);
        obj *o = self->me;
        o->slot = absolute(button_slot[kind]);
        o->x = (which.dx + meshes[l.piece].place.t[0]) << 8;
        o->y = (which.dy + meshes[l.piece].place.t[1]) << 8;
        o->z = 0;
        o->depth = fighters_depth + 1;
        o->height = FEET;
        o->flags = 0x40;
        o->look = SHOWN;
        o->palette = b.off - 128;
        self->script.at = U32(OWN) + file[which.picture];
        insert(o, &scene);
        b.there[n] = o;
        if (button_slot[kind] >= 0) {
            play(o);
            button_slot[kind] = -button_slot[kind];
            first_button[kind] = o;
        } else {
            sleep(2);
            self->a1 = first_button[kind].at;
            memcpy(&self->me->f60, &first_button[kind]->f60, offsetof(obj, r) - offsetof(obj, f60));
        }
    }
}
static void colour_buttons(const lift &l, const lift_buttons &b, s32 at, s32 open) {         // where it can go is lit
    for (s32 n = 0; n < STOPS; n++) {
        if (l.buttons[n].picture == -1) continue;
        obj *o = b.there[n];
        if (n == at) o->palette = b.off - 128;
        else if (open >> l.buttons[n].needs & 1) o->palette = b.lit - 128;
        else continue;
        const colours &c = palettes[128 + o->palette];
        o->clut = c.clut;
    }
}
static bool on_lift(const platform &f) {
    s32 x = hero_obj->x >> 8;
    return hero_obj->y >> 8 == f.y && x >= f.x + f.points[0].x && f.x + f.points[1].x >= x;
}
static void ride(const lift &l, const lift_buttons &b, s32 from, s32 to) {
    enum { HEARD = 128 };
    platform &f = floors[l.floor];
    on_stack<request> how;
    s32 by = to > from ? -l.speed : to < from ? l.speed : 0, goal = l.stops[to];
    sound_from_piece(0x12c, l.piece);
    how->which = 0;
    play_kept_sound(0x12d, LIFT_MOVES, side_of_place(meshes[l.piece].place.t[0]), how);
    while ((by < 0 && goal < f.y) || (by > 0 && f.y < goal)) {
        if ((by < 0 && f.y + by < goal) || (by > 0 && goal < f.y + by)) by = goal - f.y;
        s32 away = absolute(meshes[l.piece].place.t[0] - (hero_obj->x >> 8)) >> 3;
        how->loud = away >= HEARD ? 0 : HEARD - 1 - away;
        how->side = side_of_place(meshes[l.piece].place.t[0]);
        change_tune(LIFT_MOVES, (request *)how);
        meshes[l.piece].place.t[1] += by;
        meshes[l.other_piece].place.t[1] += by;
        f.y += by;
        walls[l.wall].y += by;
        if (!scene_has_camera) eye.bottom = (f.y << 8) - eye_height - eye.off_y - (eye.calm_y << 7);
        for (obj *o : b.there) if (o) o->y += by << 8;
        sleep(2);
    }
    stop_channel(LIFT_MOVES);
    play_sound_at(0x12e, 0, how->side, how->loud);
}
NOT_TRIED(prison, 80132560, it never ends)
PORT(prison, 80132560) void work_lift_of_prison(void) {         // a process: a0 is the lift
    enum { UP_BUTTONS = 0x22, DOWN_BUTTONS = 0x82 };
    const lift &l = *at_address<lift>(self->a0);
    walls[l.wall].h -= 8;
    lift_buttons b;
    make_buttons(l, b);
    s32 at = l.at, was_open = opened;                           // that with one more bit below them, which is always there
    sleep(120);
    for (;;) {
        s32 to = -1;
        while (to < 0) {
            if ((s16)was_open >> 1 != opened) { was_open = opened * 2 | 1; colour_buttons(l, b, at, was_open); }
            for (s32 n = at - 1; n >= 0; n--) if (absolute((hero_obj->y >> 8) - l.stops[n]) < 2) to = n;       // he stands below
            sleep(2);
            if (to >= 0 || !on_lift(floors[l.floor])) continue;
            auto lit = [&](s32 n) { return b.there[n] && b.there[n]->palette == b.lit - 128; };
            do {
                if ((*hero->buttons & UP_BUTTONS) == UP_BUTTONS && at + 1 < STOPS && lit(at + 1)) to = at + 1;
                if ((*hero->buttons & DOWN_BUTTONS) == DOWN_BUTTONS && at >= 1 && lit(at - 1)) to = at - 1;
                sleep(2);
            } while (to < 0 && on_lift(floors[l.floor]));
        }
        ride(l, b, at, to);
        was_open = 0;
        at = to;
    }
}

// ---- pieces that swing, and crushers ------------------------------------------------------------------------------------------------
struct swinging { s16 piece, like; };
static void piece_at_home(s32 piece) { mesh &m = meshes[piece]; m.f44 = 0; memcpy(m.f0c, m.place.t, sizeof m.f0c); }
NOT_TRIED(prison, 8013227c, it never ends)
PORT(prison, 8013227c) void swing_pieces(void) {                // one of them follows the hero
    enum { FOLLOWER = 330, ITS_SHADOW = 336, OTHER = 334, OTHER_TOO = 337, MIDDLE = 15, OTHER_MIDDLE = 42, SEES = 416 };
    const swinging *all = table<swinging>(0x801367bc);
    for (s32 n : each(OTHER, OTHER_TOO)) meshes[n].place.t[0] += 150;
    for (const swinging *s = all; s->piece != -1; s++) piece_at_home(s->piece);
    for (s32 n : each(OTHER, OTHER_TOO)) meshes[n].f44 = 30;
    for (bool follows = false;; sleep(6)) for (const swinging *s = all; s->piece != -1; s++) {
        if (s->piece == FOLLOWER) {
            mesh &m = meshes[FOLLOWER];
            s32 away = *(s32 *)m.f0c - (hero_obj->x >> 8), step = away >> 5;
            if (!follows) follows = m.f44 == MIDDLE - step || m.f44 == step + OTHER_MIDDLE;
            else if (absolute(away) >= SEES) follows = false;
            else m.f44 = meshes[ITS_SHADOW].f44 = MIDDLE - step;
        }
        move_piece_like(s->piece, s->like);
    }
}
TABLE(s16, crushers, 0x80136804, 6);                            // pieces
TABLE(s16, crusher_walls, 0x80136810, 6);
TABLE(s32, crusher_works, 0x80136aa4, 7);
NOT_TRIED(prison, 80133010, it never ends)
PORT(prison, 80133010) void start_crushers(void) {              // one after the other, those near him
    enum { NEAR = 1000 };
    for (s32 n = 0; n < 7; n++) { crusher_works[n] = 0; piece_at_home((&crushers[0])[n]); }     // the seventh is none
    for (;;) {
        sleep(6);
        s32 n = self->a8 = dice(6) - 1;
        if (crusher_works[n] || absolute(meshes[crushers[n]].place.t[0] - (hero_obj->x >> 8)) >= NEAR) continue;
        if (hero->action != DEAD_STILL && hero->action != FALLEN) spawn(ANYBODY, work_crusher);
    }
}
enum { HALF_CRUSHER = 76 };
static bool is_below(const s32 *at, obj *o) {                   // some of him
    enum { AS_LOW = 50 };
    return o->y >> 8 >= at[1] - AS_LOW && right_edge(o) >= (at[0] - HALF_CRUSHER) << 8 && (at[0] + HALF_CRUSHER) << 8 >= left_edge(o);
}
static bool middle_is_below(const s32 *at, const obj *o) { return (at[0] - HALF_CRUSHER) << 8 < o->x && o->x < (at[0] + HALF_CRUSHER) << 8; }
static void all_his_blood(obj *o, s32 drops) {
    self->a5 = drops;
    self->a4 = o->z;
    self->a0 = left_edge(o);
    self->a1 = right_edge(o);
    self->a2 = top_edge(o);
    self->a3 = bottom_edge(o);
    spawn(ANYBODY, shed_blood)->me = o;
}
static void hit_edge(proc *p, u16 *hurt, const s32 *at) {
    take_health(p, hurt);
    p->func = AT(be_cut_by_blade);
    p->a8 = at[0] << 8;
    make_do(AT(be_cut_by_blade), p);
}
static void crush_hero(const s32 *at) {
    play_sound(0x1a, 0, side_of_place(at[0]));
    hero_obj->look |= 0x8000 | HIDDEN;
    fighters_depth = 6;
    all_his_blood(hero_obj, 18);
    fly_apart(hero_obj, hero->ground);
    hero->action = DEAD_STILL;
    hero->health = 0;
    hero_waits = 1;
    hero_obj->look |= 0x100;
    hero->f3dc = 0;
    send(hero, AT(hero_control));
}
NOT_TRIED(prison, 801331c4, it can be the end of the hero)
PORT(prison, 801331c4) void work_crusher(void) {                // a process: a8 which one. It comes down once
    enum { LIKE = 52, ABOVE_HEAD = 15, DOWN, GOES_UP = 27, HIGHER = 29, IS_UP = 33, LAST = 50, HEARD = 1000, HEAD_ROOM = -0x6400 };
    s32 which = self->a8;
    s16 piece = crushers[which], its_wall = crusher_walls[which];
    u16 hurt = (difficulty + 2) * 4;
    bool was_hit[2] = {}, hero_was_hit = false;
    crusher_works[which] = 1;
    wall_there[its_wall] = 0;
    const s32 *where = meshes[piece].place.t;
    for (;; sleep(2)) {
        s32 at = move_piece_like(piece, LIKE);
        if (at == DOWN) {
            bool hero_dies = false;
            for (s32 n = 0; n < 2; n++) {
                proc *p = find_process(2 + n, 0xffff);
                if (!p || p == in_pieces || p->action == BURNS || p->action == DEAD_STILL || !is_below(where, p->me)) continue;
                if (middle_is_below(where, p->me)) {
                    play_sound(0x1a, 0, side_of_place(where[0]));
                    all_his_blood(p->me, 9);
                    standings[p->me->ff8].now--;
                    remove_fighter(p);
                } else if (!was_hit[n]) { was_hit[n] = true; hit_edge(p, &hurt, where); }
            }
            if (is_below(where, hero_obj) && hero->action != DEAD_STILL && hero->action != FALLEN) {
                if (middle_is_below(where, hero_obj)) { hero_dies = true; crush_hero(where); }
                else if (!hero_was_hit) { hero_was_hit = true; hit_edge(hero, &hurt, where); }
            }
            if (absolute(where[0] - (hero_obj->x >> 8)) < HEARD) {
                wall_there[its_wall] = 1;
                play_sound(0x114, 0, side_of_place(where[0]));
                self->me.at = 1;
                self->a8 = 1;
                spawn(ANYBODY, shake);
                if (hero_dies) { sleep(210); lose_life(); leave(); }
            }
        }
        wall &w = walls[its_wall];
        if (at == GOES_UP) w.y -= 89;
        if (at == HIGHER) w.y -= 209;
        if (at == IS_UP) { w.y += 89 + 209; wall_there[its_wall] = 0; }
        if (at == ABOVE_HEAD && is_below(where, hero_obj)) {
            s32 top = top_edge(hero_obj) - (hero_obj->height << 9);
            if (top < HEAD_ROOM) {
                hero_obj->was_y = hero_obj->y;
                hero_obj->y += HEAD_ROOM - top;
                if (hero_obj->fall < 0) hero_obj->fall = 0;
            }
        }
        if (at >= LAST) { move_piece_like(piece, LIKE); crusher_works[which] = 0; leave(); }
    }
}

// ---- the window ----------------------------------------------------------------------------------------------------------------------------
enum { FIRST_PANE = 361, LAST_PANE = 364, FRAME = 356, OTHER_FRAME };         // pieces
static void puff(s32 high, s32 lowest) {
    enum { WINDOW = 0xa43300 };
    self->me = nullptr;
    s32 x = WINDOW - (dice(S32(0x80136ac0)) << 8);
    s32 y = (dice(high) << 8) + lowest;
    show_burst(3, DUST_COLOURS, x, y, 0, 0);
    s16 size = dice(384) + 256;
    self->me->scale_x = self->me->scale_y = size;
}
NOT_TRIED(prison, 80133d34, it is the end of the level)
PORT(prison, 80133d34) void dust_of_window(void) {
    enum { ALL = 469, LOWEST = -0x3aa00, LESS = 221, HALF_WAY = -0x1d500 };
    S32(0x80136ac0) = 100;
    for (int n = 0; n < 10; n++) puff(ALL, LOWEST);
    sleep(4);
    for (int n = 0; n < 5; n++) puff(ALL, LOWEST);
    sleep(4);
    for (int n = 0; n < 5; n++) puff(LESS, HALF_WAY);
    for (int n = 0; n < 5; n++) { puff(ALL, LOWEST); sleep(dice(4) * 2); }
    leave();
}
NOT_TRIED(prison, 80133bc4, it is the end of the level)
PORT(prison, 80133bc4) void leap_out_of_window(void) {
    enum { OUTSIDE = 0xa4d7ff };
    self->action = 0x308;
    self->a6 = AT(in_leap);
    self->a9 = 5;
    jump(hero_obj, 0x3c28f, -0xd28f5, 0x7851, 2, 26);
    land_softly();
    ((s16 *)&hero_obj->turn_z)[1] = -256;
    hero_obj->look &= ~HAS_SHADOW;
    hero->action = 0x30e;
    hero_plays(RUNS_ON, 2);
    set_speed(hero_obj, 0x90000);
    hero_obj->fall = -0x3d090;
    while (hero_obj->x <= OUTSIDE) { animate(); sleep(2); }
    self->a0 = 1;
    spawn(ANYBODY, next_level);
    for (;;) { animate(); sleep(2); }
}
static void burst_at_hand(void) { self->me = nullptr; show_burst(3, DUST_COLOURS, hero_obj->x + 0x6400, hero_obj->y - 0x4600, 0, 0); }
static void move_panes(void) { for (s32 n = FIRST_PANE; n <= LAST_PANE; n++) move_piece(n); }
NOT_TRIED(prison, 80133ffc, it can be the end of the level)
PORT(prison, 80133ffc) void hit_window(void) {                  // without the herb of strength it only shakes
    for (s32 n = FIRST_PANE; n <= LAST_PANE; n++) meshes[n].f44 = 1;
    for (s32 n : each(FRAME, OTHER_FRAME)) meshes[n].f44 = 0;
    sleep(10);
    if (!strength) {
        s32 n = chance(500) == YES ? 3 : 4;
        play_sound(n, 0, side_of_x(hero_obj->x));
        burst_at_hand();
        for (s32 step = 1, wait = 16; step < 21; step++) {
            move_panes();
            if (step == 1 || step == 10) play_sound(0x230, 0, side_of_x(hero_obj->x));
            if (step == 10) {
                scene_has_camera = 0;
                hero_waits = 0;
                eye.y = hero_obj->y - eye_height - eye.off_y - (eye.calm_y << 7);
                sleep(10);
            }
            sleep(wait);
            if (wait >= 5) wait--;
        }
        leave();
    }
    places[1].kind &= ~VIEW_AT_FLOOR;
    for (s32 n = FIRST_PANE; n <= LAST_PANE; n++) meshes[n].f44 = 20;
    play_sound(0x1e, 0, side_of_x(hero_obj->x));
    for (int n = 0; n < 6; n++) { burst_at_hand(); self->me->speed = give_or_take(100000); self->me->fall = give_or_take(100000); }
    for (s32 step = 20, wait = 16; step < 55; step++) {
        if (step < 35) move_panes();
        if (step == 20) play_sound(0x230, 0, side_of_x(hero_obj->x));
        if (step == 25) { self->a8 = 2; self->me.at = 1; self->a9 = 3; spawn(ANYBODY, shake_by); }
        if (step == 31) spawn(ANYBODY, dust_of_window);
        if (step == 32) { play_sound(0x232, 0, 0x7f); self->a8 = 1; self->a9 = 4; spawn(ANYBODY, shake_by); }
        if (step >= 31) for (s32 n : each(FRAME, OTHER_FRAME)) move_piece(n);
        if (step == 30) { hold_view(0xa1fd00, -0x1e848); eye_distance = 1100; view_is_kept = 1; }
        sleep(wait);
        if (wait >= 3) wait--;
    }
    wall_there[26] = 0;
    hero->func = AT(leap_out_of_window);
    send(hero, AT(leap_out_of_window));
    leave();
}
TRY_WHEN(strike_window, in_prison() && (any(2) || (hero_obj->x = 0xa11400 + any(4096), hero_obj->flags &= ~MIRRORED, hero->action = 0x200)))
PORT(prison, 80134558) void strike_window(void) {               // when he stands before it and strikes
    enum { BEFORE_IT = 0xa113ff, STRIKES = 0x200 };
    if (hero_obj->flags & MIRRORED || hero_obj->x <= BEFORE_IT || hero->action != STRIKES) return;
    set_speed(hero_obj, 0);
    hero_obj->fall = 0;
    spawn(ANYBODY, hit_window);
    scene_has_camera = 1;
    eye.f34 = 1;
    hero_waits = 1;
    eye.top = eye.bottom = eye.y;
    set_may(hero_obj, NOTHING);
    busy = 1;
}

// ---- the beams, and how he is caught -------------------------------------------------------------------------------------------------
enum { BEAMS = 2, FLICKERS = 1000 };
TABLE(s16, beams, 0x80136a5c, BEAMS);                           // pieces: of light, and what they come from
TABLE(s16, beam_posts, 0x80136a60, BEAMS);
TABLE(s16, beam_is_off, 0x80136ac8, 3);
NOT_TRIED(prison, 80134644, it goes on until the hero is through)
PORT(prison, 80134644) void let_beam_flicker(void) {            // a process: a0 which
    static const u8 waits[] = {5, 10, 10, 20, 10, 120, 5, 10, 10, 20, 120};
    for (beam_is_off[self->a0] = 1; beam_is_off[self->a0];) {
        s32 by = FLICKERS;
        for (u8 wait : waits) { meshes[beams[self->a0]].place.t[1] += by; by = -by; sleep(wait); }
        meshes[beams[self->a0]].place.t[1] += by;
    }
    leave();
}
struct catcher { ptr<obj> o; u32 script; s16 wait; };           // a guard, and when he strikes again: 1 now, 2 he goes back
NOT_TRIED(prison, 80134a68, its file belongs to a scene)
PORT(prison, 80134a68) void beat_him_down(void) {               // two guards come from both sides. a0: the process that is told
    enum { COLOURS = 0x1b7e0, STANDS = 0, STRIKES = 18, WALKS = 40, RIGHT_AT = 0x44a1e8, LEFT_AT = 0x412fe8, WALK = 80000, STOPS_AT = 0x8d00,
        BLOOD = 0x6400, LONG = 30 };
    proc *told = at_address<proc>(self->a0);
    s16 palette = share_palette(U32(GUARDS_FILE) + COLOURS, 256, 0);
    auto script = [](s32 n) { return U32(GUARDS_FILE) + table<u32>(U32(GUARDS_FILE))[n]; };
    catcher two[2];
    for (s32 n = 0; n < 2; n++) {
        s32 *file = at_address<s32>(U32(GUARDS_FILE));
        obj *o = new_object(file + WALKS, 0, file, 1);
        self->script.at = script(WALKS);
        o->slot = n ? 34 : 33;
        o->palette = palette - 128;
        o->flags = n ? STAYS_UPRIGHT : STAYS_UPRIGHT | MIRRORED;
        o->look = SHOWN | HAS_SHADOW | HIDDEN;
        o->x = n ? LEFT_AT : RIGHT_AT;
        o->y = 0xc000;
        o->depth = fighters_depth;
        o->height = FEET;
        find_floor_below(o);
        insert(o, &scene);
        play(o);
        two[n].o = o;
        two[n].script = self->script.at;
    }
    u32 stands = 0, strikes = 0;
    s32 ends_in = 0;
    enum { WAIT, BEGIN, BEAT } now_ = WAIT;
    for (;; sleep(4)) {
        if (ends_in > 0 && !--ends_in) {
            self->a0 = 1;
            loaded = 0;
            keeps_health = 1;
            stage = 5;
            S16(0x800d81d0) = hero->health;
            next_stage();
        }
        if (two[0].o->look & HIDDEN && !hero_obj->speed) {
            for (auto &g : two) g.o->look &= ~HIDDEN;
            two[1].o->speed = WALK;
            two[0].o->speed = -WALK;
        }
        if (two[0].o->speed && hero_obj->x + STOPS_AT >= two[0].o->x) {
            for (auto &g : two) g.o->speed = 0;
            two[0].script = two[1].script = stands = script(STANDS);
            now_ = BEGIN;
        }
        if (now_ == BEGIN) {
            now_ = BEAT;
            ends_in = LONG;
            two[0].wait = 1;
            two[0].script = strikes = script(STRIKES);
            two[1].wait = dice(10) * 2 + 1;
        }
        for (s32 n = 0; n < 2; n++) {
            catcher &g = two[n];
            self->script.at = g.script;
            play(g.o);
            if (now_ == BEAT && g.wait >= 3) { if ((g.wait -= 2) == 1) self->script.at = strikes; }
            else if (now_ == BEAT && !*self->script) {
                if (g.wait == 1) {
                    g.wait = 2;
                    self->script++;
                    told->a0 = 1;
                    g.script = self->script.at;
                    self->script.at = n ? YES : NO;
                    self->a8 = g.o->x + (n ? BLOOD : -BLOOD);
                    self->a9 = g.o->y + 0xa000;
                    self->a0 = hero_obj->z;
                    spawn(ANYBODY, bleed_out)->me.at = hero.at;       // the wrong one
                    self->script.at = g.script;
                    one_sound(3, 2);
                    play_one_voice(6, 2, 0, my_side(), hero->me->chr);
                } else { g.wait = dice(10) * 2 + 1; self->script.at = stands; }
            }
            g.script = self->script.at;
        }
    }
}
NOT_TRIED(prison, 801350bc, it never ends)
PORT(prison, 801350bc) void only_animate(void) { for (;;) { animate(); sleep(2); } }
NOT_TRIED(prison, 801350ec, it is the end of the stage)
PORT(prison, 801350ec) void be_caught(void) {
    enum { CORRIDOR = 0x3a42ff, SONG = 0x232, IS_BEATEN = 30 };
    while (hero_obj->x <= CORRIDOR || hero->in_air || !stands_or_walks()) sleep(2);
    stop_channel(1);
    play_song(SONG);
    set_may(hero_obj, NOTHING);
    busy = 1;
    send(hero, AT(only_animate));
    self->a0 = self.at;
    spawn(ANYBODY, show_guard_far_away);
    spawn(ANYBODY, beat_him_down);
    if (hero_obj->flags & MIRRORED) { hero_plays(3, 1); sleep(8); }
    hero->action = 0x30e;
    hero_plays(RUNS_ON, 2);
    set_speed(hero_obj, 0x90000);
    eye.pace_step = 64;
    while (self->a0) sleep(2);
    set_speed(hero_obj, 0);
    self->script.at = YES;
    at_place(hero_obj);
    play_voice(16, 0, side_of_x(hero_obj->x), hero->me->chr);
    play_one_voice(6, 2, 0, side_of_x(hero_obj->x), hero->me->chr);
    spawn(ANYBODY, bleed_out)->me = hero_obj;
    hero_plays(IS_BEATEN, 2);
    while (*hero->script) sleep(2);
    play_sound(0x122, 0, 0x40);
    hero->rate = 1;
    hero->rate_left = 1;
    hero->script++;
    eye.pace_step = 64;
    for (;;) sleep(2);
}
static bool touches_beam(s32 n, obj *o) {
    s32 x = meshes[beam_posts[n]].place.t[0] << 8;
    return right_edge(o) >= x && x >= left_edge(o);
}
static bool any_foe(void) { return find_process(2, 0xffff) || find_process(3, 0xffff); }
NOT_TRIED(prison, 80135490, it never ends)
PORT(prison, 80135490) void work_beams(void) {                  // a process that has their pictures
    enum { PICTURES = 10, HUMS = 48, SEEN_FROM = 1500, MIDDLE = 500, FAR = 400000, GUARDS = 8, THROWN = 0x3e800, HEARD = 128 };
    enum { NOBODY, THEY_COME, THEY_ARE_GONE = -1 };             // the last guards before them
    on_stack<ptr<moving_image>[PICTURES]> images;
    on_stack<request> hum;
    s16 foe_hit[2] = {}, hero_hit = 0, guards = NOBODY;         // by which beam, 1 or 2, so that it hurts once
    u16 hurt = (difficulty + 2) * 4;
    auto quiet = [&] { hum->loud = 0; hum->side = 0; };
    hum->which = 0;
    play_kept_sound(0x116, HUMS, 0, hum);
    quiet();
    change_tune(HUMS, (request *)hum);
    walls[27].x += 216;
    walls[28].x -= 40;
    list_images((ptr<const moving_image> *)*images);
    for (s16 &off : beam_is_off) off = 0;
    s32 home_y = meshes[beams[0]].place.t[1], picture = -1;
    const s32 *first_post = meshes[beam_posts[0]].place.t;
    for (bool draws = true;; sleep(2)) {
        s32 x = hero_obj->x >> 8;
        if (absolute(x - MIDDLE - first_post[0]) > SEEN_FROM) {
            if (hum->loud) { quiet(); change_tune(HUMS, (request *)hum); }
            continue;
        }
        s32 least = FAR, nearest = 0;
        for (s32 n = 0; n < BEAMS; n++) { s32 away = absolute(meshes[beams[n]].place.t[0] - x); if (away < least) { least = away; nearest = n; } }
        if (meshes[beams[nearest]].place.t[1] != home_y) quiet();
        else {
            least >>= 2;
            hum->loud = least >= HEARD ? 0 : HEARD - 1 - least;
            hum->side = side_of_place(meshes[beams[nearest]].place.t[0]);
        }
        change_tune(HUMS, (request *)hum);
        if (draws) { if (++picture >= PICTURES) picture = 0; send_one_image((*images)[picture]); }
        draws = !draws;
        if (!standings[GUARDS].left && standings[GUARDS].now <= 0) {
            if (guards == NOBODY && any_foe()) guards = THEY_COME;
            for (s32 n = 0; n < BEAMS; n++) {
                s32 post = meshes[beam_posts[n]].place.t[0];
                x = hero_obj->x >> 8;
                if (beam_is_off[n]) {
                    if (post >= x) continue;
                    beam_is_off[n] = 0;
                    if (!n) { wall_there[27] = 1; opened_doors = 16; }
                } else if (x < post) {
                    if (n) {
                        if (!guards || any_foe()) continue;
                        guards = NOBODY;
                        if (x < first_post[0]) continue;
                        guards = THEY_ARE_GONE;
                        wall_there[28] = 0;
                        spawn(ANYBODY, be_caught);
                    }
                    self->a0 = n;
                    spawn(ANYBODY, let_beam_flicker);
                    if (!n) { wall_there[27] = 0; walls[27].x -= 176; }
                }
            }
        }
        for (s16 n = 0; n < BEAMS; n++) {
            auto hit = [&](proc *p, s16 &by, s32 thrown_from, bool could = true) {
                if (!could || meshes[beams[n]].place.t[1] != home_y || !touches_beam(n, p->me)) { if (by == n + 1) by = 0; return; }
                if (by) return;
                by = n + 1;
                sound_from_piece(0x117, beam_posts[n]);
                take_health(p, &hurt);
                p->a8 = guards != THEY_COME ? thrown_from << 8 : p->me->x + (n ? THROWN : -THROWN);
                p->func = AT(be_cut_by_spikes);
                make_do(AT(be_cut_by_spikes), p);
            };
            for (s32 i = 0; i < 2; i++) {
                proc *p = find_process(2 + i, 0xffff);
                if (p && p != in_pieces && p->action != BURNS && p->action != DEAD_STILL) hit(p, foe_hit[i], p->me->x + 1000);
            }
            hit(hero, hero_hit, meshes[beam_posts[n]].place.t[0], hero->action != DEAD_STILL && hero->action != FALLEN);
        }
    }
}

// ---- the camera at some places -----------------------------------------------------------------------------------------------------------
GLOBAL(u8, zoom_runs, 0x80136ac5);
GLOBAL(s16, giant_is_awaited, 0x80136ace);
static s32 at_first_view(void) { return 512; }
LIMITS(prison, 80135db0, 0: 0..23)
PORT(prison, 80135db0) s32 hero_is_in(s32 place) { return places[place].there && is_in(places[place], hero_obj); }
NOT_TRIED(prison, 80135e48, it waits for the hero)
PORT(prison, 80135e48) void look_from_farther(void) {           // a process: a0 the place, a1 how far
    s32 place = self->a0, far_ = self->a1, part = 0;
    auto change = [&](s32 by) {
        part += by;
        if (part > 255) part = 255;
        if (part < 0) part = 0;
        eye_distance = ((256 - part) * at_first_view() + part * far_) >> 8;
        sleep(2);
    };
    while (hero_is_in(place) && !view_is_kept) {
        while (hero_is_in(place) && !view_is_kept) change(16);
        while (!hero_is_in(place) && eye_distance != at_first_view() && !view_is_kept) change(-16);
    }
    if (!hero_is_in(place) && !view_is_kept) eye_distance = at_first_view();
    zoom_runs = 0;
    leave();
}
NOT_TRIED(prison, 80135fe8, it waits for the hero)
PORT(prison, 80135fe8) void show_giant_behind_bars(void) {      // as long as he is there and it does not fight
    enum { ARENA_VIEW = 21, HE_STANDS_AT = 0x8e8000, FAR_AWAY = 0x186a000 };
    giant_is_awaited = 1;
    giant_obj->x = HE_STANDS_AT;
    const spot &s = places[ARENA_VIEW];
    while (hero_is_in(ARENA_VIEW) || (s.x + (s.w >> 1)) << 8 < hero_obj->x) {
        if (guard_fights) leave();
        sleep(8);
    }
    giant_is_awaited = 0;
    giant_obj->x = FAR_AWAY;
    leave();
}
PORT(prison, 801360ac) void change_view_of_arena(void) { for (s32 n : each(21, 22)) places[n].there ^= 1; }
TRY_WHEN(view_of_place, in_prison())
LIMITS(prison, 801360d4, 0: 18..24)
PORT(prison, 801360d4) void view_of_place(s32 n) {
    enum { HALL = 20, ARENA_VIEW, OTHER_VIEW, WINDOW_VIEW };
    if (zoom_runs || view_is_kept) return;
    zoom_runs = 1;
    self->a0 = n;
    if (n < HALL || n > WINDOW_VIEW) return;
    if (n == ARENA_VIEW && !giant_is_awaited && stage < 9) { giant_is_awaited = 1; spawn(ANYBODY, show_giant_behind_bars); }
    self->a1 = n == HALL ? 1024 : n == WINDOW_VIEW ? 800 : 600;
    spawn(ANYBODY, look_from_farther);
}
NOT_TRIED(prison, 801361cc, it never ends)
PORT(prison, 801361cc) void watch_prison(void) {
    giant_is_awaited = 0;
    zoom_runs = 0;
    view_is_kept = 0;
    watch_places_with(0x80136a64);
}
TRY_WHEN(fall_far_in_prison, in_prison())
LIMITS(prison, 80136474, 0: -2..28)
PORT(prison, 80136474) void fall_far_in_prison(s32 n) { falls_sooner(n, *at_address<u16>(0x80136a88), *at_address<s16>(0x80136a8a)); }

NOT_TRIED(prison, 80131dc0, it needs a level that begins. port.py compare goes through it)
PORT(prison, 80131dc0) void begin_in_prison(void) {
    opened_doors = 0;
    everything_there();
    for (s32 n = 0; n < mesh_count; n++) if (meshes[n].frame_count > 0) self->a8 = n;
    wall_there[31] = wall_there[30] = 0;
    if (prison_scene) { hero_obj->look |= HIDDEN; spawn(ANYBODY, be_brought_here); }
    else spawn(PLACER, place_foes);
    auto second_is_shut = [] { walls[17].x -= 101; places[5].there = 1; };
    switch (stage) {
    case 1: start_door(FIRST_DOOR, 10, 2); break;
    case 2:
        start_door(SECOND_DOOR, 17, 4);
        wall_there[10] = 0;
        places[2].there = 0;
        meshes[FIRST_DOOR].place.t[2] += WAY;
        opened_doors = 2;
        break;
    case 3: start_door(THIRD_DOOR, 18, 6); opened_doors = 4; second_is_shut(); break;
    case 4:
        second_is_shut();
        wall_there[18] = 0;
        places[6].there = 0;
        opened_doors = 8;
        meshes[THIRD_DOOR].place.t[2] += WAY;
        break;
    case 5: start_door(LAST_DOOR, 20, 9); opened_doors = other_prison ? 0x20 : 0; break;
    }
    spawn(ANYBODY, watch_prison);
    spawn(ANYBODY, swing_pieces);
    spawn(ANYBODY, start_crushers);
    for (s16 &slot : button_slot) slot = reserve_slot(27, 26);
    for (u32 l : all_lifts) { self->a0 = l; spawn(0x56, work_lift_of_prison); }
    self->a0 = 10;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
    if (stage >= 5 && stage < 10) spawn(ANYBODY, wait_for_first_giant);
}
