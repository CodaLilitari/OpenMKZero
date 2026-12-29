// OpenMKZero port: what the native player does beyond the original, if it is asked to. picture.cpp, helps.cpp and extras.cpp have it.
//
// The game itself goes on as ever: it draws into its own memory, thirty times a second. The player's own picture is drawn a second time
// from the same state, and nothing of that comes back into the game, so a run with it stays in step with the original.
#pragma once
#include "guest.h"
struct proc;

struct exact { float x, y, z; };               // a point on the screen as it was worked out, and how far away it is. z 0: it is just there
enum part_of_picture : u8 { ALL_OVER, IN_WORLD, AT_LEFT, IN_MIDDLE, AT_RIGHT };       // where it belongs when the picture is wider

#ifdef MKZ_ALONE
extern part_of_picture new_packets_are;        // text and gauges
extern exact last_points[3];                   // the geometry unit's last three
void note_packet(const void *packet, part_of_picture where);
void note_corner(const void *xy, const exact &e);          // xy: the corner's place in the packet
bool has_own_picture(void);                    // not the console's
bool draws_own_picture(void);                  // just now, so without the console's limits
bool view_is_wide(void);
void keep_state_for_picture(void);             // before the game draws
void show_halfway(void);                       // the picture between the last one and this one
bool show_own_picture(void);                   // whether there is one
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
inline void keep_state_for_picture(void) {}
inline void show_halfway(void) {}
inline bool show_own_picture(void) { return false; }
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
