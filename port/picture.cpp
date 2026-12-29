// OpenMKZero port: the native player's own picture.
//
//     --option pictures=console   as the original shows them: 30 a second, a while after they were made (the default)
//     --option pictures=30        drawn once more by the player, and shown at once
//     --option pictures=60        and another one between every two, halfway. 120 stands for three between every two, 180 for five, 240 for seven
//     --option pictures=screen    as many as the window's screen can show, from 60 to 240. Without a window 120
//     --option view=wide          for the checks: draw for a wide view though there is no window to ask for it
//
// The game draws into its own memory as ever. Then the player goes back to the state the game had before it drew, and draws that again:
// nothing is left out for want of time or memory, corners keep the fractions the console cut off, and a wide view shows more of the level
// at both sides. For a picture in between, whatever moved goes back a part of its way: the camera, everybody, pieces of the level, ropes.
// Afterwards the game's memory is put back as it was. So the game never sees any of this.
//
// The renderer gets the console's packets, and then the exact corners for them, by way of psyq-recomp's psx_render_filter.
#include <stdlib.h>
#include "level.h"
#include "registry.h"
extern "C" {
#include "devices.h"
#include "hooks.h"
#include "presentation.h"
}

enum : u32 { GAME = 0x200000, MORE_PACKETS = 0x80200000 };
enum { WIDTH = 320, MIDDLE = 160, MOST = 4, MOST_ROPES = 8 };
static bool own;
static s32 at_most;                                             // pictures for each vertical blank of the console's. 0: one for two of them
static u8 states[3][GAME];
static u8 *before = states[0], *now_ = states[1], *after = states[2];      // before the last picture, before this one, after the game drew it
static bool have_before, have_now;
static bool drawing_own;

bool has_own_picture(void) { return own; }
bool draws_own_picture(void) { return drawing_own; }
bool view_is_wide(void) { return drawing_own && mkz_view_is_wide; }
template <class T> static T &in(u8 *state, u32 at) { return *(T *)(state + (at & (GAME - 1))); }

// ---- exact corners ----------------------------------------------------------------------------------------------------------------
// Kept by where a packet stands in memory, and valid for what was written there last.
part_of_picture new_packets_are = IN_MIDDLE;
exact last_points[3];
static float lens = 256;
static u32 written;
static struct kept_corner { exact at; u32 when; } corners[RAM_SIZE / 4];
static struct kept_packet { u32 when; float x, y; u8 where; } packets[RAM_SIZE / 4];      // x and y: how far it is from the whole dots it stands on

// The console knows places in whole units of the level and in whole dots of the screen. What that leaves out, for everything that comes now:
static exact left_out;                                          // as the camera sees it
static float dots_x, dots_y;

static void see_point(const psx_projection *p) {
    last_points[0] = last_points[1];
    last_points[1] = last_points[2];
    lens = p->lens_y;
    float z = p->camera[2], far_ = z + left_out.z;
    exact &to = last_points[2] = {p->screen_x, p->screen_y, z};
    if (z * 2 <= lens || far_ * 2 <= lens) return;              // too near for the console to divide by it
    to.x += p->lens_x * ((p->camera[0] + left_out.x) / far_ - p->camera[0] / z);
    to.y += lens * ((p->camera[1] + left_out.y) / far_ - p->camera[1] / z);
    to.z = far_;
}
static bool in_memory(const void *p) { return (size_t)((const u8 *)p - psx_ram) < RAM_SIZE; }      // not a variable of the port's
static u32 word_of(const void *p) { return (u32)((const u8 *)p - psx_ram) / 4; }
void note_packet(const void *p, part_of_picture where) { if (in_memory(p)) packets[word_of(p)] = {++written, dots_x, dots_y, where}; }
void note_corner(const void *xy, const exact &e) { if (in_memory(xy)) corners[word_of(xy)] = {e, written}; }

// ---- in between ---------------------------------------------------------------------------------------------------------------------
static s32 steps, all_steps;                                    // how far everything has come from where it was before
static bool near_by(s32 a, s32 b, s32 most) { return a - b < most && b - a < most; }
static s32 along(s32 to, s32 from) { return from + (s32)((s64)(to - from) * steps / all_steps); }
static float after_along(s32 to, s32 from) { return (float)((s64)(to - from) * steps % all_steps) / all_steps; }      // what that leaves out
static s32 whole_units(s32 fixed) { return fixed & ~255; }
static vec camera_moved;

struct offset { float x, y, z; };
static bool in_between;
static u32 round_number;                                        // of the pictures
static offset camera_left_out;
static struct { offset of; u32 when; } pieces_left_out[4096];
static float ropes_left_out[MOST_ROPES];

static void stands(const vec &place, const s32 *as_seen, const offset &more) {
    if (!drawing_own) return;
    dots_x = dots_y = 0;
    const offset all = {camera_left_out.x + more.x, camera_left_out.y + more.y, camera_left_out.z + more.z};
    if (!as_seen) { left_out = {all.x, all.y, all.z}; return; }
    const float x = place.x + all.x, y = place.y + all.y, z = place.z + all.z;
    auto seen = [&](int i) { const auto &m = view[0].m[i]; return (m[0] * x + m[1] * y + m[2] * z) / 4096 - as_seen[i]; };
    left_out = {seen(0), seen(1), seen(2)};
}
static float part_of_unit(s32 fixed) { return in_between ? (fixed & 255) / 256.f : 0; }
void stands_at(const obj *o, const vec &place, const s32 *as_seen) {
    stands(place, as_seen, {part_of_unit(o->was_x), part_of_unit(o->was_y), part_of_unit(o->was_z)});
    if (drawing_own && o->look & ON_SCREEN) { dots_x = part_of_unit(o->x); dots_y = part_of_unit(o->y); }
}
void stands_on_ground(const obj *o, const vec &place, const s32 *as_seen) {
    stands(place, as_seen, {part_of_unit(o->was_x), part_of_unit(o->floor_y), part_of_unit(o->was_z)});
}
void turns_at(const obj *o, const vec &place, const s32 *as_seen) {
    auto off = [](s32 is, s32 drawn) { return in_between ? (is - whole_units(drawn)) / 256.f : 0; };
    stands(place, as_seen, {off(o->was_x, o->x), off(o->was_y, o->y), off(o->was_z, o->z)});
}
void stands_at(const mesh *m, const vec &place, const s32 *as_seen) {
    const auto &k = pieces_left_out[(u32)(m - &meshes[0]) % 4096];
    stands(place, as_seen, k.when == round_number ? k.of : offset{});
}
void stands_at(const rope *r, const vec &place, const s32 *as_seen) {
    const s32 n = r - &drawn_ropes[0];
    stands(place, as_seen, {in_between && n >= 0 && n < MOST_ROPES ? ropes_left_out[n] : 0, 0, 0});
}
// Whatever is nearer hides what is farther away, and a rough sum says which it is. In between that would change to and fro.
s32 in_order(const void *what, s32 part, s32 place) {
    enum { MANY = 1 << 18 };
    static struct { const void *what; s32 part, place; u32 when; } places[MANY];
    static u32 last;                                            // picture that was not in between
    if (!drawing_own) return place;                             // it is the console's
    auto &k = places[(word_of(what) * 61 + part) % MANY];
    if (in_between) return k.what == what && k.part == part && k.when == last ? k.place : place;
    k = {what, part, place, last = round_number};
    return place;
}
void stands_on_screen(const s32 *xy) {
    if (!drawing_own) return;
    dots_x = dots_y = 0;
    if (!in_between) return;
    const s32 *was = &in<s32>(before, guest_of(xy));
    float back = 1 - (float)steps / all_steps;
    if (near_by(xy[0], was[0], 32) && near_by(xy[1], was[1], 32)) { dots_x = (xy[0] - was[0]) * back; dots_y = (xy[1] - was[1]) * back; }
}

static bool same_scene(void) {
    enum { FAR = 160 };
    const vec &was = in<vec>(before, 0x80130334);
    camera_moved = {camera->x - was.x, camera->y - was.y, camera->z - was.z, 0};
    return in<s32>(before, 0x800d76a8) == level && in<s16>(before, 0x800d8074) == stage && in<u32>(before, 0x800d8070) == meshes.at &&
           near_by(camera->x, was.x, FAR) && near_by(camera->y, was.y, FAR) && near_by(camera->z, was.z, FAR);
}
static void bring(matrix &m, const matrix &was) {
    for (int i = 0; i < 9; i++) m.m[i / 3][i % 3] = along(m.m[i / 3][i % 3], was.m[i / 3][i % 3]);
    for (int i = 0; i < 3; i++) m.t[i] = along(m.t[i], was.t[i]);
}
static void bring_camera(void) {
    const vec &was = in<vec>(before, 0x80130334);
    camera_left_out = {after_along(camera->x, was.x), after_along(camera->y, was.y), after_along(camera->z, was.z)};
    camera->x = along(camera->x, was.x);
    camera->y = along(camera->y, was.y);
    camera->z = along(camera->z, was.z);
    bring(view[0], in<matrix>(before, 0x800ac178));
}
static void bring_pieces(void) {
    enum { FAR = 200 };
    for (s32 n = 0; n < mesh_count; n++) {
        matrix &m = meshes[n].place;
        const matrix &was = in<matrix>(before, guest_of(&m));
        if (!memcmp(&m, &was, sizeof m)) continue;
        if (!near_by(m.t[0], was.t[0], FAR) || !near_by(m.t[1], was.t[1], FAR) || !near_by(m.t[2], was.t[2], FAR)) continue;
        if (n < 4096) pieces_left_out[n] = {{after_along(m.t[0], was.t[0]), after_along(m.t[1], was.t[1]), after_along(m.t[2], was.t[2])}, round_number};
        bring(m, was);
    }
    for (rope &r : drawn_ropes) {
        const rope &was = in<rope>(before, guest_of(&r));
        ropes_left_out[&r - &drawn_ropes[0]] = near_by(r.points[0].x, was.points[0].x, 64) ? after_along(r.points[0].x, was.points[0].x) : 0;
        for (s32 n = 0; n < 16; n++) {
            svec &p = r.points[n];
            const svec &q = was.points[n];
            if (near_by(p.x, q.x, 64) && near_by(p.y, q.y, 64)) { p.x = along(p.x, q.x); p.y = along(p.y, q.y); }
        }
    }
}

// Everybody's place. The game draws a thing where it stood before its step, and turned after it.
static u32 was_there[GAME / 4];                                 // the round in which it stood on the list
static void find_who_was_there(void) {
    u32 at = in<u32>(before, 0x800f9310);
    for (s32 n = 0; at && n < 4000; n++) {
        was_there[(at & (GAME - 1)) / 4] = round_number;
        at = in<obj>(before, at).next.at;
    }
}
static bool still(void) { return U16(0x800d8064) || (pause_state >= 3 && pause_state != 5 && pause_state != 6); }
static void place_everybody(void) {
    enum { FAR = 120 << 8, TURN = 512, FAR_ROUND = TURN << 16 };
    if (in_between) find_who_was_there();
    bool stands = still();
    for (obj *o = scene; o; o = o->next) {
        u32 at = guest_of(o);
        const obj &drawn = in<obj>(after, at), &was = in<obj>(before, at);
        if (o->ffa) {                                           // its picture is in video memory by now
            o->ffa = 0;
            o->page = drawn.page; o->u = drawn.u; o->v = drawn.v; o->w = drawn.w; o->h = drawn.h;
            o->clut = drawn.clut;
        }
        if (stands) continue;
        if (o->look & ON_SCREEN) {
            o->x = in_between ? along(whole_units(drawn.x), whole_units(o->x)) : drawn.x;
            o->y = in_between ? along(whole_units(drawn.y), whole_units(o->y)) : drawn.y;
            continue;
        }
        o->was_x = whole_units(o->x);                           // as the console draws it
        o->was_y = whole_units(o->y);
        o->was_z = whole_units(o->z);
        if (!o->path) o->turn_z += o->spin_z;
        if (!in_between || was_there[(at & (GAME - 1)) / 4] != round_number) continue;
        if (was.owner != o->owner || was.kind != o->kind || was.file != o->file || was.chr != o->chr || was.look & ON_SCREEN) continue;
        if (!near_by(o->x, was.x, FAR) || !near_by(o->y, was.y, FAR) || !near_by(o->z, was.z, FAR)) continue;
        o->was_x = along(o->was_x, whole_units(was.x));
        o->was_y = along(o->was_y, whole_units(was.y));
        o->was_z = along(o->was_z, whole_units(was.z));
        if (near_by(o->floor_y, was.floor_y, FAR)) o->floor_y = along(whole_units(o->floor_y), whole_units(was.floor_y));
        if (!was.path && near_by(o->turn_z, was.turn_z + was.spin_z, FAR_ROUND)) o->turn_z = along(o->turn_z, was.turn_z + was.spin_z);
        if (near_by(o->fae, was.fae, TURN)) o->fae = along(o->fae, was.fae);
        if (near_by(o->scale_x, was.scale_x, 128) && near_by(o->scale_y, was.scale_y, 128)) {
            o->scale_x = along(o->scale_x, was.scale_x);
            o->scale_y = along(o->scale_y, was.scale_y);
        }
    }
}

// ---- to the renderer ----------------------------------------------------------------------------------------------------------------------
struct triangle { s16 x[3], y[3]; exact to[3]; bool moves, deep; };
enum { MOST_TRIANGLES = 40000 };
static triangle triangles[MOST_TRIANGLES];
static s32 triangle_count, triangles_met;
static s32 frames_flat;                                         // the renderer shows a picture without depth in the old shape

static float across(float x, u8 where) {                        // a wide view has the old picture's width for four thirds of it
    enum { LEFT = 0 };
    switch (where) {
    case AT_LEFT: return LEFT + x * 0.75f;
    case AT_RIGHT: return WIDTH - (WIDTH - x) * 0.75f;
    case ALL_OVER: return x;
    default: return MIDDLE + (x - MIDDLE) * 0.75f;
    }
}
struct point { s32 x, y; exact at; };
static void add_triangle(const point &a, const point &b, const point &c, bool deep, s32 down) {
    if (triangle_count == MOST_TRIANGLES) return;
    triangle &t = triangles[triangle_count++];
    const point *p[3] = {&a, &b, &c};
    t.moves = true;
    t.deep = deep;
    for (int i = 0; i < 3; i++) {
        t.x[i] = p[i]->x;
        t.y[i] = p[i]->y + down;
        t.to[i] = p[i]->at;
        t.to[i].y += down;
    }
}
// The camera goes back a part of its way for what a process has drawn itself.
static void go_back(exact &e) {
    float back = 1 - (float)steps / all_steps, x = (e.x - MIDDLE) * e.z / lens - camera_moved.x * back, y = (e.y - 120) * e.z / lens - camera_moved.y * back;
    e.z -= camera_moved.z * back;
    if (e.z < 16) e.z = 16;
    e.x = MIDDLE + x * lens / e.z;
    e.y = 120 + y * lens / e.z;
}
static s16 whole_dot(float at) { return at < -1024 ? -1024 : at > 1023 ? 1023 : (s16)at; }       // no place is farther out on the console
static s32 eleven_bits(s16 n) { return (s16)(n << 5) >> 5; }     // the console takes no notice of the rest, and the sky counts on that
static bool too_large(const point c[4]) {
    for (int i = 0; i < 4; i++) for (int n = 0; n < i; n++) if (!near_by(c[i].x, c[n].x, 1024) || !near_by(c[i].y, c[n].y, 512)) return true;
    return false;
}
static void read_packet(u32 at, bool wide, s32 down) {
    u8 *p = host_of(at);
    static const u8 places[4][4] = {{8, 12, 16, 20}, {8, 16, 24, 32}, {8, 16, 24, 32}, {8, 20, 32, 44}};      // F4 FT4 G4 GT4
    u8 code = p[7] & 0xfd;
    bool sprite_ = (p[7] & 0xfc) == 0x64;
    if (!sprite_ && (code & 0xe9) != 0x28) return;              // nothing with four corners
    u32 where = (at & (RAM_SIZE - 1)) / 4;
    const kept_packet &k = packets[where];
    point c[4];
    bool deep = !sprite_ && k.where == IN_WORLD;
    for (int i = 0; i < 4; i++) {
        point &q = c[i];
        const u32 of = sprite_ ? 8 : places[(code >> 4 & 1) * 2 + (code >> 2 & 1)][i];
        s16 *xy = (s16 *)(p + of);
        q.x = eleven_bits(xy[0]);
        q.y = eleven_bits(xy[1]);
        if (sprite_) {
            if (i & 1) q.x += ((const sprite *)p)->w;
            if (i & 2) q.y += ((const sprite *)p)->h;
        }
        const kept_corner &e = corners[where + of / 4];
        if (deep && e.when == k.when && e.at.z > 0) {
            q.at = e.at;
            if (in_between && at < 0x80000000u + GAME) {
                go_back(q.at);
                q.x = xy[0] = whole_dot(q.at.x);
                q.y = xy[1] = whole_dot(q.at.y);
            }
        } else { q.at = {q.x + k.x, q.y + k.y, 0}; deep = false; }
        if (wide) q.at.x = across(q.at.x, k.where);
    }
    if (!sprite_ && too_large(c)) return;                       // the console leaves it out, and so does the renderer
    add_triangle(c[0], c[1], c[2], deep, down);
    add_triangle(c[1], c[2], c[3], deep, down);
}
static void read_list(u32 first, bool wide, s32 down) {
    triangle_count = triangles_met = 0;
    for (u32 at = first & 0xffffff, n = 0; n < 100000; n++) {
        u32 link;
        memcpy(&link, host_of(0x80000000u + at), 4);
        if (link >> 24) read_packet(0x80000000u + at, wide, down);
        if (link & 0x800000) break;
        at = link & 0xffffff;
    }
}

// The point in the middle of an edge, as it is seen: nearer to the end that is farther away
static void edge_middle(const exact &a, const exact &b, float out[2]) {
    float z = (a.z + b.z) * 0.5f;
    out[0] = MIDDLE + ((a.x - MIDDLE) * a.z + (b.x - MIDDLE) * b.z) * 0.5f / z;
    out[1] = (a.y * a.z + b.y * b.z) * 0.5f / z;
}
static void filter(psx_render_vertex *v, psx_render_edit *edits, u32 count) {
    if (!triangle_count) return;
    mkz_triangles.all += count;
    for (u32 n = 0; n < count; n++, v += 3) {
        auto is = [&](const triangle &t) {
            for (int i = 0; i < 3; i++) if (v[i].x != t.x[i] || v[i].y != t.y[i]) return false;
            return true;
        };
        s32 t = triangles_met;
        if (t && is(triangles[t - 1])) t--;                     // one that can be seen through comes twice, for its two kinds of dots
        else while (t < triangle_count && t < triangles_met + 16 && !is(triangles[t])) t++;
        if (t == triangle_count || t == triangles_met + 16) continue;                   // it is none of these
        triangles_met = t + 1;
        mkz_triangles.exact++;
        const exact *to = triangles[t].to;
        // An edge that runs through the middles of the screen's dots would show what lies beside the picture in video memory.
        const float aside = 0.0137f;
        for (int i = 0; i < 3; i++) { v[i].x = to[i].x + aside; v[i].y = to[i].y + aside; }
        if (!triangles[t].deep) continue;
        psx_render_edit &e = edits[n];
        e.split = 1;                                            // so that a picture lies on it as it should
        for (int i = 0; i < 3; i++) {
            edge_middle(to[(i + 1) % 3], to[(i + 2) % 3], e.edge[i]);
            e.edge[i][0] += aside;
            e.edge[i][1] += aside;
        }
    }
    triangle_count = 0;
}

// ---- drawing it -----------------------------------------------------------------------------------------------------------------------------
void draw_objects_again(void);                                  // drawing.cpp

static bool draw(s32 n, s32 of) {
    in_between = n < of;
    if (in_between && !same_scene()) return false;
    steps = n;
    all_steps = of;
    round_number++;
    camera_left_out = {};
    psx_cpu was = *cpu;
    memcpy(after, psx_ram, GAME);
    memcpy(psx_ram, now_, GAME);
    frame *f = drawing;
    psx_gpu_hw_display_info shown;
    psx_gpu_get_display_info(&shown);
    s32 into = shown.y < 256;                                   // the picture that is not on the screen
    if (in_between) { bring_camera(); bring_pieces(); }
    place_everybody();
    drawing_own = true;
    f->next.at = MORE_PACKETS;
    u64 points = psx_gte_rtps_count();
    draw_objects_again();
    draw_background();
    drawing_own = false;
    left_out = {};
    dots_x = dots_y = 0;
    frames_flat = psx_gte_rtps_count() != points ? 0 : frames_flat + 1;
    read_list(guest_of(&f->order[FARTHEST]), mkz_view_is_wide && frames_flat < 6, into * 256);
    guest<>(0x8009cd6c, &frames[into].draw);
    guest<>(0x8009ccf8, &f->order[FARTHEST]);
    psx_gpu_finish_list();
    guest<>(0x8009cfc4, &frames[!into].show);
    if (!psx_gpu_hw) triangle_count = 0;
    memcpy(psx_ram, after, GAME);
    *cpu = was;
    return true;
}
void keep_state_for_picture(void) {
    if (!own) return;
    psx_gte_set_widescreen(1, 1);                               // the window asks the geometry unit for a wide view. across() has that part here
    u8 *old = before;
    before = now_;
    now_ = old;
    have_before = have_now;
    memcpy(now_, psx_ram, GAME);
    have_now = true;
}
// A turn of the game lasts until the console's second vertical blank. These are the pictures until the first one, or from there to the second.
// The last of them is shown with the blank, those before it when the window says so.
void show_own_pictures(s32 half) {
    if (!own || !have_now) return;
    if (!at_most) { if (!half) draw(1, 1); return; }
    s32 each = mkz_clock.pictures ? mkz_clock.pictures(at_most) : at_most;
    bool moves = have_before && !still();
    for (s32 n = 1; n <= each; n++) {
        bool last = n == each;
        if (!(last && half) && !moves) continue;                // it would be the same picture again
        if (!last && mkz_clock.time_for && !mkz_clock.time_for(n)) continue;
        if (draw(half * each + n, 2 * each) && !last && mkz_clock.show) mkz_clock.show(n);
    }
}

void begin_own_picture(void) {
    const char *how = psx_game_option("pictures");
    if (!how || !strcmp(how, "console")) return;
    s32 a_second = atoi(how);
    if (!strcmp(how, "screen")) at_most = mkz_clock.pictures ? MOST : 2;
    else if (a_second >= 60 && a_second <= 60 * MOST && a_second % 60 == 0) at_most = a_second / 60;
    else if (a_second != 30) { psx_game_option_reject("pictures"); return; }
    own = true;
    mkz_own_picture = 1;
    if (const char *view_ = psx_game_option("view")) {
        if (!(mkz_view_is_wide = !strcmp(view_, "wide"))) psx_game_option_reject("view");
    }
    psx_projection_hook = see_point;
    psx_render_filter = filter;
}
