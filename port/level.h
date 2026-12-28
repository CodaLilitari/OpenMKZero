// What a level is made of: its meshes, and the tables of where one can walk, hang and fall.
#pragma once
#include "mkz.h"

struct mesh {                   // quads that are drawn together
    s32 count;
    ptr<u8> quads, lights;
    u8 f0c[0x3a - 0x0c];
    s16 frame_count;            // of a moving picture on it
    ptr<u8> frames;
    s32 like;                   // it has the lights of this one, less 1
    s32 f44;
};
struct zone { u8 f00[0x3c]; };
struct ground { u8 f00[0xb8]; };
struct spot { u8 f00[0x3c]; };
struct marker { u8 f00[0x18]; };
struct path { u8 f00[0x270]; };
static_assert(sizeof(mesh) == 0x48, "mesh");

GLOBAL(s32, mesh_count, 0x800d7620);
GLOBAL(ptr<mesh>, meshes, 0x800d8070);
GLOBAL(ptr<zone>, zones, 0x800d7d88);
GLOBAL(s32, zone_count, 0x800d7e10);
GLOBAL(ptr<ground>, floors, 0x800d7f18);
GLOBAL(s32, floor_count, 0x800d7f78);
GLOBAL(ptr<ground>, ledges, 0x800d7da4);
GLOBAL(s32, ledge_count, 0x800d7e28);
GLOBAL(ptr<spot>, places, 0x800d7d7c);
GLOBAL(s32, place_count, 0x800d82e0);
GLOBAL(ptr<marker>, markers, 0x800d81e0);
GLOBAL(s32, marker_count, 0x800d8230);
GLOBAL(ptr<path>, paths, 0x800d80ac);
GLOBAL(s32, path_count, 0x800d810c);
