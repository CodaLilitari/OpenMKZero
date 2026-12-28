// Enemies too big to be pictures: how their pieces move, and whether they and the hero reach each other.
#include "giants.h"

// ---- motions ------------------------------------------------------------------------------------------------------------
static s16 ten_bits(const u8 *from, s32 n) {                    // a sign and nine bits of 1/256
    s32 bit = n * 10, v = (from[bit >> 3] << 8 | from[(bit >> 3) + 1]) >> (6 - (bit & 7)), size = (v & 0x1ff) << 4;
    return v & 0x200 ? -size : size;
}
static s32 take_pose(s32 frame) {                               // all pieces of self's object
    mesh *m = (mesh *)(void *)(picture *)self->me->pic;
    const motion *all = now_playing();
    m->f44 = frame;
    for (s32 n = 0; n < all->pieces; n++, m++) {
        const pose &p = all->first[n * all->frames + frame];
        for (s32 i = 0; i < 9; i++) m->place.m[i / 3][i % 3] = ten_bits(p.turned, i);
        m->place.t[0] = p.x;
        m->place.t[1] = p.y;
        m->place.t[2] = p.z;
    }
    return frame;
}
static s32 pose_now(void) { return ((mesh *)(void *)(picture *)self->me->pic)->f44; }
// The answer is the pose's number. The first one, 0, is only where the motion comes from.
static bool any_giant(void) {
    static const u8 motions[] = {0, 1, 2, 4, 5, 9, 15, 18, 20};
    if (!S32(0x800d7670) || !U32(0x800d7e40)) return false;
    self->me = giant_obj;
    self->script.at = U32(0x800d7e40) + table<u32>(U32(0x800d7e40))[motions[any(sizeof motions)]];
    giant_pieces->f44 = any(now_playing()->frames);
    return true;
}
TRY_WHEN(next_pose, any_giant())
PORT(8008737c) s32 next_pose(void) { s32 n = pose_now() + 1; return take_pose(n >= now_playing()->frames ? 1 : n); }
TRY_WHEN(pose_before, any_giant())
PORT(800877ac) s32 pose_before(void) { s32 n = pose_now() - 1; return take_pose(n <= 0 ? now_playing()->frames : n); }
TRY_WHEN(play_motion_back, any_giant())
PORT(80087bd8) void play_motion_back(void) { s32 n; do { n = pose_before(); sleep(2); } while (n >= 2); }
TRY_WHEN(play_motion, any_giant())
PORT(80087c18) void play_motion(void) {
    const motion *m = now_playing();
    s32 n;
    do { n = next_pose(); sleep(2); } while (n < m->frames - 1);
}
TRY_WITH(set_motion, 0, U32(0x800d7e40) ? U32(0x800d7e40) : U32(WEAPONS))
LIMITS(80087c78, 1: 0..21)
PORT(80087c78) void set_motion(const s32 *file, s32 n) { self->script.at = guest_of(file) + file[n]; }

TRY_WHEN(turn_giant, any_giant())
PORT(80089e88) s32 turn_giant(void) {                         // 0: he has turned. When the hero changes sides he turns back
    s32 back = 0;
    const motion *m = now_playing();
    for (;;) {
        if (faces_hero() == (back ? NO : YES)) back ^= 1;
        s32 n = back ? pose_before() : next_pose();
        if (S32(0x800d7670) && (n == 14 || n == 32 || n == 53)) stamp(n == 32 ? 6 : 11);
        sleep(2);
        if (back ? n < 2 : n >= m->frames - 1) return back;
    }
}

// ---- who reaches whom ---------------------------------------------------------------------------------------------------
// The places also go to variables that nobody reads any more.
static void note_place(vec *v, s32 x, s32 y, s32 z) { v->x = x; v->y = y; v->z = z; }
static void note_corners(u32 to, s32 left, s32 top, s32 right, s32 bottom) {
    svec *c = table<svec>(to);
    c[0].x = left; c[0].y = top; c[0].z = 0;
    c[1].x = right; c[1].y = bottom; c[1].z = 0;
}
enum : u32 { BODY = 0x8012e8d8, BODY_CORNERS = 0x8012e810, STRIKER = 0x8012e948, BLOW_CORNERS = 0x8012e908 };
static void narrower(s32 *left, s32 *right) {
    if (!slides(hero->action)) narrow(left, right, absolute(*right - *left), 1);
}
static bool has_giant(void) { return giant_obj.at >> 24 == 0x80; }
TRY_WHEN(piece_touches, has_giant())
PORT(80087058) u16 piece_touches(const reach *r, s32 x, s32 y) {
    s32 top = top_of(hero_obj), bottom = bottom_of(hero_obj), left = left_of(hero_obj), right = right_of(hero_obj);
    narrower(&left, &right);
    s32 at_x = hero_obj->x >> 8, at_y = hero_obj->y >> 8;
    note_place(table<vec>(BODY), at_x, at_y, hero_obj->z >> 8);
    note_corners(BODY_CORNERS, left - at_x, top - at_y, right - at_x, bottom - at_y);
    top = top_edge(hero_obj) >> 8;
    bottom = bottom_edge(hero_obj) >> 8;
    left = left_edge(hero_obj) >> 8;
    right = right_edge(hero_obj) >> 8;
    narrower(&left, &right);
    if (!(giant_obj->flags & MIRRORED)) x += r->ahead;
    note_place(table<vec>(STRIKER), x, y, giant_obj->z >> 8);
    note_corners(BLOW_CORNERS, r->left, r->top + FEET, r->right, r->bottom + FEET);
    return right < x + r->left * 2 || bottom < y + r->top * 2 + 2 * FEET || x + r->right * 2 < left || y + r->bottom * 2 + 2 * FEET < top ? NO : YES;
}
struct blow { s16 x, y, w, h; };                                // the box of one. See blows.cpp
TRY_WITH(reaches_giant, 0, U32(U32(0x80010fc8 + self->me->chr * 4) + any(24) * 4))
TRY_WHEN(reaches_giant, has_giant())
PORT(800866f8) u16 reaches_giant(const blow *b, s32 from, s32 to, s32 height, s32 lift) {
    bool to_left = hero_obj->flags & MIRRORED, giant_to_left = giant_obj->flags & MIRRORED;
    s32 at_x = hero_obj->x >> 8, at_y = hero_obj->y >> 8, x = giant_obj->x >> 8, y = giant_obj->y >> 8;
    note_place(table<vec>(STRIKER), at_x, at_y, hero_obj->z >> 8);
    s16 side = (to_left ? -b->x : b->x - b->w) * 90 / 100, top_ = b->y * 94 / 100;
    note_corners(BLOW_CORNERS, side, top_, side + b->w * 90 / 100, top_ + b->h * 94 / 100);
    s32 top = at_y + b->y * 94 * 2 / 100, left = to_left ? at_x - b->x * 90 * 2 / 100 : at_x + (b->x - b->w) * 90 * 2 / 100;
    note_place(table<vec>(BODY), x, y, giant_obj->z >> 8);
    s32 one = giant_to_left ? x + from * 2 : x - from * 2, other = giant_to_left ? x + to * 2 : x - to * 2;
    note_corners(BODY_CORNERS, giant_to_left ? from : -from, height - lift + FEET, giant_to_left ? to : -to, FEET);
    s32 his_left = other < one ? other : one, his_right = other < one ? one : other;
    return his_right >= left && y + 2 * FEET >= top && left + b->w * 90 * 2 / 100 >= his_left &&
           top + b->h * 94 * 2 / 100 >= y + height * 2 - lift + 2 * FEET ? YES : NO;
}
