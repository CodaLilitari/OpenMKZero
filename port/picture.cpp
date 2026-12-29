// OpenMKZero port: the native player's own picture.
//
//     --option pictures=console   as the original shows them: 30 a second, a while after they were made (the default)
//     --option pictures=30        drawn once more by the player, and shown at once
//     --option pictures=60        and another one between every two, halfway
//
// The game draws into its own memory as ever. Then the player goes back to the state the game had before it drew, and draws that again:
// nothing is left out for want of time or memory, corners keep the fractions the console cut off, and a wide view shows more of the level
// at both sides. For the picture halfway, whatever moved goes back half its way: the camera, everybody, pieces of the level, ropes.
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
enum { WIDTH = 320, MIDDLE = 160, HALFWAY = 1 };
static bool own, sixty;
static u8 states[3][GAME];
static u8 *before = states[0], *now_ = states[1], *after = states[2];      // before the last picture, before this one, after the game drew it
static bool have_before, have_now;
static bool drawing_own;

bool has_own_picture(void) { return own; }
bool draws_own_picture(void) { return drawing_own; }
bool view_is_wide(void) { return own && mkz_view_is_wide; }
template <class T> static T &in(u8 *state, u32 at) { return *(T *)(state + (at & (GAME - 1))); }

// ---- exact corners ----------------------------------------------------------------------------------------------------------------
// Kept by where a packet stands in memory, and valid for what was written there last.
part_of_picture new_packets_are = IN_MIDDLE;
exact last_points[3];
static float lens = 256;
static u32 written;
static struct kept_corner { exact at; u32 when; } corners[RAM_SIZE / 4];
static struct kept_packet { u32 when; u8 where; } packets[RAM_SIZE / 4];

static void see_point(const psx_projection *p) {
    last_points[0] = last_points[1];
    last_points[1] = last_points[2];
    last_points[2] = {p->screen_x, p->screen_y, p->camera[2]};
    lens = p->lens_y;
}
static bool in_memory(const void *p) { return (size_t)((const u8 *)p - psx_ram) < RAM_SIZE; }      // not a variable of the port's
static u32 word_of(const void *p) { return (u32)((const u8 *)p - psx_ram) / 4; }
void note_packet(const void *p, part_of_picture where) { if (in_memory(p)) packets[word_of(p)] = {++written, where}; }
void note_corner(const void *xy, const exact &e) { if (in_memory(xy)) corners[word_of(xy)] = {e, written}; }

// ---- halfway ------------------------------------------------------------------------------------------------------------------------
static bool near_by(s32 a, s32 b, s32 most) { return a - b < most && b - a < most; }
static s32 middle(s32 a, s32 b) { return b + (a - b) / 2; }
static vec camera_moved;

static bool same_scene(void) {
    enum { FAR = 160 };
    const vec &was = in<vec>(before, 0x80130334);
    camera_moved = {camera->x - was.x, camera->y - was.y, camera->z - was.z, 0};
    return in<s32>(before, 0x800d76a8) == level && in<s16>(before, 0x800d8074) == stage && in<u32>(before, 0x800d8070) == meshes.at &&
           near_by(camera->x, was.x, FAR) && near_by(camera->y, was.y, FAR) && near_by(camera->z, was.z, FAR);
}
static void between(matrix &m, const matrix &was) {
    for (int i = 0; i < 9; i++) m.m[i / 3][i % 3] = middle(m.m[i / 3][i % 3], was.m[i / 3][i % 3]);
    for (int i = 0; i < 3; i++) m.t[i] = middle(m.t[i], was.t[i]);
}
static void camera_halfway(void) {
    const vec &was = in<vec>(before, 0x80130334);
    camera->x = middle(camera->x, was.x);
    camera->y = middle(camera->y, was.y);
    camera->z = middle(camera->z, was.z);
    between(view[0], in<matrix>(before, 0x800ac178));
}
static void pieces_halfway(void) {
    enum { FAR = 200 };
    for (s32 n = 0; n < mesh_count; n++) {
        matrix &m = meshes[n].place;
        const matrix &was = in<matrix>(before, guest_of(&m));
        if (!memcmp(&m, &was, sizeof m)) continue;
        if (near_by(m.t[0], was.t[0], FAR) && near_by(m.t[1], was.t[1], FAR) && near_by(m.t[2], was.t[2], FAR)) between(m, was);
    }
    for (rope &r : drawn_ropes) {
        const rope &was = in<rope>(before, guest_of(&r));
        for (s32 n = 0; n < 16; n++) {
            svec &p = r.points[n];
            const svec &q = was.points[n];
            if (near_by(p.x, q.x, 64) && near_by(p.y, q.y, 64)) { p.x = middle(p.x, q.x); p.y = middle(p.y, q.y); }
        }
    }
}

// Everybody's place. The game draws a thing where it stood before its step, and turned after it.
static u32 round_number;
static u32 was_there[GAME / 4];                                 // the round in which it stood on the list
static void find_who_was_there(void) {
    round_number++;
    u32 at = in<u32>(before, 0x800f9310);
    for (s32 n = 0; at && n < 4000; n++) {
        was_there[(at & (GAME - 1)) / 4] = round_number;
        at = in<obj>(before, at).next.at;
    }
}
static bool still(void) { return U16(0x800d8064) || (pause_state >= 3 && pause_state != 5 && pause_state != 6); }
static void place_everybody(bool halfway) {
    enum { FAR = 120 << 8, TURN = 512, FAR_ROUND = TURN << 16 };
    if (halfway) find_who_was_there();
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
            o->x = halfway ? middle(drawn.x, o->x) : drawn.x;
            o->y = halfway ? middle(drawn.y, o->y) : drawn.y;
            continue;
        }
        o->was_x = o->x;
        o->was_y = o->y;
        o->was_z = o->z;
        if (!o->path) o->turn_z += o->spin_z;
        if (!halfway || was_there[(at & (GAME - 1)) / 4] != round_number) continue;
        if (was.owner != o->owner || was.kind != o->kind || was.file != o->file || was.chr != o->chr || was.look & ON_SCREEN) continue;
        if (!near_by(o->x, was.x, FAR) || !near_by(o->y, was.y, FAR) || !near_by(o->z, was.z, FAR)) continue;
        o->was_x = middle(o->x, was.x);
        o->was_y = middle(o->y, was.y);
        o->was_z = middle(o->z, was.z);
        if (!was.path && near_by(o->turn_z, was.turn_z + was.spin_z, FAR_ROUND)) o->turn_z = middle(o->turn_z, was.turn_z + was.spin_z);
        if (near_by(o->fae, was.fae, TURN)) o->fae = middle(o->fae, was.fae);
        if (near_by(o->scale_x, was.scale_x, 128) && near_by(o->scale_y, was.scale_y, 128)) {
            o->scale_x = middle(o->scale_x, was.scale_x);
            o->scale_y = middle(o->scale_y, was.scale_y);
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
struct point { s16 *xy; exact at; };
static void add_triangle(const point &a, const point &b, const point &c, bool deep, s32 down) {
    if (triangle_count == MOST_TRIANGLES) return;
    triangle &t = triangles[triangle_count++];
    const point *p[3] = {&a, &b, &c};
    t.moves = true;
    t.deep = deep;
    for (int i = 0; i < 3; i++) {
        t.x[i] = p[i]->xy[0];
        t.y[i] = p[i]->xy[1] + down;
        t.to[i] = p[i]->at;
        t.to[i].y += down;
    }
}
// The camera goes half its way back for what a process has drawn itself.
static void go_back_half(exact &e) {
    float x = (e.x - MIDDLE) * e.z / lens - camera_moved.x * 0.5f, y = (e.y - 120) * e.z / lens - camera_moved.y * 0.5f;
    e.z -= camera_moved.z * 0.5f;
    if (e.z < 16) e.z = 16;
    e.x = MIDDLE + x * lens / e.z;
    e.y = 120 + y * lens / e.z;
}
static void read_packet(u32 at, bool halfway, bool wide, s32 down) {
    u8 *p = host_of(at);
    static const u8 places[4][4] = {{8, 12, 16, 20}, {8, 16, 24, 32}, {8, 16, 24, 32}, {8, 20, 32, 44}};      // F4 FT4 G4 GT4
    u8 code = p[7] & 0xfd;
    bool sprite_ = (p[7] & 0xfc) == 0x64;
    if (!sprite_ && (code & 0xe9) != 0x28) return;              // nothing with four corners
    u32 where = (at & (RAM_SIZE - 1)) / 4;
    const kept_packet &k = packets[where];
    point c[4];
    s16 more[3][2];
    bool deep = !sprite_ && k.where == IN_WORLD;
    if (sprite_) {
        const sprite *s = (const sprite *)p;
        c[0].xy = (s16 *)(p + 8);
        for (int i = 0; i < 3; i++) {
            more[i][0] = s->x + (i != 1 ? s->w : 0);
            more[i][1] = s->y + (i ? s->h : 0);
            c[i + 1].xy = more[i];
        }
    } else {
        const u8 *of = places[(code >> 4 & 1) * 2 + (code >> 2 & 1)];
        for (int i = 0; i < 4; i++) c[i].xy = (s16 *)(p + of[i]);
    }
    for (point &q : c) {
        const kept_corner *e = sprite_ ? nullptr : &corners[where + (u32)((u8 *)q.xy - p) / 4];
        if (deep && e->when == k.when && e->at.z > 0) {
            q.at = e->at;
            if (halfway && at < 0x80000000u + GAME) {
                go_back_half(q.at);
                q.xy[0] = (s16)q.at.x;
                q.xy[1] = (s16)q.at.y;
            }
        } else { q.at = {(float)q.xy[0], (float)q.xy[1], 0}; deep = false; }
        if (wide) q.at.x = across(q.at.x, k.where);
    }
    add_triangle(c[0], c[1], c[2], deep, down);
    add_triangle(c[1], c[2], c[3], deep, down);
}
static void read_list(u32 first, bool halfway, bool wide, s32 down) {
    triangle_count = triangles_met = 0;
    for (u32 at = first & 0xffffff, n = 0; n < 100000; n++) {
        u32 link;
        memcpy(&link, host_of(0x80000000u + at), 4);
        if (link >> 24) read_packet(0x80000000u + at, halfway, wide, down);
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
    for (u32 n = 0; n < count && triangles_met < triangle_count; n++, v += 3) {
        auto is = [&](const triangle &t) {
            for (int i = 0; i < 3; i++) if (v[i].x != t.x[i] || v[i].y != t.y[i]) return false;
            return true;
        };
        s32 t = triangles_met;
        while (t < triangle_count && t < triangles_met + 16 && !is(triangles[t])) t++;           // some are too large to be drawn
        if (t == triangle_count || t == triangles_met + 16) continue;
        triangles_met = t + 1;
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

static bool draw(bool halfway) {
    if (halfway && !same_scene()) return false;
    psx_cpu was = *cpu;
    memcpy(after, psx_ram, GAME);
    memcpy(psx_ram, now_, GAME);
    frame *f = drawing;
    s32 mine = f == &frames[1], into = halfway ? !mine : mine;  // while it is shown, too: the renderer waits for the end of a picture
    if (halfway) { camera_halfway(); pieces_halfway(); }
    place_everybody(halfway);
    drawing_own = true;
    f->next.at = MORE_PACKETS;
    u64 points = psx_gte_rtps_count();
    draw_objects_again();
    draw_background();
    drawing_own = false;
    frames_flat = psx_gte_rtps_count() != points ? 0 : frames_flat + 1;
    read_list(guest_of(&f->order[FARTHEST]), halfway, mkz_view_is_wide && frames_flat < 6, into * 256);
    guest<>(0x8009cd6c, &frames[into].draw);
    guest<>(0x8009cfc4, &frames[!into].show);
    guest<>(0x8009ccf8, &f->order[FARTHEST]);
    psx_gpu_finish_list();
    if (!psx_gpu_hw) triangle_count = 0;
    memcpy(psx_ram, after, GAME);
    *cpu = was;
    return true;
}
void keep_state_for_picture(void) {
    if (!own) return;
    u8 *old = before;
    before = now_;
    now_ = old;
    have_before = have_now;
    memcpy(now_, psx_ram, GAME);
    have_now = true;
}
void show_halfway(void) { if (sixty && have_before && have_now && !still()) draw(true); }
bool show_own_picture(void) { return own && have_now && draw(false); }

void begin_own_picture(void) {
    const char *how = psx_game_option("pictures");
    if (how && !strcmp(how, "60")) own = sixty = true;
    else if (how && !strcmp(how, "30")) own = true;
    else if (how && strcmp(how, "console")) psx_game_option_reject("pictures");
    if (!own) return;
    mkz_own_picture = 1;
    psx_projection_hook = see_point;
    psx_render_filter = filter;
}
