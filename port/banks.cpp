// Sounds and tunes come in banks. The sounds' waves go to the sound unit's own memory; tunes stay packed in RAM.
// A bank may hold something another one has as well: then it is there once, and stays as long as one of them does.
#include "mkz.h"

enum { BANKS = 34, HEAD = 0x800, MOST_WAVES = 72, MOST_TUNES = 100 };
struct wave_bank { s32 file; u16 count, number[MOST_WAVES], place[MOST_WAVES]; };              // in units of 8 bytes
struct tune_bank { s32 file; u16 count, number[MOST_TUNES]; u32 made[MOST_TUNES], data[MOST_TUNES]; };
static_assert(sizeof(wave_bank) == 0x128 && offsetof(wave_bank, place) == 0x96 && sizeof(tune_bank) == 0x3f0 && offsetof(tune_bank, made) == 0xd0, "banks");
TABLE(wave_bank, wave_banks, 0x800af5e4, BANKS);
TABLE(tune_bank, tune_banks, 0x800b1d34, BANKS);

// ---- to the sound unit: one of two buffers is filled while the other one goes ----------------------------------------
GLOBAL(s32, second_is_next, 0x800d7bf0);
GLOBAL(u32, one_buffer, 0x800d7bf4);
GLOBAL(u32, other_buffer, 0x800d7bf8);
GLOBAL(s32, is_first_piece, 0x800d7bfc);
static void wait_till_sent(void) { guest<>(0x80093d68, 1); }

NOT_TRIED(8008441c, it reads the disc)
PORT(8008441c) void send_piece(s32 file, s32 size, s32 place) {
    one_buffer = take_memory(HEAD);
    other_buffer = take_memory(HEAD);
    bool to_other = !is_first_piece && second_is_next;
    u32 &buffer = to_other ? other_buffer : one_buffer;
    read_stream(at_address<u8>(buffer), size, 1, file);
    if (!is_first_piece) wait_till_sent();
    guest<>(0x80093d10, place);
    guest<>(0x80093cb0, buffer, size);
    second_is_next = !to_other;
    is_first_piece = 0;
    free_from(one_buffer);
}
NOT_TRIED(8008453c, it reads the disc)
PORT(8008453c) s32 send_waves(s32 file, s32 place, s32 size) {
    s32 left = size;
    is_first_piece = 1;
    for (; left >= HEAD; left -= HEAD, place += HEAD) send_piece(file, HEAD, place);
    if (left) send_piece(file, left, place);
    wait_till_sent();
    return size;
}
PORT(80084384) s32 pass_over(s32 file, s32 by, s32 from) {
    if (!file) return -1;
    move_stream(file, by, from);
    return 0;
}

// ---- waves -------------------------------------------------------------------------------------------------------------
static s32 size_of_wave(u32 number) { return bytes_of_wave(number); }
static void wave_is_at(u32 number, s32 place) { put_wave(number, place); }
static bool is_there(u32 number) { return place_of_wave(number) != 0; }

NOT_TRIED(800839f4, it reads the disc)
PORT(800839f4) s32 read_waves(s32 file, s32 place, u16 *count, u16 *numbers, u16 *places, s32 most, s32 again) {
    s32 stream = open_stream(file), at = place, n = 0;
    u32 head = take_memory(HEAD);
    read_stream(at_address<u8>(head), 1, HEAD, stream);
    s32 total = U16(head);
    for (s32 i = 0; i < total; i++) {
        u16 number = table<u16>(head)[1 + i];
        if (n >= most) continue;
        if (is_there(number) && !again) { pass_over(stream, size_of_wave(number), 1); continue; }
        numbers[n] = number;
        places[n] = at >> 3;
        s32 size = size_of_wave(number);
        send_waves(stream, at, size);
        wave_is_at(number, at);
        at += size;
        n++;
    }
    free_from(head);
    close_stream(stream);
    *count = n;
    return at - place;
}
NOT_TRIED(80083b8c, it reads the disc)
PORT(80083b8c) s32 load_waves(s32 n, s32 place) {
    wave_bank &b = wave_banks[n];
    return read_waves(b.file, place, &b.count, b.number, b.place, MOST_WAVES, 0);
}
TRY_WITH(other_has_wave, 0, guest_of(&wave_banks[any(17)]))
TRY_WITH(other_has_wave, 1, guest_of(&wave_banks[any(17)]))
PORT(80083c50) s32 other_has_wave(const wave_bank *b, const wave_bank *other) {
    if (b == other) return 0;
    for (s32 n = other->count; n--;) if (other->number[n] == b->number[b->count]) {
        wave_is_at(b->number[b->count], other->place[n] * 8);
        return 1;
    }
    return 0;
}
LIMITS(80083cd0, 0: 0..33)
PORT(80083cd0) void forget_waves(s32 bank) {
    wave_bank &b = wave_banks[bank];
    while (b.count) {
        b.count--;
        s32 n = 0;
        while (n < BANKS && !other_has_wave(&b, &wave_banks[n])) n++;
        if (n == BANKS) wave_is_at(b.number[b.count], 0);
    }
}
PORT(80083da4) void forget_all_waves(void) { for (s32 n = 0; n < BANKS; n++) forget_waves(n); }

// ---- tunes ----------------------------------------------------------------------------------------------------------------
// The answer: how much memory it has taken. Behind what was read stands what the driver makes of each of them.
NOT_TRIED(80083de0, it reads the disc)
PORT(80083de0) s32 read_tunes(s32 file, u32 to, u16 *count, u16 *numbers, u32 *made, u32 *data, s32 most) {
    s32 stream = open_stream(file);
    u32 head = take_memory(HEAD);
    s32 size = stream_size() - HEAD, n = 0;
    read_stream(at_address<u8>(head), 1, HEAD, stream);
    s32 total = U16(head);
    read_stream(at_address<u8>(to), 1, size, stream);
    u32 at = to, make = to + size;
    for (s32 i = 0; i < total; i++) {
        u16 number = table<u16>(head)[1 + i];
        if (n >= most) continue;
        numbers[n] = number;
        made[n] = make;
        data[n] = at;
        s32 takes = bytes_for_parts(number);
        at += tune_is_at(number, make, at);
        make += takes;
        n++;
    }
    *count = n;
    free_from(head);
    close_stream(stream);
    return make - to;
}
NOT_TRIED(80083f60, it reads the disc)
PORT(80083f60) s32 load_tunes(s32 n, u32 to) {
    tune_bank &b = tune_banks[n];
    return read_tunes(b.file, to, &b.count, b.number, b.made, b.data, MOST_TUNES);
}
TRY_WITH(other_has_tune, 0, guest_of(&tune_banks[any(17)]))
TRY_WITH(other_has_tune, 1, guest_of(&tune_banks[any(17)]))
PORT(80084024) s32 other_has_tune(const tune_bank *b, const tune_bank *other) {
    if (b == other) return 0;
    for (s32 n = other->count; n--;) if (other->number[n] == b->number[b->count]) {
        tune_is_at(b->number[b->count], other->made[n], other->data[n]);
        return 1;
    }
    return 0;
}
LIMITS(800840b4, 0: 0..33)
PORT(800840b4) void forget_tunes(s32 bank) {
    tune_bank &b = tune_banks[bank];
    while (b.count) {
        b.count--;
        s32 n = 0;
        while (n < BANKS && !other_has_tune(&b, &tune_banks[n])) n++;
        if (n == BANKS) forget_tune(b.number[b.count]);
    }
}
PORT(80084180) void forget_all_tunes(void) { for (s32 n = 0; n < BANKS; n++) forget_tunes(n); }

// ---- the echo of a level, and the driver's clock ---------------------------------------------------------------------------------
struct echo { u32 what; s32 mode; s16 left, right; s32 delay, feedback; };
GLOBAL(echo, level_echo, 0x800e3028);
NOT_TRIED(800841bc, it waits for a second)
PORT(800841bc) void set_echo(s32 mode, s16 left, s16 right, s32 delay, s32 feedback) {
    enum { ALL = 0x1f, A_SECOND = 60 };
    s32 loud = master_loudness();
    set_master(0);
    level_echo = {ALL, mode, left, right, delay, feedback};
    guest<>(0x800930d4, &level_echo);
    guest<>(0x80093a9c, &level_echo);
    guest<>(0x800921cc, mode != 0);
    for (s32 n = 0; n < A_SECOND; n++) guest<>(0x800945e4, 0);
    set_master(loud);
}
PORT(80082c7c) u32 clock_steps(s32 ticks_a_second) { return 100000000u / (u32)(ticks_a_second * 24); }
NOT_TRIED(80082cac, it starts a clock)
PORT(80082cac) void start_sound_clock(s32 ticks_a_second) {
    enum : u32 { THIRD_CLOCK = 0xf2000002, INTERRUPT = 0x1000, AT_COUNT = 2, };
    guest<>(0x8009fd34);
    u32 event = U32(0x800d7b30) = guest<u32>(0x8009fc94, THIRD_CLOCK, AT_COUNT, INTERRUPT, AT(player_call));
    guest<>(0x8009fcd4, event);
    guest<>(0x8009fd94, THIRD_CLOCK, clock_steps(ticks_a_second) & 0xffff, INTERRUPT);
    guest<>(0x8009fe68, THIRD_CLOCK);
    guest<>(0x8009fd44);
}
