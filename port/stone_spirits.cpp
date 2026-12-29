// The spirits of the Earth level: they hover over a place, bite whoever comes near, sink into the ground and come up
// again elsewhere. A blow hurts them at once, but behind what they show then they are safe.
#include "dust.h"
#include "specials.h"

TRY_AS(2, 4)

GLOBAL(u32, spirits_file, 0x800d7ec0);
GLOBAL(cloud, shield_dust, 0x8013a0e4);
GLOBAL(cloud, death_dust, 0x8013a164);
GLOBAL(s16, spirits, 0x8013a27c);                               // how many there are
GLOBAL(s32, last_bite, 0x8013a268);
enum { ALIVE = 166, SPIRIT = 25, HOVERS = 0x700 };              // proc::health: any other says it was hit. obj::chr. proc::action
enum { DYING_SOUND = 0x21, FIRST_HUM = 3 };
struct spirit { s32 hovers, sinks, is_gone, rises, is_back; };  // where its scripts stand in the file
// Of its process: a2 the ground in dots, a6 what it shows when it bites, a7 for that one: whose it is

TRY_WHEN(begin_grain_in_earth, has_code_of("earth"))
PORT(earth, 80130ff8) void begin_grain_in_earth(grain *g, const cloud *c) {
    g->speed_x = give_or_take(c->speed_x);
    g->speed_y = give_or_take(c->speed_y);
    g->speed_z = give_or_take(c->speed_z);
    begin_grain(g, c);
}
TRY_WHEN(begin_blown_grain_in_earth, has_code_of("earth"))
PORT(earth, 80131064) void begin_blown_grain_in_earth(grain *g, const cloud *c) { blow_grain(g, c); }
TRY_WHEN(bounce_grain_in_earth, has_code_of("earth"))
PORT(earth, 80131140) void bounce_grain_in_earth(grain *g, const cloud *c) {
    fly_grain(g);
    s32 ground = c->ground - c->y;
    if (ground >= g->y >> 3) return;
    g->speed_y = -(g->speed_y >> 1);
    g->y = ground * 8;
}
static bool some_cloud(void) { self->a0 = guest_of(any(2) ? &shield_dust : &death_dust); self->a1 = any(40); return has_code_of("earth"); }
TRY_WHEN(let_cloud_go, some_cloud())
PORT(earth, 801311c8) void let_cloud_go(void) {                 // a process: a0 the cloud, a1 for how long
    enum { ALWAYS = 10 };
    at_address<cloud>(self->a0)->chance = ALWAYS;
    while ((s16)self->a1-- != 0) sleep(2);
    at_address<cloud>(self->a0)->chance = 0;
    leave();
}

// ---- what is seen beside it ---------------------------------------------------------------------------------------------
enum { SPARK_COLOURS = 0x1098c };
static bool some_spirit(void) { return has_code_of("earth") && has_file(0x800d7ec0) && U32(spirits_file + 0x2c) < 0x20000; }
static bool show_beside(s32 picture, s32 w, s32 h) {            // an object with a script of the spirits' file
    s16 palette = share_palette(spirits_file + SPARK_COLOURS, 256, 0);
    if (palette < 0) leave();
    s32 slot = reserve_slot(w, h);
    if (slot < 0) { drop_palette(palette); leave(); }
    s32 *file = at_address<s32>(spirits_file);
    if (!new_object(file + picture, 0, file, 1)) return false;
    self->script.at = spirits_file + file[picture];
    self->me->slot = slot;
    self->me->palette = palette - 128;
    self->me->flags = 0x40;
    return true;
}
static void take_it_away(void) { free_slot(self->me->slot); drop_palette(self->me->palette + 128); }
struct swipe_blow { s16 x, y, w, h; };
GLOBAL(swipe_blow, swipe, 0x8013a1e4);
TRY_WHEN(swipe_at_hero, some_spirit())
PORT(earth, 80131250) void swipe_at_hero(void) {                // a process: me is the spirit
    enum { AWAY = 0x5500, UP = 0x5000, PICTURES = 8 };
    const obj *it = self->me;
    if (show_beside(11, 110, 24)) {
        bool left = hero_obj->x < it->x;
        if (left) self->me->flags += MIRRORED;
        s32 off = left ? -AWAY : AWAY;
        self->me->x = it->x + off;
        self->me->y = it->y + UP;
        self->me->z = it->z - 1;
        self->me->depth = it->depth;
        self->me->height = FEET;
        self->me->look = GLOWS;
        insert(self->me, &scene);
        sound(0xc8);
        set_rate(1);
        swipe.w = -52;
        u16 hit = NO;
        for (s32 n = 0; n < PICTURES; n++) {
            if (n == 1) swipe.w = -90;
            if (n == 2) swipe.w = -117;
            if (hit == NO) hit = strike(guest_of(&swipe), 0);
            self->me->x = it->x + off;
            self->me->y = it->y + UP;
            animate();
            sleep(2);
        }
        take_out(self->me, &scene);
    }
    take_it_away();
    leave();
}
static void raise_dust(cloud *c, s32 time, u16 pid) {
    self->a0 = guest_of(c);
    self->a1 = time;
    kill_all(pid, 0xffff);
    spawn(pid, let_cloud_go);
}
static bool with_spirit(void) { if (!some_spirit()) return false; self->a7 = any(2) ? 0 : self.at; self->a0 = any(2); return true; }
TRY_WHEN(show_bite, with_spirit())
PORT(earth, 80131558) void show_bite(void) {                    // a process: me is the spirit, a7 its process, a0 that it bites
    enum { UP = 0x1900, PICTURES = 16, PAUSE = 31, ASIDE = 70, OVER = 128 };
    u16 hurt = (difficulty + 2) * 4;
    const obj *it = self->me;
    if (show_beside(10, 104, 102)) {
        if (self->a0 ? hero_obj->x < it->x : S32(0x800d7ff8) < it->x) self->me->flags += MIRRORED;
        self->me->x = it->x;
        self->me->y = it->y + UP;
        self->me->z = it->z - 1;
        self->me->depth = it->depth;
        self->me->height = FEET;
        self->me->look = GLOWS;
        insert(self->me, &scene);
        if (now - last_bite >= PAUSE) {
            last_bite = now;
            if (self->a0) {
                take_health(hero, &hurt);
                hero->a8 = it->x;
                hero->func = AT(be_cut_by_blade);
                make_do(hero->func, hero);
                sound(0xc7);
            }
            cloud &c = shield_dust;
            bool left = self->me->flags & MIRRORED;
            c.speed_x = left ? -absolute(c.speed_x) : absolute(c.speed_x);
            c.pull_x = left ? absolute(c.pull_x) : -absolute(c.pull_x);
            c.ground = self->a2;
            c.x = (it->x >> 8) + (left ? -ASIDE : ASIDE);
            c.y = (it->y >> 8) - OVER;
            c.z = 0;
            raise_dust(&c, 20, 0x54);
        }
        set_rate(2);
        for (s32 n = 0; n < PICTURES && self->a7; n++) {
            self->me->x = it->x;
            self->me->y = it->y + UP;
            animate();
            sleep(2);
        }
        take_out(self->me, &scene);
    }
    take_it_away();
    if (self->a7) at_address<proc>(self->a7)->a6 = 0;
    leave();
}
TRY_WHEN(brighten, has_code_of("earth"))
PORT(earth, 80131dcc) void brighten(void) {                     // a process
    for (s32 n = 0; n < 256; n += 5) {
        u8 light = ((256 - n) * 128 + n * 255) >> 8;
        light_up(self->me, light);
        sleep(2);
    }
    leave();
}
NOT_TRIED(earth, 80131e70, it goes on as long as its sound)
PORT(earth, 80131e70) void sound_of_dying(void) {
    on_stack<request> how;
    how->which = 0;
    play_kept_sound(0xd8, DYING_SOUND, my_side(), how);
    while (channel_state(DYING_SOUND) == 3) {
        how->side = my_side();
        change_tune(DYING_SOUND, (request *)how);
        sleep(2);
    }
    leave();
}
TRY_WHEN(ring_of_dying, has_code_of("earth"))
PORT(earth, 80131ef0) void ring_of_dying(void) {
    self->a0 = self->me->x;
    ring_grows(0, 15, 10, -24);
    self->a6 = 255;
    self->a2 = 0;
    self->a4 = 0;
    self->a5 = 0;
    self->a1 = self->me->y - 0x8000;
    in_frame<s32, 24, 16> frame;
    spread_upright_ring();
}

// ---- the spirit ------------------------------------------------------------------------------------------------------------------
static void bob(void) {
    enum { FASTEST = 0xc800 };
    self->me->fall += self->me->gravity;
    if (absolute(self->me->fall) == FASTEST) self->me->gravity = -self->me->gravity;
}
static void show_new_bite(bool it_bites) {
    self->a0 = it_bites;
    if (self->a6) at_address<proc>(self->a6)->a7 = 0;
    self->a7 = self.at;
    spawn(ANYBODY, show_bite);
    self->a6 = self->next.at;
}
static bool on_its_floor(void) { return (u32)((self->a2 << 8) - bottom_edge(hero_obj) + 0x11170) <= 0x13880; }
TRY_WHEN(guard_itself, some_spirit() && (self->a6 = 0, self->a2 = (hero_obj->y >> 8) + any(200), true))
PORT(earth, 80131a04) void guard_itself(void) {                 // whoever comes too near is bitten
    enum { SEES = 0xea5f, LEAPING = 0x2800, WALKING = 0x3200, SLIDING = 0x2800, SMALL = 0xa00, SLIDES = 0x210 };
    if (self->health != ALIVE) { show_new_bite(false); self->health = ALIVE; }
    s32 away = hero_obj->x - self->me->x;
    if (absolute(away) > SEES || !on_its_floor()) return;
    const s32 &x = self->me->x;
    s32 does = hero->action, room;
    bool by_middle = false;                                     // measured from his middle, not from his edge
    if (hero->in_air) {
        if (self->me->y + 0x1400 >= bottom_edge(hero_obj)) return;
        room = LEAPING;
    } else {
        auto sign = [](s32 v) { return v > 0 ? 1 : v < 0 ? -1 : 0; };
        by_middle = does == 0x60b || does == doing::LOW_KICK || does == doing::SWEEP || (does == SLIDES && sign(hero_obj->speed) != sign(away));
        room = !by_middle ? WALKING : does == SLIDES ? SLIDING : SMALL;
    }
    s32 left = by_middle ? hero_obj->x : left_edge(hero_obj), right = by_middle ? hero_obj->x : right_edge(hero_obj);
    if ((away < 0 && x - room < right) || (away > 0 && left < x + room)) show_new_bite(true);
}
NOT_TRIED(earth, 80131f78, it is the end of a spirit)
PORT(earth, 80131f78) void spirit_dies(const spirit *kind, s32 goes_on, s16 colours, s16 other_colours) {
    self->action = DEAD;
    spawn(ANYBODY, brighten);
    spawn(ANYBODY, sound_of_dying);
    for (s16 n = 3; n > 0; n--) {                               // it goes and comes, faster and faster
        if (!(s16)goes_on) self->script.at = spirits_file + kind->is_gone;
        goes_on = 0;
        play_on(n);
        if (n == 1) {
            stop_channel(DYING_SOUND);
            sound(0xcc);
            spawn(ANYBODY, ring_of_dying);
            death_dust.ground = self->a2;
            death_dust.x = self->me->x >> 8;
            death_dust.z = 0;
            death_dust.y = (self->me->y >> 8) - 128;
            raise_dust(&death_dust, 30, 0x55);
            self->next->sleep = 12;
        }
        self->script.at = spirits_file + kind->rises;
        play_on(n);
    }
    take_out(self->me, &scene);
    free_slot(self->me->slot);
    drop_palette(colours);
    drop_palette(other_colours);
    spirits--;
    give_points(self, 25);
    if (!spirits) {
        while (shield_dust.chance || death_dust.chance) sleep(2);
        death_dust.time = 0;
        shield_dust.time = 0;
    }
    leave();
}
static bool hero_is_about(void) { return absolute(hero_obj->x - self->me->x) <= 0x351ff && absolute(hero_obj->y - self->me->y) <= 0xf9ff; }
static void hover(s32 ticks) { for (s32 n = 0; n < ticks; n++) { guard_itself(); bob(); animate(); sleep(2); } }
struct hum_ { bool is_on; on_stack<request> how; };
static void keep_humming(hum_ &h, s32 which) {
    if (!hero_is_about()) {
        if (h.is_on) { h.is_on = false; stop_channel(which + FIRST_HUM); }
    } else if (!h.is_on) {
        h.how->which = 0;
        play_kept_sound(0xb4 + which, which + FIRST_HUM, my_side(), h.how);
        h.is_on = true;
    } else {
        h.how->side = my_side();
        change_tune(which + FIRST_HUM, (request *)h.how);
    }
}
NOT_TRIED(earth, 80132244, it is all of its life)
PORT(earth, 80132244) void live_as_spirit(void) {               // a0 which of two, a1 about where, a2 the ground, a3 how far it goes
    static const struct { s32 hovering, moving, gone, strikes_at, colours, other_colours, scripts, w, h; } kinds[2] = {
        {15, 8, 7, 12, 0x1d8, 0x25c, 0, 97, 89}, {16, 7, 6, 13, 0x2e0, 0x364, 0x14, 117, 86}};
    enum { FAST = 100000, TURNS_LEFT = 9, LAST_STAGE = 7 };
    s32 which = self->a0, home = self->a1, range = self->a3;
    const auto &k = kinds[which != 0];
    s16 colours = share_palette(spirits_file + k.colours + 4, 256, 0);
    if (colours < 0) leave();
    s16 other_colours = share_palette(spirits_file + k.other_colours + 4, 256, 0);
    if (other_colours < 0) { drop_palette(colours); leave(); }
    s32 slot = reserve_slot(k.w, k.h);
    if (slot < 0) { drop_palette(colours); drop_palette(other_colours); leave(); }
    const spirit *kind = at_address<spirit>(spirits_file + k.scripts);
    if (!new_object((s32 *)kind, 0, at_address<s32>(spirits_file), 1)) { drop_palette(colours); drop_palette(other_colours); free_slot(slot); leave(); }
    self->me->slot = slot;
    self->me->x = home;
    self->me->y = self->a2 << 8;
    self->me->depth = fighters_depth;
    self->me->height = FEET;
    self->me->flags = 0x40;
    self->me->look = SHOWN;
    spirits++;
    self->me->palette = colours - 128;
    self->script.at = spirits_file + kind->hovers;
    insert(self->me, &scene);
    set_rate(2);
    self->me->chr = SPIRIT;
    self->action = HOVERS;
    self->health = ALIVE;
    self->me->y = self->a2 << 8;
    self->me->fall = 0;
    self->me->gravity = 0x1400;
    self->a6 = 0;
    s32 chases = 0, away = 0;                                   // how fast. 1: it has seen him, and waits
    hum_ hum = {};
    for (;; hum.is_on = false) {
        do for (;;) {
            self->script.at = spirits_file + kind->hovers;
            for (s32 n = 0; n < 2 * k.hovering; n++) {
                keep_humming(hum, which);
                away = self->me->x - hero_obj->x;
                bool same_floor = on_its_floor();
                if (chases) {
                    chases = away > 0 ? -FAST : FAST;
                    if (range < absolute(home - (self->me->x + ((chases >> 7) + (chases >> 8)))) || !same_floor) chases = 1;
                    self->me->speed = chases ^ 1;
                } else if ((absolute(home - hero_obj->x) < range && same_floor) || self->a6) chases = 1;
                bool faces = (n == 2 * k.strikes_at - 1 && away > 0 && away < 0xfa00) || (n == TURNS_LEFT && away < 0 && away > -0xfa00);
                if (chance((difficulty + 2) * 125) == YES && faces && same_floor) {
                    self->me->speed = 0;
                    S32(0x800d7ff8) = hero_obj->x;
                    show_new_bite(false);
                    spawn(ANYBODY, swipe_at_hero);
                    for (s32 i = 0; i < 18; i++) {
                        guard_itself();
                        bob();
                        if (!i) animate();
                        sleep(2);
                    }
                } else { guard_itself(); bob(); animate(); sleep(2); }
            }
            if (range < absolute(away) && stage < LAST_STAGE) continue;
            if (chases) break;
        } while (chance(500) == YES);
        self->me->speed = 0;
        self->script.at = spirits_file + kind->sinks;
        hover(2 * k.moving);
        self->me->palette = other_colours - 128;
        self->me->look |= SEE_THROUGH;
        self->me->fall = 0;
        self->me->gravity = 0;
        stop_channel(which + FIRST_HUM);
        if (hero_is_about()) play_sound(0xb3, which + FIRST_HUM, my_side());
        self->script.at = spirits_file + kind->is_gone;
        for (s32 n = 0; n < 2 * k.gone; n++) {
            if (self->health != ALIVE) spirit_dies(kind, 1, colours, other_colours);
            animate();
            sleep(2);
        }
        if (self->health != ALIVE) spirit_dies(kind, 1, colours, other_colours);
        self->me->look |= HIDDEN;
        self->action = DEAD;
        sleep(120);
        self->me->look &= ~HIDDEN;
        self->action = HOVERS;
        self->me->x = home + give_or_take(range);
        self->me->y = self->a2 << 8;
        if (hero_is_about()) play_sound(0xb3, which + FIRST_HUM, my_side());
        self->script.at = spirits_file + kind->rises;
        for (s32 n = 0; n < 2 * k.gone; n++) { animate(); sleep(2); }
        if (self->health != ALIVE) spirit_dies(kind, 0, colours, other_colours);
        self->me->palette = colours - 128;
        self->me->look &= ~SEE_THROUGH;
        self->me->fall = 0;
        self->me->gravity = 0x1400;
        self->script.at = spirits_file + kind->is_back;
        hover(2 * k.moving);
    }
}
