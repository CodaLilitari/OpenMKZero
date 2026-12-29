// OpenMKZero port: what the native player does beyond the original, if it is asked to. picture.cpp, helps.cpp and extras.cpp have it.
//
// The game itself goes on as ever: it draws into its own memory, thirty times a second. The player's own picture is drawn a second time
// from the same state, and nothing of that comes back into the game, so a run with it stays in step with the original.
#pragma once
#include "guest.h"
struct proc;
struct obj;
struct mesh;
struct rope;
struct vec;

struct exact { float x, y, z; };               // a point on the screen as it was worked out, and how far away it is. z 0: it is just there
enum part_of_picture : u8 { ALL_OVER, IN_WORLD, AT_LEFT, IN_MIDDLE, AT_RIGHT };       // where it belongs when the picture is wider

#ifdef MKZ_ALONE
extern part_of_picture new_packets_are;        // text and gauges
extern exact last_points[3];                   // the geometry unit's last three
void note_packet(const void *packet, part_of_picture where);
void note_corner(const void *xy, const exact &e);          // xy: the corner's place in the packet
bool has_own_picture(void);                    // not the console's
bool draws_own_picture(void);                  // just now, so without the console's limits
bool view_is_wide(void);                       // the one that is drawn just now. The game's own never is
// Where the thing stands whose corners come next, once the camera's view of it is set: more exactly than in the console's whole numbers.
// as_seen: what the console has made of the place, which it rounds, too. nullptr: the camera looks straight ahead, so it only moves things.
void stands_at(const obj *o, const vec &place, const s32 *as_seen);
void stands_on_ground(const obj *o, const vec &place, const s32 *as_seen);     // its shadow
void turns_at(const obj *o, const vec &place, const s32 *as_seen);     // its meshes. They are drawn at x, not at was_x
void stands_at(const mesh *m, const vec &place, const s32 *as_seen);
void stands_at(const rope *r, const vec &place, const s32 *as_seen);
void stands_on_screen(const s32 *xy);          // a layer of the sky
s32 in_order(const void *what, s32 part, s32 place);   // of the ordering table. In between, everything keeps the one it had
void keep_state_for_picture(void);             // before the game draws
void show_own_pictures(s32 half);              // of the turn: the ones it has room for
u16 helped_buttons(u16 pad);
extern s32 extra_lines;                        // more lines in the options: how many
void show_extra_lines(s32 line);
void take_extra_line(s32 n, proc *dragons);
const s16 *extra_place(void);                  // for the dragons beside such a line
bool goes_to_duels(void);                      // the menus open at the list of opponents
bool added_routine(u32 address);               // whether there is one of our own, which has run then
bool goes_without(void);                       // when a routine of a level that is not there is called
void film_plays(const u8 *place);              // for the pack that cleans the films up: which one it is. nullptr: it is over
extern bool more_can_come;                     // more processes than the original's 60: see process.cpp
#else
static part_of_picture new_packets_are;
static const exact last_points[3] = {};
inline void note_packet(const void *, part_of_picture) {}
inline void note_corner(const void *, const exact &) {}
inline bool has_own_picture(void) { return false; }
inline bool draws_own_picture(void) { return false; }
inline bool view_is_wide(void) { return false; }
inline void stands_at(const void *, const vec &, const s32 *) {}
inline void stands_on_ground(const void *, const vec &, const s32 *) {}
inline void turns_at(const void *, const vec &, const s32 *) {}
inline void stands_on_screen(const s32 *) {}
inline s32 in_order(const void *, s32, s32 place) { return place; }
inline void keep_state_for_picture(void) {}
inline void show_own_pictures(s32) {}
inline u16 helped_buttons(u16 pad) { return pad; }
enum { extra_lines = 0, more_can_come = 0 };
inline void show_extra_lines(s32) {}
inline void take_extra_line(s32, proc *) {}
inline const s16 *extra_place(void) { return nullptr; }
inline bool goes_to_duels(void) { return false; }
inline void film_plays(const u8 *) {}
#endif
struct belongs {                               // what is written while this is there belongs elsewhere
    part_of_picture was;
    belongs(part_of_picture p) : was(new_packets_are) { new_packets_are = p; }
    ~belongs() { new_packets_are = was; }
};
