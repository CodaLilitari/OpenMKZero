// Letters, numbers and small pictures on the screen, in front of everything.
#include "mkz.h"

GLOBAL(s32, text_x, 0x800d7e30);
GLOBAL(s32, text_y, 0x800d7e34);
GLOBAL(s32, text_gap, 0x800d8120);                              // between two letters
GLOBAL(ptr<sprite>, last_letter, 0x800d8040);
enum { TEXT_LIGHT = 272, SMALL_COLOURS = 449, SMALL_A = 800, SMALL_0 = 826, SMALL_QUOTE = 849 };     // palettes, and textures

PORT(800297cc) void text_at(s32 x, s32 y, s32 gap) { text_x = x; text_y = y; text_gap = gap; }

PORT(8007a818) void tint_letter(sprite *q, s32 light) {
    q->r = q->r * light / 128;
    q->g = q->g * light / 128;
    q->b = q->b * light / 128;
}

static s32 width_of(s32 picture) { return (u16)textures[picture].w >> 8; }
static sprite *put_letter(s32 picture, s32 palette) {
    const texture &t = textures[picture];
    sprite *q = (sprite *)new_packet();
    q->length = 4;
    q->code = 0x64;
    q->r = q->g = q->b = 128;
    q->x = text_x;
    q->y = text_y;
    q->u = t.u;
    q->v = t.v;
    q->w = width_of(picture);
    q->h = t.h;
    q->clut = palettes[palette].clut;
    link_in(drawing->order[0], q);
    s32 light = brightness[palettes[TEXT_LIGHT].row];
    if (light != 128) tint_letter(q, light);
    packet *mode = new_packet();
    SetDrawTPage(mode, 1, 0, t.page);
    link_in(drawing->order[0], mode);
    text_x += q->w + text_gap;
    return q;
}

// A big letter's picture, counted from the font's A. Whatever has none is a space.
static bool letter(u8 c, s32 *n) {
    static const struct { u8 c, n; } others[] = {{'.', 32}, {',', 33}, {':', 26}, {';', 37}, {'-', 41}, {'~', 38}, {'^', 39}, {'@', 40}, {'{', 43}, {'}', 44}};
    if (c >= 'A' && c <= 'Z') { *n = c - 'A'; return true; }
    if (c >= '0' && c <= '9') { *n = c - '0' - 10; return true; }
    for (const auto &o : others) if (o.c == c) { *n = o.n; return true; }
    return false;
}
enum side { FROM_LEFT, CENTRED, FROM_RIGHT };

NOT_TRIED(800297e0, it is given a line of text and a font)
PORT(800297e0) s32 print_big(const u8 *text, s32 x, s32 y, s32 gap, u32 colours, s32 font, s32 where) {        // its width
    s32 palette = share_palette(colours + 4, 256, 0), wide = 0, space = width_of(font), n;
    for (const u8 *c = text; *c; c++) wide += letter(*c, &n) ? width_of(font + n) + gap : space;
    text_at(where == FROM_LEFT ? x : where == CENTRED ? x - wide / 2 : x - wide, y, gap);
    for (const u8 *c = text; *c; c++)
        if (letter(*c, &n)) last_letter = put_letter(font + n, palette);
        else text_x += space;
    return wide;
}

NOT_TRIED(80029cc4, it is given a line of text)
PORT(80029cc4) void print_small(const u8 *text) {
    s32 space = width_of(SMALL_A);
    for (; *text; text++) {
        u8 c = *text;
        s32 n = c >= 'A' && c <= 'Z' ? SMALL_A + c - 'A' : c >= '0' && c <= '9' ? SMALL_0 + c - '0' : c == '\'' ? SMALL_QUOTE : 0;
        if (n) last_letter = put_letter(n, SMALL_COLOURS);
        else text_x += space;
    }
}
LIMITS(80029f58, 1: 1..8)
PORT(80029f58) void print_number(s32 number, s32 digits) {      // its digits stand in it as they would in base 16
    for (s32 i = digits - 1; i >= 0; i--) {
        s32 v = number >> 4 * i & 15;
        put_letter(v < 10 ? SMALL_0 + v : SMALL_A + v - 10, SMALL_COLOURS);
    }
}
LIMITS(8002a1b4, 1: 1..8, 2: 800..840)
PORT(8002a1b4) void print_big_number(s32 number, s32 digits, s32 font, u32 colours) {
    s32 palette = share_palette(colours + 4, 256, 0);
    for (s32 i = digits - 1; i >= 0; i--) {
        s32 v = number >> 4 * i & 15;
        put_letter(v < 10 ? font + v : font + v - 10, palette);
    }
}
LIMITS(8002a444, 0: 0..1299, 1: 128..500)
PORT(8002a444) void put_small_picture_here(s32 picture, s32 palette) { last_letter = put_letter(picture, palette); }

// ---- palettes that several objects use: nobody uses one any more ----------------------------------------------------------------
PORT(80028c2c) void forget_shared_palettes(void) { memset(table<u8>(0x800d8a30), 0, 64 * 8); }

// ---- the thin letters of the menus, and pieces of their frames --------------------------------------------------------------------
// A piece of a picture that is blended with what is behind it. turned: 1 left to right, 2 upside down
LIMITS(8004a920, 1: 0..1299)
PORT(8004a920) void put_piece(u32 colours, s32 picture, s16 x, s16 y, s32 turned) {
    s16 palette = share_palette(colours + 4, 256, 0);
    packet *q = new_packet();
    q->length = 12;
    q->code = 0x3c;
    const texture &t = textures[picture];
    SetSemiTrans((packet *)drawing->next, 1);                   // the one after it, by mistake
    q->clut = palettes[palette].clut;
    memset(&q->r0, 128, 3);
    memset(&q->r1, 128, 3);
    memset(&q->r2, 128, 3);
    memset(&q->r3, 128, 3);
    q->page = t.page;
    s16 wide = (u16)t.w >> 8, left = x, right = x + wide, top = y, bottom = y + t.h;
    q->x0 = q->x2 = turned & 1 ? right : left;
    q->x1 = q->x3 = turned & 1 ? left : right;
    q->y0 = q->y1 = turned & 2 ? bottom : top;
    q->y2 = q->y3 = turned & 2 ? top : bottom;
    set_corners(q, t.u, t.v, wide, t.h);
    link_in(drawing->order[2], q);
}

enum { THIN_A = 978, THIN_COMMA = 1014, THIN_POINT = 1015, THIN_ASK = 1016, THIN_DASH = 1025, THIN_QUOTE = 1027,
    THIN_1 = 1004, THIN_0 = 1013 };
static s32 thin_letter(u8 c) {
    switch (c) {
    case ',': return THIN_COMMA;
    case '.': return THIN_POINT;
    case '-': return THIN_DASH;
    case '\'': return THIN_QUOTE;
    case '?': return THIN_ASK;
    case '0': return THIN_0;
    default: return c > '0' && c <= '9' ? THIN_1 + c - '1' : THIN_A + c - 'A';
    }
}
static s32 thin_width_of(s32 picture) { return textures[picture].w >> 8; }

NOT_TRIED(8004acd4, it is given a line of text)
PORT(8004acd4) void print_thin(const u8 *text, s32 x, s32 y, s32 gap, u32 colours) {
    for (; *text; text++) {
        if (*text == ' ') { x += (u16)textures[THIN_A].w >> 8; continue; }
        s32 picture = thin_letter(*text), lower = *text == ',' || *text == '.' ? 6 : *text == '-' ? 3 : 0;
        put_piece(colours, picture, x, y + lower, 0);
        x += thin_width_of(picture) + gap;
    }
}
NOT_TRIED(8004aeec, it is given a line of text)
PORT(8004aeec) s32 thin_width(const u8 *text, s32 gap) {
    s32 wide = 0;
    for (; *text; text++) {
        if (*text == ' ') { wide += (u16)textures[THIN_A].w >> 8; continue; }
        // it takes each digit for the next one, which is as wide
        wide += thin_width_of(*text >= '0' && *text <= '9' ? THIN_1 + *text - '0' : thin_letter(*text)) + gap;
    }
    return wide;
}
