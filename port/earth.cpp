// The Earth level: a ceiling that comes down, gates, columns that crush or throw, trapdoors, and the stone that hangs over the
// giant. Its spirits are in stone_spirits.cpp, the giant in stone_giant.cpp.
#include "dust.h"
#include "giants.h"
#include "specials.h"

TRY_AS(1, 1)

GLOBAL(u8, stone_is_down, 0x8013996c);                          // for good
TABLE(s16, lids, 0x80139dc0, 4);                                // pieces, over the pit to the hidden place
TABLE(s16, trapdoors, 0x80139dc8, 11);                          // floors. 0 ends them
GLOBAL(s32, last_fall, 0x8013a220);
TABLE(s16, column_steps, 0x8013a224, 29);
GLOBAL(s16, falls_so_long, 0x8013a25e);
GLOBAL(s16, trapdoors_work, 0x8013a260);
GLOBAL(s16, was_in_hidden_place, 0x8013a264);
GLOBAL(s32, stone_lies_at, 0x8013a26c);
GLOBAL(s32, falls_on, 0x8013a270);                              // through one trapdoor after the other
GLOBAL(s32, trap_x, 0x8013a274);                                // the trapdoor he falls through. 0: he is through
GLOBAL(s32, trap_y, 0x8013a278);
GLOBAL(s16, spirits, 0x8013a27c);
GLOBAL(s32, lids_are_shut, 0x8013a280);
GLOBAL(u32, spirits_file, 0x800d7ec0);
GLOBAL(u32, foes_file, 0x800d7f90);
enum : u32 { SPIKES = 0x8013a078, OTHER_SPIKES = 0x8013a0a4, SHIELD_DUST = 0x8013a0e4, DEATH_DUST = 0x8013a164, SPARKLES = 0x801302f0 };
enum { DEAD_STILL = 0x502, STANDS = 0x303, LEAPS = 0x308, SPIKE_MOVERS = 0x53, ROPE_SWINGS = 0x180, FAR_BELOW = 0x186a0, CELLAR = 20 };
enum { HANGING = 800, STONE = 221, STONE_FLOOR = 11, GATE = 1034, FIRST_GATE = 912, GATE_WALL = 32, FIRST_GATE_WALL = 14 };
static bool in_earth(void) { return has_code_of("earth"); }
static s32 head_of(obj *o) { return (top_edge(o) >> 8) - o->height * 2; }                      // whole dots
static void shake_ground(s32 times, s32 strength) { self->a8 = times; self->a9 = strength; spawn(ANYBODY, shake_by); }
static void sound_from_piece(s32 n, s32 piece) { play_sound(n, 0, side_of_place(meshes[piece].place.t[0])); }
static void piece_at_home(s32 piece) { mesh &m = meshes[piece]; m.f44 = 0; memcpy(m.f0c, m.place.t, sizeof m.f0c); }
static s32 cellar_view(void) { return (floors[CELLAR].y << 8) - eye_height; }

// A sound that goes on while a piece moves
static request &moving_sound(void) { return *at_address<request>(SPARKLES); }
enum { MOVES = 10, STONE_MOVES = 11 };                          // which: to change and stop it
static void begin_moving_sound(s32 piece) {
    moving_sound().which = 0;
    play_kept_sound(0xa7, MOVES, side_of_place(meshes[piece].place.t[0]), &moving_sound());
}
static void moving_sound_from(s32 piece) {
    moving_sound().side = side_of_place(meshes[piece].place.t[0]);
    change_tune(MOVES, &moving_sound());
}

// ---- what happens at the places ------------------------------------------------------------------------------------------------
PORT(earth, 801342f8) void at_ceilings_lock(void) { at_lock = 1; }
PORT(earth, 8013430c) void at_lids_lock(void) { at_lock = 2; }
PORT(earth, 80134320) void at_last_lock(void) { at_lock = 4; }
NOT_TRIED(earth, 80134334, it never ends)
PORT(earth, 80134334) void watch_earth(void) { last_fall = 0; watch_places_with(0x8013a1f4); }
TRY_WHEN(fall_in_earth, in_earth())
LIMITS(earth, 801395a8, 0: -2..28)
PORT(earth, 801395a8) void fall_in_earth(s32 n) {
    if (falls_to_his_death(n, last_fall, falls_so_long)) places[13].there = places[7].there = 0;
}
TRY_WHEN(find_in_earth, in_earth())
LIMITS(earth, 801396f8, 0: 0..1, 1: 0..12)
PORT(earth, 801396f8) void find_in_earth(s32 how, s32 which) {
    enum { CHECKPOINT, STONES_KEY, HIDDEN_ONE };
    if (how) return;
    if (which == CHECKPOINT) { spawn(ANYBODY, show_checkpoint); stage = 2; }
    if (which == STONES_KEY) stone_is_down = 1;
    if (which == HIDDEN_ONE) was_in_hidden_place = 1;
    take_thing(which + 17);
    play_sound(0x3b, 0, side_of_x(self->me->x));
}
LIMITS(earth, 80139930, 1: 0..3)
PORT(earth, 80139930) void find_icon_in_earth(s32, s32 which) { play_sound(0x3b, 0, 0x40); take_thing(which + 44); }
PORT(earth, 801342c4) void forget_finds(void) {
    find *finds = table<find>(0x80139970);
    for (s32 n = 0; n < 23; n++) finds[n].taken = 0;
    opened = 0;
    was_in_hidden_place = 0;
}
TRY_WHEN(flash_from_sparks, in_earth() && has_file(OWN) && (self->a0 = any(4), self->a1 = hero_obj.at, true))
PORT(earth, 801397a8) void flash_from_sparks(void) { flash_in(0x4488, 0x450c); }

// ---- spikes in the shaft with the rope ----------------------------------------------------------------------------------------
static void push_spikes(const mesh &m, s32 by) { for (s32 n = 0; n < m.count; n++) m.faces[n].at[0].x += by; }
static void draw_in_spikes(const mesh &m) { for (s32 n = 0; n < m.count; n++) m.faces[n].at[0].x = 42; }
static void start_spikes(void) {
    self->a8 = SPIKES;
    self->a9 = 0;
    spawn(SPIKE_MOVERS, work_shaft_spikes);
    self->a8 = OTHER_SPIKES;
    self->a9 = 60;
    spawn(SPIKE_MOVERS, work_shaft_spikes);
}
NOT_TRIED(earth, 8013496c, it goes on as the hero)
PORT(earth, 8013496c) void be_cut_on_rope(void) {
    sound_of_fall();
    self->glow->look |= HIDDEN;
    set_script(0, 48);
    for (int n = 0; n < 3; n++) { play(hero_obj); sleep(4); }
    set_script(0, 40);
    self->script += 4;
    set_rate(2);
    self->f3dc = 1;
    become(hero_control);
}
static bool spikes_reach(s32 piece, s32 feet) {                 // the wall they come out of is before him
    enum { REACH = 500, HIGH = 205 };
    const s32 *at = meshes[piece].place.t;
    s32 x = hero_obj->x >> 8;
    if (!hero->on_rope || (u32)(feet - at[1] - 22) >= HIGH || absolute(at[0] - x) >= REACH) return false;
    return hero_obj->flags & MIRRORED ? x < at[0] : at[0] < x;
}
NOT_TRIED(earth, 80134aa4, it never ends)
PORT(earth, 80134aa4) void work_shaft_spikes(void) {            // a process: a8 a list of pieces, which share their corners, a9 when it begins
    enum { HARD = 3, OUT_FOR = 60 };
    const s16 *all = table<s16>(self->a8);
    self->me = hero_obj;
    const mesh &m = meshes[all[0]];
    draw_in_spikes(m);
    if (difficulty < HARD) leave();
    if (self->a9) sleep(self->a9);
    for (;;) {
        for (int n = 0; n < 3; n++) { push_spikes(m, 48); sleep(1); }
        u16 hurt = (difficulty + 2) * 13 >> 2;
        for (s32 n = 0; n < OUT_FOR && hurt; n++) {
            for (const s16 *piece = all; hurt && *piece; piece++) {
                s32 y = meshes[*piece].place.t[1];
                if (!spikes_reach(*piece, (bottom_edge(hero_obj) >> 8) - hero_obj->height * 2)) continue;
                take_health(hero, &hurt);
                hurt = 0;
                sound(0xa3);
                self->script.at = hero_obj->flags & MIRRORED ? NO : YES;
                self->a9 = (y + 216) << 8;
                self->a8 = hero_obj->x;
                self->a0 = hero_obj->z;
                spawn(ANYBODY, bleed_out)->me = hero_obj;
                if (!hero->health) {
                    let_go(hero);
                    hero_obj->gravity = 0x7851;
                    hero_obj->fall = 0;
                    hero->a8 = -1;
                    hero->func = AT(fall_to_death);
                    send(hero, AT(fall_to_death));
                    leave();
                }
                hero->func = AT(be_cut_on_rope);
                send(hero, AT(be_cut_on_rope));
            }
            sleep(1);
        }
        for (int n = 0; n < 9; n++) { push_spikes(m, -16); sleep(1); }
        sleep(150);
    }
}

// ---- the ceiling that comes down, and the first gate --------------------------------------------------------------------------------
enum { CEILING = 84, ITS_BACK = 218, HALF_CEILING = 174, ITS_EDGE = 103 };                    // pieces. In dots
static bool under(const mesh &m, s32 left, s32 right) { return left < (m.place.t[0] + HALF_CEILING) << 8 && (m.place.t[0] - HALF_CEILING) << 8 < right; }
static void push_down(const mesh &m, s32 top) {
    hero_obj->was_y = hero_obj->y;
    hero_obj->y += m.place.t[1] - (top - ITS_EDGE);
    if (hero_obj->fall < 0) hero_obj->fall = 0;
}
static void lower_ceiling(s32 by) {
    meshes[CEILING].place.t[1] += by;
    meshes[ITS_BACK].place.t[1] += by;
    walls[20].y += by;
    walls[34].y += by;
}
static void after_ceiling(void) {                               // the rope is out of reach now
    enum { UP = 0x1356 };
    kill_all(ROPE_SWINGS, 0xffff);
    ropes[0].points[1].y -= UP;
    self->a8 = 0;
    self->a9 = guest_of(&drawn_ropes[0]);
    spawn(ROPE_SWINGS, swing_rope);
    spawn(ANYBODY, work_other_locks);
    leave();
}
static void behind_first_gate(void) {
    walls[FIRST_GATE_WALL].x = 880;
    meshes[CEILING].band = meshes[913].band + 1;
}
static void crush_under_ceiling(s32 turn, s32 room) {           // he is on the floor, and the ceiling is lower than his head
    enum { LOW = 67, LOWER = 82, HE_DIES = 0x432 };
    s32 half = room >> 1;
    hero->a8 = half < LOW ? 2 : half < LOWER ? 3 : 1;
    send(hero, AT(be_squeezed));
    if (turn == 0x414 || turn == 0x421) play_sound(0xb8, 0, 0x3f);
    if (turn == 0x42e) play_sound(0xb7, 0, 0x3f);
    if (turn != HE_DIES) return;
    play_sound(0x1a, 0, 0x3f);
    hero->health = 0;
    hero->action = DEAD_STILL;
    hero_obj->look |= HIDDEN;
    set_may(hero_obj, NOTHING);
    busy = 1;
}
NOT_TRIED(earth, 80134f2c, it waits for the hero)
PORT(earth, 80134f2c) void work_ceiling(void) {
    enum { WAY = 0x14ff, TURNS = 0x433, NO_WAY_OUT = 0x3f0, LOWEST = 0x73, FLOOR = 13 };
    const mesh &m = meshes[CEILING];
    meshes[FIRST_GATE].f44 = 0;
    move_piece(FIRST_GATE);
    if (stage >= 3) {
        behind_first_gate();
        places[1].there = places[16].there = 1;
        lower_ceiling(WAY);
        meshes[188].place.t[1] = meshes[219].place.t[1] = LOWEST;
        sleep(4);
        after_ceiling();
    }
    wall_there[34] = 0;
    for (; !hero->on_rope || head_of(hero_obj) < 0; sleep(1)) {
        if (hero->on_rope || !under(m, left_edge(hero_obj), right_edge(hero_obj))) continue;
        s32 top = head_of(hero_obj);
        if (top < m.place.t[1] + ITS_EDGE && hero->in_air) push_down(m, top);
    }
    start_spikes();
    spawn(ANYBODY, open_first_gate);
    begin_moving_sound(CEILING);
    for (s32 turn = 0; turn < TURNS && !(opened & 1); turn++) {
        lower_ceiling(5);
        moving_sound_from(CEILING);
        if (!hero->on_rope && under(m, left_edge(hero_obj), right_edge(hero_obj))) {
            s32 top = head_of(hero_obj);
            if (top < m.place.t[1] + ITS_EDGE && (hero->in_air || hero_obj->grip < 0)) {
                if (hero_obj->grip < 0) {
                    floors[absolute(hero_obj->grip) - 1].kind &= ~0x800;
                    hero_obj->grip = 0;
                }
                push_down(m, top);
                s32 floor_y = floors[FLOOR].y << 8;
                if (floor_y < hero_obj->y) {
                    hero_obj->y = hero->ground = floor_y;
                    hero->in_air = 0;
                    stop(hero_obj);
                }
                top = head_of(hero_obj);
            }
            if (turn == NO_WAY_OUT) wall_there[20] = 0;
            s32 floor_y = floors[FLOOR].y;
            if (hero_obj->y == floor_y << 8 && top < m.place.t[1] + ITS_EDGE) crush_under_ceiling(turn, floor_y - ITS_EDGE - m.place.t[1]);
        }
        sleep(1);
    }
    stop_channel(MOVES);
    if (!(opened & 1)) { sound_from_piece(0xa8, CEILING); shake_ground(1, 2); }
    meshes[188].place.t[1] = meshes[219].place.t[1] = LOWEST;
    if (hero->action == DEAD_STILL) lose_life();
    after_ceiling();
}
NOT_TRIED(earth, 80137af4, it waits for the hero)
PORT(earth, 80137af4) void open_first_gate(void) {              // he goes through by himself, and it shuts behind him
    enum { BEHIND_IT = 0x48dff, UP = 21, HIGH_ENOUGH = 6, OPENS_ASIDE = 10, WALKS_AT = 0x2ecc0 };
    meshes[FIRST_GATE].f44 = 0;
    move_piece(FIRST_GATE);
    while (!(opened & 1)) sleep(2);
    hero_waits = 1;
    hero->f3dc = 0x16;
    send(hero, AT(hero_control));
    busy = 1;
    set_may(hero_obj, NOTHING);
    kill_all(SPIKE_MOVERS, 0xffff);
    kill_all(PLACER, 0xffff);
    wall &w = walls[FIRST_GATE_WALL];
    s32 y = w.y;
    sound_from_piece(0xca, FIRST_GATE);
    auto stand_still = [] { hero_plays(0, 3); set_speed(hero_obj, 0); };
    bool has_walked = false;
    for (s32 n = 1; n < last_place(FIRST_GATE); n++) {
        s32 at = move_piece(FIRST_GATE);
        if (at < UP) w.x += OPENS_ASIDE;
        if (at == UP) { w.x -= OPENS_ASIDE * 20; w.y -= 287; }
        if (at >= HIGH_ENOUGH && !has_walked && hero->action == STANDS) {
            if (hero_obj->flags & MIRRORED) { hero_plays(3, 1); sleep(8); }
            hero_plays(1, 3);
            has_walked = true;
            set_speed(hero_obj, WALKS_AT);
        }
        if (hero_obj->x > BEHIND_IT) { stand_still(); has_walked = true; }
        sleep(4);
    }
    if (hero_obj->speed) {
        while (hero_obj->x <= BEHIND_IT) sleep(2);
        stand_still();
    }
    w.y = y;
    behind_first_gate();
    sound_from_piece(0xca, FIRST_GATE);
    for (s32 n = 1; n < last_place(FIRST_GATE); n++) { move_piece_back(FIRST_GATE); sleep(4); }
    busy = 0;
    hero_waits = 0;
    places[16].there = 1;
    spawn(PLACER, place_foes);
    stage = 3;
    spawn(ANYBODY, show_checkpoint);
    eye.pace = 0;
    places[1].there = 1;
    leave();
}

// ---- the gate before the giant, and the stone over him ----------------------------------------------------------------------------------
enum { GATE_AT = 0x1b2777 };                                    // x
PORT(earth, 80133500) s32 hero_beside_stone(void) { return absolute((hero_obj->y >> 8) - floors[STONE_FLOOR].y) < 100; }
NOT_TRIED(earth, 80132f38, it never ends)
PORT(earth, 80132f38) void stand_and_wait(void) { stop(self->me); stand(); for (;;) { sleep(1); animate(); } }
NOT_TRIED(earth, 80133534, it waits for the hero)
PORT(earth, 80133534) void look_up_again(void) {                // when he is down from the ledge
    enum { LEDGE = 0xf0000 };
    while (hero_obj->y <= LEDGE) sleep(2);
    eye.pace_step = 32;
    places[9].there = 1;
    leave();
}
NOT_TRIED(earth, 801335bc, it never ends)
PORT(earth, 801335bc) void bob_up_and_down(void) {
    enum { FASTEST = 0xc800 };
    self->me->fall = 0;
    self->me->gravity = 0x1400;
    for (;; sleep(2)) {
        self->me->fall += self->me->gravity;
        if (absolute(self->me->fall) == FASTEST) self->me->gravity = -self->me->gravity;
    }
}
NOT_TRIED(earth, 80132f84, it waits for the hero)
PORT(earth, 80132f84) void work_gate(void) {                    // it opens when the spirits are gone, and shuts behind him
    enum { UP = 18, OPENS_ASIDE = 5, SONG = 0x21d };
    piece_at_home(GATE);
    if (stage != 4) {
        move_piece_like(GATE, FIRST_GATE);
        do sleep(4); while (spirits);
        sleep(120);
        wall &w = walls[GATE_WALL];
        s32 x = w.x, y = w.y, at = 0;
        sound_from_piece(0xca, GATE);
        for (s32 n = 1; n < last_place(FIRST_GATE); n++) {
            at = move_piece_like(GATE, FIRST_GATE);
            if (at < UP) w.x += OPENS_ASIDE;
            if (at == UP) { w.x -= OPENS_ASIDE * 18; w.y -= 287; }
            sleep(4);
        }
        while (hero_obj->x <= GATE_AT || !stands_or_walks()) sleep(2);
        stop_hero();
        sound_from_piece(0xca, GATE);
        while (at >= 2) { at = move_piece_back_like(GATE, FIRST_GATE); sleep(2); }
        shake_ground(1, 1);
        busy = 0;
        hero_waits = 0;
        w.x = x;
        w.y = y;
    }
    stop_channel(1);
    play_song(SONG);
    spawn(ANYBODY, wake_giant);
    spawn(ANYBODY, work_stone);
    places[12].there = 1;
    leave();
}
NOT_TRIED(earth, 80133334, it waits for the hero)
PORT(earth, 80133334) void open_gate_again(void) {              // the giant is dead
    enum { OUT_OF_THE_WAY = 0xde1 };
    stage = 5;
    spawn(ANYBODY, show_checkpoint);
    while (hero_obj->x > GATE_AT + 1 || !stands_or_walks()) sleep(2);
    set_may(hero_obj, NOTHING);
    busy = 1;
    send(hero, AT(stand_and_wait));
    sound_from_piece(0xca, GATE);
    for (s32 n = 1; n < last_place(FIRST_GATE); n++) { move_piece_like(GATE, FIRST_GATE); sleep(4); }
    set_may(hero_obj, MAY_STANDING);
    busy = 0;
    hero->f3dc = 1;
    send(hero, AT(hero_control));
    walls[GATE_WALL].y = OUT_OF_THE_WAY;
}
static void move_stone(s32 by) {
    for (s32 n : each(222, 223, 224, STONE)) meshes[n].place.t[1] += by;
    floors[STONE_FLOOR].y += by;
    for (s32 n : each(46, 33, 47)) walls[n].y += by;
}
static void camera_on_ledge(void) {
    enum { LEDGE_VIEW = 0xe6c00 };
    eye.y = eye.bottom = eye.top = LEDGE_VIEW;
    eye_height = 0x9400;
    scene_has_camera = 0;
    eye.limited = 0;
    eye.f34 = 1;
    eye_distance = 512;
}
NOT_TRIED(earth, 8013366c, it never ends)
PORT(earth, 8013366c) void work_stone(void) {                   // a lever on the ledge lets it down, and it goes up again by itself
    enum { LEVER_AT = 0x2309c6, PULLS = 0x30c, COLOURS = 0x116c, NEAR_STONE = 0x1a37, CAMERA_BACK = 90 };
    TABLE(s16, hanging_piece, 0x800d7d84, 1);
    *hanging_piece = STONE;
    for (s32 n : each(46, 33, 47)) { walls[n].y += 8; walls[n].h -= 8; }
    walls[33].w -= 76;
    s16 palette = new_palette(U32(OWN) + COLOURS, 256);
    s32 *own = at_address<s32>(U32(OWN));
    s32 slot = reserve_slot(22, 23);
    new_object(own + 6, 0, own, 1);
    auto lever_from_start = [] { self->script.at = U32(OWN) + table<u32>(U32(OWN))[6]; };
    self->me->slot = slot;
    self->me->x = 0x238d00;
    self->me->y = 0xf1e00;
    self->me->depth = fighters_depth - 1;
    self->me->height = FEET;
    self->me->flags = 0x40;
    self->me->look = SHOWN;
    self->me->palette = palette - 128;
    lever_from_start();
    insert(self->me, &scene);
    play(self->me);
    ptr<proc> bobbing = spawn(ANYBODY, bob_up_and_down);
    for (;;) {
        lever_from_start();
        play(self->me);
        while (!stone_is_down) {
            bool at_lever = hero_obj->x > LEVER_AT && !(hero_obj->flags & MIRRORED);
            if (at_lever && hero->action == PULLS) break;
            if (at_lever && hero->buttons[0] & 2) { reaching = PULLS; hero->f3dc = 0x16; send(hero, AT(hero_control)); }
            sleep(2);
        }
        play_on(4);
        reaching = 0;
        if (!stone_is_down) {                                   // the camera shows both
            eye.x = eye.right = eye.left = 0x20e1f8;
            scene_has_camera = 1;
            eye.limited = 1;
            eye.bottom = eye.top = 0xd9490;
            eye_distance = 1152;
        }
        play_sound(0xc1, STONE_MOVES, side_of_place(meshes[STONE].place.t[0]));
        const s32 &y = meshes[STONE].place.t[1];
        for (s32 speed = 16; y < stone_lies_at; sleep(2)) {
            if (stone_lies_at < y + speed) speed = stone_lies_at - y;
            move_stone(speed);
            if (giant_stands_under_stone()) break;
            if (!stone_is_down) speed += 4;
        }
        if (stone_is_down) {
            shake_ground(1, 1);
            sound_from_piece(0xbb, STONE);
            take_out(self->me, &scene);
            free_slot(self->me->slot);
            drop_palette(self->me->palette + 128);
            kill(bobbing);
            leave();
        }
        shake_ground(1, 3);
        sound_from_piece(0xbb, STONE);
        if (y == stone_lies_at) { sleep(120); camera_on_ledge(); }
        request &how = moving_sound();
        how.which = 0;
        play_kept_sound(0xc0, STONE_MOVES, 0, &how);
        s32 by = -2;
        for (s32 turn = 0; stone_lies_at - HANGING < y; turn++) {
            if (y + by < stone_lies_at - HANGING) by = stone_lies_at - (y + HANGING);
            move_stone(by);
            if (hero_beside_stone() && places[9].there) {
                places[9].there = 0;
                eye.pace_step = 0x400;
                spawn(ANYBODY, look_up_again);
            }
            if (turn == CAMERA_BACK && scene_has_camera && (!S32(0x800d7670) || giant->health)) camera_on_ledge();
            sleep(2);
            how.side = (meshes[STONE].place.t[0] - (hero_obj->x >> 8)) / 19 + 0x3f;
            how.loud = hero_obj->x >> 8 >= NEAR_STONE ? 100 : 0;
            change_tune(STONE_MOVES, &how);
        }
        stop_channel(STONE_MOVES);
        play_on(4);
    }
}

// ---- the lids over the pit, and the gate at the end ------------------------------------------------------------------------------------
enum { SECOND_CEILING = 210, ITS_OTHER_SIDE = 220, LAST_GATE = 916, LAST_GATE_TOO, PIT = 11 };        // pieces, a place
static void raise_second_ceiling(s32 by) { meshes[SECOND_CEILING].place.t[1] -= by; meshes[ITS_OTHER_SIDE].place.t[1] -= by; }
static void open_lids(s32 pause) { for (s32 n = 0; n < 15; n++) { for (s32 lid : lids) move_piece(lid); if (pause) sleep(pause); } }
static void way_out_is_there(void) {
    enum { SHUT = -0xe80 };
    wall_there[19] = 0;
    floor_there[41] = 1;
    meshes[LAST_GATE].place.t[1] = meshes[LAST_GATE_TOO].place.t[1] = SHUT;
}
NOT_TRIED(earth, 801357a4, it waits for the hero)
PORT(earth, 801357a4) void work_other_locks(void) {
    enum { UP = 5000, AT_WAY_OUT = 0x1933, ON_ITS_FLOOR = -0xd80, OUT_OF_THE_WAY = 0xde1 };
    const mesh &second = meshes[SECOND_CEILING];
    if (stage >= 5) {
        piece_at_home(GATE);
        move_piece_back_like(GATE, FIRST_GATE);
        walls[GATE_WALL].y = OUT_OF_THE_WAY;
        places[12].there = 1;
        if (!stone_is_down) spawn(ANYBODY, work_stone);
    }
    raise_second_ceiling(15);
    if (stage >= 6) {
        start_spikes();
        open_lids(0);
        places[PIT].there = 1;
        way_out_is_there();
        raise_second_ceiling(UP);
        lids_are_shut = 0;
        walls[35].y -= UP;
    } else {
        while (!(opened & 2)) sleep(2);
        sleep(6);
        stage = 6;
        reaching = 0;
        start_spikes();
        hero_waits = 1;
        set_may(hero_obj, NOTHING);
        busy = 1;
        sleep(30);
        s32 x = eye.x, y = eye.y;
        scene_has_camera = 1;
        hold_view(places[PIT].x << 8, (floors[14].y << 8) - eye_height);
        hero->f3dc = 0;
        send(hero, AT(hero_control));
        sleep(60);
        play_sound(0xcb, 0, 0x3f);
        open_lids(4);
        sleep(60);
        S16(0x800d81d2) = S16(0x800d81d4) = 1;
        lids_are_shut = 0;
        scene_has_camera = 0;
        hero_waits = 0;
        places[PIT].there = 1;
        hold_view(x, y);
        sleep(120);
        way_out_is_there();
        begin_moving_sound(SECOND_CEILING);
        for (s32 n = 0; n < UP / 5; n++) {
            raise_second_ceiling(5);
            walls[35].y -= 5;
            moving_sound_from(SECOND_CEILING);
            if (!hero->on_rope && under(second, hero_obj->x, hero_obj->x)) {
                s32 top = head_of(hero_obj);
                if (top < second.place.t[1] + ITS_EDGE) push_down(second, top);
            }
            sleep(2);
        }
        stop_channel(MOVES);
        sound_from_piece(0xa8, SECOND_CEILING);
        shake_ground(1, 2);
    }
    while (!(opened & 4)) sleep(2);
    sleep(6);
    reaching = 0;
    sound_from_piece(0xa9, LAST_GATE);
    begin_moving_sound(LAST_GATE);
    for (s32 n = 0; n < 74; n++) {
        meshes[LAST_GATE].place.t[1] += 5;
        meshes[LAST_GATE_TOO].place.t[1] += 5;
        moving_sound_from(LAST_GATE);
        sleep(1);
    }
    stop_channel(MOVES);
    sound_from_piece(0xa8, LAST_GATE);
    shake_ground(1, 2);
    wall_there[30] = 0;
    while (hero->action != STANDS || hero_obj->x >> 8 < AT_WAY_OUT || hero_obj->y >> 8 != ON_ITS_FLOOR) sleep(2);
    self->a0 = 0;
    next_level();
}

// ---- columns that go up and down --------------------------------------------------------------------------------------------------------
struct column {
    s32 crushes, floor, wall;                                   // or it throws whoever is on it
    union {
        s32 pieces[13];                                         // 0 ends them
        struct { s32 own[8], leads_to_hidden_place, x, rise; } throws;       // the second is not one of its pieces, and the last goes like
    };                                                          // the last of those that crush
};
enum : u32 { WITH_FOES = 0x80139e18, AS_ALL_MOVE = 0x80139ed0, WITH_SPIRITS = 0x80139f10, OUT_OF_CELLAR = 0x8013a008, TO_NEXT_PART = 0x8013a040 };
static const u32 columns[] = {WITH_FOES, 0x80139e58, 0x80139e98, AS_ALL_MOVE, WITH_SPIRITS, 0x80139f48, 0x80139f88, 0x80139fc8};
static bool is_in_cellar(const column *c) { return guest_of(c) == OUT_OF_CELLAR || guest_of(c) == TO_NEXT_PART; }
template <class F> static void each_piece(const column *c, F f) {               // with the one that shows how it moves
    const s32 *like = at_address<column>(AS_ALL_MOVE)->pieces;
    for (s32 n = 0; c->pieces[n]; n++) {
        if (n == 1 && !c->crushes) n++;
        f(c->pieces[n], like[n == 6 && !c->crushes ? 10 : n]);
    }
}
static void wait_till_foes_are_gone(const column *c) {          // around it, and he is there
    enum { NEAR = 400, AS_HIGH = 200 };
    const s32 *at = meshes[c->pieces[0]].place.t;
    for (bool go_on = true; go_on;) {
        if (absolute((hero_obj->x >> 8) - at[0]) < NEAR && absolute((hero_obj->y >> 8) - at[1]) < AS_HIGH) {
            go_on = false;
            for (u16 pid = 2; pid < 5; pid++) if (find_process(pid, 0xffff)) go_on = true;
        }
        sleep(1);
    }
}
static void bring_spirits_file(void) {
    enum { SPIRITS_FILE = 0x27, FOR_EVER = 0x7ff0ffff };
    spawn(ANYBODY, show_wait);
    sleep(4);
    free_from(foes_file);
    load_file_for(0x800d7ec0, SPIRITS_FILE);
    show_loading = 0;
    for (u32 dust : each(SHIELD_DUST, DEATH_DUST)) {
        cloud *c = at_address<cloud>(dust);
        c->time = FOR_EVER;
        c->chance = 0;
        self->a0 = dust;
        spawn(ANYBODY, run_cloud);
    }
}
static void place_spirit(u16 pid, s32 which, s32 x, s32 ground, s32 range) {
    self->a0 = which;
    self->a1 = x;
    self->a2 = ground;
    self->a3 = range;
    spawn(pid, live_as_spirit);
}
static bool on_it(const column *c, s32 left, s32 right) { s32 x = hero_obj->x >> 8; return hero_obj->y >> 8 == floors[c->floor].y && left < x && x < right; }
static bool in_first_leap(void) { return hero->action == LEAPS && !(place_in_script(hero, 0, 26, 2) == -1 && place_in_script(hero, 0, 27, 2) == -1); }
NOT_TRIED(earth, 80136498, it never ends)
PORT(earth, 80136498) void work_column(void) {                  // a process: a8 is the column
    enum { UP_AT = 21, HITS_TOP = 29, IS_UP = 31, DOWN_AT = 42, HALF_WAY = 30, SEEN_FROM = 400, SEEN_DOWN = 200, ROOM = 50, HIGH = 400 };
    const column *c = at_address<column>(self->a8);
    u16 hurt = (difficulty + 2) * 4;
    bool once = false, was_cut = true;                          // so nobody lands on it before it has begun to rise
    if (is_in_cellar(c)) sleep(60);
    platform &top = floors[c->floor];
    s32 left = top.x + top.points[0].x, right = top.x + top.points[1].x;
    each_piece(c, [](s32 piece, s32) { piece_at_home(piece); });
    s32 at = 0;
    if (guest_of(c) == WITH_FOES) {                             // it is up while there are any
        each_piece(c, [&at](s32 piece, s32 like) { meshes[piece].f44 = HALF_WAY; at = move_piece_like(piece, like); });
        for (s32 n = UP_AT; n <= at; n++) top.y += column_steps[n - UP_AT];
        walls[c->wall].h += 512;
        sleep(60);
        wait_till_foes_are_gone(c);
        walls[c->wall].h -= 512;
    }
    if (guest_of(c) == WITH_SPIRITS) {
        wait_till_foes_are_gone(c);
        if (stage < 4) {
            bring_spirits_file();
            place_spirit(0x50, 0, 0x120e00, 0xf00, 0x12c00);
            place_spirit(0x52, 1, 0x17ff00, 0xf00, 0x12c00);
            spawn(ANYBODY, work_gate);
        }
    }
    const s32 *place = meshes[c->pieces[0]].place.t;
    for (;; sleep(1)) {
        if (once && at == 1) leave();
        if (hero->action == DEAD_STILL) leave();
        if (at == 0 || at == last_place(at_address<column>(AS_ALL_MOVE)->pieces[0]))
            while (absolute((hero_obj->x >> 8) - place[0]) > SEEN_FROM || absolute((hero_obj->y >> 8) - place[1]) > SEEN_DOWN) sleep(1);
        each_piece(c, [&at](s32 piece, s32 like) { at = move_piece_like(piece, like); });
        if (at == UP_AT) { was_cut = false; sound_from_piece(0xa9, c->pieces[0]); }
        if (at == DOWN_AT) sound_from_piece(0xb2, c->pieces[0]);
        if (c->crushes && at == HITS_TOP) sound_from_piece(0xa2, c->pieces[0]);
        if ((at >= UP_AT && at <= IS_UP) || at >= DOWN_AT) {
            s32 by = column_steps[at < DOWN_AT ? at - UP_AT : at - IS_UP];
            if (on_it(c, left, right)) hero_obj->y += by << 8;
            top.y += by;
        }
        if (at == IS_UP) {
            if (c->crushes) shake_ground(1, 1);
            else if (hero_obj->y >> 8 == top.y) {
                set_may(hero_obj, NOTHING);
                busy = 1;
                stop(hero_obj);
                hero->a8 = guest_of(c);
                hero->func = AT(be_thrown_up);
                send(hero, AT(be_thrown_up));
                if (is_in_cellar(c)) once = true;
                if (c->throws.leads_to_hidden_place) { floor_there[c->floor] = 0; sleep(60); floor_there[c->floor] = 1; }
            }
        }
        s32 x = hero_obj->x >> 8;
        if (once || left >= x || x >= right) continue;
        if (!was_cut) {
            if (c->crushes && hero->in_air) {                   // he does not get through what is above
                s32 over = top_edge(hero_obj) - (hero_obj->height << 9) - ((meshes[c->pieces[1]].place.t[1] + 17) << 8);
                if (over < 0) { hero_obj->y -= over; if (hero_obj->fall < 0) hero_obj->fall = 0; }
            }
            if (hero->in_air && !in_first_leap() && top.y << 8 < bottom_edge(hero_obj) - (hero_obj->height << 9)) {
                stop(hero_obj);
                hero_obj->y = hero_obj->was_y = top.y << 8;
                send(hero, AT(land_on_column));
            }
        }
        if (!c->crushes || at < HITS_TOP || at > IS_UP || absolute((hero_obj->y >> 8) - top.y) >= HIGH) continue;
        x = hero_obj->x >> 8;
        if (left + ROOM < x && x < right - ROOM) {
            if (at < IS_UP && hero_obj->y >> 8 == top.y) {
                stop(hero_obj);
                set_may(hero_obj, NOTHING);
                busy = 1;
                hero->a8 = at - HITS_TOP + 1;
                send(hero, AT(be_squeezed));
            }
            if (at == IS_UP) { hero->a3 = top.y << 8; send(hero, AT(be_crushed_by_column)); leave(); }
        } else {
            hero->in_air = 1;
            take_health(hero, &hurt);
            was_cut = true;
            hero->func = AT(be_cut_by_blade);
            hero->a8 = top.x << 8;
            make_do(AT(be_cut_by_blade), hero);
        }
    }
}
NOT_TRIED(earth, 80136324, it never ends)
PORT(earth, 80136324) void lie_there(void) { for (;;) sleep(60); }
NOT_TRIED(earth, 8013634c, it never ends)
PORT(earth, 8013634c) void be_squeezed(void) {                  // a8: how low he is
    if (self->a8 >= 1 && self->a8 <= 3) {
        static const u8 word[] = {0, 2, 1};
        set_script(0, 4);
        self->script += word[self->a8 - 1];
        play(hero_obj);
    }
    for (;;) sleep(60);
}
NOT_TRIED(earth, 8013643c, it goes on as the hero)
PORT(earth, 8013643c) void land_on_column(void) {
    hero->in_air = 0;
    if (hero->action == LEAPS) land_from_leap(); else land();
    end_move(hero_obj);
}
NOT_TRIED(earth, 80136054, it is the end of the hero)
PORT(earth, 80136054) void be_crushed_by_column(void) {                   // a3: the floor
    enum { BLOOD = 0x5000, LIMB = 0x4600, OTHER_LIMB = 0x1e00 };
    hero_obj->depth = fighters_depth + 1;
    self->a5 = 25;
    self->a4 = hero_obj->z;
    self->a0 = left_edge(hero_obj) - BLOOD;
    self->a1 = right_edge(hero_obj) + BLOOD;
    self->a2 = self->a3 + 0xb900;
    self->a3 += 0xe100;
    spawn(ANYBODY, shed_blood)->me = hero_obj;
    self->action = DEAD_STILL;
    self->health = 0;
    self->f39c = 0xdeadbeef;
    set_may(self->me, NOTHING);
    stop(self->me);
    sound(0x1a);
    hero_obj->look = (hero_obj->look & ~HAS_SHADOW) | HIDDEN;
    s32 floor = floor_under(0, self->me->x >> 8, (self->me->y >> 8) + 100);
    S32(0x800d7da0) = floor != -1 ? floors[floor].y << 8 : hero->ground;
    self->a0 = 0;
    self->a9 = bottom_edge(hero_obj);
    self->a8 = hero_obj->x - LIMB;
    spawn(ANYBODY, fly_as_limb_2);
    self->a8 = hero_obj->x + LIMB;
    spawn(ANYBODY, fly_as_limb_2);
    self->a8 = hero_obj->x - OTHER_LIMB;
    spawn(ANYBODY, fly_as_limb_1);
    self->a8 = hero_obj->x + OTHER_LIMB;
    spawn(ANYBODY, fly_as_limb_1);
    self->a8 = hero_obj->x;
    spawn(ANYBODY, fly_as_bit);
    sleep(60);
    lose_life();
}
static void break_on_lids(const column *c) {
    enum { LIDS_AT = -0x9c40 };
    floor_there[c->floor] = 0;
    hero_obj->look |= 0x8000;
    stop(hero_obj);
    self->in_air = 0;
    self->action = DEAD_STILL;
    self->health = 0;
    hero_obj->y = LIDS_AT;
    sound(0x1a);
    hero_obj->depth = fighters_depth + 1;
    self->a5 = 18;
    self->a4 = hero_obj->z;
    self->a0 = left_edge(hero_obj);
    self->a1 = right_edge(hero_obj);
    self->a2 = top_edge(hero_obj);
    self->a3 = self->a2 + (absolute(self->a2 - bottom_edge(hero_obj)) >> 2);
    spawn(ANYBODY, shed_blood)->me = hero_obj;
    send(hero, AT(lie_there));
    for (;;) sleep(2);
}
static void steer_in_air(s32 by) {
    enum { FASTEST = 0x60000 };
    hero_obj->speed += by;
    hero_obj->f58 += by;
    if (absolute(hero_obj->speed) > FASTEST) hero_obj->speed = hero_obj->f58 = by < 0 ? -FASTEST : FASTEST;
}
NOT_TRIED(earth, 801373d4, it goes on as the hero)
PORT(earth, 801373d4) void be_thrown_up(void) {                 // a8: the column
    enum { NEXT_PART = -0x228000, OVER_CELLAR = -200000, AT_LIDS = -80000, FLIES_UP = -0x124f80, NOWHERE = 30000, MOUTH = 51 };
    const column *c = at_address<column>(self->a8);
    bool in_cellar = is_in_cellar(c), to_hidden_place = c->throws.leads_to_hidden_place;
    if (to_hidden_place) {
        kill_all(SPIKE_MOVERS, 0xffff);
        if (!was_in_hidden_place) hero_waits = 1;
        spawn(ANYBODY, see_hidden_place);
    }
    if (guest_of(c) == WITH_SPIRITS) places[8].more[2] = 0;
    if (guest_of(c) == TO_NEXT_PART) { hold_view(NEXT_PART, cellar_view()); scene_has_camera = 1; }
    s32 x = meshes[c->pieces[0]].place.t[0];
    S32(0x80130fd8) = c->throws.x;
    set_may(self->me, NOTHING);
    busy = 1;
    drop_parts();
    self->me->grip = 0;
    self->action = 0x30a;
    set_script(0, 22);
    self->script++;
    play(self->me);
    self->in_air = 1;
    hero_obj->gravity = 0x7851;
    hero_obj->fall = c->throws.rise;
    set_rate(4);
    if (in_cellar) hero_obj->look &= ~HAS_SHADOW;
    s32 turns = turns_asked;
    do {
        sleep(1);
        if (!in_cellar) {
            if (turns != turns_asked) { hero_obj->flags ^= MIRRORED; turns = turns_asked; }
            if (!hero_waits && *self->buttons & 0x8000) steer_in_air(-0x8000);
            if (!hero_waits && *self->buttons & 0x2000) steer_in_air(0x8000);
        } else if (trap_x && hero_obj->y < OVER_CELLAR) {       // he comes out where he fell in
            put_view(trap_x, trap_y - eye_height);
            hero_obj->x = hero_obj->was_x = trap_x;
            hero_obj->y = hero_obj->was_y = trap_y + FAR_BELOW;
            hero_obj->fall = FLIES_UP;
            trap_x = 0;
        }
        if (to_hidden_place && (absolute((hero_obj->x >> 8) - x) >= MOUTH || lids_are_shut) && hero_obj->y > AT_LIDS) break_on_lids(c);
        animate();
    } while (hero_obj->y < self->ground && self->in_air);
    hero_obj->gravity = 0;
    stop(hero_obj);
    if (self->ground < NOWHERE) hero_obj->y = self->ground;
    self->in_air = 0;
    land();
    if (in_cellar) scene_has_camera = 0;
    if (guest_of(c) == TO_NEXT_PART) {
        spawn(PLACER, place_foes);
        stage = 8;
        spawn(ANYBODY, show_checkpoint);
    }
    end_move(hero_obj);
}
NOT_TRIED(earth, 801345d0, it waits for the hero)
PORT(earth, 801345d0) void see_hidden_place(void) {             // over the lids: another spirit
    enum { FOES_FILE = 0x91, SPIRIT_PID = 0x50 };
    kill_all(PLACER, 0xffff);
    places[PIT].there = 1;
    const mesh &m = meshes[*table<s16>(SPIKES)];
    draw_in_spikes(m);
    while (hero_obj->fall < 0) sleep(2);
    for (int n = 0; n < 3; n++) { push_spikes(m, 48); sleep(2); }
    while (hero->action != STANDS) {
        if (!hero->health) { hero_waits = 0; leave(); }
        sleep(2);
    }
    if (!was_in_hidden_place) {
        bring_spirits_file();
        place_spirit(SPIRIT_PID, 1, -0x566e4, -0x600, 0x6400);
        trapdoors_work = 0;
        hero_waits = 0;
        wait_till_gone(SPIRIT_PID);
        sleep(180);
        spawn(ANYBODY, show_wait);
        sleep(4);
        free_from(spirits_file);
        load_file_for(0x800d7f90, FOES_FILE);
        show_loading = 0;
        trapdoors_work = 1;
    }
    was_in_hidden_place = 1;
    leave();
}

// ---- trapdoors --------------------------------------------------------------------------------------------------------------------------------
enum { CELLAR_Y = -0x186a0, FIRST_SPOT = -0x1c8000, SPIKED_SPOT = -0x198000, WAY_UP = -0x1f8000, NEXT_SPOT = -0x228000, FAR_SPOT = -0x240000 };
static void fall_through(void) {                                // to the middle of the hole, and out of sight
    while (hero_obj->y < trap_y + FAR_BELOW) {
        s32 by = (hero_obj->speed >> 7) + (hero_obj->speed >> 8);
        if ((by > 0 && trap_x < hero_obj->x + by) || (by < 0 && hero_obj->x + by < trap_x)) { hero_obj->x = trap_x; hero_obj->speed = 0; }
        animate();
        sleep(1);
    }
}
static void appear_in_cellar(s32 x) {
    hold_view(x, cellar_view());
    hero_obj->x = hero_obj->was_x = x;
    hero_obj->y = hero_obj->was_y = CELLAR_Y;
}
PORT(earth, 80137f78) void fall_between_edges(void) {           // every frame: into the next hole, or past it
    enum { HOLE = 51, HE_FALLS = 30000, SLIDES = 0xbb300 };
    const platform &hole = floors[HOLE];
    s32 left = hole.x + hole.points[0].x, right = hole.x + hole.points[1].x;
    if (hole.y < hero_obj->y >> 8) trap_x = 0;
    if (hero_obj->y >= hole.y + FAR_BELOW) hero->in_air = 0;
    if (hero_obj->y < hole.y + HE_FALLS) return;
    set_may(self->me, NOTHING);
    s32 &speed = hero_obj->speed;
    if (left_edge(hero_obj) >> 8 < left) { if (speed <= SLIDES) speed = SLIDES; }
    else if (right < right_edge(hero_obj) >> 8) { if (speed >= -SLIDES) speed = -SLIDES; }
    else speed = 0;
}
NOT_TRIED(earth, 801380ec, it goes on as the hero)
PORT(earth, 801380ec) void fall_to_first_spot(void) {
    enum { SECOND_HOLE = 51, BACK_AT = 0xc0200, BACK_FROM = 0x120000, BACK_ON = 13 };
    fall_through();
    if (trap_y) {
        appear_in_cellar(FIRST_SPOT);
        set_may(hero_obj, MAY_HANGING);
        falls_on = 1;
        hero_obj->fall = 0;
        self->a6 = AT(fall_between_edges);
        jump(hero_obj, 13, 13, 13, 1, -1);
        if (hero_obj->y < floors[SECOND_HOLE].y + FAR_BELOW) { land(); trap_x = 0; end_move(hero_obj); return; }
    }
    put_view(BACK_AT, (floors[BACK_ON].y << 8) - eye_height);
    hero_obj->x = hero_obj->was_x = BACK_AT;
    hero_obj->y = hero_obj->was_y = BACK_FROM;
    hero_obj->speed = 0;
    self->a6 = 0;
    jump(self->me, 13, 13, 0x7851, 4, -1);
    land();
    trap_x = 0;
    scene_has_camera = 0;
    falls_on = 0;
    end_move(hero_obj);
}
static void come_down(void) { self->a6 = 0; jump(hero_obj, 13, 13, 13, 1, -1); land(); }
NOT_TRIED(earth, 8013847c, it goes on as the hero)
PORT(earth, 8013847c) void fall_to_next_spot(void) {
    enum { FAR_ONE = -0x3bf00, COMES_OUT = -0x2fe00 };
    fall_through();
    bool far_one = trap_x < FAR_ONE;
    if (far_one) { kill_all(SPIKE_MOVERS, 0xffff); start_spikes(); }
    appear_in_cellar(far_one ? FAR_SPOT : NEXT_SPOT);
    trap_x = COMES_OUT;
    come_down();
    scene_has_camera = 0;
    self->a8 = TO_NEXT_PART;
    spawn(ANYBODY, work_column);
    end_move(hero_obj);
}
NOT_TRIED(earth, 801386f8, it goes on as the hero)
PORT(earth, 801386f8) void fall_to_way_up(void) {
    fall_through();
    appear_in_cellar(WAY_UP);
    come_down();
    self->a8 = OUT_OF_CELLAR;
    spawn(ANYBODY, work_column);
    end_move(hero_obj);
}
NOT_TRIED(earth, 801388b8, it is the end of the hero)
PORT(earth, 801388b8) void fall_on_spikes(void) {
    enum { SPIKES_AT = -0x9c40, OFF_MIDDLE = 0xf00, PIERCED = 0x471c, SINKS = 2000, RISES = -8000, SLOWEST = 80000, ASIDE = 0x2800 };
    self->action = DEAD_STILL;
    self->health = 0;
    play_sound(0xda, 0, 0x3f);
    fall_through();
    hero_obj->look &= ~HAS_SHADOW;
    set_speed(hero_obj, 0);
    auto one_way = [](s32 by) { return hero_obj->flags & MIRRORED ? -by : by; };            // and he may still turn
    s32 x = SPIKED_SPOT + one_way(OFF_MIDDLE);
    appear_in_cellar(SPIKED_SPOT);
    hero_obj->x = hero_obj->was_x = x;
    set_script(0, 30);
    self->script += 2;
    set_rate(2);
    while (hero_obj->y < SPIKES_AT) { animate(); sleep(1); }
    hero_obj->y = SPIKES_AT;
    stop(hero_obj);
    self->in_air = 1;
    hero_obj->depth = fighters_depth + 1;
    self->script.at = 18;
    s32 left = left_edge(hero_obj), right = right_edge(hero_obj), half = absolute(left - right) >> 2;
    s32 middle = ((left + right) >> 1) - one_way(ASIDE);
    self->a0 = middle - half;
    self->a1 = middle + half;
    sound(0xb1);
    s16 palette = share_palette(U32(OWN) + PIERCED, 256, 0);
    if (palette > 0) {
        self->me->palette = palette - 128;
        self->me->file.at = U32(OWN);
        self->script.at = U32(OWN) + table<u32>(U32(OWN))[8];
    } else { set_script(1, 8); self->script += 7; }
    play(self->me);
    hero_obj->gravity = SINKS;
    for (s32 n = 0; n < 32; n++) {
        if (hero_obj->gravity == SINKS && hero_obj->fall == SLOWEST) hero_obj->gravity = RISES;
        if (hero_obj->gravity == RISES && hero_obj->fall == 0) hero_obj->gravity = hero_obj->fall = 0;
        if (n == 0) {
            self->a5 = 18;
            self->a4 = hero_obj->z;
            self->a2 = top_edge(hero_obj);
            self->a3 = bottom_edge(hero_obj);
            spawn(ANYBODY, shed_blood)->me = hero_obj;
        }
        sleep(1);
    }
    lose_life();
}
static bool trapdoors_known(void) { for (s16 n : trapdoors) if (n < 0 || n >= floor_count) return false; return in_earth(); }
TRY_WHEN(nearest_trapdoor, trapdoors_known())
PORT(earth, 80138de0) s16 nearest_trapdoor(void) {              // 0: none is near
    enum { FAR = 586, AS_HIGH = 200 };
    s16 best = 0;
    s32 least = FAR;
    for (const s16 *n = &trapdoors[0]; *n; n++) {
        const platform &f = floors[*n];
        s32 away = absolute((hero_obj->x >> 8) - f.x);
        if (away < least && absolute((hero_obj->y >> 8) - f.y) < AS_HIGH) { best = *n; least = away; }
    }
    return best;
}
static void trapdoors_are(u8 there) { for (const s16 *n = &trapdoors[0]; *n; n++) floor_there[*n] = there; }
static bool falls_into(const platform &f, s32 left, s32 right) {
    enum { MORE = 10 };
    s32 x = hero_obj->x >> 8;
    if (f.y >= hero_obj->y >> 8) return false;
    return (f.y < hero_obj->was_y >> 8 && left - MORE < x && x < right + MORE) || (left < x && x < right);
}
static bool drop_him(s32 which) {                               // whether that was the last for this time
    enum { FIRST = 30, SECOND = 51, TO_NEXT = 45, TO_NEXT_TOO, TO_WAY_UP = 24, SLIDES = 0x2ecc0 };
    const platform &f = floors[which];
    s32 left = f.x + f.points[0].x, right = f.x + f.points[1].x;
    if (!falls_into(f, left, right)) return false;
    s32 &speed = hero_obj->speed;
    if (left_edge(hero_obj) >> 8 < left) { if (speed <= SLIDES) speed = SLIDES; }
    else if (right < right_edge(hero_obj) >> 8) { if (speed >= -SLIDES) speed = -SLIDES; }
    else speed = 0;
    eye.f34 = 1;
    scene_has_camera = 1;
    eye.top = eye.bottom = eye.y = (f.y << 8) - eye_height;
    trap_x = (left + right) << 7;
    trap_y = f.y << 8;
    set_may(hero_obj, NOTHING);
    busy = 1;
    bool first = which == FIRST || which == SECOND, next = which == TO_NEXT || which == TO_NEXT_TOO;
    if (!first && !next && which != TO_WAY_UP) { send(hero, AT(fall_on_spikes)); leave(); }
    send(hero, first ? AT(fall_to_first_spot) : next ? AT(fall_to_next_spot) : AT(fall_to_way_up));
    while (trap_x) sleep(1);
    if (!first) sleep(30);
    return true;
}
NOT_TRIED(earth, 80138eb4, it never ends)
PORT(earth, 80138eb4) void work_trapdoors(void) {               // a process that has their pictures: from shut to open
    enum { OPEN_FOR = 240, FIRST = 30, BESIDE_FIRST = 210 };
    on_stack<ptr<moving_image>[6]> images;
    ptr<moving_image> *const image = *images;
    list_images((ptr<const moving_image> *)image);
    send_one_image(image[0]);
    for (;;) {
        s32 which = 0;
        while (!trapdoors_work || !(which = nearest_trapdoor()) || find_process(2, 0xffff)) sleep(1);
        shake_ground(3, 1);
        play_sound(0xa5, 0, side_of_place(floors[which].x));
        sleep(60);
        if (s32 other = nearest_trapdoor()) which = other;
        play_sound(0xa6, 0, side_of_place(floors[which].x));
        for (s32 n = 1; n < 5; n++) { send_one_image(image[n]); sleep(10); }
        send_one_image(image[5]);
        if (hero->action == DEAD_STILL) leave();
        trapdoors_are(0);
        falls_on = 0;
        for (s32 n = 0; n < OPEN_FOR || falls_on; n++) {
            if (hero->action == DEAD_STILL) leave();
            if (find_process(2, 0xffff)) break;                 // somebody has come: they shut at once
            if (s32 below = nearest_trapdoor()) if (drop_him(below)) n = OPEN_FOR;
            sleep(1);
        }
        if (absolute((hero_obj->x >> 8) - floors[FIRST].x) < BESIDE_FIRST) which = FIRST; else which = nearest_trapdoor();
        if (which) { shake_ground(3, 1); play_sound(0xa6, 0, side_of_place(floors[which].x)); }
        trapdoors_are(1);
        for (s32 n = 5; n >= 0; n--) { send_one_image(image[n]); sleep(10); }
        sleep(180);
    }
}

// ---- how the level begins ----------------------------------------------------------------------------------------------------------------------
NOT_TRIED(earth, 80133ef0, it needs a level that begins. port.py compare goes through it)
PORT(earth, 80133ef0) void begin_in_earth(void) {
    enum : u32 { FINDS = 0x80139970, BLADES = 0x8013a0bc, BITE = 0x8013a1ee };
    enum { ALL_FINDS = 23, LESS_FINDS = 20 };
    trapdoors_work = 1;
    spirits = 0;
    S32(0x800d7ac0) = 0;
    S16(0x800d7830) = 2;
    S32(0x8013a268) = 0;
    S16(BITE) = (difficulty + 2) << 9;
    everything_there();
    nothing_placed();
    if (stage >= 4) standings[1].left = standings[2].left = 0;
    floor_there[41] = 0;
    hang_ropes();
    for (s32 lid : lids) meshes[lid].f44 = 0;
    lids_are_shut = 1;
    stone_lies_at = meshes[STONE].place.t[1];
    if (!stone_is_down) move_stone(-HANGING);
    places[12].there = 0;
    spawn(ANYBODY, watch_earth);
    self->a8 = BLADES;
    self->a9 = 0;
    spawn(ANYBODY, swing_blades);
    spawn(ANYBODY, work_ceiling);
    for (u32 c : columns) { self->a8 = c; spawn(ANYBODY, work_column); }
    if (stage == 4) spawn(ANYBODY, work_gate);
    self->a0 = difficulty <= 0 ? ALL_FINDS : LESS_FINDS;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
}
