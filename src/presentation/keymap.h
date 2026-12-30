/* Per-launch keyboard preferences. Both SDL front ends consume scancodes from
 * events. Translate those before either player sees presses, taps or releases.
 * Pad input, recorded routes and the game's own control settings are untouched. */
#pragma once
#include <SDL3/SDL.h>

static bool SDLCALL mkz_key_event(void *userdata, SDL_Event *event) {
    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) {
        const SDL_Scancode *map = (const SDL_Scancode *)userdata;
        unsigned code = event->key.scancode;
        if (code >= SDL_SCANCODE_COUNT || !map[code]) return false;
        event->key.scancode = map[code];
    }
    return true;
}

static int mkz_key_code(const char **text) {
    int code = 0;
    while (**text >= '0' && **text <= '9') {
        code = code * 10 + *(*text)++ - '0';
        if (code >= SDL_SCANCODE_COUNT) return 0;
    }
    /* Keep Escape, Tab, function keys and system shortcuts with the player. */
    if (code == SDL_SCANCODE_ESCAPE || code == SDL_SCANCODE_TAB) return 0;
    return ((code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_SLASH) ||
            (code >= SDL_SCANCODE_INSERT && code <= SDL_SCANCODE_KP_PERIOD) ||
            code == SDL_SCANCODE_LCTRL || code == SDL_SCANCODE_RCTRL ||
            code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT) ? code : 0;
}

/* OPENMKZERO_KEYS lists changed positions as default=physical SDL scancodes.
 * Validate both sides before installing the filter. A swap must work in either order. */
static bool mkz_keymap(const char *text) {
    static SDL_Scancode map[SDL_SCANCODE_COUNT];
    bool moved[SDL_SCANCODE_COUNT] = {false};
    if (!text || !*text) return true;
    SDL_zeroa(map);
    for (;;) {
        int original = mkz_key_code(&text);
        if (!original || moved[original] || *text != '=') return false;
        ++text;
        int physical = mkz_key_code(&text);
        if (!physical || map[physical]) return false;
        moved[original] = true;
        map[physical] = (SDL_Scancode)original;
        if (!*text) break;
        if (*text++ != ',') return false;
    }
    for (int i = 0; i < SDL_SCANCODE_COUNT; ++i)
        if (!map[i] && !moved[i]) map[i] = (SDL_Scancode)i;
    SDL_SetEventFilter(mkz_key_event, map);
    return true;
}
