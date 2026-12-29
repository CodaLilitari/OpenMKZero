// OpenMKZero port: two more lines in the options, and room for more processes, if they are asked for.
//
//     --option extras=on
//
// LEVELS begins at any level, with the experience that its password would give him. DUELS is the list of opponents that the makers left in
// the game: one fight against any of them, in the last hall of Fire. Nothing on the disc leads there any more. Who wins meets the list again;
// who loses fights once more, as long as there are lives.
#include "menus.h"

extern "C" const char *psx_game_option(const char *name);
extern "C" void psx_game_option_reject(const char *name);

enum { LEVELS, DUELS, LINES };
enum : u32 { WATCH_DUEL = 0x80010000,          // the original has words there, so no routine of its own can have this address
    WITHOUT_AMULET = 0x8013193c };             // in the Fortress
s32 extra_lines;
bool more_can_come;
static bool duel_is_won, own_place;
static s16 beside[2];                          // where the dragons are, if not where the original has them

bool goes_to_duels(void) { return duel_is_won; }
// Some of them were only made for one level, whose code has a part of their end: it makes room for Scorpion's head, and turns Shinnok into a
// giant when the hero has taken his amulet, for blows do not hurt him. In the duels they do without.
bool goes_without(void) { return extra_lines && level == ARENA; }
const s16 *extra_place(void) { return own_place ? beside : nullptr; }

static void line_of_menu(const char *text, s32 y, bool here) {
    enum { DRAGON = 18 };
    s32 wide = print_big((const u8 *)text, 160, y, 1, STONE, CARVED, 1);
    if (here) { beside[0] = (s16)(160 - wide / 2 - DRAGON); beside[1] = (s16)y; }
}
static void begin_game(proc *dragons, s32 where, s32 with_points) {
    own_place = false;
    kill(dragons);
    things_at_first();
    points = with_points;
    loaded = 0;
    stage = 0;
    level = where;
    spawn(ANYBODY, new_game);
    leave();
}

static void level_menu(proc *dragons) {
    static const struct { const char *name; s16 level, points; } levels[] = {
        {"TEMPLE", TEMPLE, 0}, {"WIND", WIND, 50}, {"EARTH", EARTH, 150}, {"WATER", WATER, 260},
        {"FIRE", FIRE, 500}, {"PRISON", PRISON, 700}, {"BRIDGE", BRIDGE, 800}, {"FORTRESS", FORTRESS, 2750}};
    const s32 count = sizeof levels / sizeof *levels;
    static s32 line;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        if (pressed(GO_DOWN, before) && line < count - 1) { tick(); line++; }
        if (pressed(GO_UP, before) && line > 0) { tick(); line--; }
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (pressed(SELECT, before)) { click(); begin_game(dragons, levels[line].level, levels[line].points); }
        marble();
        print_big((const u8 *)"LEVELS", 160, 20, 1, TITLE_RED, BIG_LETTERS, 1);
        for (s32 n = 0; n < count; n++) line_of_menu(levels[n].name, 48 + 19 * n, n == line);
        print_hints(true, true);
        put_dragons(dragons, 0, IN_OPTIONS);
    }
}

// The numbers are the ones of the makers' list, which has some of them several times. The god of wind is not on offer: part of him is in the
// code of his own level.
static void duel_menu(proc *dragons) {
    static const struct { const char *name; s16 number; } duels[] = {
        {"MONK 1", 0}, {"MONK 2", 1}, {"MONK 3", 3}, {"MONK 4", 4}, {"HULKING MONK", 6}, {"FAST MONK", 7}, {"GRUNT", 11}, {"PRISON GUARD", 15},
        {"SCORPION", 13}, {"UNDEAD SCORPION", 14}, {"WATER GOD", 9}, {"FIRE GOD", 10}, {"KIA", 20}, {"JATAAKA", 22}, {"SAREENA", 21},
        {"QUAN CHI", 23}, {"SHINNOK", 24}};
    enum { COUNT = sizeof duels / sizeof *duels, COLUMN = (COUNT + 1) / 2, ALL_POWERS = 20000 };
    GLOBAL(s32, opponent, 0x800d7e48);
    static s32 line;
    if (duel_is_won) line = (line + 1) % COUNT;
    duel_is_won = false;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        s32 to = line;
        if (pressed(GO_DOWN, before)) to = (line + 1) % COUNT;
        if (pressed(GO_UP, before)) to = (line + COUNT - 1) % COUNT;
        if (pressed(GO_RIGHT, before) && line < COLUMN) to = line + COLUMN < COUNT ? line + COLUMN : COUNT - 1;
        if (pressed(GO_LEFT, before) && line >= COLUMN) to = line - COLUMN;
        if (to != line) { tick(); line = to; }
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (pressed(SELECT, before)) {
            click();
            opponent = duels[line].number;
            begin_game(dragons, ARENA, ALL_POWERS);
        }
        marble();
        print_big((const u8 *)"DUELS", 160, 20, 1, TITLE_RED, BIG_LETTERS, 1);
        for (s32 n = 0; n < COUNT; n++) {
            s32 x = 48 + n / COLUMN * 122, y = 52 + n % COLUMN * 16;
            s32 wide = print_big((const u8 *)duels[n].name, x, y, 1, GOLD, SMALLER, 0);
            if (n == line) cursor(x - 2, y - 2, wide + 4, 13);
        }
        print_hints(true, true);
        put_dragons(dragons, 0, NO_DRAGONS);
    }
}

enum { CERTAINLY = 10, SEE_HIM_LIE = 150 };    // pictures
static void back_to_duels(void) {
    duel_is_won = true;
    game_mode = BETWEEN;                       // the same way out as the pause menu's
    kill_all(0, 0);
    drop_objects();
    sleep(4);
    spawn(0x15, back_to_menu);
    pause_state = 0;
    leave();
}
static void watch_duel(void) {
    while (game_mode != IN_PLAY || !foe) sleep(1);
    for (s32 beaten = 0; beaten < CERTAINLY; sleep(1)) beaten = !foe || !foe->health ? beaten + 1 : 0;
    for (s32 quiet = 0; quiet < SEE_HIM_LIE; sleep(1)) quiet = last_scene ? 0 : quiet + 1;       // some end in a scene of their own
    back_to_duels();
}
bool added_routine(u32 address) {
    if (address == WATCH_DUEL) { watch_duel(); return true; }
    if (address == AT(begin_arena) && extra_lines) spawn_at(ANYBODY, WATCH_DUEL);
    if (address == WITHOUT_AMULET && goes_without()) { sleep(SEE_HIM_LIE); back_to_duels(); }
    return false;
}

void show_extra_lines(s32 line) {
    static const char *const names[] = {"LEVELS", "DUELS"};
    for (s32 n = 0; n < extra_lines; n++) line_of_menu(names[n], 170 + 20 * n, line == 6 + n);
    own_place = extra_lines && line >= 6;
    if (line == 6 + extra_lines) { beside[0] = 120; beside[1] = 210; }          // EXIT
}
void take_extra_line(s32 n, proc *dragons) {
    if (n == LEVELS) level_menu(dragons);
    else duel_menu(dragons);
}
void begin_extras(void) {
    const char *how = psx_game_option("extras");
    if (how && !(extra_lines = strcmp(how, "on") ? 0 : LINES) && strcmp(how, "off")) psx_game_option_reject("extras");
    more_can_come = extra_lines;
}
