// The game's files and the memory they go to. It is taken from below, and given back from above.
#include "mkz.h"

TABLE(s32, file_sizes, 0x80013264, 192);
TABLE(u32, file_places, 0x80012f28, 192);                       // on the disc: minute, second and sector
GLOBAL(ptr<u32>, last_block, 0x800d7c30);                       // the end of what is taken. The end before that stands there.
GLOBAL(ptr<u32>, first_block, 0x800d7c34);
GLOBAL(ptr<u32>, kept_block, 0x800d7c38);

// ---- memory --------------------------------------------------------------------------------------------------
PORT(80086524) void start_memory(void) {
    first_block = kept_block = last_block = {guest<u32>(0x8009f33c, 4)};
    *last_block = 0;
}
PORT(80086550) void free_memory(void) { last_block = kept_block; }
PORT(80086564) void keep_memory(u32 at) { kept_block.at = at + 8; free_memory(); }       // what is below stays
PORT(8008658c) void free_all_memory(void) { kept_block = first_block; free_memory(); }
PORT(800865b4) u32 memory_end(void) { return last_block.at + 4; }
PORT(800865c0) u32 take_memory(s32 bytes) {
    u32 before = last_block.at;
    last_block.at = before + 4 + ((bytes + 3) >> 2) * 4;
    *last_block = before;
    return before + 4;
}
PORT(800865e4) void free_from(u32 at) { last_block.at = at - 4; }

// ---- files ---------------------------------------------------------------------------------------------------
LIMITS(800861bc, 0: 0..191)
PORT(800861bc) s32 file_size(s32 file) { return file_sizes[file]; }

struct disc_answer { u8 bytes[8]; };
NOT_TRIED(8008645c, it waits for the disc)
PORT(8008645c) s32 disc_is_ready(void) {
    on_stack<disc_answer> answer;
    for (int i = 0; i < 600; i++) {
        s32 now = guest<s32>(0x80095534, 1, (disc_answer *)answer);
        if (now) return now == 2;
        guest<>(0x800945e4, 0);
    }
    return 0;
}
NOT_TRIED(800864b0, it waits for the disc)
PORT(800864b0) s32 disc_has_read(void) {
    on_stack<disc_answer> answer;
    for (int i = 0; i < 0x800000; i++) {
        s32 left = guest<s32>(0x80097acc, 1, (disc_answer *)answer);
        if (left <= 0) return left == 0;
        guest<>(0x800945e4, 0);
    }
    return 0;
}

static bool read_once(s32 file, u32 to) {
    enum { DOUBLE_SPEED = 0x80, SET_MODE = 14, SET_PLACE = 2 };
    on_stack<disc_answer> say;
    say->bytes[0] = DOUBLE_SPEED;
    say->bytes[1] = 0;
    bool good = guest<s32>(0x800955a4, SET_MODE, (disc_answer *)say, 0) && disc_is_ready();
    guest<>(0x800945e4, 3);
    return good && guest<s32>(0x800955a4, SET_PLACE, &file_places[file], (disc_answer *)say) && disc_is_ready() &&
           guest<s32>(0x800979c8, (file_sizes[file] + 2047) >> 11, to, DOUBLE_SPEED) && disc_has_read();
}
NOT_TRIED(800861d4, it waits for the disc)
PORT(800861d4) void read_file(s32 file, u32 to) {
    if (!disc_is_ready()) guest<>(0x80095428, 0);
    while (!read_once(file, to)) {
        guest<>(0x80095428, 0);
        disc_is_ready();
    }
}
u32 load_file(s32 file) {
    u32 at = take_memory(file_size(file));
    read_file(file, at);
    return at;
}
void load_file_for(u32 variable, s32 file) {
    u32 at = U32(variable) = take_memory(file_size(file));
    read_file(file, at);
}

// One file at a time, read as a stream, for the sound driver
GLOBAL(s32, open_file, 0x800d7c20);
GLOBAL(u32, file_data, 0x800d7c24);
GLOBAL(s32, file_position, 0x800d7c28);
NOT_TRIED(80086324, it reads the disc)
PORT(80086324) s32 open_stream(s32 file) {
    open_file = file;
    file_position = 0;
    file_data = take_memory((file_size(file) + 2047) & ~2047);
    read_file(file, file_data);
    return file;
}
LIMITS(8008637c, 1: 0..64, 2: 0..16)
PORT(8008637c) s32 read_stream(u8 *to, s32 size, s32 count, s32 file) {
    if (file == -1) return 0;
    for (s32 i = 0; i < size * count; i++) to[i] = U8(file_data + file_position++);
    return size * count;
}
PORT(800863e0) s32 close_stream(s32 file) {
    if (file == -1) return 0;
    free_from(file_data);
    return 1;
}
TRY_WHEN(stream_size, (u32)open_file < 192)
PORT(80086418) s32 stream_size(void) { return file_sizes[open_file]; }
PORT(80086438) s32 move_stream(s32, s32 by, s32 from) { if (from == 1) file_position += by; return 0; }

// The makers could read files from their own computer as well.
NOT_NEEDED(800842ac, a place in the list of such files)
NOT_NEEDED(800842f8, it opens one)
NOT_NEEDED(80084348, it reads from one)
NOT_NEEDED(800843b4, it moves within one)
NOT_NEEDED(800843e8, it closes one)
