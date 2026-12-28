// The god of wind. He walks and fights like others until he takes off: then he hovers, flies at the hero, lifts him, blows
// him about, and comes down again when he likes. Beaten, he raises a pillar of wind, and the hero has to hold on to a post.
#include "wind.h"

TRY_AS(1, 1)

enum { BLOWS_WIND = 0x117, MUSIC = 1, WIND_SOUND = 0x76, WIND_SOUND_2 = 0x77, SHAKER = 0x103 };
enum { FLOOR_OF_SUMMIT = -0xb9700, CLIMBS = 0x1a, CLIMBS_TOO = 0x20, MOST_HEARD = 0x6f };                     // actions of the hero's in which he cannot turn
GLOBAL(s32, on_summit, 0x8013c560);
GLOBAL(s32, falls_onto, 0x8013c6c0);                            // y, for his pieces
GLOBAL(s32, hero_may_fall, 0x8013bf54);
TABLE(u16, kick_chances, 0x8013c4e0, 10);                       // by the difficulty

// ---- the summit ----------------------------------------------------------------------------------------------------------------------
NOT_TRIED(wind, 80131b58, it waits a second)
PORT(wind, 80131b58) void begin_on_summit(void) {
    enum { RIGHT = 0x978c00, FLOOR_Y = -0xb8d00, LENS = 200, DISTANCE = 512, SONG = 0x216, HE = 0x21 };
    on_summit = 1;
    sleep(60);
    sleep(2);
    for (u16 pid : each(PLACER, 0x6f, 0x60, DUST_MAKER, DUST_LEADER, ZOOM)) kill_all(pid, 0xffff);
    remove_fighters();
    falls_onto = -0xb8c6a;
    self->a2 = WIND_GOD;
    self->a4 = 3;
    self->a8 = RIGHT;
    self->a9 = FLOOR_Y;
    self->a0 = self->a1 = self->a3 = 0;
    self->me.at = HE;
    self->script = nullptr;
    last_foe = spawn(0x71, begin_foe);
    S32(0x800d76ac) = 2;
    S32(0x800d7680) = S32(0x800d7aac) = LENS;
    in_pieces.at = 1;                                           // nobody else falls to pieces here
    eye_distance = DISTANCE;
    no_music();
    begin_song(SONG);
    start_dust();
    spawn(ZOOM, keep_both_in_view);
    spawn(0x50, watch_posts);
    leave();
}
NOT_TRIED(wind, 801320b8, it never ends)
PORT(wind, 801320b8) void keep_both_in_view(void) {
    enum { FROM = 0x16000, NEAREST = 560, FARTHEST = 1000, STEP = 2, HIGHER = -0xc9900 };
    sleep(30);
    proc *god = nullptr;
    for (u16 pid = 2; !god && pid < 6; pid++) god = find_process(pid, 0xffff);
    for (s32 distance = 512;; sleep(1)) {
        s32 wanted = ((absolute(god->me->x - hero->me->x) - FROM) >> 8) + 520;
        if (!god->health) { wanted = FARTHEST; least_view_y = HIGHER; }
        if (wanted < distance) distance -= STEP;
        if (distance < wanted) distance += STEP;
        distance = distance < NEAREST ? NEAREST : distance > FARTHEST ? FARTHEST : distance;
        eye_distance = distance;
    }
}
NOT_TRIED(wind, 80131998, it takes a while)
PORT(wind, 80131998) void look_between(void) {                  // a process: a0 how long, a1 and a2 a place, a3 from far away. The wind dies down meanwhile
    enum { FAR_AWAY = 750, WEAK = 25, SOFT = 64 };
    s32 distance = eye_distance, sky = S32(0x800d7a9c);
    eye.pace = 0;
    eye.pace_step = SOFT;
    set_speed(hero_obj, 0);
    for (s32 left = self->a0, turn = 0;; left--) {
        if (glow_of_wind > 0) {
            if (!(turn++ & 15) && glow_of_wind >= WEAK) { s32 n = dice(2) + MOST_HEARD; play_sound(n, 0, side_of_place((u32)self->a1 >> 8)); }
            glow_of_wind--;
        }
        if (self->a3) eye_distance = FAR_AWAY;
        eye.limited = eye.f34 = 1;
        eye.left = eye.right = (u32)(self->a1 + hero_obj->x) >> 1;
        eye.top = eye.bottom = self->a2;
        S32(0x800d7a9c) = 0;
        hero_waits = 1;
        sleep(2);
        if (left <= 0) break;
    }
    S32(0x800d7a9c) = sky;
    eye.limited = eye.f34 = 0;
    hero_waits = 0;
    eye_distance = distance;
    leave();
}

// ---- the hero at a post -----------------------------------------------------------------------------------------------------------------
NOT_TRIED(wind, 80132038, it never ends)
PORT(wind, 80132038) void watch_posts(void) {
    for (;; sleep(2)) {
        if (!at_post) continue;
        hangs = 1;
        send(hero, AT(hold_on));
        sleep(2);
        sleep(2);
        at_post = 0;
    }
}
NOT_TRIED(wind, 80131e50, it goes on as long as the wind)
PORT(wind, 80131e50) void hold_on(void) {                       // the wind has him flat in the air
    enum { FLUTTERS = 70, OUT = 0xc400 };
    obj *o = self->me;
    s8 side = at_post;
    set_may(o, NOTHING);
    busy = 1;
    hangs = 1;
    stop(o);
    if (at_post > 0) { tilt(o) = 1024; o->off_x = 50; o->flags &= ~MIRRORED; }
    if (at_post < 0) { tilt(o) = -1024; o->off_x = -30; o->flags |= MIRRORED; }
    set_may(o, MAY_HANGING);
    set_script(0, FLUTTERS);
    start_script(FLUTTERS);
    self->action = 0x30f;
    sleep(4);
    play_on(4);
    set_rate(4);
    while (wind_blows) { animate(); sleep(2); }
    o->off_x = 0;
    tilt(o) = 0;
    o->x += side > 0 ? OUT : -OUT;
    crouch();
    busy = 0;
    become(hero_control);
}

// ---- how he flies -------------------------------------------------------------------------------------------------------------------------
enum { FIRST_WAY = -0x4000, IN_FRONT = 4 };
static void hover(s32 &way, s32 height, s32 turns) {            // up and down a little about that height
    enum { FAR = 0x1200, EDGE = 0x1000 };
    obj *o = self->me;
    bool is_far = o->y < height - FAR || height + FAR < o->y;
    for (s32 n = 0; n < turns; n++) {
        if (is_far) o->fall = (height - o->y) * 8;
        else {
            o->fall = way;
            if (way < 0 && o->y < height - EDGE) way = -way;
            if (way > 0 && height + EDGE < o->y) way = -way;
        }
        sleep(1);
    }
}
NOT_TRIED(wind, 80137eb8, it moves him turn by turn. port.py compare goes through it)
PORT(wind, 80137eb8) void hover_there(s32 *way, s32 height, s32 turns) { hover(*way, height, turns); }
static void play_and_hover(s32 times, s32 &way, s32 height, s32 turns) { for (; times > 0; times--) { play(self->me); hover(way, height, turns); } }
static void turn_in_air(void) {
    u16 right = foe_on_right(self);
    if (!right || (right == YES ? 0 : MIRRORED) == (self->me->flags & MIRRORED)) return;
    set_script(0, 3);
    play_on(4);
    set_script(1, 0);
}
static s32 away_from_hero(void) { return absolute(self->me->x - hero->me->x); }
static bool hero_climbs(void) { return hero->action == CLIMBS || hero->action == CLIMBS_TOO; }
static void blow_if_he_climbs(s32 &way, s32 height) {
    if (!hero_climbs()) return;
    stop(self->me);
    blow_from_air(&way, height);
}
static void blow(s32 *way, s32 height) {                         // the hero is pushed. On the ground way is null
    enum { FOR = 50, STRONG = 0x110000, WEAKER = 0xa000, BREATH = 12 };
    obj *o = self->me;
    s32 push = o->x < hero->me->x ? -STRONG : STRONG;
    play_sound(WIND_SOUND_2, 0, MIDDLE);
    set_script(1, BREATH);
    self->me->look |= SEE_THROUGH;
    self->action = BLOWS_WIND;
    u16 hit = NO;
    for (s32 n = 0; n < FOR; n++) {
        if (hit == NO) hit = hits_with(self->me, BREATH);
        if (hit == YES) break;
        play(o);
        if (way) hover(*way, height, 1); else sleep(1);
        if (!push) continue;
        hero->me->speed = push;
        push += push < 0 ? WEAKER : -WEAKER;
    }
    stop_sound(WIND_SOUND_2);
    stop_sound(WIND_SOUND);
    self->me->look &= ~SEE_THROUGH;
    self->action = 0;
    set_script(1, 7);
}
NOT_TRIED(wind, 8013ac98, it takes a while. port.py compare goes through it)
PORT(wind, 8013ac98) void blow_from_air(s32 *way, s32 height) {
    enum { LOWER = 0x1400 };
    if (!hero_climbs()) {
        set_script(1, 6);
        play_and_hover(3, *way, height + LOWER, 1);
        set_script(1, 7);
        play_and_hover(10, *way, height + LOWER, 1);
    }
    play_sound(WIND_SOUND, 0, MIDDLE);
    set_script(1, 11);
    play_and_hover(3, *way, height + LOWER, 1);
    blow(way, height + LOWER);
    play_and_hover(5, *way, height, 1);
    play_and_hover(3, *way, height, 2);
    set_script(1, 0);
}
NOT_TRIED(wind, 8013a054, it takes a while. port.py compare goes through it)
PORT(wind, 8013a054) void blow_from_ground(void) {
    auto play_for = [](s32 times, s16 turns) { for (; times > 0; times--) { play(self->me); sleep(turns); } };
    begin_move(self->me);
    set_script(1, 6);
    play_for(3, 1);
    set_script(1, 7);
    play_for(10, 1);
    play_sound(WIND_SOUND, 0, MIDDLE);
    set_script(1, 11);
    play_for(3, 1);
    blow(nullptr, 0);
    play_for(5, 1);
    play_for(3, 2);
}
NOT_TRIED(wind, 80138250, it takes a while. port.py compare goes through it)
PORT(wind, 80138250) void fly_at_hero(s32 *way, s32 height) {   // and past him
    enum { FAST = 0x120000, PAST = 0xc800, BLOW = 15, LANDS = 79 };
    obj *o = self->me;
    swish();
    one_sound(0x9c, 3);
    set_script(1, 14);
    bool to_right = o->x < hero->me->x, hit = false;
    set_speed(o, to_right ? FAST : -FAST);
    do {
        play(o);
        for (s32 n = 0; n < 3 && !hit; n++) { hover(*way, height, 1); hit = hits(BLOW); }
    } while (!hit && (to_right ? o->x < hero->me->x + PAST : hero->me->x - PAST < o->x));
    if (hit) {
        set_speed(o, 0);
        end_of_script(LANDS);
        next_part();
        play(o);
        sleep(30);
    }
    set_speed(o, 0);
    end_of_script(LANDS);
    play_on(3);
    turn_in_air();
    set_script(1, 0);
}
NOT_TRIED(wind, 8013b3f0, it takes a while. port.py compare goes through it)
PORT(wind, 8013b3f0) void kick_from_air(void) {
    enum { SPEED = 0x70000, DOWN = 0x3c000, FOR = 14, BLOW = 14, UP_AGAIN = -0xc0000, GRAVITY = 0x6000 };
    obj *o = self->me;
    voice(0, 2);
    set_script(1, 13);
    play(o);
    set_speed(o, o->x < hero->me->x ? SPEED : -SPEED);
    o->fall = DOWN;
    bool hit = false;
    for (s32 n = 0; n < FOR && !hit; n++) { sleep(1); hit = hits(BLOW); }
    if (hit && !blocked) {
        for (int n = 0; n < 2; n++) { o->speed >>= 1; o->fall >>= 1; sleep(2); }
        stop(o);
        sleep(26);
    }
    stop(o);
    set_script(1, 3);
    play_on(3);
    self->in_air = 0;
    o->fall = UP_AGAIN;
    o->gravity = GRAVITY;
    for (int n = 0; n < 8; n++) sleep(1);
    stop(o);
    self->in_air = 1;
    set_script(1, 0);
}
NOT_TRIED(wind, 801386f8, it takes a while. port.py compare goes through it)
PORT(wind, 801386f8) void fly_nearer(s32 turns, s32 *way, s32 height) {
    enum { SPEED = 0x40000, NEAR = 0x17c00 };
    obj *o = self->me;
    set_script(1, 1);
    do {
        set_speed(o, o->x < hero->me->x ? SPEED : -SPEED);
        face_foe(o);
        play_and_hover(1, *way, height, 3);
        blow_if_he_climbs(*way, height);
        turns--;
    } while (away_from_hero() > NEAR && turns > 0);
    set_speed(o, 0);
    set_script(1, 0);
}
static bool is_at(s32 height) { return height - 0x1200 < self->me->y && self->me->y < height + 0x1200; }
static bool is_near_for_blow(void) { return (u32)(away_from_hero() - 0x6401) <= 0xdbfe; }
NOT_TRIED(wind, 80138934, it takes a while. port.py compare goes through it)
PORT(wind, 80138934) void fly_away(s32 *way, s32 height) {      // as fast as the hero comes after him
    enum { SLOWEST = 0x30000, FAR = 0x12bff };
    obj *o = self->me;
    set_script(1, 2);
    do {
        s32 speed = absolute(hero->me->speed);
        if (speed < SLOWEST) speed = SLOWEST;
        set_speed(o, o->x < hero->me->x ? -speed : speed);
        face_foe(o);
        play_and_hover(1, *way, height, 3);
        blow_if_he_climbs(*way, height);
        if (is_near_for_blow() && is_at(height) && chance(kick_chances[difficulty]) != NO) { kick_from_air(); return; }
    } while (away_from_hero() <= FAR);
    turn_in_air();
    set_speed(o, 0);
    set_script(1, 0);
}
NOT_TRIED(wind, 80138084, it takes a while. port.py compare goes through it)
PORT(wind, 80138084) void wait_in_air(s32 turns, s32 *way, s32 height) {
    for (; turns > 0; turns--) { turn_in_air(); play_and_hover(1, *way, height, 2); }
}
NOT_TRIED(wind, 80138c9c, it takes a while. port.py compare goes through it)
PORT(wind, 80138c9c) void keep_distance(s32 turns, s32 *way, s32 height) {
    enum { TOO_NEAR = 0x103ff, FAR = 0x17c00, VERY_FAR = 0x22600 };
    for (; turns > 0; turns--) {
        wait_in_air(1, way, height);
        blow_if_he_climbs(*way, height);
        s32 away = away_from_hero();
        if (away <= TOO_NEAR) { fly_away(way, height); return; }
        if (away > VERY_FAR) { fly_at_hero(way, height); return; }
        if (away > FAR) { s32 n = dice(20) + 10; fly_nearer(n, way, height); return; }
    }
}

// ---- the hero in his hands ----------------------------------------------------------------------------------------------------------------
NOT_TRIED(wind, 80139308, the god ends it)
PORT(wind, 80139308) void be_held_in_air(void) {
    const proc *god = self->foe;
    take_hit(HIT, 0, 1, 0);
    while (god->action != FROZEN) sleep(1);
    become(drop_down);
}
TRY_WHEN(be_dropped_by_god, has_code_of("wind"))
PORT(wind, 8013909c) void be_dropped_by_god(void) {
    u16 hurt = 20;
    sound(0x1e);
    one_sound(0xf4, 3);
    take_health(self, &hurt);
    shake_a_little();
    fly_off(0x73333, -0x1e147, 0x6947, 3, 30);
    play_voice(10, 0, my_side(), self->me->chr);
    sound(0x10);
    shake_a_little();
    hurt = 14;
    take_health(self, &hurt);
    fly_off(0x39999, -0x5a3d7, 0x6947, 5, 73);
    shake_a_little();
    lie_and_get_up();
}
TRY_WHEN(be_thrown_by_god, has_code_of("wind"))
PORT(wind, 801391ec) void be_thrown_by_god(void) {
    u16 hurt = 30;
    one_sound(0xf4, 3);
    fly_off(0x2b333, 0xf0a3d, 0x6947, 3, 73);
    sound(0x10);
    play_voice(10, 0, my_side(), self->me->chr);
    shake_a_little();
    take_health(self, &hurt);
    fly_off(0x2b333, -0x875c2, 0x6947, 5, 73);
    shake_a_little();
    lie_and_get_up();
}
static void hold_hero(s32 ahead_by, s32 below) {                // dots
    const obj *o = self->me;
    hero->me->x = ahead_of(o, ahead_by << 8);
    hero->me->y = o->y + (below << 8);
}
static void play_hero(void) { acting_as he(hero); play(hero->me); }
static void both_fall(s32 fall, s32 gravity, bool in_air) {
    self->in_air = hero->in_air = in_air;
    if (fall) self->me->fall = hero->me->fall = fall;
    self->me->gravity = hero->me->gravity = gravity;
}
static void slam_him_down(void) {
    obj *o = self->me;
    one_sound(0x9a, 2);
    set_script(1, 10);
    { acting_as he(hero); set_script(1, 22); }
    go_in_front();
    play(o);
    play_hero();
    hold_hero(30, 80);
    sleep(8);
    static const s16 way[][2] = {{50, 0}, {70, -60}, {65, -70}};
    for (int n = 0; n < 3; n++) { play(o); hold_hero(way[n][0], way[n][1]); sleep(n < 2 ? 8 : 30); }
    end_of_script(75);
    play(o);
    sleep(3);
    play(o);
    sleep(3);
    play(o);
    make_do(AT(be_dropped_by_god), hero);
    sleep(3);
    end_of_script(75);
    next_part();
    play_on(3);
}
static void swing_him_round(void) {
    obj *o = self->me;
    one_sound(0x98, 2);
    set_script(1, 9);
    { acting_as he(hero); set_script(1, 22); }
    static const s16 way[][2] = {{-75, 40}, {-90, -30}, {-20, -100}, {100, -45}, {120, 0}};
    for (int n = 0; n < 5; n++) {
        play(o);
        if (!n) hero->me->flags ^= MIRRORED;
        play_hero();
        hold_hero(way[n][0], way[n][1]);
        sleep(5);
    }
    make_do(AT(be_thrown_by_god), hero);
}
NOT_TRIED(wind, 801393f8, it takes a while. port.py compare goes through it)
PORT(wind, 801393f8) void lift_hero(s32 *, s32 height) {
    enum { BESIDE = 0x3c00, ABOVE = 0x1e00, SLOW = 0x4000, GRIP = 11, UP = -0x110000, LONG = 0x3000 };
    obj *o = self->me;
    turn_in_air();
    set_script(1, 1);
    go_behind();
    voice(0, 2);
    s32 x = hero->me->x + (o->x >= hero->me->x ? BESIDE : -BESIDE), y = hero->me->y - ABOVE, speed = 0;
    u16 hit = NO;
    do {
        play(o);
        for (int n = 0; n < 2; n++) {
            hit = hits_with(self->me, GRIP);
            if (hit == YES) break;
            speed = (x - o->x) * 16;
            set_speed(o, speed);
            o->fall = (y - o->y) << 5;
            sleep(1);
        }
    } while (hit != YES && (absolute(speed) > SLOW || absolute(o->fall) > SLOW));
    stop(o);
    if (hit == NO || blocked == 1) return;
    o->y -= 0x5a00;
    hero->foe = self;
    hero->in_air = 1;
    make_do(AT(be_held_in_air), hero);
    {
        acting_as he(hero);
        set_script(0, 32);
        last_picture();
        play(hero->me);
        stop(hero->me);
        face_foe(hero->me);
    }
    not_pushed = LONG;
    set_script(1, 8);
    one_sound(0x95, 3);
    static const s16 way[][2] = {{10, 100}, {-15, 85}, {-30, 75}};
    for (const auto &w : way) { hold_hero(w[0], w[1]); play(o); sleep(4); }
    both_fall(UP, 0x5000, false);
    for (int n = 0; n < 7; n++) { play(o); for (int i = 0; i < 4; i++) sleep(1); }
    both_fall(0, 1, true);
    if (dice(1000) < 500) slam_him_down(); else swing_him_round();
    not_pushed = 0;
    sleep(40);
    set_script(1, 4);
    o->fall = 0x70000;
    do { play(o); sleep(3); } while (o->y < height - 0x1000);
    set_script(1, 0);
}
NOT_TRIED(wind, 8013a2c0, it takes a while. port.py compare goes through it)
PORT(wind, 8013a2c0) void whirl_hero_up(s32 *way, s32 height) { // from the ground, into his next blow
    enum { AHEAD = 370, APART = 30, BLOW = 16, TURNS_ = 20, FIRST = 5 };
    obj *o = self->me;
    set_script(1, 15);
    play_and_hover(4, *way, height, 3);
    s32 x = (o->x >> 8) + (o->flags & MIRRORED ? -AHEAD : AHEAD), y = (o->y >> 8) + 200, z = o->z >> 8;
    dust_at(0, x - APART, y, z);
    dust_at(1, x + APART, y, z);
    bool hit = false;
    for (s32 n = 0; n < TURNS_ && !hit; n++) {
        play_and_hover(1, *way, height, 2);
        if (n >= FIRST) hit = hits_with(self->me, BLOW) == YES;
    }
    if (hit) {
        hero->foe = self;
        hero->in_air = 1;
        make_do(AT(be_held_in_air), hero);
        { acting_as he(hero); set_script(1, 42); play(self->me); set_rate(4); }
        sleep(1);
        hero->me->fall = -0x30000;
        do {
            play(o);
            for (int n = 0; n < 2; n++) {
                { acting_as he(hero); animate(); }
                hover(*way, height, 1);
                hero->me->fall += 0xc00;
            }
        } while (height < hero->me->y);
        hero->me->fall = 0;
        fly_at_hero(way, height);
    } else {
        end_of_script(80);
        play_and_hover(4, *way, height, 2);
    }
    no_dust();
    set_script(1, 0);
}

// ---- in the air ------------------------------------------------------------------------------------------------------------------------------
static void land_on_summit(void) {
    obj *o = self->me;
    set_script(1, 4);
    o->fall = 0x30000;
    do { play(o); sleep(3); } while (o->y < FLOOR_OF_SUMMIT);
    o->y = FLOOR_OF_SUMMIT;
    stop(o);
    o->gravity = 0;
    self->in_air = 0;
    set_script(1, 5);
    play_on(4);
}
NOT_TRIED(wind, 8013b604, it goes on until he lands)
PORT(wind, 8013b604) void fight_from_air(void) {
    enum { LEFT_EDGE = 0x954801, WIDTH = 0xbf3fe };
    obj *o = self->me;
    s32 way = FIRST_WAY;
    const s32 height = o->y;
    auto wait_a_while = [&] { s32 n = dice(15) + 10; keep_distance(n, &way, height); };
    set_script(1, 0);
    keep_distance(10, &way, height);
    for (;;) {
        s32 away = away_from_hero();
        if (is_near_for_blow()) {
            s32 n = dice(6);
            if (n > 4) { wait_a_while(); continue; }
            if (!is_at(height)) continue;
            if (n > 2) kick_from_air();
            else if (!hero->in_air) { lift_hero(&way, height); keep_distance(20, &way, height); }
        } else if ((u32)(away - 0x13601) <= 0xbdfe) {
            s32 n = dice(11);
            if (n == 1) { if ((u32)(o->x - LEFT_EDGE) <= WIDTH) { land_on_summit(); break; } continue; }
            if (n == 4 || n == 5) { whirl_hero_up(&way, height); continue; }
            if (n == 2 || n == 3) blow_from_air(&way, height);
            if (n == 6) { s32 turns = dice(5) + 5; wait_in_air(turns, &way, height); }
            wait_a_while();
        } else wait_a_while();
    }
    become(walk_to_near);
}
static void take_to_air(void) {
    go_in_front();
    self->f3be |= 0x10;
    set_may(self->me, NOTHING);
    self->action = BLOWS_WIND;
}
NOT_TRIED(wind, 8013b934, he goes on in the air)
PORT(wind, 8013b934) void take_off(void) {
    enum { HEIGHT = -0xc6900 };
    obj *o = self->me;
    stop(o);
    own_colours();
    o->look |= IN_FRONT;
    take_to_air();
    hero_may_fall = 1;
    self->ground = o->y;
    one_sound(0x95, 3);
    set_script(1, 3);
    play_on(3);
    o->gravity = 0x6000;
    o->fall = -0xd0000 - (o->y - FLOOR_OF_SUMMIT) * 4;
    do sleep(1); while (o->y > HEIGHT);
    o->y = HEIGHT;
    stop(o);
    self->action = 0;
    self->in_air = 1;
    become(fight_from_air);
}

// ---- his end ------------------------------------------------------------------------------------------------------------------------------------
static void burst_at_last(obj *o) {
    enum { DROPS = 15, SONG = 0x217 };
    stop_channel(MUSIC);
    sleep(2);
    begin_song(SONG);
    kill_all(SHAKER, 0xffff);
    self->a0 = 300;
    self->a1 = o->x;
    self->a3 = 0;
    self->a2 = o->y;
    spawn(ANYBODY, look_between);
    sleep(30);
    play_sound(0x9f, 0, MIDDLE);
    sleep(300);
    play_sound(0xa1, 0, MIDDLE);
    self->a4 = o->z;
    self->a5 = DROPS;
    box_of(o);
    spawn(ANYBODY, shed_blood)->me = o;
    fly_apart(o, falls_onto);
    take_out(o, &scene);
    sleep(180);
    sleep(300);
    spawn(ANYBODY, next_level);
    leave();
}
NOT_TRIED(wind, 801375e4, it is the end of the fight)
PORT(wind, 801375e4) void raise_storm(void) {
    enum { MIDDLE_OF_SUMMIT = 0x9b4200, TOP = -0xdc700, STAYS_AT = -0xc6900, FULL = 128, SPEED = 14, WIDTH = 150, PATIENCE = 120, TOO_HIGH = -0x10b520 };
    obj *o = self->me;
    in_pillar = 0;
    s32 way = FIRST_WAY;
    o->look |= IN_FRONT;
    take_to_air();
    self->ground = o->y;
    set_script(1, 3);
    play_on(3);
    o->gravity = 0x6000;
    o->fall = -0x140000 - (o->y - FLOOR_OF_SUMMIT) * 4;
    do sleep(1); while (o->y > TOP);
    stop(o);
    self->in_air = 1;
    o->x = MIDDLE_OF_SUMMIT;
    sleep(60);
    set_script(1, 4);
    o->fall = 0x20000;
    do { play(o); sleep(3); } while (o->y < STAYS_AT);
    stop(o);
    const s32 height = o->y;
    set_script(1, 16);
    s32 one = o->x >> 8, other = one, by = SPEED, other_by = -SPEED;
    cloud &wind = dust[OF_GATE];
    bool from_right = o->x < hero_obj->x;
    wind.speed_x = from_right ? -500 : 500;
    wind.x = one + (from_right ? 2400 : -2400);
    wind.z = 0;
    wind.y = (o->y >> 8) + 50;
    wind.chance = OFTEN;
    for (s32 n = 1; n < 7; n++) { dust[n].y = (o->y >> 8) + 200; dust[n].chance = OFTEN; dust[n].z = o->z >> 8; }
    self->a8 = 0x2000;
    self->a9 = 1;
    spawn(SHAKER, shake_by);
    self->me = o;
    bool full = false, drawn_in = false;
    for (s32 turn = 0, left = PATIENCE;;) {
        if (!(turn++ & 15)) { s32 n = dice(2) + MOST_HEARD; play_sound(n, 0, side_of_place(meshes[table<s16>(PILLAR)[0]].place.t[0])); }
        if ((glow_of_wind += 4) > FULL) {
            if (!full) in_pillar = 0;
            full = true;
            wind_blows = 1;
            glow_of_wind = FULL;
        }
        auto swing = [=](s32 &x, s32 &its) {
            s32 middle = o->x >> 8;
            x += its;
            if (middle + WIDTH < x) its = -its;
            if (x < middle - WIDTH) its = -its;
        };
        swing(one, by);
        swing(other, other_by);
        for (s32 n = 1; n < 7; n++) dust[n].x = n < 4 ? one : other;
        play(o);
        hover(way, height, 2);
        if (in_pillar && hero_obj->y < TOO_HIGH) { drawn_in = true; break; }
        if (height && left-- > 0) continue;
        if (!in_pillar) break;
    }
    hero_may_fall = 0;
    wind_blows = 0;
    no_dust();
    wind.chance = 0;
    if (hangs || !drawn_in) burst_at_last(o);
    for (;;) { play(o); hover(way, height + 0x6400, 2); sleep(2); }
}
