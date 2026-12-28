// The big guards of the Prison and the Bridge, made of meshes. The first has a spear, one throws fire and the last
// one lightning. Each stays about the place where he stands.
#include "giants.h"

TRY_AS(1, 1)

GLOBAL(ptr<proc>, guard, 0x800d7fbc);
GLOBAL(ptr<mesh>, guard_pieces, 0x800d8314);
GLOBAL(u32, guard_motions, 0x800d7f70);
GLOBAL(s32, guard_fights, 0x800d7674);
GLOBAL(s32, left_end, 0x800d7fdc);
GLOBAL(s32, right_end, 0x800d8000);
GLOBAL(s16, shoves, 0x800d8022);                                // 0: the next hard blow shoves him, others he fends off
GLOBAL(s16, low_kicks, 0x800d81f8);                             // one after the other
GLOBAL(s32, last_low_kick, 0x800d80c0);
GLOBAL(s32, last_punch, 0x800d81b8);
GLOBAL(s16, had_enough, 0x800d7e54);                            // of low kicks
GLOBAL(s32, fire_is_on, 0x800d7eb8);
enum motions { STANDS, STARTS_WALK, WALKS, TURNS, WAKES, IS_HIT, IS_SHOVED, FALLS, HANDS_UP, PUSHES, SWEEPS, PIERCES, THRUSTS, STRIKES_LOW, FIRES = 15 };
enum { STANDING = 0x303, WALKING = 0x305, TURNING = 0x300, FENDING_OFF = 0x700, STRIKING_BACK, STRIKING = 0x100 };     // proc::action
enum { HEAD = 1, HIP = 6, GUN = 9, OTHER_HIP = 12, OTHER_GUN = 31, SIZE = 112, MUZZLE = 0x8a00 };       // pieces
enum { SPEAR = 31, FIRE_THROWER, LIGHTNING };                   // obj::chr
enum { FAR = 0x168f7, NEAR = 0xf0a5, ARMS_LENGTH = 0x7de4 };
// Of the guard: a0 how far he goes in a step, a2 how long he waits

static bool he_is_there(void) { return guard_fights && guard_motions && giant_obj.at; }
static bool as_guard(void) {                                    // for the trials
    if (!he_is_there()) return false;
    self = guard;
    self->me = giant_obj;
    self->script.at = guard_motions + table<u32>(guard_motions)[any(14)];
    if (any(2)) hero_obj->x = giant_obj->x + give_or_take(250) * 256;
    return true;
}
static void choose_motion(motions n) { set_motion(table<s32>(guard_motions), n); }
static void begin_motion(motions n) { choose_motion(n); guard_pieces->f44 = 0; }
static bool to_the_left(void) { return giant_obj->flags & MIRRORED; }
static s32 piece_x(s32 n) { s32 by = guard_pieces[n].place.t[0] * SIZE >> 8 << 8; return to_the_left() ? by + giant_obj->x : giant_obj->x - by; }
static s32 piece_y(s32 n) { return (guard_pieces[n].place.t[1] * SIZE >> 8 << 8) + giant_obj->y; }
static s32 muzzle_x(void) { return piece_x(GUN) + (to_the_left() ? -MUZZLE : MUZZLE); }

TRY_WITH(guards_piece_touches, 0, 0x800bd400 + any(10) * 24)
TRY_WHEN(guards_piece_touches, he_is_there())
PORT(8008c9a0) u16 guards_piece_touches(const reach *r, s16 always) {
    if (!always && hero->action == REELS) return NO;
    return piece_touches(r, piece_x(r->piece) >> 8, piece_y(r->piece) >> 8);
}

// ---- fire and lightning ----------------------------------------------------------------------------------------------
NOT_TRIED(8008c120, it goes on as long as he does)
PORT(8008c120) void move_his_pictures(void) {                   // the flame, or what turns on the first one's back
    enum { ENGINE = 0x31 };
    ptr<const moving_image> images[4];
    list_images(images);
    auto send_all = [&images] { for (int n = 0; n < 3; n++) { send_one_image((moving_image *)(const moving_image *)images[n]); sleep(2); } };
    if (giant_obj->chr == FIRE_THROWER) for (;;) {
        if (!fire_is_on) { sleep(2); continue; }
        send_all();
        fire_is_on = 0;
    }
    while (giant_obj->z) sleep(2);
    on_stack<request> how;
    how->which = 0;
    play_kept_sound(0x12f, ENGINE, giants_side(), how);
    while (guard_fights && guard->health) {
        send_all();
        how->side = giants_side();
        r800a37a0(ENGINE, (request *)how);
    }
    r800a3c08(ENGINE);
    leave();
}
TRY_WHEN(flame, he_is_there())
PORT(8008d018) void flame(void) {                               // a process: every second time a tongue of it, every fourth smoke
    GLOBAL(u8, count, 0x800d7c40);
    s32 x = muzzle_x(), y = piece_y(GUN) + 0x1200;
    if (!(count & 1)) {
        u32 own = U32(OWN);
        self->me = nullptr;
        U32(OWN) = guard_motions;
        show_burst(16, guard_motions + 0x46b8, x, y, 0, 0);
        U32(OWN) = own;
    }
    if (!(count++ & 3)) {
        self->me = nullptr;
        show_burst(3, U32(OWN) + 0x42d0, x, y, 0, 0);
        self->me->speed = give_or_take(0x12000);
        self->me->fall = -0x22000;
    }
    leave();
}
struct beam {                                                   // of the Bridge
    s16 dx, dy, dz; u8 f06[0x24 - 6];
    s32 life; u8 f28[0x34 - 0x28];
    s32 x, y, z; u8 f40[0x52 - 0x40];
    s16 w, h;
};
GLOBAL(beam, lightning, 0x80136718);
static_assert(offsetof(beam, life) == 0x24 && offsetof(beam, x) == 0x34 && offsetof(beam, w) == 0x52, "beam");
static void end_lightning(void) { lightning.life = 0; stop_sound(0x211); }
TRY_WHEN(aim_lightning, he_is_there() && level == BRIDGE)
PORT(8008d22c) void aim_lightning(void) {
    if (end_sound(0x211) != 3) play_sound(0x211, 0, 0);
    bool left = to_the_left();
    lightning.dx = left ? -190 : 190;
    lightning.dy = 90;
    lightning.w = 50;
    lightning.h = 54;
    lightning.dz = 0;
    self->a1 = piece_y(GUN);
    lightning.x = (piece_x(GUN) + (left ? -0xc800 : 0x7800)) >> 8;
    lightning.z = 0;
    lightning.life = 7;
    lightning.y = (piece_y(GUN) - 0x1200) >> 8;
    leave();
}

// ---- explosions all over a giant: a0 is the list of their places. The last one comes first ----------------------------------
struct explosion { s16 x, y, wait; };
GLOBAL(u8, explosions_left, 0x800d8108);
NOT_TRIED(8008d3c4, its list belongs to whoever starts it)
PORT(8008d3c4) void explode_all_over(void) {
    enum : u32 { STONE_GIANTS = 0x800d7e40 };
    enum { BANG = 14 };
    const explosion *list = at_address<explosion>(self->a0);
    while (explosions_left) {
        const explosion &e = list[explosions_left - 1];
        u32 own = U32(OWN);
        bool a_guard = level == PRISON || level == BRIDGE;
        u32 file = a_guard ? guard_motions : U32(STONE_GIANTS);
        self->me = nullptr;
        U32(OWN) = file;
        s32 by = e.x << 8;
        show_burst(BANG, file + (a_guard ? 0x46dc : 0x41fc), to_the_left() ? giant_obj->x + by : giant_obj->x - by, giant_obj->y + (e.y << 8), 0, 0x30);
        self->me->flags &= ~0x1000;
        play_sound(a_guard ? 0x228 : 0xdb, 0, side_of_x(self->me->x));
        if (!a_guard && explosions_left == 3) play_sound(0xdc, 0, 0x3f);
        U32(OWN) = own;
        self->a8 = 1;
        self->a9 = 1;
        spawn(ANYBODY, shake_by);
        sleep(e.wait);
        explosions_left--;
    }
    leave();
}

// ---- he strikes ------------------------------------------------------------------------------------------------------------------
enum : u32 { SWEEP_REACH = 0x800bd400, PUSH_REACH = 0x800bd418, LOW_REACH = 0x800bd430, UP_REACH = 0x800bd448, SPEAR_REACH = 0x800bd460, THRUST_REACH = 0x800bd490,
    FIRE_REACH = 0x800bd4c0, LIGHTNING_REACH = 0x800bd4d8 };
static void strike_once(motions how, s32 from, s32 to, u32 which, u16 hurt, addr reaction, s32 more = -1) {
    begin_motion(how);
    const motion *m = now_playing();
    bool done = false;
    s32 n;
    do {
        n = next_pose();
        if (!done && n >= from && n <= to && guards_piece_touches(table<reach>(which) + (which == THRUST_REACH && n != from), 0) == YES) {
            if (more >= 0) hero->a9 = more;
            hurt_hero(hurt, reaction, giant_obj->x);
            done = true;
        }
        sleep(2);
    } while (n < m->frames - 1);
}
TRY_WHEN(guard_sweeps, as_guard())
PORT(8008e2ac) void guard_sweeps(void) { strike_once(SWEEPS, -1, 4, SWEEP_REACH, 8, AT(be_struck_by_stone)); }
TRY_WHEN(guard_pushes, as_guard())
PORT(8008e3b0) void guard_pushes(void) { strike_once(PUSHES, -1, 4, PUSH_REACH, 8, AT(be_struck_by_stone)); }
TRY_WHEN(guard_strikes_low, as_guard())
PORT(8008e4b4) void guard_strikes_low(void) { strike_once(STRIKES_LOW, 11, 13, LOW_REACH, 16, AT(be_struck_hard), 0); }
TRY_WHEN(guard_strikes_up, as_guard())
PORT(8008e5c0) void guard_strikes_up(void) { strike_once(HANDS_UP, 14, 16, UP_REACH, 16, AT(be_blown_up)); }
TRY_WHEN(guard_thrusts, as_guard())
PORT(8008e888) void guard_thrusts(void) { strike_once(THRUSTS, 12, 16, THRUST_REACH, 16, AT(be_struck_hard), 1); }
TRY_WHEN(guard_pierces, as_guard())
PORT(8008e6c8) void guard_pierces(void) {                       // and pulls the spear out again, twice
    enum { GOES_ON, IN, PULLS_BACK };
    enum { TIP = 13, DEEP = 18 };
    begin_motion(PIERCES);
    const motion *m = now_playing();
    bool done = false;
    s32 n, what = GOES_ON, next = GOES_ON;
    do {
        if (what == PULLS_BACK) { n = pose_before(); if (n == TIP) next = GOES_ON; }
        else { n = next_pose(); if (what == IN && n == DEEP) next = PULLS_BACK; }
        if (!done && n >= TIP && n <= DEEP && guards_piece_touches(table<reach>(SPEAR_REACH) + !to_the_left(), 1) == YES) {
            hero->a8 = giant_obj->x;
            u16 hurt = hero->in_air ? 16 : 25;
            take_health(hero, &hurt);
            done = true;
            hero->a9 = hero->in_air ? 1 : n;
            if (!hero->in_air) next = IN;
            hero->func = hero->in_air ? AT(be_struck_hard) : AT(be_pierced);
            make_do(hero->func, hero);
        }
        sleep(2);
        what = next;
    } while (n < m->frames - 1);
}
static s32 where_it_meets_him(void) {                           // the stream goes down with the distance
    s32 away = absolute(muzzle_x() - hero_obj->x) >> 8;
    return giant_obj->y + (hero_obj->height << 9) - ((FEET - away * 64 / 512) << 9);
}
static bool he_shields(void) { return (hero->action & ~1) == 0x700; }
static void burn_hero(void) {
    hero->a9 = where_it_meets_him();
    u16 hurt = he_shields() ? 3 : 5;
    take_health(hero, &hurt);
    hero->a8 = hero_obj->x < giant_obj->x ? -2 : 2;
    if (!he_shields() || !hero->health) make_do(AT(be_hit_from), hero);
    else spawn_at(ANYBODY, 0x8013538c);
}
enum { LEVEL = 9, STILL_LEVEL = 11, DOWN = 12, AGAIN = 7, TIMES = 6 };              // poses of who fires
TRY_WHEN(guard_throws_fire, as_guard() && level == BRIDGE)
PORT(8008e9a0) void guard_throws_fire(void) {
    begin_motion(FIRES);
    const motion *m = now_playing();
    s32 n, left = TIMES;
    u32 touched = 0, bursts = 0, flames = 0;                    // the original begins the last two with what a register holds
    do {
        n = next_pose();
        if ((n == LEVEL || n == STILL_LEVEL) && guards_piece_touches(table<reach>(FIRE_REACH), 1) == YES && hero->health && !(touched++ & 3)) burn_hero();
        if (!(flames++ & 1)) {
            if (!(bursts++ & 1)) play_sound(0x216, 0, 0);
            if (!(bursts & 3)) play_sound(dice(3) + 0x218, 0, 0);
            fire_is_on = 1;
            spawn(ANYBODY, flame);
        }
        if (n >= DOWN && left > 0) { left--; guard_pieces->f44 = AGAIN; }
        sleep(2);
    } while (n < m->frames - 1);
    guard->a2 = 30;
}
TRY_WHEN(guard_throws_lightning, as_guard() && level == BRIDGE)
PORT(8008ecf8) void guard_throws_lightning(void) {
    enum { GATHERS = 17 };
    begin_motion(FIRES);
    const motion *m = now_playing();
    s32 n, left = TIMES, waited = 0;
    u32 touched = 0;
    do {
        waited++;
        n = next_pose();
        if (n == LEVEL) {
            if (waited >= GATHERS && guards_piece_touches(table<reach>(LIGHTNING_REACH), 0) == YES && hero->health && !(touched++ & 1)) {
                S32(0x80136a64) = where_it_meets_him();
                u16 hurt = he_shields() ? 3 : 5;
                if (take_health(hero, &hurt) == YES) send(hero, hero->in_air ? AT(fall_back) : AT(hero_control));
                spawn_at(ANYBODY, 0x801352b4);
            }
            fire_is_on = 1;
            spawn(ANYBODY, aim_lightning);
        }
        if (n >= DOWN && left > 0) { left--; guard_pieces->f44 = AGAIN; }
        sleep(2);
    } while (n < m->frames - 1);
    end_lightning();
    guard->a2 = 30;
}

// ---- he walks, turns and thinks -------------------------------------------------------------------------------------------------
TRY_WHEN(guard_changes_sides, as_guard())
PORT(8008f31c) void guard_changes_sides(void) {
    giant_obj->flags ^= MIRRORED;
    giant_obj->fae ^= 0x800;
    hero_obj->fec = to_the_left() ? 60 : 50;
    guard->a0 = -guard->a0;
}
static void turn_at_once(void) { if (faces_hero() == NO) guard_changes_sides(); }
static void stop_walking(void) {
    if (self->action != WALKING || faces_hero() != YES) return;
    choose_motion(WALKS);
    guard_pieces->f44 = 6;
    play_motion_back();
}
static void begin_to_stand(void) { guard_pieces->f44 = 0; self->action = STANDING; choose_motion(STANDS); }
TRY_WHEN(guard_stands, as_guard())
PORT(8008dc04) void guard_stands(void) {
    stop_walking();
    if (self->action != STANDING) { begin_to_stand(); return; }
    next_pose();
    sleep(4);
}
TRY_WHEN(guard_fends_off, as_guard())
PORT(8008e150) void guard_fends_off(void) {
    enum { UP = 3, LONG_ENOUGH = 61 };
    self->action = FENDING_OFF;
    begin_motion(HANDS_UP);
    const motion *m = now_playing();
    s32 n = 0, waited = 0;
    bool back = false;
    sound_from_giant(0x209);
    for (;;) {
        if (back) n = pose_before();
        else if (n < UP) n = next_pose();
        else waited++;
        if (waited >= LONG_ENOUGH || !hero->in_air) back = true;
        if (back && hero->in_air) { back = false; waited = 0; }
        sleep(2);
        if (back ? n < 2 : n >= m->frames - 1) return;
    }
}
static bool leaps_at_him(s32 away) {
    s32 speed = hero_obj->speed;
    if (away > FAR || !hero->in_air || !(speed > 0 ? to_the_left() : speed < 0 && !to_the_left())) return false;
    return chance((1000 - (s16)guard->health * 10) >> 1) == YES;
}
static s32 from_hero(void) { return absolute(hero_obj->x - giant_obj->x); }
static void walk_sound(s32 n) { if (n == 17 || n == 33) { sound_from_giant(0x208); sound_from_giant(0x22d); } }
static bool is_step(s32 n) { return (n >= 6 && n <= 16) || (n >= 22 && n <= 32); }
enum { ROUND = 37 };                                            // the pose after which he takes the next two steps

NOT_TRIED(8008dcc0, its first look at a register is at what somebody left there)
PORT(8008dcc0) void guard_walks(void) {
    s32 step = guard->a0, away = from_hero(), n = 0;
    if (leaps_at_him(away)) { guard_fends_off(); become(think_as_guard); }
    if (away <= NEAR) return;
    self->action = WALKING;
    guard_pieces->f44 = 0;
    choose_motion(WALKS);
    while (!(away <= ARMS_LENGTH && slides(hero->action))) {
        if ((from_hero() <= NEAR && n == ROUND) || faces_hero() != YES) return;
        walk_sound(n);
        n = next_pose();
        if (n == ROUND) guard_pieces->f44 = 5;
        if (is_step(n)) {
            s32 to = giant_obj->x + step;
            if (step < 0 && to < left_end) { giant_obj->x = left_end; return; }
            if (step > 0 && to > right_end) { giant_obj->x = right_end; return; }
            giant_obj->x = to;
        }
        if (leaps_at_him(away)) { guard_fends_off(); become(think_as_guard); }
        sleep(2);
        away = from_hero();
    }
}
static void his_own_weapon(void (*else_)(void)) {
    if (giant_obj->chr == FIRE_THROWER) guard_throws_fire();
    else if (giant_obj->chr == LIGHTNING) guard_throws_lightning();
    else else_();
}
TRY_WHEN(guard_chooses_blow, as_guard())
PORT(8008efc4) void guard_chooses_blow(void) {
    enum { LONG_WAY = 0xd622 };
    if (hero->action == DEAD) return;
    s32 n = dice(3) + 0x209;
    sound_from_giant(n);
    s32 away = from_hero();
    auto in_his_place = [] { return left_end < giant_obj->x && giant_obj->x < right_end; };
    if (away < ARMS_LENGTH && slides(hero->action) && in_his_place()) { self->action = STRIKING; guard_sweeps(); return; }
    stop_walking();
    self->action = STRIKING;
    s32 does = hero->action;
    bool low = does == 0x302 || does == 0x106 || does == 0x107 || does == 0x108 || slides(does);
    if (away < ARMS_LENGTH || slides(hero->action)) {
        if (low && in_his_place()) guard_sweeps();
        else if (chance(500) == YES) guard_pushes();
        else if (chance(250) != YES && giant_obj->chr == SPEAR) guard_pierces();
        else guard_strikes_low();
        return;
    }
    if (away > LONG_WAY) { his_own_weapon(guard_pierces); return; }
    s32 what = dice(100);
    if (what < 33) guard_strikes_up();
    else if (what < 66) guard_strikes_low();
    else his_own_weapon(guard_thrusts);
}
TRY_WHEN(think_as_guard, as_guard())
PORT(8008f384) void think_as_guard(void) {
    guard_stands();
    if (faces_hero() == NO) {
        self->action = TURNING;
        choose_motion(TURNS);
        sound_from_giant(0x209);
        guard_pieces->f44 = 0;
        if (!turn_giant()) guard_changes_sides();
        become(think_as_guard);
    }
    while (guard->a2 || hero->action == DEAD) { next_pose(); guard->a2--; sleep(4); }
    guard_walks();
    guard_chooses_blow();
    become(think_as_guard);
}
NOT_TRIED(8008f57c, it goes on as long as the fight does)
PORT(8008f57c) void keep_hero_off_guard(void) {
    enum { ROOM = 0x5dc0 };
    for (; guard_fights; sleep(2)) {
        s32 away = giant_obj->x - hero_obj->x;
        if (absolute(away) >= ROOM || slides(hero->action) || hero->action == REELS) continue;
        hero_obj->x = (away > 0 ? hero_obj->x - ROOM : hero_obj->x + ROOM) + away;
        hero_obj->speed = 0;
    }
    leave();
}

// ---- he is hit -----------------------------------------------------------------------------------------------------------------------
NOT_TRIED(8008c2e0, it can be the end of the process)
PORT(8008c2e0) void hurt_guard(s32 n) {
    s32 by = n * (6 - difficulty) >> 2;
    guard->health -= by > 0 ? by : 1;
    if ((s16)guard->health > 0) return;
    guard->health = 0;
    if (self != guard) { send(guard, AT(guard_falls)); return; }
    become(guard_falls);
}
TRY_WHEN(guard_strikes_back, as_guard())
PORT(8008ca90) void guard_strikes_back(void) {
    guard->action = STRIKING_BACK;
    turn_at_once();
    hurt_guard(1);
    one_from_giant(3, 4, 0);
    one_from_giant(0x20d, 0x20e, 0);
    if (chance(500) == YES) guard_sweeps(); else guard_pushes();
    become(think_as_guard);
}
TRY_WHEN(guard_is_hit, as_guard())
PORT(8008cc0c) void guard_is_hit(void) {
    last_punch = now;
    turn_at_once();
    hurt_guard(2);
    guard->action = REELS;
    one_from_giant(3, 4, 0);
    one_from_giant(0x20e, 0x20f, 0);
    begin_motion(IS_HIT);
    play_motion();
    become(think_as_guard);
}
enum { AFTER_KICKS = -1, BY_THE_BLAST = -2 };                   // shoves
TRY_WHEN(guard_is_shoved, as_guard())
PORT(8008cdc0) void guard_is_shoved(void) {
    enum { WALL = 0xdc00, SLIDES = 11 };
    s32 why = shoves;
    if (why == AFTER_KICKS) { shoves = 0; had_enough = 1; }
    if (why == BY_THE_BLAST) shoves = 0;
    if (shoves) { guard_fends_off(); become(think_as_guard); }
    shoves++;
    if (why != AFTER_KICKS) had_enough = low_kicks = 0;
    if (why >= 0) hurt_guard(7);
    turn_at_once();
    guard->action = REELS;
    s32 by = guard->a0 > 0 ? -0x6aa : 0x6aa, n;
    sound_from_giant(0x14);
    sound_from_giant(0x209);
    begin_motion(IS_SHOVED);
    const motion *m = now_playing();
    do {
        n = next_pose();
        s32 to = giant_obj->x + by;
        if (n < SLIDES && left_end - WALL < to && to < right_end + WALL) giant_obj->x = to;
        sleep(2);
    } while (n < m->frames - 1);
    become(think_as_guard);
}
TRY_WHEN(blast_hits_guard, as_guard())
PORT(8008cd90) void blast_hits_guard(void) { shoves = BY_THE_BLAST; hurt_guard(10); guard_is_shoved(); }

TRY_WITH(strike_guard, 0, U32(U32(0x80010fc8 + self->me->chr * 4) + any(24) * 4))
TRY_WHEN(strike_guard, he_is_there())
PORT(8008c3d8) s32 strike_guard(addr which) {
    enum { LOW_KICK = 0x101, HIGH_PUNCH = 0x103, KNEE = 0x105, ROUNDHOUSE = 0x10b, HIGH_KICK, LOW_PUNCH, ELBOW, UPPERCUT = 0x200, SWEEP };
    enum { QUICK = 20, SOON = 100, TOO_SLOW = -1 };
    auto part = [](s32 n, s32 axis) { return guard_pieces[n].place.t[axis] * SIZE >> 9; };
    if (giant_obj->z || reaches_giant(at_address<blow>(which), part(OTHER_HIP, 0), part(HIP, 0), part(HEAD, 1), 0) == NO) return NO;
    s32 his = guard->action;
    bool stops_him = false;
    auto shield_sound = [] { one_from_giant(3, 4, 0); };
    auto tell = [&stops_him](addr what) { stops_him = true; send(guard, what); };
    if ((s16)guard->health <= 0) shield_sound();
    else switch (hero->action) {
    case HIGH_PUNCH: case KNEE: case ELBOW:
        if (his == STRIKING_BACK) shield_sound(); else stops_him = true;
        if (now - last_punch < SOON) send(guard, AT(guard_strikes_back));
        else { shoves = 0; send(guard, AT(guard_is_hit)); }
        break;
    case LOW_KICK:
        if (his == STRIKING_BACK) shield_sound();
        else if (low_kicks != TOO_SLOW && (now - last_low_kick < QUICK || !low_kicks)) {
            low_kicks++;
            last_low_kick = now;
            if (low_kicks < 4) tell(had_enough ? AT(guard_strikes_back) : AT(guard_is_hit));
            else if (shoves) tell(AT(guard_strikes_back));
            else { shoves = AFTER_KICKS; tell(AT(guard_is_shoved)); }
        } else { low_kicks = TOO_SLOW; tell(AT(guard_strikes_back)); }
        break;
    case LOW_PUNCH: shield_sound(); hurt_guard(1); break;
    case ROUNDHOUSE: case HIGH_KICK:
        if (his == REELS || his == TURNING) { hurt_guard(1); shield_sound(); one_from_giant(0xaf, 0xb0, 6); break; }
        // falls through
    case UPPERCUT: case SWEEP:
        if (his == FENDING_OFF) shield_sound(); else tell(AT(guard_is_shoved));
        break;
    default: return NO;
    }
    if (level == BRIDGE && stops_him) end_lightning();
    return YES;
}

// ---- he appears, and falls -----------------------------------------------------------------------------------------------------------------
static void set_him_up(s32 waits_for) {
    last_foe = guard;
    giant_obj->scale_x = giant_obj->scale_y = SIZE;
    giant_obj->flags |= MIRRORED;
    hero_obj->fec = 60;
    guard->a0 = -0x805;
    guard->a2 = 0;
    guard->a3 = waits_for;
}
static void show_text_and_wait(void) { spawn(ANYBODY, show_wait); sleep(4); }
static void no_blows_yet(void) { low_kicks = 0; last_punch = last_low_kick = now; }

NOT_TRIED(8008f794, it reads the disc)
PORT(8008f794) void wake_guard_of_prison(void) {                // he comes out of the background
    enum { PLACE = 0x8e8000, BEHIND = 0x37226, FACING_US = 0x400 };
    guest<>(0x801360ac);
    guard_fights = 1;
    left_end = 0x8ad200;
    right_end = 0x921600;
    S32(0x800d7630) = 4;
    guard = self;
    no_blows_yet();
    bool first = stage != 9;
    if (first) {
        show_text_and_wait();
        kill_all(PLACER, 0xffff);
        remove_fighters();
        free_from(U32(0x800d7ed4));
        load_file_for(0x800d7f70, 0x4e);
        load_file_for(0x800d8238, 0x50);
        unpack_to = take_memory(0xcb20);
        show_loading = 0;
    }
    take_meshes(at_address<u32>(U32(0x800d8238)));
    start_moving_images(2);
    self->me = giant_obj;
    giant_obj->chr = SPEAR;
    guard->health = health_at_first[SPEAR];
    S16(0x800d8020) = 0;
    set_him_up(-6);
    giant_obj->x = PLACE;
    giant_obj->y = -0x2d00;
    giant_obj->z = BEHIND;
    if (first) {
        giant_obj->fae = FACING_US;
        begin_motion(WAKES);
        next_pose();
        play_motion();
        begin_motion(STANDS);
        sound_from_giant(0xac, 6);
        for (int i = 0; i < 15; i++) { next_pose(); sleep(4); }
        begin_motion(WALKS);
        s32 n = 0;
        while (giant_obj->z >= 2 || n != ROUND) {
            n = next_pose();
            walk_sound(n);
            if (n == ROUND) guard_pieces->f44 = 5;
            if (is_step(n)) giant_obj->z += guard->a0;
            if (giant_obj->z <= 0) giant_obj->z = 1;
            sleep(2);
        }
        giant_obj->z = 1;
        spawn(ANYBODY, keep_hero_off_guard);
        choose_motion(WALKS);
        guard_pieces->f44 = 6;
        play_motion_back();
        choose_motion(STARTS_WALK);                             // he turns to the side
        if (faces_hero() == NO) {
            guard_pieces->f44 = 0;
            play_motion();
            giant_obj->fae = 0;
            guard_changes_sides();
        } else {
            giant_obj->fae = 0;
            guard_pieces->f44 = now_playing()->frames;
            play_motion_back();
        }
    } else {
        spawn(ANYBODY, keep_hero_off_guard);
        giant_obj->fae = 0;
    }
    begin_to_stand();
    giant_obj->z = 0;
    shoves = had_enough = 0;
    stage = 9;
    become(think_as_guard);
}
TRY_WHEN(change_guns, guard_pieces.at)
PORT(8008fcd0) void change_guns(void) {
    mesh one = guard_pieces[GUN];
    guard_pieces[GUN] = guard_pieces[OTHER_GUN];
    guard_pieces[OTHER_GUN] = one;
}
NOT_TRIED(8008feb0, it reads the disc)
PORT(8008feb0) void wake_guard_of_bridge(void) {                // a0: who it is
    enum { KEEPER = 0x18, PLACE = 0x10000, OUT_OF_SIGHT = 20000, OTHERS = 0x50 };
    U8(0x800d7ad4) = 1;
    guard = self;
    giant_obj->chr = self->a0;
    self->action = 0;
    sleep(2);
    giant_obj->look &= ~HIDDEN;
    no_blows_yet();
    guard_pieces[OTHER_GUN].place.t[1] += OUT_OF_SIGHT;
    guard_fights = 1;
    S32(0x800d7630) = 4;
    left_end = giant_obj->x - PLACE;
    right_end = giant_obj->x + PLACE;
    if (!find_process(KEEPER, 0xffff)) spawn(KEEPER, keep_hero_off_guard);
    kill_all(PLACER, 0xffff);
    remove_fighters();
    u32 &small_ones = U32(0x800d7ec4);
    if (small_ones) { free_from(small_ones); small_ones = 0; }
    else kill_all(OTHERS, 0xffff);
    show_text_and_wait();
    load_file_for(0x800d7f70, 0x4e);
    self->me = giant_obj;
    guard->health = health_at_first[giant_obj->chr];
    set_him_up(-6);
    giant_obj->fae = 0;
    giant_obj->z = 0;
    show_loading = 0;
    S16(0x800d8020) = shoves = had_enough = 0;
    become(think_as_guard);
}
NOT_TRIED(80090120, it waits for the hero)
PORT(80090120) void show_guard_far_away(void) {                 // he gets up behind the bars. a0: the process that is told
    enum { HERO_COMES = 0x419cdf, UP = 12, FACING_US = 0x400, PIECES = 15 };
    proc *who = at_address<proc>(self->a0);
    self->me = giant_obj;
    S32(0x800d7630) = 4;
    show_loading = 0;
    S16(0x800d8020) = 0;
    giant_obj->y = 0xc000;
    giant_obj->z = 0x3200;
    giant_obj->scale_x = giant_obj->scale_y = SIZE;
    guard = self;
    giant_obj->x = 0x430100;
    giant_obj->flags |= MIRRORED;
    self->a0 = -0x805;
    self->health = 100;
    self->a3 = -6;
    self->a2 = 0;
    giant_obj->fae = FACING_US;
    for (int n = 0; n < PIECES; n++) guard_pieces[n].band = fighters_depth + 1;
    begin_motion(STARTS_WALK);
    const motion *m = now_playing();
    next_pose();
    while (hero_obj->x <= HERO_COMES) sleep(2);
    s32 n, turn = 0;
    do {
        n = next_pose();
        if (++turn == UP) who->a0 = 0;
        sleep(2);
    } while (n < m->frames - 1);
    begin_to_stand();
    for (;;) { next_pose(); sleep(4); }
}

struct door { s32 x; u8 f04[0x10]; u32 how; };                  // that he leaves open: a wall of the level
static void open_way(u32 at) { door *d = table<door>(at); d->how &= ~0x8000u; d->x = giant_obj->x; }
static void next_checkpoint(s32 guard_number, s16 next, u32 way) {
    stage = next;
    U8(0x80136a68) |= 1 << (guard_number - 1);
    play_sound(0x3b, 0, 0);
    spawn(ANYBODY, show_checkpoint);
    open_way(way);
}
NOT_TRIED(8008d688, it reads the disc)
PORT(8008d688) void guard_falls(void) {
    enum { KEEPER = 0x18 };
    give_points(guard, 100);
    hero_waits = 1;
    set_may(hero_obj, 0x800acb80);
    eye.limited = 1;
    busy = 1;
    S16(0x800d7a94) = 1;
    eye.pace_step = 8;
    eye.pace = 0;
    eye.left = eye.right = giant_obj->x;
    if (level == BRIDGE) end_lightning();
    explosions_left = 12;
    guard->action = REELS;
    self->a0 = 0x800bd3b8;
    spawn(ANYBODY, explode_all_over);
    while (explosions_left) sleep(2);
    self->a8 = 1;
    self->a9 = 3;
    spawn(ANYBODY, shake_by);
    play_sound(0x229, 0, 0x3f);
    begin_motion(FALLS);
    play_motion();
    S16(0x800d7a94) = 0;
    eye.limited = 0;
    eye.pace = 0;
    guard_fights = 0;
    if (level == PRISON) open_way(0x8013660c);
    if (level == BRIDGE) {
        s32 which = U8(0x80136a6c);
        if (which == 1) next_checkpoint(1, 4, 0x801367b0);
        if (which == 2) next_checkpoint(2, 6, 0x80136810);
        if (which == 3) next_checkpoint(3, 8, 0x801367e0);
        sleep(180);
    }
    giant_obj->look |= HIDDEN;
    if (level == PRISON) take_out(giant_obj, &scene);
    begin_motion(STANDS);
    next_pose();
    last_foe = nullptr;
    sleep(4);
    sleep(60);
    free_from(guard_motions);
    if (level == PRISON) {
        unpack_to = 0x800ecb98;
        show_text_and_wait();
        load_file_for(0x800d7ed4, 0x99);
        load_file_for(0x800d7ec4, 0x97);
        guest<>(0x801316e8);
        spawn(PLACER, place_foes);
        show_loading = 0;
        guest<>(0x801360ac);
        stage = 10;
    }
    if (level == BRIDGE) {
        show_text_and_wait();
        load_file_for(0x800d7ec4, 0x97);
        load_file_for(0x800d7ed8, 0x9a);
        kill_all(KEEPER, 0xffff);
        spawn(PLACER, place_foes);
        show_loading = 0;
    }
    U8(0x800d7ad4) = 0;
    hero_waits = 0;
    eye.pace_step = 64;
    sleep(4);
    leave();
}
