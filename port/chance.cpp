// Chance. The seed comes from the clock when the game starts (start.cpp).
#include "mkz.h"

GLOBAL(s16, last, 0x800d80dc);
GLOBAL(s16, newest, 0x800d7b54);
GLOBAL(s16, count, 0x800d7b58);
GLOBAL(u32, product, 0x800d81a0);

PORT(80032b78) void seed_chance(s16 a, s16 b) {
    last = a;
    newest = b;
    count = a * b / 3;
}

PORT(80032bbc) s16 next_number(void) {
    s16 n = count, value = n ^ ((last ^ (((newest << 5) + n * 8) - 1)) - newest);
    count = n + 1;
    if (newest < count) count = n + 2;
    last = newest;
    return newest = value;
}

PORT(80032c24) u32 long_number(void) {
    s32 a = next_number();
    return product = a * next_number();
}

// 1 to n, or 0 for 0
PORT(80032c74) s32 dice(u32 n) {
    return n ? long_number() % n + 1 : 0;
}

// -n + 1 to n
PORT(80032cc4) s32 give_or_take(s32 n) {
    return dice((u32)n * 2) - n;
}

// YES in so many cases of a thousand
PORT(80032cf4) u16 chance(u16 thousandths) {
    return (long_number() >> 7) % 1000 < thousandths ? YES : NO;
}
