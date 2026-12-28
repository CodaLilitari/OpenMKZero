// The machine at the end of the Bridge: it walks on two legs and has a gun that throws lightning.
#include "giants.h"

TRY_AS(1, 1)

GLOBAL(ptr<proc>, machine, 0x80136a70);
GLOBAL(ptr<obj>, machine_obj, 0x800d81f4);
GLOBAL(ptr<mesh>, machine_pieces, 0x800d809c);
GLOBAL(u32, machine_motions, 0x80136a5c);
GLOBAL(u8, machine_fights, 0x800d7eee);
GLOBAL(u8, is_provoked, 0x80136a6d);                            // by a kick against its legs: it does not wait
GLOBAL(u8, hesitated, 0x80136a4a);
GLOBAL(s32, left_end, 0x800d7fdc);
GLOBAL(s32, right_end, 0x800d8000);
enum motions { STANDS, WALKS, SHOOTS, STARTS_WALK, IS_HIT, STRIKES, STRIKES_UP, IS_SHOVED, TURNS = 10, FALLS_LEFT, FALLS_RIGHT };
enum { STANDING = 0x303, WALKING = 0x305, TURNING = 0x300 };    // proc::action
enum { LEG, BODY, GUN, PIECES = 19, SIZE = 128, LIGHTNING_RUNS = 0x21c, KEEPER = 0x18 };
// Of its process: a0 how far it goes in a step, a2 how long it waits, a4 that it goes nearer no matter how near it is

static bool it_is_there(void) { return has_code_of("bridge") && machine_fights && machine_motions && machine_obj.at; }
static bool as_machine(void) {                                  // for the trials
    if (!it_is_there()) return false;
    self = machine;
    self->me = machine_obj;
    self->script.at = machine_motions + table<u32>(machine_motions)[any(13)];
    if (any(2)) hero_obj->x = machine_obj->x + give_or_take(250) * 256;
    return true;
}
static void choose_motion(motions n) { set_motion(table<s32>(machine_motions), n); }
static void begin_motion(motions n) { choose_motion(n); machine_pieces->f44 = 0; }
static bool to_the_left(void) { return machine_obj->flags & MIRRORED; }
static s32 piece_x(s32 n) { s32 by = machine_pieces[n].place.t[0] * SIZE >> 8 << 8; return to_the_left() ? by + machine_obj->x : machine_obj->x - by; }
static s32 piece_y(s32 n) { return (machine_pieces[n].place.t[1] * SIZE >> 8 << 8) + machine_obj->y; }
static void sound_from_it(s32 n) { play_sound(n, 0, side_of_x(machine_obj->x)); }
static void one_from_it(s32 one, s32 other) { s32 n = chance(500) == YES ? one : other; sound_from_it(n); }
static s32 from_hero(void) { return absolute(hero_obj->x - machine_obj->x); }
struct as_giant {                                               // what giants.cpp measures from
    ptr<obj> was;
    as_giant() : was(giant_obj) { giant_obj = machine_obj; }
    ~as_giant() { giant_obj = was; }
};
TRY_WITH(machine_touches, 0, any(2) ? 0x80136a10 : 0x80136a28)
TRY_WHEN(machine_touches, it_is_there())
PORT(bridge, 80135d2c) u16 machine_touches(const reach *r, s16 always) {
    as_giant now_;
    if (!always && hero->action == REELS) return NO;
    return piece_touches(r, piece_x(r->piece) >> 8, piece_y(r->piece) >> 8);
}

// ---- it walks, turns and thinks -----------------------------------------------------------------------------------------------
static void machine_turns(void) {
    machine_obj->flags ^= MIRRORED;
    machine_obj->fae ^= 0x800;
    hero_obj->fec = to_the_left() ? 60 : 50;
    machine->a0 = -machine->a0;
}
TRY_WHEN(machine_walks, as_machine())
PORT(bridge, 8013476c) void machine_walks(void) {
    enum { FAR = 0x1839c, NEAR = 0x9d24, SLIDES = 0x210 };
    s32 step = machine->a0;
    if (from_hero() <= FAR && !machine->a4) return;
    machine->a4 = 0;
    begin_motion(STARTS_WALK);
    play_motion();
    begin_motion(WALKS);
    self->action = WALKING;
    while (!(from_hero() <= NEAR && hero->action == SLIDES) && from_hero() > NEAR && faces_hero() == YES) {
        s32 n = next_pose();
        if (n == 8 || n == 23) sound_from_it(0x221);
        s32 to = machine_obj->x + step;
        if (step < 0 && to < left_end) { machine_obj->x = left_end; return; }
        if (step > 0 && right_end < to) { machine_obj->x = right_end; return; }
        machine_obj->x = to;
        sleep(2);
    }
}
TRY_WHEN(think_as_machine, as_machine())
PORT(bridge, 80134a28) void think_as_machine(void) {
    machine->a4 = 0;
    if (is_provoked) machine_attacks();
    if (self->action == WALKING && faces_hero() == YES) {
        choose_motion(WALKS);
        machine_pieces->f44 = 6;
        play_motion_back();
    }
    if (self->action != STANDING) {
        machine_pieces->f44 = 0;
        self->action = STANDING;
        choose_motion(STANDS);
    } else { next_pose(); sleep(2); }
    if (faces_hero() == NO) {
        self->action = TURNING;
        begin_motion(TURNS);
        if (!turn_giant()) machine_turns();
        play_sound(0x220, 0, 0x40);
        become(think_as_machine);
    }
    while (machine->a2 || hero->action == DEAD) {
        next_pose();
        machine->a2--;
        if (is_provoked) { machine->a2 = 0; break; }
        sleep(2);
    }
    machine_walks();
    machine_attacks();
    become(think_as_machine);
}
NOT_TRIED(bridge, 80134d50, it goes on as long as the fight does)
PORT(bridge, 80134d50) void keep_hero_off_machine(void) {
    enum { ROOM = 0x5dc0, PUSHED = 0x7d00, SLIDES = 0x210 };
    for (; machine_fights; sleep(2)) {
        s32 away = machine_obj->x - hero_obj->x;
        if (absolute(away) >= ROOM || hero->action == SLIDES || hero->action == REELS) continue;
        hero_obj->x = (away > 0 ? hero_obj->x - PUSHED : hero_obj->x + PUSHED) + away;
        hero_obj->speed = 0;
    }
    leave();
}

// ---- it attacks ------------------------------------------------------------------------------------------------------------------------
TRY_WHEN(sparks_at_hero, has_code_of("bridge"))
PORT(bridge, 801352b4) void sparks_at_hero(void) {              // a process: where the lightning meets him
    self->me = nullptr;
    play_sound(0x145, 0, side_of_x(hero_obj->x));
    show_burst(3, U32(OWN) + 0x42d0, ahead_of(hero_obj, 0x1e00), S32(0x80136a64) - 0x6c00, 0, 0);
    self->me->speed = give_or_take(0x12000);
    self->me->fall = -0x32000;
    sleep(4);
    leave();
}
TRY_WHEN(bleed_from_fire, has_code_of("bridge"))
PORT(bridge, 8013538c) void bleed_from_fire(void) {             // a process
    self->script.at = hero->a8;
    self->a8 = ahead_of(hero_obj, 0x1e00);
    self->a1 = 0;
    self->a2 = 0;
    self->a0 = hero_obj->z;
    spawn(ANYBODY, bleed_as_told);
    leave();
}
static void light_the_beam(bool left) {
    static const u8 colour[] = {200, 200, 128}, glow[] = {64, 0, 0};
    lightning.dx = left ? -200 : 200;
    lightning.dy = 120;
    memcpy(lightning.colour, colour, sizeof colour);
    memcpy(lightning.glow, glow, sizeof glow);
    lightning.w = 48;
    lightning.h = 128;
    lightning.life = 4;
}
static void end_lightning(void) { stop_sound(LIGHTNING_RUNS); lightning.life = 0; }
static void lightning_meets_hero(void) {
    enum { MUZZLE = 0x8a00 };
    s32 away = absolute(piece_x(GUN) + (to_the_left() ? -MUZZLE : MUZZLE) - hero_obj->x) >> 8;
    S32(0x80136a64) = machine_obj->y + (hero_obj->height << 9) - ((FEET - away * 64 / 512) << 9);
    u16 hurt = (hero->action & ~1) == 0x700 ? 3 : 5;
    if (take_health(hero, &hurt) == YES) send(hero, hero->in_air ? AT(fall_back) : AT(hero_control));
    spawn(ANYBODY, sparks_at_hero);
}
TRY_WHEN(machine_shoots, as_machine())
PORT(bridge, 80135424) void machine_shoots(void) {
    enum { SHOT_BEGINS = 12, HITS = 14, WARMS_UP = 21, SIDE = 52 };
    enum : u32 { BEAM = 0x80136a28 };
    TABLE(s16, waits, 0x80136a40, 4);                           // by difficulty
    self->action = 0;
    begin_motion(SHOOTS);
    const motion *m = now_playing();
    s32 n, waited = 0;
    u32 touched = 0;
    do {
        waited++;
        bool left = self->me->flags & MIRRORED;
        lightning.x = (piece_x(GUN) >> 8) - (left ? SIDE : 0);
        lightning.y = piece_y(GUN) >> 8;
        n = next_pose();
        if (n == SHOT_BEGINS) {
            if (end_sound(LIGHTNING_RUNS) != 3) play_sound(LIGHTNING_RUNS, 0, 0x40);
            light_the_beam(left);
        }
        if (n >= HITS && waited >= WARMS_UP && machine_touches(table<reach>(BEAM), 0) == YES && hero->health && !(touched++ & 1)) lightning_meets_hero();
        sleep(2);
    } while (n < m->frames - 1);
    end_lightning();
    machine->a2 = waits[difficulty];
}
static void strike_with_leg(motions how, void (*meets)(u16 *hurt)) {
    begin_motion(how);
    const motion *m = now_playing();
    u16 hurt = 16;
    bool done = false;
    s32 n;
    do {
        n = next_pose();
        if (!done && n >= 5 && n <= 8 && machine_touches(table<reach>(0x80136a10), 0) == YES) { meets(&hurt); done = true; }
        sleep(2);
    } while (n < m->frames - 1);
}
TRY_WHEN(machine_attacks, as_machine())
PORT(bridge, 80135a30) void machine_attacks(void) {
    enum { CLOSE = 80, FAR = 191, WEAK = 25, TIMES = 4 };
    if (hero->action == DEAD) return;
    s32 away = from_hero() >> 8, what = dice(1000);
    if (away > CLOSE && (s16)machine->health < WEAK && ++hesitated >= TIMES) {
        hesitated = 0;
        machine->a4 = 1;
        machine_walks();
        machine_attacks();
    }
    if (away >= FAR && !is_provoked) machine_shoots();
    else if (what > 500) strike_with_leg(STRIKES, [](u16 *hurt) { take_health(hero, hurt); U8(0x800d7ad0) = 1; make_do(AT(take_uppercut), hero); });
    else {
        sound_from_it(0x227);
        strike_with_leg(STRIKES_UP, [](u16 *hurt) { hurt_hero(*hurt, AT(be_blown_up), machine_obj->x); });
    }
    is_provoked = 0;
}

// ---- it is hit ------------------------------------------------------------------------------------------------------------------------------------
static void lose_health(s32 n) {
    machine->health -= n;
    if ((s16)machine->health > 0) return;
    machine->health = 0;
    if (self != machine) send(machine, AT(machine_falls));
    else become(machine_falls);
}
static void take_it(s32 n) { machine->action = REELS; if (faces_hero() == NO) machine_turns(); lose_health(n); }
TRY_WHEN(machine_is_hit, as_machine())
PORT(bridge, 80135e3c) void machine_is_hit(void) {
    take_it(1);
    one_from_it(3, 4);
    one_from_it(0x21d, 0x21e);
    begin_motion(IS_HIT);
    play_motion();
    is_provoked = 1;
    become(think_as_machine);
}
TRY_WHEN(machine_is_shoved, as_machine())
PORT(bridge, 801360d4) void machine_is_shoved(void) {
    enum { BY = 0x83a };
    take_it(5);
    s32 by = machine->a0 > 0 ? -BY : BY, n;
    one_from_it(3, 4);
    sound_from_it(0x220);
    begin_motion(IS_SHOVED);
    const motion *m = now_playing();
    do {
        n = next_pose();
        if (by < 0 ? left_end < machine_obj->x : machine_obj->x < right_end) machine_obj->x += by;
        sleep(2);
    } while (n < m->frames - 1);
    become(think_as_machine);
}
TRY_WITH(strike_machine, 0, U32(U32(0x80010fc8 + self->me->chr * 4) + any(24) * 4))
TRY_WHEN(strike_machine, it_is_there())
PORT(bridge, 801363f0) s32 strike_machine(addr which) {
    enum { LOW_KICK = 0x101, KNEE = 0x105, ROUNDHOUSE = 0x10b, HIGH_KICK, ELBOW = 0x10e, UPPERCUT = 0x200, SWEEP };
    if (machine->action == REELS) return NO;
    auto part = [](s32 n, s32 axis) { return machine_pieces[n].place.t[axis] * SIZE >> 9; };
    const blow *b = at_address<blow>(which);
    bool at_leg = false;
    {
        as_giant now_;
        if (reaches_giant(b, part(GUN, 0) - 20, part(BODY, 0) - 30, part(BODY, 1), 0) == NO) {
            at_leg = true;
            if (reaches_giant(b, part(LEG, 0) + 40, part(LEG, 0), part(LEG, 1), 0) == NO) return NO;
        }
    }
    s32 does = hero->action;
    if ((s16)machine->health <= 0) one_from_it(3, 4);
    else if (does == LOW_KICK) { is_provoked = 1; one_from_it(3, 4); }
    else if (does == KNEE || does == ROUNDHOUSE || does == HIGH_KICK || does == ELBOW || does == UPPERCUT || does == SWEEP)
        send(machine, at_leg ? AT(machine_is_shoved) : AT(machine_is_hit));
    else is_provoked = 1;
    lightning.life = 0;
    stop_sound(LIGHTNING_RUNS);
    return YES;
}

// ---- it wakes, and falls ----------------------------------------------------------------------------------------------------------------------------------
enum : u32 { SMALL_ONES = 0x800d7ec4, SMALL_ONES_TOO = 0x800d7ed8 };
NOT_TRIED(bridge, 80134e18, it reads the disc)
PORT(bridge, 80134e18) void wake_machine(void) {
    enum { MACHINE = 34, PLACE = 0x10000, ROOM_AHEAD = 0xa5800 };
    U8(0x800d7ad4) = 1;
    sleep(2);
    machine_obj->chr = MACHINE;
    self->action = 0;
    machine_fights = 1;
    is_provoked = 0;
    S32(0x800d7630) = 4;
    machine = self;
    machine_obj->look &= ~HIDDEN;
    left_end = machine_obj->x - PLACE;
    right_end = machine_obj->x + ROOM_AHEAD;
    kill_all(PLACER, 0xffff);
    remove_fighters();
    if (U32(SMALL_ONES)) { free_from(U32(SMALL_ONES)); U32(SMALL_ONES) = 0; }
    else kill_all(0x50, 0xffff);
    spawn(ANYBODY, show_wait);
    sleep(4);
    load_file_for(0x80136a5c, 0x2f);
    self->me = machine_obj;
    machine->health = health_at_first[machine_obj->chr];
    show_loading = 0;
    last_foe = machine;
    machine_obj->scale_x = machine_obj->scale_y = SIZE;
    machine_obj->z = 0;
    machine_obj->flags |= MIRRORED;
    hero_obj->fec = 60;
    machine->a0 = -0x1165;
    machine->a2 = 10;
    machine->a3 = -6;
    machine_obj->fae = 0;
    machine_obj->z = 0;
    spawn(KEEPER, keep_hero_off_machine);
    become(think_as_machine);
}
NOT_TRIED(bridge, 80135070, it reads the disc)
PORT(bridge, 80135070) void machine_falls(void) {
    enum : u32 { KEY = 0x80136780 };
    give_points(machine, 100);
    end_lightning();
    machine->action = REELS;
    play_sound(0x220, 0, 0x40);
    for (s32 n = 0; n < PIECES; n++) machine_pieces[n].band = 7;
    machine_pieces->f44 = 0;
    choose_motion(to_the_left() ? FALLS_LEFT : FALLS_RIGHT);
    play_motion();
    play_sound(0x226, 0, 0x40);
    self->a8 = 1;
    self->a9 = 3;
    spawn(ANYBODY, shake_by);
    machine_fights = 0;
    last_foe = nullptr;
    stage = 10;
    U8(0x80136a68) |= 8;
    play_sound(0x3b, 0, 0x40);
    spawn(ANYBODY, show_checkpoint);
    sleep(180);
    appear_at(table<find>(KEY), machine_obj->x);
    kill_all(KEEPER, 0xffff);
    sleep(60);
    free_from(machine_motions);
    spawn(ANYBODY, show_wait);
    sleep(4);
    load_file_for(SMALL_ONES, 0x97);
    load_file_for(SMALL_ONES_TOO, 0x9a);
    spawn(PLACER, place_foes);
    U8(0x800d7ad4) = 0;
    show_loading = 0;
    sleep(4);
    leave();
}
