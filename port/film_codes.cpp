// The pictures of a film come from the disc in a code like that of MPEG-1: each word names how many zeros come before a number, and the
// number. What unpacks the pictures wants 16 bits for that. The format and its tables are documented (psx-spx, "MDEC", and jPSXdec's
// description); this is written from there, and compared with what the game's own library makes of the game's films.
// All of those are in version 2 of the format, so there is no other here.
#include "mkz.h"

enum { END_OF_BLOCK = 0xfe00, LAST_BLOCK = 0x1ff, LONGEST = 16, FILL = 65 };

struct code { u8 zeros, number, length; u16 bits; };            // the sign comes behind it
static const code codes[] = {
    {0, 1, 2, 0x3}, {1, 1, 3, 0x3}, {0, 2, 4, 0x4}, {2, 1, 4, 0x5}, {0, 3, 5, 0x5}, {3, 1, 5, 0x7}, {4, 1, 5, 0x6}, {1, 2, 6, 0x6}, {5, 1, 6, 0x7},
    {6, 1, 6, 0x5}, {7, 1, 6, 0x4}, {0, 4, 7, 0x6}, {2, 2, 7, 0x4}, {8, 1, 7, 0x7}, {9, 1, 7, 0x5}, {0, 5, 8, 0x26}, {0, 6, 8, 0x21}, {1, 3, 8, 0x25},
    {3, 2, 8, 0x24}, {10, 1, 8, 0x27}, {11, 1, 8, 0x23}, {12, 1, 8, 0x22}, {13, 1, 8, 0x20}, {0, 7, 10, 0xa}, {1, 4, 10, 0xc}, {2, 3, 10, 0xb},
    {4, 2, 10, 0xf}, {5, 2, 10, 0x9}, {14, 1, 10, 0xe}, {15, 1, 10, 0xd}, {16, 1, 10, 0x8}, {0, 8, 12, 0x1d}, {0, 9, 12, 0x18}, {0, 10, 12, 0x13},
    {0, 11, 12, 0x10}, {1, 5, 12, 0x1b}, {2, 4, 12, 0x14}, {3, 3, 12, 0x1c}, {4, 3, 12, 0x12}, {6, 2, 12, 0x1e}, {7, 2, 12, 0x15}, {8, 2, 12, 0x11},
    {17, 1, 12, 0x1f}, {18, 1, 12, 0x1a}, {19, 1, 12, 0x19}, {20, 1, 12, 0x17}, {21, 1, 12, 0x16}, {0, 12, 13, 0x1a}, {0, 13, 13, 0x19}, {0, 14, 13, 0x18},
    {0, 15, 13, 0x17}, {1, 6, 13, 0x16}, {1, 7, 13, 0x15}, {2, 5, 13, 0x14}, {3, 4, 13, 0x13}, {5, 3, 13, 0x12}, {9, 2, 13, 0x11}, {10, 2, 13, 0x10},
    {22, 1, 13, 0x1f}, {23, 1, 13, 0x1e}, {24, 1, 13, 0x1d}, {25, 1, 13, 0x1c}, {26, 1, 13, 0x1b}, {0, 16, 14, 0x1f}, {0, 17, 14, 0x1e}, {0, 18, 14, 0x1d},
    {0, 19, 14, 0x1c}, {0, 20, 14, 0x1b}, {0, 21, 14, 0x1a}, {0, 22, 14, 0x19}, {0, 23, 14, 0x18}, {0, 24, 14, 0x17}, {0, 25, 14, 0x16}, {0, 26, 14, 0x15},
    {0, 27, 14, 0x14}, {0, 28, 14, 0x13}, {0, 29, 14, 0x12}, {0, 30, 14, 0x11}, {0, 31, 14, 0x10}, {0, 32, 15, 0x18}, {0, 33, 15, 0x17}, {0, 34, 15, 0x16},
    {0, 35, 15, 0x15}, {0, 36, 15, 0x14}, {0, 37, 15, 0x13}, {0, 38, 15, 0x12}, {0, 39, 15, 0x11}, {0, 40, 15, 0x10}, {1, 8, 15, 0x1f}, {1, 9, 15, 0x1e},
    {1, 10, 15, 0x1d}, {1, 11, 15, 0x1c}, {1, 12, 15, 0x1b}, {1, 13, 15, 0x1a}, {1, 14, 15, 0x19}, {1, 15, 16, 0x13}, {1, 16, 16, 0x12}, {1, 17, 16, 0x11},
    {1, 18, 16, 0x10}, {6, 3, 16, 0x14}, {11, 2, 16, 0x1a}, {12, 2, 16, 0x19}, {13, 2, 16, 0x18}, {14, 2, 16, 0x17}, {15, 2, 16, 0x16}, {16, 2, 16, 0x15},
    {27, 1, 16, 0x1f}, {28, 1, 16, 0x1e}, {29, 1, 16, 0x1d}, {30, 1, 16, 0x1c}, {31, 1, 16, 0x1b},
};
enum { END = 0x80, IN_FULL = 0x81 };                            // code::zeros, for "10" and "000001"
static code by_bits[1 << LONGEST];                              // the code that begins with these bits
static void put(const code &c) {
    u32 first = (u32)c.bits << (LONGEST - c.length);
    for (u32 n = 0; n < 1u << (LONGEST - c.length); n++) by_bits[first + n] = c;
}

struct bits {                                                   // from 16-bit words, the highest bit first
    const u16 *next;
    u32 kept;
    s32 count;
    void fill(void) { while (count <= 16) { kept |= (u32)*next++ << (16 - count); count += 16; } }
    u32 look(s32 n) { return kept >> (32 - n); }
    void skip(s32 n) { kept <<= n; count -= n; fill(); }
    u32 take(s32 n) { u32 v = look(n); skip(n); return v; }
};

struct packed { u16 words, mark, scale, version; u16 data[1]; };       // a picture on the disc
NOT_TRIED(800993f0, a picture from the disc has to be there)
PORT(800993f0) s32 DecDCTvlc(const packed *from, u16 *to) {
    if (!by_bits[0xffff].length) {
        for (const code &c : codes) put(c);
        put({END, 0, 2, 0x2});
        put({IN_FULL, 0, 6, 0x1});
    }
    u16 *end = to + 2 + 2 * from->words;
    *to++ = from->words;
    *to++ = from->mark;
    bits b = {from->data, 0, 0};
    b.fill();
    for (s32 scale = from->scale << 10; to < end;) {
        s32 first = b.take(10);
        if (first == LAST_BLOCK) break;
        *to++ = scale | first;
        for (;;) {
            const code &c = by_bits[b.look(LONGEST)];
            b.skip(c.length);
            if (c.zeros == END) break;
            if (c.zeros == IN_FULL) { *to++ = b.take(16); continue; }
            if (!c.length || to >= end) break;
            *to++ = c.zeros << 10 | ((b.take(1) ? -c.number : c.number) & 0x3ff);
        }
        *to++ = END_OF_BLOCK;
    }
    for (s32 n = 0; n < FILL; n++) *to++ = END_OF_BLOCK;        // the unit takes 64 of them at a time
    return 0;
}
