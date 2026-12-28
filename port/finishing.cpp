// How two of the hero's enemies end, the first one in the temple and the last one in the fortress: beaten,
// they stand dazed, and his next uppercut takes the head off.
#include "dust.h"
#include "play.h"

TRY_AS(1, 3)

enum : u32 { FOUNTAIN = 0x800ae4d8 };                           // a cloud: of blood
enum { UPPERCUT = 0x10e, STRUCK = 0x603, DEAD = 0x502, HIGH = 108, MOST = 0x7ff0ffff };

static bool in_temple(void) { return level == TEMPLE; }
static u32 file_of_head(void) { return in_temple() ? OWN : 0x800d81c8; }
static bool at_an_end(void) { return has_code_of(in_temple() ? "temple" : "fortress") && U32(file_of_head()) >> 24 == 0x80; }
static ptr<s32> script_in(u32 file, u32 place) { ptr<s32> p; p.at = file + U32(file + place); return p; }

PORT(80045cd0) void play_song_later(void) {                     // a process: after a0 ticks the song a1
    sleep(self->a0);
    r800a3c08(1);
    play_song(self->a1);
    leave();
}
static void song_of_end(void) {
    r800a3c08(1);
    play_song(in_temple() ? 0x210 : 0x240);
    self->a0 = 180;
    self->a1 = in_temple() ? 0x20e : 0x23c;
    spawn(ANYBODY, play_song_later);
}

TRY_WHEN(fly_head, U32(file_of_head()) >> 24 == 0x80)
PORT(80060ccc) void fly_head(void) {                            // a process
    enum { NEAR_FLOOR = 0x9c40, ASIDE = 0x4e20 };
    his_head = nullptr;
    s16 palette = share_palette(U32(file_of_head()) + (in_temple() ? 0x8e18 : 0x372fc), 256, 0);
    if (palette < 0) leave();
    s16 slot = reserve_slot(in_temple() ? 65 : 60, 68);
    if (slot < 0) { drop_palette(palette); leave(); }
    u32 file = U32(file_of_head()), first = in_temple() ? 0x20 : 0x124;
    his_head = new_object(table<s32>(file + first), 0, table<s32>(file), 1);
    self->script = script_in(U32(file_of_head()), first);
    his_head->palette = palette - 128;
    his_head->slot = slot;
    his_head->x = 0;
    his_head->y = 0;
    his_head->depth = fighters_depth + 1;
    his_head->height = HIGH;
    his_head->look = HIDDEN | 2;                                // until the uppercut shows it
    his_head->flags = (hero_obj->flags & MIRRORED) | 0x1040;
    insert(his_head, &scene);
    play(his_head);
    while (!(his_head->look & HIDDEN)) sleep(2);
    set_rate(2);
    for (; !his_head->gravity; sleep(2)) animate();             // and drops it
    self->script = script_in(U32(file_of_head()), first + 4);
    set_rate(4);
    his_head->speed = 0;
    s32 floor = in_temple() ? 0x86470 : -0xede90;
    while (his_head->y < floor) {
        if (his_head->y > floor - NEAR_FLOOR) {
            his_head->depth = 0;
            his_head->speed += his_head->flags & MIRRORED ? ASIDE : -ASIDE;
        }
        his_head->fall += his_head->gravity;
        s32 fall = his_head->fall;
        if (his_head->y + ((fall >> 7) + (fall >> 8)) > floor) his_head->y = floor;
        animate();
        sleep(2);
    }
    play_sound(0x36, 0, side_of_x(his_head->x));
    his_head->speed = his_head->fall = his_head->gravity = 0;
    while (his_head) sleep(2);
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    leave();
}

PORT(800610f4) void spread_pool(void) {                         // a process: of blood, at a0, a1, as deep as a2
    enum { POOL = 0xfb0 };
    s16 palette = share_palette(0x800bd600, 256, 0);
    if (palette < 0) leave();
    s16 slot = reserve_slot(101, 22);
    if (slot < 0) { drop_palette(palette); leave(); }
    u32 file = U32(WEAPONS);
    obj *o = new_object(table<s32>(file + POOL), 0, table<s32>(file), 1);
    self->script = script_in(U32(WEAPONS), POOL);
    o->slot = slot;
    o->palette = palette - 128;
    o->x = self->a0;
    o->y = self->a1;
    o->height = HIGH;
    o->flags = 0x1040;
    o->look = 2;
    o->depth = self->a2;
    insert(o, &scene);
    play_on(8);
    while (his_head) sleep(2);
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(self->me->palette + 128);
    leave();
}

// The fountain: drops go up and out, and jump once more where they come down.
PORT(800612a8) void begin_drop(grain *g, const cloud *c) {
    g->speed_x = give_or_take(c->speed_x);
    g->speed_y = -dice(c->speed_y) - 34;
    g->speed_z = give_or_take(c->speed_z);
    g->pull_x = 0;
    g->pull_z = 0;
    g->pull_y = c->pull_y;
}
PORT(80061320) void move_drop(grain *g, const cloud *c) {
    fly_grain(g);
    if (c->f1e - c->y < g->y >> 3) {
        g->speed_y = -(g->speed_y >> 1);
        g->y = (c->f1e - c->y) * 8;
    }
}
PORT(800613a8) void spray(void) {                               // a process: whose object has lost its head
    obj *o = self->me;
    self->a5 = 5;
    self->a4 = o->z;
    U16(0x800d7af4) = 0;
    self->a0 = self->a1 = o->flags & MIRRORED ? o->x - 0x5000 : o->x + 0x3200;
    self->a2 = self->a3 = o->y + 0x5000;
    spawn(ANYBODY, shed_blood);
    sleep(2);
    U16(0x800d7af4) = 16;
    spawn(ANYBODY, shed_blood);
    sleep(2);
    U16(0x800d7af4) = 0;
    leave();
}
TRY_WHEN(fall_headless, at_an_end())
PORT(80061484) void fall_headless(void) {
    enum { TO_POOL = 0xd6c0 };
    obj *o = self->me;
    cloud *drops = table<cloud>(FOUNTAIN);
    bool mirrored = o->flags & MIRRORED;
    put_palette(0x800bd748, 256, 139);
    last_scene = FALLING;
    r800a3c08(3);
    if (in_temple()) {
        o->palette = share_palette(U32(OWN) + 0x753c, 256, 0) - 128;
        self->script = script_in(U32(OWN), 0x1c);
        o->file.at = U32(OWN);
    } else set_script(1, 7);
    play(o);
    spawn(ANYBODY, spray);
    S32(0x800d7a98) = 0;
    drops->x = (o->x >> 8) + (in_temple() ? mirrored ? -69 : 50 : mirrored ? -75 : 58);
    drops->y = (o->y >> 8) - (in_temple() ? 131 : 122);
    drops->z = 0;
    drops->chance = 10;
    drops->time = MOST;
    drops->f1e = o->y >> 8;
    self->a0 = FOUNTAIN;
    spawn(ANYBODY, run_cloud);
    sleep(2);
    play_sound(0x46, 3, side_of_x(o->x));
    sleep(300);
    drops->chance = 0;
    r800a3c08(3);
    if (in_temple()) { play_sound(0x40, 0, 63); guest<>(0x801310c0); }
    else guest<>(0x801342ec);
    o->depth = fighters_depth - 1;
    play_on(6);
    play_sound(0x10, 0, my_side());
    if (in_temple()) last_scene = 0;
    self->a0 = o->x + (o->flags & MIRRORED ? -TO_POOL : TO_POOL);
    self->a1 = o->y;
    self->a2 = o->depth + 2;
    spawn(ANYBODY, spread_pool);
    sleep(300);
    drops->time = 0;
    sleep(20);
    if (!in_temple()) last_scene = 0;
    for (;;) sleep(10000);
}

static void sink(obj *o, int pictures) { while (pictures--) { play(o); if (pictures) sleep(6); } }

TRY_WHEN(stand_dazed, at_an_end())
PORT(800617ac) void stand_dazed(void) {
    enum { SCORPION = 18, SHINNOK = 28 };
    obj *o = self->me;
    if ((o->chr != SCORPION && o->chr != SHINNOK) || self->health) return;
    r800a3c08(1);
    guest<>(in_temple() ? 0x80131024 : 0x80134274);
    play_song(in_temple() ? 0x20f : 0x23f);
    self->action = DEAD;
    o->look |= 0x8100;
    set_speed(o, 0);
    set_script(0, 42);
    sink(o, 6);
    last_scene = DAZED;
    if (in_temple()) play_sound(0x3e, 0, 63);
    sleep(300);
    play_sound(in_temple() ? 0x45 : 0x1ab, 3, my_side());
    sleep(300);                                                 // nobody struck him: he falls on his own
    last_scene = FALLING;
    o->depth = fighters_depth - 1;
    guest<>(in_temple() ? 0x801310c0 : 0x801342ec);
    song_of_end();
    sink(o, 4);
    play_sound(0x10, 0, my_side());
    last_scene = 0;
    for (;;) sleep(10000);
}

TRY_WHEN(uppercut, !dazed_one || (at_an_end() && dazed_one->me))
PORT(80045d2c) void uppercut(void) {
    enum { HAND_X = 0x58f9, HAND_Y = 0x1dbc, HELD = 180, HEAVY = 0x200, SUPER = 1 };
    obj *o = self->me;
    begin_move(o);
    whoosh();
    play_one_voice(0, 2, 0, my_side(), self->me->chr);
    set_script(0, 11);
    play(self->me);
    sleep(1);
    play(o);
    sleep(1);
    if (dazed_one) {
        proc *he = dazed_one;
        dazed_one = nullptr;
        busy = 1;
        self->action = UPPERCUT;
        if (in_temple()) other_prison = 1; else S16(0x80135d96) = 0;
        spawn(ANYBODY, fly_head);
        play(o);
        sleep(1);
        he->func = AT(fall_headless);
        send(he, AT(fall_headless));
        sleep(1);
        play(o);
        if (his_head) {
            his_head->look &= ~HIDDEN;
            his_head->x = hero_obj->x + (hero_obj->flags & MIRRORED ? -HAND_X : HAND_X);
            his_head->y = hero_obj->y + HAND_Y;
        }
        play_sound(0x1a, 0, my_side());
        sleep(2);
        sleep(HELD);
        self->script += 2;
        if (his_head) his_head->gravity = 0x7851;
        song_of_end();
        busy = 0;
    }
    self->blow = 8;
    u16 hit = attack(0, 2, UPPERCUT, 11, 1, 8);
    self->action = STRUCK;
    if (hit == NO) sleep(10);
    else if (U16(0x800d8004) == SUPER) sleep(18);
    else {
        if (self->foe->state & HEAVY) { busy = 1; sleep(56); busy = 0; }
        sleep(32);
    }
    self->action = STRUCK;
    play_on(4);
    clear_move();
}
