// Whatever instruction follows an empty pointer, it gets the start of the game's memory. No disc is needed: the memory holds a pattern.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "runtime.h"
#include "../port/nothing.h"

uint8_t psx_ram[PSX_RAM_MAX_SIZE];
static int wrong;

static void is(const char *what, uint64_t got, uint64_t wanted) {
    if (got == wanted) return;
    printf("%s: %llx, not %llx\n", what, (unsigned long long)got, (unsigned long long)wanted);
    wrong = 1;
}
static uint32_t word(uint32_t at) { uint32_t w; memcpy(&w, psx_ram + at, 4); return w; }
struct thing { int32_t first; struct { int16_t x, y; } at[8]; thing *next; };
static thing *volatile nobody;

int main(void) {
    for (int i = 0; i < 0x400; i++) psx_ram[i] = (uint8_t)(i * 7 + 3);
    follow_nothing();
    uint64_t p = 0, q = 0, out = 0;
    __asm__("movl 0x10(%1), %k0" : "=&r"(out), "+r"(p));
    is("a word", out, word(0x10));
    p = 0;
    __asm__("movq %1, %%r12; movzbl 0x21(%%r12), %k0" : "=&r"(out) : "r"(p) : "r12");
    is("a byte, through a register that needs two bytes", out, psx_ram[0x21]);
    p = 0; q = 0x40;
    __asm__("movq %1, %%r13; movl 8(%%r13,%2), %k0" : "=&r"(out) : "r"(p), "r"(q) : "r13");
    is("two registers", out, word(0x48));
    p = 0; q = 3;
    __asm__ volatile("movl $77, 0x100(%0,%1,4)" : "+r"(p) : "r"(q) : "memory");
    is("one of a list, written", word(0x10c), 77);
    q = 0x20;                                           // the empty one is the index here
    p = 0;
    __asm__("movl (%1,%2), %k0" : "=&r"(out), "+r"(q), "+r"(p));
    is("the other register", out, word(0x20));
    is("the other register afterwards", p, (uint64_t)psx_ram);
    p = 0;
    __asm__ volatile("movw $0x1234, 0x40(%0)" : "+r"(p) : : "memory");
    is("half a word", word(0x40) & 0xffff, 0x1234);
    p = 0;
    __asm__ volatile("lock addl $5, 0x10c(%0)" : "+r"(p) : : "memory", "cc");
    is("a sum", word(0x10c), 82);
    uint8_t sixteen[16];
    p = 0;
    __asm__ volatile("movdqu 0x31(%0), %%xmm1; movdqu %%xmm1, %1" : "+r"(p), "=m"(sixteen) : : "xmm1");
    is("sixteen bytes", memcmp(sixteen, psx_ram + 0x31, 16), 0);
    uint64_t from = 0x50, to = (uint64_t)sixteen, count = 16;
    __asm__ volatile("rep movsb" : "+S"(from), "+D"(to), "+c"(count) : : "memory");
    is("a copy", memcmp(sixteen, psx_ram + 0x50, 16), 0);
    to = 0x200; count = 9;
    __asm__ volatile("rep stosb" : "+D"(to), "+c"(count) : "a"(0x5a) : "memory");
    is("bytes filled", psx_ram[0x1ff] == (uint8_t)(0x1ff * 7 + 3) && psx_ram[0x200] == 0x5a && psx_ram[0x208] == 0x5a && psx_ram[0x209] != 0x5a, 1);
    thing *t = nobody;
    int32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += t->at[i].x;
    t->first = sum;
    int32_t wanted = 0;
    for (int i = 0; i < 8; i++) { int16_t x; memcpy(&x, psx_ram + 4 + 4 * i, 2); wanted += x; }
    is("what the compiler makes of it", word(0), (uint32_t)wanted);
    is("it was needed", nothing_followed >= 11, 1);
    if (!wrong) printf("%lu times\n", nothing_followed);
    return wrong;
}
