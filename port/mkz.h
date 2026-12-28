// OpenMKZero port: the game's own structures and variables (US PlayStation, SLUS-00476).
//
// Fields and variables named fXXX or gXXXX are used but not understood yet. Give one a name when you know
// what it is for, and only then.
#pragma once
#include "guest.h"

// Many of the game's questions are answered this way. It comes from the arcade games' carry flag.
enum { YES = 0x8000, NO = 0x4000 };

struct obj;
struct proc;

// ---- a process ---------------------------------------------------------------------------------------
// Everything that happens over time is one: a fighter, a camera move, a door. A process runs until it
// sleeps, and goes on there some frames later. The words at the end are its registers. Whoever starts a
// process leaves its arguments in them, and the new process gets a copy.
struct proc {
    ptr<proc> next;
    u32 f004;
    addr pc;                    // where it goes on
    u32 sp, fp, gp;             // the original's stack, in the 800 bytes below
    u8 stack[0x320];
    ptr<u16> buttons;           // 338: what its player holds down
    ptr<obj> obj2;
    ptr<proc> child;            // 340
    s32 f344;
    ptr<obj> f348;
    s32 f34c;
    s32 f350;                   // 350
    u16 health;
    u16 f356;
    u16 f358, f35a;
    s32 f35c;
    s32 f360, f364, f368, f36c;
    s32 f370, f374, f378, f37c;
    s32 f380, f384, f388, f38c;
    s32 f390, f394;
    ptr<obj> f398;
    s32 f39c;
    s32 f3a0;                   // 3a0
    u16 f3a4, f3a6, f3a8;
    u16 action;                 // what a fighter is doing, for the others to ask
    s16 f3ac, f3ae;
    s16 f3b0, f3b2;             // 3b0
    s32 ground;                 // the height it stands at
    s32 f3b8;
    u16 f3bc, f3be;
    u16 f3c0, f3c2, f3c4, f3c6; // 3c0
    u16 f3c8, f3ca, f3cc, f3ce;
    s16 f3d0, f3d2, f3d4, f3d6; // 3d0
    u16 pid;                    // what kind of process it is
    s16 sleep;                  // frames until its next turn
    u16 f3dc, f3de;
    ptr<obj> me;                // 3e0: its object
    ptr<obj> a11;
    s32 f3e8, f3ec;
    addr func;                  // 3f0: the function it was last told to go on in
    s32 a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10;
};
static_assert(sizeof(proc) == 0x420 && offsetof(proc, buttons) == 0x338 && offsetof(proc, me) == 0x3e0 &&
              offsetof(proc, action) == 0x3aa && offsetof(proc, pid) == 0x3d8, "struct proc");

// ---- an object ---------------------------------------------------------------------------------------
// A fighter, a missile, a drop of blood. Places and speeds have eight binary digits after the point.
struct obj {
    ptr<obj> next;
    ptr<proc> owner;
    s32 f8, fc;
    s32 vx, vy, vz;             // 10
    s32 f1c;
    s32 f20, f24, f28;          // 20
    s32 x, y, z;                // 2c
    s32 f38, f3c, f40;          // 38
    s32 f44, f48;
    u16 f4c, f4e;
    s32 f50, f54, f58;          // 50
    u16 f5c, f5e;
    s32 f60;                    // 60
    u32 f64;
    s16 f68, f6a, f6c, f6e;
    s16 f70;                    // 70
    u16 f72;
    ptr<u32> f74;
    u16 chr, f7a;               // 78: which character
    s32 f7c;
    u16 f80, f82;               // 80
    s32 f84;
    u16 f88, f8a;
    u16 flags, f8e;             // 8c: 10 turned round, 20 upside down
    s32 f90, f94, f98;          // 90
    s16 f9c, f9e;
    u8 r[4], g[4], b[4];        // a0: light at the four corners
    s16 dirz, fae, dirx, fb2;   // ac
    s32 fb4, fb8, fbc;
    s32 fc0, fc4, fc8, fcc;     // c0
    s32 fd0, fd4, fd8, fdc;     // d0
    s32 fe0, fe4, fe8;          // e0
    u16 fec, fee;
    s32 ff0, ff4;               // f0
    s16 ff8, ffa, ffc, ffe;
    s16 f100, f102, f104, f106; // 100
    s32 f108, f10c, f110, f114;
};
static_assert(sizeof(obj) == 0x118 && offsetof(obj, x) == 0x2c && offsetof(obj, chr) == 0x78 &&
              offsetof(obj, flags) == 0x8c && offsetof(obj, f102) == 0x102, "struct obj");

// ---- variables ---------------------------------------------------------------------------------------
GLOBAL(ptr<proc>, self, 0x800d8118);            // the process that has its turn
GLOBAL(ptr<proc>, first_process, 0x800d7e94);   // the list of those that run
GLOBAL(ptr<proc>, free_processes, 0x800d823c);
GLOBAL(u16, process_count, 0x800d8208);
GLOBAL(ptr<proc>, hero, 0x800d7f88);            // Sub-Zero's process
GLOBAL(ptr<obj>, hero_obj, 0x800d7e04);         // and his object
GLOBAL(u16, frames_passed, 0x800d82ce);         // television frames since the last tick; an interrupt counts them
GLOBAL(s16, pause_state, 0x800d804a);

template <class T> inline T &var(u32 a) { return *(T *)(psx_ram + (a & 0x1FFFFF)); }
template <class T> inline T *table(u32 a) { return (T *)(psx_ram + (a & 0x1FFFFF)); }
#define S8(a)  var<s8>(a)
#define U8(a)  var<u8>(a)
#define S16(a) var<s16>(a)
#define U16(a) var<u16>(a)
#define S32(a) var<s32>(a)
#define U32(a) var<u32>(a)

#include "functions.h"

// ---- the kernel's verbs --------------------------------------------------------------------------------
[[noreturn]] void become_at(addr func);
#define become(routine) become_at(AT(routine))                 // go on in another routine, for good
#define spawn(pid, routine) spawn_at(pid, AT(routine))         // start a process
