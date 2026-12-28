// The things the hero carries and what they do, his points of experience, and the screen that shows them.
#include "play.h"

GLOBAL(u16, shown_effects, 0x800d7840);                         // whose pictures stand at the side, a bit each
GLOBAL(u16, new_effects, 0x800d7f9c);                           // that began in the menu: their clocks start afterwards
GLOBAL(s16, strength, 0x800d82aa);
GLOBAL(s16, scroll, 0x800d7e20);                                // of the row of special moves, and where it goes
GLOBAL(s16, scroll_to, 0x800d813c);
GLOBAL(s16, no_words_for, 0x800d7f74);                          // pictures until the thing is described
GLOBAL(s32, move_sound, 0x800d7e38);
GLOBAL(s32, choose_sound, 0x800d7d64);
GLOBAL(s32, wrong_sound, 0x800d8178);
enum { INVISIBLE = 1, BRUISE_PROOF = 2, SHIELDED = 4, STRONG = 8 };
enum : u32 { FRAME = 0x800bdd40, LIGHT_FRAME = 0x800bdd84, KEYS_ = 0x800bddc8, WHITE = 0x800bdde0, YELLOW = 0x800bde04,
    MOVES_ = 0x800bdae8, THING_PICTURES = 0x800be050 };
enum { FULL = 166 };

// ---- points -----------------------------------------------------------------------------------------------------
// How many special moves so many points are worth, and how long the row is that shows them
PORT(8004bc90) s32 moves_for(s32 left) {
    if ((u32)level < 10 && most_points[level] < points) points = left = most_points[level];
    s32 wide = 0xf000, need = 240, step = 5, length = 0;
    do {
        if (need < left) { left -= need; length += wide / step; }
        else { length += (left << 8) / step; left = 0; }
        wide += 0x41000;
        need += 0x410;
        step += 13;
    } while (left > 0);
    S32(0x800d7e90) = length >> 8;
    s32 count = 0;
    while (count < 9 && 16 + 32 * count < length >> 8) count++;
    return count;
}
// For a blow at him. Some characters are worth more.
PORT(8003fe34) void give_points(proc *p, u16 n) {
    s32 worth = n * S32(0x800ac9b8 + p->me->chr * 4) >> 8, before = moves_for(points);
    points += worth <= 0 ? 1 : worth;
    p->f3c6 += worth;
    s32 now = moves_for(points);
    if (before < now) spawn(0x100, show_new_move)->f380 = now;      // he has learnt something
}

// ---- what a thing does -----------------------------------------------------------------------------------------------
// The answer is whether it is used up: anything but 0.
PORT(80048c04) s32 not_here(void) { return 0; }
PORT(80048c0c) s32 used_up(void) { return 1; }
PORT(80048c14) s32 use_herbs(void) {
    hero->health += FULL / 2;
    if (hero->health > FULL) hero->health = FULL;
    return 1;
}
PORT(80048c50) s32 use_healer(void) { hero->health = FULL; return 1; }
PORT(80048c68) s32 use_vitality(void) { hero->health = hero->f356 = hero->f358 = FULL; return 1; }
PORT(80048c88) s32 use_life(void) { lives++; return 1; }

static s32 use_icon(u32 bit) {
    if (at_lock & bit) { opened |= bit; play_number(choose_sound); }
    return 0;
}
static s32 use_all_three(s32 first) {
    if ((at_lock & 7) != 7) return 0;
    s32 have = 0;
    for (s32 thing : things) have += (u32)(thing - first) < 3;
    if (have == 3) { opened = 7; play_number(choose_sound); }
    return 0;
}
PORT(80048ca8) s32 use_fortress_icon(void) { return use_all_three(FIRST_FORTRESS_ICON); }
PORT(80048d34) s32 use_fire_icon(void) { return use_all_three(FIRST_FIRE_ICON); }
PORT(80048dc0) s32 use_earth_icon_1(void) { return use_icon(1); }
PORT(80048e08) s32 use_earth_icon_2(void) { return use_icon(2); }
PORT(80048e50) s32 use_earth_icon_3(void) { return use_icon(4); }
PORT(80048e98) s32 use_wind_icon_1(void) { return use_icon(1); }
PORT(80048ee0) s32 use_wind_icon_2(void) { return use_icon(2); }
PORT(80048f28) s32 use_wind_icon_3(void) { return use_icon(4); }
PORT(80048f70) s32 use_water_icon_1(void) { return use_icon(1); }
PORT(80048fb8) s32 use_water_icon_2(void) { return use_icon(2); }
PORT(80049000) s32 use_water_icon_3(void) { return use_icon(4); }

// Three crystals for three places in the Fortress, the last one last
static bool stands_at(s32 x) { return hero_obj->y <= -0x151a00 && (u32)(hero_obj->x - x) <= 0x19000; }
PORT(80049048) s32 use_crystal_1(void) {
    if (!stands_at(0x9b800)) return 0;
    opened |= 8;
    return 1;
}
PORT(800490b4) s32 use_crystal_2(void) {
    if (!stands_at(0x3b3800)) return 0;
    opened |= 16;
    return 1;
}
PORT(80049120) s32 use_crystal_3(void) {
    if (!stands_at(0x233400) || (opened >> 3 & 7) != 3) return 0;
    opened |= 32;
    return 1;
}

// Some last for a while.
PORT(800491a0) s32 use_strength(void) {                         // it is never used up
    strength++;
    new_effects |= STRONG;
    shown_effects |= STRONG;
    return 0;
}
PORT(800491d4) void strength_ends(void) {
    sleep(180);
    strength = 0;
    shown_effects &= ~STRONG;
    leave();
}
static void make_pale(obj *o) {
    o->flags |= 0x4000;
    o->look |= 0x2000;
    o->tint_r = o->tint_g = o->tint_b = 32;
}
PORT(80049210) s32 use_eye(void) {
    hero->state |= 0x1000;
    make_pale(hero->me);
    shown_effects |= INVISIBLE;
    new_effects |= INVISIBLE;
    if (!hero->glow) return new_effects;
    make_pale(hero->glow);
    return hero->glow.at;
}
PORT(800492f0) void eye_ends(void) {
    sleep(1200);
    hero->state &= ~0x1000;
    hero->me->flags &= ~0x4000;
    hero->me->look &= ~0x2000;
    hero->me->tint_r = hero->me->tint_g = hero->me->tint_b = 128;
    shown_effects &= ~INVISIBLE;
    leave();
}
PORT(80049384) s32 use_formula(void) {
    new_effects |= BRUISE_PROOF;
    shown_effects |= BRUISE_PROOF;
    hero->state |= 0x2000;
    return new_effects;
}
PORT(800493b4) void formula_ends(void) {
    do sleep(1); while (hero->health);
    hero->state &= ~0x2000;
    shown_effects &= ~BRUISE_PROOF;
    leave();
}
PORT(80049410) s32 use_shield(void) {
    new_effects |= SHIELDED;
    shown_effects |= SHIELDED;
    hero->state |= 0x4000;
    return new_effects;
}
PORT(80049440) void shield_ends(void) {
    sleep(1800);
    shown_effects &= ~SHIELDED;
    hero->state &= ~0x4000;
    leave();
}
PORT(80049484) void show_effects(void) {
    for (;; sleep(1))
        for (s32 n = 0, x = 20; n < 8; n++)
            if (shown_effects >> n & 1) { put_piece(THING_PICTURES, S32(0x800acdf0 + n * 4), x, 40, 0); x += 30; }
}

// ---- the list ------------------------------------------------------------------------------------------------------------
PORT(8004b004) s32 count_things(void) {
    s32 count = 0;
    for (s32 thing : things) count += thing != NOTHING_;
    return count;
}
PORT(8004bf6c) void first_thing(s32 *place) {
    for (s32 n = 0; n < 10; n++) if (things[n] != NOTHING_) { *place = n; return; }
}
NOT_TRIED(8004bfc0, its place has to be in the list. look_at_things tries it)
PORT(8004bfc0) u16 next_thing(s32 *place, s32 *row) {
    for (s32 n = *place + 1; n < 10; n++) if (things[n] != NOTHING_) { ++*row; *place = n; return YES; }
    return NO;
}
NOT_TRIED(8004c03c, its place has to be in the list. look_at_things tries it)
PORT(8004c03c) u16 thing_before(s32 *place, s32 *row) {
    for (s32 n = *place - 1; n >= 0; n--) if (things[n] != NOTHING_) { --*row; *place = n; return YES; }
    return NO;
}
PORT(8004c0b0) s32 take_thing(s32 thing) {                      // is there room for it?
    for (s32 &place : things) if (place == NOTHING_) { place = thing; return 1; }
    return 0;
}
PORT(80051d8c) void drop_thing(s32 which) { for (s32 &thing : things) if (thing == which) thing = NOTHING_; }
PORT(80051dc8) void drop_level_things(void) {                   // keys and the like serve in one level only
    enum { MAP = 13, STRENGTH = 11 };
    for (s32 &thing : things) if ((u32)(thing - MAP) < 34 || thing == STRENGTH) thing = NOTHING_;
}
PORT(80051e18) void things_at_first(void) { for (s32 n = 0; n < 10; n++) things[n] = S32(0x800ace00 + n * 4); }

// He finds something. What it was decides the routine; the wind's levels have their own for three of them.
static void found(s32 thing) { take_thing(thing); play_sound(0x3b, 0, 0x40); }
PORT(800547cc) void find_potion(void) { found(POTION); }
PORT(800547fc) void find_shield(void) { found(6); }
PORT(8005482c) void find_eye(void) { found(3); }
PORT(8005485c) void find_formula(void) { found(2); }
PORT(8005488c) void find_herbs(void) { found(HERBS); }
PORT(800548bc) void find_vitality(void) { found(5); }
PORT(800548ec) void find_life(void) { lives++; play_sound(0x3b, 0, 0x40); }

NOT_TRIED(8005456c, it goes on with a script that a level has started)
PORT(8005456c) void end_find(void) {
    play_on(4);
    sleep(60);
    play_on(4);
    leave();
}
LIMITS(800545a4, 1: 0..5)
PORT(800545a4) void begin_find(s32, s32 which) {
    if (U32(0x800d8270) >> which & 1) return;
    self->a0 = which;
    spawn_at(ANYBODY, which == 0 ? 0x80133050 : which == 1 ? 0x80133110 : which == 2 ? 0x80133200 : AT(end_find));
}
// The icons and keys, by level
LIMITS(80054654, 0: 0..1, 1: 0..3)
PORT(80054654) void find_icon(s32 not_new, s32 which) {
    enum { EARTH_ICON = 17, LEVEL_KEY = 26, CRYSTAL = 32 };
    if (not_new) return;
    bool own_words = level == WIND || level == EARTH || level == PRISON || level == FORTRESS;
    if (!own_words || (level == EARTH && !which)) {
        spawn(ANYBODY, show_checkpoint);
        if (level == EARTH) stage = 2;
    }
    if (level == PRISON) {
        take_thing(which + LEVEL_KEY);
        if (which < 2 && which >= 0) { stage = 7 + which; spawn(ANYBODY, show_checkpoint); }
    }
    else if (level == EARTH) take_thing(which + EARTH_ICON);
    else if (level == FORTRESS) take_thing(which + CRYSTAL);
    if (level != WIND && level != EARTH) opened |= 1 << which;
    play_sound(0x3b, 0, 0x40);
}

// Words and pictures that show for a moment
PORT(80081250) void show_checkpoint(void) {
    play_sound(0x3b, 0, 0x3f);
    s16 palette = share_palette(0x800af3d4, 16, 0);
    if (palette < 0) leave();
    for (s32 n = 0; n < 60; n++) {
        text_at(160, 16, 2);
        put_small_picture_here(920, palette);
        sleep(2);
    }
    drop_palette(palette);
    leave();
}
static bool knows_a_move(void) { self->f380 = 1 + any(9); return true; }
TRY_WHEN(show_new_move, knows_a_move())
PORT(80081474) void show_new_move(void) {
    for (s32 n = 0; n < 80; n++) {
        put_piece(MOVES_, S32(0x800acdc8 + self->f380 * 4), 144, 30, 0);
        sleep(1);
    }
    leave();
}

// ---- the screen ---------------------------------------------------------------------------------------------------------------
static void put(s32 picture, s32 x, s32 y, s32 turned = 0, u32 colours = FRAME) { put_piece(colours, picture, x, y, turned); }
static void row(s32 picture, s32 x, s32 count, s32 y) { for (; count; count--, x += 32) put(picture, x, y); }

LIMITS(8004ab48, 0: 128..500, 1: 0..1299, 2: 0..30)
TRY_WHEN(put_gauge_piece, level != -1)
PORT(8004ab48) void put_gauge_piece(s32 palette, s32 slot, s32 n, s16 x, s32 y) {      // its size is in the gauges' file
    GLOBAL(ptr<picture>, piece, 0x800d7ba0);
    u32 file = U32(WEAPONS);
    piece.at = file + U32(file + U32(file + U32(file + n * 4 + 0xf74)));
    packet *q = new_packet();
    q->length = 12;
    q->code = 0x3c;
    q->clut = palettes[palette].clut;
    const texture &t = textures[slot];
    memset(&q->r0, 128, 3);
    memset(&q->r1, 128, 3);
    memset(&q->r2, 128, 3);
    memset(&q->r3, 128, 3);
    q->page = t.page;
    q->x0 = q->x2 = x;
    q->x1 = q->x3 = x + piece->w;
    q->y0 = q->y1 = y;
    q->y2 = q->y3 = y + piece->h;
    set_corners(q, t.u, t.v, piece->w, piece->h);
    link_in(drawing->order[2], q);
}

// A quad that is shaded from corner to corner
struct rgb { u8 r, g, b; };
static void shaded(s16 left, s16 right, s16 upper, s16 lower, rgb a, rgb b, rgb c, rgb d) {    // the first two are upper
    plain_quad *q = (plain_quad *)new_packet();
    q->length = 8;
    q->code = 0x38;
    SetSemiTrans((packet *)q, 1);
    q->r0 = a.r; q->g0 = a.g; q->b0 = a.b;
    q->r1 = b.r; q->g1 = b.g; q->b1 = b.b;
    q->r2 = c.r; q->g2 = c.g; q->b2 = c.b;
    q->r3 = d.r; q->g3 = d.g; q->b3 = d.b;
    q->x0 = q->x2 = left;
    q->x1 = q->x3 = right;
    q->y0 = q->y1 = upper;
    q->y2 = q->y3 = lower;
    link_in(drawing->order[0], q);
}
static void add_light(void) {
    packet *q = new_packet();
    SetDrawTPage(q, 0, 0, GetTPage(1, 1, 0, 0));
    link_in(drawing->order[0], q);
}
static void mark(s16 left, s16 right, s16 upper, s16 lower, rgb c) { shaded(left, right, upper, lower, c, c, c, c); }

PORT(8004b1f4) void mark_thing(s32 line) { mark(16, 80, line * 11 + 53, line * 11 + 43, {0, 0, 128}); }
PORT(8004b314) void mark_second(s32 line) { mark(16, 80, line * 11 + 53, line * 11 + 43, {0, 128, 0}); }
PORT(8004b434) void mark_move(s32 n) { mark(n * 32 + 118, n * 32 + 150, 227, 191, {0, 0, 128}); }

static s32 gauge_width(s32 n, u32 kept) {
    u32 file = U32(WEAPONS);
    U32(kept) = file + U32(file + U32(file + U32(file + n * 4 + 0xf74)));
    return U16(U32(kept) + 4);
}
LIMITS(8004b548, 0: 0..166)
TRY_WHEN(show_power, level != -1)
PORT(8004b548) void show_power(s32 power, s16 x, s16 y) {
    s32 wide = (gauge_width(20, 0x800d7ba4) - 4) * ((power << 8) / FULL) >> 8;
    if (!wide) return;
    shaded(x, x + wide, y - 3, y, {0, 0, 255}, {255, 255, 255}, {0, 0, 255}, {255, 255, 255});
    add_light();
}
LIMITS(8004b74c, 0: 0..166)
TRY_WHEN(show_health, level != -1)
PORT(8004b74c) void show_health(s32 health, s16 x, s16 y) {
    s32 wide = gauge_width(8, 0x800d7ba8) * ((health << 8) / FULL * 10) >> 8;
    if (!wide) return;
    u8 red = (u32)((FULL - health) * 0xff00 / FULL) >> 8, other = (u32)(health * 51200 / FULL) >> 8;
    rgb middle = {red, other, other}, none = {0, 0, 0};
    shaded(x, x + wide, y - 6, y, none, none, middle, middle);
    shaded(x, x + wide, y, y + 6, middle, middle, none, none);
    add_light();
}

NOT_TRIED(8004bdac, it needs the number of a level. show_points tries it)
PORT(8004bdac) void show_moves(s32 all, s16 x, s16 y) {
    special_moves = moves_for(all);
    if (special_moves >= 10) special_moves = 9;
    if (S32(0x800d7e90)) {
        s32 wide = S32(0x800d7e90) - scroll;
        rgb light = {90, 170, 130};
        shaded(x, x + (wide > 190 ? 190 : wide), y + 6, y, {0, 0, 0}, {0, 0, 0}, light, light);
    }
    for (s32 n = 0; n < special_moves; n++) put(S32(0x800acdcc + n * 4), n * 32 + 120 - scroll, 196, 0, MOVES_);
}
static void print_right(u8 *text, s32 number, s32 y) {          // five places
    for (s32 n = 4; n >= 0 && number; n--, number /= 10) text[n] = '0' + number % 10;
    print_thin(text, 304 - thin_width(text, 1), y, 1, WHITE);
}
TRY_WHEN(show_points, level >= 0 && level < 10)
PORT(8004ba90) void show_points(void) {
    u8 *his = table<u8>(0x800d7858), *most = table<u8>(0x800d7860);
    s32 now = points;
    print_thin(at_address<u8>(U32(0x800d7850)), 121, 163, 1, WHITE);
    print_thin(at_address<u8>(U32(0x800d7854)), 121, 173, 1, WHITE);
    memcpy(his, "    0", 5);
    memcpy(most, "    0", 5);
    print_right(his, now, 163);
    print_right(most, most_points[level], 173);
    show_moves(points, 119, 185);
}
PORT(8004b044) void list_things(void) {
    s32 y = 45;
    for (s32 thing : things)
        if (thing != NOTHING_) { print_thin(at_address<u8>(U32(0x800ad140 + thing * 4)), 17, y, 2, WHITE); y += 11; }
}
NOT_TRIED(8004b10c, it is given the number of a thing. show_things tries it)
PORT(8004b10c) void describe(s32 n, s32 is_move) {
    const ptr<u8> *line = table<ptr<u8>>(is_move ? U32(0x800adaa4 + n * 4) : U32(0x800ad878 + things[n] * 4));
    s32 y = 21;
    do {
        if (line->at == 1) { y += 4; line++; }
        print_thin(*line, 235 - thin_width(*line, 2) / 2, y, 2, YELLOW);
        y += 11;
        line++;
    } while (line->at);
}

LIMITS(80049530, 0: 0..9, 1: 0..8, 2: 0..1)
TRY_WHEN(show_things, level >= 0 && level < 10)
PORT(80049530) void show_things(s32 place, s32 move, s32 moves) {
    text_at(10, 21, 1);
    print_big_number(lives > 9 ? 9 : lives, 1, 860, 0x800bd4f0);
    put_gauge_piece(144, 21, 19, 4, 19);
    put_gauge_piece(144, 22, 20, 36, 28);
    show_power(hero->f356, 38, 32);
    show_health(hero->health, 37, 22);
    put_gauge_piece(144, 18, 9, 35, 19);
    for (s32 n = 0; n < 8; n++) put_gauge_piece(144, 19, 10, 47 + 10 * n, 19);
    put_gauge_piece(144, 20, 11, 127, 19);

    row(950, 13, 3, 227);                                       // which button does what
    put(952, 13, 160);
    row(951, 13, 3, 160);
    put(952, 109, 160);
    put(963, 20, 168, 0, KEYS_);
    put(965, 20, 189, 0, KEYS_);
    put(966, 20, 210, 0, KEYS_);
    print_thin(table<u8>(0x800d7958), 34, 169, 2, WHITE);
    print_thin(table<u8>(0x800d7960), 34, 190, 2, WHITE);
    print_thin(table<u8>(moves ? 0x800d7964 : 0x80014afc), 34, 211, 2, WHITE);
    for (s32 x = 14; x < 110; x += 32) { put(962, x, 162); put(962, x, 194); }

    put(961, 53, 165);                                          // his points
    put(961, 310, 165);
    show_points();
    row(950, 117, 6, 227);
    put(952, 117, 160);
    row(951, 117, 6, 160);
    put(952, 309, 160);
    row(967, 118 - scroll, 9, 184);
    row(962, 118, 6, 162);

    if (count_things() > 0) list_things();
    put(954, 12, 38, 1);
    put(954, 48, 38);
    put(956, 84, 86);
    if (!no_words_for && count_things() > 0) {
        s32 thing = things[place];
        put(S32(0x800acfc8 + thing * 4), 109, 73, 0, U32(0x800acf0c + thing * 4));
    }
    put(955, 107, 72);
    put(955, 127, 72, 1);
    if (moves) describe(move, 1);
    else if (no_words_for) no_words_for--;
    else if (count_things() > 0) describe(place, 0);

    static const struct { u16 picture; u8 x, y, turned; } around[] = {      // x is halved
        {957, 84, 18, 0}, {957, 116, 18, 0}, {957, 84, 82, 0}, {957, 116, 82, 0},
        {960, 79, 6, 2}, {959, 79, 18, 0}, {958, 79, 50, 0}, {959, 79, 82, 0}, {959, 79, 114, 0}, {960, 79, 146, 0},
        {1040, 84, 6, 0}, {1039, 100, 6, 0}, {1039, 116, 6, 0}, {1040, 132, 6, 0},
        {960, 148, 6, 3}, {958, 148, 18, 1}, {959, 148, 50, 1}, {958, 148, 82, 1}, {959, 148, 114, 1}, {960, 148, 146, 1},
        {1039, 84, 146, 2}, {1039, 100, 146, 2}, {1040, 116, 146, 2}, {1040, 132, 146, 2}};
    for (const auto &p : around) put(p.picture, p.x * 2, p.y, p.turned, LIGHT_FRAME);
    for (s32 x = 0; x < 320; x += 64) for (s32 y = 0; y < 256; y += 64) put(961, x, y);
}

// Two things that go together make one: herbs with a potion are a stronger healer.
static bool combine(s32 *place, s32 *line, s32 *other, s32 *other_line, s32 held) {
    s32 with = things[*other];
    if (!(U32(0x800ace50 + held * 4) >> with & 1)) return false;
    if (with == HERBS) {
        s32 p = *place, l = *other_line;
        held = HERBS;
        *place = *other;
        *other = p;
        *other_line = *line;
        *line = l;
    }
    if (held == HERBS) held = HEALER;
    if (*other_line < *line) {
        *line = *other_line;
        things[*place] = NOTHING_;
        *place = *other;
        things[*other] = held;
    } else {
        things[*other] = NOTHING_;
        things[*place] = held;
    }
    return true;
}

PORT(8004a1ec) void look_at_things(void) {
    enum { UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, OTHER_PAGE = 0x10, USE = 0x20, COMBINE = 0x80, CLOSE = 0x100 };
    bool last_fight = level == FORTRESS && stage >= 8;
    move_sound = last_fight ? S16(0x800adadc) : S16(0x800adac8 + level * 2);
    choose_sound = last_fight ? S16(0x800adaf4) : S16(0x800adae0 + level * 2);
    wrong_sound = last_fight ? S16(0x800adb0c) : S16(0x800adaf8 + level * 2);
    run_alone();
    game_mode = IN_THINGS;
    no_words_for = scroll = scroll_to = 0;
    ptr<obj> kept = scene;
    scene = nullptr;
    S16(0x800d7842) = 1;
    s32 place = 0, line = 0, other = 0, other_line = 0, held = -1;      // the second pair: what he combines it with
    s32 move = 0, move_shown = 0, page = 0;
    if (count_things() > 0) first_thing(&place);
    if (count_things() == 0 && special_moves > 0) page = 1;
    u32 before = ~0u;
    do {
        if (page) mark_move(move_shown);
        else if (count_things() > 0) {
            mark_thing(line);
            if (held != -1) mark_second(other_line);
        }
        if (scroll != scroll_to) scroll += scroll_to >= scroll ? 4 : -4;
        if (before != pad_now) {
            if (count_things() > 0 && !page) {
                bool one = held == -1;
                if (pad_now & UP && thing_before(one ? &place : &other, one ? &line : &other_line) == YES) {
                    no_words_for = one ? 2 : 1;
                    play_number(move_sound);
                }
                if (pad_now & DOWN && next_thing(one ? &place : &other, one ? &line : &other_line) == YES) {
                    no_words_for = 1;
                    play_number(move_sound);
                }
                if (pad_now & COMBINE) {
                    if (one) {
                        held = things[place];
                        other = place;
                        other_line = line;
                        play_number(choose_sound);
                    } else {
                        s32 sound = combine(&place, &line, &other, &other_line, held) ? choose_sound : wrong_sound;
                        held = -1;
                        play_number(sound);
                    }
                }
                if (pad_now & USE && held == -1 && guest<s32>(U32(0x800ad084 + things[place] * 4))) {
                    things[place] = NOTHING_;
                    play_number(choose_sound);
                    if (line) thing_before(&place, &line);
                    else if (count_things() > 0) first_thing(&place);
                    else if (special_moves > 0) page = 1;
                }
            }
            if (page == 1) {
                held = -1;
                if (scroll == scroll_to) {
                    if (pad_now & RIGHT && move < special_moves - 1) {
                        move++;
                        if (++move_shown >= 6) { move_shown = 5; scroll_to += 32; }
                        play_number(move_sound);
                    }
                    if (pad_now & LEFT && move > 0) {
                        move--;
                        if (--move_shown < 0) { move_shown = 0; scroll_to -= 32; }
                        play_number(move_sound);
                    }
                }
            }
            if (special_moves > 0 && count_things() > 0 && pad_now & OTHER_PAGE) page ^= 1;
        }
        before = pad_now;
        show_things(held == -1 ? place : other, move, page);
        sleep(1);
    } while (!(pad_now & CLOSE) || before & CLOSE);
    game_mode = IN_PLAY;
    scene = kept;
    run_together();
    if (new_effects & INVISIBLE) { spawn(0x100, eye_ends); new_effects &= ~INVISIBLE; }
    if (new_effects & BRUISE_PROOF) { spawn(0x100, formula_ends); new_effects &= ~BRUISE_PROOF; }
    if (new_effects & SHIELDED) { spawn(0x100, shield_ends); new_effects &= ~SHIELDED; }
    if (new_effects & STRONG) { spawn(0x100, strength_ends); new_effects &= ~STRONG; }
    leave();
}
