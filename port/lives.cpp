// What comes after a fight or a fall: the next life, the question whether to go on, and the way to the
// next stage or level.
#include "play.h"

enum { ENTER = 0x80, UP = 0x1000, DOWN = 0x4000, GOING_DARK = 0x101 };
enum { DRAGON = 780, NUMBER_COLOURS = 449 };

static void line(s32 x, s32 y, u32 text) { text_at(x, y, 2); print_small(table<u8>(text)); }
static void go_dark_first(void) { spawn(GOING_DARK, go_dark); wait_till_gone(GOING_DARK); }

// Lines on an empty screen, for some seconds. A button ends them, but not at once.
struct words { u8 x, y; u32 text; };
template <size_t N> static void show_words(s32 ticks, bool in_demo, const words (&lines)[N]) {
    for (; !in_demo && !(pad_now & ENTER && ticks < 60); ticks--) {
        for (const words &w : lines) line(w.x, w.y, w.text);
        sleep(2);
        if (ticks <= 0) break;
    }
}
static const words game_over[] = {{96, 110, 0x80013994}};

static bool wants_to_go_on(s32 dragon_colours) {
    bool yes = true;
    u32 before = 0;
    s32 seconds = 9;
    for (s32 ticks = 299, half = 0, picture = 0; !(pad_now & ENTER && ticks < 270); ticks--) {
        u32 changed = pad_now ^ before;
        before = pad_now;
        if (before & changed & DOWN) yes = !yes;
        if (before & changed & UP) yes = !yes;
        line(100, 96, 0x8001397c);
        put_small_picture_here(838, NUMBER_COLOURS);
        text_at(232, 96, 2);
        print_number(seconds, 1);
        line(144, 114, 0x800d7838);
        line(144, 132, 0x800d783c);
        line(120, 192, 0x80013988);
        print_number(credits, 1);
        text_at(126 - S16(0x80013968 + picture / 2 * 2), yes ? 112 : 130, 2);     // a dragon beside the answer
        put_small_picture_here(DRAGON + picture / 2, dragon_colours);
        if (++picture / 2 >= 9) picture = 0;
        if (half++ >= 30) { seconds--; half = 0; }
        sleep(2);
        if (ticks <= 0) break;
    }
    return yes;
}

NOT_TRIED(80048084, it takes the whole screen. The routes that end a life compare it)
PORT(80048084) void lose_life(void) {
    s32 at_level = level;
    s16 dragon_colours = share_palette(0x800be6a8, 256, 0);
    kill_all(0x12, 0xffff);
    kill_all(0x400, 0xffff);
    bool in_demo = game_mode == IN_DEMO;
    pause_state = 0;
    keeps_health = 0;
    game_mode = BETWEEN;
    S16(0x800d7840) = 0;
    if (!lives) {
        game_mode = NO_CREDIT;
        drop_objects();
        level = -1;
        set_brightness(128);
        pad_now = 0;
        kill_all(0, 0);
        bool goes_on = credits > 0 && wants_to_go_on(dragon_colours);
        if (credits <= 0) {
            if (at_level == PRISON && !stage && difficulty < 2) {
                show_objects = 1;
                show_words(299, in_demo, {{45, 55, 0x800139a0}, {55, 85, 0x800139b4}, {90, 115, 0x800139c4}, {45, 145, 0x800139d0}, {47, 175, 0x800139e4}});
            }
            if (at_level == FORTRESS && stage == 8 && points < 5100)
                show_words(299, in_demo, {{26, 38, 0x800139f8}, {87, 68, 0x80013a0c}, {23, 98, 0x80013a18}, {54, 128, 0x80013a30}, {68, 158, 0x80013a40}, {80, 188, 0x80013a50}});
        }
        if (!goes_on) {
            show_words(149, in_demo, game_over);
            sleep(4);
            level = at_level;
            kill_all(0, 0);
            loaded = 0;
            S16(0x800d8282) = 0;
            S32(0x800d7b00) = 0;
            hero_waits = 0;
            may_begin = 0;
            S32(0x800d7a9c) = 0;
            stage = 0;
            opened = 0;
            spawn(ANYBODY, back_to_menu);
            leave();
        }
        go_dark_first();
        level = at_level;
        credits--;
        lives = lives_at_first;
    }
    lives--;
    sleep(30);
    go_dark_first();
    spawn(ANYBODY, take_level);
    sleep(2);
}

// He has fallen or come to a bad end, and there is a film of it.
NOT_TRIED(80048844, it plays a film)
PORT(80048844) void film_and_on(s16 film) {
    enum { BEFORE_FORTRESS = 22, BEFORE_LAST = 27 };
    keeps_health = 0;
    self->pid = ANYBODY;
    kill_all(0x400, 0xffff);
    pause_state = 0;
    game_mode = BETWEEN;
    stop_all_tunes();
    drop_objects();
    guest<>(0x800945e4, 0);
    guest<>(0x8009c65c, 0);
    clear_image(0, 0, 320, 240);
    clear_image(0, 256, 320, 240);
    wait_for_picture();
    free_from(shared_end);
    {
        u32 kept = take_memory(0x10000);                        // the film overwrites this part of video memory
        {
            on_stack<rect> r;
            *r = {320, 0, 64, 512};
            guest<>(0x8009ca20, (rect *)r, kept);
        }
        wait_for_picture();
        play_film(film, 1);
        guest<>(0x8009c65c, 0);
        load_image(320, 0, 64, 512, kept);
        wait_for_picture();
        free_from(kept);
    }
    blank_screens(320);
    if (film == BEFORE_FORTRESS || film == BEFORE_LAST) {
        keeps_health = 1;
        pad_now = 0;
        take_level();
    }
    S16(0x800d7840) = 0;
    if (!lives) {
        lose_life();
        kill_all(0, 0);
        clear_textures();
        spawn(ANYBODY, new_game);
        spawn(GOING_DARK, go_light);
        sleep(12);
        leave();
        return;
    }
    lives--;
    pad_now = 0;
    nothing_here();
    take_level();
}

NOT_TRIED(80048a6c, it loads the next stage)
PORT(80048a6c) void next_stage(void) {
    keeps_health = 1;
    game_mode = BETWEEN;
    if (self->a0) go_dark_first();
    pad_now = 0;
    take_level();
}
NOT_TRIED(80048af4, it goes to the memory card and loads the next level)
PORT(80048af4) void next_level(void) {
    game_mode = BETWEEN;
    kill_all(0x12, 0xffff);
    kill_all(0, 0);
    pause_state = 0;
    if (self->a0) { sleep(30); go_dark_first(); }
    drop_objects();
    sleep(4);
    drop_level_things();
    pad_now = 0;
    loaded = 0;
    stage = 0;
    level = S32(0x800d8150) = -U8(0x800acdc0 + level);          // to be asked for: see take_level
    stop_all_tunes();
    forget_all_tunes();
    forget_all_waves();
    take_level();
}
