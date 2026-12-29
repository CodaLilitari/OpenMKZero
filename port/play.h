// How the game stands from one level to the next: credits and points, things he carries, volumes.
#pragma once
#include "mkz.h"

enum { ANYBODY = 0x15, PLACER = 0x70 };                         // pids
enum { TEMPLE, WIND, WATER, EARTH, PRISON, FIRE, ARENA = 7, BRIDGE, FORTRESS, OPPONENTS, ENDING };
GLOBAL(s32, loaded, 0x800d7f68);                                // what all stages of the level share is in memory
GLOBAL(u8, skip_scene, 0x800d8110);                             // no film and no menu before it
GLOBAL(s32, picture_time, 0x800d76cc);                          // pictures to come before the screen shows them
GLOBAL(s16, keeps_health, 0x800d806a);                          // the hero goes on with what he had
GLOBAL(s16, may_begin, 0x800d8082);
GLOBAL(u32, shared_end, 0x800d82fc);                            // of the memory that stays from stage to stage
GLOBAL(u32, unpack_to, 0x800d8078);
GLOBAL(s32, show_objects, 0x800d76d4);
GLOBAL(s16, first_scene, 0x800d8104);                           // of the Temple, which begins with the hero hidden
GLOBAL(s16, prison_scene, 0x800d813a);                            // and of the Prison
GLOBAL(s16, other_prison, 0x800d7664);
GLOBAL(u16, taken_down, 0x800d8290);                            // the Fortress's guardians, a bit each
GLOBAL(s16, music_volume, 0x800d7846);                          // of a hundred
GLOBAL(s16, sound_volume, 0x800d7844);
GLOBAL(s16, kept_difficulty, 0x800d7848);
GLOBAL(s16, credits, 0x800d8184);                             // to go on with when the lives are used up
GLOBAL(s32, lives, 0x800d7d48);
GLOBAL(s16, lives_at_first, 0x800d784a);
GLOBAL(s32, points, 0x800d7dc4);                                // of experience
TABLE(s16, most_points, 0x800ad200, 10);                        // that count in a level
GLOBAL(s32, special_moves, 0x800d830c);                         // the points have taught him
enum : u16 { IN_MENU = 1, IN_PLAY = 2, NO_CREDIT = 23, BETWEEN = 26, IN_THINGS = 22, IN_DEMO = 25 };      // game_mode

// Some of the characters. The three assassins of the last level can be spared or not.
enum who { SUB_ZERO = 4, WIND_GOD = 8, WATER_GOD = 11, FIRE_GOD, KIA, SCORPION = 18, JATAAKA, QUAN_CHI = 27, SAREENA, SHINNOK };

// Blows, as proc::action tells them: the hero's and those of everybody who fights like him
namespace doing {
enum : u16 { PUNCH = 0x101, OTHER_PUNCH, CROUCHING_PUNCH, LOW_BLOW, ROUNDHOUSE, HIGH_KICK, LOW_KICK, ELBOW, CLOSE_BLOW, OTHER_CLOSE_BLOW, KICK_IN_JUMP,
    PUNCH_IN_JUMP, SWEEP, UPPERCUT, LEAP_PUNCH = 0x200, LEAP_KICK, CROUCHES = 0x302 };
}

// Of each entry in a level's list of foes: how many are to come, and are there. obj::ff8 says which is his.
struct standing { s16 left, together, now, wait; };
TABLE(standing, standings, 0x80130348, 400);
GLOBAL(ptr<proc>, last_foe, 0x800d8100);
GLOBAL(u16, reaching, 0x800d7fa8);
GLOBAL(s16, amulet_taken, 0x800d7ad6);
GLOBAL(u32, sound_mark, 0x800d8268);
GLOBAL(u8, foes_rest, 0x800d812a);              // they only stand there
GLOBAL(s32, turns_asked, 0x800d7684);                          // how often the turn button went down
// Lists for hero_may
enum may : u32 { NOTHING = 0x800acb80, IN_LEAP = 0x800acb98, MAY_HANGING = 0x800acbb0, MAY_CROUCHED = 0x800acbc8, MAY_STANDING = 0x800acbe0,
    MAY_JUMPING = 0x800acbf8 };
GLOBAL(s32, now, 0x800d8284);                                  // a clock of ticks
GLOBAL(ptr<proc>, thrown, 0x800d80b4);                         // whom somebody takes hold of
// Two of them do not just fall: they stand dazed, and the hero's next uppercut takes the head off.
enum { DAZED = 2, FALLING = 1 };
GLOBAL(s16, last_scene, 0x800d8282);
GLOBAL(ptr<proc>, dazed_one, 0x800d7e50);
GLOBAL(ptr<obj>, his_head, 0x800d7d68);

struct request {                // what a tune is to sound like, instead of what stands in it. See player.cpp
    s32 which;                  // a bit for each of these: 1, 2, 4, 8, 256, and 16 for the mode
    u8 loud, side;
    u16 patch;
    s16 pitch;
    u8 mode, echo;
    s16 tempo;                  // 32
    s32 lasts;                  // 64: ticks. 128: it begins again and again
};
GLOBAL(request, last_request, 0x800f9178);
GLOBAL(request, song_request, 0x800ecb28);
inline void play_song(s32 number) { play_tune(number, 1, &song_request); }
inline void begin_song(s32 number) { song_request.which = 256; song_request.echo = 1; play_song(number); }      // with the level's echo

// The things he carries: a number for each, or -1
enum thing : s32 { NOTHING_ = -1, POTION = 1, HERBS = 4, HEALER = 12, FIRST_FIRE_ICON = 23, FIRST_FORTRESS_ICON = 29 };
TABLE(s32, things, 0x800ace28, 10);
GLOBAL(s32, opened, 0x800d7ee4);                                // locks, a bit each
GLOBAL(u16, at_lock, 0x800d8280);                               // the ones he stands at

enum { TEXT_COLOURS = 449, SECOND_COLOURS = 450 };
enum file_variables : u32 { WEAPONS = 0x800d7f2c, OWN = 0x800d82f4, BACKDROP_FILE = 0x800d7e98, DEMO_INPUT = 0x800d80e8 };

inline void wait_for_picture(void) { guest<>(0x8009c6f8, 0); }
inline void wait_till_gone(u16 pid) { while (find_process(pid, 0xffff)) sleep(2); }
