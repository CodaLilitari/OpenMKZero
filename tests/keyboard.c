/* Exercise the SDL queue and the cartridge front end on a dummy display. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "keymap.h"
#include "r43_sdl.h"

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

static void cart_key(r43_sdl *screen, SDL_Scancode physical, Uint32 type, Uint32 expected) {
    SDL_Event e = {0};
    e.type = type;
    e.key.scancode = physical;
    e.key.down = type == SDL_EVENT_KEY_DOWN;
    SDL_PushEvent(&e);
    if (!r43_sdl_poll(screen) || r43_sdl_buttons(screen) != (expected << 16)) {
        fprintf(stderr, "N64 scancode %d, event %u: expected %04x, received %04x\n",
                physical, type, expected, r43_sdl_buttons(screen) >> 16);
        exit(7);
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
    r43_sdl *screen = r43_sdl_open("Keyboard test", 320, 240, true);
    if (!screen) {
        fprintf(stderr, "%s\n", r43_sdl_error());
        return 8;
    }
    cart_key(screen, SDL_SCANCODE_UP, SDL_EVENT_KEY_DOWN, 0);       /* no longer bound */
    cart_key(screen, SDL_SCANCODE_W, SDL_EVENT_KEY_DOWN, 0x0800);   /* D-pad up */
    cart_key(screen, SDL_SCANCODE_X, SDL_EVENT_KEY_DOWN, 0x8800);   /* up + A */
    cart_key(screen, SDL_SCANCODE_W, SDL_EVENT_KEY_UP,   0x8000);   /* A stays held */
    cart_key(screen, SDL_SCANCODE_X, SDL_EVENT_KEY_UP,   0);
    cart_key(screen, SDL_SCANCODE_Z, SDL_EVENT_KEY_DOWN, 0x4000);   /* B */
    cart_key(screen, SDL_SCANCODE_Z, SDL_EVENT_KEY_UP,   0);
    r43_sdl_close(screen);
    SDL_Quit();
    puts("fine");
    return 0;
}
