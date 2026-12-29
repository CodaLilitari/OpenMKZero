// The Water level: pools that rise and fall, gates, rafts, eels, a great wave, and what water does to whoever is in it.
// Its god is in water_god.cpp.
#include "dust.h"
#include "specials.h"

TRY_AS(1, 1)

enum : u32 { FINDS = 0x801371c0, GATES = 0x8013744c, WHIRL_PICTURES = 0x80137370 };
enum { IN_WATER = 0x800, STANDS = 0x303, CEILING_OF_WAVE = 15, STILL = 0x3f };         // obj::flags, a place
enum pool_does : s32 { FALLS_ = 0x2000, RISES = 0x4000, MOVES = 0x7fff, IS_SEEN = 0x8000 };
TABLE(s32, pools, 0x80137d48, 3);                               // what each does
GLOBAL(ptr<spot>, near_pool, 0x80137d3c);                       // the last one he has seen
GLOBAL(cloud, spray_cloud, 0x80137378);                               // before the wave
GLOBAL(s32, behind_fall, 0x801371b8);
GLOBAL(u8, second_key, 0x801371bc);                             // he has it
GLOBAL(s32, surface, 0x80137d58);                               // of the water he is in, its middle and its floor: whole dots
GLOBAL(s32, water_x, 0x80137d64);
GLOBAL(s32, water_floor, 0x80137d68);
GLOBAL(s32, wall_breaks, 0x80137d60);
GLOBAL(s32, wave, 0x80137d70);
enum { IT_COMES = 1, HE_ESCAPES };
enum gate_state { SHUT_STILL, GO, GOES };                       // 0 again when it is there
TABLE(s32, gates, 0x80137d74, 5);                               // WALL to EXIT
enum { WALL, DAM, SECOND, THIRD, EXIT };
GLOBAL(s32, second_is_open, 0x80137d88);
GLOBAL(s32, he_is_in_exit, 0x80137d40);
LEFT_OVER(water, 0x80137cb4, 0x80137d3c, the corners of a wave that is drawn without them)
LEFT_OVER(water, 0x80137d5c, 0x80137d60, whether he is in a current)
static bool in_water_level(void) { return has_code_of("water"); }

// ---- how the level begins --------------------------------------------------------------------------------------------------------
static void any_view(void) { most_view_y = most_view_x = 0x7fff0000; least_view_y = least_view_x = 0x80010000; }
NOT_TRIED(water, 80131144, it needs a level that begins. The water_god route compares it)
PORT(water, 80131144) void begin_before_god(void) {
    enum { DISTANCE = 600, SONG = 0x226, RIGHT = 0x14000, FLOOR_Y = 0xc000 };
    enum : u32 { GODS_FILE = 0x800d8148, HIS_OTHER_FILE = 0x800d7f04 };
    any_view();
    S32(0x800d7680) = 256;
    S32(0x800d7aac) = 256;
    hero_waits = 0;
    busy = 0;
    eye_distance = S32(0x800d7abc) = DISTANCE;
    loaded++;
    load_file_for(OWN, 0x67);
    load_file_for(GODS_FILE, 0xa1);
    load_file_for(HIS_OTHER_FILE, 0xa0);
    self->a2 = WATER_GOD;
    self->a4 = 3;
    self->me.at = 33;
    self->a1 = self->a0 = self->a3 = 0;
    self->script = nullptr;
    self->a8 = RIGHT;
    self->a9 = FLOOR_Y;
    ptr<proc> god = spawn(0x71, begin_foe);
    last_foe = god;
    god->f3d0 = 1;
    everything_there();
    keep_pieces_moving();
    spawn(0x1e, watch_water);
    no_music();
    begin_song(SONG);
    spawn(ANYBODY, watch_his_fall);
    spawn(0x50, wait_for_victory);
}
static void start_eel(s32 place, s32 range, s32 seen_from, s32 slot) {
    self->a0 = place;
    self->a1 = range;
    self->a2 = seen_from;
    self->a3 = slot;
    spawn(0x4b, swim_as_eel);
}
NOT_NEEDED(water, 80131190, a part of begin_before_god)
NOT_NEEDED(water, 801316a4, a part of begin_in_water)
NOT_NEEDED(water, 801316e8, a part of begin_in_water)
NOT_NEEDED(water, 8013193c, a part of begin_in_water)
NOT_NEEDED(water, 80132d7c, the end of cameras_of_water)
NOT_TRIED(water, 801313d8, it needs a level that begins. port.py compare goes through it)
PORT(water, 801313d8) void begin_in_water(void) {
    enum { WHIRL_COLOURS = 0x4208, FAR_UP = 1000 };
    static const struct { s16 place, range, seen_from; } eels[] = {{76, 256, 77}, {78, 340, 80}, {79, 340, 81}, {83, 256, 85}, {84, 256, 86}, {87, 256, 90},
        {88, 256, 91}, {89, 256, 92}};
    for (s32 &p : pools) p = -1;
    hero_waits = 0;
    busy = 0;
    wave = 0;
    second_is_open = 0;
    for (s32 &g : gates) g = SHUT_STILL;
    he_is_in_exit = 0;
    near_pool = nullptr;
    wall_breaks = 0;
    any_view();
    if (!loaded) { opened = 0; stage++; forget_finds_in_water(); }
    loaded++;
    if (stage == 3) opened = 1;
    load_file_for(OWN, 0x67);
    everything_there();
    hang_ropes();
    for (s32 n : each(833, 834)) meshes[n].place.t[1] -= FAR_UP;
    spawn(ANYBODY, watch_water);
    spawn(ANYBODY, whirl_in_pool);
    spawn(ANYBODY, move_raft);
    spawn(ANYBODY, send_wave);
    self->a0 = 9;
    self->a1 = FINDS;
    spawn(ANYBODY, show_finds);
    self->a0 = GATES;
    spawn(ANYBODY, work_gates);
    spawn(ANYBODY, change_order_at_fall);
    self->a0 = hero_obj.at;
    self->a1 = hero.at;
    spawn(ANYBODY, splash_about);
    self->a0 = 0;
    spawn(ANYBODY, splash_about);
    spawn(ANYBODY, watch_foe_in_water);
    s16 palette = share_palette(U32(OWN) + WHIRL_COLOURS, 256, 0);
    self->a0 = guest_of(&spray_cloud);
    spawn(0x49, run_cloud);
    spray_cloud.chance = 0;
    spray_cloud.palette = palette;
    s32 slot = reserve_slot(117, 38);
    if (slot >= 0) for (const auto &e : eels) start_eel(e.place, e.range, e.seen_from, slot);
    spawn(ANYBODY, watch_him_drown);
    spawn(ANYBODY, change_music);
    load_file_for(0x800d7fac, 0x95);
    load_file_for(0x800d7fb4, 0x96);
    S16(0x800d7830) = 1;
    spawn(ANYBODY, watch_his_fall);
}
PORT(water, 80136c88) void forget_finds_in_water(void) { for (s32 n = 0; n < 9; n++) table<find>(FINDS)[n].taken = 0; }
PORT(water, 80136cac) void keep_finds_in_water(void) {}
TRY_WHEN(find_in_water, in_water_level())
LIMITS(water, 80136ccc, 0: 0..1, 1: 0..3)
PORT(water, 80136ccc) void find_in_water(s32 how, s32 which) {
    if (how) return;
    take_thing(which + 20);
    stage++;
    spawn(ANYBODY, show_checkpoint);
    if (which == 1) second_key++;
    play_sound(0x3b, 0, side_of_x(hero->me->x));
}
NOT_TRIED(water, 80136d74, it never ends)
PORT(water, 80136d74) void change_music(void) {
    enum { THREE_MINUTES = 10800 };
    no_music();
    for (s32 song = 0x225;; song ^= 0x225 ^ 0x224) {
        begin_song(song);
        set_loudness_of_music((u8)(music_volume * 127 / 100));
        sleep(THREE_MINUTES);
        for (s32 n = 126; n >= -1; n--) { set_loudness_of_music((u8)(n * music_volume / 100)); sleep(2); }         // -1: once it is loud again
        stop_channel(1);
        sleep(2);
    }
}

// ---- what happens where -----------------------------------------------------------------------------------------------------------------
static void set_bands(const spot &s, const u8 (&bands)[8]) {
    for (s32 n = 0; n < 8; n++) if (n < 5 || s.more[n]) meshes[s.more[n]].band = bands[n];
}
NOT_NEEDED(water, 80131f7c, it does nothing)
NOT_TRIED(water, 80131f84, a place can end the stage)
TRY_WITH(something_happens_in_water, 0, guest_of(&places[any(place_count)]))
PORT(water, 80131f84) void something_happens_in_water(spot *s) {
    enum { HIDDEN_WAY = 96 };
    switch (number_of(*s)) {
    case 0x00: S32(0x800d7a9c) = 1; break;
    case 0x01: set_bands(*s, {4, 8, 6, 5, 5, 4, 8, 4}); break;
    case 0x02: set_bands(*s, {8, 4, 4, 6, 6, 8, 8, 4}); break;
    case 0x10: set_bands(*s, {4, 8, 4, 26, (u8)(s->more[4] ? 4 : 26), 4, 8, 4}); break;
    case 0x11: set_bands(*s, {6, 7, 8, 9, 10, 11, 12, 13}); break;
    case 0x12: set_bands(*s, {20, 12, 11, 10, 9, 8, 7, 6}); break;
    case 0x22: set_bands(*s, {17, 4, 4, 6, 15, 15, 8, 4}); break;
    case 0x03: near_pool = &places[s->more[1]]; if ((u32)s->more[2] < 3) pools[s->more[2]] |= IS_SEEN; break;
    case 0x04:
        at_lock = 2;
        if (!(opened & 2)) break;
        s->there = 0;
        wall_breaks++;
        pools[0] |= FALLS_;
        pools[1] |= RISES;
        break;
    case 0x05:
        if (!is_as_high_as(bottom_edge(hero_obj) - (hero_obj->height << 9) - 0x1000, s)) break;
        surface = s->y - s->h;
        water_x = s->x;
        water_floor = s->y;
        hero_obj->fec = 10;
        hero_obj->flags |= IN_WATER;
        break;
    case 0x07: if (second_key) { s->there = 0; pools[2] |= FALLS_; } break;
    case 0x08:
        if (second_is_open || (opened & 15) != 1 || second_key) break;
        places[HIDDEN_WAY].there = 1;
        pools[2] |= RISES;
        s->there = 0;
        break;
    case 0x09: if (opened & 4) s->there = 0; break;
    case 0x0a:
        if (opened & 2) { s->there = 0; break; }
        at_lock = 1;
        if (opened & 1 && !second_is_open) gates[SECOND] = GO;
        break;
    case 0x0d: at_lock = 4; if (opened & 4) { gates[EXIT] = GO; s->there = 0; } break;
    case 0x0e:
        if (!(opened & 4)) break;
        hero_waits = 1;
        busy = 1;
        set_may(hero->me, NOTHING);
        send(hero, AT(wait_for_start));
        he_is_in_exit = 1;
        s->there = 0;
        break;
    case 0x0f: behind_fall = 1; break;
    case 0x13:
        if (!second_key || pools[2] & MOVES || second_is_open) break;
        gates[SECOND] = GO;
        places[HIDDEN_WAY].there = 0;
        s->there = 0;
        break;
    case 0x14: if (wave & IT_COMES) { wave |= HE_ESCAPES; s->there = 0; places[74].there = places[6].there = 0; } break;
    }
}
static void rule_of_water(const spot &s) {                      // two of them are not as on the Bridge
    enum { FROM_FLOOR = 16 };
    s32 n = number_of(s);
    if (n < FROM_FLOOR) camera_does(s);
    if (n == 15) eye.limited = 2;
    if (n != FROM_FLOOR || hero->on_rope) return;
    eye.f34 = 1;
    eye.top = (floors[s.more[0]].y - s.more[1]) << 8;
    eye.least_angle = s.more[6];
    eye.most_angle = s.more[7];
}
TRY_WITH(cameras_of_water, 0, guest_of(&places[any(place_count)]))
PORT(water, 80132a78) void cameras_of_water(const spot *s) { rule_of_water(*s); }
static void start_pools(void) {
    enum { A_POOL = 0x8030, LOWER = 16 };
    for (s32 n = 0; n < place_count; n++) {
        const spot &s = places[n];
        s32 which = s.more[2];
        if (s.kind != A_POOL || (u32)which > 2) continue;
        self->a0 = which;
        self->a1 = s.more[0];
        self->a2 = s.more[1];
        pools[which] = 0;
        places[s.more[1]].y += LOWER;
        self->a3 = guest_of(&pools[which]);
        spawn(ANYBODY, work_pool);
        if (!which) near_pool = &places[s.more[1]];
    }
}
NOT_TRIED(water, 80131aa8, it never ends)
PORT(water, 80131aa8) void watch_water(void) {
    start_pools();
    for (s32 was_limited = 0, was_level = 0;;) {
        sleep(2);
        behind_fall = 0;
        if (hero_obj) hero_obj->flags &= ~IN_WATER;
        eye.calm_y = 64;
        if (!scene_has_camera) {
            was_limited = eye.limited;
            was_level = eye.f34;
            eye.limited = eye.f34 = 0;
            S32(0x800d7aa4) = S32(0x800d7ab4) = S32(0x800d7a9c) = 0;
            eye.left = least_view_x;
            eye.right = most_view_x;
            eye.top = least_view_y;
            eye.bottom = most_view_y;
        }
        at_lock = 0;
        for (s32 n = 0; n < place_count; n++) {
            spot &s = places[n];
            if (!s.there || !s.kind || !hero || !is_in(s, hero->me)) continue;
            u32 what = s.kind & WHAT_CAMERA_DOES;
            if (what == WHAT_HAPPENS) something_happens_in_water(&s);
            else if (what == WHAT_CAMERA_DOES) cameras_of_water(&s);
        }
        if (was_limited != eye.limited && eye.pace == 0x400) eye.pace = 0;
        if (was_level != eye.f34 && eye.f34 == 1 && eye.pace == 0x400) eye.pace = 0;
    }
}

// ---- pools ------------------------------------------------------------------------------------------------------------------------------------
struct on_screen { s16 x, y; exact at; };
static on_screen seen_at(s32 x, s32 y, s32 z) {
    svec v = {(s16)x, (s16)y, (s16)z, 0};
    u32 at, flag;
    s32 fade;
    SetTransMatrix(view);
    SetRotMatrix(view);
    RotTransPers(&v, &at, &fade, &flag);
    return {(s16)at, (s16)(at >> 16), last_points[2]};
}
static void blend_so(s32 how) { packet *q = new_packet(); SetDrawTPage(q, 1, 0, GetTPage(1, how, 0, 0)); link_in(drawing->order[2], q); }
static void draw_water(on_screen from, s16 bottom, u8 green, u8 blue) {         // to the right edge of the picture
    enum { RIGHT_EDGE = 368 };
    flat_quad *q = (flat_quad *)new_packet();
    q->length = 5;
    q->code = 0x28;
    SetSemiTrans((packet *)q, 1);
    q->r = 0;
    q->g = green;
    q->b = blue;
    q->x0 = q->x2 = from.x < 0 ? 0 : from.x;
    q->y0 = q->y1 = from.y < 0 ? 0 : from.y;
    q->x1 = q->x3 = RIGHT_EDGE;
    q->y2 = q->y3 = bottom;
    note_packet(q, IN_WORLD);                                   // in a wide view it begins and ends farther out
    exact upper = from.at, lower = from.at;
    if (upper.x < -64) upper.x = lower.x = -64;
    if (upper.y < 0) upper.y = 0;
    lower.y = bottom;
    note_corner(&q->x0, upper);
    note_corner(&q->x2, lower);
    upper.x = lower.x = RIGHT_EDGE + 64;
    note_corner(&q->x1, upper);
    note_corner(&q->x3, lower);
    link_in(drawing->order[2], q);
}
static on_screen corner_of(const spot &s) { return seen_at(s.x - (s.w >> 1), s.y - s.h, s.z); }
static bool stands_on(const platform &f) {
    s32 x = hero_obj->x >> 8;
    return hero_obj->y >> 8 == f.y && x >= f.x + f.points[0].x && f.x + f.points[1].x >= x;
}
// What is left of the splashes that rafts once made: where the last would be
static void no_splash(s32 x, s32 y) {
    self->a4 = 32;
    self->a2 = 0;
    self->a3 = 9;
    self->a6 = 20;
    self->a1 = (y << 8) - 0x1000;
    self->a0 = x << 8;
}
TRY_WITH(loudness_of_pool, 1, guest_of(&places[any(place_count)]))
TRY_WHEN(loudness_of_pool, in_water_level())
PORT(water, 80137070) s32 loudness_of_pool(const obj *o, const spot *s) {       // for him: less the farther he is, none below its surface
    enum { ALL = 127, HEARD = 1016 };
    if (is_within(o, s)) return ALL;
    s32 x = o->x >> 8, y = o->y >> 8, left = s->x - (s->w >> 1), right = s->x + (s->w >> 1), top = s->y - s->h;
    if (top < y) return 0;
    s32 away = top - y;
    if ((x < left || right < x) && top - HEARD < y) away = x < left ? left - x : x - right;
    else if (!away) return 0;
    s32 loud = ALL - (away >> 3);
    return loud < 0 ? 0 : loud;
}
struct pool {
    s32 which;
    mesh *water;
    spot *place;
    s32 *does;
    s32 step, highest, lowest;                                  // y: whole dots
    s32 is;                                                     // 1: full, -1: empty, 0: between
    bool is_heard;
    s32 loud;
    on_stack<request> how;
};
static void be_heard(pool &p) {
    enum { WATERFALL = 0xee, FLOWS = 0xf2, PLAYS = 3, KEPT = 16 };
    s32 kept = p.which + KEPT;
    if ((*p.does & RISES || p.is >= 0) && (p.loud = loudness_of_pool(hero_obj, p.place)) > 0) {
        p.is_heard = true;
        if (tune_state(0xa2) != PLAYS) play_kept_sound(WATERFALL, kept, 0x40, p.how);
        p.how->loud = 127;
        change_tune(kept, (request *)p.how);
    } else if (p.is_heard) {
        p.how->loud = p.loud;
        change_tune(kept, (request *)p.how);
        p.loud = loudness_of_pool(hero_obj, p.place);
        if (p.loud > 0 && p.is >= 0) return;
        p.is_heard = false;
        stop_sound(WATERFALL);
        if (p.is < 0) stop_sound(FLOWS);
    }
}
static void rise_or_fall(pool &p) {
    enum { FLOWS = 0xf2, PLAYS = 3, KEPT = 16 };
    spot &s = *p.place;
    if (*p.does & RISES) {
        if (end_sound(FLOWS) != PLAYS) play_kept_sound(FLOWS, p.which + KEPT, 0, p.how);
        s.h += p.step;
        p.is = 0;
        if (s.y - s.h < p.highest) { s.h -= p.step; p.is = 1; *p.does &= ~RISES; }
    } else if (*p.does & FALLS_) {
        s.h -= p.step;
        p.is = 0;
        if (p.lowest < s.y - s.h) { s.h += p.step; p.is = -1; *p.does &= ~FALLS_; }
    }
}
// What drifts on it: two pieces, and a floor with a wall. more[7]: which
enum { FLOATS = -1, FLOATS_TO_LEFT = -2, DRIFTS = 400, ABOVE = 32 };
static void drift(const pool &p, s32 &by) {
    const spot &s = *p.place;
    s32 y = s.y - s.h - ABOVE;
    if (s.more[0]) {
        s32 *t = meshes[s.more[0]].place.t;
        if (p.is > 0) {
            t[0] += by;
            bool too_far = s.x + DRIFTS < t[0];
            if (s.more[7] != FLOATS_TO_LEFT) too_far |= t[0] < s.x - DRIFTS;
            else if (t[0] < s.x - DRIFTS) by = 0;               // there it stays
            if (too_far) { by = -by; t[0] += 2 * by; }
        }
        t[1] = y;
    }
    if (s.more[1]) {
        s32 *t = meshes[s.more[1]].place.t;
        if (p.is > 0) t[0] = meshes[s.more[0]].place.t[0];
        t[1] = y;
    }
}
static void carry_him(const pool &p, s32 by, s32 floor, s32 its_wall, s32 half, bool splashes) {
    enum { VIEW_ABOVE = 0x8000, WALL_BELOW = 136, DEEP = 40 };
    const spot &s = *p.place;
    platform &f = floors[floor];
    if (p.is > 0) {
        f.x = walls[its_wall].x = meshes[s.more[0]].place.t[0];
        if (stands_on(f)) hero_obj->x += by << 8;
    }
    if (stands_on(f)) eye.top = eye.bottom = (f.y << 8) - VIEW_ABOVE;
    f.y = s.y - s.h - ABOVE;
    walls[its_wall].y = s.y - s.h + WALL_BELOW;
    if (!place_is_out_of_view(f.x, f.y, f.z) && splashes) no_splash(f.x - half, f.y + DEEP);
}
NOT_TRIED(water, 80132fa4, it never ends)
PORT(water, 80132fa4) void work_pool(void) {                    // a process: a0 which, a1 its surface, a2 its place, a3 what it does
    enum { EMPTY_ONE = 32, OUT_OF_THE_WAY = -128000, AT_LEFT_END = 402 };
    const s32 *heights = table<s32>(0x801374a0);
    pool p = {};
    p.which = self->a0;
    sleep(4);
    p.water = &meshes[self->a1];
    p.place = &places[self->a2];
    p.does = at_address<s32>(self->a3);
    spot &s = *p.place;
    p.highest = s.y - heights[p.which];
    p.lowest = s.y - EMPTY_ONE;
    p.step = p.which == 2 ? 2 : 4;
    bool wave_was_there = stage == 4 || stage == 5;             // then the first is empty, and the second full
    if (wave_was_there) gates[SECOND] = GO;
    bool full = p.which == 0 ? !wave_was_there : p.which == 1 ? wave_was_there : stage == 3;
    p.is = full ? 1 : -1;
    s.h = full ? heights[p.which] : (s32)EMPTY_ONE;
    s32 by = 2;
    if (stage == 3 && p.which == 2) { by = 0; meshes[s.more[0]].place.t[0] = s.x - AT_LEFT_END; }
    for (s32 turn = 0;; sleep(2)) {
        if (p.is < 0) turn = 1;
        turn++;
        be_heard(p);
        rise_or_fall(p);
        p.water->place.t[1] = p.is == -1 ? (s32)OUT_OF_THE_WAY : s.y - s.h;
        drift(p, by);
        if (s.more[7] == FLOATS) carry_him(p, by, 35, 69, 96, !(turn & 15));
        if (s.more[7] == FLOATS_TO_LEFT) carry_him(p, by, 36, 70, 108, !(turn & 15));
        if (*p.does & IS_SEEN) {
            blend_so(blending);
            s32 deep = absolute(((scene_has_camera ? eye.y : hero_obj->y) >> 8) - s.y), light = ((s.h - deep) << 8) / s.h;
            draw_water(corner_of(s), 240, (light * 25 >> 8) + 75, (light * 29 >> 8) + 87);
            blend_so(0);
            *p.does &= ~IS_SEEN;
        }
    }
}
struct bubble { svec at; s32 unused; };
NOT_TRIED(water, 80133cb0, it never ends)
PORT(water, 80133cb0) void whirl_in_pool(void) {                // small squares rise in spirals where he is
    enum { ALL = 40, ROOM = 41, COLOURS = 0x4208, NOT_THERE = 3000, WIDE = 512, SIZE = 9, TURNS = 112 };
    face *quads = at_address<face>(take_memory(ROOM * sizeof(face)));
    lights *light = at_address<lights>(take_memory(ROOM * sizeof(lights)));
    svec *at = at_address<svec>(take_memory(ROOM * sizeof(svec))), *speed = at_address<svec>(take_memory(ROOM * sizeof(svec)));
    s16 *angle = at_address<s16>(take_memory(ROOM * sizeof(s16))), *far_ = at_address<s16>(take_memory(ROOM * sizeof(s16)));
    do sleep(30); while (!near_pool);
    s16 palette = new_palette(U32(OWN) + COLOURS, 256);
    s16 slot = reserve_slot(32, 32);
    if (slot < 0) leave();
    SetRotMatrix(view);
    SetTransMatrix(view);
    in_frame<mesh, 184, 24> m;
    memset(m.there, 0, sizeof(mesh));
    m->count = ALL;
    m->colours = light;
    m->faces = quads;
    RotMatrixYXZ(table<svec>(0x801374ac), &m->place);
    m->place.t[0] = near_pool->x;
    m->place.t[1] = near_pool->y;
    m->place.t[2] = 0;
    for (s32 n = 0; n < ALL; n++) {
        u8 *c = (u8 *)light[n].at;
        for (int i = 0; i < 16; i++) if (i % 4 != 3) c[i] = 128;
        c[3] = 0x3e;
        quads[n].at[2].w = 0;
        quads[n].at[3].w = SIZE;
        quads[n].uv3 = SIZE | SIZE << 8;
        quads[n].uv2 = SIZE << 8;
        quads[n].at[0].w = slot;
        quads[n].at[1].w = palette - 128;
    }
    obj *o = new_blank();
    o->pic = &o->own;
    self->me = o;
    o->palette = palette - 128;
    o->flags = 0x40;
    o->look = SHOWN_ANYWHERE | HIDDEN | SHOWN;
    o->slot = slot;
    o->file.at = U32(OWN);
    m->band = 4;
    start_script(1);
    insert(o, &scene);
    sleep(2);
    o->file.at = guest_of(m.there);
    o->flags = 0x80;
    auto somewhere = [](svec &v) { v.x = give_or_take(WIDE); v.y = NOT_THERE; v.z = give_or_take(WIDE); };
    for (s32 n = 0; n < ALL; n++) { somewhere(at[n]); speed[n].x = speed[n].y = speed[n].z = 0; }
    for (s32 turn = 0;; sleep(2)) {
        const spot &s = *near_pool;
        m->place.t[0] = s.x;
        m->place.t[1] = s.y;
        s32 highest = ALL - s.h;
        if ((turn++ & 3) == 3) for (s32 n = 0; n < ALL; n++) {  // another one begins
            if (at[n].y != NOT_THERE) continue;
            at[n].y = 0;
            angle[n] = angle_to(at[n].x, at[n].z);
            far_[n] = SquareRoot0(at[n].x * at[n].x + at[n].z * at[n].z);
            break;
        }
        for (s32 n = 0; n < ALL; n++) {
            svec &v = at[n];
            if (v.y == NOT_THERE) continue;
            if (v.y < highest) { speed[n].y = 0; somewhere(v); continue; }
            v.x = rcos(angle[n]) * far_[n] >> 12;
            v.z = rsin(angle[n]) * far_[n] >> 12;
            angle[n] += TURNS;
            s32 wide = (s.w >> 1) * (-v.y * 256 / s.h) >> 8;    // as high as it is
            if (wide >= far_[n]) far_[n] = wide;
            else if ((far_[n] -= 8) < 0) far_[n] = 0;
            v.y += speed[n].y;
            if ((turn & 15) == 15) speed[n].y -= 2;
        }
        for (s32 n = 0; n < ALL; n++) {
            const svec &v = at[n];
            for (int i = 0; i < 4; i++) {
                svec &corner = quads[n].at[i];
                corner.x = v.x + (i == 1 || i == 2 ? SIZE : 0);
                corner.y = v.y + (i >= 2 ? SIZE : 0);
                corner.z = v.z;
            }
        }
    }
}
NOT_TRIED(water, 80132d84, it never ends)
PORT(water, 80132d84) void move_raft(void) {                    // to and fro over a pool that never changes
    enum { FLOOR = 28, ITS_WALL = 41, HALF = 108, END = 2184, DEEP = 40, DEEPER = 64 };
    TABLE(s16, raft, 0x80137184, 2);                            // pieces
    play_sound(0xe4, 0, 0);
    for (s32 off = 0, by = 4, turn = 1;; turn++, sleep(2)) {
        platform &f = floors[FLOOR];
        bool carries = stands_on(f);
        if (carries) hero_obj->x += by << 8;
        if (!place_is_out_of_view(f.x, f.y, f.z) && !(turn & 15)) no_splash(f.x + by - HALF, f.y + (carries ? DEEPER : DEEP));
        mesh &m = meshes[raft[0]];
        s32 x = *(s32 *)m.f0c + off;
        off += by;
        meshes[raft[1]].place.t[0] = m.place.t[0] = f.x = walls[ITS_WALL].x = x;
        if ((u32)off > END) { by = -by; off += by; }
    }
}

// ---- the wall breaks, and a wave comes ---------------------------------------------------------------------------------------------
static void shake_ground(s32 times, s32 strength) { self->a8 = times; self->a9 = strength; spawn(ANYBODY, shake_by); }
static void rain_at(s32 left, s32 right, s32 y, s32 drops, s32 kind) {
    self->a0 = left << 8;
    self->a1 = right << 8;
    self->a2 = (y + 48) << 8;
    self->a3 = (y + 60) << 8;
    self->a4 = 0;
    self->a5 = drops;
    self->a6 = kind;
    spawn(ANYBODY, rain_splinters);
}
enum { FIRST_PICTURE = 885, PICTURES = 5 };
static s32 draw_wave_front(const spot &s, const texture &t, u8 across, u8 down, s32 palette) {                // how wide it is
    enum { SLANTS = 640 };
    packet *q = new_packet();
    q->length = 12;
    q->code = 0x3c;
    SetSemiTrans(q, 1);
    q->page = t.page;
    q->u0 = q->u2 = t.u;
    q->u1 = q->u3 = across + t.u;
    q->v0 = q->v1 = t.v;
    q->v2 = q->v3 = down + t.v;
    q->clut = palettes[palette].clut;
    q->r0 = q->g0 = q->b0 = q->r1 = q->g1 = q->b1 = q->r2 = q->g2 = q->b2 = q->r3 = q->g3 = q->b3 = 128;
    on_screen upper = seen_at(s.x - (s.w >> 1), s.y - s.h, 0), lower = seen_at(s.x - (s.w >> 1) - SLANTS, s.y, 0);
    q->x1 = q->x3 = upper.x;
    q->y0 = q->y1 = upper.y;
    q->x0 = q->x2 = lower.x;
    q->y2 = q->y3 = lower.y;
    note_packet(q, IN_WORLD);
    note_corner(&q->x0, {lower.at.x, upper.at.y, upper.at.z});
    note_corner(&q->x1, upper.at);
    note_corner(&q->x2, lower.at);
    note_corner(&q->x3, {upper.at.x, lower.at.y, lower.at.z});
    link_in(drawing->order[2], q);
    return q->x1 - q->x0;
}
NOT_TRIED(water, 801342dc, it waits for the hero)
PORT(water, 801342dc) void send_wave(void) {
    enum { COLOURS = 0x422c, BROKEN_WALL = 840, GREEN = 48, BLUE = 55, SPRAY_AT = 228, FALLS_AT = 70, ROARS_AT = 80, DEAD_AT = 91, REACHES = 0x800, GOES_TO = 0x9a0,
        HOLE = 56, FILM = 27 };
    if (stage >= 4) { places[74].there = places[6].there = 0; leave(); }
    do sleep(2); while (!wall_breaks);
    s32 palette = new_palette(U32(OWN) + COLOURS, 256);
    spot &s = places[CEILING_OF_WAVE];
    s32 first_x = s.x;
    u8 across = *(const u8 *)&textures[FIRST_PICTURE].w * 2 - 1, down = *(const u8 *)&textures[FIRST_PICTURE].h - 1;
    obj *o = new_blank();                                       // it is not seen. Its script brings the pictures into place
    o->pic = &o->own;
    insert(o, &scene);
    self->me = o;
    o->palette = -128;
    o->flags = 0x40;
    o->look = SHOWN_ANYWHERE | HIDDEN | SHOWN;
    o->file.at = U32(OWN);
    o->slot = FIRST_PICTURE;
    start_script(2);
    do sleep(2); while (!wall_breaks);
    shake_ground(20, 1);
    play_sound(0xec, 0, 0x7f);
    wave |= IT_COMES;
    for (s32 n = 0; n < 90; n++) {                              // stones come out of the wall
        const s32 *at = meshes[BROKEN_WALL].place.t;
        self->a4 = 32;
        self->a0 = (at[0] - dice(56)) << 8;
        self->a1 = (at[1] - give_or_take(150)) << 8;
        self->a2 = 0;
        self->a3 = 9;
        bool big = chance(750) == YES;
        play_sound(big ? 0xc7 : 0xc8, 0, side_of_x(self->a0));
        self->a6 = big ? 20 : 21;
        spawn(ANYBODY, show_splinters);
        if (n == 50) gates[WALL] = GO;
        sleep(2);
    }
    gates[DAM] = GO;
    sleep(2);
    spray_cloud.chance = 7;
    spray_cloud.x = s.x;
    spray_cloud.z = 0;
    spray_cloud.y = s.y - SPRAY_AT;
    play_sound(0xea, 0, STILL);
    bool has_fallen = false;
    s32 shown = 0, wide = 0;
    for (s32 step = 1, turn = 0;; step++) {
        if (step == FALLS_AT) make_do(AT(lie_for_good), hero);
        if (step == ROARS_AT) play_sound(0x112, 0, 0x40);
        if (step >= DEAD_AT) {
            step = -5000;
            set_may(hero->me, NOTHING);
            busy = 1;
            spawn(ANYBODY, lose_life);
        }
        hero_obj->flags |= IN_WATER;
        blend_so(blending);
        draw_water(seen_at(s.x - (s.w >> 1), s.y - s.h, 0), seen_at(s.x - (s.w >> 1), s.y, 0).y, GREEN, BLUE);
        if (first_x - REACHES < s.x) {
            wide = draw_wave_front(s, textures[FIRST_PICTURE + shown], across, down, palette);
            if (!(turn & 1)) {
                shown = shown + 1 < PICTURES ? shown + 1 : 0;
                play(o);
                o->slot = FIRST_PICTURE + shown;
            }
            turn++;
        } else if (!has_fallen) {
            s.x -= wide;
            has_fallen = true;
            rain_at(s.x, s.x - 4, s.y, 12, 20);
        }
        blend_so(0);
        if (s.x - 32 >= first_x - GOES_TO) s.x -= 32;
        sleep(2);
        if (wave & HE_ESCAPES) break;
    }
    spray_cloud.time = 0;
    const wall &hole = walls[HOLE];
    rain_at(hole.x - 128, hole.x - 124, hole.y, 7, 20);
    sleep(2);
    rain_at(hole.x - 128, hole.x - 124, hole.y, 3, 21);
    while (!hero->on_rope) sleep(2);
    sleep(12);
    stage = 4;
    keeps_health = 1;
    S16(0x800d81d0) = hero->health;
    film_and_on(FILM);
    leave();
}

// ---- gates -----------------------------------------------------------------------------------------------------------------------------------------
static void move_gate(proc *gate, s32 which, s32 to, s32 speed, bool up) {
    self->a0 = guest_of(gate);
    self->a1 = self->a2 = to;
    self->a3 = speed;
    self->a4 = guest_of(&gates[which]);
    gates[which] = GOES;
    spawn(!up && which == WALL ? 0x4a : (u16)ANYBODY, up ? go_up_and_down : go_down_and_up);
}
static void till_there(s32 which) { while (gates[which]) sleep(2); }
NOT_TRIED(water, 8013517c, it never ends)
PORT(water, 8013517c) void work_gates(void) {                   // a process: a0 lists of what moves together
    enum { UP = -256, HIGHER = -384, OUT_OF_THE_WAY = 3000, ABIT_MORE = 300, POOL_VIEW = 94, POOL_X = -0xd1622, POOL_Y = 0x283d00 };
    enum { OLD_WALL, OLD_DAM, NEW_WALL, SECOND_GATE, THIRD_GATE, EXIT_GATE, GROUPS };
    struct group { u32 pieces, floors, walls; };
    ptr<proc> all[GROUPS] = {};
    s32 n = 0;
    for (const group *g = at_address<group>(self->a0); g->pieces; g++) {
        self->a0 = self->a1 = self->a2 = 0;
        self->a3 = g->pieces;
        self->a4 = g->floors;
        self->a5 = g->walls;
        self->a6 = -3;
        all[n++] = spawn(ANYBODY, move_together);
    }
    auto noise = [] { play_sound(0xe8, 0, STILL); };
    if (stage < 4) move_gate(all[OLD_WALL], WALL, UP, 6, true);
    till_there(WALL);
    move_gate(all[NEW_WALL], WALL, UP, 6, true);
    till_there(WALL);
    if (stage < 4) all[OLD_WALL]->a1 -= ABIT_MORE;
    for (;; sleep(2)) {
        if (gates[WALL] == GO && stage < 4) {
            all[OLD_WALL]->a1 += ABIT_MORE;
            sleep(45);
            move_gate(all[OLD_WALL], WALL, 0, 3, false);
            noise();
        }
        if (gates[DAM] == GO) { move_gate(all[OLD_DAM], DAM, UP, 4, true); noise(); }
        if (gates[SECOND] == GO) {
            second_is_open = 1;
            move_gate(all[SECOND_GATE], SECOND, UP, 4, true);
            noise();
            till_there(SECOND);
            all[SECOND_GATE]->a1 -= OUT_OF_THE_WAY;
            sleep(240);
            if (!second_key) {                                  // it shuts again
                all[SECOND_GATE]->a1 += OUT_OF_THE_WAY;
                sleep(2);
                move_gate(all[SECOND_GATE], SECOND, 0, 4, false);
                noise();
                till_there(SECOND);
                second_is_open = 0;
            }
        }
        if (gates[THIRD] == GO) {                               // the camera shows the water going down
            gates[THIRD] = GOES;
            pools[1] |= FALLS_;
            sleep(12);
            stop_hero();
            sleep(240);
            places[POOL_VIEW].there = 0;
            s32 x = eye.x, y = eye.y;
            scene_has_camera = 1;
            hold_view(POOL_X, POOL_Y);
            while (pools[1] & MOVES) { pools[1] |= IS_SEEN; sleep(2); }
            scene_has_camera = 0;
            S16(0x800d81d2) = S16(0x800d81d4) = 0;
            hero_waits = 0;
            places[POOL_VIEW].there = 1;
            eye.limited = eye.f34 = 0;
            put_view(x, y);
            while (pools[1]) sleep(2);
            move_gate(all[THIRD_GATE], THIRD, UP, 4, true);
            noise();
            till_there(THIRD);
            all[THIRD_GATE]->a1 -= OUT_OF_THE_WAY;
        }
        if (gates[EXIT] == GO) {
            move_gate(all[EXIT_GATE], EXIT, HIGHER, 8, true);
            noise();
            till_there(EXIT);
            while (!he_is_in_exit) sleep(2);
            move_gate(all[EXIT_GATE], EXIT, 0, 8, false);
            noise();
            till_there(EXIT);
            self->a0 = 1;
            keeps_health = 1;
            stage++;
            S16(0x800d81d0) = hero->health;
            next_stage();
            send(hero, AT(hero_control));
        }
    }
}
NOT_TRIED(water, 801359c8, it never ends)
PORT(water, 801359c8) void change_order_at_fall(void) {         // who is behind the waterfall is not drawn before it
    enum { BEHIND = 3, BEFORE = 14 };
    const s16 *pieces = table<s16>(0x80137190);
    for (s32 seen = behind_fall;; sleep(2)) {
        if (behind_fall == seen) continue;
        for (const s16 *n = pieces; *n >= 0; n++) meshes[*n].band = behind_fall ? BEHIND : BEFORE;
        seen = behind_fall;
    }
}

// ---- eels ------------------------------------------------------------------------------------------------------------------------------------------
static void colour_eel(bool bites) {
    obj *o = self->me;
    for (int n = 0; n < 4; n++) { o->r[n] = o->g[n] = bites ? 128 : 32; o->b[n] = bites ? 128 : 64; }
    if (!bites) o->g[0] = 128;
}
NOT_TRIED(water, 80135adc, it never ends)
PORT(water, 80135adc) void swim_as_eel(void) {                  // a process: a0 its place, a1 how far it swims, a2 where it is seen from, a3 its slot
    enum { COLOURS = 0x4270, SCRIPT = 22, SWIMS = 22, BITES, HURTS_AFTER = 4, PAUSE = 60 };
    spot &s = places[self->a0];
    s32 left = s.x - self->a1, right = s.x + self->a1, seen_from = self->a2;
    u16 hurt = 32;
    s16 palette = share_palette(U32(OWN) + COLOURS, 256, 0);
    if (palette < 0) leave();
    s32 *file = at_address<s32>(U32(OWN)), slot = self->a3;
    new_object(file + SCRIPT, 0, file, 1);
    obj *o = self->me;
    if (!o) leave();
    o->slot = slot;
    o->x = s.x << 8;
    o->y = s.y << 8;
    o->z = 0;
    o->flags = 0x40;
    o->look = SEE_THROUGH | SHOWN;
    o->palette = palette - 128;
    o->height = 12;
    o->depth = fighters_depth;
    u8 kept = o->g[3];
    colour_eel(false);
    o->g[3] = kept;
    self->script.at = U32(OWN) + file[SCRIPT];
    insert(o, &scene);
    play(o);
    sleep(1);
    s32 by = 16, hero_is_safe = 0, foe_is_safe = 0, bites_for = 0;
    bool bites = false;
    auto bite = [&](proc *p, s32 &is_safe) {
        bites = false;
        bites_for = 0;
        take_health(p, &hurt);
        if (p == at_address<proc>(hero.at)) set_may(hero->me, NOTHING);
        play_sound(0xe7, 0, STILL);
        s32 n = dice(2) + 0x10d;
        play_sound(n, 0, side_of_x(p->me->x));
        make_do(AT(be_let_go), p);
        self->a0 = 6;
        self->a1 = p->me.at;
        spawn(ANYBODY, flash_from_eel);
        start_script(SWIMS);
        colour_eel(false);
        is_safe = PAUSE;
    };
    for (s32 turn = 0;; turn++) {
        if (--hero_is_safe < 0) hero_is_safe = 0;
        if (--foe_is_safe < 0) foe_is_safe = 0;
        bool at_hero = is_within(hero_obj, &s) && !hero_is_safe;
        proc *p = at_hero ? nullptr : find_process(2, 0xffff);
        bool at_foe = p && is_within(p->me, &s) && !foe_is_safe;
        if (at_hero || at_foe) {
            if (!bites) { colour_eel(true); start_script(BITES); bites_for = 0; }
            bites_for++;
            bites = true;
        } else {
            if (bites) { bites_for = 0; colour_eel(false); start_script(SWIMS); }
            bites = false;
            s.x += by;
            if (right < s.x || s.x < left) { by = -by; s.x += by; }
            if (by > 0) o->flags &= ~MIRRORED; else o->flags |= MIRRORED;
        }
        o->x = s.x << 8;
        if (at_hero && bites_for >= HURTS_AFTER && hero->health) bite(hero, hero_is_safe);
        if (at_foe && bites_for >= HURTS_AFTER && p->health) bite(p, foe_is_safe);
        sleep(2);
        if (is_within(hero_obj, &places[seen_from]) && turn & 1) play(o);
    }
}
TRY_WHEN(flash_from_eel, in_water_level() && has_file(OWN) && (self->a0 = any(4), self->a1 = hero_obj.at, true))
PORT(water, 80136750) void flash_from_eel(void) { flash_in(0x4294, 0x4318); }

// ---- who is in the water ----------------------------------------------------------------------------------------------------------------------
static void splinters(s32 x, s32 y, s32 pictures, s32 kind) {
    self->a0 = x;
    self->a1 = y;
    self->a2 = 0;
    self->a3 = pictures;
    self->a4 = 32;
    self->a6 = kind;
    spawn(ANYBODY, show_splinters);
}
static const spot *water_around(obj *o, s32 lower) {      // the place, if his feet are in it
    enum { WATER_IS = 0x8050 };
    for (s32 n = 0; n < place_count; n++) {
        const spot &s = places[n];
        if ((s.kind & 0xfff0) == WATER_IS && is_within(o, &s) && s.there && is_as_high_as(bottom_edge(o) - lower, &s)) return &s;
    }
    return nullptr;
}
NOT_TRIED(water, 80136f44, it never ends)
PORT(water, 80136f44) void watch_foe_in_water(void) {
    for (;; sleep(4)) {
        proc *p = find_process(2, 0xffff);
        if (!p) continue;
        p->me->flags &= ~IN_WATER;
        if (water_around(p->me, 0x10800)) { p->me->fec = 10; p->me->flags |= IN_WATER; }
    }
}
static void splash_in(const obj *o, s32 line) {                 // four at once
    s32 x = o->x + (o->speed >> 7) + (o->speed >> 8), up = 0, aside = 0;
    play_sound(0xdd, 0, STILL);
    for (int n = 0; n < 4; n++) {
        splinters(x + aside, line + up, 6, 20);
        up = -((dice(30) + 16) << 8);
        aside = give_or_take(70) << 8;
    }
}
static void splash_on(const proc *p, const obj *o, s32 line, s32 top) {          // at every other step
    enum { RUNS = 0x30e, BEFORE_HIM = 0x1200 };
    s32 x = o->x + (o->speed >> 7) + (o->speed >> 8) + (o->flags & MIRRORED ? -BEFORE_HIM : BEFORE_HIM);
    if (p->action == RUNS) {
        splinters(x, line, 8, 20);
        play_sound(0xdd, 0, STILL);
        splinters(x + 0x2000, (top - 20) << 8, 6, 21);
        play_sound(0xde, 0, STILL);
        splinters(x - 0x2000, (top - 20) << 8, 6, 21);
    } else {
        splinters(x, line, 9, 21);
        play_sound(0xdf, 0, STILL);
        sleep(2);
        splinters(x + 0x1800, (top - 10) << 8, 9, 21);
        sleep(2);
        splinters(x - 0x1800, (top - 10) << 8, 9, 21);
    }
}
NOT_TRIED(water, 8013628c, it never ends)
PORT(water, 8013628c) void splash_about(void) {                 // a process: a0 an object and a1 whose it is, or 0: for the first foe
    enum { HIS_HEIGHT = 0x10800, STEP = 11 };
    obj *o = at_address<obj>(self->a0);
    proc *p = at_address<proc>(self->a1);
    for (;; sleep(2)) {
        while (!self->a0 && !(p = find_process(2, 0xffff))) sleep(4);
        s32 top = surface;
        if (!self->a0) {                                        // only until he splashes, for that writes there
            o = p->me;
            o->flags &= ~IN_WATER;
            if (const spot *s = water_around(o, 0x12600)) { o->flags |= IN_WATER; o->fec = 10; top = s->y - s->h; }
        }
        if (!(o->flags & IN_WATER)) continue;
        o->fall >>= 2;
        const s32 line = top << 8;
        for (s32 since = -1; o->flags & IN_WATER; since++) {
            if (since >= STEP && o->speed) {
                since = 0;
                if (line >= top_edge(o) - HIS_HEIGHT) splash_on(p, o, line, top);
            } else if (since == -1 && line >= top_edge(o) - HIS_HEIGHT) splash_in(o, line);
            sleep(2);
        }
    }
}
NOT_TRIED(water, 80136bc8, it never ends)
PORT(water, 80136bc8) void float_away(void) {
    enum { DROWNED = 0x50a };
    set_may(self->me, NOTHING);
    hero_obj->look = (hero_obj->look | 0x4000) & ~HAS_SHADOW;
    self->action = DROWNED;
    busy = 1;
    ((s16 *)&hero_obj->turn_z)[1] = 1024;
    if (hero_obj->flags & MIRRORED) { hero_obj->flags ^= MIRRORED | UPSIDE_DOWN; hero_obj->off_y = -210; }
    set_script(1, 8);
    set_rate(4);
    for (;;) { animate(); sleep(1); }
}
static bool is_under_water(void) { return hero_obj->flags & IN_WATER && surface << 8 < top_edge(hero_obj) - 0x14000; }
static void drift_round(void) {                                 // he goes round in the pool until the film comes
    enum { ROUND = 428, HALF_TURN = 0x800, TURNS = 128, FILM = 3 };
    const s32 middle = water_x << 8;
    S16(0x800d830a) = 1;
    s32 y = hero_obj->y - 0x6c00, x = hero_obj->x >> 8;
    s32 away = absolute(water_x - x), angle = water_x >= x ? HALF_TURN : 0;
    send(hero, AT(float_away));
    hero_obj->y = y;
    for (s32 &p : pools) p &= ~FALLS_;
    for (s32 wait = 0;; sleep(2)) {
        eye.calm_x = 0x400;
        s32 half_way = water_floor - ((water_floor - surface) >> 1);
        hero_obj->fall = -1;
        hero_obj->gravity = 0;
        y = hero_obj->y >> 8;
        if (half_way < y) y -= 4;
        if (y < half_way) y += 4;
        hero_obj->y = y << 8;
        hero_obj->x = (rcos(angle) * away >> 4) + middle;
        hero_obj->z = rsin(angle) * away >> 4;
        angle += TURNS;
        if (away < ROUND) away += 4;
        if (away > ROUND) away -= 4;
        if (absolute(away - ROUND) < 4) away = ROUND;
        if (wait-- < 0) { film_and_on(FILM); wait = 5000; }
    }
}
NOT_TRIED(water, 801368d8, it can be the end of the hero)
PORT(water, 801368d8) void watch_him_drown(void) {
    enum { LONG_ENOUGH = 7 };
    for (;; sleep(2)) {
        if (!is_under_water()) continue;
        for (s32 n = 0; is_under_water() && hero->health; n++) { if (n >= LONG_ENOUGH) drift_round(); sleep(2); }
    }
}
