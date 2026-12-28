// Pictures as the disc has them: plain, or packed in one of five ways. A picture's first word has its
// length, and its kind in the top byte.
#include "mkz.h"

GLOBAL(u32, unpacked_end, 0x800d7df0);         // unpacked pictures go here, one behind the other

// ---- kind 1: halves, and runs of one colour below 64 -------------------------------------------------
NOT_TRIED(80021140, its input is a packed picture)
PORT(80021140) void unpack_runs(const u8 *from, ptr<u8> *to) {
    u32 length;
    memcpy(&length, from, 4);
    const u8 *end = from + (length & 0xffffff);
    u8 *out = *to;
    for (from += 4; from < end; from += 2) {
        u16 v;
        memcpy(&v, from, 2);
        if (!(v & 0x8000)) { memcpy(out, &v, 2); out += 2; continue; }
        s32 count = v & 0x1ff;                                  // always an even number of points
        memset(out, v >> 9 & 63, count);
        out += count;
    }
    *to = out;
}

// ---- kind 2: a count, then that many points as they are, or for a negative one the next repeated -----------
NOT_TRIED(800210b8, its input is a packed picture)
PORT(800210b8) void unpack_bytes(const u8 *from, ptr<u8> *to) {
    s32 left;
    memcpy(&left, from, 4);
    left = (left & 0xffffff) - 4;
    from += 4;
    u8 *out = *to;
    while (left > 0) {
        s32 n = (s8)*from++;
        if (n < 0) {
            left -= 2;
            for (; n <= 0; n++) *out++ = *from;
            from++;
        } else {
            left -= 2 + n;
            for (; n >= 0; n--) *out++ = *from++;
        }
    }
    *to = out;
}

// ---- kind 3: the same with six bits to a number, four numbers in three bytes ---------------------------------
struct sixes {
    const u8 *from;
    u32 place, held;
    u8 next(void) {
        if (!(place & 3)) { held = from[0] << 16 | from[1] << 8 | from[2]; from += 3; }
        return held >> (18 - 6 * (place++ & 3)) & 63;
    }
};
NOT_TRIED(800212fc, its input is a packed picture)
PORT(800212fc) void unpack_sixes(const u8 *from, ptr<u8> *to) {
    u32 head;
    memcpy(&head, from, 4);
    s32 bytes = (s32)(head & 0xffffff) - 4, left = bytes + bytes / 3 - (s32)(head >> 30);
    sixes in = {from + 4, 0, 0};
    u8 *out = *to;
    while (left > 0) {
        s32 n = in.next();
        left -= 2;
        if (n < 32) {
            u8 v = in.next();
            for (; n >= 0; n--) *out++ = v;
        } else {
            left -= n - 32;
            for (; n >= 32; n--) *out++ = in.next();
        }
    }
    *to = out;
}

// ---- kind 4: points, or pieces of the last 1024 ----------------------------------------------------------------
NOT_TRIED(80021578, its input is a packed picture)
PORT(80021578) void unpack_pieces(const u8 *from, ptr<u8> *to) {
    u8 *seen = scratchpad;                                      // some drawing code still reads what is left there
    u32 at = 1, data;
    memcpy(&data, from + 4, 4);
    const u8 *flags = from + 8;
    const u8 *in = from + 4 + data;
    u8 *out = *to;
    for (u32 bit = 0x80, now = *flags++;;) {
        if (now & bit) {
            seen[at] = *out++ = *in++;
            at = (at + 1) & 1023;
        } else {
            u32 where = in[0] << 2 | in[1] >> 6;
            s32 count = (in[1] & 63) + 2;
            in += 2;
            if (!where) break;
            for (s32 i = 0; i < count; i++) {
                u8 v = seen[(where + i) & 1023];
                seen[at] = *out++ = v;
                at = (at + 1) & 1023;
            }
        }
        if (!(bit >>= 1)) { bit = 0x80; now = *flags++; }
    }
    *to = out;
}

// ---- kind 5: tiles from a book -----------------------------------------------------------------------------------
// The book belongs to a character. It has several sets of tiles, four points wide. A picture says which set,
// and then for each tile: four bits for a class, as many more as the class wants, and the class's first
// number to add. Three of the sixteen classes stand for empty tiles in a row.
struct tile_set {
    s32 tiles;                  // where its tiles begin, behind the last set
    s16 depth;                  // bits to a point
    s16 more[16];
    s16 pad;
    s32 first[16];
};
struct tile_book {
    s16 high, count;            // points to a tile's side, sets
    tile_set sets[1];
};
static_assert(sizeof(tile_set) == 0x68, "tile_set");

struct bits {
    const u8 *from;             // little-endian words, the top bit first
    u32 word, left;
    u32 next(u32 n) {
        u32 v = 0;
        for (; n; n--) {
            if (!left) { memcpy(&word, from, 4); from += 4; left = 32; }
            v = v << 1 | word >> 31;
            word <<= 1;
            left--;
        }
        return v;
    }
};

NOT_TRIED(8008bb00, its input is a packed picture)
PORT(8008bb00) void unpack_tiles(const tile_book *book, const u8 *from, u32 size, u8 *out) {
    bits in = {from, 0, 0};
    const tile_set &set = book->sets[in.next(6)];
    const u8 *tiles = (const u8 *)&book->sets[book->count] + set.tiles;
    s32 wide = size & 0xffff, high = book->high, across = wide / 4, bytes = high * set.depth * 4 / 8;
    s32 left = across * ((s32)(size >> 16) / high), column = 0;
    auto step = [&](void) {
        out += 4;
        if (++column == across) { out += (high - 1) * wide; column = 0; }
    };
    while (left > 0) {
        u32 kind = in.next(4);
        s32 n = in.next(set.more[kind]) + set.first[kind];
        if (kind >= 13) {
            left -= n + 1;
            for (; n >= 0; n--) { memset(out, 0, 4); memset(out + wide, 0, 4); step(); }
            continue;
        }
        const u8 *tile = tiles + n * bytes;
        u32 held = 0, have = 0;
        for (int point = 0; point < 8; point++) {
            if (have < (u32)set.depth) { held = held << 8 | *tile++; have += 8; }
            have -= set.depth;
            out[(point >> 2) * wide + (point & 3)] = held >> have & ((1 << set.depth) - 1);
        }
        step();
        left--;
    }
}

// The picture's points: where they are, or where they have been unpacked to
NOT_TRIED(80020f2c, its input is a packed picture)
PORT(80020f2c) u32 unpack(const u32 *picture) {
    u32 start = unpacked_end;
    ptr<u8> end = {start};
    const u8 *from = (const u8 *)picture;
    switch (*picture >> 24 & 63) {
    case 0: return guest_of(picture + 1);
    case 1: unpack_runs(from, &end); break;
    case 2: unpack_bytes(from, &end); break;
    case 3: unpack_sixes(from, &end); break;
    case 4: unpack_pieces(from, &end); break;
    case 5: {
        u32 size = picture[2];
        unpack_tiles((const tile_book *)(from + (s32)picture[1]), from + 12, size, at_address<u8>(start));
        unpacked_end = start + (((size & 0xffff) + 3) >> 2) * (((size >> 16) + 1) & ~1) * 4;
        return start;
    }
    default: return 0;                                          // there are none
    }
    unpacked_end = (end.at + 3) & ~3;
    return start;
}
