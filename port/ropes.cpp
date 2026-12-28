// Ropes, and the lifts that hang on them.
#include "level.h"
#include "play.h"

TRY_AS(0x180, 0x18f)

// Each has a process, and a copy that is drawn. One that is a lift goes down with him and up again without,
// and one or two weights behind the scene go the other way.
TABLE(rope, drawn_ropes, 0x80108c58, 8);
enum : u32 { IS_LIFT = 0x8000, PULLED = 0x4000, GOES_DOWN = 0x2000 };       // rope::kind
struct weights { s32 count, wall, piece, second_wall, second_piece; };
static const weights &weights_of(const rope &r) { return *(const weights *)r.f18; }

PORT(80053890) u32 root(s32 a) {                                // sixteen steps of Newton's way, from 1 on
    s64 x = 1;
    for (int i = 0; i < 16; i++) x -= (x * x - a) / (x * 2);
    return (u32)x;
}
LIMITS(8005379c, 0: 0x801fc000..0x801fc000)
PORT(8005379c) void one_long_flat(const vec *v, vec *out) {     // 2^17 long
    s32 square = v->x * v->x + v->y * v->y, length = square ? (s32)root(square) : 1;
    if (!length) length = 1;
    out->x = (v->x << 17) / length;
    out->z = 0;
    out->y = (v->y << 17) / length;
}

NOT_TRIED(80052434, it needs a level that begins. port.py compare goes through it)
PORT(80052434) void hang_ropes(void) {
    if (rope_count <= 0) return;
    u32 file = U32(WEAPONS);
    const picture *p = at_address<picture>(file + U32(file + 0xf74));
    load_picture(unpack(at_address<u32>(file + p->image.at)), (p->w + 3) & ~3, p->h, 16);
    for (s32 n = 0; n < rope_count; n++) {
        rope &r = ropes[n], &drawn = drawn_ropes[n];
        memcpy(drawn.f18, r.f18, sizeof r.f18);
        drawn.kind = r.kind;
        drawn.band = r.band;
        drawn.there = r.there ? 1 : 0;
        self->a8 = n;
        self->a9 = guest_of(&drawn);
        spawn(n + 0x180, swing_rope);
    }
}

static void move_weights(const weights &w, s32 by) {
    walls[w.wall].y += by;
    meshes[w.piece].place.t[1] += by;
    if (w.count != 2) return;
    walls[w.second_wall].y += by;
    meshes[w.second_piece].place.t[1] += by;
}
static void weights_at_rest(const weights &w, s32 y) {
    walls[w.wall].y = y;
    meshes[w.piece].place.t[1] = *(s32 *)(meshes[w.piece].f0c + 4);
    if (w.count != 2) return;
    walls[w.second_wall].y = y;
    meshes[w.second_piece].place.t[1] = *(s32 *)(meshes[w.second_piece].f0c + 4);
}
// Where its lower end is, f368 below its upper one. It hangs straight down whatever the sums say.
static void hang_straight(const rope &r, rope &drawn) {
    const svec &top = r.points[0];
    self->f370 = self->f360 - r.x;
    self->f374 = self->f364 - r.y;
    vec to = {self->f370, self->f374, 0, 0}, way;
    one_long_flat(&to, &way);
    self->f370 = 0;
    self->f374 = way.y;
    s32 down = self->f368 * way.y >> 17;
    drawn.points[1].x = 0;
    drawn.points[1].y = down;
    drawn.points[1].z = top.z;
    self->f360 = r.x + top.x;
    self->f364 = down + r.y + top.y;
}
static void draw_to_end(const rope &r, rope &drawn) {
    const svec &last = r.points[r.count - 1];
    drawn.points[2].x = drawn.points[1].x;
    drawn.points[2].y = last.y;
    drawn.points[2].z = last.z;
}
static void take_upper_end(const rope &r, rope &drawn) {
    drawn.points[0].x = r.points[0].x;
    drawn.points[0].y = r.points[0].y;
    drawn.count = 3;
    drawn.points[0].z = r.points[0].z;
}

static bool is_rope(void) { s32 n = any(rope_count); self->a8 = n; self->a9 = guest_of(&drawn_ropes[n]); return true; }
TRY_WHEN(swing_rope, is_rope())
PORT(80052708) void swing_rope(void) {
    enum { DOWN = 4, UP_ = 8, WEIGHT = 15, FAR_DOWN = 160, PAUSE = 13 };
    s32 n = self->a8, pause = 0, wall_y = 0;
    rope &drawn = *at_address<rope>(self->a9);
    const weights &w = weights_of(drawn);
    obj *o = new_blank();
    insert(o, &scene);
    s32 colours = share_palette(0x800bd870, 256, 0) - 128;
    const texture &t = textures[16];
    o->kind = 2;
    o->file.at = guest_of(&drawn);
    o->u = t.u;
    o->v = t.v;
    o->w = t.w * 2;
    o->h = t.h;
    o->page = t.page;
    o->palette = colours;
    memset(o->r, 64, 12);
    o->clut = palettes[128 + colours].clut;
    {
        const rope &r = ropes[n];
        const svec &last = r.points[r.count - 1];
        drawn.x = r.x;
        drawn.y = r.y;
        drawn.z = r.z;
        drawn.points[0].x = r.points[0].x;
        drawn.points[0].y = r.points[0].y;
        drawn.count = 2;
        drawn.points[0].z = r.points[0].z;
        drawn.points[1].x = last.x;
        drawn.points[1].y = last.y;
        drawn.points[1].z = last.z;
    }
    const s32 high = ropes[n].y, low = high + FAR_DOWN;
    if (drawn.kind & IS_LIFT) wall_y = walls[w.wall].y;
    self->f380 = n;
    self->held = nullptr;
    for (;; sleep(1)) {
        while (!drawn.there) sleep(2);
        rope &r = ropes[n];
        if (!self->held) {
            take_upper_end(r, drawn);
            self->f35c = 0;
            if (drawn.kind & IS_LIFT) {
                if (r.kind & PULLED) {                          // somebody has pulled it
                    r.kind |= GOES_DOWN;
                    if (drawn.y < low) {
                        if (drawn.y == high) {
                            u8 side = side_of_place(meshes[w.piece].place.t[0]);
                            play_sound_at(0x17, 0, side, loudness_from(0x17, meshes[w.piece].place.t[0]));
                        }
                        drawn.y += DOWN;
                        r.y += DOWN;
                        move_weights(w, -WEIGHT);
                    } else {
                        pause = PAUSE;
                        drawn.y = r.y = low;
                    }
                } else if (high >= drawn.y) {                   // it is up
                    drawn.y = r.y = high;
                    weights_at_rest(w, wall_y);
                    pause = 0;
                    r.kind &= ~GOES_DOWN;
                } else if (!pause) {
                    drawn.y -= UP_;
                    r.y -= UP_;
                    move_weights(w, WEIGHT);
                    r.kind &= ~GOES_DOWN;
                } else pause--;
                r.kind &= ~PULLED;
            }
            self->f35c = self->f360 == r.x ? 0 : self->f370 > 0 ? -0x1400 : 0x8400;
            hang_straight(r, drawn);
            draw_to_end(r, drawn);
            continue;
        }
        proc *p = self->held;                                   // somebody hangs on it
        if (++p->f378 > 96) p->f378 = 96;
        if (self->f39c & 0x100) {                               // his feet are on the ground
            self->held->f39c = 0x100;
            if (self->f36c < self->f368) self->f368 = self->f36c;
        }
        drawn.kind &= ~PULLED;
        r.kind &= ~PULLED;
        if (drawn.kind & IS_LIFT) {
            r.kind |= GOES_DOWN;
            if (drawn.y < low && !(self->f39c & 0x100)) {
                if (drawn.y == high) play_sound(0x17, 0, side_of_place(meshes[w.piece].place.t[0]));
                drawn.y += DOWN;
                r.y += DOWN;
                move_weights(w, -WEIGHT);
            } else {
                r.kind |= GOES_DOWN;
                pause = PAUSE;
                if (!(self->f39c & 0x100)) drawn.y = r.y = low;
            }
        }
        take_upper_end(r, drawn);
        self->f35c = self->f360 == r.x ? 0 : self->f370 > 0 ? -0x3400 : 0x6400;
        hang_straight(r, drawn);
        if (r.points[r.count - 1].y + 94 < drawn.points[1].y || self->f368 < 8) {      // off its end
            self->held->f3ec = 12;
            self->held->me->speed = self->f35c >> 1;
            self->held->in_air = 1;
            send(self->held, AT(lose_footing));
            self->held->on_rope = 0;
            self->held->held = nullptr;
            self->held = nullptr;
            continue;
        }
        obj *his = self->held->me, *glow = self->held->glow;
        his->was_x = his->x;
        his->x = self->f360 << 8;
        if (glow) glow->x = self->f360 << 8;
        draw_to_end(r, drawn);
        his->was_y = his->y;
        if (self->f39c & 0x100) { self->f39c = 0; his->y = self->held->ground; }
        else his->y = self->f364 << 8;
        his->z = r.z << 8;
        his->path = 0;
        his->fae = his->dirz = 0;
        his->dirx = 4096;
        if (glow) glow->y = self->f364 << 8;
        self->held->a7 = self->f364 << 8;
        his->gravity = his->speed = his->fall = 0;
    }
}
