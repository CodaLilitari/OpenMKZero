// What all the full-screen menus are made of. See menus.cpp.
#pragma once
#include "play.h"

enum menu_button : u32 { TAKE_BACK = 0x20, SELECT = 0x80, BEGIN = 0x800, GO_UP = 0x1000, GO_RIGHT = 0x2000, GO_DOWN = 0x4000, GO_LEFT = 0x8000 };
enum : u32 { STONE = 0x800bd4f0, GOLD = 0x800be6e4, BRIGHT = 0x800be6fc, TITLE_RED = 0x800be278,      // letters' colours
    MARBLE = 0x800be074, PAD_PICTURE = 0x800be4a0, CARD_PICTURE = 0x800be29c, TITLE_PICTURE = 0x800be720 };
enum { BIG_LETTERS = 800, CARVED = 991, SMALLER = 860 };        // fonts
enum : u32 { EXIT = 0x800d7978, NO_ = 0x800d7a44, YES_ = 0x800d7a48 };

inline bool pressed(u32 button, u32 before) { return pad_now & button && !(before & button); }
inline void tick(void) { play_sound(0x1fc, 0, 0x3f); }          // the cursor moves
inline void click(void) { play_sound(0x1fd, 0, 0x3f); }         // something is chosen

inline void marble(void) {
    put_piece(MARBLE, 950, 0, 0, 0);
    put_piece(MARBLE, 951, 160, 0, 0);
    put_piece(MARBLE, 952, 0, 120, 0);
    put_piece(MARBLE, 953, 160, 120, 0);
}
inline void full_picture(u32 colours, s32 first) {
    static const u8 corners[6][2] = {{0, 0}, {120, 0}, {220, 0}, {0, 120}, {120, 120}, {220, 120}};
    for (s32 n = 0; n < 6; n++) put_piece(colours, first + n, corners[n][0], corners[n][1], 0);
}
inline s32 print_centred(u32 text, s32 y, s32 gap = 1, u32 colours = STONE) { return print_big(table<u8>(text), 160, y, gap, colours, CARVED, 1); }
inline void print_title(u32 text) { print_big(table<u8>(text), 160, 20, 1, TITLE_RED, BIG_LETTERS, 1); }
void settings_from_card(void);                                  // saves.cpp
void print_hint(u32 text, s32 x);
void print_hints(bool select, bool back);

// The two dragons beside a line of a menu: a process that is told where they are
enum dragon_place { NO_DRAGONS = -1, IN_OPTIONS, IN_SOUND, IN_SETTINGS, IN_PASSWORD, IN_SAVE, IN_FORMAT, IN_TITLE };
inline void put_dragons(proc *dragons, s32 line, dragon_place where, bool both = true) {
    dragons->a0 = line;
    dragons->a1 = where;
    dragons->a2 = both;
}
