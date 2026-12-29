// OpenMKZero port: a helping hand for whoever wants one.
//
//     --option turning=button    only the turn button turns him, as on the console (the default)
//     --option turning=helped    he also turns by himself when he is sent the way he does not look
//
// On the console he walks backwards then. With the help he still takes a step back first, and turns when the direction is held on; at once
// if he is to run. He goes on backing away from whoever stands before him, and the beginnings of special moves are left alone.
// The help presses the turn button for the player. Nothing else in the game knows of it.
#include "play.h"

extern "C" const char *psx_game_option(const char *name);
extern "C" void psx_game_option_reject(const char *name);

enum : u16 { TURN = 1, RUN = 4, RIGHT = 0x2000, LEFT = 0x8000 };
static bool turns;

static bool stands_before_him(const proc *p) {
    enum { NEAR = 240, HIGH = 90 };
    if (!p || !p->health || !p->me) return false;
    s32 away = (p->me->x - hero_obj->x) >> 8, up = (p->me->y - hero_obj->y) >> 8;
    if (hero_obj->flags & MIRRORED) away = -away;
    return away >= 0 && away < NEAR && up > -HIGH && up < HIGH;
}
static bool somebody_before_him(void) {
    return stands_before_him(find_process(2, 0xffff)) || stands_before_him(find_process(3, 0xffff)) || (last_foe && stands_before_him(last_foe));
}
static bool may_turn(void) {                                    // standing or walking, and nothing holds him
    u16 a = hero->action;
    return (a == 0x303 || a == 0x305 || a == 0x307 || a == 0x30e) && !hero->on_rope && hero_may.at == MAY_STANDING;
}
u16 helped_buttons(u16 pad) {                                   // sixty times a second
    enum { STEP_BACK = 8, AT_ONCE = 2, MOVE_IS_OVER = 14, PRESS = 2, TRY_AGAIN = 30 };
    static s32 held, quiet;                                     // frames: the way back is held, and nothing else was pressed
    quiet = pad & ~(LEFT | RIGHT | RUN) ? 0 : quiet + 1;
    if (!turns || game_mode != IN_PLAY || !hero || !hero_obj || hero_waits || busy || pause_state) { held = 0; return pad; }
    u16 back = hero_obj->flags & MIRRORED ? RIGHT : LEFT;
    if ((pad & (LEFT | RIGHT)) != back || !may_turn() || somebody_before_him()) { held = 0; return pad; }
    held++;
    s32 over = held - (pad & RUN ? AT_ONCE : STEP_BACK);
    if (over < 0) return pad;
    if (quiet < MOVE_IS_OVER) { held--; return pad; }
    if (over >= TRY_AGAIN) held = 0;
    return over < PRESS ? pad | TURN : pad;
}
void begin_helps(void) {
    const char *how = psx_game_option("turning");
    if (how && !(turns = !strcmp(how, "helped")) && strcmp(how, "button")) psx_game_option_reject("turning");
}
