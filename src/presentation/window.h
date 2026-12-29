/* The window of the game: its icon and the full screen. Included by the front end (play.c) in the external build. */
#ifndef MKZ_WINDOW_H
#define MKZ_WINDOW_H
#include "seal.h"

static void mkz_give_icon(SDL_Window *window) {
    enum { SIZE = 128 };
    SDL_Surface *icon = SDL_CreateSurface(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    if (!icon) return;
    uint8_t *rgba = SDL_malloc(SIZE * SIZE * 4);
    if (rgba) {
        mkz_draw_seal(rgba, SIZE);
        for (int y = 0; y < SIZE; y++) memcpy((uint8_t *)icon->pixels + y * icon->pitch, rgba + y * SIZE * 4, SIZE * 4);
        SDL_SetWindowIcon(window, icon);
    }
    SDL_free(rgba);
    SDL_DestroySurface(icon);
}
/* A full-screen game has no use for the pointer. */
static void mkz_full_screen(SDL_Window *window, bool full) {
    SDL_SetWindowFullscreen(window, full);
    if (full) SDL_HideCursor(); else SDL_ShowCursor();
}
#endif
