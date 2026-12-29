// OpenMKZero port: how native code sees the game's memory.
//
// The game's data stays laid out as the disc has it, in 2 MB of RAM with 32-bit addresses, because the
// levels, characters and scripts on the disc are full of such addresses. `ptr<T>` is one of them. It
// converts to and from an ordinary pointer, so the code that uses it reads like any other C.
//
// The port is C++17 used as C: no exceptions, no RTTI, no standard library beyond the C headers.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "runtime.h"

typedef int8_t s8;   typedef uint8_t u8;
typedef int16_t s16; typedef uint16_t u16;
typedef int32_t s32; typedef uint32_t u32;
typedef int64_t s64; typedef uint64_t u64;
typedef u32 addr;            // an address the port only passes on: mostly one of the game's functions

extern psx_cpu *cpu;         // the registers, for the routines that are not native yet

[[noreturn]] void port_stop(u32 where, const char *what, ...);
bool films_are_off(void);    // the player was told to leave them out

extern "C" u8 scratchpad[0x400];   // 1 KB of fast memory at 0x1f800000. The original puts its stack there at times.

#ifdef MKZ_ALONE
enum : u32 { RAM_SIZE = 0x400000 };            // twice the console's: the player's own picture is made in the second half
#else
enum : u32 { RAM_SIZE = 0x200000 };
#endif
inline u8 *host_of(u32 at) {
    u32 physical = at & 0x1FFFFFFFu;
    if (physical < 0x00800000u) return psx_ram + (physical & (RAM_SIZE - 1));
    if (physical - 0x1F800000u < 0x400u) return scratchpad + (physical & 0x3FFu);
    port_stop(at, "%08x is not an address in RAM", at);
}
inline u32 guest_of(const void *p) {
    if (!p) return 0;
    size_t offset = (size_t)((const u8 *)p - psx_ram);
    if (offset < RAM_SIZE) return 0x80000000u + (u32)offset;
    offset = (size_t)((const u8 *)p - scratchpad);
    if (offset < 0x400u) return 0x1F800000u + (u32)offset;
    port_stop(0, "a pointer to the host's memory was about to go into the game's");
}

template <class T> struct ptr {
    u32 at;
    operator T *() const { return at ? (T *)host_of(at) : nullptr; }
    explicit operator bool() const { return at != 0; }
    T *operator->() const { return (T *)host_of(at); }
    ptr &operator=(T *p) { at = guest_of(p); return *this; }
    ptr &operator+=(s32 n) { at += n * (s32)sizeof(T); return *this; }
    ptr operator++(int) { ptr was = *this; *this += 1; return was; }
};

template <class T> inline bool operator==(ptr<T> a, ptr<T> b) { return a.at == b.at; }
template <class T> inline bool operator!=(ptr<T> a, ptr<T> b) { return a.at != b.at; }

template <class T> inline T *at_address(u32 a) { return a ? (T *)host_of(a) : nullptr; }

// for (s32 n : each(3, 5, 8))
template <size_t N> struct numbers { s32 v[N]; const s32 *begin() const { return v; } const s32 *end() const { return v + N; } };
template <class... T> inline numbers<sizeof...(T)> each(T... n) { return {{(s32)n...}}; }

// Named variables and tables at the addresses where the game keeps them.
#define GLOBAL(type, name, address) \
    [[maybe_unused]] static type &name = *(type *)(psx_ram + ((address) & 0x1FFFFF))
#define TABLE(type, name, address, count) \
    [[maybe_unused]] static type (&name)[count] = *(type (*)[count])(psx_ram + ((address) & 0x1FFFFF))

// ---- calls between native routines and the rest --------------------------------------------------
template <size_t... I> struct indices {};
template <size_t N, size_t... I> struct count_up : count_up<N - 1, N - 1, I...> {};
template <size_t... I> struct count_up<0, I...> { typedef indices<I...> type; };

template <class T> struct reg {                                  // one register: integers
    static T from(u32 v) { return (T)v; }
    static u32 to(T v) { return (u32)(s32)v; }
};
template <class T> struct reg<T *> {                             // and pointers
    static T *from(u32 v) { return at_address<T>(v); }
    static u32 to(T *v) { return guest_of(v); }
};
template <class T> struct reg<ptr<T>> {
    static ptr<T> from(u32 v) { return {v}; }
    static u32 to(ptr<T> v) { return v.at; }
};

inline u32 argument(psx_cpu *c, unsigned n) {                    // a0 to a3, then the stack
    if (n < 4) return c->r[4 + n];
    u32 v; memcpy(&v, host_of(c->r[29] + 4 * n), 4); return v;
}

enum { RESULT_NONE, RESULT_BYTE, RESULT_HALF, RESULT_WORD };
template <class R> struct result { enum { kind = sizeof(R) == 1 ? RESULT_BYTE : sizeof(R) == 2 ? RESULT_HALF : RESULT_WORD }; };
template <> struct result<void> { enum { kind = RESULT_NONE }; };

// What an argument is, for whoever has to make one up (trials.cpp).
enum : u8 { ARG_DATA, ARG_NUMBER, ARG_PROC, ARG_OBJ, ARG_LIST };
struct proc;
struct obj;
template <class T> struct argument_kind { enum { value = ARG_NUMBER }; };
template <class T> struct argument_kind<T *> { enum { value = ARG_DATA }; };
template <class T> struct argument_kind<ptr<T>> : argument_kind<T *> {};
template <> struct argument_kind<proc *> { enum { value = ARG_PROC }; };
template <> struct argument_kind<obj *> { enum { value = ARG_OBJ }; };
template <> struct argument_kind<ptr<obj> *> { enum { value = ARG_LIST }; };

// bridge<F>::call is F as the runtime calls it, with arguments and answer in the registers.
template <class S, S F> struct bridge;
template <class R, class... A, R (*F)(A...)> struct bridge<R (*)(A...), F> {
    enum { kind = result<R>::kind, count = sizeof...(A) };
    static constexpr u8 kinds[sizeof...(A) + 1] = {(u8)argument_kind<A>::value..., 0};
    template <size_t... I> static R go(psx_cpu *c, indices<I...>) {
        (void)c;
        return F(reg<A>::from(argument(c, (unsigned)I))...);
    }
    static void call(psx_cpu *c) {
        typename count_up<sizeof...(A)>::type order;
        if constexpr (kind == RESULT_NONE) go(c, order);
        else c->r[2] = reg<R>::to(go(c, order));
    }
};

// guest<R>(address, ...) calls a routine by its address: one that is not native yet, or a pointer in the
// game's data. The registry sends it to native code where there is some.
template <class T> inline u32 pass(T v) { return reg<T>::to(v); }
inline u32 pass(decltype(nullptr)) { return 0; }
void call_address(u32 address, const u32 *arguments, unsigned count);
void go_to(u32 address);                       // the same with what the registers hold
void code_is_loaded(s32 file);                 // a level's own routines are in memory now

template <class R = void, class... A> inline R guest(u32 address, A... a) {
    const u32 v[sizeof...(A) + 1] = {pass(a)..., 0};
    call_address(address, v, sizeof...(A));
    if constexpr (result<R>::kind != RESULT_NONE) return reg<R>::from(cpu->r[2]);
}

// A routine that is not native yet. r800389b8(1) calls it.
struct todo {
    u32 at;
    template <class... A> u32 operator()(A... a) const { return guest<u32>(at, a...); }
};

// at<&f> is the address the game knows a routine by. functions.h has one for each.
constexpr u32 known_address(const todo *t) { return t->at; }
template <class F> constexpr u32 known_address(F) { return 0; }
template <auto F> inline constexpr u32 at = known_address(F);
template <u32 A> constexpr u32 checked() { static_assert(A, "this routine has no address: is it marked PORT?"); return A; }
#define AT(routine) (checked<::at<&routine>>())
#define PORT(...)            /* PORT(address) or PORT(level, address): tools/port.py reads these */
#define NOT_NEEDED(...)      /* NOT_NEEDED(address, why) or with more addresses: the port does without this routine */
// LEFT_OVER(level, from, to, why): the original writes there and nothing reads it. The port does not, and comparisons leave it out.
struct left_over { const char *level; u32 from, to; const left_over *next; left_over(const char *, u32, u32); };
#define LEFT_OVER(level, from, to, ...) static const left_over left_over_##from(#level, from, to);
#define NOT_TRIED(...)       /* NOT_TRIED(address, why): the trials cannot make up its input; port.py check compares it in runs */
#define LIMITS(...)          /* LIMITS(address, 0: 0..9, 2: 0..99): what its arguments can be, for the trials */
#define VALUES(...)          /* VALUES(address, 0..2): the same for a variable */

// What the trials are to know is only there in the checker. The player that is built without the originals has no trials.
u32 any(u32 count);
bool has_code_of(const char *level);                           // that level's own routines are in memory
#ifndef MKZ_ALONE
// TRY_WHEN(routine, condition): only then can the game get there; the trials leave the rest out. The
// condition may put things right first, since it is asked before either of the two runs.
struct trial_rule {
    const char *name;
    bool (*holds)(void);
    const trial_rule *next;
    trial_rule(const char *routine, bool (*condition)(void));
};
#define TRY_WHEN(routine, ...) static const trial_rule rule_for_##routine(#routine, [] { return (bool)(__VA_ARGS__); });

// TRY_AS(low, high): whose turn it is in the trials of this file: a process with one of these numbers (pid)
struct trial_cast {
    const char *file;
    u16 low, high;
    const trial_cast *next;
    trial_cast(const char *here, u16 from, u16 to);
};
#define TRY_AS(low, high) static const trial_cast the_cast(__FILE__, low, high);

// TRY_WITH(routine, n, value): what the trials pass as its argument n. any(count) is a number below count.
struct trial_gift {
    const char *name;
    u32 which, (*value)(void);
    const trial_gift *next;
    trial_gift(const char *routine, u32 n, u32 (*made)(void));
};
#define TRY_WITH(routine, n, ...) static const trial_gift gift_##n##_for_##routine(#routine, n, [] { return (u32)(__VA_ARGS__); });
#else
#define TRY_WHEN(...)
#define TRY_AS(...)
#define TRY_WITH(...)
#endif
