/* Checks when src/presentation/pace.h shows the pictures, without a window. Prints "fine", or what went wrong. */
#include <stdint.h>
#include <stdio.h>
#define MKZ_PACE_ARITHMETIC
#include "devices.h"
#include "pace.h"

static int wrong;
#define CHECK(what, ...) do { if (!(what)) { wrong = 1; printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { double speed; unsigned pictures, planned, late, uneven, left_out, rests; } result;

enum { NOTHING, HOW_OFTEN, WHEN };                /* what the system says of the refreshes */
/* So many vertical blanks of the console's on a screen with `rate` refreshes a second. A turn of the game takes `turn` ms or up to half as much more,
 * and each picture `draw` ms, up to `most` of them a blank. One turn of each 700 takes 60 ms: what comes right after it does not count. */
static result play(double rate, int told, unsigned blanks, int most, double turn, double draw) {
    enum { SLOW = 700 };
    const double game = PSX_CYCLES_PER_FRAME * 1e9 / 33868800, period = 1e9 / rate;
    double now = 100 * MKZ_MS, seen = 0, first = now, usual = 0;
    result r = {0};
    uint32_t dice = 1;
    mkz_pacer p;
    mkz_pacer_start(&p, game, now);
    for (unsigned n = 0; n < blanks; n++) {
        dice = dice * 1664525 + 1013904223;
        double more = 1 + (dice >> 16) % 500 / 1000.0, jitter = ((dice >> 8) % 200 / 100.0 - 1) * .1 * MKZ_MS;     /* the system is not exact either */
        int counts = n > 20 && n % SLOW > 20 && n % SLOW < SLOW - 1;
        now += (n % SLOW == SLOW - 1 ? 60 : turn * more) * MKZ_MS;
        for (int each = mkz_pacer_pictures(&p, most), k = 1; k <= each; k++) {
            if (k < each && !mkz_pacer_time_for(&p, now, k)) { r.uneven += counts; continue; }
            now += draw * more * MKZ_MS;
            double due = mkz_pacer_ready(&p, now, k), stays = p.fits ? p.refreshes / each : 0;
            now = fmax(now, due);
            double shown = ceil((now + .3 * MKZ_MS) / period);                  /* the refresh that shows it first */
            r.pictures++;
            r.planned += p.fits != 0;
            r.late += counts && p.fits && !(shown * period > due && shown * period < due + period);
            r.uneven += counts && shown - seen != usual;
            seen = shown;
            usual = stays;
        }
        now = fmax(now, mkz_pacer_next(&p, told ? period : 0, told == WHEN ? floor(now / period) * period + jitter : 0));
        p.went_on = now;
    }
    r.speed = blanks * game / (now - first);
    r.left_out = p.left_out;
    r.rests = (unsigned)p.rests;
    return r;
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
    static const struct { double rate; int most, pictures; double speed; } fits[] = {       /* pictures: for each blank after the first */
        {60, 1, 1, 1.0029}, {59.94, 4, 1, 1.0019}, {120, 1, 1, 1.0029}, {120, 4, 2, 1.0029}, {119.88, 4, 2, 1.0019}, {180, 2, 1, 1.0029}, {180, 4, 3, 1.0029},
        {240, 2, 2, 1.0029}, {240, 4, 4, 1.0029}, {360, 4, 3, 1.0029}};
    for (unsigned n = 0; n < sizeof fits / sizeof *fits; n++) {
        double rate = fits[n].rate;
        result r = play(rate, WHEN, 20000, fits[n].most, 1, .7);
        CHECK(r.pictures == r.planned + 1 && r.pictures + r.left_out == 1 + 19999u * (unsigned)fits[n].pictures && r.left_out < 28 * 13 && !r.rests,
              "%.2f refreshes: %u pictures, %u left out, %u rests", rate, r.pictures, r.left_out, r.rests);
        CHECK(!r.late && !r.uneven, "%.2f refreshes: %u pictures are late and %u stay too long or not long enough", rate, r.late, r.uneven);
        CHECK(fabs(r.speed - fits[n].speed) < .0004, "%.2f refreshes: the game is %.4f times as fast", rate, r.speed);
    }
    static const struct { double rate; int pictures; } others[] = {{50, 1}, {75, 1}, {100, 1}, {144, 2}, {165, 2}, {200, 3}};
    for (unsigned n = 0; n < 2 * sizeof others / sizeof *others; n++) {
        double rate = others[n / 2].rate;
        result r = play(rate, n % 2 ? HOW_OFTEN : WHEN, 20000, 4, 1, .7);
        CHECK(!r.planned && r.pictures + r.left_out == 1 + 19999u * (unsigned)others[n / 2].pictures && r.left_out < 28 * 13,
              "%.2f refreshes: %u pictures, %u left out", rate, r.pictures, r.left_out);
        CHECK(fabs(r.speed - 1) < .0003, "%.2f refreshes: the game is %.4f times as fast", rate, r.speed);
    }
    result r = play(120, HOW_OFTEN, 20000, 4, 1, .7);
    CHECK(r.pictures + r.left_out == 39999 && fabs(r.speed - 1) < .0003, "120 refreshes, nobody knows when: %u pictures, the game is %.4f times as fast", r.pictures, r.speed);
    r = play(60, NOTHING, 20000, 4, 2, 2);
    CHECK(r.pictures == 20000 && fabs(r.speed - 1) < .0003, "without the screen's clock there are %u pictures, and the game is %.4f times as fast", r.pictures, r.speed);
    r = play(120, WHEN, 20000, 4, 1, 9);                                           /* a slow computer keeps the game's speed, and gives the pictures in between up */
    CHECK(fabs(r.speed - 1.0029) < .0004 && r.rests > 2 && r.left_out < 200, "a slow computer: the game is %.4f times as fast, %u pictures left out, %u rests", r.speed, r.left_out, r.rests);

    mkz_pacer p;                                                                /* a second lost is lost, a tenth is caught up with */
    mkz_pacer_start(&p, 16 * MKZ_MS, 0);
    CHECK(mkz_pacer_ready(&p, 1000 * MKZ_MS, 1) == 1000 * MKZ_MS, "it tries to catch up with a second");
    CHECK(mkz_pacer_next(&p, 0, 0) <= 1016 * MKZ_MS, "and waits");
    mkz_pacer_start(&p, 16 * MKZ_MS, 0);
    CHECK(mkz_pacer_ready(&p, 100 * MKZ_MS, 1) == 0 && mkz_pacer_next(&p, 0, 0) < 16 * MKZ_MS, "it does not catch up with a tenth");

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
