// The voices of the sound unit, and what the parts of the tunes do with them. A note asks for one; if all are in use the
// least important one has to give way.
#include "player.h"

GLOBAL(ptr<player>, player_of_voices, 0x800e7978);              // and what it keeps, once more
GLOBAL(ptr<song>, its_songs, 0x800e797c);
GLOBAL(ptr<part>, its_parts, 0x800e7980);
GLOBAL(ptr<voice>, its_voices, 0x800e7984);
GLOBAL(s32, its_voice_count, 0x800e7988);
GLOBAL(ptr<patch_list>, its_patches, 0x800e798c);
GLOBAL(ptr<u32>, its_clock, 0x800e7990);
GLOBAL(ptr<patch>, patches, 0x800e7994);
GLOBAL(ptr<tone>, tones, 0x800e7998);
GLOBAL(ptr<wave>, waves, 0x800e799c);
TABLE(u8, curve, 0x800e79e4, 128);                              // for loudness
TABLE(s16, sides, 0x800e7a64, 128);
TABLE(u8, has_echo, 0x800e7b64, 24);
GLOBAL(u8, sound_loudness, 0x800d7538);
GLOBAL(u8, music_loudness, 0x800d7539);
GLOBAL(u8, fading_rate, 0x800d753b);
GLOBAL(s32, fading_ms, 0x800d753c);
GLOBAL(u32, to_release, 0x800d754c);                            // a bit for each voice

struct voice_attributes {       // of the sound library
    u32 voices, what;
    s16 left, right, f0c[4];
    u16 pitch, note, home;
    s16 f1a;
    u32 place, f20;
    s32 f24, f28, release_mode;
    u16 f30[3], release_rate, f38, adsr, adsr2;
};
static_assert(sizeof(voice_attributes) == 64 && offsetof(voice_attributes, note) == 0x16 && offsetof(voice_attributes, place) == 0x1c &&
              offsetof(voice_attributes, release_rate) == 0x36 && offsetof(voice_attributes, adsr) == 0x3a, "voices");
GLOBAL(voice_attributes, wanted, 0x800e79a4);
enum { LOUDNESS = 3, NOTE = 0x20, HOME = 0x40, PLACE = 0x80, RELEASE_MODE = 0x400, RELEASE_RATE = 0x4000, ADSR = 0x20000, ADSR2 = 0x40000 };
NOT_NEEDED(800a663c 800a6764 800a67d8 800a69dc 800a69e4 800a69ec 800a6a98 800a6c04 800a6c2c 800a6c34 800a6e9c 800a6ea4 800a6eac 800a7404 800a78e0 800a7a30 800a7a60 800a7f64 800a80d8, the commands of a part with voices: see obey in player.cpp)
NOT_NEEDED(800a5c40 800a5c6c 800a5c7c 800a5d80 800a5f00 800a6784 800a67a4 800a7a68 800a7b04 800a7bcc 800a7c88 800a7d34, parts of these)
static bool as_always(void) { return S32(0x800d7540) && S32(0x800d7544) && U8(0x800d753a) == 1 && its_voices && its_parts; }

template <typename F> static void voices_of(const part &p, F what) {             // of a part, until it has done all of them
    s32 left = p.voices;
    for (s32 n = 0; n < its_voice_count && left; n++) {
        voice &v = its_voices[n];
        if (v.state & IN_USE && v.part == p.number && what(v)) left--;
    }
}
static u32 bit_of(const voice &v) { return 1u << v.number; }

// ---- what a voice sounds like -------------------------------------------------------------------------------------------------
static void find_loudness(const part &p, const voice &v) {
    s32 side = p.side + v.sounds->side - 64;
    side = side < 0 ? 0 : side > 127 ? 127 : side;
    s32 loud = curve[v.velocity] * curve[v.sounds->loud] * curve[p.loud] * curve[p.kind ? music_loudness : sound_loudness] >> 21;
    wanted.left = loud ? sides[127 - side] * (loud + 1) >> 7 : 0;
    wanted.right = loud ? sides[side] * (loud + 1) >> 7 : 0;
}
static u16 find_note(const part &p, const voice &v) {           // in 256ths, though only every other one counts
    enum { NOTE_ = 8192, HALF = 32 };
    if (!p.pitch) return v.note << 8;
    s32 by = (p.pitch > 0 ? p.pitch * v.sounds->up : -p.pitch * v.sounds->down) + HALF, notes = by >> 13, part_of = (by & (NOTE_ - 1)) >> 6;
    if (p.pitch > 0) return (v.note + notes) << 8 | part_of;
    if (part_of) { notes++; part_of = 128 - part_of; }
    return (v.note - notes) << 8 | part_of;
}
static void send_to(const voice &v, u32 what) { wanted.voices = bit_of(v); wanted.what = what; guest<>(0x800a8258, &wanted); }
TRY_WHEN(set_loudness, as_always())
TRY_WITH(set_loudness, 0, guest_of(&its_parts[any(8)]))
static void loudness_changed(const part &p) { voices_of(p, [&](const voice &v) { find_loudness(p, v); send_to(v, LOUDNESS); return true; }); }
void set_loudness(part *p, u8 loud) { if (p->loud != loud) { p->loud = loud; loudness_changed(*p); } }
void set_side(part *p, u8 side) { if (p->side != side) { p->side = side; loudness_changed(*p); } }
void set_pitch(part *p, s16 pitch) {
    if (p->pitch == pitch) return;
    p->pitch = pitch;
    voices_of(*p, [&](const voice &v) { wanted.note = find_note(*p, v); send_to(v, NOTE); return true; });
}
void set_patch(part *p) { p->patch = p->now[1] | p->now[2] << 8; }
void set_part_echo(part *p) { p->echo = p->now[1]; }

// ---- from the first to the last moment --------------------------------------------------------------------------------------------
static void begin_voice(voice &v, part &p, tone &sounds, wave &with, u8 note, u8 velocity) {
    v.state = (v.state | IN_USE) & ~FADES;
    v.part = p.number;
    v.note = note;
    v.velocity = velocity;
    v.goes_on = 0;
    v.priority = sounds.priority;
    v.sounds = &sounds;
    v.with = &with;
    v.until = *its_clock;
    p.voices++;
    player_of_voices->voices++;
    wanted.what = LOUDNESS | NOTE | HOME | PLACE | ADSR | ADSR2;
    wanted.voices = bit_of(v);
    if (!p.echo != !has_echo[v.number]) {
        guest<>(0x800a8280, p.echo != 0, bit_of(v));
        has_echo[v.number] = p.echo ? 127 : 0;
    }
    find_loudness(p, v);
    wanted.note = find_note(p, v);
    wanted.home = sounds.note << 8 | sounds.fine;
    wanted.place = with.place;
    wanted.adsr = sounds.adsr;
    wanted.adsr2 = sounds.release;
    guest<>(0x800a86a8, &wanted);
}
static void free_voice(voice &v) {
    part &p = its_parts[v.part];
    player_of_voices->voices--;
    if (!--p.voices && (p.state & (RESTS | SILENT)) == RESTS) give_part_back(&p);
    v.state &= ~(IN_USE | FADES);
}
static void fade(voice &v, u32 for_ms) {
    to_release |= bit_of(v);
    v.state |= FADES;
    v.until = *its_clock + for_ms;
}
static void fade_quickly(voice &v) {
    enum { FALLS_FASTER = 7, LONGEST = 0x10000000 };
    wanted.release_mode = FALLS_FASTER;
    wanted.release_rate = fading_rate;
    send_to(v, RELEASE_MODE | RELEASE_RATE);
    fade(v, LONGEST >> (31 - fading_rate));
}
static void fade_as_its_tone(voice &v) {
    s32 rate = ~v.sounds->release & 31;
    fade(v, (v.sounds->release & 32 ? 0x10000000 : 0x5dc0000) >> rate);
}
static void sound_note(part &p, tone &sounds, wave &with, u8 note, u8 velocity) {
    voice *worst = nullptr;                                     // the least important, and of those the one that ends first
    for (s32 n = 0; n < its_voice_count; n++) {
        voice &v = its_voices[n];
        if (!(v.state & IN_USE)) { begin_voice(v, p, sounds, with, note, velocity); return; }
        if (sounds.priority < v.priority) continue;
        bool worse;
        if (!worst || v.priority < worst->priority) worse = true;
        else if ((v.state ^ worst->state) & FADES) worse = v.state & FADES;
        else worse = v.until < worst->until;
        if (worse) worst = &v;
    }
    if (!worst) return;
    free_voice(*worst);
    begin_voice(*worst, p, sounds, with, note, velocity);
}
void begin_note(part *p) {
    u8 note = p->now[1], velocity = p->now[2];
    const patch &all = patches[(s16)p->patch];
    for (s32 n = 0; n < all.count; n++) {
        tone &t = tones[all.first + n];
        wave &w = waves[t.wave];
        if (w.place && note >= t.lowest && note <= t.highest) sound_note(*p, t, w, note, velocity);
    }
}
void end_note(part *p) {
    for (s32 n = 0; n < its_voice_count; n++) {
        voice &v = its_voices[n];
        if ((v.state & (IN_USE | FADES)) != IN_USE || v.note != p->now[1] || v.part != p->number) continue;
        if (p->state & PEDAL_UP) fade_as_its_tone(v); else v.goes_on = 1;
    }
}
void set_pedal(part *p) {
    if (p->now[1]) { p->state &= ~PEDAL_UP; return; }
    p->state |= PEDAL_UP;
    voices_of(*p, [](voice &v) {
        if (v.state & FADES || !v.goes_on) return false;
        v.goes_on = 0;
        fade_as_its_tone(v);
        return true;
    });
}

// ---- notes to be heard again --------------------------------------------------------------------------------------------------------
struct kept_note { s16 song, part; u8 note, velocity, f06, f07; ptr<tone> sounds; ptr<wave> with; };
struct kept_notes { s32 count, what; kept_note all[32]; };
GLOBAL(kept_notes, kept, 0x800e7b7c);
GLOBAL(ptr<kept_notes>, keeps, 0x800d7548);
void keep_notes(s32 what) { keeps = &kept; kept.count = 0; kept.what = what; }
void keep_no_notes(void) { keeps = nullptr; }
static void keep(const part &p, const voice &v) {
    if (!(keeps->what & 1) || keeps->count >= 32) return;
    kept_note &k = keeps->all[keeps->count++];
    k.song = its_songs[p.song].number;
    k.part = v.part;
    k.note = v.note;
    k.velocity = v.velocity;
    k.sounds = v.sounds;
    k.with = v.with;
}
void play_kept_notes(s16 song_number, u8 number, part *p) {
    for (s32 n = 0; n < kept.count; n++) {
        kept_note &k = kept.all[n];
        if (k.part != number || k.song != song_number || !k.sounds) continue;
        sound_note(*p, *k.sounds, *k.with, k.note, k.velocity);
        k.sounds = nullptr;
    }
}

// ---- parts that end -------------------------------------------------------------------------------------------------------------------
void silence_part(part *p) {
    voices_of(*p, [&](voice &v) {
        if (keeps && !(v.state & FADES) && p->kind == 1) keep(*p, v);
        fade_quickly(v);
        return true;
    });
}
void stop_part(part *p) {
    song &s = its_songs[p->song];
    silence_part(p);
    if (!p->voices) { give_part_back(p); return; }
    p->state |= RESTS;                                          // it is given back when they are silent
    if (!--s.running) s.plays = 0;
}
PORT(800a5ef0) s32 fading_time(void) { return fading_ms; }
PORT(800a5e98) void set_fading_time(s32 ms) {
    fading_ms = ms;
    fading_rate = 31;
    for (s32 longest = 0x10000000; ms < longest && fading_rate; longest >>= 1) fading_rate--;
}
void tend_voices(void) {
    TABLE(u8, is_heard, 0x800e78a0, 24);
    s32 left = player_of_voices->voices;
    for (s32 n = 0; n < its_voice_count && left; n++) {
        voice &v = its_voices[n];
        if ((v.state & (IN_USE | FADES)) == (IN_USE | FADES) && v.until < *its_clock) { free_voice(v); left--; }
    }
    if (S32(0x800d73dc)) {                                      // those that are silent already
        guest<>(0x800a90dc, &is_heard);
        for (s32 n = 0; n < 24; n++) if (its_voices[n].state & IN_USE && !is_heard[n]) free_voice(its_voices[n]);
    }
    if (to_release) { guest<>(0x800a84ac, 0, to_release); to_release = 0; }
}

// ---- beginning and end ----------------------------------------------------------------------------------------------------------------------
void begin_voices(void) {
    player &p = *tune_player;
    auto behind = [](u32 at, u32 bytes) { return (at + bytes + 7) & ~7u; };
    player_of_voices = &p;
    its_clock = p.clock;
    its_songs = p.all_songs;
    its_parts = p.all_parts;
    its_voices = p.all_voices;
    its_voice_count = S32(0x800d73b8);
    its_patches = p.patches;
    patches.at = p.patches->at;
    tones.at = behind(patches.at, p.patches->patches * sizeof(patch));
    waves.at = behind(tones.at, p.patches->tones * sizeof(tone));
    U32(0x800e79a0) = behind(waves.at, p.patches->waves * sizeof(wave));
    begin_sound_unit();
    memset(&has_echo, 0, 24);
}
void end_voices(void) { guest<>(0x800a81dc); }

// ---- waves, for the banks -----------------------------------------------------------------------------------------------------------------------
LIMITS(800a65d4, 0: 0..500)
PORT(800a65d4) s32 bytes_of_wave(s32 n) { return waves[n].bytes; }
LIMITS(800a65f8, 0: 0..500)
PORT(800a65f8) void put_wave(s32 n, s32 place) { waves[n].place = place; }
LIMITS(800a6618, 0: 0..500)
PORT(800a6618) s32 place_of_wave(s32 n) { return waves[n].place; }
