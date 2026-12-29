// The player of tunes: songs and their parts, and the commands in them. What is heard of it is in voices.cpp.
#include "player.h"

GLOBAL(s32, voices_there, 0x800d73b8);                          // how many there may be of all
GLOBAL(s32, songs_there, 0x800d73bc);
GLOBAL(s32, parts_there, 0x800d73c0);
GLOBAL(s32, gates_there, 0x800d73c4);                           // of a song
GLOBAL(s32, counts_there, 0x800d73c8);
GLOBAL(s32, callbacks_there, 0x800d73cc);
GLOBAL(s32, parts_a_song, 0x800d73d0);
GLOBAL(s32, depth_there, 0x800d73d4);
GLOBAL(s32, calls, 0x800d73e4);
GLOBAL(s32, milliseconds, 0x800d73e8);
GLOBAL(u16, calls_a_second, 0x800d73ec);
GLOBAL(s32, goes, 0x800d73f0);
GLOBAL(u32, part_of_millisecond, 0x800d73f4);
GLOBAL(s32, a_call, 0x800e7768);                                // in ms and 65536ths
GLOBAL(s32, was_begun, 0x800d7588);
LEFT_OVER(main, 0x800e7790, 0x800e7978, what the original does its sums in)
LEFT_OVER(main, 0x800bf054, 0x800bf060, where a list of free sound memory is: the driver keeps its own)
LEFT_OVER(main, 0x80130308, 0x80130310, the first entry of that list)
NOT_NEEDED(800a3d34 800a3d74, they keep the clock from interrupting. Here nothing is interrupted)
NOT_NEEDED(800a4548 800a4550 800a4558 800a4560 800a4714 800a471c 800a4738 800a4740 800a4768 800a4770 800a4778 800a4794 800a47b0 800a47b8 800a47c0 800a47c8 800a47d0, the commands of a part without voices. There is none)
NOT_NEEDED(800a4510 800a47d8 800a48f4 800a49e0 800a4ad4 800a4bc8 800a4cbc 800a4d00 800a4e7c 800a5054 800a51f4 800a5338 800a55d0 800a562c 800a56c8 800a5738 800a5790 800a588c, the commands of all parts: see obey)
NOT_NEEDED(800a3558 800a3a20 800ab2a0 800ab564 800aba3c 800abc64, parts of what starts and changes and stops tunes)
NOT_NEEDED(800a4214 800a4244 800a4270 800a42c0 800a9cb8 800a9d08 800a9d18 800a9d44 800a9db0 800aa6a8 800aa6e0 800a5bcc 800a5c04 800aa878 800aa8b8 800a3cd8, parts of how it begins and reads its files)
NOT_NEEDED(800a43ac, a division)
NOT_NEEDED(800a4078 800a40a8, a clock of its own. The game gives it one)
NOT_NEEDED(800a3c9c 800a3d00 800a3d08, unpacking and memory of its own that the game does without)
static bool as_always(void) { return player_is_ready && songs_there == 26 && parts_there == 25 && U8(0x800d7494) == 25 && voices_there == 24; }
static bool has_player(void) { return as_always() && tune_player->songs; }

// ---- time ------------------------------------------------------------------------------------------------------------------------------
PORT(800a3dd8) u16 player_rate(void) { return calls_a_second; }
PORT(800a3de8) void find_length_of_call(void) { a_call = 65536000 / calls_a_second; }
PORT(800a3db0) void set_player_rate(u16 a_second) { calls_a_second = a_second; find_length_of_call(); }
PORT(800a3e44) s32 length_of_call(void) { return a_call; }
LIMITS(800a3e54, 0: 1..200)
PORT(800a3e54) s32 step_of(s16 a_second, s16 beat, s16 tempo) { return (u64)((s64)tempo * ((s64)beat << 16)) / 60 / (u64)(s64)a_second; }
static void find_step(part &p) { p.step = step_of(calls_a_second, p.beat, p.tempo); }
PORT(800a3d10) void player_waits(void) { goes = 0; }
PORT(800a3d20) void player_goes(void) { goes = 1; }

// ---- songs and parts ----------------------------------------------------------------------------------------------------------------------
template <typename F> static void each_song(F what) {
    s32 left = tune_player->songs;
    for (s32 n = 0; n < songs_there && left; n++) {
        song &s = tune_player->all_songs[n];
        if (s.state & 1) { what(s); left--; }
    }
}
template <typename F> static void each_part(song &s, F what) {
    const u8 *number = s.parts;
    s32 left = s.part_count;
    for (s32 n = 0; n < tune_player->parts_a_song; n++) {
        if (number[n] == NO_PART) continue;
        what(tune_player->all_parts[number[n]]);
        if (!--left) break;
    }
}
template <typename C, typename F> static void parts_of(C is_meant, F what) { each_song([&](song &s) { if (is_meant(s)) each_part(s, what); }); }
static song &song_of(const part *p) { return tune_player->all_songs[p->song]; }

PORT(800a2e48) void let_rest(part *p, song *s) {
    if (p->state & RESTS) return;
    p->state |= RESTS | SILENT;
    if (!--s->running) s->plays = 0;
}
PORT(800a2dfc) void let_go_on(part *p, song *s) {
    if (!(p->state & RESTS)) return;
    p->state &= ~(RESTS | SILENT);
    if (++s->running) s->plays = 1;
}
TRY_WHEN(give_part_back, has_player())
TRY_WITH(give_part_back, 0, guest_of(&tune_player->all_parts[any(parts_there)]))
PORT(800a4568) void give_part_back(part *p) {                   // to those that are free
    song &s = song_of(p);
    if (!(p->state & RESTS)) { p->state |= RESTS; if (!--s.running) s.plays = 0; }
    if (!(p->state & HELD)) {
        for (s32 n = 0; n < tune_player->parts_a_song; n++) if (s.parts[n] == p->number) { s.parts[n] = NO_PART; break; }
        p->state &= ~PLAYS;
        tune_player->parts--;
        if (!--s.part_count) { s.state &= ~1; tune_player->songs--; }
    }
    p->state &= ~ENDS;
}

// ---- commands ----------------------------------------------------------------------------------------------------------------------------
// Between two of them stands how long to wait: seven bits a byte, the last one without the eighth
PORT(800a43cc) u8 *read_wait(u8 *from, s32 *wait) {
    s32 v = *from & 0x7f;
    while (*from++ & 0x80) v = v << 7 | (*from & 0x7f);
    *wait = v;
    return from;
}
enum command : u8 {
    PATCH = 7, PITCH = 9, LOUD = 12, SIDE, PEDAL, ECHO, NOTE = 17, NOTE_ENDS,
    CALL_BACK, JUMP_IF_OPEN, JUMP_TIMES, OPEN_GATE, RESET_COUNT, SET_COUNT, SONG_TEMPO, SONG_CALLS, SONG_JUMPS, SONG_RETURNS, SONG_ENDS,
    TEMPO, CALL, JUMP, RETURN, END, NOTHING_AT_ALL
};
TABLE(u8, lengths, 0x800d74a4, 36);                             // of the commands
static s16 word_at(const u8 *at) { return at[0] | at[1] << 8; }
static bool has_label(const part &p, s16 label) { return label >= 0 && label < p.label_count; }
static void jump(part &p, s16 label) {
    p.now = &p.first[p.labels[label]];
    p.wait = 0;
    p.state |= JUMPED;
}
static void call(part &p, s16 label) { *p.back_top = &p.now[lengths[SONG_CALLS]]; p.back_top += 1; jump(p, label); }
static void go_back(part &p) { p.back_top += -1; p.now = *p.back_top; p.wait = 0; p.state |= JUMPED; }
static void open_all(u8 *list, s32 count, u8 which) { if (which == 255) memset(list, 255, count & 255); else list[which] = 255; }
static void end_song(part &p) {
    each_part(song_of(&p), [](part &each) { stop_part(&each); });
    if (p.state & HELD) p.state |= JUMPED;
}
static void end_part(part &p) {                                 // or begin it again, but none that is too short
    enum { TOO_SHORT = 16 };
    if (p.state & AGAIN && p.ticks >= TOO_SHORT) {
        p.state |= JUMPED;
        p.now = read_wait(p.first, &p.wait);
        return;
    }
    stop_part(&p);
    if (p.state & HELD) p.state |= JUMPED;
}
static void obey(part &p, u8 command) {
    const u8 *with = &p.now[1];
    song &s = song_of(&p);
    switch (command) {
    case PATCH: set_patch(&p); break;
    case PITCH: set_pitch(&p, word_at(with)); break;
    case LOUD: set_loudness(&p, with[0]); break;
    case SIDE: set_side(&p, with[0]); break;
    case PEDAL: set_pedal(&p); break;
    case ECHO: set_part_echo(&p); break;
    case NOTE: begin_note(&p); break;
    case NOTE_ENDS: end_note(&p); break;
    case 8: case 10: case 11: case 16: case CALL_BACK: case NOTHING_AT_ALL: break;           // nobody ever asked to be called
    case JUMP_IF_OPEN: {
        u8 &gate = s.gates[with[0]];
        if (!gate) break;
        if (gate == 255) gate = with[1];
        if (has_label(p, word_at(with + 2))) jump(p, word_at(with + 2));
        break;
    }
    case JUMP_TIMES: {
        u8 &count = s.counts[with[0]];
        if (!count) break;
        if (count == 255) count = with[1]; else count--;
        if (has_label(p, word_at(with + 2))) jump(p, word_at(with + 2));
        break;
    }
    case OPEN_GATE: open_all(s.gates, gates_there, with[0]); break;
    case RESET_COUNT: open_all(s.counts, counts_there, with[0]); break;
    case SET_COUNT: s.counts[with[0]] = with[1]; break;
    case SONG_TEMPO: { s16 tempo = word_at(with); each_part(s, [=](part &each) { each.tempo = tempo; find_step(each); }); break; }
    case SONG_CALLS: { s16 label = word_at(with); if (has_label(p, label)) each_part(s, [=](part &each) { call(each, label); }); break; }
    case SONG_JUMPS: { s16 label = word_at(with); if (has_label(p, label)) each_part(s, [=](part &each) { jump(each, label); }); break; }
    case SONG_RETURNS: each_part(s, [](part &each) { go_back(each); }); break;
    case TEMPO: p.tempo = word_at(with); find_step(p); break;
    case CALL: if (has_label(p, word_at(with))) call(p, word_at(with)); break;
    case JUMP: if (has_label(p, word_at(with))) jump(p, word_at(with)); break;
    case RETURN: go_back(p); p.now = read_wait(p.now, &p.wait); p.wait = 0; break;
    case END: end_part(p); break;
    default: end_song(p); break;                                // SONG_ENDS, and what is none
    }
}
static void play_part(part &p) {
    u32 on = p.rest + p.step;
    p.ticks += on >> 16;
    p.waited += on >> 16;
    p.rest = on & 0xffff;
    if (p.state & ENDS && (u32)p.ticks >= (u32)p.end) { stop_part(&p); return; }
    while ((u32)p.waited >= (u32)p.wait && (p.state & (PLAYS | RESTS)) == PLAYS) {
        p.waited -= p.wait;
        u8 command = *p.now;
        obey(p, command);
        if (command < PATCH || command > NOTHING_AT_ALL) continue;
        if (command >= CALL_BACK && (p.state & (PLAYS | JUMPED)) != PLAYS) { p.state &= ~JUMPED; continue; }
        p.now += lengths[command];
        p.now = read_wait(p.now, &p.wait);
    }
}
TRY_WHEN(play_songs, has_player())
PORT(800a5894) void play_songs(void) {
    s32 left = tune_player->parts;
    for (s32 n = 0; n < parts_there && left; n++) {
        part &p = tune_player->all_parts[n];
        if (!(p.state & PLAYS)) continue;
        if (!(p.state & RESTS)) play_part(p);
        left--;
    }
    tend_voices();
}

// ---- how loud all of it is --------------------------------------------------------------------------------------------------------------
struct swell { s32 now, left, at, to, by; };                    // at, to and by in 65536ths
GLOBAL(swell, master, 0x800d755c);
GLOBAL(swell, disc_loudness, 0x800d7570);
GLOBAL(s32, may_slide, 0x800d7554);
struct common { u32 what; s16 left, right, f08[4], disc_left, disc_right; s32 disc_echo, disc_on, f1c[3]; };       // of the sound library
static_assert(sizeof(common) == 40, "common");
PORT(800a93a0) void send_master(s16 loud) {
    on_stack<common> how;
    how->what = 3;
    how->left = how->right = loud;
    guest<>(0x800a9924, how.there);
    may_slide = 1;
}
PORT(800a93e4) void send_disc_loudness(s16 loud) {
    on_stack<common> how;
    how->what = 0xc0;
    how->disc_left = how->disc_right = loud;
    guest<>(0x800a9924, how.there);
    may_slide = 1;
}
static void set_at_once(swell &s, s32 loud) { s.now = loud; s.at = loud << 16; s.left = 0; }
PORT(800a9728) void set_master(s32 loud) { set_at_once(master, loud); send_master(loud); }
PORT(800a95a4) void set_disc_loudness(s32 loud) { set_at_once(disc_loudness, loud); send_disc_loudness(loud); }
PORT(800a9778) s32 master_loudness(void) { return master.now; }
PORT(800a95f4) s32 disc_loudness_now(void) { return disc_loudness.now; }
static bool goes_on(swell &s) {
    if (s.left <= 0) return false;
    s.at += s.by;
    if (!--s.left) s.at = s.to;
    s.now = s.at >> 16;
    return true;
}
PORT(800a94b0) void slide_on(void) {
    if (!may_slide) return;
    if (goes_on(disc_loudness)) send_disc_loudness(disc_loudness.now);
    if (goes_on(master)) send_master(master.now);
}
TRY_WHEN(player_call, has_player())
PORT(800a3ef8) s32 player_call(void) {                          // 120 times a second
    calls++;
    part_of_millisecond += a_call;
    milliseconds += part_of_millisecond >> 16;
    part_of_millisecond &= 0xffff;
    slide_on();
    if (goes) play_songs();
    return 0;
}

// ---- the sound unit ------------------------------------------------------------------------------------------------------------------------
struct echo_wanted { u32 what; s32 mode; s16 left, right; s32 delay, feedback; };
GLOBAL(echo_wanted, driver_echo, 0x800e7d88);
NOT_TRIED(800a9164, the original goes there and back in 32768 steps. port.py compare goes through it)
PORT(800a9164) void set_driver_echo(s32 mode, s16 left, s16 right, s32 delay, s32 feedback) {               // while nothing is heard
    enum { ALL = 0x1f };
    s32 loud = master_loudness();
    set_master(0);
    driver_echo = {ALL, mode, left, right, delay, feedback};
    guest<>(0x800930d4, &driver_echo);
    guest<>(0x80093a9c, &driver_echo);
    guest<>(0x800921cc, mode != 0);
    if (loud >= 0) set_master(loud);
}
PORT(800a928c) void set_depth_of_echo(s16 left, s16 right) {
    driver_echo.left = left;
    driver_echo.right = right;
    guest<>(0x80093a9c, &driver_echo);
    may_slide = 1;
}
NOT_TRIED(800a92d4, it starts the sound unit)
PORT(800a92d4) void begin_sound_unit(void) {
    enum { MASTER = 0x3fff, DISC = 0x3cff, BLOCKS_AT = 0x80130308, ALL = 0x3c3 };
    GLOBAL(s32, unit_begun, 0x800d7550);
    if (unit_begun) return;
    may_slide = 0;
    set_master(0);
    set_disc_loudness(0);
    guest<>(0x80092e30, 0);
    unit_begun = 1;
    guest<>(0x800a989c, 1, BLOCKS_AT);
    guest<>(0x800a98f0, 0);
    set_driver_echo(0, 0, 0, 0, 0);
    {
        on_stack<common> how;
        how->what = ALL;
        how->left = how->right = MASTER;
        how->disc_left = how->disc_right = DISC;
        how->disc_echo = 0;
        how->disc_on = 1;
        guest<>(0x800a9924, how.there);
    }
    set_master(MASTER);
    set_disc_loudness(DISC);
}

// ---- what the game asks for --------------------------------------------------------------------------------------------------------------------
TRY_WHEN(has_tune, tune_player.at != 0)
LIMITS(800aa7e4, 0: -3..700)
PORT(800aa7e4) s32 has_tune(s32 number) { return number >= 0 && number < S32(0x800e7dc8) && tune_player->list->tunes[number].parts; }
PORT(800aa7d4) s32 is_player_ready(void) { return player_is_ready != 0; }
PORT(800aa7c4) s32 is_player_begun(void) { return was_begun != 0; }
PORT(800aa724) player *the_player(void) { return tune_player; }

static void begin_part(part &p, const tune_part &from, const request *how) {
    enum { LOUD_ = 1, SIDE_ = 2, PATCH_ = 4, PITCH_ = 8, MODE_ = 0x10, TEMPO_ = 0x20, LASTS_ = 0x40, AGAIN_ = 0x80, ECHO_ = 0x100 };
    const part_head &h = *from.head;
    s32 what = how ? how->which : 0;
    p.driver = 1;
    p.voices = 0;
    p.kind = h.kind;
    p.rest = p.waited = p.ticks = 0;
    p.back_top = p.back;
    p.beat = h.beat;
    p.label_count = p.f1a = h.label_count;
    p.bytes = p.bytes_too = h.bytes;
    p.modes = h.modes;
    p.loud = what & LOUD_ ? how->loud : h.loud;
    p.side = what & SIDE_ ? how->side : h.side;
    p.patch = what & PATCH_ ? how->patch : h.patch;
    p.pitch = what & PITCH_ ? how->pitch : h.pitch;
    p.tempo = what & TEMPO_ ? how->tempo : h.tempo;
    p.echo = what & ECHO_ ? how->echo : h.echo;
    find_step(p);
    p.state = PLAYS | PEDAL_UP | (p.state & (HELD | RESTS));
    if (what & MODE_ && h.modes >> how->mode & 1) p.state |= SILENT;
    if (what & LASTS_) { p.end = how->lasts; p.state |= ENDS; }
    if (what & AGAIN_) p.state |= AGAIN;
    p.first = from.notes;
    p.now = read_wait(from.notes, &p.wait);
    p.labels = from.labels;
}
TRY_WHEN(start_song, as_always())
TRY_WITH(start_song, 0, guest_of(&tune_player->list->tunes[any(S32(0x800e7dc8))]))
TRY_WITH(start_song, 4, any(2) ? guest_of(&last_request) : 0)
PORT(800ab5d8) s32 start_song(const tune *t, s32 number, s32 channel, s32 held, const request *how) {                 // 0: there is no room
    if (!has_tune(number)) return 0;
    player &all = *tune_player;
    u8 n = 0;
    while (n < (u8)songs_there && all.all_songs[n].state & 1) n++;
    if (n == (u8)songs_there) return 0;
    song &s = all.all_songs[n];
    u8 begun = 0;
    s16 left = t->part_count;
    for (u8 i = 0; i < (u8)parts_there; i++) {
        part &p = all.all_parts[i];
        if (p.state & PLAYS) continue;
        p.song = n;
        begin_part(p, t->parts[begun], how);
        if (held) p.state |= HELD | RESTS; else { p.state &= ~(HELD | RESTS); s.running++; }
        s.parts[begun++] = i;
        s.part_count++;
        all.parts++;
        if (!--left) break;
    }
    if (!begun) return 0;
    s.number = number;
    s.channel = channel;
    s.state = held ? s.state | 3 : (s.state & ~2) | 1;
    s.plays = held ? 0 : 1;
    s.f06 = 128;
    s.f07 = 64;
    all.songs++;
    return n + 1;
}
static const tune *tune_number(s32 n) { return &tune_player->list->tunes[n]; }
TRY_WHEN(play_on_channel, as_always())
LIMITS(800a34c4, 0: 0..700)
PORT(800a34c4) void play_on_channel(s32 number, s32 channel) { start_song(tune_number(number), number, channel, 0, nullptr); }
TRY_WHEN(play_tune, as_always())
TRY_WITH(play_tune, 2, guest_of(&last_request))
LIMITS(800a350c, 0: 0..700)
PORT(800a350c) void play_tune(s32 number, s32 channel, const request *how) { start_song(tune_number(number), number, channel, 0, how); }
TRY_WHEN(play_number, as_always())
LIMITS(800ab8d8, 0: 0..700)
PORT(800ab8d8) void play_number(s32 number) { play_on_channel(number, 0); }

static void change_part(part &p, const request &how) {
    if (how.which & 1) set_loudness(&p, how.loud);
    if (how.which & 2) set_side(&p, how.side);
    if (how.which & 4) p.patch = how.patch;
    if (how.which & 8) set_pitch(&p, how.pitch);
    if (how.which & 0x10) { if (p.modes >> how.mode & 1) p.state |= SILENT; else p.state &= ~SILENT; }
    if (how.which & 0x20) { p.tempo = how.tempo; find_step(p); }
    if (how.which & 0x40) { p.end = p.ticks + how.lasts; p.state |= ENDS; }
    if (how.which & 0x80) p.state |= AGAIN;
}
TRY_WHEN(change_tune, has_player())
TRY_WITH(change_tune, 0, tune_player->all_songs[any(8)].channel)
TRY_WITH(change_tune, 1, guest_of(&last_request))
PORT(800a37a0) void change_tune(s32 channel, const request *how) {
    if (!player_is_ready) return;
    parts_of([=](const song &s) { return s.channel == channel; }, [=](part &p) { if (how) change_part(p, *how); });
}
static s32 state_of(bool (*is_meant)(const song &, s32), s32 which) {           // 1: it is not there, 2: it rests, 3: it plays
    s32 answer = 1;
    each_song([&](const song &s) { if (is_meant(s, which) && s.plays < 2) answer = 2 + s.plays; });
    return answer;
}
TRY_WHEN(channel_state, has_player())
TRY_WITH(channel_state, 0, tune_player->all_songs[any(8)].channel)
PORT(800a3924) s32 channel_state(s32 channel) {
    return player_is_ready ? state_of([](const song &s, s32 which) { return s.channel == which; }, channel) : 1;
}
TRY_WHEN(tune_state, has_player())
TRY_WITH(tune_state, 0, tune_player->all_songs[any(8)].number)
PORT(800ab940) s32 tune_state(s32 number) {
    return has_tune(number) ? state_of([](const song &s, s32 which) { return s.number == which; }, number) : 0;
}
TRY_WHEN(stop_channel, has_player())
TRY_WITH(stop_channel, 0, tune_player->all_songs[any(8)].channel)
PORT(800a3c08) void stop_channel(s32 channel) {
    if (player_is_ready) parts_of([=](const song &s) { return s.channel == channel; }, [](part &p) { stop_part(&p); });
}
TRY_WHEN(stop_tune, has_player())
TRY_WITH(stop_tune, 0, tune_player->all_songs[any(8)].number)
PORT(800abc1c) void stop_tune(s32 number) {
    if (has_tune(number)) parts_of([=](const song &s) { return s.number == number; }, [](part &p) { stop_part(&p); });
}
TRY_WHEN(stop_all_tunes, has_player())
PORT(800abe34) void stop_all_tunes(void) { if (player_is_ready) parts_of([](const song &) { return true; }, [](part &p) { stop_part(&p); }); }

TRY_WHEN(let_all_rest, has_player())
LIMITS(800a3194, 0: 0..1, 1: 0..3)
PORT(800a3194) void let_all_rest(s32 at_once, s32 keep) {       // keep: 1 the notes of music, 2 those of sounds
    if (!player_is_ready) return;
    if (at_once == 1) keep_notes(keep);
    each_song([=](song &s) { each_part(s, [&](part &p) { if (at_once == 1) silence_part(&p); let_rest(&p, &s); }); });
    if (at_once == 1) keep_no_notes();
}
TRY_WHEN(let_all_go_on, has_player())
LIMITS(800a3354, 0: 0..1)
PORT(800a3354) void let_all_go_on(s32 with_notes) {
    if (!player_is_ready) return;
    each_song([=](song &s) { each_part(s, [&](part &p) { let_go_on(&p, &s); if (with_notes) play_kept_notes(s.number, p.number, &p); }); });
}
static void louder_or_not(u8 &which, u8 loud, u8 kind) {
    if (!player_is_ready) return;
    which = loud;
    parts_of([](const song &) { return true; }, [=](part &p) {
        if (p.kind != kind) return;
        u8 own = p.loud;
        p.loud = 0;
        set_loudness(&p, own);
    });
}
TRY_WHEN(set_loudness_of_sounds, has_player())
PORT(800a2a44) void set_loudness_of_sounds(u8 loud) { louder_or_not(U8(0x800d7538), loud, 0); }
TRY_WHEN(set_loudness_of_music, has_player())
PORT(800a2c10) void set_loudness_of_music(u8 loud) { louder_or_not(U8(0x800d7539), loud, 1); }

// ---- tunes as they come from the disc ----------------------------------------------------------------------------------------------------------
enum { MAGIC = 0x58535053, VERSION = 2, HEAD = 32, PATCH_HEAD = 24 };            // SPSX
GLOBAL(s32, player_file, 0x800d7584);
GLOBAL(tune_list, player_list, 0x800e7de0);
GLOBAL(patch_list, player_patches, 0x800e7e04);
static u32 round_up(u32 at, u32 to) { return (at + to - 1) & ~(to - 1); }
static u32 lay_out(player &p, u32 at, bool now) {               // where everything goes behind the patches. The answer: what is behind that
    p.all_songs.at = at;
    p.all_parts.at = at += songs_there * sizeof(song);
    p.all_voices.at = at += parts_there * sizeof(part);
    at += p.voice_count * sizeof(voice);
    if (now) for (s32 n = 0; n < p.voice_count; n++) { p.all_voices[n].driver = 1; p.all_voices[n].number = n; }
    p.parts_a_song = parts_a_song;
    p.callback_list = at;
    at += callbacks_there * 8;
    for (s32 n = 0; n < songs_there; n++) {
        u32 gates = at, counts = round_up(gates + gates_there, 4), parts = round_up(counts + counts_there, 4);
        at = round_up(parts + p.parts_a_song, 4);
        if (!now) continue;
        song &s = p.all_songs[n];
        s.gates.at = gates;
        s.counts.at = counts;
        s.parts.at = parts;
        memset(at_address<u8>(parts), NO_PART, p.parts_a_song);
    }
    p.depth = depth_there;
    for (s32 n = 0; n < parts_there; n++) {
        u32 back = at;
        at += p.depth * 4;
        if (!now) continue;
        part &each = p.all_parts[n];
        each.number = n;
        each.back.at = back;
        each.back_end.at = at;
    }
    return round_up(at, 4);
}
static s32 begin_reading(s32 file) {                            // the heads. 1 if they are what they should be, 0 if they cannot be read
    player_file = open_stream(file);
    if (!player_file) return -1;
    tune_player.at = 0x800e7e20;
    player &p = *tune_player;
    p.clock.at = 0x800d73e8;
    p.list = &player_list;
    p.patches = &player_patches;
    p.voice_count = voices_there;
    if (read_stream((u8 *)&player_list, 1, HEAD, player_file) != HEAD) return 0;
    if (player_list.magic != MAGIC || player_list.version != VERSION) return 0;
    return read_stream((u8 *)&player_patches, 1, PATCH_HEAD, player_file) == PATCH_HEAD;
}
NOT_TRIED(800aaa9c, it reads the disc)
PORT(800aaa9c) s32 memory_for_player(s32 file) {
    if (!file) return 0;
    s32 read = begin_reading(file);
    if (read <= 0) return read ? player_is_ready : 0;
    close_stream(player_file);
    player_patches.at = 8;
    return lay_out(*tune_player, player_list.bytes + 8, false);
}
NOT_TRIED(800aad44, it reads the disc)
PORT(800aad44) s32 start_player(s32 file, u32 memory, s32 bytes) {
    if (player_is_ready) stop_player();
    S32(0x800d7594) = memory == 0;
    U32(0x800d7598) = memory;
    if (!memory) return player_is_ready;
    S32(0x800d75a0) = bytes;
    memset(at_address<u8>(memory), 0, bytes);
    if (!was_begun || !file || begin_reading(file) <= 0) return 0;
    player_patches.at = round_up(memory, 8);
    s32 size = player_list.bytes;
    if (player_list.packed) { close_stream(player_file); return 0; }            // the unpacking was left out of the game
    if (read_stream(at_address<u8>(player_patches.at), 1, size, player_file) != size) return 0;
    close_stream(player_file);
    u32 end = lay_out(*tune_player, player_patches.at + size, true);
    U32(0x800d74a0) = tune_player.at;
    U32(0x800d7498) = tune_player->all_parts.at;
    U32(0x800d749c) = tune_player->all_songs.at;
    U8(0x800d7494) = parts_there;
    begin_voices();
    U32(0x800d759c) = end;
    player_is_ready = 1;
    player_goes();
    return 1;
}
PORT(800aa9c8) void forget_players_memory(void) { if (S32(0x800d7594)) { S32(0x800d7598) = 0; S32(0x800d7594) = 0; } }
NOT_TRIED(800aaa18, it stops the sound unit)
PORT(800aaa18) void stop_player(void) {
    if (!player_is_ready) return;
    stop_all_tunes();
    player_waits();
    end_voices();
    forget_players_memory();
    player_is_ready = 0;
}

// The list of all tunes is in another file: how many parts each has, and how many bytes. The parts come with the banks.
GLOBAL(ptr<player>, list_for, 0x800e7dc0);
GLOBAL(s32, list_file, 0x800e7dc4);
GLOBAL(s32, tune_count, 0x800e7dc8);
GLOBAL(s32, list_users, 0x800e7dcc);
GLOBAL(s32, list_stream, 0x800e7dd8);
GLOBAL(s32, behind_list, 0x800e7ddc);
GLOBAL(s32, list_is_there, 0x80128a24);
struct list_file_head { u8 f00[14]; u16 count; u8 packed, f11[3]; s32 packed_bytes, bytes; u8 f1c[4]; };
GLOBAL(list_file_head, list_head, 0x800e7da0);
static_assert(sizeof(list_file_head) == 32, "list");
static bool open_list(void) {
    if (!list_users && !(list_stream = open_stream(list_file))) return false;
    list_users++;
    return true;
}
static void close_list(void) {
    if (list_users == 1) close_stream(list_stream);
    if (list_users > 0) list_users--;
}
static bool read_list_head(void) {
    return open_list() && !move_stream(list_stream, 0, 0) && read_stream((u8 *)&list_head, 1, HEAD, list_stream) == HEAD;
}
NOT_TRIED(800aa018, it reads the disc)
PORT(800aa018) s32 bytes_of_list(player *p, s32 file) {
    list_file = file;
    list_for = p;
    if (!p || !read_list_head()) return 0;
    s32 bytes = list_head.bytes;
    close_list();
    return bytes;
}
NOT_TRIED(800aa0c8, it reads the disc)
PORT(800aa0c8) s32 read_tune_list(player *p, s32 file, s32 keep_open, u32 to, s32) {
    list_is_there = 0;
    list_file = file;
    list_for = p;
    if (!p || !read_list_head()) return 0;
    p->list->tunes.at = to;
    tune_count = list_head.count;
    if (list_head.packed || read_stream(at_address<u8>(to), 1, list_head.bytes, list_stream) != list_head.bytes) return 0;
    behind_list = list_head.bytes + HEAD;
    if (keep_open != 1) close_list();
    list_is_there = 1;
    return list_head.bytes;
}
static bool in_list(s32 n) { return list_is_there && n >= 0 && n < tune_count; }
LIMITS(800aa3e0, 0: -3..700)
PORT(800aa3e0) s32 forget_tune(s32 n) {
    if (!in_list(n)) return 0;
    tune &t = list_for->list->tunes[n];
    if (!t.parts) return 0;
    t.parts = nullptr;
    return 1;
}
LIMITS(800aa4e4, 0: -3..700)
PORT(800aa4e4) s32 bytes_for_parts(s32 n) {
    if (!in_list(n) || list_for->list->tunes[n].part_count > (u32)parts_a_song) return 0;
    return round_up(list_for->list->tunes[n].part_count * sizeof(tune_part), 8);
}
NOT_TRIED(800aa580, it needs a tune in memory. port.py compare goes through it)
PORT(800aa580) s32 tune_is_at(s32 n, u32 parts, u32 from) {     // finds its parts there. The answer: how long it is
    if (!in_list(n)) return 0;
    tune &t = list_for->list->tunes[n];
    if ((u32)parts_a_song < t.part_count) return 0;
    t.parts.at = parts;
    for (s32 i = 0; i < t.part_count; i++) {
        tune_part &p = t.parts[i];
        p.head.at = from;
        p.labels.at = from += sizeof(part_head);
        p.notes.at = from += p.head->label_count * 4;
        from += p.head->bytes;
    }
    return t.bytes;
}

// ---- beginning and end ----------------------------------------------------------------------------------------------------------------------------
NOT_TRIED(800a3f8c, it starts the sound unit)
PORT(800a3f8c) void begin_player(const driver_setup *how) {
    memcpy(table<u32>(0x800e7770), &how->open, 6 * 4);
    memcpy(table<u8>(0x800e79e4), at_address<u8>(how->curve), 128);
    memcpy(table<u8>(0x800e7a64), at_address<u8>(how->sides), 256);
    S32(0x800d7540) = S32(0x800d7544) = 1;
    S32(0x800d73d8) = how->own_clock;
    S32(0x800d73dc) = how->ends_quiet_voices;
    set_player_rate(how->a_second);
    if (was_begun) return;
    player_waits();
    begin_sound_unit();
    was_begun = 1;
}
