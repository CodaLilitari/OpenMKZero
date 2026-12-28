// The player of tunes. Every sound of the game is a tune: some notes, or an hour of music. A tune has parts that play
// together; its song is the tune as it plays just now, and there can be more than one of them. The notes of all parts
// share the 24 voices of the sound unit. Tunes and what they sound like come in one file: see player.cpp and voices.cpp.
#pragma once
#include "play.h"

struct part_head {              // in the file
    u8 kind, echo;              // 1: music. The others are sounds
    u16 patch;
    s16 pitch;
    u8 loud, side, f08, modes;
    u16 beat, tempo;            // ticks, and beats a minute
    u16 label_count;
    s32 bytes;
};
struct tune_part { ptr<part_head> head; ptr<u32> labels; ptr<u8> notes; };
struct tune { u16 part_count, f02; s32 bytes; s32 f08; ptr<tune_part> parts; };  // parts: null if it is not there

enum part_state : u32 { PLAYS = 1, SILENT = 2, HELD = 4, RESTS = 8, ENDS = 0x10, AGAIN = 0x20, JUMPED = 0x40, PEDAL_UP = 0x80 };
struct part {                   // of a song
    u8 state, number, song, kind;
    u16 patch;
    s16 pitch;                  // off the note's own
    s32 wait;                   // 08: till the next command, in ticks
    u8 echo, loud, side, modes;
    u8 driver, voices, f12, f13;                // 10: and how many voices it has
    s16 beat, tempo, label_count;
    u16 f1a;
    s32 step;                   // 1c: ticks a call, in 65536ths
    u32 rest;                   // 20
    s32 waited, ticks, end;     // 24
    ptr<u8> first, now;         // 30: its commands
    ptr<u32> labels;            // where it can jump to
    ptr<ptr<u8>> back, back_top, back_end;      // 3c: where it goes back to
    s32 bytes, bytes_too;
};
struct song {
    u8 state, plays;            // bit 0: this one is in use
    s16 number;
    u8 part_count, running, f06, f07;
    s32 channel;                // 08: the game's name for it
    ptr<u8> parts;              // their numbers. 255: none
    ptr<u8> gates, counts;      // 10
};
struct tone {                   // one of a patch: a wave for some of the notes
    u8 priority, f01, loud;
    s8 side;
    u8 note, fine;              // where the wave is at home
    u8 lowest, highest;
    s8 down, up;                // how far it bends
    s16 wave;
    u16 adsr, release;          // as the sound unit wants them
};
struct patch { u8 count, f01; s16 first; };
struct wave { s32 f00, bytes, place; };          // place: in the sound unit's memory. 0: it is not there
enum voice_state : u8 { IN_USE = 1, FADES = 2 };
struct voice {
    u8 state, driver, number, part;
    u8 priority, note, velocity, goes_on;       // goes_on: only because of the pedal
    ptr<tone> sounds;
    ptr<wave> with;
    u32 until;                  // 10: ms
};
struct tune_list { u32 magic, version, f08, f0c, packed, f14; s32 bytes; u32 f1c; ptr<tune> tunes; };
struct patch_list { u32 f00; s16 patches, f06, tones, f0a, waves, f0e; u32 f10, f14, at; };
struct player {
    ptr<u32> clock;             // ms
    u8 songs, parts, voices, voice_count;       // how many there are just now
    u8 f08, callbacks, parts_a_song, depth;
    ptr<tune_list> list;        // 0c
    u32 callback_list;
    ptr<patch_list> patches;
    ptr<song> all_songs;        // 18
    ptr<part> all_parts;
    ptr<voice> all_voices;
};
static_assert(sizeof(part_head) == 0x14 && sizeof(tune) == 0x10 && sizeof(part) == 0x50 && offsetof(part, step) == 0x1c && offsetof(part, now) == 0x34 &&
              offsetof(part, back) == 0x3c && sizeof(song) == 0x18 && sizeof(tone) == 0x10 && sizeof(wave) == 12 && sizeof(voice) == 0x14 &&
              offsetof(player, all_songs) == 0x18, "player");

struct driver_setup { u32 open, read, move, size, close, fault, curve, sides; s32 a_second, own_clock, ends_quiet_voices; };

GLOBAL(ptr<player>, tune_player, 0x80128be0);
GLOBAL(s32, player_is_ready, 0x800d758c);
enum { NO_PART = 255 };

// voices.cpp: what a part's commands do to its voices
void begin_voices(void);
void tend_voices(void);                                         // every call
void stop_part(part *p);
void silence_part(part *p);
void set_patch(part *p);
void set_pitch(part *p, s16 pitch);
void set_loudness(part *p, u8 loud);
void set_side(part *p, u8 side);
void set_pedal(part *p);
void set_part_echo(part *p);
void begin_note(part *p);
void end_note(part *p);
void end_voices(void);
void give_part_back(part *p);                                   // player.cpp
// What sounded when all was stopped, to be heard again
void keep_notes(s32 what);
void keep_no_notes(void);
void play_kept_notes(s16 song_number, u8 number, part *p);
s32 fading_time(void);
void set_fading_time(s32 ms);
