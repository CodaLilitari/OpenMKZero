/* Checks when src/presentation/pace.h shows the pictures, without a window. Prints "fine", or what went wrong. */
#include <stdint.h>
#include <stdio.h>
#define MKZ_PACE_ARITHMETIC
#include "devices.h"
#include "pace.h"

static int wrong;
#define CHECK(what, ...) do { if (!(what)) { wrong = 1; printf(__VA_ARGS__); printf("\n"); } } while (0)

/* Plays `pictures` on a screen with this many refreshes a second. A picture takes 2 to 5 ms to draw, and one of each 700 takes 60.
 * Returns how many of them stay for another number of refreshes than `times`, and how fast the game went. */
static unsigned play(double rate, int told, unsigned pictures, unsigned times, double *speed) {
    enum { SLOW = 700 };
    const double game = PSX_CYCLES_PER_FRAME * 1e9 / 33868800, period = 1e9 / rate;
    double now = 5 * MKZ_MS, seen = 0, first = 0;
    unsigned uneven = 0;
    uint32_t dice = 1;
    mkz_pacer p;
    mkz_pacer_start(&p, game, now);
    for (unsigned n = 0; n < pictures; n++) {
        dice = dice * 1664525 + 1013904223;
        now += n % SLOW == SLOW - 1 ? 60 * MKZ_MS : (2 + (dice >> 16) % 3000 / 1000.0) * MKZ_MS;
        now = fmax(now, mkz_pacer_ready(&p, now));
        double shown = ceil((now + .3 * MKZ_MS) / period);                      /* the refresh that shows it first */
        if (n > 20 && n % SLOW > 20 && n % SLOW < SLOW - 1) uneven += shown - seen != times;
        seen = shown;
        if (!n) first = now;
        double jitter = ((dice >> 8) % 200 / 100.0 - 1) * .1 * MKZ_MS;          /* the system is not exact either */
        now = fmax(now, mkz_pacer_next(&p, told ? period : 0, floor(now / period) * period + jitter));
        p.began = now;
    }
    *speed = pictures * game / (now - first);
    return uneven;
}

/* Ten minutes of sound on a device that takes so many samples `every` nanoseconds. Returns how often there were not enough, but for the first second. */
static unsigned ring(double at_once, double every, double *usual, double *most) {
    const double step = 1e9 / 60, game = PSX_CYCLES_PER_FRAME * 1e9 / 33868800;
    double waiting = at_once + 200, next = every / 3, speed = 1, allow = 2 * MKZ_MS;
    mkz_queue q = {at_once, waiting, waiting};
    unsigned gaps = 0;
    uint32_t dice = 5;
    for (unsigned n = 0; n < 60 * 600; n++) {
        dice = dice * 1664525 + 1013904223;
        double begin = n * step, took = (1 + (dice >> 16) % 5000 / 1000.0) * MKZ_MS;
        allow = fmax(took + 1 * MKZ_MS, allow - .01 * MKZ_MS);
        for (int part = 0; part < 2; part++) {                                  /* the sound of a picture comes when that is drawn */
            for (; next < (part ? begin + step : begin + took); next += every) {
                double needs = at_once * speed;
                if (waiting < needs && n > 60) gaps++;
                waiting = fmax(waiting - needs, 0);
            }
            if (!part) waiting += 44100 * game / 1e9;
        }
        speed = game / step * mkz_queue_speed(&q, waiting, allow);
        *most = fmax(*most, waiting);
    }
    *usual = q.usual;
    return gaps;
}

int main(void) {
    double speed;
    static const struct { double rate; unsigned times; double speed; } fits[] = {{60, 1, 1.0029}, {59.94, 1, 1.0019}, {120, 2, 1.0029}, {119.88, 2, 1.0019}, {240, 4, 1.0029}};
    for (unsigned n = 0; n < sizeof fits / sizeof *fits; n++) {
        unsigned uneven = play(fits[n].rate, 1, 20000, fits[n].times, &speed);
        CHECK(!uneven, "%.2f refreshes: %u pictures stay too long or not long enough", fits[n].rate, uneven);
        CHECK(fabs(speed - fits[n].speed) < .0004, "%.2f refreshes: the game is %.4f times as fast", fits[n].rate, speed);
    }
    static const double others[] = {50, 75, 100, 144, 165};
    for (unsigned n = 0; n < sizeof others / sizeof *others; n++) {
        play(others[n], 1, 20000, 1, &speed);
        CHECK(fabs(speed - 1) < .0003, "%.2f refreshes: the game is %.4f times as fast", others[n], speed);
    }
    play(60, 0, 20000, 1, &speed);
    CHECK(fabs(speed - 1) < .0003, "without the screen's clock the game is %.4f times as fast", speed);

    mkz_pacer p;                                                                /* a second lost is lost, a tenth is caught up with */
    mkz_pacer_start(&p, 16 * MKZ_MS, 0);
    CHECK(mkz_pacer_ready(&p, 1000 * MKZ_MS) == 1000 * MKZ_MS, "it tries to catch up with a second");
    CHECK(mkz_pacer_next(&p, 0, 0) <= 1016 * MKZ_MS, "and waits");
    mkz_pacer_start(&p, 16 * MKZ_MS, 0);
    CHECK(mkz_pacer_ready(&p, 100 * MKZ_MS) == 0 && mkz_pacer_next(&p, 0, 0) < 16 * MKZ_MS, "it does not catch up with a tenth");

    for (int device = 0; device < 6; device++) {                                /* sound: no gaps, and none of it waits for long */
        static const double takes[] = {441, 882, 940}, clocks[] = {.9999, 1.0001};
        double at_once = takes[device / 2], every = at_once / 44100 * 1e9 / clocks[device % 2], left, longest = 0;
        unsigned gaps = ring(at_once, every, &left, &longest);
        CHECK(!gaps, "a device that takes %.0f at once finds too little %u times", at_once, gaps);
        CHECK(left < at_once + 1000, "%.0f samples wait for a device that takes %.0f at once", left, at_once);
    }
    if (!wrong) printf("fine\n");
    return wrong;
}
