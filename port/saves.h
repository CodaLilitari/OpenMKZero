// What stands on the memory card: fourteen saved games in one file. See saves.cpp and card.cpp.
#pragma once
#include "mkz.h"

struct saved_game {
    s32 made;                   // a number that grows from one to the next
    s32 level, lives_at_first, points, things[10], buttons[8];
    s32 difficulty, sound, music, other_prison, credits_at_first;
    s32 number;                 // of those made in this level
    s32 lives, credits;
};
struct card_file {
    u8 picture[0x200];          // what the console's own menu shows
    s32 next;
    s32 empty[14];
    s32 made_in[7];             // by level, in the order one plays them
    u32 sum;
    saved_game games[14];
};
static_assert(sizeof(saved_game) == 0x78 && offsetof(card_file, games) == 0x25c, "card_file");
enum { READY, NO_CARD, NOT_FORMATTED, FULL_CARD, SPOILT };      // answers about the card
