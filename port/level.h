// What a level is made of: its meshes, and the tables of where one can walk, hang and fall.
#pragma once
#include "mkz.h"

struct face {                   // a quad with a picture: its corners go round, and what else it needs stands behind them
    svec at[4];
    u16 uv3, uv2;
    s16 texture() const { return at[0].w; }
    s16 palette() const { return at[1].w; }
    u16 uv0() const { return at[2].w; }
    u16 uv1() const { return at[3].w; }
};
static_assert(sizeof(face) == 0x24, "face");
struct lights { u32 at[4]; };   // a colour for each corner, the way the graphics unit wants them

struct mesh {                   // quads that are drawn together
    s32 count;
    ptr<face> faces;
    ptr<lights> colours;
    u8 f0c[0x18 - 0x0c];
    matrix place;
    s16 band;                   // where in the ordering table: 32 entries each. Bit 8: it glows
    s16 frame_count;            // of a moving picture on it
    ptr<u8> frames;
    s32 like;                   // it has the lights of this one, less 1
    s32 f44;
};
struct wall { s32 x, y, z, w, h, f14; u32 kind; u8 f1c[0x20]; };                  // a block nobody gets into. y is its foot
struct platform { s32 x, y, z, count; svec points[16]; s32 f90; u32 kind; s32 f98, f9c[4], camera_y, fb0, slack; };
struct rope { s32 x, y, z, count; s16 band, there; u32 kind; u8 f18[0x20]; svec points[16]; };
struct spot { s32 x, y, z, w, h, there; u32 kind; s32 more[8]; };                // a place where something happens. y is its foot
enum spot_kind : u32 { DEADLY = 0x30, LEVER = 0x80, VIEW_BEGINS = 0x100, VIEW_AT_FLOOR = 0x200, VIEW_ENDS = 0x400, NO_SKY = 0x800, VIEW_STAYS = 0x1000,
    VIEW_CLOSER = 0x2000 };
struct marker { s32 x, y, z, r, g, b; };                                         // the light around it
struct walkway {                // a curve through points, for levels that turn
    s32 f000, count, x, y, z;
    svec points[48];
    s32 pace[45];               // from speed to parts of the way between two points
    s32 there;
    u32 kind;
    s32 number;                 // 250: of those the camera takes, one after the other
    u8 f254[0x18];
    s32 start;
};
static_assert(sizeof(mesh) == 0x48 && sizeof(wall) == 0x3c && sizeof(platform) == 0xb8 && sizeof(rope) == 0xb8 && sizeof(spot) == 0x3c &&
              sizeof(walkway) == 0x270 && offsetof(walkway, pace) == 0x194 && offsetof(platform, kind) == 0x94, "level");

GLOBAL(s32, mesh_count, 0x800d7620);
GLOBAL(ptr<mesh>, meshes, 0x800d8070);
GLOBAL(ptr<wall>, walls, 0x800d7d88);
GLOBAL(s32, wall_count, 0x800d7e10);
TABLE(u8, wall_there, 0x800f9198, 200);
GLOBAL(ptr<platform>, floors, 0x800d7f18);
GLOBAL(s32, floor_count, 0x800d7f78);
TABLE(u8, floor_there, 0x80128be8, 200);
GLOBAL(ptr<rope>, ropes, 0x800d7da4);
GLOBAL(s32, rope_count, 0x800d7e28);
TABLE(rope, drawn_ropes, 0x80108c58, 8);                                          // as they hang just now
GLOBAL(ptr<spot>, places, 0x800d7d7c);
GLOBAL(s32, place_count, 0x800d82e0);
GLOBAL(ptr<marker>, markers, 0x800d81e0);
GLOBAL(s32, marker_count, 0x800d8230);
GLOBAL(ptr<walkway>, paths, 0x800d80ac);
GLOBAL(s32, path_count, 0x800d810c);

// How the levels' own routines look at the places
inline bool is_in(const spot &s, s32 x, s32 y) {                // whole dots
    return s.y >= y && y >= s.y - s.h && x >= s.x - (s.w >> 1) && s.x + (s.w >> 1) >= x;
}
inline bool is_in(const spot &s, const obj *o) { return is_in(s, o->x >> 8, o->y >> 8); }
struct piece_door { s16 piece, like, wall; };                   // a mesh that moves like another one, and the wall that goes with it
GLOBAL(s16, opened_doors, 0x800d7e0c);                          // of the Temple and the Prison, a bit each
inline s32 last_place(s32 piece) { return meshes[piece].frame_count - 1; }

// Things that lie about: see finds.cpp
struct find {
    s32 x, y, z, depth;
    s32 kind;                   // 10: see there
    s32 what;                   // for its routine. Bit 15: it is not there yet
    addr taken_by;              // 18: called when he has it
    s32 w, h, picture, palette;
    s32 taken;                  // 2c
};
inline void appear_at(find *f, s32 x) { f->what &= ~0x8000; f->x = x; }

// Some levels number what their places do: bits 4 to 11 of the kind, with these above them
enum : u32 { WHAT_HAPPENS = 0x8000, WHAT_CAMERA_DOES = 0xc000, SWITCHED_OFF = 0x4000 };
inline s32 number_of(const spot &s) { return s.kind >> 4 & 0xff; }
void camera_does(const spot &s);                                // scenery.cpp
GLOBAL(s32, least_view_x, 0x800d7f44);                          // where the camera may be, if no place says anything else
GLOBAL(s32, least_view_y, 0x800d7f4c);
GLOBAL(s32, most_view_x, 0x800d7f54);
GLOBAL(s32, most_view_y, 0x800d7f5c);

// levels.cpp: what most of them do when they begin
void nothing_placed(void);                                      // none of the foes has been there
void everything_there(void);                                    // all walls and floors, and the moving pictures
void keep_pieces_moving(void);
void enemies_from(u32 list);
bool falls_to_his_death(s32 place, s32 &last, s16 &times, s16 long_enough = 21);         // falls.cpp
void falls_sooner(s32 place, u16 &last, s16 &times);
void watch_places_with(u32 functions, void (*each_time)(void) = nullptr);                          // scenery.cpp: the lowest bit of a place's kind says which

// For scenes
GLOBAL(s16, scene_has_camera, 0x800d7a94);
inline void put_view(s32 x, s32 y) {                            // the camera there. What it keeps to may count or not
    eye.left = eye.right = eye.x = x;
    eye.top = eye.bottom = eye.y = y;
}
inline void hold_view(s32 x, s32 y) { eye.limited = eye.f34 = 1; put_view(x, y); }             // and nowhere else
bool stands_or_walks(void);                                     // hero.cpp
void stop_hero(void);
void hero_plays(s32 script, u16 rate);                          // of his own file, whatever he does
