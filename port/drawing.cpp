// The level and everything in it, as quads for the graphics unit. Whatever is farther away comes earlier in
// the ordering table: 32 entries for each band of depth, and the bands of the scenery and of the fighters
// lie between each other.
#include "mkz.h"
#include "level.h"

enum flags {                                                    // obj::flags, beside MIRRORED and UPSIDE_DOWN
    MESHES = 0x80, STRIPS = 0x200, SLOW = 0x800, LIT = 0x1000, HERO_COPY = 0x2000, TINTED = 0x4000
};
enum { ROPE = 2, BANDS = 32, MOST_QUADS = 1024 };
GLOBAL(matrix, turned, 0x8012e8e8);                             // the level's axes on the screen, for one thing
GLOBAL(matrix, own_turn, 0x8012e928);
GLOBAL(vec, place, 0x800d8338);
GLOBAL(svec, about_y, 0x800d7b44);
GLOBAL(s32, depth_shift, 0x800d7630);
GLOBAL(s32, mesh_depth_shift, 0x800d7634);
GLOBAL(s32, quad_count, 0x800d8158);
GLOBAL(s32, mesh_draws, 0x800d7df8);
GLOBAL(s32, faces_seen, 0x800d80d4);
GLOBAL(s32, quad_depth, 0x800d7b40);
GLOBAL(s32, turned_view, 0x800d763c);                           // the camera does not look straight ahead

static u8 lit(u32 colour, s32 light) { return (s32)colour * light / 128; }
static s32 light_of(s32 palette) { return brightness[palettes[palette].row]; }

// What the trials draw: something of a kind that is there, or one of the scenery's meshes by itself
static u32 one_with(u32 flag, bool whole) {
    for (obj *o = scene; o; o = o->next) if (o->flags & flag && !o->f8e == !whole) return guest_of(o);
    return 0;
}
static bool give_mesh(void) {
    if (mesh_count) at_address<obj>(argument(cpu, 0))->file.at = guest_of(&meshes[U16(0x801fc000) % mesh_count]);
    return mesh_count && drawing;
}
static bool give_rope(void) {
    rope *r = table<rope>(0x801fc000);
    r->count = 2 + (r->count & 7);
    r->band = r->band & 15;
    r->x %= 1024; r->y %= 1024; r->z %= 1024;
    for (svec &p : r->points) { p.x %= 512; p.y %= 2048; p.z = 0; }
    at_address<obj>(argument(cpu, 0))->file.at = 0x801fc000;
    return drawing != nullptr;
}

// ---- the geometry unit ----------------------------------------------------------------------------------------
static void look_through(const matrix *m) { SetRotMatrix(m); SetTransMatrix(m); }

static void load_corner(int n, const svec &p) {
    u32 xy, z;
    memcpy(&xy, &p.x, 4);
    memcpy(&z, &p.z, 4);
    gte_write_data(cpu, 2 * n, xy);
    gte_write_data(cpu, 2 * n + 1, z);
}
enum { FIRST = 12, SECOND = 13, THIRD = 14 };                   // of the points it made last
static void read_point(int which, s16 *xy) { u32 v = gte_read_data(cpu, which); memcpy(xy, &v, 4); note_corner(xy, last_points[which - FIRST]); }
static void project_three(const svec &a, const svec &b, const svec &c) {
    load_corner(0, a);
    load_corner(1, b);
    load_corner(2, c);
    gte_command(cpu, 0x0280030, 0);
}
static void project_one(const svec &a) { load_corner(0, a); gte_command(cpu, 0x0180001, 0); }
static bool faces_us(void) { gte_command(cpu, 0x1400006, 0); return (s32)gte_read_data(cpu, 24) > 0; }
static s32 middle_depth(void) { gte_command(cpu, 0x158002d, 0); return (s32)gte_read_data(cpu, 7); }
static s32 last_depth(void) { return (s32)gte_read_data(cpu, 19) >> 2; }

struct corner { s16 x, y; exact at; };
static corner on_screen(s32 x, s32 y, s32 *depth) {             // a point of an object's own plane
    svec p = {(s16)x, (s16)y, 0, 0};
    u32 screen, flag;
    s32 fade;
    *depth = RotTransPers(&p, &screen, &fade, &flag);
    return {(s16)screen, (s16)(screen >> 16), last_points[THIRD - FIRST]};
}

// ---- quads of a mesh --------------------------------------------------------------------------------------------
static void light_quad(packet *q, s32 light) {
    if (light == 128) return;
    q->r0 = lit(q->r0, light); q->g0 = lit(q->g0, light); q->b0 = lit(q->b0, light);
    q->r1 = lit(q->r1, light); q->g1 = lit(q->g1, light); q->b1 = lit(q->b1, light);
    q->r2 = lit(q->r2, light); q->g2 = lit(q->g2, light); q->b2 = lit(q->b2, light);
    q->r3 = lit(q->r3, light); q->g3 = lit(q->g3, light); q->b3 = lit(q->b3, light);
}

static void put_corners(packet *q, const face &f) {
    read_point(FIRST, &q->x0);
    read_point(SECOND, &q->x1);
    read_point(THIRD, &q->x2);
    project_one(f.at[2]);
    read_point(THIRD, &q->x3);
}
static s32 put_picture_on(packet *q, const face &f) {           // the answer is its light
    const texture &t = textures[f.texture()];
    u16 uv;
    memcpy(&uv, &t.u, 2);
    auto put = [](u8 *to, u16 v) { memcpy(to, &v, 2); };
    put(&q->u0, f.uv0() + uv);
    put(&q->u1, f.uv1() + uv);
    put(&q->u2, f.uv2 + uv);
    put(&q->u3, f.uv3 + uv);
    q->page = t.page;
    const colours &c = palettes[128 + f.palette()];
    q->clut = c.clut;
    return brightness[c.row];
}
static void put_colours(packet *q, const u32 *three) {          // the last three corners'
    memcpy(&q->r1, &three[0], 4);
    memcpy(&q->r3, &three[1], 4);
    memcpy(&q->r2, &three[2], 4);
}

// One of the scenery's meshes. glow: with one brightness all over
static void draw_mesh(const mesh *m, u32 *order, s32 shift, const u8 *glow) {
    const face *f = m->faces;
    const lights *c = m->colours;
    packet *q = drawing->next;
    s32 band = glow ? (u8)m->band : m->band;
    mesh_draws++;
    faces_seen += m->count;
    quad_depth = band << 5;
    for (s32 n = 0; n < m->count; n++, f++, c++) {
        project_three(f->at[0], f->at[1], f->at[3]);
        memcpy(&q->r0, &c->at[0], 4);
        if (!faces_us()) continue;
        quad_count++;
        s32 depth = middle_depth();
        note_packet(q, IN_WORLD);
        put_corners(q, *f);
        put_colours(q, &c->at[1]);
        s32 light = put_picture_on(q, *f);
        q->length = 12;
        quad_depth = depth >> (shift & 31);
        if (glow) {
            u8 *corners[4] = {&q->r0, &q->r1, &q->r2, &q->r3};
            for (u8 *at : corners) memset(at, *glow, 3);
        }
        light_quad(q, light);
        link_in(order[in_order(m, n, band * BANDS + quad_depth)], q);
        q++;
    }
    drawing->next = q;
}
NOT_TRIED(800261c4, it leaves something from the stack in the frame. draw_scenery tries it)
PORT(800261c4) void draw_plain_mesh(mesh *m, u32 *order, s32 shift) { draw_mesh(m, order, shift, nullptr); }
NOT_TRIED(80026728, it leaves something of its caller in the frame. draw_scenery tries it)
PORT(80026728) void draw_glowing_mesh(mesh *m, u32 *order, s32 shift) { draw_mesh(m, order, shift, &U8(0x800d7638)); }

// A mesh of its own, that moves
TRY_WHEN(draw_part_with_pictures, give_mesh())
TRY_WITH(draw_part_with_pictures, 1, guest_of(drawing->order))
PORT(80025a84) void draw_part_with_pictures(obj *o, u32 *order) {
    const mesh *m = at_address<mesh>(o->file.at);
    mesh_draws++;
    faces_seen += m->count;
    if (m->count <= 0) return;
    const face *f = m->faces;
    const lights *c = m->colours;
    packet *q = drawing->next;
    for (s32 n = 0; n < m->count; n++, f++, c++) {
        q->length = 12;
        q->code = 0x3c;
        project_three(f->at[0], f->at[1], f->at[3]);
        memcpy(&q->r0, &c->at[0], 4);
        if (!faces_us()) continue;
        quad_count++;
        note_packet(q, IN_WORLD);
        put_corners(q, *f);
        put_colours(q, &c->at[1]);
        s32 depth = last_depth();
        light_quad(q, put_picture_on(q, *f));
        link_in(order[in_order(m, n, m->band * BANDS + (depth >> 4))], q);
        q++;
    }
    drawing->next = q;
}
TRY_WHEN(draw_part_of_glass, give_mesh())
TRY_WITH(draw_part_of_glass, 1, guest_of(drawing->order))
PORT(80025fc8) void draw_part_of_glass(obj *o, u32 *order) {    // without a picture, and one can see through it
    const mesh *m = at_address<mesh>(o->file.at);
    mesh_draws++;
    faces_seen += m->count;
    if (m->count <= 0) return;
    const face *f = m->faces;
    const lights *c = m->colours;
    packet *next = drawing->next;
    for (s32 n = 0; n < m->count; n++, f++, c++) {
        plain_quad *q = (plain_quad *)next;                     // one colour: its corners stand close together
        s16 *corners = &q->x0;
        const u8 *colour = (const u8 *)c;
        q->length = 5;
        q->code = 0x2a;
        project_three(f->at[0], f->at[1], f->at[3]);
        q->r0 = colour[0];
        if (!faces_us()) continue;
        quad_count++;
        note_packet(q, IN_WORLD);
        read_point(FIRST, corners);
        read_point(SECOND, corners + 2);
        read_point(THIRD, corners + 4);
        project_one(f->at[2]);
        q->g0 = colour[1];
        read_point(THIRD, corners + 6);
        q->b0 = colour[2];
        link_in(order[in_order(m, n, m->band * BANDS + last_depth())], q);
        next++;
    }
    drawing->next = next;
}

static void draw_part(obj *o, u32 *order) {
    const mesh *m = at_address<mesh>(o->file.at);
    s32 x = camera->x + m->place.t[0], y = camera->y + m->place.t[1];
    if (!m->count || x < -2500 || x > 2500 || y < -8500 || y > 8500 || S32(0x800d76bc)) return;
    place = {x, y, m->place.t[2] + camera->z, place.w};
    MulMatrix0(view, &m->place, &turned);
    turn_vector(view, &place, (vec *)turned.t);
    look_through(&turned);
    stands_at(m, place, turned.t);
    if (o->look & GLASS) draw_part_of_glass(o, order);
    else draw_part_with_pictures(o, order);
}
TRY_WHEN(draw_one_part, give_mesh())
TRY_WITH(draw_one_part, 1, guest_of(drawing->order))
PORT(800239fc) void draw_one_part(obj *o, u32 *order) { draw_part(o, order); }

// ---- the scenery ------------------------------------------------------------------------------------------------------
// Which meshes can be seen from where the camera stands: halves of halves, left and right, then up and down
struct room_tree { s32 depth, f04, left, top, right, bottom; u32 rooms[1]; };

static void set_mesh_view(const obj *o, mesh *m) {
    if (!turned_view && !S32(0x800d76a4)) {                     // straight ahead: the mesh only moves
        SetRotMatrix(&m->place);
        matrix there = m->place;
        there.t[0] += camera->x;
        there.t[1] += camera->y;
        there.t[2] += camera->z;
        SetTransMatrix(&there);
        stands_at(m, {}, nullptr);
        return;
    }
    S16(0x800d7668) = S16(0x800d766c) = 0;
    if (o->look & CUT) {                                        // it turns and has a size of its own
        GLOBAL(vec, size, 0x800d8358);
        GLOBAL(vec, moved, 0x800d8348);
        about_y.x = about_y.z = 0;
        about_y.y = -o->fae;
        RotMatrix(&about_y, &own_turn);
        MulMatrix0(&own_turn, &m->place, &turned);
        size.x = o->scale_x;
        size.y = size.z = o->scale_y;
        place.x = m->place.t[0] * size.x >> 8;
        place.y = m->place.t[1] * size.y >> 8;
        place.z = m->place.t[2] * size.z >> 8;
        turn_vector(&own_turn, &place, &moved);
        size.x *= 16; size.y *= 16; size.z *= 16;
        place.x = moved.x + camera->x + (o->x >> 8);
        place.y = moved.y + camera->y + (o->y >> 8);
        place.z = moved.z + camera->z + (o->z >> 8);
        MulMatrix0(view, &turned, &own_turn);
        ScaleMatrix(&own_turn, &size);
        turn_vector(view, &place, (vec *)own_turn.t);
        look_through(&own_turn);
        turns_at(o, place, own_turn.t);
    } else {
        place.x = m->place.t[0] + camera->x;
        place.y = m->place.t[1] + camera->y;
        place.z = m->place.t[2] + camera->z;
        MulMatrix0(view, &m->place, &turned);
        turn_vector(view, &place, (vec *)turned.t);
        look_through(&turned);
        stands_at(m, place, turned.t);
    }
}

static u32 room_at(const room_tree *tree, s32 at_x, s32 at_y) {
    s32 left = tree->left, top = tree->top, right = tree->right, bottom = tree->bottom, room = 0;
    for (s32 i = 0; i < tree->depth; i++) {
        s32 bit = 1 << (tree->depth - 1) >> i, x = left + ((right - left) >> 1), y = top + ((bottom - top) >> 1);
        if (i & 1) { if (y < at_y) { room += bit; top = y; } else bottom = y; }
        else if (x < at_x) { room += bit; left = x; }
        else right = x;
    }
    return tree->rooms[room];
}
static void draw_room_mesh(const obj *o, mesh *m, u32 *order) {
    if (!m->count) return;
    set_mesh_view(o, m);
    bool near_by = guest_of(o) == U32(0x800d8088) || guest_of(o) == U32(0x800d81f4) || level == 2 || (level == 5 && stage != 5);
    if (near_by) draw_plain_mesh(m, order, 1);
    else if (m->band & 0x100) draw_glowing_mesh(m, order, mesh_depth_shift);
    else draw_plain_mesh(m, order, mesh_depth_shift);
}
// What can be seen from beside the camera, too, since a wider picture shows more. Each mesh once
static void draw_more_scenery(const obj *o, const room_tree *tree, u32 *order) {
    enum { MOST_MESHES = 4096 };
    static u8 seen[MOST_MESHES];
    memset(seen, 0, sizeof seen);
    mesh *all = at_address<mesh>(o->pic.at);
    for (s32 aside : each(0, -128, 128, -256, 256)) {
        if (aside && !view_is_wide()) break;
        u32 list = room_at(tree, aside - camera->x, -camera->y);
        const s16 *which = (const s16 *)&tree->rooms[1 << tree->depth] + (list & 0xffffff);
        for (u32 n = list >> 24; n; n--, which++) {
            if (*which < 0 || *which >= MOST_MESHES || seen[*which]) continue;
            seen[*which] = 1;
            draw_room_mesh(o, &all[*which], order);
        }
    }
}
TRY_WITH(draw_scenery, 0, one_with(MESHES, true))
TRY_WITH(draw_scenery, 1, guest_of(drawing->order))
PORT(80023b84) void draw_scenery(obj *o, u32 *order) {
    const room_tree *tree = at_address<room_tree>(o->file.at);
    if (draws_own_picture()) { draw_more_scenery(o, tree, order); return; }
    u32 list = room_at(tree, -camera->x, -camera->y);
    const s16 *which = (const s16 *)&tree->rooms[1 << tree->depth] + (list & 0xffffff);
    mesh *all = at_address<mesh>(o->pic.at);
    for (u32 n = list >> 24; n; n--) {
        mesh *m = &all[*which++];
        if (!m->count) continue;
        draw_room_mesh(o, m, order);
        if (quad_count > MOST_QUADS) break;
    }
}

// The backdrop: 17 lists of sprites that do not move with the level
struct strip { u8 r, g, b, end; s32 x, y; s16 left, top; s32 how; s16 palette, texture; };
struct strips { s32 x, y, f08, f0c; strip first[1]; };
static_assert(sizeof(strip) == 0x18, "strip");

static const u8 *sprite_colour(const strip &s, const obj *o, u8 *out) {
    s32 light = light_of(s.palette);
    if (light != 128) { out[0] = lit(s.r, light); out[1] = lit(s.g, light); out[2] = lit(s.b, light); }
    else { out[0] = s.r + o->r[0]; out[1] = s.g + o->g[0]; out[2] = s.b + o->b[0]; }
    return out;
}

static void draw_strip(const strip &s, s32 x, s32 y, const obj *o, u32 *order) {
    const texture &t = textures[s.texture];
    sprite *q = (sprite *)new_packet();
    q->length = 4;
    q->code = 0x64;
    sprite_colour(s, o, &q->r);
    q->x = x;
    q->u = t.u;
    q->v = t.v;
    q->y = y;
    q->w = t.w * 2;
    q->h = t.h;
    q->clut = palettes[s.palette].clut;
    s32 page = t.page, how = s.how & 15;
    if (how) {
        SetSemiTrans((packet *)q, 1);
        page &= ~0x60;
        if (how == 1) page |= 0x20;
        if (how == 4) page |= 0x60;
        if (how == 8) page |= 0x40;
    }
    link_in(*order, q);
    packet *mode = new_packet();
    SetDrawTPage(mode, 0, 1, page);
    link_in(*order, mode);
}
// The same as in a mirror
static void draw_strip_turned(const strip &s, s32 x, s32 y, const obj *o, u32 *order) {
    const texture &t = textures[s.texture];
    s32 w = t.w * 2, right = t.u + w, bottom = t.v + t.h;
    packet *q = new_packet();
    SetPolyGT4(q);
    u8 *corners[4] = {&q->r0, &q->r1, &q->r2, &q->r3};
    for (u8 *colour : corners) sprite_colour(s, o, colour);
    q->x0 = q->x2 = x;
    q->x1 = q->x3 = x + w;
    q->y0 = q->y1 = y;
    q->y2 = q->y3 = y + t.h;
    q->u0 = q->u2 = right > 255 ? 255 : right;
    q->u1 = q->u3 = t.u;
    q->v0 = q->v1 = t.v;
    q->v2 = q->v3 = bottom > 255 ? 255 : bottom;
    q->page = t.page;
    q->clut = palettes[s.palette].clut;
    link_in(*order, q);
}
// A wide view sees past the ends of the backdrop, so there it has to go on. Most backdrops are one picture over and over in a row. The Temple's
// is a painting that ends just beyond the console's screen: its mirror image goes on from there.
static void draw_more_strips(const strips *all, int layer, const obj *o, u32 *order) {
    enum { LEFT = -88, RIGHT = 408, SCREEN = 320, CLOUDS = 3, ROUND = 640 };           // a wide view's 427 dots, and some for pictures in between
    const strip *first = all->first;
    if (first->end) return;
    auto at = [&](const strip &s) { return s.x - s.left - all->x; };
    auto up = [&](const strip &s) { return s.y - s.top - all->y; };
    auto wide = [](const strip &s) { return textures[s.texture].w * 2; };
    if (level == 0 && layer == CLOUDS) for (const strip *s = first; !s->end; s++) draw_strip(*s, at(*s) - ROUND, up(*s), o, order);      // they come round: keep_sky
    s32 left = at(*first), right = left + wide(*first), apart = 0;
    bool row = true;
    for (const strip *s = first; !s->end; s++) {
        if (s->how & 15) return;                                // clouds and lightning have ends of their own
        const s32 x = at(*s);
        if (x < left) left = x;
        if (x + wide(*s) > right) right = x + wide(*s);
        row &= s->texture == first->texture && s->y == first->y;
        for (const strip *other = first; other != s; other++) {
            s32 by = x > at(*other) ? x - at(*other) : at(*other) - x;
            if (by && (!apart || by < apart)) apart = by;
        }
    }
    if (row && apart) {
        for (s32 x = left; x > LEFT;) draw_strip(*first, x -= apart, up(*first), o, order);
        for (s32 x = right; x < RIGHT; x += apart) draw_strip(*first, x + apart - wide(*first), up(*first), o, order);
        return;
    }
    for (const strip *s = first; !s->end; s++) {
        if (right >= SCREEN && right < RIGHT && at(*s) + wide(*s) == right) draw_strip_turned(*s, right, up(*s), o, order);
        if (left <= 0 && left > LEFT && at(*s) == left) draw_strip_turned(*s, left - wide(*s), up(*s), o, order);
    }
}

TRY_WITH(draw_strips, 0, one_with(STRIPS, false))
TRY_WITH(draw_strips, 1, guest_of(&drawing->order[BACKDROP]))
PORT(8002419c) void draw_strips(obj *o, u32 *order) {
    const s32 *list = o->file;
    for (int n = 0; n < 17; n++) {
        const strips *all = at_address<strips>(U32(0x800d7e98) + list[n]);
        stands_on_screen(&all->x);
        for (const strip *s = all->first; !s->end; s++) draw_strip(*s, s->x - s->left - all->x, s->y - s->top - all->y, o, order);
        if (draws_own_picture()) draw_more_strips(all, n, o, order);
    }
}

// ---- objects with a picture ---------------------------------------------------------------------------------------------------
// The corners go round. A picture that is turned over has them the other way.
static void put_places(packet *q, const corner at[4], u32 turned_over) {
    static const u8 orders[4][4] = {{0, 1, 3, 2}, {1, 0, 2, 3}, {3, 2, 0, 1}, {2, 3, 1, 0}};
    const u8 *o = orders[turned_over & 3];
    q->x0 = at[o[0]].x; q->y0 = at[o[0]].y;
    q->x1 = at[o[1]].x; q->y1 = at[o[1]].y;
    q->x2 = at[o[2]].x; q->y2 = at[o[2]].y;
    q->x3 = at[o[3]].x; q->y3 = at[o[3]].y;
    note_packet(q, at[0].at.z ? IN_WORLD : IN_MIDDLE);
    note_corner(&q->x0, at[o[0]].at);
    note_corner(&q->x1, at[o[1]].at);
    note_corner(&q->x2, at[o[2]].at);
    note_corner(&q->x3, at[o[3]].at);
}
static u32 turned_over(const obj *o) { return (o->flags & (MIRRORED | UPSIDE_DOWN)) >> 4; }

static void object_colours(packet *q, const obj *o) {
    q->r0 = o->r[0]; q->g0 = o->g[0]; q->b0 = o->b[0];
    q->r1 = o->r[1]; q->g1 = o->g[1]; q->b1 = o->b[1];
    q->r2 = o->r[2]; q->g2 = o->g[2]; q->b2 = o->b[2];
    q->r3 = o->r[3]; q->g3 = o->g[3]; q->b3 = o->b[3];
    light_quad(q, light_of(o->palette));
}
enum { ITSELF, ON_THE_GROUND };
static void put_object(packet *q, const obj *o, s32 depth, s32 part) {
    q->clut = o->clut;
    q->page = o->page;
    link_in(drawing->order[in_order(o, part, o->depth * BANDS + o->fec + (depth >> (depth_shift & 31)))], q);
    drawing->next = q + 1;
}

// On the ground below, in the way the geometry unit is set for the object itself
static void look_at_ground(const obj *o, s32 y) {
    matrix m;
    ReadRotMatrix(&m);
    place.x = (o->was_x >> 8) + camera->x;
    place.y = y + camera->y;
    place.z = (o->was_z >> 8) + camera->z;
    vec there;
    turn_vector(view, &place, &there);
    m.t[0] = there.x;
    m.t[1] = there.y;
    m.t[2] = there.z;
    SetTransMatrix(&m);
    stands_on_ground(o, place, m.t);
}
static s32 four_corners(corner at[4], s32 left, s32 right, s32 top, s32 bottom) {
    s32 depth;
    at[0] = on_screen(left * 2, top * 2, &depth);
    at[1] = on_screen(right * 2, top * 2, &depth);
    at[2] = on_screen(right * 2, bottom * 2, &depth);
    at[3] = on_screen(left * 2, bottom * 2, &depth);
    return depth;
}

// A shadow is the object's picture in black, an eighth as high.
PORT(800245a8) void draw_shadow(obj *o) {
    if ((o->look & (HAS_SHADOW | SEE_THROUGH)) != HAS_SHADOW) return;
    look_at_ground(o, o->floor_y >> 8);
    const picture *p = o->pic;
    corner at[4];
    s16 up = -o->height >> 3;
    s32 depth = four_corners(at, -p->mid, o->w - p->mid, up - (p->foot >> 3), (up + ((u16)o->h >> 4) - p->foot) >> 3);
    packet *q = drawing->next;
    SetPolyGT4(q);
    put_places(q, at, turned_over(o));
    set_corners(q, (u16)o->u, (u16)o->v, (u16)o->w, (u16)o->h);
    memset(&q->r0, 0, 3);
    memset(&q->r1, 0, 3);
    memset(&q->r2, 0, 3);
    memset(&q->r3, 0, 3);
    put_object(q, o, depth, ON_THE_GROUND);
}

// And on a wet floor its picture stands upside down.
PORT(80024dc4) void draw_reflection(obj *o) {
    if (!(o->look & HAS_SHADOW)) return;
    look_at_ground(o, (o->floor_y >> 8) - ((bottom_edge(o) >> 8) - (o->y >> 8)));
    const picture *p = o->pic;
    corner at[4];
    s32 depth = four_corners(at, -p->mid, o->w - p->mid, o->h - p->foot, o->h + o->h - p->foot);
    packet *q = drawing->next;
    SetPolyGT4(q);
    put_places(q, at, turned_over(o) ^ 2);
    set_corners(q, (u16)o->u, (u16)o->v, (u16)o->w, (u16)o->h);
    object_colours(q, o);
    SetSemiTrans(q, 1);
    put_object(q, o, depth, ON_THE_GROUND);
}

static void tint(obj *o) {
    for (int i = 0; i < 4; i++) {
        o->r[i] = lit(o->r[i], o->tint_r);
        o->g[i] = lit(o->g[i], o->tint_g);
        o->b[i] = lit(o->b[i], o->tint_b);
    }
}
PORT(80076efc) void tint_copy(obj *o) { tint(o); }
PORT(80081098) void tint_object(obj *o) { tint(o); }

static void send_picture(obj *o) {                              // to video memory: it has changed
    picture *p = o->pic;
    s16 w = p->w, h = p->h;
    o->ffa = 0;
    p->image.at = unpack(at_address<u32>(p->image.at));
    const texture &t = textures[o->slot];
    LoadTPage(p->image.at, 1, 0, t.x, t.y, (p->w + 3) & ~3, h);
    o->page = t.page;
    o->clut = palettes[128 + o->palette].clut;
    o->u = t.u;
    o->v = t.v;
    o->w = w;
    o->h = h;
}

static void be_like_hero(obj *o) {                              // a copy that stays where it was put
    const obj was = *o;
    *o = *hero->me;
    o->next = was.next;
    o->x = was.x;
    o->y = was.y;
    o->tint_r = was.tint_r;
    o->tint_g = was.tint_g;
    o->tint_b = was.tint_b;
    o->speed = o->fall = 0;
    o->depth = 0;
    o->flags |= HERO_COPY;
    o->look = (o->look | SEE_THROUGH) & ~(u32)HAS_SHADOW;
}

static s32 scaled(s32 v, s32 scale) { return scale == 256 ? v : v * scale >> 8; }

static s32 object_corners(obj *o, const picture *p, corner at[4]) {
    if (o->look & ON_SCREEN) {
        s16 x = o->x >> 8, y = o->y >> 8, right = o->w + x, bottom = o->h + y;
        at[0] = {x, y, {}};
        at[1] = {right, y, {}};
        at[2] = {right, bottom, {}};
        at[3] = {x, bottom, {}};
        return o->z >> 8;
    }
    s32 wide = o->scale_y == 256 ? 256 : o->scale_x;            // sic
    s32 mid = scaled(p->mid + o->off_x, wide), foot = scaled(p->foot + o->off_y, o->scale_y), up = -scaled(o->height, o->scale_y);
    s32 h = scaled(o->h, o->scale_y), w = scaled(o->w, o->scale_x);
    if (o->turn_z) {
        GLOBAL(matrix, tilted, 0x80130240);
        RotMatrixZ(o->turn_z >> 16, &own_turn);
        MulMatrix0(&turned, &own_turn, &tilted);
        SetRotMatrix(&tilted);
    }
    s32 left = -mid, right = w - mid;
    if (o->look & CUT) {                                        // only f104 points of it are shown
        if (o->flags & MIRRORED) right = w - (mid + (o->w - o->f104));
        else left = o->w - o->f104 - mid;
    }
    return four_corners(at, left, right, up - foot, up + h - foot);
}

static void draw_picture(obj *o, u32 look) {
    const picture *p = o->pic;
    packet *q = drawing->next;
    corner at[4];
    SetPolyGT4(q);
    SetSemiTrans(q, look & SEE_THROUGH ? 1 : 0);
    s32 depth = object_corners(o, p, at);
    if (o->flags & LIT) light_object(o);
    if (o->flags & HERO_COPY) tint_copy(o);
    if (o->flags & TINTED) tint_object(o);
    put_places(q, at, turned_over(o));
    s32 u = (u16)o->u, v = (u16)o->v, w = (u16)o->w, h = (u16)o->h;
    if (o->turn_z) set_corners(q, u + 1, v + 1, w - 3, h - 3);
    else if (o->look & CUT) set_corners(q, u + w - o->f104, v, o->f104, h);
    else set_corners(q, u, v, w, h);
    object_colours(q, o);
    put_object(q, o, depth, ITSELF);

    if (o == hero_obj && hero->on_rope) return;
    if (level != 9 || stage >= 8) draw_shadow(o);
    else if (o == hero_obj) {
        s32 n = floor_under(2, o->x >> 8, o->y >> 8);
        if (n != -1 && floors[n].y << 8 >= S32(0x800f9030) + 0x7148) draw_reflection(o);
    } else if (o->y >= S32(0x800f9030) + 0x9200) draw_reflection(o);
}

// ---- a rope: a strip three points wide, a piece for every 32 of its length ------------------------------------------------------------
TRY_WHEN(draw_rope, give_rope())
TRY_WITH(draw_rope, 1, guest_of(drawing->order))
PORT(8002316c) void draw_rope(obj *o, u32 *order) {
    const rope *r = at_address<rope>(o->file.at);
    packet *q = drawing->next;
    quad_depth = r->band << 5;
    SetRotMatrix(view);
    place.x = r->x + camera->x;
    place.y = r->y + r->points[0].y + camera->y;
    place.z = r->z + camera->z;
    turn_vector(view, &place, (vec *)own_turn.t);
    SetTransMatrix(&own_turn);
    stands_at(r, place, own_turn.t);
    o->clut = palettes[128 + o->palette].clut;
    svec p = r->points[0];
    s32 length = r->points[r->count - 1].y - p.y;
    for (s32 done = 0; done < length; done += 32) {
        corner a, b;
        project_one(p);
        read_point(THIRD, &a.x);
        a.at = last_points[THIRD - FIRST];
        p.x = r->points[0].x;
        p.y = r->points[0].y + done + 8;
        if (a.x < (view_is_wide() ? -76 : -16) || a.x > (view_is_wide() ? 440 : 380) || a.y < -16 || a.y > 256) continue;
        SetPolyGT4(q);
        object_colours(q, o);
        project_one(p);
        read_point(THIRD, &b.x);
        b.at = last_points[THIRD - FIRST];
        q->x0 = a.x; q->x1 = a.x + 3; q->y0 = q->y1 = a.y;
        q->x2 = b.x; q->x3 = b.x + 3; q->y2 = q->y3 = b.y;
        note_packet(q, IN_WORLD);
        note_corner(&q->x0, a.at);
        note_corner(&q->x1, {a.at.x + 3, a.at.y, a.at.z});
        note_corner(&q->x2, b.at);
        note_corner(&q->x3, {b.at.x + 3, b.at.y, b.at.z});
        quad_depth = last_depth();
        set_corners(q, textures[16].u, textures[16].v, 4, 16);
        q->page = o->page;
        q->clut = o->clut;
        quad_depth >>= 4;
        if (quad_depth > 31) quad_depth = 31;
        link_in(order[r->band * BANDS + quad_depth], q);
        q++;
    }
    drawing->next = q;
}

// ---- every object, a step farther -----------------------------------------------------------------------------------------------------------
static s32 per_frame(s32 v) { return (v >> 7) + (v >> 8); }     // 1.5 of it a second at 60 frames
static proc *owner_of(obj *o) {                                 // whoever is the first of the fighters there are
    for (u16 pid = 2; pid < 6; pid++)
        if (proc *p = find_process(pid, 0xffff)) return p->me == o ? p : nullptr;
    return nullptr;
}

static void move_object(obj *o) {
    static s32 floor;                                           // stays what it was if there is no walkway any more
    o->was_x = o->x;
    o->was_y = o->y;
    o->was_z = o->z;
    if (!o->path) {
        svec step = {(s16)(o->speed >> 8), (s16)(o->fall >> 8), 0, 0};
        if (o->flags & SLOW) { step.x >>= 1; step.y >>= 1; }
        vec went;
        u32 flag;
        RotTrans(&step, &went, &flag);
        o->x += per_frame(went.x << 8);
        o->y += per_frame(went.y << 8);
        o->z += per_frame(went.z << 8);
        o->turn_x += o->spin_x;
        o->turn_y += o->spin_y;
        o->turn_z += o->spin_z;
        return;
    }
    o->y += (o->fall >> 8) + (o->fall >> 7);
    s32 met = walk_path(o->path - 1, o->along, o->speed, &o->along, &o->x, &floor, &o->z, o, nullptr);
    if (met <= 0) {
        if (o == hero_obj) hero->ground = 0x1000000;
        else if (proc *p = owner_of(o)) p->ground = floor;
        return;
    }
    o->was_along = o->along;
    if (floor < o->y || (!o->gravity && met == 1 && !o->ff0)) {
        o->y = floor;
        if (o == hero_obj) hero->in_air = 0;
    }
    if (met != 1) return;
    if (proc *p = o == hero_obj ? hero : owner_of(o)) p->ground = floor;
}

static void draw_object(obj *o, u32 look) {
    svec none = {};
    u32 screen, flag;
    s32 fade;
    place.x = (o->was_x >> 8) + camera->x;                      // where it stood a frame ago
    place.y = (o->was_y >> 8) + camera->y;
    place.z = (o->was_z >> 8) + camera->z;
    turn_vector(view, &place, (vec *)turned.t);
    if (o == hero_obj) S32(0x800d76b0) = o->was_x;
    SetRotMatrix(view);
    about_y.x = about_y.z = 0;
    about_y.y = -o->fae;
    RotMatrix(&about_y, &own_turn);
    MulMatrix0(view, &own_turn, &turned);
    look_through(&turned);
    stands_at(o, place, turned.t);
    RotTransPers(&none, &screen, &fade, &flag);

    if (o->kind == ROPE) draw_rope(o, drawing->order);
    else if (o->flags & MESHES) {
        fast_stack here;
        if (!o->f8e) draw_one_part(o, drawing->order);
        else if (!(look & HIDDEN)) draw_scenery(o, drawing->order);
    } else if (o->flags & STRIPS) {
        if (!S32(0x800d7a9c)) draw_strips(o, &drawing->order[BACKDROP]);
    } else {
        s32 y = (s16)(screen >> 16);
        bool in_sight = y >= -249 && y < 512;
        if ((!in_sight && !(o->look & SHOWN_ANYWHERE)) || !(look & SHOWN)) return;
        if (o->ffa && !(o->flags & HERO_COPY)) send_picture(o);
        if (o->flags & HERO_COPY && !(hero->me->look & HIDDEN)) be_like_hero(o);
        if (!(look & HIDDEN)) draw_picture(o, look);
    }
}

void draw_objects_again(void) {                                // for the player's own picture: nothing moves
    quad_count = 0;
    for (obj *o = scene; o; o = o->next) draw_object(o, o->look);
}
PORT(8002178c) void draw_objects(s32, ptr<obj> *list) {
    S16(0x800d7d98) = guest<s16>(0x8009fe30, 0xf2000001);
    quad_count = mesh_draws = faces_seen = 0;
    ReadRotMatrix(table<matrix>(0x80130320));
    U16(0x800d814e) = 0;
    bool still = U16(0x800d8064) || (pause_state >= 3 && pause_state != 5 && pause_state != 6);
    for (obj *o = *list; o && quad_count < MOST_QUADS; o = o->next) {
        u32 look = o->look;
        svec way = {0, (s16)-o->fae, 0, 0};
        U16(0x800d814e)++;
        RotMatrixYXZ(&way, &turned);
        turned.t[0] = turned.t[1] = turned.t[2] = 0;
        look_through(&turned);
        if (!still) move_object(o);
        draw_object(o, look);
    }
    s16 took = absolute(S16(0x800d7d98) - guest<s32>(0x8009fe30, 0xf2000001));
    S16(0x800d7d98) = took;
    if (S16(0x800d8288) < took) S16(0x800d8288) = took;
    s32 used = S32(0x800d7df0) - S32(0x800d8078);
    S32(0x800d80a8) = used;
    if (S32(0x800d7ec8) < used) S32(0x800d7ec8) = used;
}
