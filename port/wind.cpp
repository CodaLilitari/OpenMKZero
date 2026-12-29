// The Wind level: a storm that comes and goes and turns everything there, bridges that fall, a path that crumbles behind
// the hero, a whirlwind that lifts him, three gates, and a fan that is no good to stand at. Its god is in wind_god.cpp.
#include "wind.h"

TRY_AS(1, 1)

enum : u32 { FINDS = 0x8013bf9c, COLOURS_OF_DUST = 0x800bd998, LAST_FILE = 0x800d7fa4 };
enum { FALLS = 0x50a, STANDS = 0x303 };                         // proc::action
enum { AT_GATE = 27, WIND_OF_FAN = 29, FAN = 30, LIFT_OF_WHIRLWIND = 37, WHIRLWIND_BEGINS = 42, PATH_CRUMBLES = 11 };        // places
GLOBAL(u8, has_wind_icon, 0x8013bf48);                          // of the three things that open the last gate the one that starts the fan
GLOBAL(s32, near_flags, 0x8013bf4c);                            // what he hears, by the places he is in
GLOBAL(s32, near_mills, 0x8013bf50);
GLOBAL(s32, on_summit, 0x8013c560);
GLOBAL(s32, anybody_at_gate, 0x8013c6b8);
GLOBAL(s16, gate_is_open, 0x8013c6bc);
GLOBAL(u8, gate_is_free, 0x8013c5b4);                           // nobody has stood there since he had the icon
GLOBAL(s16, dust_is_led, 0x8013c6c4);                           // by a place
GLOBAL(s32, seen_at_top, 0x800d7d90);
GLOBAL(request, howling, 0x8013c5a0);                           // on channel 12
GLOBAL(request, hissing, 0x8013c708);                           // 13
GLOBAL(request, flapping, 0x8013c588);                          // 14
enum { HOWLS = 12, HISSES, FLAPS, TURNS };                      // channels
TABLE(s32, windy_places, 0x8013c578, 4);                        // near him: their numbers, and -1
GLOBAL(s32, wind_strength, 0x800d7690);                         // to the right, or to the left
GLOBAL(s32, wind_time, 0x800d7d8c);
GLOBAL(s32, wind_carries, 0x800d7694);                          // whoever is in the air

struct follower { s16 piece, like; };                           // a list of them ends with -1
template <typename F> static void each_piece(u32 list, F what) { for (const follower *f = table<follower>(list); f->piece != -1; f++) what(*f); }
template <typename F> static void each_number(u32 list, F what) { for (const s16 *n = table<s16>(list); *n != -1; n++) what(*n); }
static void remember_place(mesh &m) { memcpy(m.f0c, m.place.t, sizeof m.f0c); }
static void at_first_picture(u32 list) { each_piece(list, [](const follower &f) { meshes[f.piece].f44 = 1; remember_place(meshes[f.piece]); }); }
static void move_all(u32 list) { each_piece(list, [](const follower &f) { move_piece_like(f.piece, f.like); }); }
static void sink(u32 list, s32 by) { each_piece(list, [=](const follower &f) { meshes[f.piece].place.t[1] += by; }); }

// ---- bridges --------------------------------------------------------------------------------------------------------------------------
enum { FIRST_ONE, SECOND_ONE, LONG_BRIDGE, FIRST_OF_ROW, BRIDGES = 10 };
static const s16 bridge_floors[BRIDGES] = {5, 4, 14, 42, 43, 44, 45, 46, 47, 48};
static u32 bridge_pieces(s32 n) { return 0x8013bdcc + n * 20; }
static void tremble(u32 pieces) {
    each_piece(pieces, [](const follower &f) {
        mesh &m = meshes[f.piece];
        for (s32 i = 0; i < 3; i++) m.place.t[i] = ((s32 *)m.f0c)[i] + give_or_take(2);
    });
    sleep(4);
}
NOT_TRIED(wind, 80134454, it needs the place that asks for it. port.py compare goes through it)
PORT(wind, 80134454) void drop_bridge(void) {                   // a process: a8 which, a9 the place that asked for it
    enum { TREMBLES = 30, TURNS_OVER = 43, FALLS_FOR = 45, NEAR = 32 };
    const u32 which = self->a8;
    spot *asked = at_address<spot>(self->a9);
    if (which >= BRIDGES) leave();
    const u32 pieces = bridge_pieces(which);
    platform &f = floors[bridge_floors[which]];
    each_piece(pieces, [](const follower &f) { remember_place(meshes[f.piece]); });
    play_sound(0x69, 0, MIDDLE);
    each_piece(pieces, [](const follower &f) { meshes[f.piece].f44 = 1; });
    play_sound(0x6a, 0, MIDDLE);
    if (which == LONG_BRIDGE || which == FIRST_OF_ROW) {        // till he is over it. If he turns back it waits for him
        for (s32 n = 0; n < TREMBLES || hero_obj->x >> 8 < f.x + f.points[1].x + NEAR; n++) {
            if (hero_obj->x >> 8 < f.x + f.points[0].x - NEAR) { asked->there = 1; leave(); }
            tremble(pieces);
        }
        if (which == LONG_BRIDGE) paths[1].there = 0;
    } else for (s32 n = 0; n < TREMBLES; n++) tremble(pieces);
    play_sound(0x6b, 0, MIDDLE);
    for (s32 n = 0; n < TURNS_OVER; n++) {
        if (which == FIRST_ONE) each_piece(pieces, [](const follower &f) { move_piece(f.piece); }); else move_all(pieces);
        f.y += n * 42;
        sleep(2);
    }
    play_sound(0x6b, 0, MIDDLE);
    for (s32 n = 0; n < FALLS_FOR; n++) { sink(pieces, 16 + n * 4); sleep(2); }
    leave();
}

// ---- how the level begins ------------------------------------------------------------------------------------------------------------
PORT(wind, 8013722c) void forget_finds_in_wind(void) {
    for (s32 n = 8; n >= 0; n--) table<find>(FINDS)[n].taken = 0;
    S32(0x8013c568) = 0;
}
NOT_TRIED(wind, 80137258, it needs a level that begins. port.py compare goes through it)
PORT(wind, 80137258) void go_on_in_wind(void) {                 // from the stage he was in
    enum { FAR_BELOW = 32000 };
    if (stage >= 8) {
        for (s32 n = FIRST_OF_ROW; n < BRIDGES; n++) { sink(bridge_pieces(n), FAR_BELOW); floors[bridge_floors[n]].y += FAR_BELOW; }
        return;
    }
    if (opened & 1) { places[WHIRLWIND_BEGINS].there = 0; spawn(ANYBODY, raise_whirlwind); }
    if (stage >= 5) {
        self->a8 = guest_of(&places[PATH_CRUMBLES]);
        spawn(ANYBODY, crumble);
        places[PATH_CRUMBLES].there = 0;
    }
}
static void set_lens(s32 lens, s32 distance) {
    S32(0x800d7aa0) = S32(0x800d7aac) = lens;
    S32(0x800d7ab0) = S32(0x800d7abc) = distance;
    S32(0x800d7aa4) = S32(0x800d7aa8) = S32(0x800d7ab4) = S32(0x800d7ab8) = 0;
}
void start_dust(void) {
    s16 palette = share_palette(COLOURS_OF_DUST, 256, 0);
    for (cloud &c : dust) c.palette = palette;
    for (s32 n = 1; n <= 7; n++) { self->a0 = guest_of(&dust[n % 7]); spawn(DUST_MAKER, run_cloud); }
    dust[OF_GATE].chance = 0;
}
NOT_NEEDED(wind, 801313d8, a part of begin_in_wind)
NOT_NEEDED(wind, 801316a4, a part of begin_in_wind)
NOT_NEEDED(wind, 801316e8, a part of begin_in_wind)
NOT_NEEDED(wind, 8013193c, a part of begin_in_wind)
NOT_TRIED(wind, 80131190, it needs a level that begins. port.py compare goes through it)
PORT(wind, 80131190) void begin_in_wind(void) {
    enum { NOWHERE = (s32)0x80010000, LENS = 200, DISTANCE = 512, AT_FIRST = 400, AT_BRIDGE = 650, ICON = 15, ICON_NUMBER = 5 };
    most_view_y = 0x7f000000;
    most_view_x = 0x7fff0000;
    set_lens(LENS, DISTANCE);
    wind_blows = hangs = at_post = 0;
    gate_is_free = 0;
    least_view_y = least_view_x = NOWHERE;
    S32(0x800d7abc) = AT_FIRST;
    S32(0x800d7aac) = S32(0x800d7680);
    if (loaded) go_on_in_wind(); else { forget_finds_in_wind(); stage = 1; }
    loaded++;
    if (has_wind_icon && stage < 6) { has_wind_icon = 0; drop_thing(ICON); table<find>(FINDS)[ICON_NUMBER].taken = 0; }
    load_file_for(OWN, 0x71);
    everything_there();
    if (stage >= 3 && stage <= 8) {                             // the long bridge has fallen
        sink(bridge_pieces(LONG_BRIDGE), 20000);
        S32(0x800d7abc) = AT_BRIDGE;
        floors[bridge_floors[LONG_BRIDGE]].y -= 0x9858;
        places[22].there = 0;
        paths[1].there = 0;
    }
    if (stage < 9) {
        if (rope_count > 0) {
            u32 file = U32(WEAPONS), palette = file + U32(file + U32(file + 0xf74) + 12);
            put_palette(palette + 4, *at_address<s32>(palette), 0x8f);
        }
        hang_ropes();
        spawn(0x16, turn_in_wind);
        spawn(DUST_LEADER, lead_dust);
        spawn(ANYBODY, watch_later_gates);
        self->a0 = difficulty > 0 ? 6 : 9;
        self->a1 = FINDS;
        spawn(ANYBODY, show_finds);
        spawn(ANYBODY, watch_first_gate);
        spawn(ANYBODY, work_first_gate);
        spawn(ANYBODY, turn_fan);
        spawn(ANYBODY, blow_from_fan);
        start_dust();
        load_file_for(LAST_FILE, 0x94);
        if (stage >= 2) begin_song(0x214);
    } else spawn(ANYBODY, begin_on_summit);
    spawn(ANYBODY, watch_wind);
    spawn(ANYBODY, keep_storm);
    spawn(ANYBODY, turn_sky);
    spawn(ZOOM, zoom);
    spawn(ANYBODY, watch_his_fall);
    if (stage == 9) {
        glow_of_wind = 4;
        for (const s16 *n = table<s16>(PILLAR); *n >= 0; n++) meshes[*n].band |= 0x100;
    }
    S16(0x800d7830) = 2;
}
TRY_WHEN(find_in_wind, has_code_of("wind"))
LIMITS(wind, 801374e8, 0: 0..1, 1: 0..3)
PORT(wind, 801374e8) void find_in_wind(s32 not_new, s32 which) {
    enum { WHIRLWIND_KEY = 14, WIND_ICON, THIRD_KEY };
    if ((u32)which < 2) { spawn(ANYBODY, show_checkpoint); stage++; }
    if (which == 0) take_thing(WHIRLWIND_KEY);
    if (which == 1) take_thing(THIRD_KEY);
    if (which == 2) { has_wind_icon = 1; take_thing(WIND_ICON); }
    find_icon(not_new, which);
}
TRY_WHEN(find_other_in_wind, has_code_of("wind"))
LIMITS(wind, 801375a8, 0: 0..1, 1: 0..3)
PORT(wind, 801375a8) void find_other_in_wind(s32, s32 which) { play_sound(0x3b, 0, MIDDLE); take_thing(which + 39); }

// ---- gates ---------------------------------------------------------------------------------------------------------------------------------
enum : u32 { FIRST_GATE = 0x8013bf40, SECOND_GATE = 0x8013bf30, THIRD_GATE = 0x8013bf38 };                    // lists of pieces
enum { GATE = 656, FIRST_WALL = 15, SECOND_WALL = 19, THIRD_WALL = 20, ASIDE_TILL = 21, ASIDE = 10, UP = 287 };
static void open_gate(u32 pieces, s32 its_wall) {               // half of its way it goes aside
    play_sound(0x7a, 0, MIDDLE);
    for (s32 n = 1; n < last_place(GATE); n++) {
        wall &w = walls[its_wall];
        if (n < ASIDE_TILL) w.x += ASIDE;
        if (n == ASIDE_TILL) { w.x -= ASIDE * 20; w.y -= UP; }
        move_all(pieces);
        sleep(4);
    }
}
static void shut_gate(u32 pieces, s32 its_wall) {
    play_sound(0x7a, 0, MIDDLE);
    for (s32 n = last_place(GATE); n >= 2; n--) {
        wall &w = walls[its_wall];
        if (n <= ASIDE_TILL) w.x -= ASIDE;
        if (n == ASIDE_TILL + 1) { w.x += ASIDE * 20; w.y += UP; }
        each_piece(pieces, [](const follower &f) { move_piece_back_like(f.piece, f.like); });
        sleep(4);
    }
}
NOT_TRIED(wind, 801321c8, it never ends)
PORT(wind, 801321c8) void watch_first_gate(void) {              // it is open while somebody stands there: an enemy who is frozen does
    sleep(16);
    for (;; sleep(2)) {
        const spot &s = places[AT_GATE];
        anybody_at_gate = 0;
        if (is_within(hero_obj, &s)) anybody_at_gate = 1;
        else for (u16 pid = 2; pid < 5; pid++) {
            proc *p = find_process(pid, 0xffff);
            if (!p || !p->me || !is_within(p->me, &s)) continue;
            anybody_at_gate = !(gate_is_free && p->action != FROZEN);
            break;
        }
        if (has_wind_icon && !anybody_at_gate) gate_is_free = 1;
    }
}
static bool gate_opens(void) { return anybody_at_gate || (has_wind_icon && !gate_is_free); }
NOT_TRIED(wind, 80132308, it never ends)
PORT(wind, 80132308) void work_first_gate(void) {
    enum { STAYS_OPEN = 5, FOR_EVER = 0xffff };
    gate_is_open = 0;
    at_first_picture(FIRST_GATE);
    for (bool open = false;; sleep(2)) {
        if (gate_opens() && !open) {
            gate_is_open = 1;
            open = true;
            open_gate(FIRST_GATE, FIRST_WALL);
            for (s32 n = STAYS_OPEN; n > 0; n--) { if (gate_opens()) n = STAYS_OPEN; sleep(2); }
        }
        if (anybody_at_gate || has_wind_icon || !open) continue;
        gate_is_open = 0;
        open = false;
        shut_gate(FIRST_GATE, FIRST_WALL);
        if (has_wind_icon && gate_is_free) sleep((s16)FOR_EVER);
    }
}
NOT_TRIED(wind, 80136c6c, it never ends)
PORT(wind, 80136c6c) void watch_later_gates(void) {             // for the second and the third key
    each_number(WHIRLWIND, [](s32 n) { meshes[n].band |= 0x100; });
    places[LIFT_OF_WHIRLWIND].there = 0;
    glow_of_wind = 0;
    at_first_picture(SECOND_GATE);
    at_first_picture(THIRD_GATE);
    for (bool second = false, third = false;;) {
        sleep(6);
        if (second && third) leave();
        if (opened & 2 && !second) { second = true; open_gate(SECOND_GATE, SECOND_WALL); }
        if (opened & 4 && !third) { third = true; open_gate(THIRD_GATE, THIRD_WALL); }
    }
}
NOT_TRIED(wind, 8013711c, it never ends)
PORT(wind, 8013711c) void raise_whirlwind(void) {
    enum { STRONG_ENOUGH = 40, FULL = 128, HEARD = 1500 };
    for (s32 n = 0; n < FULL; n++) {
        glow_of_wind = n;
        if (n == STRONG_ENOUGH) places[LIFT_OF_WHIRLWIND].there = 1;
        if (!(n & 15)) play_sound(dice(2) + 0x6f, 0, MIDDLE);
        sleep(4);
    }
    for (;; sleep(30)) {
        const spot &s = places[LIFT_OF_WHIRLWIND];
        if (absolute((hero_obj->x >> 8) - s.x) >= HEARD) continue;
        s32 n = dice(2) + 0x6f;
        play_sound(n, 0, side_of_place(s.x));
    }
}

// ---- the fan -----------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(wind, 80132720, it never ends)
PORT(wind, 80132720) void turn_fan(void) {                      // from when he has the icon
    enum : u32 { BLADES = 0x8013bf1c };
    enum { SOUND = 0x79, LOUD = 127, ABOVE = 100, SOON = 30 };
    on_stack<request> how;
    bool goes = false, is_heard = false;
    auto begin = [&] { if (!is_heard) play_kept_sound(SOUND, TURNS, 0, how); is_heard = true; };
    for (s32 wait = SOON;;) {
        if (goes) {
            const spot &fan = places[FAN];
            s32 loud = LOUD - (absolute((hero_obj->x >> 8) - fan.x) >> 5);
            if (fan.y < (hero_obj->y >> 8) - ABOVE) loud = 0;
            if (loud > 0) {
                begin();
                how->loud = loud;
                change_tune(TURNS, (request *)how);
            } else if (is_heard) { stop_sound(SOUND); is_heard = false; }
            each_number(BLADES, [](s32 n) { move_piece(n); });
        }
        sleep(2);
        if (has_wind_icon) { places[WIND_OF_FAN].there = 1; begin(); goes = true; }
        if (goes && wait > 0 && !--wait) places[FAN].there = 1;
    }
}
static void be_cut_by_fan(proc *p) {
    enum { DROPS = 32 };
    p->me->depth = fighters_depth + 1;
    self->a5 = DROPS;
    self->a4 = p->me->z;
    box_of(p->me);
    spawn(ANYBODY, shed_blood)->me = p->me;
    play_sound(0x14, 0, side_of_x(p->me->x));
    play_sound(0x23, 0, side_of_x(p->me->x));
    if (p->pid != 1) { remove_fighter(p); return; }
    send(p, AT(be_shredded));
    places[FAN].there = 0;
}
NOT_TRIED(wind, 801340e4, it never ends)
PORT(wind, 801340e4) void blow_from_fan(void) {                 // the wind draws everybody to it, more and more
    enum { MORE = 0x800, MOST = 0xa0000 };
    const u16 *fighters = table<u16>(0x8013c4cc);
    for (;; sleep(2)) {
        while (!places[WIND_OF_FAN].there || !places[FAN].there) sleep(30);
        spot &wind = places[WIND_OF_FAN];
        s32 &strength = wind.more[7];
        if ((strength += MORE) > MOST) strength = MOST;
        cloud &c = dust[OF_GATE];
        for (s32 n = 0; n < 3; n++) {
            proc *p = find_process(fighters[n], 0xffff);
            if (!p || !is_within(p->me, &wind)) continue;
            c.chance = OFTEN;
            c.z = 0;
            c.y = wind.y - 200;
            s32 way = wind.x + (wind.w >> 1) - (p->me->x >> 8), by = way ? ((wind.w << 8) / way) * strength >> 8 : 0;
            p->me->x += (by >> 7) + (by >> 8);
        }
        if (gate_is_open) { c.chance = OFTEN; c.x = -view->t[0] - 320; } else c.chance = 0;
        for (s32 n = 0; n < 3; n++) if (proc *p = find_process(fighters[n], 0xffff)) if (is_within(p->me, &places[FAN])) be_cut_by_fan(p);
    }
}
NOT_TRIED(wind, 80136a60, it is the end of the hero)
PORT(wind, 80136a60) void be_shredded(void) {
    self->action = DEAD;
    self->health = 0;
    self->f39c = 0xdeadbeef;
    set_may(self->me, NOTHING);
    stop(self->me);
    play_sound(0x7b, 0, MIDDLE);
    hero_obj->look = (hero_obj->look & ~HAS_SHADOW) | HIDDEN;
    fly_apart(hero_obj, hero->ground, -0x50000);
    play_sound(0x1a, 0, MIDDLE);
    sleep(120);
    lose_life();
    sleep(10000);
}

// ---- what falls ---------------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(wind, 80134cd4, it plays through once. port.py compare goes through it)
PORT(wind, 80134cd4) void break_off_ledge(void) {               // while the storm is at its worst
    enum : u32 { PIECES = 0x8013bad8 };
    enum { SHAKES = 6, WORST = 0x30000, FOR = 450, ITS_WALL = 29, TURNS_OVER = 30, FALLS_FOR = 45 };
    places[64].there = 0;
    self->me.at = 2;
    self->a8 = SHAKES;
    spawn(ANYBODY, shake);
    wind_strength = WORST;
    wind_time = FOR;
    begin_own_song(0x214);
    play_kept_sound(0x6c, HOWLS, 0, &howling);
    play_sound(0x6a, 0, MIDDLE);
    sleep(60);
    walls[ITS_WALL].y += 512;
    places[62].there = 0;
    s32 pace = eye.pace_step;
    eye.pace_step = 256;
    for (s32 n = 0; n < TURNS_OVER; n++) { each_number(PIECES, [](s32 i) { move_piece(i); }); sleep(2); }
    for (s32 n = 0; n < FALLS_FOR; n++) { each_number(PIECES, [=](s32 i) { meshes[i].place.t[1] += 16 + n * 4; }); sleep(2); }
    eye.pace_step = pace;
    leave();
}
NOT_TRIED(wind, 80134ec8, it needs the place that asks for it. port.py compare goes through it)
PORT(wind, 80134ec8) void crumble(void) {                       // a process: a8 the place, which moves with what falls just now
    enum { STONES = 73, WAYS = 3, FALLEN = 30, UP_TO = 790, STARTS_BEFORE = 172, STEP = 14, STEPS = 258, WIDE = 64, BYTES = STONES * 4 };
    const s16 *ways = table<s16>(0x8013bb00), *stones = table<s16>(0x8013bb08);        // three pieces show how a stone can fall
    on_stack<u16> hurt;
    *hurt = 32;
    s32 *at = at_address<s32>(take_memory(BYTES)), *way = at_address<s32>(take_memory(BYTES));
    s32 *off_x = at_address<s32>(take_memory(BYTES)), *off_y = at_address<s32>(take_memory(BYTES));
    spot &s = *at_address<spot>(self->a8);
    s32 *off_z = at_address<s32>(take_memory(BYTES)), end = s.x + UP_TO;
    auto places_of = [&](s32 n) { return at_address<matrix>(meshes[ways[n]].frames.at); };
    for (s32 n = 0; n < STONES; n++) remember_place(meshes[stones[n]]);
    for (s32 n = 0; n < 4; n++) play_kept_sound(0x6c, HOWLS, 0, &howling);
    play_sound(0x6a, 0, MIDDLE);
    s.x -= STARTS_BEFORE;
    for (s32 step = 0, falling = 0;;) {
        for (s32 n = 0; n < falling; n++) {
            mesh &m = meshes[stones[n]];
            s32 next = at[n] + 2;
            if (next > FALLEN) { at[n] = FALLEN; m.place.t[1] += 32; continue; }
            at[n] = next;
            m.place = places_of(way[n])[next];
            m.place.t[0] -= off_x[n];
            m.place.t[1] -= off_y[n];
            m.place.t[2] -= off_z[n];
        }
        if (stage < 5) sleep(2);                                // else all this was long ago
        at[falling] = 1;
        s32 n = dice(16) & 3;
        if (n >= WAYS) n = WAYS - 1;
        way[falling] = n;
        const s32 *first = places_of(n)[1].t, *home = meshes[stones[falling]].place.t;
        off_x[falling] = first[0] - home[0];
        off_y[falling] = first[1] - home[1];
        off_z[falling] = first[2] - home[2];
        if (++falling == 30 && stage < 5) play_sound(0x6a, 0, MIDDLE);
        if (falling > STONES) falling = STONES;
        if (++step == STEPS) { free_from(guest_of(at)); leave(); }
        paths[2].start += 960;
        s.w = s.h = WIDE;
        s.x += STEP;
        if (stage >= 5 || !is_within(hero_obj, &s) || s.x >= end) continue;
        take_health(hero, (u16 *)hurt);
        U8(0x800d7ad0) = 1;
        hero->func = AT(take_roundhouse);
        make_do(AT(take_uppercut), hero);
    }
}

// ---- the storm ---------------------------------------------------------------------------------------------------------------------------------------
enum : u32 { FLAGS = 0x8013bb9c, WHEELS = 0x8013bbe0, FERRIES = 0x8013bcc4, MILLS = 0x8013bd00 };
struct carried { s16 floor, piece; };
static void carry(const carried &c) {
    platform &f = floors[c.floor];
    const s32 *t = meshes[c.piece].place.t;
    f.x = t[0];
    f.y = t[1];
    f.z = t[2];
}
static void set_out(void) {                                     // where all of them are at first
    static const u8 ferries_at[] = {1, 1, 1, 1, 46, 1, 46, 1, 46, 1, 1, 46, 1, 46};
    enum { IN_A_MILL = 5, OTHER_HALF = 30, LAST_MILL = 9 };
    at_first_picture(FLAGS);
    at_first_picture(WHEELS);
    each_piece(FERRIES, [](const follower &f) { remember_place(meshes[f.piece]); });
    s32 n = 0;
    each_piece(FERRIES, [&](const follower &f) { meshes[f.piece].f44 = ferries_at[n++]; });
    n = 0;
    each_piece(MILLS, [&](const follower &f) {
        mesh &m = meshes[f.piece];
        remember_place(m);
        ((s32 *)m.f0c)[2] = meshes[f.like].place.t[2];
        s32 mill = n++ / IN_A_MILL;
        m.f44 = mill & 1 && mill != LAST_MILL ? OTHER_HALF : 1;
    });
}
static void bring_wind(void) {                                  // now and then, from either side
    enum { SELDOM = 326, LASTS = 330, HEARD = 33 };
    if (wind_time-- >= 0 || dice(1024) < SELDOM) return;
    bool to_right = dice(10) >= 6;
    s32 n = dice(48) << 12;
    wind_strength = to_right ? n : -n;
    wind_time = LASTS;
    if (absolute(wind_strength) >= HEARD) play_kept_sound(0x6c, HOWLS, 0, &howling);
}
static void blow_flags(void) {                                  // they go out with the wind, and make a sound at some pictures
    enum { BREEZE = 0x600, OUT = 20 };
    struct flap { s8 at; u8 sound; };
    static const flap out[] = {{4, 0x59}, {12, 0x5d}}, back[] = {{19, 0x5c}, {11, 0x5b}, {5, 0x5c}, {2, 0x54}};
    const follower *f = table<follower>(FLAGS);
    auto flaps = [&](const flap &x) { if (meshes[f[-1].piece].f44 == x.at) play_kept_sound(x.sound, FLAPS, 0, &flapping); };          // the last that moved
    if (wind_strength > BREEZE) {
        for (; f->piece != -1 && meshes[f->piece].f44 < OUT; f++) move_piece_like(f->piece, f->like);
        for (const flap &x : out) flaps(x);
    } else if (wind_strength < -BREEZE) {
        for (; f->piece != -1 && meshes[f->piece].f44 > 1; f++) move_piece_back_like(f->piece, f->like);
        for (const flap &x : back) flaps(x);
    }
}
NOT_TRIED(wind, 8013549c, it never ends)
PORT(wind, 8013549c) void turn_in_wind(void) {
    enum { STRONG = 0x4000, WEAKER = 0x400, CALM = 60, HOWLS_EVERY = 67, FLAG_SOUND = 0x57, CREAKS = 0x55 };
    static const carried on_wheels[] = {{37, 613}, {38, 614}, {39, 615}, {62, 860}, {63, 873}, {64, 886}, {65, 899}};
    s32 quiet = 0, creaks = 0, turns = 0;
    bool flags_heard = false;
    set_out();
    for (;; sleep(2)) {
        if (!wind_strength) {
            if (flags_heard && !near_flags) { stop_sound(FLAG_SOUND); flags_heard = false; }
            bring_wind();
        }
        blow_flags();
        wind_carries = absolute(wind_strength) > STRONG && wind_time > 0;
        if (wind_carries && quiet-- < 0 && wind_time > CALM) { play_kept_sound(dice(3) + 0x4e, HOWLS, 0, &howling); quiet = HOWLS_EVERY; }
        if (wind_time-- < 0 && wind_strength) {
            if (wind_strength > WEAKER) wind_strength -= WEAKER;
            else if (wind_strength < -WEAKER) wind_strength += WEAKER;
            else { wind_strength = 0; wind_time = CALM; }
        }
        s32 n = 0;
        each_piece(MILLS, [&](const follower &f) {
            if (f.piece == f.like) move_piece(f.like); else move_piece_like(f.piece, f.like);
            const mesh &m = meshes[f.piece];
            if (m.f44 == 5 && n % 5 == 0 && near_mills) play_sound(0x73, 0, side_of_place(m.place.t[0]));
            n++;
        });
        if (!flags_heard && near_flags) { play_sound(FLAG_SOUND, 0, MIDDLE); flags_heard = true; }
        if (++creaks >= 9 && near_flags) { play_sound(CREAKS, 0, MIDDLE); creaks = 0; }
        move_all(WHEELS);
        if (turns++ & 1) move_all(FERRIES);
        for (const carried &c : on_wheels) carry(c);
    }
}
NOT_TRIED(wind, 801364c0, it never ends)
PORT(wind, 801364c0) void lead_dust(void) {                     // to the two nearest places where the storm shows it
    enum { SHOWS_DUST = 0x400, NEAR = 2000, NOT_YET = 150 };
    S32(0x8013c56c) = new_palette(COLOURS_OF_DUST, 256);
    if (S32(0x8013c56c) < 0) leave();
    memset(table<s32>(0x8013c6c8), 0, 16 * 4);
    for (s32 turn = 0, count = 0;;) {
        if (dust_is_led) { sleep(60); continue; }
        if (!(turn++ & 3)) {
            count = 0;
            for (s32 n = 0; n < place_count && count < 4; n++)
                if (places[n].kind & SHOWS_DUST && absolute(places[n].x - (hero_obj->x >> 8)) < NEAR) windy_places[count++] = n;
            if (count < 4) windy_places[count] = -1;
        }
        if (wind_carries && wind_time > NOT_YET) {
            for (s32 n = 0; n < 2 && n < count; n++) { const spot &s = places[windy_places[n]]; dust_at(n, s.x, s.y, s.z); }
        } else no_dust();
        sleep(4);
    }
}

// ---- what happens where ----------------------------------------------------------------------------------------------------------------------------------
static void straighten_view(void) {
    const svec none = {};
    RotMatrix(&none, view);
    SetRotMatrix(view);
}
static void put_hero(const spot &s, bool y_too = true) {
    hero_obj->was_x = hero_obj->x = s.x << 8;
    if (y_too) hero_obj->was_y = hero_obj->y = s.y << 8;
    hero_obj->was_z = hero_obj->z = s.z << 8;
}
static void change_view(s32 lens, s32 distance, s32 song) {
    straighten_view();
    S32(0x800d76ac) = 2;
    eye_distance = distance;
    S32(0x800d7680) = S32(0x800d7aac) = lens;
    no_music();
    begin_own_song(song);
}
static bool is_in_wind(void) { return hero_obj->gravity && !(*hero->buttons & 0x4000); }          // with down he gets out
static void move_whirlwind(spot &s) {
    enum { STEP = 12, LOWEST = 1, HIGHEST, WAY, ITS_FOOT };
    s32 &way = s.more[WAY];
    if (way) {
        bool up = way > 0;
        if (up ? s.y >= s.more[HIGHEST] : s.y <= s.more[LOWEST]) {
            s32 by = up ? -STEP : STEP;
            s.y += by;
            for (const s16 *n = table<s16>(WHIRLWIND); *n > 0; n++) meshes[*n].place.t[1] += by;
        } else way = 0;
    }
    places[s.more[ITS_FOOT]].y = s.y;
}
static void next_part(s32 to, bool has_what_it_takes) { if (stage < to && has_what_it_takes) { stage = to; spawn(ANYBODY, show_checkpoint); } }
static void draw_into_pillar(const spot &s, s32 way) {          // the nearer the faster
    enum { FAST = 0x180000, TOO_FAST = 0x100000 };
    s32 near_ = 1024 - (absolute(s.x + way * (s.w >> 1) - (hero_obj->x >> 8)) >> 1);
    if (near_ < 0) near_ = 0;
    s32 by = (near_ * 11 << 9 >> 10) << 8;
    if (by > TOO_FAST) hero_obj->speed = hero_obj->f58 = way * FAST;
    else hero_obj->x += way * ((by >> 8) + (by >> 7));
}
static void hear_by_distance(request &r, s32 channel, s32 loud) { r.loud = loud; change_tune(channel, &r); }
enum what {
    SKY_ENDS = 0, TO_SUMMIT = 2, INTO_CAVE, BRIDGE_FALLS, PATH_FALLS, UPDRAFT_IN_STORM, WHIRLWIND_MOVES, TOP_OF_VIEW = 10, WHIRLWIND_DOWN, WHIRLWIND_UP,
    UPDRAFT, LEDGE_FALLS, FLAGS_HEARD, MILLS_HEARD, FIRST_LOCK = 19, OUT_OF_CAVE, INTO_HOUSE, HOWLING_NEAR, FLAPPING_NEAR, CHECKPOINT, DUST_HERE, UPDRAFT_ALWAYS,
    SECOND_LOCK, THIRD_LOCK, LAST_CHECKPOINT, RIGHT_OF_POST = 64, LEFT_OF_POST, IN_PILLAR, PULLED_RIGHT, PULLED_LEFT
};
NOT_TRIED(wind, 80132eb4, a place can end the stage)
TRY_WITH(what_happens_in_wind, 0, guest_of(&places[any(place_count)]))
PORT(wind, 80132eb4) void what_happens_in_wind(spot *here) {
    enum { BESIDE_POST = 196 };
    spot &s = *here;
    const s32 n = number_of(s), one = s.more[0];
    switch (n) {
    case SKY_ENDS: S32(0x800d7a9c) = 1; break;
    case TO_SUMMIT:
        hero_obj->look |= HIDDEN;
        eye.f34 = 1;
        stage = 9;
        keeps_health = 1;
        S16(0x800d81d0) = hero->health;
        next_stage();
        break;
    case INTO_CAVE:
        change_view(400, 800, 0x215);
        hero_obj->was_along = hero_obj->along = 0x22000;
        put_hero(places[one]);
        break;
    case OUT_OF_CAVE: change_view(200, 512, 0x214); put_hero(places[one]); break;
    case INTO_HOUSE:
        straighten_view();
        put_hero(places[one], false);
        eye.x = hero_obj->x;
        S32(0x800d7abc) = eye_distance = s.more[1];
        walls[57].f14 = 1;
        break;
    case BRIDGE_FALLS: self->a8 = one; self->a9 = guest_of(&s); spawn(ANYBODY, drop_bridge); s.there = 0; break;
    case PATH_FALLS: self->a8 = guest_of(&s); spawn(ANYBODY, crumble); s.there = 0; break;
    case LEDGE_FALLS: s.there = 0; spawn(ANYBODY, break_off_ledge); break;
    case UPDRAFT_IN_STORM:
    case UPDRAFT_ALWAYS:
        if (hero->action == FALLS) break;
        hero->f3d4 = 1;
        if (is_in_wind() && (n == UPDRAFT_ALWAYS || (!hero_obj->path && wind_carries))) hero_obj->fall = one;
        break;
    case UPDRAFT:
        hero->f3d4 = 1;
        if (hero->action != DEAD && hero->action != FALLS) hero_obj->fall = is_in_wind() && !hero_obj->path ? one : 0x30000;
        break;
    case WHIRLWIND_MOVES: move_whirlwind(s); break;
    case WHIRLWIND_DOWN: places[one].more[3] = -1; break;
    case WHIRLWIND_UP: places[one].more[3] = 1; break;
    case TOP_OF_VIEW: seen_at_top = guest_of(&s); break;
    case FLAGS_HEARD: near_flags = 1; break;
    case MILLS_HEARD: near_mills = 1; break;
    case FIRST_LOCK: at_lock |= 1; if (opened & 1) { spawn(ANYBODY, raise_whirlwind); s.there = 0; } break;
    case SECOND_LOCK: at_lock |= 2; break;
    case THIRD_LOCK: at_lock |= 4; break;
    case HOWLING_NEAR: {
        s32 part = (absolute(s.x + (s.w >> 1) - (hero_obj->x >> 8)) << 8) / s.w;
        hear_by_distance(howling, HOWLS, part * 45 >> 7);
        hear_by_distance(hissing, HISSES, part * 15 >> 5);
        break;
    }
    case FLAPPING_NEAR: hear_by_distance(flapping, FLAPS, ((s.w - absolute(s.x - (hero_obj->x >> 8))) << 8) / s.w * 45 >> 7); break;
    case CHECKPOINT:
        if (one == 2) next_part(2, true);
        if (one == 4) next_part(4, opened & 1);
        if (one == 6) next_part(6, has_wind_icon);
        if (one == 7) next_part(7, (opened & 7) == 7);
        break;
    case LAST_CHECKPOINT: if (stage < 8) dust[OF_GATE].chance = 0; next_part(8, true); break;
    case DUST_HERE: dust_at(0, s.x, s.y, s.z); dust_is_led = 1; break;
    case RIGHT_OF_POST:
    case LEFT_OF_POST:
        if (hero->action != doing::CROUCHES || !wind_blows) break;
        at_post = n == RIGHT_OF_POST ? -1 : 1;
        hero_obj->x = (s.x - at_post * BESIDE_POST) << 8;
        s.there = 0;
        break;
    case IN_PILLAR:
        if (!wind_blows || hangs) break;
        hero_obj->gravity = 0x7851;
        hero_obj->speed = 0;
        hero_obj->f58 = 0;
        in_pillar = 1;
        if (s.y - ((s.h >> 1) + (s.h >> 2)) < hero_obj->y >> 8) hero_obj->fall = -0x150000;
        hero_obj->x = s.x << 8;
        break;
    case PULLED_RIGHT:
    case PULLED_LEFT: if (wind_blows && !hangs) draw_into_pillar(s, n == PULLED_RIGHT ? 1 : -1); break;
    }
}
TRY_WITH(camera_does_in_wind, 0, guest_of(&places[any(place_count)]))
PORT(wind, 80133cf0) void camera_does_in_wind(const spot *here) {              // most is as elsewhere: see camera_does
    enum { FAR_UP = (s32)0x90000000, ANYWHERE = 0x7fff0000, HARDLY = 16, BACK = 8 };
    const spot &s = *here;
    s32 half = s.w >> 1, angles = 0;
    auto side = [&](s32 &which, s32 x) { eye.limited = 1; which = x << 8; };
    auto between = [&](s32 top, s32 bottom) { eye.f34 = 1; eye.top = top; eye.bottom = bottom; };
    switch (number_of(s)) {
    case 0: case 2: case 3: case 4: case 8: case 9: camera_does(s); return;
    case 1: between((s.y << 8) - (s.h << 7), ANYWHERE); return;
    case 5: side(eye.right, s.x); break;
    case 6: side(eye.left, s.x); break;
    case 7: between(FAR_UP, (s.y - s.h) << 8); break;
    case 10: if (absolute(s.more[0] - eye_distance) > HARDLY) camera_does(s); return;
    case 11: side(eye.right, s.x + half); break;
    case 12: side(eye.left, s.x - half); break;
    case 14: eye.off_x = 0; eye.calm_x = eye.calm_x > BACK ? eye.calm_x - BACK : 0; return;
    case 15: { s32 y = (floors[s.more[0]].y - s.more[1]) << 8; between(y, y); angles = 6; break; }
    default: return;
    }
    eye.least_angle = s.more[angles];
    eye.most_angle = s.more[angles + 1];
}
PORT(wind, 80132eac) void nothing_in_wind(void) {}
NOT_TRIED(wind, 801328f8, it never ends)
PORT(wind, 801328f8) void watch_wind(void) {
    enum { LOWEST = 0x40000, BELOW_SUMMIT = -0x7af00, FILM_OF_FALL = 17 };
    static const carried on_mills[] = {{29, 523}, {30, 530}, {31, 537}, {32, 544}, {57, 768}, {58, 775}, {59, 782}, {60, 789}, {61, 796}, {70, 906}};
    on_summit = 0;
    for (;;) {
        sleep(2);
        if (hero_obj && hero_obj->y > (on_summit ? BELOW_SUMMIT : most_view_y + LOWEST)) film_and_on(FILM_OF_FALL);
        eye.left = least_view_x;
        eye.right = most_view_x;
        eye.top = least_view_y;
        eye.bottom = most_view_y;
        for (const carried &c : on_mills) carry(c);
        s32 was_limited = eye.limited, was_level = eye.f34;
        at_lock = 0;
        S32(0x800d7aa4) = S32(0x800d7ab4) = S32(0x800d7b18) = S32(0x800d7a9c) = 0;
        near_flags = near_mills = 0;
        dust_is_led = 0;
        eye.limited = eye.f34 = 0;
        hero->f3d4 = 0;
        for (s32 n = 0; n < place_count; n++) {
            spot &s = places[n];
            if (!s.there || !s.kind || !hero) continue;
            s32 deep = (s.h < s.w ? s.h : s.w) >> 1;            // some of them are only for one of two ways
            if (absolute((hero_obj->z >> 8) - s.z) > deep || !is_in(s, hero_obj)) continue;
            switch (s.kind & WHAT_CAMERA_DOES) {
            case WHAT_HAPPENS: what_happens_in_wind(&s); break;
            case WHAT_CAMERA_DOES: camera_does_in_wind(&s); break;
            }
        }
        if ((was_limited == 1 && eye.limited != 1) || (was_level == 1 && eye.f34 != 1)) eye.pace = 0;
    }
}
