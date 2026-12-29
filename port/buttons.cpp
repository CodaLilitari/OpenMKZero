// What the buttons do. Each press and each release is a process of its own: it notes the button, and starts
// what the fighter may do just now. Also the pause menu.
#include "mkz.h"
#include "play.h"

// The buttons by number: high and low punch, block, high and low kick, throw, then up, down, left and
// right, run and turn.
enum { HIGH_PUNCH, LOW_PUNCH, BLOCK, HIGH_KICK, LOW_KICK, USE, UP_, DOWN_, LEFT_, RIGHT_, RUN, TURN };
enum : u32 { PRESSED = 0x800f8b98, HIS_PRESSED = 0x800f8bf8, MOVED = 0x800f8c58, HE_MOVED = 0x800f8cb8,
    RELEASED = 0x800f8d18, HIS_RELEASED = 0x800f8d78 };          // the last 22 of each, and first where the next one goes: see earlier_button
VALUES(0x800f8b98, 0..22)
VALUES(0x800f8bf8, 0..22)
VALUES(0x800f8c58, 0..22)
VALUES(0x800f8cb8, 0..22)
VALUES(0x800f8d18, 0..22)
VALUES(0x800f8d78, 0..22)
GLOBAL(u16, first_pad_plays, 0x800d8126);
GLOBAL(u16, second_pad_plays, 0x800d8128);
enum { MENU = 1, PLAY = 2, DEMO = 25, PAUSED = 27, QUITTING = 26, CHOOSE_LEVEL = 24 };

NOT_TRIED(800326b0, its list has to be one of them. The buttons try it)
PORT(800326b0) void note_button(u16 n, u32 *list) {
    u32 place = list[0];
    list[place] = n << 16 | (now & 0xffff);
    list[0] = ++place >= 23 ? 1 : place;
}
PORT(800326f4) void if_playing(u16 plays) {
    if (plays != 1 || (game_mode != PLAY && game_mode != DEMO)) leave();
}

NOT_TRIED(800323a8, it takes the number of a button. The buttons try it)
PORT(800323a8) void button(u16 n, u32 *list, u16 second, u16 down) {
    if_playing(second ? second_pad_plays : first_pad_plays);
    note_button(n, list);
    proc *p = self;
    p->a0 = n;
    p->a2 = second;
    if (!second && (!hero || !hero_obj)) leave();
    ptr<proc> who = second ? foe : hero;
    p->foe_obj = second ? hero_obj : foe_obj;
    p->foe = second ? hero : foe;
    p->each_frame = who.at;
    p->me = second ? foe_obj : hero_obj;
    p->buttons = who->buttons;
    u32 given = who.at;
    if (down == 1) {
        p = second ? foe : hero;
        u16 state = (second ? foe_may : hero_may)[n];
        if (state && p->action != 0x502 && !(*p->buttons & 2)) { p->f3dc = state; send(p, AT(hero_control)); }
        given = U32(0x800ac768 + n * 8);                        // when it was pressed, in two places
        if (second) U16(given + 2) = now; else U16(given) = now;
        u32 other = U32(0x800ac76c + n * 8);
        if (second) U16(other + 2) = now; else { U16(other) = now; given = other; }
    }
    if (!hero_waits && !busy && p->action != 0x502) {           // the special moves of his character
        addr starts = U32(U32((down == 1 ? 0x800aebf8 : 0x800aeef8) + n * 4) + self->me->chr * 4);
        if (starts) guest<>(starts, given);
    }
    leave();
}
static void press(u16 n, u32 list, bool second = false) {
    if (game_mode == MENU) not_in_menu();
    button(n, table<u32>(list), second, 1);
}
static void release(u16 n, bool second = false) {
    button(n, table<u32>(second ? HIS_RELEASED : RELEASED), second, 0);
}

PORT(80031660) void not_in_menu(void) { leave(); }
PORT(80031b50) void no_button(void) { leave(); }
PORT(80032060) void no_button_2(void) { leave(); }
PORT(800321fc) void no_button_3(void) { leave(); }
PORT(800322f4) void run_released(void) { leave(); }
PORT(8003237c) void turn_released(void) { leave(); }

PORT(80031920) void high_punch_pressed(void) { press(HIGH_PUNCH, PRESSED); leave(); }
PORT(80031978) void low_punch_pressed(void) { press(LOW_PUNCH, PRESSED); leave(); }
PORT(800319d0) void block_pressed(void) { press(BLOCK, PRESSED); leave(); }
PORT(80031a28) void high_kick_pressed(void) { press(HIGH_KICK, PRESSED); leave(); }
PORT(80031a80) void low_kick_pressed(void) { press(LOW_KICK, PRESSED); leave(); }
PORT(80031ad8) void use_pressed(void) { press(USE, PRESSED); leave(); }
PORT(800322a4) void run_pressed(void) { press(RUN, PRESSED); }
PORT(80032320) void turn_pressed(void) {
    if (game_mode == MENU) not_in_menu();
    turns_asked++;
    press(TURN, PRESSED);
}
PORT(80031f20) void up_pressed(void) { press(UP_, MOVED); }
PORT(80031fc0) void down_pressed(void) { press(DOWN_, MOVED); }
PORT(80032010) void left_pressed(void) { press(LEFT_, MOVED); }
PORT(80031f70) void right_pressed(void) { press(RIGHT_, MOVED); }

PORT(80031680) void high_punch_released(void) { release(HIGH_PUNCH); leave(); }
PORT(800316b8) void low_punch_released(void) { release(LOW_PUNCH); leave(); }
PORT(800316f0) void block_released(void) { release(BLOCK); leave(); }
PORT(80031728) void high_kick_released(void) { release(HIGH_KICK); leave(); }
PORT(80031760) void low_kick_released(void) { release(LOW_KICK); leave(); }
PORT(80031798) void use_released(void) { release(USE); leave(); }

// The second pad. Its makers also moved the camera with it.
GLOBAL(u16, camera_lean, 0x800d766a);
GLOBAL(s32, second_choice, 0x800d76c8);
PORT(80031b70) void his_high_punch_pressed(void) { press(HIGH_PUNCH, HIS_PRESSED, true); leave(); }
PORT(80031bc8) void his_low_punch_pressed(void) { camera_lean += 12; press(LOW_PUNCH, HIS_PRESSED, true); leave(); }
PORT(80031c30) void his_block_pressed(void) { view->t[2] += 8; press(BLOCK, HIS_PRESSED, true); leave(); }
PORT(80031ca0) void his_high_kick_pressed(void) { press(HIGH_KICK, HIS_PRESSED, true); leave(); }
PORT(80031cf8) void his_low_kick_pressed(void) { camera_lean -= 12; press(LOW_KICK, HIS_PRESSED, true); leave(); }
PORT(80031d60) void his_use_pressed(void) { view->t[2] -= 8; press(USE, HIS_PRESSED, true); leave(); }
PORT(80032080) void his_up_pressed(void) {
    if (--second_choice < 0) second_choice = 0;
    press(UP_, HE_MOVED, true);
}
PORT(8003213c) void his_down_pressed(void) {
    if (++second_choice > 9) second_choice = 9;
    press(DOWN_, HE_MOVED, true);
}
PORT(800321ac) void his_left_pressed(void) { press(LEFT_, HE_MOVED, true); }
PORT(800320ec) void his_right_pressed(void) { press(RIGHT_, HE_MOVED, true); }
PORT(800317d0) void his_high_punch_released(void) { release(HIGH_PUNCH, true); leave(); }
PORT(80031808) void his_low_punch_released(void) { release(LOW_PUNCH, true); leave(); }
PORT(80031840) void his_block_released(void) { release(BLOCK, true); leave(); }
PORT(80031878) void his_high_kick_released(void) { release(HIGH_KICK, true); leave(); }
PORT(800318b0) void his_low_kick_released(void) { release(LOW_KICK, true); leave(); }
PORT(800318e8) void his_use_released(void) { release(USE, true); leave(); }

// ---- select and start ------------------------------------------------------------------------------------------------
PORT(80031dd0) void select_pressed(void) {                      // his things: only while he crouches or hangs
    if (game_mode != PLAY) leave();
    if (!(pad_now & 0x800) && level != -1 && stage > 0 && hero) {
        u16 now_at = hero->action;
        if (now_at == doing::CROUCHES || now_at == 0x303 || now_at == 0x30f || hero->on_rope) spawn(0x100, look_at_things);
    }
    leave();
}
PORT(80031e98) void start_pressed(void) {
    if (show_loading) leave();
    if (game_mode == PLAY) {
        pause_state = 3;
        spawn(0x400, pause_menu);
    } else if (game_mode == CHOOSE_LEVEL) {
        S32(0x800d76b4) = 1;
        level = S32(0x800d8150);
        spawn(0x15, take_level);
    }
    leave();
}
GLOBAL(s16, pad_is_gone, 0x800d7e7c);
PORT(8003221c) void start_released(void) {
    if (pause_state == 1) {
        game_mode = PLAY;
        let_all_go_on(1);
        pause_state = 0;
        pad_is_gone = 0;
    }
    leave();
}
PORT(8003226c) void his_start_released(void) {
    if (pause_state == 2) pause_state = 0;
    leave();
}

// ---- the pause menu ------------------------------------------------------------------------------------------------------
static void in_the_middle(u32 text, s32 y) {
    const u8 *line = table<u8>(text);
    print_thin(line, 160 - thin_width(line, 2) / 2, y, 2, 0x800bdde0);
}
PORT(80032fd4) void pause_menu(void) {
    enum { START = 0x800, SELECT = 0x100, UP = 0x1000, DOWN = 0x4000, CHOOSE = 0x80 };
    enum { ONLY_PAUSED, GO_ON_OR_QUIT, REALLY };
    bool last_fight = level == 9 && stage >= 8;
    u16 move_sound = last_fight ? U16(0x800adadc) : U16(0x800adac8 + level * 2);
    u16 choose_sound = last_fight ? U16(0x800adaf4) : U16(0x800adae0 + level * 2);
    u16 was = game_mode;
    game_mode = PAUSED;
    let_all_rest(1, 3);
    s32 page = ONLY_PAUSED, line = 0;
    for (u32 before = ~0u;; before = pad_now, sleep(1)) {
        auto pressed = [&](u32 button) { return pad_now & button && !(before & button); };
        if (pressed(START)) {
            pause_state = 1;
            game_mode = was;
            leave();
        }
        if (pressed(SELECT)) { play_number(choose_sound); page = GO_ON_OR_QUIT; }
        if (page == ONLY_PAUSED) {
            in_the_middle(0x800d77fc, 100);
            if (pad_is_gone == 1) in_the_middle(0x800138a8, 130);
            continue;
        }
        bool sure = page == REALLY;
        if (sure) {
            in_the_middle(0x800d780c, 100);
            in_the_middle(0x800d7814, 120);
            in_the_middle(0x800d7818, 135);
        } else {
            in_the_middle(0x800138c0, 100);
            in_the_middle(0x800d7804, 115);
        }
        in_the_middle(0x800138cc, 210);
        if (pressed(UP)) { play_number(move_sound); if (line > 0) line--; }
        if (pressed(DOWN)) { play_number(move_sound); if (line <= 0) line++; }
        if (pressed(CHOOSE)) {
            play_number(choose_sound);
            if (!sure) page = line ? REALLY : ONLY_PAUSED;
            else if (line) page = GO_ON_OR_QUIT;
            else {
                game_mode = QUITTING;
                kill_all(0, 0);
                drop_objects();
                sleep(4);
                spawn(0x15, back_to_menu);
                pause_state = 0;
                leave();
            }
        }
        if (sure) cursor(145, line ? 134 : 119, 30, 10);
        else if (line) cursor(140, 114, 40, 10);
        else cursor(125, 99, 70, 10);
    }
}
