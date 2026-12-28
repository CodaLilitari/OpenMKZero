// A cloud of small grains, as its maker describes it. See dust.cpp.
#pragma once
#include "level.h"

struct grain {
    s16 home_x, home_y, home_z, f06;
    s16 x, y, z, f0e;
    s16 speed_x, speed_y, speed_z, f16;
    s16 pull_x, pull_y, pull_z, f1e;
    s16 age, picture, f24, f26;
    ptr<grain> next;
};
struct cloud {
    ptr<grain> grains;
    ptr<face> quads;
    ptr<lights> colours;
    s32 palette;                // counted from 0
    ptr<s32> pictures;          // 10: how many, and their numbers
    s32 f14;
    s16 speed_x, speed_y, speed_z, ground;       // for grains that bounce there
    s16 pull_x, pull_y, pull_z, f26;
    s16 wild_x, wild_y, wild_z, f2e;    // negative: anything up to the pull
    s32 time;                   // 30: how long it goes on
    s32 life;                   // of a grain
    s32 every, at_once;         // new ones come
    s32 width;                  // 40: where they begin
    s32 chance;                 // of ten
    s32 most;
    s32 x, y, z;                // 4c
    s16 phases;                 // 58: that it goes through, with a colour and a size for each
    u8 colour[4][4];
    s16 size[4], f72;
    addr is_over, move, begin;  // 74
};
static_assert(sizeof(grain) == 0x2c && offsetof(cloud, time) == 0x30 && offsetof(cloud, phases) == 0x58 &&
              offsetof(cloud, size) == 0x6a && offsetof(cloud, is_over) == 0x74, "cloud");
void blow_grain(grain *g, const cloud *c);
