// OpenMKZero port: what stands at an empty pointer.
//
// The console protects no memory. Where the game follows an empty pointer it gets what lies at the start of memory and goes on. That
// happens in play: all 60 processes are taken, so nobody comes to form what is to be thrown. Native code would end the player there. So a
// fault this near to address 0 is answered with the same place in the game's memory: the register that holds the empty pointer gets the
// address where that memory begins, and the instruction runs once more.
//
// This knows the instructions of x86-64 only, which the kits are built for. Elsewhere such a fault ends the player as ever. Apart from the
// other files because the game has functions called sleep and kill as well.
#include <stdint.h>
#include <stdio.h>
#include "runtime.h"
#include "nothing.h"

unsigned long nothing_followed;                        // how often

#if defined(__x86_64__) || defined(_M_X64)
#ifdef _WIN32
#define FIRST_BYTE __ImageBase
#else
#define FIRST_BYTE __executable_start
#endif
extern "C" char FIRST_BYTE;                            // of the program, for addr2line
enum { NEAR_NOTHING = 0x10000, RSI = 6, RDI = 7 };

// Which register of an instruction's address is next to nothing: by its number in machine code, or -1
static int empty_register(const uint8_t *at, uint64_t *const *value) {
    auto is_empty = [value](int r) { return *value[r] < NEAR_NOTHING; };
    int extended = 0;
    while (*at == 0x66 || *at == 0xf2 || *at == 0xf3 || *at == 0xf0 || *at == 0x2e || *at == 0x3e) at++;
    if ((*at & 0xf0) == 0x40) extended = *at++;
    int code = *at++;
    if (code == 0xa4 || code == 0xa5) return is_empty(RSI) ? RSI : is_empty(RDI) ? RDI : -1;            // it copies
    if (code == 0xaa || code == 0xab) return is_empty(RDI) ? RDI : -1;                                  // it fills
    if (code == 0xc4 || code == 0x62) extended = ~*at >> 5 & 3; // vectors, in the library's functions: a longer beginning, then the code
    if (code == 0xc5 || code == 0xc4 || code == 0x62) at += code == 0xc5 ? 2 : code == 0xc4 ? 3 : 4;
    if (code == 0x0f) { code = *at++; if (code == 0x38 || code == 0x3a) at++; }
    int form = at[0], base = form & 7, index = -1, times = 0;
    if (form >> 6 == 3) return -1;                              // no address
    if (base == 4) {
        times = at[1] >> 6;
        index = (at[1] >> 3 & 7) | (extended & 2) << 2;
        if (index == 4) index = -1;
        base = at[1] & 7;
    }
    if (base == 5 && form >> 6 == 0) base = -1;                 // only a number
    else base |= (extended & 1) << 3;
    // Any one that is not multiplied will do for this instruction. For those after it the pointer is the better choice, and that one is 0.
    if (index >= 0 && !times && *value[index] == 0 && (base < 0 || *value[base])) return index;
    return base >= 0 && is_empty(base) ? base : index >= 0 && !times && is_empty(index) ? index : -1;
}
static bool answer(const uint8_t *instruction, uint64_t *const *value, uint64_t fault) {
    if (fault >= NEAR_NOTHING) return false;
    int r = empty_register(instruction, value);
    if (r < 0) return false;
    *value[r] += (uint64_t)psx_ram;
    static const uint8_t *told[16];
    unsigned n = 0;
    while (n < 16 && told[n] && told[n] != instruction) n++;
    if (n < 16 && !told[n]) {
        told[n] = instruction;
        fprintf(stderr, "note: an empty pointer was followed at %llx, like on the console\n", (unsigned long long)(instruction - (const uint8_t *)&FIRST_BYTE));
    }
    nothing_followed++;
    return true;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN                            // the kit has no more than this needs
#include <windows.h>
static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    uint64_t *value[16];
    for (int r = 0; r < 16; r++) value[r] = (uint64_t *)&e->ContextRecord->Rax + r;                     // they stand there in this order
    return answer((const uint8_t *)e->ContextRecord->Rip, value, e->ExceptionRecord->ExceptionInformation[1]) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
void follow_nothing(void) { AddVectoredExceptionHandler(1, on_fault); }
#else
#include <signal.h>
#include <ucontext.h>
bool nothing_answers(void *context, void *fault) {
    static const int order[16] = {REG_RAX, REG_RCX, REG_RDX, REG_RBX, REG_RSP, REG_RBP, REG_RSI, REG_RDI, REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15};
    greg_t *all = ((ucontext_t *)context)->uc_mcontext.gregs;
    uint64_t *value[16];
    for (int r = 0; r < 16; r++) value[r] = (uint64_t *)&all[order[r]];
    return answer((const uint8_t *)all[REG_RIP], value, (uint64_t)fault);
}
static struct sigaction before;
static void on_fault(int number, siginfo_t *what, void *context) {
    if (!nothing_answers(context, what->si_addr)) sigaction(number, &before, nullptr);                  // it happens again, and then it counts
}
void follow_nothing(void) {
    struct sigaction now = {};
    now.sa_sigaction = on_fault;
    now.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &now, &before);
}
#endif
#else
void follow_nothing(void) {}
bool nothing_answers(void *, void *) { return false; }
#endif
