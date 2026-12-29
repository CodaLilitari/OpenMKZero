// The title and the options: controller, sound, settings, passwords.
#include "menus.h"

void print_hint(u32 text, s32 x) { print_big(table<u8>(text), x, 210, 1, GOLD, SMALLER, 0); }
void print_hints(bool select, bool back) {
    if (select) { print_hint(0x800d7980, 22); print_hint(0x80014b78, 40); }
    if (back) { print_hint(0x800d7984, 222); print_hint(0x800d7988, 240); }
}
static void menu_music(void) { play_song(555); }
static void play_films(const s16 *films, s32 count) {
    stop_all_tunes();
    for (; count; count--) play_film(*films++, 1);
    blank_screens(320);
    menu_music();
}

NOT_TRIED(8004ee78, it needs a menu around it. port.py compare goes through it)
PORT(8004ee78) void turn_dragons(void) {
    static const u32 places_of[] = {0x80014d14, 0x80014d40, 0x80014d30, 0x80014d4c, 0x800d79e4, 0x800d79ec, 0x800d79dc};
    s32 palette = share_palette(0x800be6a8, 256, 0);
    for (s32 n = 0;; n = n == 17 ? 0 : n + 1) {
        if (self->a1 != NO_DRAGONS) {
            const s16 *at = extra_place();
            if (!at) at = table<s16>(places_of[self->a1]) + self->a0 * 2;
            s32 half = S16(0x80014d68 + n / 2 * 2);
            text_at(at[0] - half, at[1] - 2, 1);
            put_small_picture_here(972 + n / 2, palette);
            if (self->a2 == 1) {
                text_at(320 - (at[0] + half), at[1] - 2, 1);
                put_small_picture_here(972 + n / 2, palette);
            }
        }
        sleep(1);
    }
}

// ---- bars and frames ----------------------------------------------------------------------------------------------
static void glow_box(s16 x, s16 y, s32 w, s32 h, u8 r, u8 g, u8 b) {
    plain_quad *q = (plain_quad *)new_packet();
    q->length = 8;
    q->code = 0x38;
    SetSemiTrans((packet *)q, 1);
    q->r0 = q->r1 = q->r2 = q->r3 = r;
    q->g0 = q->g1 = q->g2 = q->g3 = g;
    q->b0 = q->b1 = q->b2 = q->b3 = b;
    q->x0 = q->x2 = x;
    q->x1 = q->x3 = x + w;
    q->y0 = q->y1 = y;
    q->y2 = q->y3 = y + h;
    link_in(drawing->order[0], q);
    packet *mode = new_packet();
    SetDrawTPage(mode, 0, 0, GetTPage(1, 1, 0, 0));
    link_in(drawing->order[0], mode);
}
PORT(8004eb18) void cursor(s16 x, s16 y, s32 w, s32 h) { glow_box(x, y, w, h, 0, 48, 64); }
PORT(8004ecc8) void volume_bar(s16 x, s16 y, s32 w, s32 h) { glow_box(x, y, w, h, 255, 240, 0); }

// ---- sound ---------------------------------------------------------------------------------------------------------------
PORT(8004d1e4) void set_disc_volume(void) {
    u8 *mix = table<u8>(0x800d82d4), v = music_volume * 63 / 100;
    mix[0] = mix[1] = mix[2] = mix[3] = v;
    guest<>(0x8009594c, mix);
}
static void set_music_and_effects(void) {
    set_loudness_of_music((u8)(music_volume * 127 / 100));
    set_loudness_of_sounds((u8)(sound_volume * 127 / 100));
    set_disc_volume();
}
NOT_TRIED(8004ddc8, it is a menu. port.py compare goes through it)
PORT(8004ddc8) void sound_menu(proc *dragons) {
    marble();
    s32 line = 0;
    bool changes = false;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        set_music_and_effects();
        if (pressed(GO_DOWN, before)) { if (line < 2) { tick(); line++; } changes = false; }
        if (pressed(GO_UP, before)) { if (line > 0) { tick(); line--; } changes = false; }
        if (changes) {
            s16 &volume = line ? music_volume : sound_volume;
            if (pad_now & GO_RIGHT && volume < 99) volume++;
            if (pad_now & GO_LEFT && volume > 0) volume--;
        }
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (pressed(SELECT, before)) {
            click();
            if (line >= 2) return;
            changes = true;
        }
        put_piece(0x800bdd40, 902, 110, 90, 0);
        put_piece(0x800bdd40, 902, 110, 150, 0);
        marble();
        print_title(0x80014bf8);
        print_centred(0x80014c78, 70, 1, line == 0 && changes ? BRIGHT : STONE);
        print_centred(0x80014c88, 130, 1, line == 1 && changes ? BRIGHT : STONE);
        print_centred(EXIT, 210);
        print_hints(true, true);
        volume_bar(111, 91, sound_volume, 4);
        volume_bar(111, 151, music_volume, 4);
        put_dragons(dragons, line, IN_SOUND);
    }
}

// ---- settings ----------------------------------------------------------------------------------------------------------------
GLOBAL(s16, credits_at_first, 0x800d784c);
NOT_TRIED(8004d73c, it is a menu. port.py compare goes through it)
PORT(8004d73c) void settings_menu(proc *dragons) {
    struct { s16 &value; s16 least, most; } settings[] = {{kept_difficulty, 0, 4}, {lives_at_first, 3, 6}, {credits_at_first, 1, 4}};
    s32 line = 0;
    bool changes = false;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        lives = lives_at_first - 1;
        credits = credits_at_first;
        marble();
        if (pressed(GO_DOWN, before)) { if (line < 3) { tick(); line++; } changes = false; }
        if (pressed(GO_UP, before)) { if (line > 0) { tick(); line--; } changes = false; }
        if (changes && pressed(GO_RIGHT, before)) { tick(); if (settings[line].value < settings[line].most) settings[line].value++; }
        if (changes && pressed(GO_LEFT, before)) { tick(); if (settings[line].value > settings[line].least) settings[line].value--; }
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (pressed(SELECT, before)) {
            click();
            if (line >= 3) return;
            changes = true;
        }
        print_title(0x80014c18);
        print_centred(0x80014c60, 70, 1, line == 0 && changes ? BRIGHT : STONE);
        print_centred(0x800d79b4, 110, 1, line == 1 && changes ? BRIGHT : STONE);
        print_centred(0x80014c6c, 150, 1, line == 2 && changes ? BRIGHT : STONE);
        print_centred(EXIT, 210);
        print_hints(true, true);
        print_big(at_address<u8>(U32(0x80014c4c + kept_difficulty * 4)), 160, 85, 1, GOLD, SMALLER, 1);
        u8 digit[2] = {(u8)('0' + lives_at_first), 0};
        print_big(digit, 160, 125, 1, GOLD, SMALLER, 1);
        digit[0] = '0' + (u8)credits_at_first;
        print_big(digit, 160, 165, 1, GOLD, SMALLER, 1);
        put_dragons(dragons, line, IN_SETTINGS);
    }
}

// ---- the controller --------------------------------------------------------------------------------------------------------------
// Eight actions and eight buttons. Which bit of the pad an action answers to stands in what translate_buttons uses.
TABLE(s16, pad_map, 0x80108be8, 16);
static const s16 *action_place(void) { return table<s16>(0x80014cf4); }
static const s16 *button_bit(void) { return table<s16>(0x80014d04); }

NOT_TRIED(8004e928, it is given eight numbers to fill in. controller_menu tries it)
PORT(8004e928) void read_controls(s16 *chosen) {
    for (s32 n = 0; n < 8; n++) {
        s32 button = 0;
        while (button < 8 && !(pad_map[action_place()[n]] & button_bit()[button])) button++;
        chosen[n] = button;
    }
}
NOT_TRIED(8004ea40, it is given the eight numbers. controller_menu tries it)
PORT(8004ea40) void change_control(const s16 *chosen, s32 n) { pad_map[action_place()[n]] = button_bit()[chosen[n]]; }

NOT_TRIED(8004e378, it is a menu. port.py compare goes through it)
PORT(8004e378) void controller_menu(proc *dragons) {
    s16 chosen[8], width[8];
    s32 line = 0;
    bool changes = false;
    dragons->a1 = NO_DRAGONS;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        full_picture(PAD_PICTURE, 954);
        print_big(table<u8>(0x80014ce0), 160, 18, 1, TITLE_RED, BIG_LETTERS, 1);
        s32 exit_width = print_centred(EXIT, 210);
        print_hints(true, true);
        read_controls(chosen);
        for (s32 n = 0; n < 8; n++)
            width[n] = print_big(at_address<u8>(U32(0x80014cbc + chosen[n] * 4)), 48, 37 + 22 * n, 1, STONE, CARVED, 0);
        if (line < 4) cursor(15, 31 + 22 * line, 22, 21);
        else if (line < 8) cursor(13, 31 + 22 * line, 24, 21);
        else cursor(160 - (exit_width + 5) / 2, 208, exit_width + 4, 13);
        if (changes) cursor(46, 36 + 22 * line, width[line] + 4, 12);
        if (pressed(TAKE_BACK, before) || pressed(BEGIN, before)) { click(); return; }
        if (pressed(GO_DOWN, before) && line < 8) { tick(); line++; changes = false; }
        if (pressed(GO_UP, before) && line > 0) { tick(); line--; changes = false; }
        if (changes) {
            if (pressed(GO_LEFT, before)) { tick(); chosen[line]--; }
            if (pressed(GO_RIGHT, before)) { tick(); chosen[line]++; }
            if (chosen[line] < 0) chosen[line] = 7;
            if (chosen[line] >= 8) chosen[line] = 0;
            change_control(chosen, line);
        }
        if (pressed(SELECT, before)) {
            click();
            changes = true;
            if (line == 8) return;
        }
    }
}

// ---- passwords --------------------------------------------------------------------------------------------------------------------------
TABLE(u8, letters, 0x800d796c, 6);

NOT_TRIED(8004c0f8, it is given a word. password_menu tries it)
PORT(8004c0f8) s32 next_letter(u8 *word, s32 n, s32 by) {       // consonants only
    s32 c = word[n] + by;
    if (c < 'B') return 'Z';
    if (c > 'Z') return 'B';
    if (c == 'E' || c == 'I' || c == 'O' || c == 'U') word[n] += by;
    return word[n] + by;
}
NOT_TRIED(8004cf48, it is a menu)
PORT(8004cf48) void path_denied(void) {
    for (u32 before = 0;; before = pad_now, sleep(1)) {
        marble();
        print_title(0x80014b08);
        print_centred(0x80014b84, 50);
        print_centred(0x80014b98, 65);
        print_centred(0x80014ba8, 80);
        print_centred(0x80014bb4, 95);
        print_centred(0x80014bc8, 110);
        print_centred(EXIT, 210);
        print_hints(false, true);
        if (pressed(TAKE_BACK, before)) { click(); return; }
    }
}

static bool word_is(const char *word) { return !memcmp(letters, word, sizeof letters); }
static bool begin_at(s32 which, s32 with_points, bool for_the_good = false) {      // false: not at this difficulty
    if (for_the_good && difficulty < 2) { path_denied(); return false; }
    level = which;
    points = with_points;
    return true;
}
static void use_password(proc *dragons) {
    enum { VITALITY = 5 };
    level = -1;
    if (word_is("THWMSB")) begin_at(WIND, 50);
    if (word_is("ZVRKDM")) begin_at(WATER, 260);
    if (word_is("CNSZDG")) begin_at(EARTH, 150);
    if (word_is("RGTKCS") && !begin_at(PRISON, 700, true)) return;
    if (word_is("JYPPHD")) begin_at(FIRE, 500);
    if (word_is("QFTLWN") && !begin_at(BRIDGE, 800, true)) return;
    if (word_is("XJKNZT") && !begin_at(FORTRESS, 2750, true)) return;
    if (word_is("GTTBHR")) { lives_at_first = 1000; play_sound(0x142, 0, 0x3f); }
    static const s16 last_film[] = {22}, makers[] = {2}, others[] = {19, 0};
    if (word_is("RCKMND")) play_films(last_film, 1);
    if (word_is("CRVDTS")) play_films(makers, 1);
    if (word_is("HVNTRP")) play_films(table<s16>(0x800adb10), 5);
    if (word_is("STRYTM")) play_films(table<s16>(0x800adb1c), 13);
    if (word_is("XNVTSX")) play_films(others, 2);
    if (word_is("NXCVSZ")) {
        for (s32 n = 0; n < 10; n++) S32(0x800ace00 + n * 4) = VITALITY;
        play_sound(0x142, 0, 0x3f);
    }
    if (word_is("ZCHRRY") && !begin_at(FORTRESS, 20000, true)) return;
    if (level == -1) return;
    kill(dragons);
    things_at_first();
    loaded = 0;
    stage = 0;
    spawn(ANYBODY, new_game);
    leave();
}

NOT_TRIED(8004c188, it is a menu. port.py compare goes through it)
PORT(8004c188) void password_menu(proc *dragons) {
    enum { UP_A_LETTER = 0x40, DOWN_A_LETTER = 0x10, ON_EXIT = 6 };
    s32 at_letter = 0, came_from = 0;
    difficulty = kept_difficulty;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        marble();
        if (pressed(TAKE_BACK, before)) { click(); return; }
        if (at_letter == ON_EXIT) {
            if (pressed(GO_UP, before)) { tick(); at_letter = came_from; }
            else if (pressed(SELECT, before)) { click(); break; }
        } else {
            s32 now_at = at_letter;
            if (pressed(GO_DOWN, before)) { tick(); came_from = at_letter; now_at = ON_EXIT; }
            if (pressed(GO_LEFT, before)) { tick(); now_at = now_at > 0 ? now_at - 1 : 5; }
            else if (pressed(GO_RIGHT, before)) { if (now_at < 5) { tick(); now_at++; } else now_at = 0; }
            else if (pressed(DOWN_A_LETTER, before)) { tick(); letters[now_at] = next_letter(letters, now_at, -1); }
            else if (pressed(UP_A_LETTER, before)) { tick(); letters[now_at] = next_letter(letters, now_at, 1); }
            at_letter = now_at;
        }
        print_title(0x80014b08);
        print_centred(0x80014b14, 50);
        print_centred(0x80014b30, 65);
        print_centred(0x80014b48, 80);
        print_centred(0x80014b60, 95);
        for (s32 n = 0; n < 6; n++) {
            U8(0x800d7974) = letters[n];
            print_big(table<u8>(0x800d7974), 110 + 20 * n, 130, 1, BRIGHT, CARVED, 1);
        }
        print_centred(EXIT, 210);
        print_hints(true, true);
        put_dragons(dragons, at_letter, IN_PASSWORD, at_letter == ON_EXIT);
    }
    use_password(dragons);
}

// ---- the options and the title ----------------------------------------------------------------------------------------------------------------
NOT_TRIED(8004d250, it is a menu. port.py compare goes through it)
PORT(8004d250) void options_menu(proc *dragons) {
    static const u32 lines[] = {0x80014bdc, 0x80014bf8, 0x80014c0c, 0x80014b08, 0x80014c18, 0x80014c28};
    static const s16 preview[] = {16};
    set_loudness_of_music((u8)(music_volume * 127 / 100));
    s32 line = 0;
    set_loudness_of_sounds((u8)(sound_volume * 127 / 100));
    stop_channel(1);
    song_request.which = 256;
    song_request.echo = 1;
    menu_music();
    set_disc_volume();
    if (goes_to_duels()) { line = 5 + extra_lines; take_extra_line(extra_lines - 1, dragons); }
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        if (pressed(GO_DOWN, before) && line < 6 + extra_lines) { tick(); line++; }
        if (pressed(GO_UP, before) && line > 0) { tick(); line--; }
        if (pressed(SELECT, before)) {
            click();
            switch (line) {
            case 0: controller_menu(dragons); break;
            case 1: sound_menu(dragons); break;
            case 2: card_menu(dragons); break;
            case 3: password_menu(dragons); break;
            case 4: settings_menu(dragons); difficulty = kept_difficulty; break;
            case 5: play_films(preview, 1); break;
            default:
                if (line == 6 + extra_lines) { stop_all_tunes(); return; }
                take_extra_line(line - 6, dragons);
            }
            before = ~0u;
        }
        if (pressed(TAKE_BACK, before)) return;
        marble();
        print_title(0x800d7990);
        for (s32 n = 0; n < 6; n++) print_centred(lines[n], 50 + 20 * n);
        show_extra_lines(line);
        print_centred(EXIT, 210);
        print_hints(true, true);
        put_dragons(dragons, line, IN_OPTIONS);
    }
}

NOT_TRIED(8004fe14, it is a menu. port.py compare goes through it)
PORT(8004fe14) void title_menu(void) {
    enum { PATIENCE = 900 };                                    // pictures until a demo begins
    if (S16(0x800d8094) == 1) settings_from_card();
    S16(0x800d8094) = 0;
    difficulty = kept_difficulty;
    ptr<proc> dragons = spawn(0x100, turn_dragons);
    points = 0;
    memcpy(table<u8>(0x800d7858), "    0", 5);
    set_music_and_effects();
    s32 line = 0, wait = PATIENCE;
    if (goes_to_duels()) options_menu(dragons);
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        if (pressed(GO_DOWN, before) && line <= 0) { tick(); line++; }
        if (pressed(GO_UP, before) && line > 0) { tick(); line--; }
        if (pad_now) wait = PATIENCE;
        full_picture(TITLE_PICTURE, 966);
        print_big(table<u8>(0x800d7a34), 160, 160, 1, TITLE_RED, BIG_LETTERS, 1);
        print_big(table<u8>(0x800d7990), 160, 180, 1, TITLE_RED, BIG_LETTERS, 1);
        print_hint(0x800d7980, 121);
        print_hint(0x80014b78, 139);
        if (pressed(SELECT, before) || pressed(BEGIN, before)) {
            click();
            if (!line) {
                kill(dragons);
                things_at_first();
                points = 0;
                loaded = 0;
                stage = 0;
                level = TEMPLE;
                spawn(ANYBODY, new_game);
                leave();
            }
            options_menu(dragons);
        }
        if (wait-- < 0) {
            stop_all_tunes();
            forget_all_tunes();
            forget_all_waves();
            kill_all(0, 0);
            kill(dragons);
            level = S32(0x800d8150) = U8(0x800d7a33)++ & 1 ? BRIDGE : WIND;
            demo = -1;
            spawn(ANYBODY, take_level);
            leave();
        }
        put_dragons(dragons, line, IN_TITLE);
    }
}

NOT_TRIED(800503d0, it plays films)
PORT(800503d0) void show_makers(void) {
    u8 *mix = table<u8>(0x800d82d4);
    mix[0] = mix[1] = mix[2] = mix[3] = 63;
    guest<>(0x8009594c, mix);
    prepare_menu();
    guest<>(0x800945e4, 0);
    u32 kept = take_memory(0x28000);                            // the films overwrite this part of video memory
    {
        on_stack<rect> r;
        *r = {480, 0, 160, 512};
        guest<>(0x8009ca20, (rect *)r, kept);
    }
    play_film(15, 1);
    play_film(23, 1);
    blank_screens(320);
    sleep(4);
    play_film(24, 0);
    wait_for_picture();
    guest<>(0x800945e4, 0);
    load_image(480, 0, 160, 512, kept);
    wait_for_picture();
    free_from(kept);
    show_objects = 1;
    become(title_menu);
}
