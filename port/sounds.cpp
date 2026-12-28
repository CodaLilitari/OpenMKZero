// Sounds by number, with how loud, which side and how high. The driver that plays them is in driver.cpp.
#include "mkz.h"

struct sound {                  // as the game lists them
    u16 number;                 // the driver's
    u8 loud, f03;
    u16 loud_spread, pitch, pitch_spread;       // how much each one may differ from the last
};
TABLE(sound, sound_list, 0x800ba314, 1);

struct request {                // what the driver wants to know
    s32 which;                  // 11: all three
    u8 loud, side;
    u16 f06;
    s16 pitch;
    u16 f0a;
};
GLOBAL(request, last_request, 0x800f9178);

static u8 some_loudness(const sound &s) { return s.loud + give_or_take(s.loud_spread); }
static s16 some_pitch(const sound &s) { return s.pitch + give_or_take(s.pitch_spread); }

PORT(800846e4) void play_sound(s32 n, s32 how, s8 side) {
    const sound &s = sound_list[n];
    last_request.which = 11;
    last_request.side = side;
    last_request.loud = some_loudness(s);
    last_request.pitch = some_pitch(s);
    fast_stack here;
    r800a350c(s.number, how, &last_request);
}
PORT(800848dc) void play_sound_at(s32 n, s32 how, s8 side, s8 loud) {
    const sound &s = sound_list[n];
    last_request.which = 11;
    last_request.loud = loud;
    last_request.side = side;
    last_request.pitch = some_pitch(s);
    fast_stack here;
    r800a350c(s.number, how, &last_request);
}
PORT(80084a00) void play_kept_sound(s32 n, s32 how, s8 side, request *r) {      // one that will be changed while it plays
    const sound &s = sound_list[n];
    r->which = 11;
    u8 loud = some_loudness(s);
    r->side = side;
    r->loud = loud;
    r->pitch = some_pitch(s);
    fast_stack here;
    r800a350c(s.number, how, r);
}
PORT(80083930) void stop_number(u32 number) { r800abc1c(number); }
PORT(80084864) void stop_sound(s32 n) { fast_stack here; stop_number(sound_list[n].number); }
PORT(800849c8) s32 end_sound(s32 n) { return r800ab940((u32)sound_list[n].number); }

PORT(800847f8) void play_one_of(s32 first, s32 count, s32 how, s32 side) {
    s32 v = dice(count);
    play_sound(v == count ? first : first + v, how, side);
}

// ---- a character's own voice ---------------------------------------------------------------------------------
LIMITS(800845d4, 0: 0..20, 3: 0..34)
PORT(800845d4) void play_voice(s32 n, s32 how, s32 side, s32 chr) {
    u32 list = table<u32>(0x800bbc38)[chr];
    if (!list) return;
    if (list == 0xffffffff) {                                   // one of the many who share theirs
        list = (u32)chr - 14 < 2 ? 0x800bba80 : 0x800bba54;
        if (level == 4) list = 0x800bb9fc;
    }
    u16 number = table<u16>(list)[n];
    if (number) play_sound(number, how, side);
}
LIMITS(80084674, 0: 0..20, 1: 0..4, 4: 0..34)
PORT(80084674) void play_one_voice(s32 first, s32 count, s32 how, s32 side, s32 chr) {
    s32 v = dice(count);
    play_voice(first + (v == count ? 0 : v), how, side, chr);
}

// ---- which side something is heard on, 0 to 127 --------------------------------------------------------------------
static u8 side_of(s32 x, s32 y, s32 z) {
    const matrix &view = *table<matrix>(0x800ac178);
    vec from = {x + view.t[0], y + view.t[1], z + view.t[2], 0}, seen;
    turn_vector(&view, &from, &seen);
    s32 half = S32(0x800d7e70) * 160 / S32(0x800d7680), side = ((seen.x << 8) / half << 6 >> 8) + 63;
    return side < 0 ? 0 : side > 127 ? 127 : side;
}
PORT(80084b00) u8 my_side(void) { return side_of(self->me->x >> 8, self->me->y >> 8, self->me->z >> 8); }
PORT(80084c50) u8 side_of_place(s32 x) { return side_of(x, 0, 0); }
PORT(80084d60) u8 side_of_x(s32 x) { return side_of(x >> 8, 0, 0); }

// A sound that comes from one place in the level: how loud it is from here
PORT(80084e74) u8 loudness_from(s32 n, s32 x) {
    s32 loud = sound_list[n].loud, off = (x + S32(0x800ac18c)) >> 3, left = off + 63;
    if (left < 0) loud += left >= -63 ? left : -63;
    else if (left >= 128) loud -= off - 64 < 64 ? off - 64 : 63;
    return loud;
}
PORT(80084ee4) u8 own_loudness(s32 n) { return sound_list[n].loud; }

// ---- the sounds of a level --------------------------------------------------------------------------------------
// They come in banks. Those of a level are read together, and some of them go to the sound unit's memory.
static const s16 bank_files[] = {0x76, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0xb1, 0xb2, 0xb3,
                                 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbf, 0xbe};
struct sound_set { s8 echo; s16 depth; s8 read[7], sent[5]; bool marked; };         // lists end with -1
GLOBAL(u32, sound_top, 0x800d8298);                             // of the sound unit's memory
GLOBAL(u32, sound_mark, 0x800d8268);

static sound_set sounds_of_level(void) {
    switch (level) {
    case 0: return {4, 0x2fff, {0, 1, 2, -1}, {0, 1, 2, -1}, false};
    case 1: return {4, 0x2fff, {0, 3, 4, 5, 6, -1}, {0, 3, 6, (s8)(stage == 9 ? 5 : 4), -1}, false};
    case 2: return {4, 0x3fff, {0, 11, 12, 13, -1}, {0, (s8)(stage == 6 ? 11 : 12), 13, -1}, false};
    case 3: return {4, 0x1fff, {0, 7, 8, 9, 10, -1}, {0, 7, 10, 8, -1}, true};
    case 4: if (stage == 5) return {3, 0x2fff, {0, 18, 19, -1}, {18, 19, 0, -1}, false};
            return {4, 0x2fff, {0, 17, 19, -1}, {0, 17, 19, -1}, false};
    case 5: return {4, (s16)(stage == 5 ? 0x3fff : 0x2fff), {0, 14, 15, 16, -1}, {0, 16, (s8)(stage == 5 ? 14 : 15), -1}, false};
    case 8: return {0, 0x3fff, {0, 20, 21, -1}, {0, 20, 21, -1}, false};
    case 9: if (stage < 8) return {4, 0x2fff, {0, 28, 22, 23, 24, 27, -1}, {0, 28, 27, -1}, true};
            if (stage == 8) return {4, 0x16ff, {0, 25, -1}, {0, 25, -1}, false};
            if (stage == 9) return {4, 0x16ff, {0, 26, -1}, {0, 26, -1}, false};
    }
    return {0, 0, {-1}, {-1}, false};
}

struct driver_setup { u32 open, read, move, size, close, fault, f18, f1c; s32 f20, f24, f28; };
static void start_driver(void) {
    on_stack<driver_setup> how;
    *how.there = {AT(open_stream), AT(read_stream), AT(move_stream), AT(stream_size), AT(close_stream), 0x8008453c, 0x800af464, 0x800af4e4, 120, 0, 1};
    s32 &songs = S32(0x800d7be8), &effects = S32(0x800d7bec);
    songs = 0x77;
    effects = 0x78;
    S32(0x800d7b34) = 1;
    r800a3f8c(how.there, 1);
    start_sound_clock(120);
    r800aad44(songs, 0x800da430, r800aaa9c(songs));
    s32 size = r800aa018(r800aa724(), effects);
    r800aa0c8(r800aa724(), effects, 0, 0x800e0aa8, size);
}
NOT_TRIED(80082d78, it reads the disc)
PORT(80082d78) void load_level_sounds(void) {
    forget_all_tunes();
    forget_all_waves();
    if (!S32(0x800d7b34)) start_driver();
    sound_top = 0x1010;
    const sound_set all = sounds_of_level();
    if (all.read[0] < 0) return;
    set_echo(all.echo, all.depth, all.depth, 0, 0);
    s32 size = 0;
    for (const s8 *n = all.read; *n >= 0; n++) size += file_size(bank_files[*n]);
    u32 to = take_memory(size);
    for (const s8 *n = all.read; *n >= 0; n++) to += load_tunes(*n, to);
    for (const s8 *n = all.sent; *n >= 0; n++) {
        sound_top += load_waves(*n, sound_top);
        if (all.marked && n[1] >= 0 && n[2] < 0) sound_mark = sound_top;            // before the last one
    }
}
