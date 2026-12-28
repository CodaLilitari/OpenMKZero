// What moves in a level by itself: pieces that follow a recorded way, pictures that change, platforms, and
// the camera when something holds it or the ground shakes.
#include "level.h"
#include "play.h"

// ---- pieces on a recorded way -------------------------------------------------------------------------------------
static const matrix *way_of(const mesh &m) { return (const matrix *)(u8 *)m.frames; }

static u32 moving_piece(void) {                                 // for the trials
    for (int i = 0; i < 1000; i++) { u32 n = any(mesh_count); if (meshes[n].frame_count > 1) return n; }
    return 0;
}
static bool any_moves(void) { return meshes[moving_piece()].frame_count > 1; }
TRY_WHEN(move_piece, any_moves())
TRY_WITH(move_piece, 0, moving_piece())
PORT(800540d4) s32 move_piece(s32 n) {                          // to its next place. The first one is only where it starts
    mesh &m = meshes[n];
    s32 now = m.f44 + 1;
    if (now >= m.frame_count) now = 1;
    m.f44 = now;
    m.place = way_of(m)[now];
    return now;
}
TRY_WHEN(move_piece_back, any_moves())
TRY_WITH(move_piece_back, 0, moving_piece())
PORT(80054298) s32 move_piece_back(s32 n) {
    mesh &m = meshes[n];
    s32 now = m.f44 - 1;
    if (now <= 0) now = m.frame_count - 1;
    m.f44 = now;
    m.place = way_of(m)[now];
    return now;
}
// The same the way another piece goes, from where this one stands
static s32 follow_piece(s32 n, s32 like, s32 now) {
    mesh &m = meshes[n];
    const matrix *way = way_of(meshes[like]);
    m.f44 = now;
    s32 from[3];
    memcpy(from, m.f0c, sizeof from);
    m.place = way[now];
    if (n != like) for (int i = 0; i < 3; i++) m.place.t[i] -= way[1].t[i] - from[i];
    return now;
}
TRY_WHEN(move_piece_like, any_moves())
TRY_WITH(move_piece_like, 0, moving_piece())
TRY_WITH(move_piece_like, 1, moving_piece())
PORT(80054180) s32 move_piece_like(s32 n, s32 like) {
    s32 now = meshes[n].f44 + 1;
    return follow_piece(n, like, now >= meshes[like].frame_count ? 1 : now);
}
TRY_WHEN(move_piece_back_like, any_moves())
TRY_WITH(move_piece_back_like, 0, moving_piece())
TRY_WITH(move_piece_back_like, 1, moving_piece())
PORT(80054348) s32 move_piece_back_like(s32 n, s32 like) {
    s32 now = meshes[n].f44 - 1;
    return follow_piece(n, like, now <= 0 ? meshes[like].frame_count - 1 : now);
}
static bool has_piece(void) { self->a8 = any(mesh_count); return true; }
TRY_WHEN(keep_moving, has_piece())
PORT(80053f6c) void keep_moving(void) {                         // a process: a8 is the piece
    s32 n = self->a8, count = meshes[n].frame_count;
    if (count < 2) leave();
    for (;;)
        for (s32 now = 1; now < count; now++) {
            meshes[n].place = way_of(meshes[n])[now];
            sleep(2);
        }
}

// ---- pictures that change ----------------------------------------------------------------------------------------------
struct moving_image { s32 short_ones; s16 w, h, slot, f0a; u8 image[1]; };      // see screen.cpp
static const moving_image *image_after(const moving_image *m) {
    s32 bytes = (m->short_ones ? m->w >> 1 : m->w) * m->h;
    return (const moving_image *)(m->image + (bytes & ~1) + (bytes & (m->short_ones ? 1 : 3) ? 2 : 0));
}
// Starts a process for every picture of the level, with its images: each level says which. All but the first are
// told of one image too many.
NOT_TRIED(80053b20, its files belong to a level. port.py compare goes through it)
PORT(80053b20) void start_moving_images(s16 which) {
    struct starter { addr func; s32 a0, a1, a2; };
    s32 total = *at_address<s32>(U32(0x800d8210)), seen = 1;
    const moving_image *first = at_address<moving_image>(U32(0x800d8164)), *m = image_after(first);
    s32 slot = first->slot;
    for (s32 n = 0;; n++) {
        s32 count = 1;
        for (; seen < total && m->slot == slot; seen++, count++) m = image_after(m);
        self->me.at = count;
        self->a8 = guest_of(first);
        const starter *s = level == EARTH ? table<starter>(0x80139de8) + n : level == PRISON ? table<starter>(0x8013678c) + n + which
                         : level == TEMPLE ? table<starter>(0x80135814) + n
                         : level == BRIDGE && which == 2 ? table<starter>(0x801367ac) + n : nullptr;
        addr func = AT(move_images);
        if (s) { self->a0 = s->a0; self->a1 = s->a1; self->a2 = s->a2; func = s->func; }
        else { if (level == WATER) self->me.at = count - 1; self->a0 = 4; }
        spawn_at(ANYBODY, func);
        if (seen >= total) break;
        slot = m->slot;
        first = m;
    }
}
NOT_TRIED(80053ec0, its files belong to a level. port.py compare goes through it)
PORT(80053ec0) void list_images(ptr<const moving_image> *list) {        // me: how many, a8: the first
    const moving_image *m = at_address<moving_image>(self->a8);
    *list++ = m;
    for (s32 n = 1; n < (s32)self->me.at; n++) {
        s32 bytes = (m->short_ones ? m->w >> 1 : m->w) * m->h;
        m = (const moving_image *)(m->image + (bytes & ~1) + (bytes & 3 ? 2 : 0));
        *list++ = m;
    }
}

// ---- the ground shakes ----------------------------------------------------------------------------------------------------
GLOBAL(s32, strongest, 0x800d7ac0);
GLOBAL(s32, shake_x, 0x800d76c0);
GLOBAL(s32, shake_y, 0x800d76c4);
NOT_TRIED(8005395c, it is the inside of a process. shake tries it)
PORT(8005395c) void shake_so(s32 strength) {                    // a process: a8 how often, me how long each time
    const s16 *way = table<s16>(0x800adb38);
    s32 wait = self->me.at, times = self->a8, mine = strength;
    if (strongest && strongest >= mine) mine = -mine;           // a stronger one is at work: it only waits for its end
    else strongest = mine;
    for (s32 n = 0; n < times; n++)
        for (s32 i = 0; i < 16; i++) {
            if (!strongest) strongest = mine = -mine;
            else if (mine > 0 && strongest != mine) mine = -mine;
            if (mine > 0) { shake_x = way[i * 2] * mine; shake_y = way[i * 2 + 1] * mine; }
            sleep((u16)wait);
        }
    if (strongest == mine) shake_x = shake_y = strongest = 0;
    leave();
}
static bool a_few_times(void) { self->me.at = 1 + any(3); self->a8 = any(4); return true; }
TRY_WHEN(shake, a_few_times())
PORT(80053ad0) void shake(void) { shake_so(1); }
TRY_WHEN(shake_by, a_few_times())
PORT(80053af0) void shake_by(void) { self->me.at = 1; shake_so(self->a9); }

// ---- platforms and lifts ----------------------------------------------------------------------------------------------------------
// Pieces, floors and walls that move together. Another process changes how far (a0 to a2), this one moves them.
struct place { s32 x, y, z; };
NOT_TRIED(80056590, it needs the lists of a level. port.py compare goes through it)
PORT(80056590) void move_together(void) {
    const s16 *pieces = table<s16>(self->a3), *on = table<s16>(self->a4), *blocks = table<s16>(self->a5);
    place piece_home[8], floor_home[4], wall_home[8];
    for (s32 n = 0; on[n] != -1; n++) { const platform &g = floors[on[n]]; floor_home[n] = {g.x, g.y, g.z}; }
    for (s32 n = 0; blocks[n] != -1; n++) { const wall &w = walls[blocks[n]]; wall_home[n] = {w.x, w.y, w.z}; }
    for (s32 n = 0; pieces[n] != -1; n++) { const s32 *t = meshes[pieces[n]].place.t; piece_home[n] = {t[0], t[1], t[2]}; }
    for (s32 was = 0;; sleep(2)) {
        s32 x = self->a0, y = self->a1, z = self->a2, by = y - was;
        was = y;
        for (s32 n = 0; pieces[n] != -1; n++) {
            s32 *t = meshes[pieces[n]].place.t;
            t[0] = piece_home[n].x + x;
            t[1] = piece_home[n].y + y;
            t[2] = piece_home[n].z + z;
        }
        for (s32 n = 0; on[n] != -1; n++) {
            platform &g = floors[on[n]];
            g.x = floor_home[n].x + x;
            g.y = floor_home[n].y + y;
            g.slack = by;
            g.kind |= 0x77;
            g.z = floor_home[n].z + z;
        }
        for (s32 n = 0; blocks[n] != -1; n++) {
            wall &w = walls[blocks[n]];
            w.x = wall_home[n].x + x;
            w.y = wall_home[n].y + y;
            w.z = wall_home[n].z + z;
        }
    }
}
// The noise of a lift in the Fire level, by how far away he is
static void hear_lift(proc *lift, s32 sound) {
    if (level != FIRE) return;
    s32 x = floors[*table<s16>(lift->a4)].x, away = absolute(x - (hero_obj->x >> 8)) >> 6;
    U8(0x801360fd) = side_of_place(x);
    U8(0x801360fc) = 127 - (away > 127 ? 127 : away);
    change_tune(sound + 19, at_address<request>(0x801360f8));
}
NOT_TRIED(800568cc, it needs another process that moves something. port.py compare goes through it)
PORT(800568cc) void go_down_and_up(void) {                      // a0 who, a1 up to here, a2 down to there, a3 so fast, a4 a flag to clear
    proc *lift = at_address<proc>(self->a0);
    s32 least = self->a1, most = self->a2, by = self->a3, sound = self->a5;
    s32 *flag = at_address<s32>(self->a4);
    while (lift->a1 < most) { hear_lift(lift, sound); lift->a1 += by; sleep(2); }
    while (least < lift->a1) { hear_lift(lift, sound); lift->a1 -= by; sleep(2); }
    if (level == FIRE) { U8(0x801360fc) = 0; change_tune(sound + 19, at_address<request>(0x801360f8)); }
    *flag = 0;
    leave();
}
NOT_TRIED(80056b38, it needs another process that moves something. port.py compare goes through it)
PORT(80056b38) void go_up_and_down(void) {
    proc *lift = at_address<proc>(self->a0);
    s32 least = self->a1, most = self->a2, by = self->a3;
    s32 *flag = at_address<s32>(self->a4);
    while (least < lift->a1) { lift->a1 -= by; sleep(2); }
    while (lift->a1 < most) { lift->a1 += by; sleep(2); }
    *flag = 0;
    leave();
}

// ---- where the camera may go -----------------------------------------------------------------------------------------------------------
LIMITS(80056d78, 0: 0..20)
PORT(80056d78) void camera_only_here(s32 n) { S16(0x800d82ba) = 1; eye.limited = 1; eye.left = eye.right = places[n].x << 8; }
LIMITS(80056dc4, 0: 0..20)
PORT(80056dc4) void camera_from_here(s32 n) { eye.limited = 1; eye.left = places[n].x << 8; }
LIMITS(80056e00, 0: 0..20)
PORT(80056e00) void camera_to_here(s32 n) { eye.limited = 1; eye.right = places[n].x << 8; }
LIMITS(80056e3c, 0: 0..20)
TRY_WHEN(camera_at_floor, place_count > 20)
PORT(80056e3c) void camera_at_floor(s32 n) {
    spot &l = places[n];
    if (l.more[1] && !l.more[2]) {
        if ((s16)hero->in_air) return;
        l.more[2] = 1;
        S16(0x800d81d4) = 1;
    }
    S16(0x800d82bc) = 1;
    eye.f34 = 1;
    eye.top = eye.bottom = (floors[l.more[0]].y << 8) - eye_height;
}
// Other levels have a routine for every bit of a place's kind, from the fifth on. A process for them that never ends:
// every other tick the camera is free again, and then all places he is in have their say.
static void call_for_places(u32 functions) {
    enum { FIRST_BIT = 4, FIRST_ONE = 0x8000 };
    for (s32 n = 0; n < place_count; n++) {
        const spot &s = places[n];
        if (!s.there || !s.kind || !is_in(s, hero_obj)) continue;
        s32 which = 0;
        if (!(s.kind & FIRST_ONE)) while (!(s.kind >> (FIRST_BIT + which) & 1)) which++;
        guest<>(table<u32>(functions)[which], n);
    }
}
void watch_places_with(u32 functions, void (*each_time)(void)) {
    GLOBAL(s16, was_limited, 0x800d81d2);
    GLOBAL(s16, was_level, 0x800d81d4);
    GLOBAL(s16, tells_limit, 0x800d82ba);                       // it goes slowly when that changes
    GLOBAL(s16, tells_level, 0x800d82bc);
    eye.f34 = eye.limited = 0;
    tells_level = tells_limit = scene_has_camera = 0;
    for (;; sleep(2)) {
        if (each_time) each_time(); else at_lock = 0;
        if (scene_has_camera) continue;
        was_limited = eye.limited;
        was_level = eye.f34;
        eye.left = eye.top = 0x80010000;
        eye.right = 0x7fff0000;
        eye.limited = eye.f34 = 0;
        if (level != PRISON) eye.bottom = 0x7fff0000;
        else if (s32 lowest = hero_obj->y - eye_height; eye.bottom < lowest) eye.bottom = lowest;
        call_for_places(functions);
        if (tells_limit && was_limited != eye.limited) { eye.pace = 0; tells_limit = 0; }
        if (tells_level && was_level != eye.f34) { eye.pace = 0; tells_level = 0; }
    }
}
// The same by number, for the levels that turn their places' numbers into rules
void camera_does(const spot &s) {
    enum : s32 { FAR_LEFT = (s32)0x90000000, FAR_RIGHT = 0x70000000 };
    enum { SEEN_AT_ONCE = 512 };
    GLOBAL(spot, high, 0x801289e8);                             // where it looks up or down, and where to the side
    s32 one = s.more[0], other = s.more[1];
    auto angles = [&](s32 n) { eye.least_angle = s.more[n]; eye.most_angle = s.more[n + 1]; };
    auto distance = [&] { S32(0x800d7ab4) = 1; S32(0x800d7ab0) = one; S32(0x800d7ab8) = other; };
    switch (number_of(s)) {
    case 0: S32(0x800d76ac) = 0; eye_distance = SEEN_AT_ONCE; break;
    case 1: high.y = s.y; high.h = s.h; high.kind = s.kind; break;
    case 2: high.x = s.x; high.w = s.w; high.kind = s.kind; break;
    case 3: S32(0x800d76ac) = 1; break;
    case 4: S32(0x800d7aa4) = 1; S32(0x800d7aa0) = one; S32(0x800d7aa8) = other; break;
    case 5: eye.left = FAR_LEFT; eye.limited = 1; eye.right = s.x << 8; angles(0); break;
    case 6: eye.right = FAR_RIGHT; eye.limited = 1; eye.left = s.x << 8; angles(0); break;
    case 7: eye.bottom = FAR_RIGHT; eye.f34 = 1; eye.top = (s.y << 8) - (s.h << 7); angles(0); break;
    case 8: eye.top = FAR_LEFT; eye.f34 = 1; eye.bottom = s.y << 8; angles(0); break;
    case 9: distance(); break;
    case 10: distance(); S32(0x800d7abc) = one; break;
    case 15: eye.limited = 1; eye.left = eye.right = s.x << 8; angles(0); break;
    case 16:
        if (hero->on_rope) break;
        eye.f34 = 1;
        eye.top = eye.bottom = (floors[one].y - other) << 8;
        angles(6);
        break;
    case 17: most_view_y = one << 8; break;
    }
}
PORT(80056f5c) void reach_checkpoint(void) {
    if (level == PRISON) guest<>(0x80134558);
    else if (level == EARTH && stage == 6) { stage = 7; spawn(ANYBODY, show_checkpoint); }
}
NOT_TRIED(80056fcc, it plays a film)
PORT(80056fcc) void fall_in_prison(s32 n) {
    if (level != PRISON) return;
    eye.bottom = (floors[places[n].more[0]].y << 8) - eye_height;
    if (eye.bottom >= hero_obj->y - eye_height - 0x6e00 || hero->action == 0x30f) return;
    set_speed(hero_obj, 0);
    kill_all(0x56, 0xffff);
    sleep(30);
    film_and_on(20);
}

// Nearer and farther, smoothly: others say when and how far. Two such numbers: the lens and the distance.
struct glide {
    s32 state, at, step, from, to;                              // state 1: there, -1: on the way back
    void begin(s32 where, s32 time, s32 how, s32 now) { to = where; state = how; at = -1024; step = 2048 / time; from = now; }
    s32 go(void) {
        at += step;
        if (at > 1024) at = 1024;
        s32 part = (csin(at) + 4096) >> 1;
        return (from * (4096 - part) >> 12) + (to * part >> 12);
    }
    void frame(bool wanted, s32 there, s32 back, s32 time, s32 &value) {
        if (wanted && !state) { begin(there, time, 1, value); return; }
        if (wanted && state > 0) { to = there; value = go(); return; }
        if (!wanted && state > 0) { begin(back, time, -1, value); return; }
        if (state >= 0) return;
        value = go();
        if (at >= 1024) state = 0;
    }
};
static bool zoom_is_set(void) {
    if (S32(0x800d7aa8) <= 0) S32(0x800d7aa8) = 1 + any(60);
    if (S32(0x800d7ab8) <= 0) S32(0x800d7ab8) = 1 + any(60);
    return true;
}
TRY_WHEN(zoom, zoom_is_set())
PORT(80057a1c) void zoom(void) {
    glide lens_ = {}, distance = {};
    for (;; sleep(2)) {
        lens_.frame(S32(0x800d7aa4), S32(0x800d7aa0), S32(0x800d7aac), S32(0x800d7aa8), S32(0x800d7680));
        distance.frame(S32(0x800d7ab4), S32(0x800d7ab0), S32(0x800d7abc), S32(0x800d7ab8), eye_distance);
    }
}
static bool knows_someone(void) { self->a0 = any(8); self->a1 = hero->me.at; self->a2 = any(0x10000); self->a3 = self->a2 + any(0x100000); return true; }
TRY_WHEN(look_at_somebody, knows_someone())
PORT(80057f80) void look_at_somebody(void) {                    // a1 whom, a0 how long, between a2 and a3
    s32 distance = eye_distance, kept = S32(0x800d7a9c), left = self->a0, least = self->a2, most = self->a3;
    const obj *o = at_address<obj>(self->a1);
    kill_all(0x1e, 0xffff);
    eye.pace = 0;
    eye.pace_step = 128;
    do {
        eye.limited = 1;
        eye.f34 = 1;
        S32(0x800d7a9c) = 0;
        hero_waits = 1;
        s32 x = o->x < least ? least : most < o->x ? most : o->x;
        eye.left = eye.right = x;
        S32(0x800d7f54) = S32(0x800d7f44) = x;
        sleep(2);
    } while (left-- > 0);
    S32(0x800d7a9c) = kept;
    eye.limited = 0;
    eye.f34 = 0;
    hero_waits = 0;
    eye_distance = distance;
    leave();
}
