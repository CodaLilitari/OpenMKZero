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
