/* When a picture is shown, and when the next one is begun. Included by the window's front end (play.c) in the external build.
 *
 * The console showed 59.81 pictures a second and a screen shows 60 or 120, so now and then one of them stays for a refresh too
 * long. So does one that took longer to draw than the one before it. With --option pace=screen
 *   - the game goes as fast as the screen if that differs by less than 1% (60, 120 or 240 refreshes, or 59.94), and so does the sound;
 *   - the native player can draw as many pictures as a fast screen has refreshes (port/picture.cpp asks here how many, and when);
 *   - a picture is handed over in the middle between two refreshes, or 3 ms before one where that is earlier. If it is ready sooner, it waits;
 *   - the game goes on as late as possible, with the buttons that are held then.
 * Where the system does not say when the screen refreshes, the pictures come evenly at the console's rate or a multiple of it. */
#ifndef MKZ_PACE_H
#define MKZ_PACE_H
#include <math.h>
#include <string.h>

/* ---- the arithmetic. All times are in nanoseconds (tests/pace.c) */
#define MKZ_MS 1e6
typedef struct {
    double game, step;                            /* from one vertical blank of the console's to the next, and from one here to the next */
    double due;                                   /* the next blank. The last picture before it is handed over then, others in equal steps before */
    int fits, refreshes, pictures;                /* whether the game goes with the screen, the refreshes until then, and the pictures */
    double went_on, allow;                        /* when the game went on after the last blank, and how long before the next one it does */
    int nothing_yet;                              /* no picture since */
    double trouble; int rest, rests;              /* too little time for the pictures in between, so there are none for so many blanks */
    unsigned left_out;
} mkz_pacer;

static double mkz_between(double low, double x, double high) { return x < low ? low : x > high ? high : x; }

static void mkz_pacer_start(mkz_pacer *p, double game, double now) {
    memset(p, 0, sizeof *p);
    p->game = p->step = game;
    p->due = p->went_on = now;
    p->allow = game / 2;
    p->refreshes = p->pictures = p->nothing_yet = 1;
}
/* How many pictures to draw until the next blank, for a player who can draw this many. Each of them stays for as many refreshes as the others. */
static int mkz_pacer_pictures(mkz_pacer *p, int most) {
    int n = p->rest || most < 1 ? 1 : most < p->refreshes ? most : p->refreshes;
    while (p->refreshes % n) n--;
    return p->pictures = n;
}
static double mkz_pacer_due(const mkz_pacer *p, int n) { return p->due - (p->pictures - n) * p->step / p->pictures; }
/* Whether to begin the n-th of them, one in between. If it is often too late for that, there are none for ten seconds, then for twenty and so on. */
static int mkz_pacer_time_for(mkz_pacer *p, double now, int n) {
    double one = 1.0 / (p->pictures - 1);
    if (now < mkz_pacer_due(p, n)) {
        p->trouble = fmax(0, p->trouble - .05 * one);
        return 1;
    }
    p->left_out++;
    if ((p->trouble += one) > 10) {
        p->rest = 600 << p->rests;
        p->rests += p->rests < 10;
        p->trouble = 0;
    }
    return 0;
}
/* The n-th picture is ready. Returns when to hand it over. */
static double mkz_pacer_ready(mkz_pacer *p, double now, int n) {
    if (p->nothing_yet) {                         /* for the first one the game has had its turn. A slow one is remembered for a while */
        double needs = now - p->went_on + p->due - mkz_pacer_due(p, 1) + 1 * MKZ_MS;
        p->allow = mkz_between(1.5 * MKZ_MS, fmax(needs, p->allow - .01 * MKZ_MS), p->step);
        p->nothing_yet = 0;
    }
    if (now > p->due + 250 * MKZ_MS) p->due = now;                                                             /* too late to catch up */
    return mkz_pacer_due(p, n);
}
/* The blank has come. The screen has a refresh every `period`, one of them at `refresh`. Either is 0 if nobody knows. Returns when the game is to go on. */
static double mkz_pacer_next(mkz_pacer *p, double period, double refresh) {
    double exact = period > 0 ? p->game / period : 1, times = floor(exact + .5);
    p->fits = refresh > 0 && period > 0 && times > 0 && fabs(times / exact - 1) < .01;
    p->refreshes = p->fits ? (int)times : (int)fmax(exact + .02, 1);
    p->step = p->fits ? times * period : p->game;
    p->due += p->step;
    if (p->fits) {
        double good = refresh - fmax(period / 2, fmin(3 * MKZ_MS, period * .75));
        p->due = good + floor((p->due - good) / period + .5) * period;
    }
    p->pictures = p->nothing_yet = 1;
    if (p->rest) p->rest--;
    return p->due - p->allow;
}
/* How fast to play the sound. When the game begins a picture, so much of it should be waiting that the device can be served before the game has
 * made the sound that belongs to the picture: with less there are gaps, and more comes later than its picture. At most 0.5% faster or 0.2% slower.
 * A device whose clock is right needs a hundredth of that. */
typedef struct { double at_once, wanted, usual; } mkz_queue;                                    /* in samples. at_once: what the device takes */
static double mkz_queue_speed(mkz_queue *q, double waiting, double allow) {
    q->wanted = q->at_once + allow * 44100 / 1e9;
    q->usual += (waiting - q->usual) / 64;
    return 1 + mkz_between(-.002, .002 * (q->usual / q->wanted - 1), .005);
}

/* ---- the screen's clock */
#ifndef MKZ_PACE_ARITHMETIC
#include "../hooks.h"
static SDL_AtomicInt mkz_screen_rate;             /* what the window's screen says of itself, in thousandths a second */
static double mkz_pretended;                      /* OPENMKZERO_REFRESH=144: it is taken for one with so many refreshes a second */
#ifdef _WIN32
static long (__stdcall *mkz_ask_screen)(void *window, void *answer);
#endif
/* The time between two refreshes, and that of one of them, by SDL_GetTicksNS. Returns 0 if the system does not say. */
int mkz_screen_clock(double *period, double *refresh) {
    if (mkz_pretended > 0) {
        *period = 1e9 / mkz_pretended;
        *refresh = floor((double)SDL_GetTicksNS() / *period) * *period;
        return 1;
    }
#ifdef _WIN32
    enum { SIZE = 292, PERIOD = 12, REFRESH = 28 };                                    /* DWM_TIMING_INFO */
    uint8_t answer[SIZE] = {0};
    uint32_t size = SIZE;
    uint64_t each, at;
    memcpy(answer, &size, sizeof size);
    uint64_t count = SDL_GetPerformanceCounter(), now = SDL_GetTicksNS();
    if (!mkz_ask_screen || mkz_ask_screen(NULL, answer)) return 0;
    memcpy(&each, answer + PERIOD, sizeof each);
    memcpy(&at, answer + REFRESH, sizeof at);
    double unit = 1e9 / (double)SDL_GetPerformanceFrequency(), rate = SDL_GetAtomicInt(&mkz_screen_rate) / 1000.0;
    *period = (double)each * unit;
    *refresh = (double)now + (double)(int64_t)(at - count) * unit;
    return *period > 2 * MKZ_MS && *period < 50 * MKZ_MS && fabs(*refresh - (double)now) < 1000 * MKZ_MS &&
           (rate <= 0 || fabs(*period * rate / 1e9 - 1) < .02);                        /* it may speak of another screen */
#else
    (void)period; (void)refresh;
    return 0;
#endif
}

/* ---- the player's side. The game's thread is here but for mkz_pace_begin and mkz_look_at_screen */
static struct { int on; mkz_pacer pictures; mkz_queue sound; int dry, rang; unsigned gaps; double speed; } mkz_pace;
struct mkz_plan mkz_plan;

static void mkz_wait_until(double when) {
    double now = (double)SDL_GetTicksNS();
    if (when > now) SDL_DelayPrecise((uint64_t)(when - now));
}
static void mkz_hand_over(int n) {
    mkz_pacer *p = &mkz_pace.pictures;
    double now = (double)SDL_GetTicksNS(), when = mkz_pacer_ready(p, now, n);
    mkz_wait_until(when);
    mkz_plan.when = p->fits ? when : 0;
    mkz_plan.ready = now - when;
    psx_gpu_hw_submit_frame(gpu_hw);
}
/* For the player that draws more pictures than the console did */
static int mkz_pace_pictures(int most) { return mkz_pace.pictures.game ? mkz_pacer_pictures(&mkz_pace.pictures, most) : 1; }
static int mkz_pace_time_for(int n) { return mkz_pacer_time_for(&mkz_pace.pictures, (double)SDL_GetTicksNS(), n); }

static int mkz_one_picture(int most) { (void)most; return 1; }

static void mkz_look_at_screen(SDL_Window *window) {
    static uint64_t last;
    uint64_t now = SDL_GetTicksNS();
    if (last && now - last < 1000 * SDL_NS_PER_MS) return;
    last = now;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    SDL_SetAtomicInt(&mkz_screen_rate, mode ? (int)(mode->refresh_rate * 1000) : 0);
}
static void mkz_pace_begin(SDL_Window *window, int possible) {
    const char *pace = psx_game_option("pace"), *pretended = SDL_getenv("OPENMKZERO_REFRESH");
    mkz_pretended = pretended ? SDL_atof(pretended) : 0;
    if (pace && strcmp(pace, "console") && strcmp(pace, "screen")) psx_game_option_reject("pace");
    mkz_pace.on = possible && pace && !strcmp(pace, "screen");
    mkz_pace.speed = 1;
    mkz_clock = (struct mkz_clock){mkz_one_picture, NULL, NULL};
    if (mkz_pace.on) mkz_clock = (struct mkz_clock){mkz_pace_pictures, mkz_pace_time_for, mkz_hand_over};
#ifdef _WIN32
    SDL_SharedObject *composer = SDL_LoadObject("dwmapi.dll");
    if (composer) mkz_ask_screen = (long (__stdcall *)(void *, void *))SDL_LoadFunction(composer, "DwmGetCompositionTimingInfo");
#endif
    mkz_look_at_screen(window);
}
static void mkz_pace_blank(void) {
    mkz_pacer *p = &mkz_pace.pictures;
    if (!p->game) {
#ifdef _WIN32
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
#endif
        mkz_pacer_start(p, PSX_CYCLES_PER_FRAME * 1e9 / 33868800, (double)SDL_GetTicksNS());
    }
    mkz_hand_over(p->pictures);
    double period = 0, refresh = 0;
    if (!mkz_screen_clock(&period, &refresh)) {   /* then it only says how many there are */
        int rate = SDL_GetAtomicInt(&mkz_screen_rate);
        period = rate > 0 ? 1e12 / rate : 0;
        refresh = 0;
    }
    double go_on = mkz_pacer_next(p, period, refresh), behind = (double)SDL_GetTicksNS() - go_on;
    mkz_wait_until(go_on);
    p->went_on = (double)SDL_GetTicksNS();
    mkz_plan.behind = fmax(behind, 0);
    mkz_plan.overslept = p->went_on - go_on - mkz_plan.behind;
    if (audio && mkz_pace.sound.at_once) {
        mkz_pace.speed = p->game / p->step * mkz_queue_speed(&mkz_pace.sound, SDL_GetAudioStreamQueued(audio) / 4.0, p->allow);
        SDL_SetAudioStreamFrequencyRatio(audio, (float)mkz_pace.speed);
    }
}
/* Before a block of sound is queued. If nothing was left of the last ones, the device has played silence: some more of it now, and it does not
 * happen again with the next block. */
static void mkz_sound_comes(void) {
    enum { LITTLE = 64 * 4 };                     /* two blocks. The device's converter leaves a few samples */
    static const int16_t silence[2 * 4096];
    int was = mkz_pace.dry;
    mkz_pace.dry = SDL_GetAudioStreamQueued(audio) < LITTLE;
    if (!mkz_pace.dry || was) return;
    mkz_pace.gaps += mkz_pace.rang;               /* before the first one there was nothing */
    mkz_pace.rang = 1;
    if (!mkz_pace.on) return;
    SDL_AudioSpec device;
    int at_once = 0;
    if (!SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(audio), &device, &at_once) || device.freq <= 0) return;
    mkz_pace.sound.at_once = mkz_between(441, at_once * 44100.0 / device.freq, 2048);
    mkz_pace.sound.wanted = mkz_pace.sound.usual = mkz_pace.sound.at_once + mkz_pace.pictures.allow * 44100 / 1e9;
    SDL_PutAudioStreamData(audio, silence, (int)mkz_pace.sound.wanted * 4);
}
static void mkz_pace_report(FILE *out) {
    double period = 0, refresh = 0, rate = SDL_GetAtomicInt(&mkz_screen_rate) / 1000.0;
    int known = mkz_screen_clock(&period, &refresh);
    fprintf(out, "Screen: %.2f refreshes a second%s, the game at %.2f%% of its speed", known ? 1e9 / period : rate, known ? "" : " by its own account",
            mkz_pace.on && mkz_pace.pictures.game ? 100 * mkz_pace.pictures.game / mkz_pace.pictures.step : 100.0);
    if (mkz_pace.on) fprintf(out, ", which goes on %.1f ms before the console's next vertical blank. Pictures left out for want of time: %u",
                             mkz_pace.pictures.allow / MKZ_MS, mkz_pace.pictures.left_out);
    fprintf(out, "\n");
    if (!audio) return;
    fprintf(out, "Sound: %u gaps", mkz_pace.gaps);
    if (mkz_pace.on) fprintf(out, ", played at %.3f%% of its speed, %.0f ms are waiting and %.0f should be", 100 * mkz_pace.speed,
                             mkz_pace.sound.usual / 44.1, mkz_pace.sound.wanted / 44.1);
    fprintf(out, "\n");
}
#endif
#endif
