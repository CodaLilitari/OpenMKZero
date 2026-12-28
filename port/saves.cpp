// The memory card: fourteen saved games in one file.
#include "menus.h"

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
GLOBAL(card_file, card, 0x800d8cb0);
GLOBAL(s16, credits_at_first, 0x800d784c);
TABLE(s16, pad_map, 0x80108be8, 16);
enum { READY, NO_CARD, NOT_FORMATTED, FULL_CARD };

static const struct { u8 level; u32 name, word; } level_names[] = {      // and the password that leads there
    {WIND, 0x800d79f4, 0x800d7a54}, {EARTH, 0x800d79fc, 0x800d7a5c}, {PRISON, 0x800d7a04, 0x800d7a64}, {WATER, 0x800d7a0c, 0x800d7a6c},
    {FIRE, 0x800d7a14, 0x800d7a74}, {BRIDGE, 0x800d7a1c, 0x800d7a7c}, {FORTRESS, 0x800d7a24, 0x800d7a84}};
static s32 place_of(s32 which) {
    for (s32 n = 0; n < 7; n++) if (level_names[n].level == which) return n;
    return -1;
}
static void name_game(u8 *text, const saved_game &g) {          // WIND03
    s32 n = place_of(g.level);
    if (n >= 0) for (const u8 *c = table<u8>(level_names[n].name); *c;) *text++ = *c++;
    *text++ = '0' + g.number % 100 / 10;
    *text++ = '0' + g.number % 10;
    *text = 0;
}

struct words { s16 y; u32 text; };
template <size_t N> static void tell(s32 pictures, s32 gap, const words (&lines)[N]) {
    for (; pictures; pictures--) {
        marble();
        for (const words &w : lines) print_centred(w.text, w.y, gap);
        sleep(1);
    }
}
static const words no_card[] = {{75, 0x80014db8}, {90, 0x80014dd0}}, looking[] = {{75, 0x80014df0}, {90, 0x80014e04}},
    not_formatted[] = {{75, 0x80014d7c}, {90, 0x80014d98}};
enum { FOR_LONG = 150, FOR_A_MOMENT = 3 };

static void take_options(const saved_game &g) {
    difficulty = kept_difficulty = g.difficulty;
    lives_at_first = g.lives_at_first;
    credits_at_first = g.credits_at_first;
    sound_volume = g.sound;
    music_volume = g.music;
    for (s32 n = 0; n < 8; n++) pad_map[n] = g.buttons[n];
}
void settings_from_card(void) {                                 // those of the game saved last
    if (r8009057c() != READY || r80090690(&card)) return;
    s32 last = -1, newest = -1;
    for (s32 n = 0; n < 14; n++)
        if (!card.empty[n] && newest < card.games[n].made) { newest = card.games[n].made; last = n; }
    if (last != -1) take_options(card.games[last]);
}

PORT(80050bf8) s32 empty_place(void) {
    for (s32 n = 0; n < 14; n++) if (card.empty[n]) return n;
    return -1;
}

// ---- loading -----------------------------------------------------------------------------------------------------------
NOT_TRIED(8004f8d8, it is given lists to fill in. card_menu tries it)
PORT(8004f8d8) s32 list_games(s16 *width, s16 *x, s16 *y, s16 *which) {     // the newest first, in two columns
    s32 count = 0, younger = 10000000;
    for (;; count++) {
        s32 best = -1, n = 0;
        for (s32 i = 0; i < 14; i++)
            if (!card.empty[i] && best < card.games[i].made && card.games[i].made < younger) { best = card.games[i].made; n = i; }
        if (best == -1) return count;
        u8 text[32];
        name_game(text, card.games[n]);
        which[count] = n;
        bool left = count < 7;
        x[count] = left ? 32 : 288;
        y[count] = count % 7 * 19 + 55;
        width[count] = print_big(text, x[count], y[count], 1, GOLD, SMALLER, left ? 0 : 2);
        if (!left) x[count] -= width[count];
        younger = best;
    }
}
struct game_list {
    s16 width[16], x[16], y[16], which[16];
    s32 count, exit_width;
    void show(void) { count = list_games(width, x, y, which); }
    void mark(s32 line) const {
        if (line == count) cursor(160 - (exit_width + 4) / 2, 208, exit_width + 4, 13);
        else cursor(x[line] - 2, y[line] - 2, width[line] + 4, 13);
    }
};

NOT_TRIED(8004fc2c, it begins a saved game)
PORT(8004fc2c) void load_game(s32 n) {
    const saved_game &g = card.games[n];
    level = g.level;
    lives = g.lives;
    points = g.points;
    for (s32 i = 0; i < 10; i++) things[i] = g.things[i];
    take_options(g);
    other_prison = g.other_prison;
    credits = g.credits;
    kill_all(0, 0);
    r800abe34();
    forget_all_tunes();
    forget_all_waves();
    loaded = 0;
    S16(0x800d8282) = 0;
    S32(0x800d7b00) = 0;
    hero_waits = 0;
    may_begin = 0;
    S32(0x800d7a9c) = 0;
    stage = 0;
    opened = 0;
    skip_scene = 1;
    spawn(ANYBODY, take_level);
    leave();
}

NOT_TRIED(8004f278, it is a menu and wants a memory card)
PORT(8004f278) void card_menu(proc *dragons) {
    dragons->a1 = NO_DRAGONS;
    s32 state = r8009057c();
    if (state == NOT_FORMATTED) { tell(FOR_LONG, 0, not_formatted); return; }
    if (state == NO_CARD) { tell(FOR_LONG, -1, no_card); return; }
    tell(FOR_A_MOMENT, 0, looking);
    if (r80090690(&card)) r80090bcc(&card);
    game_list list;
    s32 line = 0;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        full_picture(CARD_PICTURE, 960);
        print_title(0x80014e04);
        list.show();
        list.exit_width = print_centred(EXIT, 210, 0);
        print_hints(true, true);
        if (pressed(GO_DOWN, before)) { tick(); line++; }
        if (pressed(GO_UP, before)) { tick(); line--; }
        if (list.count < line) line = 0;
        if (line < 0) line = list.count;
        list.mark(line);
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (pressed(SELECT, before)) {
            click();
            if (line == list.count) return;
            load_game(list.which[line]);
        }
    }
}

// ---- saving, after a level -----------------------------------------------------------------------------------------------
enum step { SAVE_IT, MAKE_ROOM, WRITE, ASK, SHOW_WORD, DONE_, FORMAT };

static bool choose_one(u32 before, s32 *line) {                 // of two
    if (pressed(GO_UP, before)) *line ^= 1;
    if (pressed(GO_DOWN, before)) *line ^= 1;
    return pressed(SELECT, before);
}
NOT_TRIED(800506fc, it is a menu)
PORT(800506fc) s32 ask_to_save(proc *dragons) {
    s32 line = 1;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        put_dragons(dragons, line, IN_SAVE, false);
        if (pressed(GO_UP, before)) { tick(); line ^= 1; }
        if (pressed(GO_DOWN, before)) { tick(); line ^= 1; }
        if (pressed(SELECT, before)) { click(); return line; }
        marble();
        print_centred(0x80014e10, 60);
        print_centred(0x80014e20, 75);
        print_big(table<u8>(NO_), 160, 100, 1, STONE, CARVED, 0);
        print_big(table<u8>(YES_), 160, 120, 1, STONE, CARVED, 0);
        print_centred(0x80014e30, 180);
        print_centred(0x80014e4c, 195);
        print_centred(0x800d7a4c, 210);
    }
}
NOT_TRIED(80050990, it wants a memory card)
PORT(80050990) s32 look_at_card(proc *dragons) {
    dragons->a1 = NO_DRAGONS;
    s32 state = r8009057c();
    if (state == NOT_FORMATTED) return FORMAT;
    if (state == NO_CARD) { tell(FOR_LONG, -1, no_card); return ASK; }
    tell(FOR_A_MOMENT, 1, looking);
    if (!r80090690(&card)) return empty_place() >= 0 ? WRITE : MAKE_ROOM;
    r80090bcc(&card);
    return WRITE;
}
NOT_TRIED(80050e94, it wants a memory card)
PORT(80050e94) s32 format_card(proc *dragons) {
    static const words formatting[] = {{75, 0x80014e8c}, {90, 0x80014ea8}};
    if (r8009057c() != NOT_FORMATTED) return ASK;
    dragons->a1 = NO_DRAGONS;
    tell(FOR_A_MOMENT, 1, formatting);
    return r80090af8() ? ASK : WRITE;
}
NOT_TRIED(80050c30, it wants a memory card)
PORT(80050c30) s32 ask_to_format(proc *dragons) {
    s32 line = 0;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        marble();
        print_centred(0x80014d7c, 75);
        print_centred(0x80014d98, 90);
        print_centred(0x80014e64, 105);
        print_centred(0x80014e7c, 120);
        print_big(table<u8>(NO_), 160, 140, 1, STONE, CARVED, 0);
        print_big(table<u8>(YES_), 160, 155, 1, STONE, CARVED, 0);
        dragons->a0 = line;
        dragons->a1 = IN_FORMAT;
        if (!choose_one(before, &line)) continue;
        if (!line) return ASK;
        r80090bcc(&card);
        return format_card(dragons);
    }
}
NOT_TRIED(80050fe4, it wants a memory card that is full)
PORT(80050fe4) s32 make_room(proc *dragons) {
    static const words full[] = {{75, 0x80014ec0}, {90, 0x80014ed8}, {105, 0x80014ee4}, {120, 0x80014efc}};
    tell(FOR_LONG, -1, full);
    dragons->a1 = NO_DRAGONS;
    game_list list;
    list.count = 0;
    s32 line = 0, sure = 0;
    bool asking = false, made_room = false;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        if (pressed(GO_DOWN, before)) { if (asking) sure ^= 1; else line++; }
        if (pressed(GO_UP, before)) { if (asking) sure ^= 1; else line--; }
        if (list.count < line) line = 0;
        if (line < 0) line = list.count;
        if (pressed(SELECT, before)) {
            if (line == list.count) return made_room ? WRITE : MAKE_ROOM;
            if (asking && sure == 1) { made_room = true; card.empty[list.which[line]] = 1; }
            if (!asking) sure = 0;
            asking = !asking;
        }
        full_picture(CARD_PICTURE, 960);
        print_title(0x80014e04);
        list.show();
        list.exit_width = print_centred(EXIT, 210, 0);
        list.mark(line);
        if (asking) {
            print_centred(0x80014f0c, 80, -1);
            s32 no = print_centred(NO_, 95, -1) + 4, yes = print_centred(YES_, 110, -1) + 4;
            if (sure) cursor(160 - yes / 2, 108, yes, 13); else cursor(160 - no / 2, 93, no, 13);
        }
    }
}
NOT_TRIED(800514d0, it wants a memory card)
PORT(800514d0) s32 save_game(proc *dragons) {
    static const words saving[] = {{75, 0x80014f1c}}, no_room[] = {{75, 0x80014f34}, {90, 0x80014f48}};
    s32 n = empty_place(), which = absolute(level), place = place_of(which);
    saved_game &g = card.games[n];
    dragons->a1 = NO_DRAGONS;
    card.empty[n] = 0;
    g.made = card.next++;
    if (place >= 0) g.number = card.made_in[place]++;
    g.level = which;
    u8 name[32];
    name_game(name, g);
    g.lives_at_first = lives_at_first;
    g.lives = lives;
    g.points = points;
    for (s32 i = 0; i < 10; i++) g.things[i] = things[i];
    for (s32 i = 0; i < 8; i++) g.buttons[i] = pad_map[i];
    g.difficulty = kept_difficulty;
    g.sound = sound_volume;
    g.music = music_volume;
    g.other_prison = other_prison;
    g.credits_at_first = credits_at_first;
    g.credits = credits;
    card.sum = r80090b94(&card);
    tell(FOR_A_MOMENT, 1, saving);
    switch (r80090888(&card)) {
    case READY:
        for (s32 i = 0; i < FOR_LONG; i++) {
            marble();
            print_centred(0x80014f28, 75);
            print_big(name, 160, 125, 1, GOLD, SMALLER, 1);
            sleep(1);
        }
        return DONE_;
    case NOT_FORMATTED: return FORMAT;
    case NO_CARD: tell(FOR_LONG, 1, no_card); return ASK;
    case FULL_CARD: tell(FOR_LONG, 1, no_room); return ASK;
    default: return ASK;
    }
}
NOT_TRIED(80051ba4, it is a menu)
PORT(80051ba4) void show_password(proc *dragons) {
    s32 place = place_of(absolute(level));
    dragons->a1 = NO_DRAGONS;
    if (place < 0) return;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        marble();
        print_centred(0x80014f58, 60);
        print_centred(level_names[place].word, 75);
        if (pressed(SELECT, before)) return;
    }
}

NOT_TRIED(80050548, it is a menu)
PORT(80050548) void between_levels(void) {
    show_objects = 1;
    kill_all(0x12, 0xffff);
    drop_objects();
    sleep(4);
    set_brightness(128);
    for (s32 i = 0; i < 2; i++) {
        text_at(115, 110, 1);
        print_small(table<u8>(0x800d7a3c));
        sleep(2);
    }
    clear_textures();
    prepare_menu();
    show_objects = 1;
    spawn(0x101, go_light);
    proc *dragons = spawn(0x100, turn_dragons);
    for (s32 what = ASK; what != DONE_;)
        switch (what) {
        case ASK: what = ask_to_save(dragons) ? SAVE_IT : SHOW_WORD; break;
        case SAVE_IT: what = look_at_card(dragons); break;
        case FORMAT: what = ask_to_format(dragons); break;
        case MAKE_ROOM: what = make_room(dragons); break;
        case WRITE: what = save_game(dragons); break;
        default: show_password(dragons); what = DONE_;
        }
    kill(dragons);
    kill_all(0, 0);
    forget_shared_palettes();
    r800abe34();
    forget_all_tunes();
    forget_all_waves();
}
