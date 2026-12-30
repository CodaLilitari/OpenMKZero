// OpenMKZero port: the game's structures and shared variables, and the calls every module uses.
//
// Fields are named as far as their use is known. fNN stands for the word or half at offset 0xNN.
// Positions are 24.8 fixed point: x to the right, y down, z away. Angles are 4096 to the circle.
#pragma once
#include "guest.h"
#include "enhanced.h"

// Questions are answered this way throughout. A few routines have a third answer, "neither".
enum answer : u16 { YES = 0x8000, NO = 0x4000, NEITHER = 0x5555 };

struct obj;
struct proc;

struct svec { s16 x, y, z, w; };
struct vec { s32 x, y, z, w; };
struct matrix { s16 m[3][3]; s16 pad; s32 t[3]; };          // 4.12, and where it moves things to
struct rect { s16 x, y, w, h; };

// One picture of an animation, as an object holds it: the disc's, turned the way the object faces.
struct picture {
    ptr<u8> image;
    s16 w, h;
    s16 left, top;              // from its corner to the object's own point
    s16 mid, foot;              // the same, for the way it is turned now
};

// ---- a process ---------------------------------------------------------------------------------------
// Everything that acts has one: fighters, the pause menu, a falling stone. See process.cpp.
struct proc {
    ptr<proc> next;
    u32 f004;
    addr pc;                    // 008: where it goes on
    u32 sp, fp, gp;
    u8 stack[0x320];
    ptr<u16> buttons;           // 338: the pad it follows
    ptr<obj> foe_obj;           // 33c: the one it fights, or belongs to
    ptr<proc> foe;              // 340
    ptr<proc> held;             // 344
    ptr<obj> part;              // 348: a second object of its own: a head, a weapon
    s32 f34c;
    ptr<obj> glow;              // 350: the coloured copy of a fighter's picture
    u16 health;                 // 354
    u16 f356;
    u16 f358, f35a;
    s32 f35c;
    s32 f360, f364, f368, f36c;
    s32 f370, f374, f378, f37c;
    s32 f380, f384, f388;
    addr each_frame;            // 38c: called every frame of a jump
    s32 f390, f394;
    ptr<obj> f398;
    s32 f39c;
    s32 f3a0;
    u16 f3a4;
    u16 rate, rate_left;        // 3a6: frames per picture of an animation, and left of this one
    u16 action;                 // 3aa: what it is doing. Others go by this.
    s16 f3ac, f3ae;
    s16 on_rope;                // 3b0
    u16 in_air;                 // 3b2: frames since it left the ground
    s32 ground;                 // 3b4: y of what is below it
    s32 f3b8;
    u16 state;                  // 3bc
    u16 f3be;
    u16 f3c0, blow, f3c4, f3c6; // 3c2: the attack it is making
    u16 f3c8, f3ca, hits, f3ce; // 3cc: how often it has been hit in a row
    s16 f3d0, f3d2, f3d4, f3d6;
    u16 pid;                    // 3d8: what kind of process
    s16 sleep;                  // 3da: ticks until its next turn
    u16 f3dc, f3de;
    ptr<obj> me;                // 3e0
    ptr<s32> script;            // 3e4: the animation: see scripts.cpp
    s32 f3e8, f3ec;
    addr func;                  // 3f0: the routine it last went on in
    s32 a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10;     // 3f4: its own variables, handed to its children
};
static_assert(sizeof(proc) == 0x420 && offsetof(proc, buttons) == 0x338 && offsetof(proc, func) == 0x3f0 &&
              offsetof(proc, pid) == 0x3d8 && offsetof(proc, ground) == 0x3b4, "proc");

// ---- an object: something drawn at a place in the level ------------------------------------------------
struct obj {
    ptr<obj> next;
    ptr<proc> owner;
    s32 kind;
    s32 floor_y;                // 00c: of the nearest floor below
    s32 gravity;                // 010
    s32 speed, fall;            // 014: along the way it faces, and down
    s32 f1c;
    s32 spin_x, spin_y, spin_z;
    s32 x, y, z;                // 02c
    s32 was_x, was_y, was_z;    // 038: a frame ago
    s32 turn_x, turn_y, turn_z;
    s32 off_x, off_y;           // 050: moves the picture, not the object
    s32 f58;
    s16 depth, f5e;             // 05c: lists are sorted by this, then by y
    s32 f60;
    u32 look;                   // 064: HIDDEN and so on
    s16 page, u, v, w;          // 068: its picture in video memory
    s16 h;
    u16 tag;                    // 072: to find all of a kind
    ptr<s32> shown;             // 074: the picture it shows, in its character's file
    u16 chr, f7a;               // 078: the character
    ptr<picture> pic;           // 07c
    u16 clut, f82;
    s32 f84;
    s16 scale_x, scale_y;       // 088: 256 is life size
    u16 flags, f8e;             // 08c: MIRRORED and so on
    s32 f90, f94;
    ptr<s32> file;              // 098: its character's file: animations, then pictures
    s16 slot, palette;          // 09c
    u8 r[4], g[4], b[4];        // 0a0: a colour for each corner
    s16 dirx, fae, dirz, fb2;   // 0ac: the way it moves, as an angle about y (fae)
    s32 fb4, fb8, fbc;
    s32 fc0, fc4, fc8, fcc;
    s32 fd0, fd4;
    s32 height;                 // 0d8: from its point to its feet
    s32 path;                   // 0dc: the walkway it is on, or 0
    s32 along, was_along;       // 0e0: how far along that, in points and 65536ths
    s32 grip;                   // 0e8: ~n: it hangs from the edge of floor n. n: it is tied to floor n
    s16 fec, fee;
    s32 ff0;
    ptr<obj> ff4;
    s16 ff8;                    // 0f8: his place in the level's list of foes
    u16 ffa;
    s16 tint_r, tint_g, tint_b, f102;
    s16 f104, f106;
    picture own;                // 108
};
static_assert(sizeof(obj) == 0x118 && offsetof(obj, x) == 0x2c && offsetof(obj, look) == 0x64 &&
              offsetof(obj, pic) == 0x7c && offsetof(obj, file) == 0x98 && offsetof(obj, own) == 0x108, "obj");
inline s16 &tilt(obj *o) { return ((s16 *)(s32 *)&o->turn_z)[1]; }

enum { MIRRORED = 0x10, UPSIDE_DOWN = 0x20 };                  // obj::flags
enum look : u32 {                                              // obj::look
    ON_SCREEN = 1, SHOWN = 2, HAS_SHADOW = 0x10, HIDDEN = 0x20, CUT = 0x40, GLASS = 0x400, SHOWN_ANYWHERE = 0x1000, SEE_THROUGH = 0x2000
};

// ---- the picture ----------------------------------------------------------------------------------------
// A packet for the graphics unit: a quad with a picture and a colour for each corner. Shorter ones use the
// first fields.
struct packet {
    u8 link[3], length;
    u8 r0, g0, b0, code;
    s16 x0, y0; u8 u0, v0; u16 clut;
    u8 r1, g1, b1, p1;
    s16 x1, y1; u8 u1, v1; u16 page;
    u8 r2, g2, b2, p2;
    s16 x2, y2; u8 u2, v2; u16 pad2;
    u8 r3, g3, b3, p3;
    s16 x3, y3; u8 u3, v3; u16 pad3;
};
static_assert(sizeof(packet) == 0x34, "packet");

// Where to draw, and what is shown
struct drawn_area { rect clip; s16 x, y; rect window; u16 page; u8 dither, on_screen, clears, r, g, b; };
struct shown_area { rect in_memory, on_screen; u8 interlaced, deep, unused[2]; };
static_assert(sizeof(drawn_area) == 0x1c && sizeof(shown_area) == 0x14, "areas");

// One of the two pictures that are drawn in turn: its settings, its ordering table and its packets. What
// stands at the end of the table is drawn first.
enum { FARTHEST = 1023, BACKDROP = 1000 };
struct frame {
    drawn_area draw;
    u8 draw_packet[0x40];       // the library's
    shown_area show;            // 005c
    u32 order[1024];            // 0070
    u8 packets[0xfa70 - 0x1070];
    ptr<packet> next;           // fa70: where the next packet goes
    u32 spare[10], spare_end, spare_count, fa_a4;
};
static_assert(offsetof(frame, next) == 0xfa70 && sizeof(frame) == 0xfaa8, "frame");

// A picture in video memory, and a palette
struct texture {
    u16 page;
    u8 u, v;
    s16 x, y, w, h;             // in video memory
    s16 users, used;
};
struct colours {
    s16 row;
    u16 clut;
    s16 kind, users;
};
// The same without a picture (the first four corners' fields), and a plain sprite
struct plain_quad {
    u8 link[3], length;
    u8 r0, g0, b0, code; s16 x0, y0;
    u8 r1, g1, b1, p1; s16 x1, y1;
    u8 r2, g2, b2, p2; s16 x2, y2;
    u8 r3, g3, b3, p3; s16 x3, y3;
};
struct flat_quad {              // and in one colour
    u8 link[3], length;
    u8 r, g, b, code; s16 x0, y0, x1, y1, x2, y2, x3, y3;
};
struct sprite {
    u8 link[3], length;
    u8 r, g, b, code;
    s16 x, y; u8 u, v; u16 clut;
    s16 w, h;
};
GLOBAL(ptr<frame>, drawing, 0x800d8130);
TABLE(frame, frames, 0x801093b0, 2);
TABLE(texture, textures, 0x80129ee8, 1300);
TABLE(colours, palettes, 0x801288e8, 704);      // an object's palette counts from the 128th
TABLE(u16, brightness, 0x8012e6a0, 65);         // of what a row of palettes colours: 128 leaves it as it is
TABLE(matrix, view, 0x800ac178, 1);             // the way the camera looks. Where it stands:
TABLE(vec, camera, 0x80130334, 1);

inline packet *new_packet(void) {
    packet *p = drawing->next;
    drawing->next = p + 1;
    note_packet(p, new_packets_are);
    return p;
}
// Puts a packet in front of what an entry of an ordering table has already
template <class T> inline void link_in(u32 &entry, T *p) {
    u32 word;
    memcpy(&word, p, 4);
    word = (word & 0xff000000) | (entry & 0xffffff);
    memcpy(p, &word, 4);
    entry = (entry & 0xff000000) | (guest_of(p) & 0xffffff);
}

// ---- variables everybody knows -------------------------------------------------------------------------
GLOBAL(ptr<proc>, self, 0x800d8118);            // whose turn it is
GLOBAL(ptr<proc>, first_process, 0x800d7e94);
GLOBAL(ptr<proc>, free_processes, 0x800d823c);
GLOBAL(u16, process_count, 0x800d8208);
GLOBAL(ptr<proc>, hero, 0x800d7f88);
GLOBAL(ptr<obj>, hero_obj, 0x800d7e04);
GLOBAL(ptr<proc>, foe, 0x800d7f8c);             // whoever the hero fights
GLOBAL(ptr<obj>, foe_obj, 0x800d7e08);
GLOBAL(u16, frames_passed, 0x800d82ce);         // vertical blanks since the last tick
GLOBAL(s16, pause_state, 0x800d804a);
GLOBAL(s32, level, 0x800d76a8);
GLOBAL(s16, difficulty, 0x800d7df6);
GLOBAL(ptr<obj>, scene, 0x800f9310);            // objects to draw, back to front
GLOBAL(s32, fighters_depth, 0x800d7e2c);
GLOBAL(ptr<u16>, hero_may, 0x800d8258);         // what a button may start just now, by button
GLOBAL(ptr<u16>, foe_may, 0x800d8260);
GLOBAL(s32, hero_waits, 0x800d8084);            // the player cannot do anything
GLOBAL(s16, show_loading, 0x800d81f0);
GLOBAL(s16, demo, 0x800d77f2);                  // 1: a recorded one plays
GLOBAL(s16, busy, 0x800d81de);                  // no button may interrupt this

// Memory without a name yet
inline s8 &S8(u32 a) { return *(s8 *)host_of(a); }
inline u8 &U8(u32 a) { return *(u8 *)host_of(a); }
inline s16 &S16(u32 a) { return *(s16 *)host_of(a); }
inline u16 &U16(u32 a) { return *(u16 *)host_of(a); }
inline s32 &S32(u32 a) { return *(s32 *)host_of(a); }
inline u32 &U32(u32 a) { return *(u32 *)host_of(a); }
template <class T> inline T *table(u32 a) { return (T *)host_of(a); }

inline s32 absolute(s32 v) { return v < 0 ? -v : v; }
inline s32 whole(s32 fixed) { return fixed >> 8; }

#include "functions.h"

// ---- the kernel's verbs --------------------------------------------------------------------------------
bool process_available(void);
[[noreturn]] void become_at(addr func);
#define become(routine) become_at(AT(routine))                 // go on in another routine, for good
#define spawn(pid, routine) spawn_at(pid, AT(routine))         // start a process

// files.cpp
u32 load_file(s32 file);                                       // into memory taken for it
void load_file_for(u32 variable, s32 file);                    // which keeps where it is

// library.cpp
void wait_for_event(u32 where);                                // inside a loop that waits for an interrupt
void load_image(s32 x, s32 y, s32 w, s32 h, u32 from);          // into video memory
void clear_image(s32 x, s32 y, s32 w, s32 h);

// The original moves its stack to the scratchpad for some long calculations. Until what it calls is native
// too, that goes on: some of it reads its own stack before writing there.
struct fast_stack {
    u32 was;
    fast_stack() : was(cpu->r[29]) { U32(0x1f8003fc) = was; cpu->r[29] = 0x1f8003f8; }
    ~fast_stack() { cpu->r[29] = was; }
};

// The camera follows the hero, at some distance and with some patience.
struct lens {
    s32 calm_x, calm_y;         // 000: how far he may go before it moves
    s32 off_x, off_y, off_z, f14;
    s32 pace, pace_step;        // 018: of 1024
    s32 left, right, limited;   // 020: and whether these two count
    s32 top, bottom, f34;
    s32 least_angle, most_angle;
    s32 stopped;                // 040
    s32 path_number, path;
    ptr<struct walkway> on;
    s32 along;                  // 050
    s32 x, y, z;                // 054
    s32 f60[5];
    s32 to_x, to_y, to_z, f80;  // 074
    svec way;                   // 084
};
GLOBAL(lens, eye, 0x800f8fd8);
GLOBAL(svec, eye_angles, 0x800d75f4);
static_assert(offsetof(lens, x) == 0x54 && offsetof(lens, to_x) == 0x74 && offsetof(lens, way) == 0x84, "lens");
GLOBAL(s32, eye_height, 0x800d767c);            // how far the camera stands above the hero's feet
GLOBAL(s32, eye_distance, 0x800d7e70);
GLOBAL(s16, stage, 0x800d8074);                 // of a level
GLOBAL(u16, game_mode, 0x800d7eea);             // what the game is at: 2 is play
GLOBAL(u16, pad_now, 0x800d7f6c);
GLOBAL(s32, next_palette, 0x800d765c);
GLOBAL(s32, blending, 0x800d75f0);              // of the pages that are loaded next
GLOBAL(u32, unpacked_end, 0x800d7df0);          // unpacked pictures go here, one behind the other

// Things for some length of time on the original's stack: for what a routine that is not native yet is to fill in
template <class T> struct on_stack {
    T *there;
    on_stack() { cpu->r[29] -= (sizeof(T) + 7) & ~7u; there = (T *)host_of(cpu->r[29]); }
    ~on_stack() { cpu->r[29] += (sizeof(T) + 7) & ~7u; }
    operator T *() const { return there; }
    T *operator->() const { return there; }
};

// The same at the very place where a routine has it in its frame: for what others find by its address
template <class T, s32 SIZE, s32 PLACE> struct in_frame {
    T *there;
    in_frame() { cpu->r[29] -= SIZE; there = (T *)host_of(cpu->r[29] + PLACE); }
    ~in_frame() { cpu->r[29] += SIZE; }
    T *operator->() const { return there; }
    T &operator*() const { return *there; }
};

// The next word of a script
inline s32 next_word(proc *p) { return *p->script++; }
