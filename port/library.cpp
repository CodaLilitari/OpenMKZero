// The compute-only routines of Sony's libraries, by their documented names: vectors, matrices, the
// geometry unit, packets for the picture. Written from what they are documented to do, and tried
// against the game's own copies (tools/port.py try library).
#include "mkz.h"
#include <math.h>

// ---- angles: 4096 to the circle, and 4096 is 1 ----------------------------------------------------------
// The matrices take sines from a quarter of the circle. The other quarters read it from the far end, one
// step short of the exact place.
static s32 fold(s32 angle) { return angle & 1024 ? ~angle & 1023 : angle & 1023; }

static s32 sine(s32 angle) {
    static s16 quarter[1024];
    if (!quarter[1023])
        for (int i = 0; i < 1024; i++) quarter[i] = (s16)(__builtin_sin(i * 3.14159265358979323846 / 2048) * 4096 + 0.5);
    bool negative = angle < 0;
    if (negative) angle = -angle;
    s32 v = quarter[fold(angle)];
    return negative != !!(angle & 2048) ? -v : v;
}
static s32 cosine(s32 angle) { return sine((angle < 0 ? -angle : angle) + 1024); }

static s32 times(s32 a, s32 b) { return a * b >> 12; }       // cut off, not rounded

PORT(8009a678) matrix *RotMatrix(const svec *r, matrix *m) {                  // about x, then y, then z
    s32 sx = sine(r->x), cx = cosine(r->x), sy = sine(r->y), cy = cosine(r->y), sz = sine(r->z), cz = cosine(r->z);
    s32 a = times(-sy, cz), b = times(-sy, sz);
    m->m[0][0] = times(cy, cz);
    m->m[0][1] = times(-cy, sz);
    m->m[0][2] = sy;
    m->m[1][0] = times(cx, sz) - times(a, sx);
    m->m[1][1] = times(cx, cz) + times(b, sx);
    m->m[1][2] = times(-sx, cy);
    m->m[2][0] = times(sx, sz) + times(a, cx);
    m->m[2][1] = times(sx, cz) - times(b, cx);
    m->m[2][2] = times(cx, cy);
    return m;
}

PORT(8009a908) matrix *RotMatrixYXZ(const svec *r, matrix *m) {               // about y, then x, then z
    s32 sx = sine(r->x), cx = cosine(r->x), sy = sine(r->y), cy = cosine(r->y), sz = sine(r->z), cz = cosine(r->z);
    s32 a = times(sy, sx), b = times(cy, sx);
    m->m[0][0] = times(cy, cz) + times(a, sz);
    m->m[0][1] = times(a, cz) - times(cy, sz);
    m->m[0][2] = times(sy, cx);
    m->m[1][0] = times(cx, sz);
    m->m[1][1] = times(cx, cz);
    m->m[1][2] = -sx;
    m->m[2][0] = times(b, sz) - times(sy, cz);
    m->m[2][1] = times(sy, sz) + times(b, cz);
    m->m[2][2] = times(cy, cx);
    return m;
}

PORT(8009ab98) matrix *RotMatrixZ(s32 angle, matrix *m) {                     // turns m further about z
    s32 s = sine(angle), c = cosine(angle);
    for (int i = 0; i < 3; i++) {
        s32 a = m->m[0][i], b = m->m[1][i];
        m->m[0][i] = (c * a - s * b) >> 12;
        m->m[1][i] = (s * a + c * b) >> 12;
    }
    return m;
}

// The exact ones: the nearest 4096th. (No angle comes closer than 0.0005 to lying between two.)
static s32 nearest(double v) { return v < 0 ? -(s32)(-v * 4096 + 0.5) : (s32)(v * 4096 + 0.5); }
static double turn_of(s32 angle) { return (angle & 4095) * (3.14159265358979323846 / 2048); }
PORT(80099754) s32 rsin(s32 angle) { return nearest(sin(turn_of(angle))); }
PORT(80099820) s32 rcos(s32 angle) { return nearest(cos(turn_of(angle))); }

// The compact ones take less room and are less exact. The camera's glide and the game's own arctangent
// (geometry.cpp) go by them, so their answers are kept as measured: straight pieces for the sine ...
PORT(80099a6c) s32 csin(s32 angle) {
    static const struct { s16 from, slope; s32 start; } pieces[] = {
        {0, 4096, -227329}, {10, 4092, 651385}, {50, 4073, 1521237}, {90, 4038, 2394376}, {131, 3987,
        3260654}, {172, 3923, 4121110}, {209, 3850, 4868438}, {246, 3754, 5706591}, {287, 3650, 6527168},
        {328, 3528, 7332955}, {368, 3393, 8120760}, {408, 3244, 8892609}, {449, 3081, 9636231}, {490, 2949,
        10342132}, {511, 2868, 10402191}, {532, 2713, 11085362}, {573, 2515, 11752590}, {614, 2309,
        12397108}, {654, 2098, 13008013}, {694, 1875, 13583050}, {735, 1638, 14133960}, {776, 1415,
        14631046}, {813, 1195, 15056360}, {850, 945, 15496315}, {891, 706, 15887653}, {932, 455, 16237560},
        {972, 204, 16558565}, {1012, 41, 16729354}};
    bool negative = angle < 0;
    if (negative) angle = -angle;
    s32 a = fold(angle);
    unsigned i = 0;
    while (i + 1 < sizeof pieces / sizeof *pieces && pieces[i + 1].from <= a) i++;
    s32 v = (pieces[i].start + a * pieces[i].slope) >> 12;
    return negative != !!(angle & 2048) ? -v : v;
}

// ... and steps for the arctangent of a / 4096.
struct piece { s32 from; s16 angle; };
#include "arctangent.inc"

PORT(80099cc4) s32 catan(s32 a) {
    const piece *steps = a < 0 ? below : above;
    size_t low = 0, high = a < 0 ? sizeof below / sizeof *below : sizeof above / sizeof *above;
    s32 size = a < 0 ? -a : a;
    if (a == (s32)0x80000000) size = 0x7fffffff;
    while (high - low > 1) {
        size_t middle = (low + high) / 2;
        if (steps[middle].from <= size) low = middle; else high = middle;
    }
    return steps[low].angle;
}

// ---- lengths --------------------------------------------------------------------------------------------
// A square root from the number's top 8 bits
static s32 leading(u32 v) { return v ? __builtin_clz(v) : 32; }

// The square of something very far away runs over and comes out negative. The disc's copy then reads the sines
// that lie in front of its roots, and the game goes by what it finds: a floor beyond the level may count as near.
static s32 root_of_negative(s32 a) {
    s32 shift = leading(~a) & ~1, place = shift < 24 ? a >> (24 - shift) : a * (1 << (shift - 24));
    return rsin(place + 1006) << ((31 - shift) / 2) >> 12;
}

PORT(80099e28) s32 SquareRoot0(s32 a) {
    if (a == 0 || a == -1) return 0;
    if (a < 0) return root_of_negative(a);
    s32 shift = leading(a) & ~1, top = (u32)a << shift >> 24;
    return (s32)(__builtin_sqrt(top / 64.0) * 4096) << ((31 - shift) / 2) >> 12;
}

// A vector 4096 long in the direction of v. The answer is the square of v's length.
// Only the lower halves of its parts count.
static s32 one_long(const vec *v, s32 *x, s32 *y, s32 *z) {
    s32 a = (s16)v->x, b = (s16)v->y, c = (s16)v->z, square = a * a + b * b + c * c;
    if (!square) { *x = *y = *z = 0; return 0; }
    s32 shift = leading(square) & ~1, top = (u32)square << shift >> 24, half = (31 - shift) / 2;
    s32 k = (s32)(4096 / __builtin_sqrt(top / 64.0));
    *x = a * k >> half;
    *y = b * k >> half;
    *z = c * k >> half;
    return square;
}

PORT(80099f58) s32 VectorNormal(const vec *v, vec *out) { return one_long(v, &out->x, &out->y, &out->z); }
PORT(80099f44) s32 VectorNormalS(const vec *v, svec *out) {
    s32 x, y, z, square = one_long(v, &x, &y, &z);
    out->x = x;
    out->y = y;
    out->z = z;
    return square;
}

// ---- matrices --------------------------------------------------------------------------------------------
PORT(8009a2b8) matrix *TransMatrix(matrix *m, const vec *v) {
    m->t[0] = v->x;
    m->t[1] = v->y;
    m->t[2] = v->z;
    return m;
}

PORT(8009a2e8) matrix *ScaleMatrix(matrix *m, const vec *v) {
    for (int i = 0; i < 3; i++) {
        m->m[i][0] = m->m[i][0] * v->x >> 12;
        m->m[i][1] = m->m[i][1] * v->y >> 12;
        s32 last = m->m[i][2] * v->z >> 12;
        m->m[i][2] = last;
        if (i == 2) m->pad = last >> 16;                       // the last one is written as a word
    }
    return m;
}

// ---- the geometry unit ----------------------------------------------------------------------------------
static u32 pair(s32 low, s32 high) { return (u16)low | (u32)high << 16; }

static void nine(const matrix *m, int first) {
    gte_write_ctrl(cpu, first, pair(m->m[0][0], m->m[0][1]));
    gte_write_ctrl(cpu, first + 1, pair(m->m[0][2], m->m[1][0]));
    gte_write_ctrl(cpu, first + 2, pair(m->m[1][1], m->m[1][2]));
    gte_write_ctrl(cpu, first + 3, pair(m->m[2][0], m->m[2][1]));
    gte_write_ctrl(cpu, first + 4, pair(m->m[2][2], m->pad));
}

PORT(8009a418) void SetRotMatrix(const matrix *m) { nine(m, 0); }
PORT(8009a448) void SetColorMatrix(const matrix *m) { nine(m, 16); }
PORT(8009a478) void SetTransMatrix(const matrix *m) {
    for (int i = 0; i < 3; i++) gte_write_ctrl(cpu, 5 + i, (u32)m->t[i]);
}
PORT(8009a5a8) void SetBackColor(s32 r, s32 g, s32 b) {
    gte_write_ctrl(cpu, 13, (u32)r << 4);
    gte_write_ctrl(cpu, 14, (u32)g << 4);
    gte_write_ctrl(cpu, 15, (u32)b << 4);
}
PORT(8009a5c8) void SetFarColor(s32 r, s32 g, s32 b) {
    gte_write_ctrl(cpu, 21, (u32)r << 4);
    gte_write_ctrl(cpu, 22, (u32)g << 4);
    gte_write_ctrl(cpu, 23, (u32)b << 4);
}
PORT(8009a5e8) void SetGeomOffset(s32 x, s32 y) {
    gte_write_ctrl(cpu, 24, (u32)x << 16);
    gte_write_ctrl(cpu, 25, (u32)y << 16);
}
PORT(8009a608) void SetGeomScreen(s32 h) { gte_write_ctrl(cpu, 26, (u32)h); }

// A point of the level on the screen: where, how much it fades, and a fourth of its distance
PORT(8009a618) s32 RotTransPers(const svec *v, u32 *screen, s32 *fade, u32 *flag) {
    gte_write_data(cpu, 0, pair(v->x, v->y));
    gte_write_data(cpu, 1, (u32)(s32)v->z);
    gte_command(cpu, 0x0180001, 0x8009a618);
    *screen = gte_read_data(cpu, 14);
    *fade = (s32)gte_read_data(cpu, 8);
    *flag = gte_read_ctrl(cpu, 31);
    return (s32)gte_read_data(cpu, 19) >> 2;
}

PORT(8009a648) void RotTrans(const svec *v, vec *out, u32 *flag) {
    gte_write_data(cpu, 0, pair(v->x, v->y));
    gte_write_data(cpu, 1, (u32)(s32)v->z);
    gte_command(cpu, 0x0480012, 0x8009a648);
    out->x = (s32)gte_read_data(cpu, 25);
    out->y = (s32)gte_read_data(cpu, 26);
    out->z = (s32)gte_read_data(cpu, 27);
    *flag = gte_read_ctrl(cpu, 31);
}

// out = a * b. a stays in the geometry unit.
PORT(8009a158) matrix *MulMatrix0(const matrix *a, const matrix *b, matrix *out) {
    s16 made[3][3];
    nine(a, 0);
    for (int column = 0; column < 3; column++) {
        gte_write_data(cpu, 0, pair(b->m[0][column], b->m[1][column]));
        gte_write_data(cpu, 1, (u32)(s32)b->m[2][column]);
        gte_command(cpu, 0x0486012, 0x8009a158);
        for (int i = 0; i < 3; i++) made[i][column] = (s16)gte_read_data(cpu, 9 + i);
    }
    memcpy(out->m, made, sizeof made);
    out->pad = made[2][2] >> 15;                                // the last one is written as a word
    return out;
}

PORT(8009a268) void ReadRotMatrix(matrix *m) {
    for (int i = 0; i < 5; i++) { u32 v = gte_read_ctrl(cpu, i); memcpy((u8 *)m + 4 * i, &v, 4); }
    for (int i = 0; i < 3; i++) m->t[i] = (s32)gte_read_ctrl(cpu, 5 + i);
}

// Fog between two distances for a picture plane h away
PORT(800998c0) void SetFogNearFar(s32 near_, s32 far_, s32 h) {
    s32 range = far_ - near_;
    if (range < 100) return;
    s32 a = (-near_ * far_ / range << 8) / h;
    gte_write_ctrl(cpu, 27, (u32)(a > 0x7fff ? 0x7fff : a < -0x8000 ? -0x8000 : a));
    gte_write_ctrl(cpu, 28, (u32)((far_ << 12) / range << 12));
}

NOT_TRIED(80099da0, it starts the geometry unit)
PORT(80099da0) void InitGeom(void) {                            // the values it is documented to begin with
    enum { OFFSET_X = 24, OFFSET_Y, DISTANCE, FOG_SLOPE, FOG_START, THIRD, FOURTH };
    gte_write_ctrl(cpu, OFFSET_X, 0);
    gte_write_ctrl(cpu, OFFSET_Y, 0);
    gte_write_ctrl(cpu, DISTANCE, 1000);
    gte_write_ctrl(cpu, FOG_SLOPE, 0xffffef9e);
    gte_write_ctrl(cpu, FOG_START, 0x1400000);
    gte_write_ctrl(cpu, THIRD, 0x155);
    gte_write_ctrl(cpu, FOURTH, 0x100);
}
LEFT_OVER(main, 0x800d7cd0, 0x800d7cd4, where InitGeom was called from)

// ---- packets for the picture ------------------------------------------------------------------------------
PORT(8009bdc4) void SetPolyF4(packet *p) { p->length = 5; p->code = 0x28; }
PORT(8009bdd8) void SetPolyFT4(packet *p) { p->length = 9; p->code = 0x2c; }
PORT(8009bdec) void SetPolyG4(packet *p) { p->length = 8; p->code = 0x38; }
PORT(8009be00) void SetPolyGT4(packet *p) { p->length = 12; p->code = 0x3c; }
PORT(8009bf08) void SetLineF4(packet *p) {
    p->length = 6;
    p->code = 0x4c;
    memset((u8 *)p + 24, 0x55, 4);
}
PORT(8009bd24) void SetSemiTrans(packet *p, s32 on) { p->code = on ? p->code | 2 : p->code & ~2; }
PORT(8009bf48) void SetDrawTPage(packet *p, s32 on_screen, s32 dither, s32 page) {
    u32 word = 0xe1000000 | (dither ? 0x200 : 0) | (on_screen ? 0x400 : 0) | (page & 0x9ff);
    p->length = 1;
    memcpy(&p->r0, &word, 4);
}

PORT(8009bb44) u16 GetTPage(s32 colours, s32 blend, s32 x, s32 y) {
    return (colours & 3) << 7 | (blend & 3) << 5 | (y & 0x100) >> 4 | (x & 0x3ff) >> 6 | (y & 0x200) << 2;
}
PORT(8009bb80) u16 GetClut(s32 x, s32 y) { return y << 6 | (x >> 4 & 0x3f); }

// ---- where to draw, and what is shown -----------------------------------------------------------------------
LIMITS(8009af94, 1: 0..1023, 2: 0..511, 3: 0..1024, 4: 0..512)
PORT(8009af94) drawn_area *SetDefDrawEnv(drawn_area *a, s32 x, s32 y, s32 w, s32 h) {
    *a = {{(s16)x, (s16)y, (s16)w, (s16)h}, (s16)x, (s16)y, {0, 0, 0, 0}, GetTPage(0, 0, 640, 0), 1, h <= 256, 0, 0, 0, 0};
    return a;
}
LIMITS(8009b04c, 1: 0..1023, 2: 0..511, 3: 0..1024, 4: 0..512)
PORT(8009b04c) shown_area *SetDefDispEnv(shown_area *a, s32 x, s32 y, s32 w, s32 h) {
    *a = {{(s16)x, (s16)y, (s16)w, (s16)h}, {0, 0, 0, 0}, 0, 0, {0, 0}};
    return a;
}

NOT_TRIED(8009b44c, the original draws an empty list)
PORT(8009b44c) void FntFlush(s32 stream) {}                     // the makers' own notes on the screen: nothing prints any
LEFT_OVER(main, 0x800d673c, 0x800d6740, the end of that empty list)

// ---- the C library ------------------------------------------------------------------------------------------
LIMITS(8009f31c, 2: -5..0x800)
PORT(8009f31c) void *copy_bytes(u8 *to, const u8 *from, s32 count) {
    if (!to) return nullptr;
    for (s32 i = 0; i < count; i++) to[i] = from[i];
    return to;
}
LIMITS(8009f32c, 2: -5..0x800)
PORT(8009f32c) void *fill_bytes(u8 *to, u8 value, s32 count) {
    return to && count > 0 ? memset(to, value, count) : nullptr;
}

// ---- pictures into video memory ------------------------------------------------------------------------------
// The rectangle has to be in the game's memory for whoever reads it there.
struct in_ram { rect *r; in_ram(s32 x, s32 y, s32 w, s32 h) {
    cpu->r[29] -= 16;
    r = at_address<rect>(cpu->r[29]);
    *r = {(s16)x, (s16)y, (s16)w, (s16)h};
} ~in_ram() { cpu->r[29] += 16; } };

void load_image(s32 x, s32 y, s32 w, s32 h, u32 from) { in_ram where(x, y, w, h); guest<>(0x8009c9bc, where.r, from); }
void clear_image(s32 x, s32 y, s32 w, s32 h) { in_ram where(x, y, w, h); guest<>(0x8009c88c, where.r, 0, 0, 0); }

PORT(8009aec4) u16 LoadClut(u32 from, s32 x, s32 y) {
    load_image(x, y, 256, 1, from);
    return GetClut(x, y);
}
LIMITS(8009add8, 1: 0..2, 5: 0..1024)
PORT(8009add8) u16 LoadTPage(u32 from, s32 colours, s32 blend, s32 x, s32 y, s32 w, s32 h) {
    load_image(x, y, colours == 0 ? w >> 2 : colours == 1 ? w >> 1 : w, h, from);
    return GetTPage(colours, blend, x, y);
}

// ---- waiting ------------------------------------------------------------------------------------------------
extern "C" {
#include "hooks.h"
}
void wait_for_event(u32 where) { mkz_spins = 0; psx_wait_event(cpu, where); }
