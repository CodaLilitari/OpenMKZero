// The god of the earth: a giant of stone in the middle of his level. The hero can bring a hanging stone down on him.
#include "giants.h"

TRY_AS(1, 1)

GLOBAL(u32, his_motions, 0x800d7e40);
enum motions { STANDS, STARTS_WALK, WALKS, TURNS, STRIKES_GROUND, HANDS_UP, GRABS = 9, TOSSES, STRIKES_LOW, SWEEPS, IS_HIT = 15, IS_HIT_HARD, IS_SHIFTED,
    IS_CRUSHED, STEPS, FALLS, CRUMBLES };
enum { STANDING = 0x303, WALKING = 0x305, TURNING = 0x300, FENDING_OFF = 0x700, STRIKING = 0x100 };   // proc::action
enum { FOOT = 6, OTHER_FOOT = 11, HAND = 14, HEAD = 1, SIZE = 224, AFTER_WALK = 0x18, OTHER_STEP = 0x37 };      // pieces, poses
GLOBAL(s32, giant_fights, 0x800d7670);
GLOBAL(s16, rages, 0x800d8310);                                 // he strikes the ground: nothing hurts him
GLOBAL(s16, steps_before, 0x800d7e14);                          // he does that
GLOBAL(s16, was_hit_hard, 0x800d7e74);                          // just now: the next one he fends off
GLOBAL(s16, hanging_stone, 0x800d7d84);
// Of the giant: a0 how far he goes in a step, a2 how long he waits, a3 how many steps he has made

static bool he_is_there(void) { return giant_fights && his_motions && giant_obj.at; }
static bool as_giant(void) {                                    // for the trials
    if (!he_is_there()) return false;
    self = giant;
    self->me = giant_obj;
    self->script.at = his_motions + table<u32>(his_motions)[any(22)];
    if (any(2)) hero_obj->x = giant_obj->x + give_or_take(250) * 256;
    return true;
}
static void begin_motion(motions n) { set_motion(table<s32>(his_motions), n); giant_pieces->f44 = 0; }
static bool to_the_left(void) { return giant_obj->flags & MIRRORED; }
static s32 piece_x(s32 n) { s32 by = giant_pieces[n].place.t[0] * SIZE >> 8 << 8; return to_the_left() ? by + giant_obj->x : giant_obj->x - by; }
static s32 piece_y(s32 n) { return (giant_pieces[n].place.t[1] * SIZE >> 8 << 8) + giant_obj->y; }
static u16 touches(u32 which) {
    const reach *r = table<reach>(which);
    return piece_touches(r, piece_x(r->piece) >> 8, piece_y(r->piece) >> 8);
}
TRY_WITH(his_piece_touches, 0, 0x800bd2f0 + any(5) * 24)
TRY_WHEN(his_piece_touches, he_is_there())
PORT(80086f6c) u16 his_piece_touches(const reach *r) { return hero->action == REELS ? (u16)NO : touches(guest_of(r)); }

// ---- the ground shakes ---------------------------------------------------------------------------------------------------
TRY_WHEN(dust_at_foot, as_giant() && with(&proc::a8, any(2) ? FOOT : OTHER_FOOT))
PORT(8008b6c8) void dust_at_foot(void) {                        // a process: a8 is the foot
    s32 kind = 7, x = 0, y = 0;
    if (giant->action == TURNING) kind = 6;
    else if (self->a8 == FOOT && to_the_left()) { kind = 6; x = 0x3200; y = 0x2800; }
    else if (!to_the_left()) {
        if (self->a8 == OTHER_FOOT) { kind = 6; y = 0x1400; }
        else { x = 0x2800; y = -0x1400; }
    } else if (self->a8 == FOOT) x = 0x3200;
    self->me = nullptr;
    show_burst(3, 0x800be960, piece_x(self->a8) + x, giant_obj->y + y, kind, 0x30);
    self->me->fec = -3;
    leave();
}
static void shake_once(void) { self->me.at = 1; self->a8 = 1; spawn(ANYBODY, shake); }
void stamp(s32 foot) {
    shake_once();
    loud_from_giant(0xbb);
    self->a8 = foot;
    spawn(ANYBODY, dust_at_foot);
    self->me = giant_obj;
}

// ---- stones fall ----------------------------------------------------------------------------------------------------------------
PORT(80088980) void be_hit_by_falling_stone(void) {
    drop_load(self->me);
    hero->a8 = hero_obj->flags & MIRRORED ? hero_obj->x - 1 : hero_obj->x + 1;
    take_hit(KNOCKED, 0, 0, 0);
    sound(0x11);
    sound_of_fall();
    play_script(4, 28);
    end_move(self->me);
}
TRY_WHEN(stone_falls, he_is_there())
PORT(80088a34) void stone_falls(void) {
    enum { GROUND = 0xf0000, HEIGHT = 0x1b800, SHIELD = 0x700 };
    sleep(dice(15) * 4);
    if (!make_burst(11, U32(OWN) + 0x1b48, hero_obj->x + give_or_take(50) * 0xa00, hero_obj->y - HEIGHT, 0, 0)) leave();
    tilt(self->me) = dice(4096) - 1;
    self->me->off_x = self->me->off_y = 0;
    self->me->fall = 100000;
    bool hit = false;
    while (self->me->y < GROUND) {
        const obj *o = self->me;
        if (top_edge(hero_obj) < o->y + 0xd800 && left_edge(hero_obj) < o->x && o->x < right_edge(hero_obj) && hero->action != DEAD) {
            hit = true;
            bool shielded = hero->action == SHIELD || hero->action == SHIELD + 1;
            u16 hurt = shielded ? difficulty + 2 : (difficulty + 2) * 2;
            take_health(hero, &hurt);
            if (hero->in_air) {
                hero_obj->fall += 0x2d1eb;
                sound(0x11);
                sound_of_fall();
            } else {
                hero->func = hurt == 4 ? AT(block_short) : AT(be_hit_by_falling_stone);
                make_do(hero->func, hero);
            }
            break;
        }
        self->me->fall += 50000;
        play(self->me);
        sleep(4);
    }
    self->me->fall = 0;
    if (!hit) self->me->y = GROUND;
    s32 n = dice(4) + 0xbb;
    sound(n);
    self->script.at = U32(OWN) + table<u32>(U32(OWN))[12];
    play_on(4);
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    leave();
}
static bool hero_on_ledge(void) { return guest<u32>(0x80133500) != 0; }

TRY_WHEN(strike_ground, as_giant())
PORT(80088e00) void strike_ground(void) {
    enum { LANDS = 28, STONES = 15, NEAR_VIEW = 512 };
    set_motion(table<s32>(his_motions), STRIKES_GROUND);
    const motion *m = now_playing();
    rages = 1;
    giant_pieces->f44 = 0;
    s32 n;
    do do {                                                     // as long as the hero stands up there
        n = next_pose();
        if (n == LANDS) {
            self->me.at = 1;
            self->a8 = 2;
            self->a9 = 2;
            spawn(ANYBODY, shake_by);
            loud_from_giant(0xba);
            if (!hero_on_ledge() && eye_distance == NEAR_VIEW) for (s32 i = 0; i < STONES; i++) spawn(ANYBODY, stone_falls);
            self->a8 = FOOT;
            spawn(ANYBODY, dust_at_foot);
            self->a8 = OTHER_FOOT;
            spawn(ANYBODY, dust_at_foot);
            self->me = giant_obj;
        }
        if (n >= LANDS && S32(0x800d7ac0) && hero->action != REELS && hero_on_ledge() && !hero->in_air) {
            hero->func = AT(be_thrown_off);
            hero->a8 = hero_obj->x;
            make_do(hero->func, hero);
        }
        sleep(2);
    } while (n < m->frames - 1); while (hero_on_ledge());
    rages = 0;
}

// ---- he takes the hero and throws him down ----------------------------------------------------------------------------------------------
static void dust_along(s32 wild, s32 from, s32 to, s32 by) {
    enum : u32 { DUST = 0x800be960 };
    s32 way = hero_obj->flags & MIRRORED ? 1 : -1;
    self->me = nullptr;
    s32 x = hero_obj->x + way * 0x4600 + (give_or_take(wild) << 8), y = hero_obj->y + (give_or_take(wild) << 8);
    show_burst(3, DUST, x, y, 0, 0x30);
    self->a8 = self->next.at;
    for (s32 off = from; off <= to; off += by) {
        x = hero_obj->x - off * way + (give_or_take(wild) << 8);
        y = hero_obj->y + (give_or_take(wild) << 8);
        show_burst(3, DUST, x, y, 0, 0);
    }
    swap_turns(at_address<proc>(self->a8), self->next);
    leave();
}
PORT(80089080) void dust_where_he_lands(void) { dust_along(15, 0, 0x7800, 0x3c00); }
PORT(800891fc) void dust_where_he_lands_again(void) { dust_along(10, -0x1e00, 0x9600, 0x2800); }
PORT(80089054) void hang_in_his_hand(void) { set_script(1, 8); play_on(2); }
static void bounce(s32 rise) {
    set_speed(hero_obj, to_the_left() ? -0x32666 : 0x32666);
    self->a6 = 0;
    jump(hero_obj, 13, rise, 0x7851, 2, -1);
}
TRY_WHEN(be_flung_down, he_is_there())
PORT(80089384) void be_flung_down(void) {                      // a8: out of his hand, or he was only struck
    u16 hurt = 25;
    bool struck = !hero->a8;
    if (!struck) {
        hurt = 50;
        hero_obj->off_y = 0;
        tilt(hero_obj) = 0;
        if (hero_obj->flags & UPSIDE_DOWN) hero_obj->flags ^= UPSIDE_DOWN | MIRRORED;
        hero_obj->fec = to_the_left() ? -3 : 0;
    } else {
        sound(0x1e);
        hero_cries();
        set_script(0, 47);
    }
    play(self->me);
    bounce(0xb47ae);
    if (struck) { set_script(1, 8); play(self->me); }
    take_health(hero, &hurt);
    hero_cries();
    sound(0x10);
    shake_once();
    self->me = hero_obj;
    spawn(ANYBODY, dust_where_he_lands);
    bounce(-0xb47ae);
    sound(0x10);
    spawn(ANYBODY, dust_where_he_lands_again);
    if (!hero->health) {
        self->action = LIES;
        set_script(0, 30);
        self->script += 7;
        play(hero_obj);
        end_move(hero_obj);
    }
    busy = 0;
    get_up(33);
}
static void take_him(void) {
    bool left_ = to_the_left();
    set_may(hero_obj, NOTHING);
    busy = 1;
    sound_from_giant(0xac, 6);
    hero_obj->off_y = left_ ? -10 : 5;
    if (hero_obj->flags & MIRRORED) {
        hero_obj->flags ^= UPSIDE_DOWN | MIRRORED;
        hero_obj->off_y = left_ ? -225 : -210;
    }
    tilt(hero_obj) = 1024;
    send(hero, AT(hang_in_his_hand));
    hero->in_air = 1;
    hero_obj->fec = 10;
}
TRY_WHEN(grab, as_giant())
PORT(80089694) void grab(void) {
    enum { HAND_CLOSES = 15, TOO_LATE = 19, LETS_GO = 44 };
    S16(0x800d7e68) = now;
    set_motion(table<s32>(his_motions), GRABS);
    const motion *m = now_playing();
    bool has_him = false, back = false;
    giant_pieces->f44 = 0;
    for (;;) {
        s32 n = back ? pose_before() : next_pose();
        if (!has_him) {
            if (n == TOO_LATE) back = true;
            if (n >= HAND_CLOSES && n < TOO_LATE && his_piece_touches(table<reach>(0x800bd320)) == YES) { back = false; has_him = true; take_him(); }
        }
        if (has_him && n <= LETS_GO) {
            hero_obj->x = hero_obj->was_x = piece_x(HAND);
            hero_obj->y = hero_obj->was_y = piece_y(HAND);
            if (n < 38) tilt(hero_obj) += to_the_left() ? 58 : -58;
            if (n >= 42) tilt(hero_obj) += to_the_left() ? -682 : 682;
            if (n == LETS_GO) { hero->a8 = 1; hero->func = AT(be_flung_down); make_do(hero->func, hero); }
        }
        sleep(2);
        if (back ? n < 2 : n >= m->frames - 1) break;
    }
    if (has_him) giant->a2 = 15;
}

// ---- he strikes ------------------------------------------------------------------------------------------------------------------------------
static void strike_at_hero(const motion *m, s32 from, s32 to, u32 which, u16 hurt, addr reaction, s32 pause) {
    bool done = false;
    s32 n;
    do {
        n = next_pose();
        if (!done && n >= from && n <= to && his_piece_touches(table<reach>(which)) == YES) {
            hurt_hero(hurt, reaction, giant_obj->x);
            done = true;
            if (pause) giant->a2 = pause;
        }
        sleep(2);
    } while (n < m->frames - 1);
}
TRY_WHEN(strike_up, as_giant())
PORT(80089a14) void strike_up(void) {
    S16(0x800d7f00) = now;
    set_motion(table<s32>(his_motions), HANDS_UP);
    const motion *m = now_playing();
    if (self->action != FENDING_OFF) giant_pieces->f44 = 0;
    sound_from_giant(0xad, 6);
    strike_at_hero(m, 20, 22, 0x800bd350, 33, AT(be_blown_up), 5);
}
TRY_WHEN(giant_sweep, as_giant())
PORT(80089b6c) void giant_sweep(void) { begin_motion(SWEEPS); strike_at_hero(now_playing(), -100, 6, 0x800bd338, 16, AT(be_struck_by_stone), 0); }
TRY_WHEN(strike_low, as_giant())
PORT(80089c70) void strike_low(void) { begin_motion(STRIKES_LOW); strike_at_hero(now_playing(), -100, 4, 0x800bd2f0, 16, AT(be_struck_by_stone), 0); }
TRY_WHEN(toss, as_giant())
PORT(80089d74) void toss(void) { begin_motion(TOSSES); strike_at_hero(now_playing(), 13, 16, 0x800bd308, 25, AT(be_tossed_by_stone), 5); }

// ---- he walks, turns and thinks -----------------------------------------------------------------------------------------------------------------
TRY_WHEN(change_sides, as_giant())
PORT(8008a060) void change_sides(void) {
    giant_obj->fae ^= 0x800;
    giant_obj->flags ^= MIRRORED;
    hero_obj->fec ^= 0xfffd;
    giant->a0 = -giant->a0;
}
static void turn_at_once(void) { if (faces_hero() == NO) change_sides(); }
static void stop_walking(void) {
    if (self->action != WALKING || faces_hero() != YES) return;
    set_motion(table<s32>(his_motions), STARTS_WALK);
    giant_pieces->f44 = now_playing()->frames;
    play_motion_back();
}
static void begin_to_stand(void) { giant_pieces->f44 = 0; self->action = STANDING; set_motion(table<s32>(his_motions), STANDS); }
TRY_WHEN(giant_stand, as_giant())
PORT(80087c98) void giant_stand(void) { stop_walking(); if (self->action != STANDING) begin_to_stand(); }

TRY_WHEN(fend_off, as_giant())
PORT(80088840) void fend_off(void) {                            // with his hands up, as long as the hero is in the air
    enum { UP = 5, LONG_ENOUGH = 31 };
    self->action = FENDING_OFF;
    begin_motion(HANDS_UP);
    const motion *m = now_playing();
    s32 n = 0, waited = 0;
    bool back = false;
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
static bool leaps_at_him(s32 away) {                            // and he notices, the sooner the less health he has
    enum { FAR = 0x168f7 };
    s32 speed = hero_obj->speed;
    if (absolute(away) > FAR || !hero->in_air || !(speed > 0 ? to_the_left() : speed < 0 && !to_the_left())) return false;
    return chance((1000 - (s16)giant->health * 10) * 3 / 10) == YES;
}
static s32 from_hand(void) {                                    // how far the hero is from his hand
    s32 by = giant_pieces[HAND].place.t[0] << 8;
    return absolute((to_the_left() ? by + giant_obj->x : giant_obj->x - by) - hero_obj->x);
}
enum { STONES_WIDTH = 166, HAIR = 20 };                         // the hanging stone, and too low for his head
static s32 beside_stone(s32 x) { return absolute((x >> 8) - meshes[hanging_stone].place.t[0]); }
static s32 stone_is_low(void) { return meshes[hanging_stone].place.t[1] - (piece_y(HEAD) >> 8) + HAIR; }
static bool stone_above(s32 x) { return beside_stone(x) < STONES_WIDTH && stone_is_low() > 0; }
enum { ARMS_LENGTH = 0x4650, NEAR = 0xf0a5 };
static void walk(void) {
    s32 step = giant->a0, away = hero_obj->x - giant_obj->x, n = 0;
    if (leaps_at_him(away)) { fend_off(); return; }
    if (absolute(away) <= NEAR) return;
    if (self->action != WALKING) { begin_motion(STARTS_WALK); play_motion(); }
    self->action = WALKING;
    giant_pieces->f44 = 0;
    set_motion(table<s32>(his_motions), WALKS);
    s32 left = from_hand();
    while (!hero_on_ledge() && !(left <= ARMS_LENGTH && slides(hero->action)) && giant->a3 < steps_before) {
        if (absolute(hero_obj->x - giant_obj->x) <= NEAR && (n == AFTER_WALK || n == 60)) break;
        if (faces_hero() != YES) break;
        left = from_hand();
        if (n == 60) giant->a3++;
        n = next_pose();
        if (n == AFTER_WALK || n == OTHER_STEP) stamp(n == AFTER_WALK ? FOOT : OTHER_FOOT);
        if ((u32)(n - AFTER_WALK - 1) >= 6 && (u32)(n - OTHER_STEP) >= 6) {
            if (stone_above(giant_obj->x + step)) {
                if (chance(500) == YES) { strike_ground(); become(think_as_giant); }
                begin_to_stand();
                return;
            }
            giant_obj->x += step;
        }
        if (leaps_at_him(away)) { fend_off(); become(think_as_giant); }
        sleep(2);
    }
    if ((left < ARMS_LENGTH && slides(hero->action)) || n != AFTER_WALK) return;
    begin_motion(STEPS);                                        // the other foot
    const motion *m = now_playing();
    do {
        n = next_pose();
        giant_obj->x += step;
        sleep(2);
    } while (n < m->frames - 1);
    begin_to_stand();
    stamp(OTHER_FOOT);
}
NOT_TRIED(80087d4c, its first look at a register is at what somebody left there)
PORT(80087d4c) void walk_to_hero(void) { walk(); }

TRY_WHEN(choose_blow, as_giant())
PORT(80088584) void choose_blow(void) {
    if (hero->action == DEAD) return;
    s32 left = from_hand();
    if (left < ARMS_LENGTH && slides(hero->action)) { self->action = STRIKING; giant_sweep(); return; }
    stop_walking();
    self->action = STRIKING;
    s32 does = hero->action;
    bool low = does == 0x302 || does == 0x106 || does == 0x107 || does == 0x108 || slides(does);
    if (hero_on_ledge() || giant->a3 >= steps_before) { strike_ground(); giant->a3 = 0; return; }
    giant->a3 = 0;
    if (left < ARMS_LENGTH || slides(hero->action)) {
        if (low) giant_sweep();
        else if (chance(750) == YES) strike_low();
        else strike_up();
    } else if (low || chance(500) == YES) strike_up();
    else if (chance(250) == YES || left < 0x7148) toss();
    else if (chance(750) == YES) grab();
    else strike_ground();
}
TRY_WHEN(think_as_giant, as_giant())
PORT(8008a0b0) void think_as_giant(void) {
    giant_stand();
    if (faces_hero() == NO) {
        self->action = TURNING;
        begin_motion(TURNS);
        if (health_at_first[giant_obj->chr] >> 1 < (s16)giant->health) was_hit_hard = 0;
        if (!turn_giant()) change_sides();
        become(think_as_giant);
    }
    while (giant->a2 || hero->action == DEAD) { next_pose(); giant->a2--; sleep(4); }
    walk_to_hero();
    choose_blow();
    become(think_as_giant);
}
NOT_TRIED(8008a2c0, it goes on as long as the fight does)
PORT(8008a2c0) void keep_hero_off(void) {                       // a process: nobody walks through him
    enum { FEET_LOW = 196 };
    for (; giant_fights; sleep(2)) {
        s32 away = giant_obj->x - hero_obj->x, room;
        if (giant->action == FENDING_OFF && hero->in_air) room = 0x7530;
        else { room = 0x5dc0; if (slides(hero->action) || hero->action == REELS) continue; }
        if (absolute(away) >= room || bottom_edge(hero_obj) >> 8 < (piece_y(HEAD) >> 8) + FEET_LOW) continue;
        hero_obj->x = (away > 0 ? hero_obj->x - room : hero_obj->x + room) + away;
        hero_obj->speed = 0;
    }
    leave();
}

// ---- he is hit -----------------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(8008a758, it can be the end of the process)
PORT(8008a758) void hurt_giant(s32 n) {
    s32 by = n * (6 - difficulty) >> 2;
    giant->health -= by > 0 ? by : 1;
    if ((s16)giant->health < health_at_first[giant_obj->chr] / 3) steps_before = 1;
    if ((s16)giant->health > 0) return;
    giant->health = 0;
    bool can_fall = to_the_left() ? giant_obj->x <= 0x220700 : giant_obj->x > 0x1c12ff;
    if (can_fall && giant->action != TURNING) {
        if (self != giant) { send(giant, AT(giant_falls)); return; }
        become(giant_falls);
    }
    giant->health = 1;
}
static void stagger(motions n) { begin_motion(n); play_motion(); become(think_as_giant); }
static void hard_blow_sounds(void) { sound_from_giant(0x14); sound_from_giant(0xae, 6); }
static bool fends_it_off(void) {                                // a second hard blow. After the first he is slower
    if (was_hit_hard) { one_from_giant(3, 4, 0); fend_off(); return true; }
    was_hit_hard++;
    turn_at_once();
    hurt_giant(5);
    giant->action = REELS;
    return false;
}
TRY_WHEN(giant_is_hit, as_giant())
PORT(8008a924) void giant_is_hit(void) {
    was_hit_hard = 0;
    hurt_giant(2);
    giant->action = REELS;
    one_from_giant(3, 4, 0);
    one_from_giant(0xaf, 0xb0, 6);
    stagger(IS_HIT);
}
TRY_WHEN(stone_hits_giant, as_giant())
PORT(8008aa80) void stone_hits_giant(void) {
    if (health_at_first[giant_obj->chr] >> 2 < (s16)giant->health) was_hit_hard = 0;
    turn_at_once();
    hurt_giant(20);
    giant->action = REELS;
    hard_blow_sounds();
    stagger(IS_CRUSHED);
}
TRY_WHEN(giant_is_hit_hard, as_giant())
PORT(8008abe8) void giant_is_hit_hard(void) {
    if (!fends_it_off()) { hard_blow_sounds(); stagger(IS_HIT_HARD); }
    become(think_as_giant);
}
TRY_WHEN(strike_back, as_giant() && (set_motion(table<s32>(his_motions), HANDS_UP), true))
PORT(8008ad80) void strike_back(void) {                         // from behind his hands
    const motion *m = now_playing();
    bool done = false;
    giant_pieces->f44 = 19;
    s32 n;
    do {
        n = next_pose();
        if (!done && n >= 20 && n <= 22 && his_piece_touches(table<reach>(0x800bd350)) == YES) {
            done = true;
            hero->a8 = 0;
            hero->func = AT(be_flung_down);
            make_do(hero->func, hero);
        }
        sleep(2);
    } while (n < m->frames - 1);
    giant->a2 = 10;
    become(think_as_giant);
}
TRY_WHEN(giant_is_shifted, as_giant())
PORT(8008aed8) void giant_is_shifted(void) {
    enum { LEFT_END = 0x1a6c01, RIGHT_END = 0x234eff };
    if (fends_it_off()) become(think_as_giant);
    s32 by = giant->a0 > 0 ? -0x6aa : 0x6aa, n;
    hard_blow_sounds();
    begin_motion(IS_SHIFTED);
    const motion *m = now_playing();
    do {
        n = next_pose();
        if (n == 15 || n == 35) {
            shake_once();
            sound_from_giant(0xbb);
            self->a8 = n == 35 ? FOOT : OTHER_FOOT;
            spawn(ANYBODY, dust_at_foot);
            self->me = giant_obj;
        }
        s32 to = giant_obj->x + by;
        if (n >= 5 && !(beside_stone(to) <= STONES_WIDTH && stone_is_low() >= 0) && to >= LEFT_END && to <= RIGHT_END) giant_obj->x = to;
        sleep(2);
    } while (n < m->frames - 1);
    become(think_as_giant);
}

// ---- the hero's blows at him --------------------------------------------------------------------------------------------------------------------------------
TRY_WHEN(giant_stands_under_stone, as_giant())
PORT(80086624) s32 giant_stands_under_stone(void) {
    if (!giant_fights || !stone_above(giant_obj->x)) return 0;
    send(giant, AT(stone_hits_giant));
    return 1;
}
TRY_WITH(strike_giant, 0, U32(U32(0x80010fc8 + self->me->chr * 4) + any(24) * 4))
TRY_WHEN(strike_giant, he_is_there())
PORT(80086b8c) s32 strike_giant(addr which) {
    enum { LOW_KICK = 0x101, HIGH_PUNCH = 0x103, KNEE = 0x105, ROUNDHOUSE = 0x10b, HIGH_KICK, ELBOW = 0x10e, UPPERCUT = 0x200, SWEEP };
    s32 height = giant_pieces[HEAD].place.t[1] * SIZE >> 9;
    if (reaches_giant(at_address<blow>(which), -10, -10, height, 20) == NO) return NO;
    s32 does = hero->action, his = giant->action;
    if (rages && slides(does)) return NO;
    if ((s16)giant->health <= 0 || rages) { one_from_giant(3, 4, 0); return YES; }
    bool helpless = his == REELS || his == TURNING, blocks = false;
    addr then = 0;
    if (his != TURNING) switch (does) {
    case LOW_KICK: one_from_giant(3, 4, 0); hurt_giant(1); return YES;
    case HIGH_PUNCH: case ELBOW: case KNEE: then = AT(giant_is_hit); break;
    case ROUNDHOUSE: blocks = his == FENDING_OFF; then = AT(giant_is_hit_hard); break;
    case HIGH_KICK: blocks = his == FENDING_OFF; then = AT(giant_is_hit); break;
    case UPPERCUT: case SWEEP: blocks = his == FENDING_OFF; then = AT(giant_is_shifted); helpless = false; break;
    default: return NO;
    }
    if (blocks) {
        one_from_giant(3, 4, 0);
        if (giant_pieces->f44 == 5) send(giant, AT(strike_back));
    } else if (helpless) {
        hurt_giant(1);
        one_from_giant(3, 4, 0);
        one_from_giant(0xaf, 0xb0, 6);
    } else send(giant, then);
    return YES;
}

// ---- the fight begins, and ends --------------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(8008a4f0, it reads the disc)
PORT(8008a4f0) void wake_giant(void) {
    enum { HIS_SOUNDS = 9, LEVELS_SOUNDS = 8, STONE_GIANT = 30 };
    S32(0x800d7630) = 1;
    giant_fights = 1;
    steps_before = 2;
    rages = 0;
    giant = self;
    hero_obj->fec = -3;
    giant_obj->fae = 0;
    spawn(ANYBODY, keep_hero_off);
    if (stage != 4) {
        spawn(ANYBODY, show_wait);
        sleep(4);
        free_from(U32(0x800d7ec0));
        forget_waves(LEVELS_SOUNDS);
        load_waves(HIS_SOUNDS, U32(0x800d8268));
        load_file_for(0x800d7e40, 0x4c);
        unpack_to = take_memory(0xcb20);
        show_loading = 0;
        sleep(2);
    }
    giant->me = giant_obj;
    giant_obj->chr = STONE_GIANT;
    giant->health = health_at_first[STONE_GIANT];
    S16(0x800d812c) = S16(0x800d80f4) = S16(0x800d7e68) = S16(0x800d7f00) = was_hit_hard = S16(0x800d8214) = 0;
    last_foe = giant;
    stage = 4;
    giant_obj->y = 0xf0000;
    giant_obj->scale_x = giant_obj->scale_y = SIZE;
    giant_obj->x = 0x205a52;
    giant_obj->z = 0;
    giant_obj->flags |= MIRRORED;
    giant->a0 = -0x41d;
    giant->a2 = 0;
    giant->a3 = -steps_before;
    begin_to_stand();
    sound_from_giant(0xac, 6);
    become(think_as_giant);
}
NOT_TRIED(8008b244, it reads the disc)
PORT(8008b244) void giant_falls(void) {
    enum { NEAR_VIEW = 512, LOW = 0xe6c00, ROLLS_ON = 38, HANDS = 66, FACE = 69, HIS_SOUNDS = 9, LEVELS_SOUNDS = 8, CLOUD = 0x55 };
    stop_channel(1);
    play_song(0x21e);
    hero_waits = 1;
    set_may(hero_obj, NOTHING);
    giant->action = REELS;
    busy = 1;
    s32 times = 2, n;
    hard_blow_sounds();
    begin_motion(FALLS);
    const motion *m = now_playing();
    S16(0x800d7a94) = 1;
    eye.limited = 1;
    eye.left = eye.right = giant_obj->x + (to_the_left() ? 0xc800 : -0xc800);
    if (eye_distance != NEAR_VIEW) {
        eye.y = eye.bottom = eye.top = LOW;
        eye.f34 = 1;
        eye_height = 0x9400;
        eye_distance = NEAR_VIEW;
    } else { eye.pace_step = 8; eye.pace = 0; }
    do {
        n = next_pose();
        if (n == ROLLS_ON && --times) giant_pieces->f44 = 10;
        if (n == HANDS || n == FACE) {
            self->a8 = 2;
            self->me.at = 1;
            self->a9 = 3;
            spawn(ANYBODY, shake_by);
            loud_from_giant(0xbb);
            loud_from_giant(0xba);
            self->a8 = n;
            self->me = giant_obj;
        }
        sleep(2);
    } while (n < m->frames - 1);
    U8(0x800d8108) = 13;
    self->a0 = 0x800bd368;
    spawn(CLOUD, explode_all_over);
    give_points(giant, 100);
    last_foe = nullptr;
    giant_fights = 0;
    sleep(80);
    begin_motion(CRUMBLES);
    play_motion();
    take_out(giant_obj, &scene);
    S16(0x800d7a94) = 0;
    eye.limited = 0;
    eye.pace = 0;
    while (tune_state(0x1d7) == 3 || find_process(CLOUD, 0xffff)) sleep(2);
    sleep(30);
    S32(0x800d7630) = 4;
    stop_channel(1);
    play_song(0x21c);
    spawn(ANYBODY, show_wait);
    sleep(4);
    free_from(his_motions);
    forget_waves(HIS_SOUNDS);
    load_waves(LEVELS_SOUNDS, U32(0x800d8268));
    load_file_for(0x800d7f90, 0x91);
    unpack_to = 0x800ecb98;
    show_loading = 0;
    hero_waits = 0;
    guest<>(0x80133334);
    eye.pace_step = 64;
    leave();
}
