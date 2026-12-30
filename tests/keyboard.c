/* Run against SDL's event queue, with no physical keyboard, window or disc. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "keymap.h"

static void key(SDL_Scancode from, SDL_Scancode to, Uint32 type) {
    SDL_Event e = {0};
    e.type = type;
    e.key.scancode = from;
    if (!SDL_PushEvent(&e) && to != SDL_SCANCODE_UNKNOWN) exit(2);
    int received = SDL_PeepEvents(&e, 1, SDL_GETEVENT, type, type);
    if (received != (to != SDL_SCANCODE_UNKNOWN) || (received && e.key.scancode != to)) {
        fprintf(stderr, "key %d, event %u: expected %d, received %d (%d)\n", from, type, to, e.key.scancode, received);
        exit(3);
    }
}

int main(void) {
    if (!SDL_Init(SDL_INIT_EVENTS)) return 1;
    if (mkz_keymap("30=44,31=44") || mkz_keymap("30=41") || mkz_keymap("30=999") ||
        mkz_keymap("30=0") || mkz_keymap("bad") || mkz_keymap("30=44,") || mkz_keymap("30=44,30=45")) return 4;
    if (!mkz_keymap(NULL)) return 5;
    key(SDL_SCANCODE_1, SDL_SCANCODE_1, SDL_EVENT_KEY_DOWN);
    /* Move turn to Space, interchange Z and X, and move D-pad up to W. */
    if (!mkz_keymap("30=44,29=27,27=29,82=26")) return 6;
    for (int i = 0; i < 2; ++i) {
        Uint32 type = i ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
        key(SDL_SCANCODE_SPACE, SDL_SCANCODE_1, type);
        key(SDL_SCANCODE_1, SDL_SCANCODE_UNKNOWN, type);
        key(SDL_SCANCODE_Z, SDL_SCANCODE_X, type);
        key(SDL_SCANCODE_X, SDL_SCANCODE_Z, type);
        key(SDL_SCANCODE_W, SDL_SCANCODE_UP, type);
        key(SDL_SCANCODE_UP, SDL_SCANCODE_UNKNOWN, type);
        key(SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, type);
        key(SDL_SCANCODE_ESCAPE, SDL_SCANCODE_ESCAPE, type);
        key(SDL_SCANCODE_TAB, SDL_SCANCODE_TAB, type);
        key(SDL_SCANCODE_F11, SDL_SCANCODE_F11, type);
    }
    SDL_Quit();
    puts("fine");
    return 0;
}
