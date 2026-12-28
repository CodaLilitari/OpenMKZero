// What is where in video memory: pictures and palettes.
//
// Right of the two screens lie twelve pages, six and six. Each is divided into 8 by 8 cells of 32 by 32
// points, and a map notes which are taken: 1 by a picture, 2 for good.
#include "mkz.h"

enum { PAGES = 12, CELLS = 8, FOR_GOOD = 2 };
typedef s16 page_map[CELLS][CELLS];
TABLE(page_map, taken, 0x800d83b0, PAGES);

// Rows of video memory that hold a palette: its kind and how many sixteens of colours are in use
TABLE(s16, palette_rows, 0x800d89b0, 64);
struct shared { s32 source; u16 users; s16 palette; };           // a palette that several objects use
TABLE(shared, shared_palettes, 0x800d8a30, 64);
GLOBAL(s32, last_row, 0x800d8030);

GLOBAL(s32, blending, 0x800d75f0);
GLOBAL(s32, packed_palettes, 0x800d75e0);      // several short palettes share a row
GLOBAL(s32, last_width, 0x800d806c);
GLOBAL(s32, last_page, 0x800d8098);
GLOBAL(s32, next_slot, 0x800d7d34);
GLOBAL(s32, next_palette, 0x800d765c);

static s32 cells(s32 size) { return (size >> 5) + ((size & 31) != 0); }
static s32 page_x(s32 page) { return page % 6 * 128; }
static s32 page_y(s32 page) { return page / 6 * 256; }

static bool is_free(const page_map &map, s32 column, s32 row, s32 wide, s32 high) {
    for (s32 y = 0; y < high; y++)
        for (s32 x = 0; x < wide; x++)
            if (map[row + y][column + x]) return false;
    return true;
}
static void mark(page_map &map, s32 column, s32 row, s32 wide, s32 high, s16 how) {
    for (s32 y = 0; y < high; y++)
        for (s32 x = 0; x < wide; x++) map[row + y][column + x] = how;
}

// The first free place for so many cells, page by page
struct place { s32 page, column, row; };
static bool find_place(s32 wide, s32 high, s32 columns, place *p) {
    for (p->page = 0; p->page < PAGES; p->page++)
        for (p->row = 0; p->row <= CELLS - high; p->row++)
            for (p->column = 0; p->column <= columns - wide; p->column++)
                if (is_free(taken[p->page], p->column, p->row, wide, high)) return true;
    return false;
}

PORT(80027cb8) void clear_pages(void) {
    memset(at_address<u8>(U32(0x800d8078)), 0, 0x8000);
    clear_image(320, 0, 704, 512);
    guest<>(0x8009c6f8, 0);
}

// ---- pictures ------------------------------------------------------------------------------------------
// 256 colours, wherever there is room
PORT(80027d30) void load_picture(u32 from, s16 w, s16 h, s16 slot) {
    texture &t = textures[slot];
    place at;
    s32 wide = cells(w), high = cells(h);
    if (!find_place(wide, high, CELLS, &at)) {
        r80020e48();
        t.page = GetTPage(1, 0, 384, 0);
        t.u = t.v = 0;
        return;
    }
    mark(taken[at.page], at.column, at.row, wide, high, 1);
    t.page = GetTPage(1, blending, page_x(at.page) + 256, page_y(at.page));
    t.u = at.column << 5;
    t.v = at.row << 5;
    t.x = page_x(at.page) + at.column * 16 + 256;
    t.y = page_y(at.page) + (at.row << 5);
    t.w = w >> 1;
    t.h = h;
    t.used = 1;
    last_page = t.page;
    last_width = w;
    load_image(t.x, t.y, t.w, h, from);
}

// 16 colours: four times as many points to a word
PORT(80028248) void load_small_picture(u32 from, s16 w, s16 h, s16 slot) {
    texture &t = textures[slot];
    place at;
    s32 half = w >> 1, wide = cells(half), high = cells(h);
    if (!find_place(wide, high, CELLS / 2, &at)) {
        r80020e48();
        t.page = GetTPage(1, 0, 384, 0);
        t.u = t.v = 0;
        return;
    }
    mark(taken[at.page], at.column, at.row, wide, high, 1);
    t.page = GetTPage(0, blending, page_x(at.page) + 256, page_y(at.page));
    t.u = at.column << 6;
    t.v = at.row << 5;
    t.x = page_x(at.page) + at.column * 16 + 256;
    t.y = page_y(at.page) + (at.row << 5);
    t.w = half >> 1;
    t.h = h;
    last_page = t.page;
    last_width = half;
    load_image(t.x, t.y, t.w, h, from);
}

// The level's own pictures come with their places. A width of 0 means 256; what is above the width's
// lower byte is kept with it.
static s32 real_width(s32 w) { return w & 255 ? w & 255 : 256; }

PORT(80028010) void put_picture(u32 from, s32 w, u16 h, s16 slot, s32 u, s32 v, s32 page) {
    texture &t = textures[slot];
    s32 wide = real_width(w) >> 1;
    t.page = GetTPage(1, blending, (page >> 1) << 7, (page & 1) << 8);
    t.u = u;
    t.v = v | u >> 8;
    t.x = ((page >> 1) << 7) + (u >> 1);
    t.y = ((page & 1) << 8) + v;
    t.w = wide | (w & ~255);
    t.h = h;
    t.used = 1;
    t.users = 2;
    load_image(t.x, t.y, wide, h, from);
}

PORT(80028148) void note_picture(s16 w, u16 h, s16 slot, s32 u, s32 v, s32 page) {
    texture &t = textures[slot];
    t.page = GetTPage(1, blending, (page >> 1) << 7, (page & 1) << 8);
    t.u = u;
    t.v = v | u >> 8;
    t.x = ((page >> 1) << 7) + (u >> 1);
    t.y = ((page & 1) << 8) + v;
    t.w = w >> 1;
    t.h = h;
    t.users = 2;
}

// 16 colours: two pages of them lie side by side where one of the others would
static void note_small(texture &t, s32 u, s32 v, s32 page) {
    s32 at = u < 128 ? u * 2 : (u - 128) * 2;
    t.page = u < 128 ? GetTPage(0, blending, (page >> 1) << 7, (page & 1) << 8) : GetTPage(0, blending, page << 6 | 64, (page & 1) << 8);
    t.u = at;
    t.v = v | at >> 8;
    t.x = ((page >> 1) << 7) + (u >> 1);
    t.y = ((page & 1) << 8) + v;
}

PORT(80028528) void put_small_picture(u32 from, s32 w, u16 h, s16 slot, s32 u, s32 v, s32 page) {
    texture &t = textures[slot];
    s32 wide = real_width(w) >> 2;
    note_small(t, u, v, page);
    t.w = wide | (w & ~255);
    t.h = h;
    load_image(t.x, t.y, wide, h, from);
    t.used = 1;
    t.users = 1;
}

PORT(800286a0) void note_small_picture(s16 w, u16 h, s16 slot, s32 u, s32 v, s32 page) {
    texture &t = textures[slot];
    note_small(t, u, v, page);
    t.w = w >> 2;
    t.h = h;
    t.users = 1;
}

// A slot for a picture of this size that will be loaded later, or -1
PORT(800287e8) s32 reserve_slot(s16 w, s16 h) {
    for (s32 slot = 0x200; slot < 0x300; slot++) {              // one that is there already and free again
        texture &t = textures[slot];
        if (!t.used && t.users > 0 && t.w >= w >> 1 && t.h >= h) { t.used = 1; return slot; }
    }
    s32 slot;
    do slot = (next_slot++ & 255) + 0x200;
    while (textures[slot].used || textures[slot].users > 0);
    texture &t = textures[slot];
    t.used = 1;
    place at;
    s32 wide = cells(w), high = cells(h);
    if (!find_place(wide, high, CELLS, &at) || (at.page != 5 && at.page != 11)) return -1;
    mark(taken[at.page], at.column, at.row, wide, high, 1);
    t.page = GetTPage(1, blending, page_x(at.page) + 256, page_y(at.page));
    t.u = at.column << 5;
    t.v = at.row << 5;
    last_width = w;
    t.w = w >> 1;
    t.h = h;
    t.x = page_x(at.page) + at.column * 16 + 256;
    t.y = page_y(at.page) + (at.row << 5);
    return slot;
}

LIMITS(80028b2c, 0: 0..0x2ff)
PORT(80028b2c) void free_slot(s32 slot) {
    texture &t = textures[slot];
    if (!t.used) return;
    t.used = 0;
    if (t.users > 0) return;
    t.x -= 256;
    s32 page = t.x >> 7;
    if (t.y >> 8) page += 6;
    s32 column = (t.x & 127) >> 4, row = (t.y & 255) >> 5, wide = cells((s16)(t.w * 2)), high = cells(t.h);
    mark(taken[page], column, row, wide, high, 0);
}

PORT(80029760) s32 free_cells(void) {
    s32 n = 0;
    for (const page_map &map : taken)
        for (int row = 0; row < CELLS; row++)
            for (int column = 0; column < CELLS; column++) n += !map[row][column];
    return n;
}

// ---- palettes --------------------------------------------------------------------------------------------
// The first 32 rows lie below the two screens, the others at the bottom of the pages.
static s32 row_y(s32 row) { return row < 32 ? ((row >> 4) << 8) + (row & 15) + 240 : row - 32; }

PORT(80029168) s32 new_palette(u32 from, s16) {
    s32 n;
    do n = (next_palette++ & 255) + 0x140;
    while ((s16)palettes[n].clut != -1);
    colours &c = palettes[n];
    for (s32 row = 0; row < 64; row++) {
        if (palette_rows[row]) continue;
        c.kind = n - 0x140 + 0x40 < 0x40 ? 0x200 : 0x100;
        c.row = row;
        palette_rows[row] = c.kind;
        c.clut = GetClut(row < 32 ? 0 : 0x200, row_y(row));
        LoadClut(from, row < 32 ? 0 : 0x200, row_y(row));
        last_row = row;
        return n;
    }
    c.clut = GetClut(0, 240);
    return -1;
}

PORT(80029318) void free_palette(s16 n) {
    colours &c = palettes[n];
    c.clut = 0xffff;
    c.users = 0;
    palette_rows[c.row] = 0;
}

// The palette from this address, if somebody uses it already, or a new one
PORT(80028c80) s16 share_palette(u32 from, s16 count, s16) {
    for (s16 row = 0; row < 64; row++) {
        shared &s = shared_palettes[row];
        if (palette_rows[row] && s.source == (s32)from) { s.users++; return s.palette; }
    }
    s32 n = new_palette(from, count);
    if (n < 0) return n;
    shared &s = shared_palettes[palettes[n].row];
    s.source = from;
    s.users++;
    s.palette = n;
    return n;
}

PORT(80028dd4) void drop_palette(s16 n) {
    shared &s = shared_palettes[palettes[n].row];
    if ((s16)--s.users) return;
    free_palette(n);
    shared_palettes[palettes[n].row].source = 0;
}

// A palette that belongs to the level. Short ones share a row, sixteen colours to a step.
PORT(80028e64) void put_palette(u32 from, s16 count, s16 n) {
    s32 many = count > 256 ? 256 : count, steps = (many >> 4) + ((many & 15) != 0);
    if (!packed_palettes) steps = 16;
    if (n < 128) r80020e48();
    colours &c = palettes[n];
    c.kind = (u16)(n - 0x100) < 0x40 ? 0x200 : 0x100;
    for (s32 row = 0; row < 64; row++) {
        s16 &use = palette_rows[row];
        if (use && (use & 0xf00) == c.kind && c.kind == 0x200) {
            if (16 - (use & 31) < steps) continue;
            c.row = row;
            if (row < 32) {
                c.clut = row_y(row) << 6 | (use & 15);
                load_image((use & 15) * 16, row_y(row), steps * 16, 1, from);
            } else {
                c.clut = (row - 32) << 6 | (use & 15) | 32;
                load_image((use & 240) + 0x200, row_y(row), steps * 16, 1, from);
            }
            last_row = row;
            use += steps;
            return;
        }
        if (use) continue;
        c.row = row;
        use = c.kind + steps;
        c.clut = GetClut(row < 32 ? 0 : 0x200, row_y(row));
        load_image(row < 32 ? 0 : 0x200, row_y(row), steps * 16, 1, from);
        last_row = row;
        return;
    }
    c.clut = GetClut(0, 240);
    r80020e48();
}

// ---- starting over -----------------------------------------------------------------------------------------
PORT(80029594) void take_pages(void) {
    for (page_map &map : taken) mark(map, 0, 0, CELLS, CELLS, FOR_GOOD);
    mark(taken[5], 0, 0, CELLS, CELLS, 0);
    mark(taken[11], 0, 0, CELLS, CELLS, 0);
}

PORT(800294d0) void clear_textures(void) {
    take_pages();
    for (int i = 0; i < 1024; i++) {
        textures[i].page = 0xffff;
        textures[i].used = 0;
        textures[i].users = 0;
    }
    for (int i = 128; i < 128 + 576; i++) {
        palettes[i].clut = 0xffff;
        palettes[i].users = 0;
    }
    for (s16 &row : palette_rows) row = 0;
    clear_pages();
    blending = 1;
}

// Between two parts of a level: what the last one had, but not what stays
PORT(8002936c) void clear_level_textures(void) {
    for (int i = 0x200; i < 0x300; i++)
        if ((u32)textures[i].users - 1 >= 2) textures[i].used = 0;
    for (int i = 128; i < 128 + 576; i++)
        if (palettes[i].kind != 0x200) palettes[i].clut = 0xffff;
    for (s16 &row : palette_rows)
        if ((row & 0xf00) != 0x200) row = 0;
    take_pages();
}

// ---- which part of a picture a packet shows --------------------------------------------------------------------
// The graphics unit leaves out the last column and row of a quad, and the first if it is turned round.
PORT(80037f84) void set_corners(packet *p, s32 u, s32 v, s32 w, s32 h) {
    if (p->x3 - p->x0 < 0 && --u < 0) { u = 0; w--; }
    if (p->y3 - p->y0 < 0 && --v < 0) { v = 0; h--; }
    if (u + w >= 256) w--;
    if (v + h >= 256) h--;
    p->u0 = p->u2 = u;
    p->v0 = p->v1 = v;
    p->u1 = p->u3 = u + w;
    p->v2 = p->v3 = v + h;
}
