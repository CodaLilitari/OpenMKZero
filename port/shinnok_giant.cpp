// What Shinnok becomes without his amulet: a giant made of meshes that nobody can beat. A gate opens behind the hero, and he
// has to get there; the giant can only be held back.
#include "dust.h"
#include "giants.h"
#include "specials.h"

TRY_AS(1, 1)

enum { GIANT = 29, STEPS_ON = 0xba, STEPS = 0xbb, STANDS = 0x303 };                           // obj::chr, sounds, proc::action
enum motions { STANDS_THERE, ROARS, BEGINS_TO_WALK = 3, WALKS, TURNS, IS_HIT, LOSES_HIM, IS_PULLED_IN };
GLOBAL(u32, his_motions, 0x80135d88);
GLOBAL(ptr<mesh>, his_pieces, 0x800d7e6c);                      // not where the other giants have theirs
GLOBAL(u8, he_was_hit, 0x80135948);
GLOBAL(s16, gates_closed, 0x80135d94);
GLOBAL(s16, hero_is_out, 0x80135d98);                           // 1: he is in the gate, 2: it is shut
GLOBAL(u8, amulet_is_gone, 0x800d7678);
TABLE(cloud, mists, 0x80135c18, 2);
TABLE(reach, fists, 0x80135d18, 2);
static bool to_the_left(void) { return giant_obj->flags & MIRRORED; }
static void begin_motion(motions n) { his_pieces[0].f44 = 0; set_motion(table<s32>(his_motions), n); }
static s32 pictures_of_it(void) { return now_playing()->frames; }

NOT_TRIED(fortress, 801315b8, it goes on until he is gone)
PORT(fortress, 801315b8) void keep_off_giant(void) {            // the hero is pushed away from him
    enum { NEAR = 0xc800, BY = 0xa00 };
    for (; !giant_obj->z; sleep(2)) {
        s32 away = hero_obj->x - giant_obj->x;
        if (absolute(away) >= NEAR) continue;
        hero_obj->was_x = hero_obj->x;
        hero_obj->speed = 0;
        hero_obj->x += away >= 0 ? BY : -BY;
    }
    leave();
}
NOT_TRIED(fortress, 8013177c, it waits for the hero)
PORT(fortress, 8013177c) void step_back_in_hall(void) {
    enum { WALL = 0x55730, STEPS_BACK = 0x2ecc0, BACKWARDS = 2, LONG = 35 };
    while (hero->action != STANDS) sleep(2);
    hero_plays(BACKWARDS, 3);
    set_speed(hero_obj, hero_obj->flags & MIRRORED ? STEPS_BACK : -STEPS_BACK);
    for (s32 n = 0; n < LONG && absolute(hero_obj->x) < WALL; n++) sleep(2);
    if (hero_obj->x < -WALL) hero_obj->x = -WALL;
    if (hero_obj->x > WALL) hero_obj->x = WALL;
    hero_plays(0, 3);
    set_speed(hero_obj, 0);
    leave();
}
NOT_TRIED(fortress, 8013114c, it waits for the hero)
PORT(fortress, 8013114c) void open_way_out(void) {              // on the side the giant walks to
    enum { COLOURS = 0x15880, WAY_OUT = 0x55730, GATE_Y = -0xf358, SIZE = 448, GOES_ON = 18, SEEN_AT_ONCE = 10, HEARD_FROM = 0x3d090, LOUD = 127 };
    bool left = to_the_left();
    s32 x = left ? -WAY_OUT : WAY_OUT;
    eye.right = eye.left = eye.x = left ? -0x50500 : 0x50f00;
    self->me = nullptr;
    show_burst(1, U32(OWN) + COLOURS, x, GATE_Y, 0, 0);
    self->me->flags &= ~0x1000;
    kill(self->me->owner);
    u32 first = self->script.at;
    self->me->scale_x = self->me->scale_y = SIZE;
    if (!to_the_left()) self->me->flags |= MIRRORED;
    set_rate(1);
    on_stack<request> how;
    how->which = 0;
    hero_is_out = 0;
    play_kept_sound(0x1ea, GOES_ON, side_of_x(self->me->x), how);
    for (s32 n = 0;; n++) {
        s32 beside = left ? -eye.x : eye.x;                     // louder the nearer the camera is
        how->loud = beside >= HEARD_FROM ? LOUD : beside < 0 ? 0 : LOUD - (HEARD_FROM - beside) / 1969;
        how->side = my_side();
        change_tune(GOES_ON, (request *)how);
        if ((left ? hero_obj->x < x : x < hero_obj->x) && hero->health) break;
        animate();
        if (n == SEEN_AT_ONCE) { scene_has_camera = 0; eye.limited = 0; eye.pace = 0; hero_waits = 0; }
        sleep(2);
    }
    hero_is_out = 1;
    hero_waits = 1;
    hero_obj->look |= HIDDEN;
    stop_channel(GOES_ON);
    sound(0x22f);
    self->script.at -= 8;
    while (first < self->script.at) { play(self->me); self->script.at -= 8; sleep(2); }        // backwards
    hero_is_out = 2;
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    leave();
}

// ---- the giant ---------------------------------------------------------------------------------------------------------------------------
static void steps_on_ground(void) {
    loud_from_giant(STEPS_ON);
    self->me.at = 1;
    self->a8 = 1;
    spawn(ANYBODY, shake);
    self->me = giant_obj;
}
static bool smash_with(s32 fist, u16 *hurt) {
    const reach &r = fists[fist];
    const s32 *t = his_pieces[r.piece].place.t;
    s32 off = t[0] * giant_obj->scale_x >> 8 << 8, x = to_the_left() ? off + giant_obj->x : giant_obj->x - off;
    s32 y = (t[1] * giant_obj->scale_x >> 8 << 8) + giant_obj->y;
    if (piece_touches(&r, x >> 8, y >> 8) != YES) return false;
    take_health(hero, hurt);
    hero->func = AT(be_smashed_down);
    hero->a8 = giant_obj->x;
    make_do(AT(be_smashed_down), hero);
    return true;
}
static void camera_on_giant(s32 step) {
    eye.limited = 1;
    scene_has_camera = 1;
    eye.pace_step = step;
    eye.pace = 0;
    eye.left = eye.right = giant_obj->x;
}
static void camera_free(void) { scene_has_camera = 0; eye.limited = 0; eye.pace = 0; hero_waits = 0; }
enum struck { NOBODY, WITH_ONE, WITH_OTHER };                   // the hero, so that a step hurts once
static void begin_to_walk(struck &by, u16 *hurt, bool steps) {
    begin_motion(BEGINS_TO_WALK);
    for (s32 last = pictures_of_it() - 1, n = 0; n < last; sleep(2)) {
        n = next_pose();
        if (steps && n == 20) steps_on_ground();
        if ((steps || !hero_is_out) && by == NOBODY && (n == 19 || n == 20) && smash_with(0, hurt)) by = WITH_ONE;
    }
}
static void become_giant(obj *o) {
    enum { COLOURS = 0x104, SONG = 0x246, LOW = 18, EXTRA_X = 0x18b9, EXTRA_Y = 0x730, HIS_PID = 0x57, IT_TURNS = 0x400, TURNED = 0x800 };
    kill_all(PLACER, 0xffff);
    self->pid = HIS_PID;
    for (cloud &m : mists) m.chance = 0;
    eye.limited = 1;
    hero_waits = 1;
    gates_closed = 1;
    scene_has_camera = 1;
    eye.pace_step = 8;
    eye.pace = 0;
    eye.right = eye.left = self->me->x;
    spawn(0x58, step_back_in_hall);
    o->palette = share_palette(U32(OWN) + COLOURS, 256, 0) - 128;
    o->file.at = U32(OWN);
    self->script.at = U32(OWN) + *at_address<u32>(U32(OWN));
    o->flags &= ~MIRRORED;
    set_speed(o, 0);
    free_slot(self->me->slot);
    self->me->slot = reserve_slot(170, 197);
    stop_channel(1);
    play_sound(0x1eb, 0, side_of_x(self->me->x));
    play_on(4);
    play_song(SONG);
    giant_obj->x = self->me->x + EXTRA_X;
    giant_obj->y = self->me->y - EXTRA_Y;
    spawn(0x100, flash);
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    giant_obj->flags |= MIRRORED;
    self->me = giant_obj;
    giant_obj->chr = GIANT;
    self->health = health_at_first[GIANT];
    spawn(ANYBODY, keep_off_giant);
    sound_from_giant(0x1ec);
    his_pieces[0].f44 = LOW;
    set_motion(table<s32>(his_motions), ROARS);
    play_motion();
    // He turns to the hero. dirx tells which way the pictures go
    set_motion(table<s32>(his_motions), TURNS);
    s32 last = pictures_of_it() - 1, n;
    s16 &way = giant_obj->fae;
    if (faces_hero() == NO) his_pieces[0].f44 = 0;
    else { way = 0; his_pieces[0].f44 = pictures_of_it(); }
    do {
        n = way == IT_TURNS ? next_pose() : pose_before();
        if (n == 10 || n == 24) loud_from_giant(STEPS);
        sleep(2);
    } while ((way == IT_TURNS && n < last) || (way == 0 && n >= 2));
    if (way == IT_TURNS) { way = TURNED; giant_obj->flags ^= MIRRORED; }
}
static void be_held_back(struck &by, u16 *hurt, s32 step) {     // he was hit: that costs him a fifth, and some steps
    sound_from_giant(0x1ed);
    he_was_hit = 0;
    begin_motion(IS_HIT);
    for (s32 last = pictures_of_it() - 1, n = 0; n < last; sleep(2)) {
        n = next_pose();
        if (n == 10 || n == 17) loud_from_giant(STEPS);
        if (n < 17) giant_obj->x -= step;
    }
    camera_free();
    begin_to_walk(by, hurt, false);
    begin_motion(WALKS);
}
static void walk_to_gate(struck &by, u16 *hurt) {
    enum { WALL = 0x4baf0, STEP = 0x6a4 };
    bool left = to_the_left();
    s32 edge = left ? -WALL : WALL, step = left ? -STEP : STEP;
    begin_motion(WALKS);
    hero_obj->fec = 25;
    while (self->health && hero->health && !hero_is_out && (left ? edge < giant_obj->x : giant_obj->x < edge)) {
        s32 n = next_pose();
        if (n == 17 || n == 37) loud_from_giant(STEPS);
        if (n == 20 || n == 40) steps_on_ground();
        if (n == 1) by = NOBODY;
        if (!hero_is_out && by != WITH_ONE && (n == 38 || n == 39 || n == 40) && smash_with(0, hurt)) by = WITH_ONE;
        if (!hero_is_out && by != WITH_OTHER && (n == 18 || n == 19 || n == 20) && smash_with(1, hurt)) by = WITH_OTHER;
        if (!he_was_hit) { giant_obj->x += step; sleep(2); continue; }
        camera_on_giant(32);
        hero_waits = 1;
        s16 health = self->health - (health_at_first[GIANT] / 5 + 1);
        self->health = health < 0 ? 0 : health;
        if (!self->health) return;
        be_held_back(by, hurt, step);
    }
}
static void lose_or_find_him(void) {                            // whatever happened, he stops, and turns to where the hero was
    enum { SONG = 0x247, BACKWARDS = 0x400 };
    set_motion(table<s32>(his_motions), BEGINS_TO_WALK);
    his_pieces[0].f44 = pictures_of_it();
    play_motion_back();
    camera_on_giant(8);
    if (hero_is_out && hero->health) return;
    if (!hero->health) set_motion(table<s32>(his_motions), TURNS);
    else {
        set_motion(table<s32>(his_motions), LOSES_HIM);
        stop_channel(1);
        play_song(SONG);
        sound_from_giant(0x1ed);
    }
    s32 last = pictures_of_it() - 1, n;
    s16 &way = giant_obj->fae;
    if (to_the_left()) his_pieces[0].f44 = 0;
    else { way = BACKWARDS; his_pieces[0].f44 = pictures_of_it(); }
    do {
        n = way != BACKWARDS ? next_pose() : pose_before();
        if (n == 10 || n == (hero->health ? 24 : 28)) loud_from_giant(STEPS);
        sleep(2);
    } while (way != BACKWARDS ? n < last : n >= 2);
    way = BACKWARDS;
}
NOT_TRIED(fortress, 8013193c, it is the end of the game)
PORT(fortress, 8013193c) void fight_as_giant(void) {
    enum { SONG = 0x248 };
    u16 hurt = (difficulty + 2) * 14;
    struck by = NOBODY;
    become_giant(self->me);
    spawn(ANYBODY, open_way_out);
    while (scene_has_camera) sleep(2);
    begin_motion(STANDS_THERE);
    play_motion();
    hero_waits = 0;
    amulet_is_gone = 1;
    he_was_hit = 0;
    begin_to_walk(by, &hurt, true);
    walk_to_gate(by, &hurt);
    lose_or_find_him();
    if (!self->health) {                                        // hit five times: the gate pulls him in, too
        last_foe = nullptr;
        giant_obj->fae = 0;
        sound_from_giant(0x22e);
        begin_motion(IS_PULLED_IN);
        play_motion();
        camera_free();
        giant_obj->z = -1;
        stop_channel(1);
        play_song(SONG);
        while (!hero_is_out) sleep(2);
        sleep(60);
        U8(0x800d826e) = 1;
        self->a0 = 1;
        spawn(ANYBODY, next_level);
        leave();
    }
    sound_from_giant(0x1ec);
    begin_motion(ROARS);
    play_motion();
    self->a0 = 1;
    if (!hero->health) spawn(ANYBODY, lose_life); else spawn(ANYBODY, next_level);
    for (;;) play_motion();
}
