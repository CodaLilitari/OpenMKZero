// Blood, splinters, smoke, fire and light. See effects.h.
#include "effects.h"
#include "level.h"
#include "reactions.h"

GLOBAL(s32, spurts, 0x800d7af0);                                // of blood, that are to be seen just now
enum { MOST_SPURTS = 5, LAST_PICTURE = 2 };

bool find_room(u32 colours, s32 w, s32 h, s16 &palette, s16 &slot) {
    palette = share_palette(colours, 256, 0);
    if (palette < 0) return false;
    slot = reserve_slot(w, h);
    if (slot >= 0) return true;
    drop_palette(palette);
    return false;
}
obj *object_from(u32 file, s32 place) {
    obj *o = new_object(table<s32>(file + place), 0, table<s32>(file), 1);
    if (o) self->script.at = file + U32(file + place);
    return o;
}
static bool over(obj *o) { return (play(o) & 3) == LAST_PICTURE; }
static void give_back(s16 palette, s16 slot) { free_slot(slot); drop_palette(palette); }

// ---- blood ------------------------------------------------------------------------------------------------------
static u32 blood_colours(void) {                                // some of the enemies have another
    const obj *o = self->me;
    bool dark = o && (o->chr == 14 || o->chr == 15 || (o->chr >= 20 && o->chr <= 24));
    return (dark ? DARK_BLOOD : BLOOD) + 4;
}
// The way it goes: YES to the left, NO to the right, or a speed
static void send_off(obj *o, s32 way, s32 speed) {
    o->speed = -speed;
    o->flags = STAYS_UPRIGHT;
    if (way == NO) {
        o->speed = speed;
        o->flags |= MIRRORED;
    } else if (way != YES) {
        o->speed = way;
        if (way >= 0) o->flags |= MIRRORED;
    }
}
enum { SPURT = 0xf78 };
PORT(8007c2d8) void spurt(void) {                               // at a8, a9, a0: so fast as a1, a2 say
    s32 way = self->script.at;
    s16 palette, slot;
    if (!find_room(blood_colours(), 46, 70, palette, slot)) leave();
    spurts++;
    if (obj *o = object_from(U32(WEAPONS), SPURT)) {
        o->slot = slot;
        o->x = self->a8;
        o->y = self->a9 + 0x1000;
        o->z = self->a0;
        send_off(o, way, self->a1);
        o->fall = self->a2;
        self->ground = 0xe000;
        o->look = PLAIN;
        o->depth = fighters_depth - 1;
        o->palette = palette - 128;
        o->height = FEET;
        insert(o, &scene);
        while (!over(o)) sleep(2);
        take_out(o, &scene);
    }
    give_back(palette, slot);
    spurts--;
    leave();
}
PORT(8007c5ac) void bleed_out(void) {
    if (spurts >= MOST_SPURTS) leave();
    self->a1 = 0x50000;
    self->a2 = -0x1000;
    spurt();
}
PORT(8007c5f4) void bleed_as_told(void) { spurt(); }
PORT(8007d390) void bleed_both_ways(void) {
    if (spurts >= MOST_SPURTS) leave();
    s32 way = self->script.at;
    s16 palette, slot;
    if (!find_room(blood_colours(), 46, 70, palette, slot)) leave();
    spurts++;
    obj *o = object_from(U32(WEAPONS), SPURT);
    o->slot = slot;
    o->x = self->a8;
    o->y = self->a9;
    o->z = self->a0;
    o->speed = -0x20000;
    o->flags = STAYS_UPRIGHT;
    if (way != YES) {
        o->speed = 0x20000;
        o->flags |= MIRRORED;
    }
    o->fall = -0x60000;
    self->ground = 0xe000;
    o->look = PLAIN;
    o->depth = fighters_depth - 1;
    o->palette = palette - 128;
    o->height = FEET;
    insert(o, &scene);
    obj *other = new_blank();
    look_like(other, o);
    insert(other, &scene);
    other->flags ^= MIRRORED;
    while (!over(o)) {
        look_like(other, o);
        other->flags ^= MIRRORED;
        sleep(2);
    }
    take_out(o, &scene);
    take_out(other, &scene);
    give_back(palette, slot);
    spurts--;
    leave();
}
TRY_WHEN(splash, has_file(WATER_FILE))
PORT(80080374) void splash(void) {                              // the god of water has no blood
    if (spurts >= MOST_SPURTS) leave();
    s32 way = self->script.at;
    s16 palette, slot;
    if (!find_room(U32(WATER_FILE) + WATER_COLOURS, 76, 64, palette, slot)) leave();
    spurts++;
    obj *o = object_from(U32(WATER_FILE), 0);
    o->slot = slot;
    o->y = self->a9;
    o->x = self->a8;
    o->z = self->a0;
    send_off(o, way, 0x40000);
    o->fall = -0x1000;
    self->ground = 0xe000;
    o->look = GLOWS;
    o->depth = fighters_depth - 1;
    o->palette = palette - 128;
    o->height = FEET;
    insert(o, &scene);
    while (!over(o)) sleep(2);
    take_out(o, &scene);
    give_back(palette, slot);
    spurts--;
    leave();
}
PORT(80080310) void bleed_or_splash(void) {
    if (self->me->chr != WATER_GOD) spawn(ANYBODY, bleed_out);
    else {
        self->a9 += 0x1800;
        spawn(ANYBODY, splash);
    }
}

// A cloud of drops within a box: one object has the picture, and each drop is a copy of it.
static void rain_of(obj *o, s32 count, bool any_order) {        // a0 to a1 across, a2 to a3 down
    s32 left = self->a0, right = self->a1, top = self->a2, bottom = self->a3, w = right - left, h = bottom - top;
    bool wide = h < w;
    if (any_order) { w = absolute(w); h = absolute(h); }
    insert(o, &scene);
    play(o);
    for (s32 n = 0; n < count; n++) {
        if (wide) {
            self->a8 = left + dice(w) + 0xf00;
            self->a9 = ((top + bottom) >> 1) + give_or_take(h >> 2);
        } else {
            self->a8 = ((left + right) >> 1) + give_or_take(w >> 2) + 0xf00;
            self->a9 = top + dice(h);
        }
        spawn(ANYBODY, fall_as_drop);
        self->next->a0 = self.at;
    }
    self->f380 = count;
    sleep(1);
    while (self->f380) { sleep(3); play(o); }
    take_out(o, &scene);
}
enum { MOST_PROCESSES = 54 };
PORT(8007dd4c) void shed_blood(void) {                          // a4 deep, a5 drops
    s32 count = self->a5;
    if ((s16)process_count + count + 1 >= MOST_PROCESSES) {
        count = MOST_PROCESSES - 2 - (s16)process_count;
        if (count <= 0) count = 1;
    }
    s16 palette, slot;
    if (!find_room(blood_colours(), 46, 70, palette, slot)) leave();
    if (obj *o = object_from(U32(WEAPONS), SPURT)) {
        o->slot = slot;
        o->z = self->a4;
        o->flags = U16(0x800d7af4) | STAYS_UPRIGHT;
        o->look = 0x1022;
        o->palette = palette - 128;
        o->height = FEET;
        o->depth = fighters_depth;
        rain_of(o, count, false);
    }
    give_back(palette, slot);
    leave();
}
TRY_WHEN(fall_as_drop, with(&proc::a0, self.at))
PORT(8007e10c) void fall_as_drop(void) {
    s32 x = self->a8, y = self->a9, z = self->a4;
    proc *maker = at_address<proc>(self->a0);
    self->ground = S32(0x800d7da0) + 0xd800;
    s32 fall = 0x40000 - dice(0xe0000);
    const obj *like = self->me;
    s32 speed = give_or_take(0x40000);
    obj *o = new_blank();
    if (!o) leave();
    look_like(o, like);
    insert(o, &scene);
    o->speed = speed;
    o->fall = fall;
    o->x = x;
    o->y = y;
    o->z = z;
    for (int n = 0; n < 17; n++) {
        memcpy(&o->f60, &like->f60, 0x40);                      // the picture it shows now
        o->ffa = 0;
        o->fall += 0x8000;
        o->look &= ~HIDDEN;
        sleep(3);
    }
    take_out(o, &scene);
    maker->f380--;
    leave();
}

// ---- splinters of the level: pictures a6 of its own file -------------------------------------------------------------
enum { SPLINTERS = 0x4208 };
TRY_WHEN(show_splinters, has_file(OWN))
PORT(8007d724) void show_splinters(void) {                      // at a0, a1, a2: a3 pictures, as light as a4
    s32 left = self->a3, x = self->a0, y = self->a1, z = self->a2, place = self->a6 * 4;
    u8 light = self->a4;
    s16 palette, slot;
    if (!find_room(U32(OWN) + SPLINTERS, 64, 64, palette, slot)) leave();
    obj *o = object_from(U32(OWN), place);
    if (!self->me) leave();
    o->slot = slot;
    o->x = x;
    o->y = y;
    o->z = z;
    o->flags = STAYS_UPRIGHT;
    o->look = GLOWS;
    o->palette = palette - 128;
    o->height = 0;
    o->depth = fighters_depth;
    o->fec = -1;
    light_up(o, light);
    insert(o, &scene);
    for (play(o); left-- > 0; play(o)) sleep(3);
    take_out(o, &scene);
    give_back(palette, slot);
    leave();
}
TRY_WHEN(rain_splinters, has_file(OWN))
PORT(8007d994) void rain_splinters(void) {                      // like shed_blood
    s32 count = self->a5, place = self->a6 * 4;
    if ((s16)process_count + count + 1 >= MOST_PROCESSES) count >>= 2;
    s16 palette, slot;
    if (!find_room(U32(OWN) + SPLINTERS, 64, 64, palette, slot)) leave();
    obj *o = object_from(U32(OWN), place);
    if (!self->me) leave();
    o->slot = slot;
    o->z = self->a4;
    o->flags = STAYS_UPRIGHT;
    o->look = 0x3022;
    o->palette = palette - 128;
    o->height = FEET;
    o->depth = fighters_depth;
    rain_of(o, count, true);
    give_back(palette, slot);
    leave();
}

// ---- things that fly off and fall ----------------------------------------------------------------------------------------
PORT(8007acc8) void tumble(void) {                              // every frame, while f39c lasts
    if (--self->f39c <= 0 || U8(0x800d8292)) self->ground = 0x81000000;
    self->me->fall += self->me->gravity * 2;
}
static void bounce_away(obj *o, s32 rise) {                     // it comes down, and goes through the ground then
    jump(o, 13, rise, 0x8000, 2, -1);
    self->ground = S32(0x800d7da0) + 0x14400;
    jump(o, 13, rise >> 1, 0x8000, 2, -1);
    take_out(o, &scene);
}
PORT(8007b958) void fly_off_him(void) {                         // what drop_load and drop_form throw away
    enum { TO_LEFT_AND_RIGHT = 0x30000 };
    u32 file = self->f384;
    s32 floor = self->f380, place = self->each_frame * 4 + 0x104, picture = self->each_frame;
    bool drops = self->f390;
    s32 rise = 0;
    s16 palette = share_palette(file + self->f388 + 4, 256, 0), slot = reserve_slot(40, 128);
    if (slot < 0) leave();
    obj *o = new_object(table<s32>(file + place), 0, table<s32>(file), 1);
    o->slot = slot;
    o->x = self->a8;
    o->y = self->a9;
    self->ground = floor;
    o->flags = STAYS_UPRIGHT;
    o->palette = palette - 128;
    o->look = PLAIN;
    o->height = FEET;
    self->script.at = file + U32(file + place);
    insert(o, &scene);
    play(o);
    self->a6 = AT(tumble);
    self->f39c = 240;
    if (!drops) {
        rise = -0x80000 - dice(0x60000);
        s32 speed = give_or_take(TO_LEFT_AND_RIGHT);
        jump(self->me, speed, rise, 0x8000, 1, -1);
    } else {
        s32 speed = give_or_take(0x10000);
        jump(self->me, speed, 0, 0x8000, 1, -1);
    }
    if (file == U32(0x800d7f98)) play_sound(0x31, 0, side_of_x(self->me->x));
    s32 noise = file == U32(0x800d7fb4) ? 0x113 : file == U32(0x800d7de8) ? 0x205 : 0x22a;
    play_sound(noise, 0, side_of_x(self->me->x));
    end_of_script(picture + 65);
    self->ground += 0xc800;
    jump(self->me, 13, rise >> 1, 0x8000, 2, -1);
    take_out(self->me, &scene);
    free_slot(slot);
    drop_palette(palette);
    leave();
}
static obj *flying_piece(s32 place, s16 palette, s16 slot) {
    obj *o = object_from(U32(WEAPONS), place);
    if (!o) return nullptr;
    o->slot = slot;
    o->x = self->a8;
    o->y = self->a9;
    o->depth = fighters_depth - 1;
    self->ground = S32(0x800d7da0) + 0xe000;
    o->flags = STAYS_UPRIGHT;
    o->look = PLAIN;
    o->palette = palette - 128;
    o->height = FEET;
    return o;
}
PORT(8007bccc) void fly_as_bit(void) {
    s16 palette, slot;
    if (!find_room(0x800bd644, 27, 27, palette, slot)) leave();
    if (obj *o = flying_piece(0xfa8, palette, slot)) {
        if (chance(500) == YES) o->flags += MIRRORED;
        if (chance(500) == YES) o->flags += UPSIDE_DOWN;
        insert(o, &scene);
        play(o);
        self->a6 = AT(tumble);
        s32 rise = -0x30000 - dice(0x70000), speed = dice(0x40000) + 0x10000;
        if (chance(500) == YES) speed = -speed;
        o->speed = speed + self->a0;
        bounce_away(o, rise);
    }
    give_back(palette, slot);
    leave();
}
static void fly_as_limb(s32 place, s32 w, s32 h, bool either_way, s32 least_rise) {
    s16 palette, slot;
    if (!find_room(0x800bda68, w, h, palette, slot)) leave();
    if (obj *o = flying_piece(place, palette, slot)) {
        s32 speed = dice(0x40000) + 0x10000;
        if ((u32)self->a8 < (u32)hero_obj->x) o->flags += MIRRORED; else speed = -speed;    // left of the middle: never
        if (either_way && chance(500) == YES) o->flags += UPSIDE_DOWN;
        insert(o, &scene);
        for (s32 n = dice(10); n < 11; n++) play(o);
        self->a6 = AT(tumble);
        s32 rise = -least_rise - dice(0x80000);
        o->speed = speed + self->a0;
        bounce_away(o, rise);
    }
    give_back(palette, slot);
    leave();
}
PORT(8007bfcc) void fly_as_limb_1(void) { fly_as_limb(0xf84, 28, 32, true, 0x30000); }
PORT(8007b684) void fly_as_limb_2(void) { fly_as_limb(0xf7c, 32, 34, false, 0x40000); }
void fly_apart(obj *o, s32 ground, s32 rise) {
    enum { ASIDE = 0x1400 };
    s32 both = top_edge(o);
    both += bottom_edge(o);
    s32 half = both >> 1;
    self->a0 = rise;
    self->a9 = half + (both >> 2);
    S32(0x800d7da0) = ground;
    for (addr limb : each(AT(fly_as_limb_2), AT(fly_as_limb_1))) {
        for (s32 aside : each(-ASIDE, ASIDE)) { self->a8 = o->x + aside; spawn_at(ANYBODY, limb); }
        if (limb == AT(fly_as_limb_2)) self->a9 -= half;
    }
    self->a8 = o->x;
    self->a9 = top_edge(o);
    spawn(ANYBODY, fly_as_bit);
}

// ---- bursts: the pictures of explosions, out of the level's own file ----------------------------------------------------------
static bool has_a_slot(void) { return (u16)self->me->slot < 1300; }
TRY_WHEN(show_and_go, has_a_slot())
PORT(8007c614) void show_and_go(void) {                         // a5 says that it is still there
    self->a5 = 1;
    play_on(4);
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    self->a5 = 0;
    sleep(6);
    leave();
}
TRY_WHEN(show_the_same, with(&proc::a8, hero.at))
PORT(8007c6cc) void show_the_same(void) {                       // as the process a8 shows
    proc *other = at_address<proc>(self->a8);
    for (; other->a5; sleep(4)) {
        memcpy(&self->me->f60, &other->me->f60, 0x40);
        self->me->ffa = 0;
    }
    take_out(self->me, &scene);
    leave();
}
enum { ANY_WAY = 0x10, ANY_WAY_UP = 0x20 };
GLOBAL(ptr<proc>, last_burst, 0x800d7be4);
TRY_WHEN(show_burst, has_file(OWN))
PORT(8007c7a8) void show_burst(u32 n, u32 colours, s32 x, s32 y, s32 depth, s32 how) {
    static const u8 sizes[6][2] = {{170, 197}, {63, 119}, {72, 120}, {58, 58}, {50, 63}, {48, 40}};
    const obj *like = self->me;                                 // one that is there already: this one is a copy
    if (!like) {
        s16 palette, slot;
        s32 w = n < 6 ? sizes[n][0] : n == 14 ? 90 : 64, h = n < 6 ? sizes[n][1] : n == 14 ? 84 : 64;
        if (!find_room(colours + 4, w, h, palette, slot)) return;
        obj *o = object_from(U32(OWN), level == FORTRESS && stage == 8 && n == 2 ? 0x13c : n * 4);
        if (!o) { drop_palette(palette); free_slot(slot); return; }
        o->slot = slot;
        o->palette = palette - 128;
        o->flags = STAYS_UPRIGHT;
        if (how & ANY_WAY && chance(500) == YES) o->flags |= MIRRORED;
        if (how & ANY_WAY_UP && chance(500) == YES) o->flags |= UPSIDE_DOWN;
    } else {
        self->me = new_blank();
        if (!self->me) return;
        look_like(self->me, like);
    }
    self->me->x = x;
    self->me->y = y + 0xd800;
    self->me->depth = depth;
    self->me->height = FEET;
    self->me->look = GLOWS;
    insert(self->me, &scene);
    if (!like) {
        last_burst = spawn(0x100, show_and_go);
        self->me->owner = last_burst;
        last_burst->a5 = 1;
    } else {
        self->a8 = last_burst.at;
        spawn(0x100, show_the_same);
    }
}
TRY_WHEN(make_burst, has_file(OWN))
PORT(8007cb4c) s32 make_burst(s32 n, u32 colours, s32 x, s32 y, s32 depth, s32 how) {
    s16 palette, slot;
    if (!find_room(colours + 4, 60, 51, palette, slot)) return 0;
    obj *o = object_from(U32(OWN), n * 4);
    if (!o) { drop_palette(palette); free_slot(slot); return 0; }
    o->slot = slot;
    o->palette = palette - 128;
    o->flags = STAYS_UPRIGHT;
    if (how & ANY_WAY && chance(500) == YES) o->flags += MIRRORED;
    if (how & ANY_WAY_UP && chance(500) == YES) o->flags += UPSIDE_DOWN;
    o->x = x;
    o->y = y;
    o->depth = depth;
    o->height = 0;
    o->look = PLAIN;
    insert(o, &scene);
    return 1;
}
TRY_WHEN(smoke_within, has_file(OWN))
PORT(80080bd0) void smoke_within(s32 left, s32 right, s32 top, s32 bottom) {
    s32 w = right - left, h = bottom - top;
    for (int n = 0; n < 2; n++) {
        self->me = nullptr;
        s32 x = left + (w >> 1) + give_or_take(w), y = top + (h >> 1) + give_or_take(h);
        show_burst(3, SMOKE, x, y, 0, ANY_WAY | ANY_WAY_UP);
        self->me->fall = -0xe000;
    }
}

// ---- water ----------------------------------------------------------------------------------------------------------------------
static obj *some_water(s32 picture, s32 height, s16 palette) {
    u32 file = U32(WATER_FILE);
    obj *o = new_object(table<s32>(file + picture * 4), 0, table<s32>(file), 1);
    o->slot = self->a6;
    self->ground = 0;
    o->path = 0;
    o->speed = 0;
    o->fall = 0;
    o->flags = self->a3 | STAYS_UPRIGHT;
    o->look = GLOWS;
    o->height = height;
    o->palette = palette - 128;
    o->gravity = 0x7851;
    return o;
}
static void show_water(void) {                                  // picture a4 at a rate of a5
    insert(self->me, &scene);
    set_script(0, self->a4);
    play_on(self->a5);
    free_slot(self->a6);
    take_out(self->me, &scene);
    leave();
}
static bool with_water(void) { self->a6 = any(40); return has_file(WATER_FILE); }             // a6 a slot
TRY_WHEN(splash_at_hero, with_water())
PORT(80080618) void splash_at_hero(void) {
    s16 palette = share_palette(U32(WATER_FILE) + WATER_COLOURS, 256, 0);
    place_here(self->me);
    obj *o = some_water(self->a4, 50, palette);
    o->x = hero->me->x;
    o->y = self->a1 + 0x6e00;
    o->z = hero->me->z - 0x100;
    show_water();
}
TRY_WHEN(splash_there, with_water())
PORT(80080800) void splash_there(void) {
    s16 palette = share_palette(U32(WATER_FILE) + WATER_COLOURS, 256, 0);
    obj *o = some_water(self->a4, 0, palette);
    o->x = self->a0;
    o->y = self->a1;
    o->z = self->a2;
    show_water();
}
PORT(800809ac) void fall_faster(void) { self->me->fall += self->me->gravity; }
TRY_WHEN(fly_as_big_drop, has_file(WATER_FILE))
PORT(800809d8) void fly_as_big_drop(void) {                        // a4 fast, a3 up
    s16 palette = share_palette(U32(WATER_FILE) + WATER_COLOURS, 256, 0), slot = reserve_slot(20, 20);
    if (slot < 0) leave();
    u32 file = U32(WATER_FILE);
    obj *o = new_object(table<s32>(file + 0x20), 0, table<s32>(file), 1);
    o->slot = slot;
    o->x = self->a0;
    o->y = self->a1;
    o->z = self->a2;
    self->ground = hero->ground - 0xa00 + (dice(20) << 8);
    o->path = 0;
    o->flags = STAYS_UPRIGHT;
    o->look = GLOWS;
    o->height = 0;
    o->palette = palette - 128;
    o->gravity = 0x7851;
    o->file.at = file;
    insert(o, &scene);
    set_script(0, 8);
    self->a6 = AT(fall_faster);
    jump(self->me, self->a4, self->a3, 0x7851, 4, -1);
    set_script(0, 10);
    play_on(4);
    free_slot(slot);
    take_out(self->me, &scene);
    leave();
}

// ---- bombs -------------------------------------------------------------------------------------------------------------------------
static s32 how_far(s32 x, s32 y) { return SquareRoot0(x * x + y * y); }
static bool lands(void) {
    s32 met = 0;
    for (s32 n = 0; n < floor_count && !met; n++) if (floor_there[n]) met = meet_floor(&floors[n], self->me, self, n);
    return met;
}
TRY_WHEN(throw_bomb, has_file(BOMB_FILE))
PORT(8007ad2c) void throw_bomb(void) {                          // from a0, a1, a2, as fast as a3
    s16 palette, slot;
    if (!find_room(U32(BOMB_FILE) + 0x9024, 32, 32, palette, slot)) leave();
    play_sound(0x6d, 0, 0);
    u32 file = U32(BOMB_FILE);
    obj *o = new_object(table<s32>(file + 0x40), 0, table<s32>(file), 1);
    o->slot = slot;
    o->x = self->a0;
    o->y = self->a1;
    o->z = self->a2;
    self->ground = 0;
    o->path = 0;
    o->speed = self->a3;
    o->flags = STAYS_UPRIGHT;
    o->look = PLAIN;
    o->height = 0;
    o->palette = palette - 128;
    o->gravity = 0x7851;
    o->fae = hero_obj->fae;
    start_script(16);
    insert(self->me, &scene);
    for (s32 n = 0;;) {
        sleep(2);
        tumble();
        s32 fall = self->me->fall;
        bool met = lands();
        for (s32 i = 0; !met && i < path_count; i++) met = meet_path(&paths[i], self->me, self, i);
        if (met) {                                              // it bounces once
            sleep(2);
            obj *me = self->me;
            me->fall = -(fall >> 1);
            me->y += (me->fall >> 7) + (me->fall >> 8);
            me->gravity = 0x7851;
            me->speed >>= 1;
            play(self->me); sleep(2); tumble();
            play(self->me); sleep(2); tumble();
            sleep(2); tumble();
            play(self->me); sleep(2); tumble();
            sleep(2); tumble();
            play(self->me); sleep(2); tumble();
            for (s32 i = 0; i < 10; i++) {
                play(self->me);
                sleep(2);
                if (lands()) { self->me->speed = 0; break; }
                tumble();
            }
            break;
        }
        if (how_far((hero_obj->x >> 8) - (self->me->x >> 8), (hero_obj->y >> 8) - (self->me->y >> 8)) < 64) break;
        n++;
        play(self->me);
        if (n >= 50) break;
    }
    place_here(self->me);
    take_out(self->me, &scene);
    drop_palette(palette);
    free_slot(slot);
    spawn(ANYBODY, explode);
    leave();
}
void ring_grows(s32 size, s32 by, s32 frames, s32 brighter) {        // what spread_ring is to do
    S32(0x800d7db8) = by;
    S32(0x800d7dc0) = size;
    S32(0x800d7dc8) = frames;
    S32(0x800d7db4) = brighter;
}
TRY_WHEN(explode, has_file(BOMB_FILE))
PORT(8007b2b0) void explode(void) {
    in_frame<u16, 40, 16> harm;
    *harm = 16;
    s16 palette, slot;
    if (!find_room(U32(BOMB_FILE) + 0x922c, 96, 96, palette, slot)) leave();
    ring_grows(128, -1, 6, 2);
    self->a4 = 112;
    self->a5 = 0;
    self->a6 = 0;
    self->a1 -= 0x6000;
    spawn(ANYBODY, spread_upright_ring);
    self->a1 += 0x6000;
    if (how_far((hero_obj->x >> 8) - (self->me->x >> 8), (hero_obj->y >> 8) - 62 - (self->me->y >> 8)) < 160) {
        take_health(hero, &*harm);
        hero->func = AT(be_cut_by_blade);
        hero->a8 = self->me->x;
        make_do(AT(be_cut_by_blade), hero);
    }
    play_sound(0x6e, 0, 0);
    u32 file = U32(BOMB_FILE);
    obj *o = new_object(table<s32>(file + 0x44), 0, table<s32>(file), 1);
    o->slot = slot;
    o->x = self->a0;
    o->y = self->a1 - 0x2000;
    o->z = self->a2;
    self->ground = 0;
    o->path = 0;
    o->speed = 0;
    o->flags = STAYS_UPRIGHT;
    o->look = PLAIN;
    o->height = 32;
    o->palette = palette - 128;
    o->gravity = 0x7851;
    light_up(o, 64);
    start_script(17);
    insert(self->me, &scene);
    play_on(4);
    for (int n = 0; n < 2; n++) {
        for (int i = 0; i < 4; i++) o->r[i] = o->g[i] = o->b[i] = o->r[i] - 16;
        sleep(2);
    }
    take_out(self->me, &scene);
    drop_palette(palette);
    free_slot(slot);
    leave();
}

// ---- two pictures side by side that grow together: ice that bursts, and light ---------------------------------------------------------
static bool ice_bursts(void) { self->script.at = 0xf74; self->a9 = 7; return with(&proc::a8, U32(WEAPONS)); }
TRY_WHEN(burst_open, ice_bursts())
PORT(8007e300) void burst_open(void) {                          // a8 the file, script and a9 the place in it
    blending = 1;
    u32 file = self->a8;
    s16 slot = reserve_slot(80, 80);
    if (slot < 0) leave();
    u32 place = self->script.at + self->a9 * 4;
    s16 palette = share_palette(WHITE, 256, 0);
    if (palette < 0) { free_slot(slot); leave(); }
    obj *o = new_object(table<s32>(file + place), 0, table<s32>(file), 1), *other = new_blank();
    o->slot = slot;
    o->palette = palette - 128;
    o->x = S32(0x800d8218);
    o->y = S32(0x800d8224);
    o->z = S32(0x800d8228) + 128;
    o->dirx = hero->me->dirx;
    o->fae = hero->me->fae;
    o->dirz = hero->me->dirz;
    self->ground = 0xe000;
    o->flags = 0x40;
    o->look = GLOWS;
    o->height = FEET;
    light_up(o, 128);
    o->depth = hero_obj->depth;
    o->fec = -1;
    self->script.at = file + U32(file + place);
    look_like(other, o);
    insert(other, &scene);
    insert(o, &scene);
    self->a8 = guest_of(other);
    become(open_wider);
}
TRY_WHEN(open_wider, has_a_slot() && with(&proc::a8, hero_obj.at))
PORT(8007e5f8) void open_wider(void) {
    u16 rate = S32(0x800d7ae0);
    bool fades = S32(0x800d7ae4);
    obj *other = at_address<obj>(self->a8);
    while (*self->script) {
        play(self->me);
        look_like(other, self->me);
        other->ffa = 0;
        other->flags |= MIRRORED;
        other->x += other->pic->mid << 9;
        sleep(rate);
    }
    if (fades) {
        s32 light = other->r[0] - 32;
        for (int n = 0; n < 15; n++, light -= 32) {
            if (light < 0) light = 0;
            light_up(other, light);
            light_up(self->me, light);
            sleep(2);
        }
    }
    take_out(self->me, &scene);
    take_out(other, &scene);
    free_slot(self->me->slot);
    leave();
}

// ---- rings of light ------------------------------------------------------------------------------------------------------------------
enum { SHINES = 0x3e, RING = 600 };
// Two quads with one half of the ring each, upright or flat on the ground
void shape_ring(face *halves, s16 size, bool flat) {
    static const s8 upright[2][4][2] = {{{1, -1}, {1, 1}, {0, 1}, {0, -1}}, {{0, -1}, {0, 1}, {-1, 1}, {-1, -1}}},
        lying[2][4][2] = {{{1, -1}, {0, -1}, {0, 1}, {1, 1}}, {{0, -1}, {-1, -1}, {-1, 1}, {0, 1}}};
    for (int half = 0; half < 2; half++)
        for (int n = 0; n < 4; n++) {
            const s8 *at = (flat ? lying : upright)[half][n];
            svec &corner = halves[half].at[n];
            corner.x = at[0] * size;
            (flat ? corner.z : corner.y) = at[1] * size;
        }
}
void light_ring(lights &l, u8 r, u8 g, u8 b) {
    for (int n = 0; n < 4; n++) {
        u8 *light = (u8 *)&l.at[n];
        light[0] = r;
        light[1] = g;
        light[2] = b;
        if (!n) light[3] = SHINES;
    }
}
void make_ring(mesh *m, face *faces, lights *colours, s16 size, s16 palette, bool flat) {
    enum { ACROSS = 31, DOWN = 63 << 8 };
    static const u16 upright[2][4] = {{0, DOWN, ACROSS, DOWN | ACROSS}, {ACROSS, DOWN | ACROSS, 0, DOWN}},      // uv0, uv1, uv2, uv3
        lying[2][4] = {{0, ACROSS, DOWN, DOWN | ACROSS}, {ACROSS, 0, DOWN | ACROSS, DOWN}};
    memset((void *)faces, 0, 2 * sizeof *faces);
    shape_ring(faces, size, flat);
    for (int half = 0; half < 2; half++) {
        const u16 *uv = (flat ? lying : upright)[half];
        faces[half].at[0].w = RING;
        faces[half].at[1].w = palette;
        faces[half].at[2].w = uv[0];
        faces[half].at[3].w = uv[1];
        faces[half].uv2 = uv[2];
        faces[half].uv3 = uv[3];
    }
    memset((void *)m, 0, sizeof *m);
    m->faces = faces;
    m->count = 2;
    m->colours = colours;
}
static void grow_ring(mesh *m, face *faces, lights *colours, bool flat) {
    s32 brighter = S32(0x800d7db4), by = S32(0x800d7db8), frames_ = S32(0x800d7dc8);
    for (int half = 0; half < 2; half++) light_ring(colours[half], self->a4, self->a5, self->a6);
    s16 palette = share_palette(RINGS, 256, 0);
    if (palette < 0) leave();
    s32 size = S32(0x800d7dc0);
    make_ring(m, faces, colours, size, palette - 128, flat);
    RotMatrixYXZ(table<svec>(0x800d7af8), &m->place);
    m->place.t[0] = self->a0 >> 8;
    m->place.t[1] = self->a1 >> 8;
    m->place.t[2] = self->a2 >> 8;
    obj *o = new_blank();
    m->band = hero_obj->depth;
    o->file.at = guest_of(m);
    o->flags = 0x80;
    insert(o, &scene);
    for (s32 n = 0; n < frames_; n++) {
        for (int half = 0; half < 2; half++) for (u32 &corner : colours[half].at) ((u8 *)&corner)[2] += brighter;
        shape_ring(faces, size += by, flat);
        sleep(2);
    }
    take_out(o, &scene);
    leave();
}
// Both around a0, a1, a2, and of the colour a4, a5, a6. The meshes stand on the stack.
PORT(8007e8e8) void spread_flat_ring(void) {
    struct pieces { mesh m; face faces[2]; lights colours[2]; };
    in_frame<pieces, 240, 16> p;
    grow_ring(&p->m, p->faces, p->colours, true);
}
PORT(8007eca8) void spread_upright_ring(void) {
    struct pieces { face faces[2]; lights colours[2]; mesh m; };
    in_frame<pieces, 240, 16> p;
    grow_ring(&p->m, p->faces, p->colours, false);
}

// ---- a frozen one breaks: his picture falls apart into 64 pieces ------------------------------------------------------------------------
enum { PIECES = 64, IN_A_ROW = 8 };
TABLE(face, ice, 0x800d95b0, PIECES);
TABLE(lights, ice_light, 0x800d9eb0, PIECES);
struct svec3 { s16 x, y, z; };
TABLE(svec3, ice_speed, 0x800da2b0, PIECES);

static void cut_into_pieces(const obj *o) {
    const picture *pic = o->pic;
    bool mirrored = o->flags & MIRRORED;
    s32 w = (u16)o->w, h = (u16)o->h;
    s32 left = mirrored ? (w - pic->mid) * 2 : -pic->mid * 2;
    s32 across = mirrored ? -w >> 2 : ((w - pic->mid) * 2 - left) >> 3;
    s32 top = (-FEET - pic->foot) * 2, down = ((h - (pic->foot + FEET)) * 2 - top) >> 3;
    s32 du = w >> 3, dv = h >> 3;
    for (int n = 0; n < PIECES; n++) {
        s32 column = n % IN_A_ROW, row = n / IN_A_ROW, x = left + column * across, y = top + row * down;
        s32 u = column * du, v = row * dv;
        face &f = ice[n];
        f.at[0].x = mirrored ? x + across : x;
        f.at[1].x = mirrored ? x : x + across;
        f.at[2].x = f.at[3].x = x + across;
        f.at[0].y = f.at[1].y = y;
        f.at[2].y = f.at[3].y = y + down;
        f.at[2].w = (mirrored ? u + du : u) | v << 8;
        f.at[3].w = (mirrored ? u : u + du) | v << 8;
        f.uv2 = f.uv3 = (u + du) | (v + dv) << 8;
        for (svec &corner : f.at) corner.z = 0;
        f.at[0].w = o->slot;
        f.at[1].w = o->palette;
    }
}
static void shrink(face &f, s32 part) {
    for (int n = 0; n < 2; n++) {
        f.at[n].x += (f.at[3].x - f.at[n].x) >> part;
        f.at[n].y += (f.at[3].y - f.at[n].y) >> part;
    }
}
TRY_WHEN(fall_to_pieces, with(&proc::a8, hero.at))
PORT(8007f168) void fall_to_pieces(void) {                      // a process: a8 is who
    enum { GONE = 0x100 };
    in_frame<mesh, 184, 16> m;
    proc *he = at_address<proc>(self->a8);
    if (he->me->chr != WATER_GOD) he->health = 0;
    if (in_pieces) leave();
    play_sound(0x34, 0, side_of_x(he->me->x));
    he->me->look |= HIDDEN;
    he->me->look |= GONE;
    in_pieces = he;
    SetRotMatrix(view);
    SetTransMatrix(view);
    memset((void *)m.there, 0, sizeof *m);
    m->faces = ice;
    m->count = PIECES;
    m->colours = ice_light;
    RotMatrixYXZ(table<svec>(0x800d7af8), &m->place);
    m->place.t[0] = he->me->x >> 8;
    m->place.t[1] = he->me->y >> 8;
    m->place.t[2] = he->me->z >> 8;
    for (lights &l : ice_light)
        for (int n = 0; n < 4; n++) {
            u8 *light = (u8 *)&l.at[n];
            light[0] = light[1] = light[2] = 128;
            if (!n) light[3] = SHINES;
        }
    for (svec3 &speed : ice_speed) {
        speed.x = give_or_take(0x800);
        speed.y = -dice(0x2100) - 0x2400;
        speed.z = give_or_take(0x200);
    }
    cut_into_pieces(he->me);
    obj *o = new_blank();
    o->file.at = guest_of(m.there);
    o->flags = 0x80;
    insert(o, &scene);
    for (int n = 0; n < 60; n++) {
        for (int i = 0; i < PIECES; i++) {
            face &f = ice[i];
            if (f.at[0].y < 0) {                                // above the ground
                for (svec &corner : f.at) {
                    corner.x += ice_speed[i].x >> 8;
                    corner.y += ice_speed[i].y >> 8;
                    corner.z += ice_speed[i].z >> 8;
                }
                if (!(n & 15)) shrink(f, 3);
                ice_speed[i].y += 0x500;
            } else shrink(f, 2);
        }
        sleep(2);
    }
    take_out(o, &scene);
    if (he->me->chr != WATER_GOD) {
        take_out(he->me, &scene);
        kill(he);
    }
    in_pieces = nullptr;
    leave();
}

// ---- ice on a floor: whoever comes slips --------------------------------------------------------------------------------------
TRY_WHEN(ice_on_floor, with(&proc::a0, any(floor_count)))
PORT(8007cf1c) void ice_on_floor(void) {                          // before self->me, on the floor a0
    enum { SLIPS = 0x624, WIDE = 0x4800, LONG = 188 };
    proc *he = nullptr;
    S16(0x800d7d60) = 1;
    const obj *thrower = self->me;
    s32 floor = self->a0;
    s16 palette = share_palette(WHITE, 256, 0);
    if (palette < 0) leave();
    s16 slot = reserve_slot(72, 12);
    if (slot < 0) drop_palette(palette);
    obj *o = object_from(U32(WEAPONS), 0xfb8);
    o->palette = palette - 128;
    o->slot = slot;
    o->flags = STAYS_UPRIGHT;
    if (chance(500) == YES) self->me->flags |= MIRRORED;
    o->x = thrower->x + (thrower->flags & MIRRORED ? -0x12200 : 0x12200);
    const platform &f = floors[floor];
    o->depth = fighters_depth + 1;
    o->y = (f.y << 8) + 0xd800;
    s32 left = ((f.x + f.points[0].x) << 8) + WIDE - o->x, right = o->x - (((f.x + f.points[f.count - 1].x) << 8) - WIDE);
    if (left > 0 && right < left) o->x += left;                 // it stays on it
    else if (right > 0) o->x -= right;
    o->height = FEET;
    o->look = GLOWS;
    insert(o, &scene);
    play(o); sleep(8);
    play(o); sleep(8);
    play(o); sleep(8);
    play(o);
    bool melts = false;
    for (s32 n = 0; n < LONG;) {
        for (int i = 0; i < 4 && !melts; i++) {
            proc *p = find_process(2 + i, 0xffff);
            if (!p || p->action == SLIPS || p->action == REELS || p->action == FROZEN || p->action == DEAD || p->in_air) continue;
            if (p->me->chr == WATER_GOD || p->me->y != o->y - 0xd800 || absolute(o->x - p->me->x) >= WIDE) continue;
            he = p;
            if (p->me->chr != FIRE_GOD) {
                p->a8 = n;
                p->func = AT(slip);
                p->a9 = o->x;
                make_do(AT(slip), p);
            } else {
                sound(0x145);
                ptr<proc> flames = spawn(0x28, burn_where_he_was);
                flames->f380 = 8;
                flames->f388 = -0x3c00;
                flames->f384 = self.at;
                melts = true;
            }
        }
        if (melts) break;
        sleep(2);
        if (he && he->action != SLIPS) break;
        n++;
    }
    play(o); sleep(8);
    play(o); sleep(8);
    play(o); sleep(8);
    play(o); sleep(8);
    S16(0x800d7d60) = 0;
    take_out(o, &scene);
    free_slot(slot);
    leave();
}

// ---- shots: what a fighter throws or breathes, with pictures of his own file -------------------------------------------------------------------
TABLE(ptr<u32>, files_of, 0x800ae558, 40);                      // by character: the variable with his file
static bool has_own_file(void) { u32 chr = argument(cpu, 0); return chr < 40 && files_of[chr].at >> 24 == 0x80 && has_file(files_of[chr].at); }
TRY_WHEN(make_shot, has_own_file())
PORT(8006f74c) void make_shot(u16 chr, s32 picture, s32 height, s16 w, s16 h, s32 *slot, s32 colours) {     // at a0, a1, a2
    self->a3 = self->me->flags & MIRRORED;
    u32 file = *files_of[chr];
    s16 palette = share_palette(file + colours + 4, 256, 0);
    new_object(table<s32>(file + picture * 4 + 0x104), 0, table<s32>(file), 1);
    self->me->slot = 35;
    if (w && h) {
        *slot = reserve_slot(w, h);
        if (*slot < 0) leave();
        self->me->slot = *slot;
    }
    obj *o = self->me;
    o->palette = palette - 128;
    o->x = self->a0;
    o->y = self->a1;
    o->z = self->a2 - 1;
    o->height = height;
    o->path = 0;
    o->flags = self->a3 | 0x40;
    o->look = GLOWS;
    o->chr = chr;
    insert(o, &scene);
}
TRY_WHEN(make_shot_here, has_own_file())
PORT(8006f91c) void make_shot_here(u16 chr, s32 picture, s32 height, s16 w, s16 h, s32 *slot, s32 colours) {
    place_here(self->me);
    make_shot(chr, picture, height, w, h, slot, colours);
}
LIMITS(80075c6c, 1: 0..20)
PORT(80075c6c) u16 hits_with(obj *o, u16 blow) { return strike(blow_of(o, blow), 0); }
PORT(8006f980) void bob(s32 *speed, s32 y, s32 frames_) {       // up and down around y
    obj *o = self->me;
    if (o->y < y - 0x600 || y + 0x600 < o->y) {
        for (s32 n = 0; n < frames_; n++) { o->fall = (y - o->y) * 8; sleep(1); }
        return;
    }
    for (s32 n = 0; n < frames_; n++) {
        o->fall = *speed;
        s32 now_at = o->y;
        if (*speed < 0 && now_at < y - 0x400) *speed = -*speed;
        if (*speed > 0 && y + 0x400 < now_at) *speed = -*speed;
        sleep(1);
    }
}

// ---- over the picture -----------------------------------------------------------------------------------------------------------------------------
PORT(800812f8) void flash(void) {
    for (int n = 0; n < 7; n++) {
        plain_quad *q = (plain_quad *)new_packet();
        note_packet(q, ALL_OVER);
        q->length = 8;
        q->code = 0x38;
        SetSemiTrans((packet *)q, 1);
        u8 light = 128 - 32 * n;
        q->r0 = q->g0 = q->b0 = q->r1 = q->g1 = q->b1 = light;
        q->r2 = q->g2 = q->b2 = q->r3 = q->g3 = q->b3 = light;
        q->x0 = q->x2 = 0;
        q->x1 = q->x3 = 320;
        q->y0 = q->y1 = 240;
        q->y2 = q->y3 = 0;
        link_in(drawing->order[0], q);
        sleep(1);
    }
    leave();
}
static s32 write_number(s32 v, u32 text) {                      // four figures; the answer: how many it does not need
    s32 spare = 0;
    for (int n = 3; n >= 0; n--, v /= 10) {
        if (v % 10 || v / 10) U8(text + n) = '0' + v % 10;
        else spare++;
    }
    return spare;
}
PORT(80080d1c) void show_two_counts(void) {                     // a8 and a9 come in from the left, and go again
    enum : u32 { FIRST = 0x800d7b04, SECOND = 0x800d7b0c, FONT_COLOURS = 0x800bde28 };
    s32 first = write_number(self->a9, FIRST), second = write_number(self->a8, SECOND);
    s32 x = -80, other_x = -97, by = 6, other_by = 6;
    for (s32 n = 0; n < 150; sleep(1)) {
        if (n == 90) by = -8;
        if (n == 94) other_by = -8;
        x += by;
        other_x += other_by;
        if (x >= 11) { x = 10; by = 0; }
        if (other_x >= 18) { other_x = 17; other_by = 0; }
        n++;
        print_thin(table<u8>(U32(0x800d7ae8)), x, 60, 1, FONT_COLOURS);
        print_thin(table<u8>(FIRST + first), x + 78, 60, 1, FONT_COLOURS);
        print_thin(table<u8>(U32(0x800d7aec)), other_x, 70, 1, FONT_COLOURS);
        print_thin(table<u8>(SECOND + second), other_x + 71, 70, 1, FONT_COLOURS);
    }
    leave();
}
PORT(8007aa08) void dim(plain_quad *q, s32 part) {              // to so many 128ths
    for (int n = 0; n < 4; n++) for (int rgb = 0; rgb < 3; rgb++) {
        u8 &v = ((u8 *)q)[4 + 8 * n + rgb];
        v = v * part / 128;
    }
}

// For some levels, a process: a0 how often an object (a1) shows two other palettes, one after the other, from the level's file
void flash_in(s32 one_colour, s32 other_colour) {
    s32 times = self->a0;
    obj *o = at_address<obj>(self->a1);
    s16 one = share_palette(U32(OWN) + one_colour, 256, 0), other = share_palette(U32(OWN) + other_colour, 256, 0), was = o->palette;
    auto wear = [o](s16 palette) { o->palette = palette; const colours &c = palettes[128 + palette]; o->clut = c.clut; sleep(2); };
    for (s32 n = 0; n < times; n++) { wear(one - 128); wear(was); wear(other - 128); }
    drop_palette(one);
    drop_palette(other);
    o->palette = was;
    const colours &c = palettes[128 + was];
    o->clut = c.clut;
    leave();
}
