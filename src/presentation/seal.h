/* The icon of the game's window: the seal of the launcher (Ice.Seal in launcher/Ice.cs), drawn here so that no picture has to be kept. */
#ifndef MKZ_SEAL_H
#define MKZ_SEAL_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/* The guardian coiled into a Z, and his eye. A seal's radius is 50. Curves have four points, lines two; the figures are closed. */
static const struct { signed char points, at[8]; } mkz_guardian[] = {
    {4, {-22, -15, -17, -17, -27, -25, -19, -29}}, {4, {-19, -29, -15, -30, -14, -25, -7, -26}}, {4, {-7, -26, -12, -30, -13, -34, -13, -36}},
    {4, {-13, -36, -5, -29, 1, -33, 8, -24}}, {2, {8, -24, 15, -25}}, {2, {15, -25, 13, -21}}, {2, {13, -21, 26, -15}},
    {4, {26, -15, 34, -16, 29, -9, 25, -5}}, {2, {25, -5, 21, -10}}, {2, {21, -10, 20, -6}}, {4, {20, -6, 10, -20, 1, -15, 9, -10}},
    {2, {9, -10, 20, -3}}, {4, {20, -3, 13, 1, 4, -8, 0, 0}}, {2, {0, 0, -15, 17}}, {4, {-15, 17, 0, 13, 23, 29, 31, 5}},
    {4, {31, 5, 29, 29, 15, 34, 0, 31}}, {4, {0, 31, -9, 30, -16, 24, -26, 27}}, {2, {-26, 27, -8, 1}}, {2, {-8, 1, -16, 4}},
    {4, {-16, 4, -15, -3, -10, -6, -7, -13}}, {4, {-7, -13, -17, -9, -25, -9, -31, -6}}, {2, {-31, -6, -22, -15}},
    {2, {-3, -24, 9, -20}}, {4, {9, -20, 6, -15, 2, -19, -3, -24}},
};

static int mkz_left_first(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}
/* Where his outline crosses the line at this height, from left to right */
static int mkz_crossings(float height, float *x, int most) {
    enum { PIECES = 12 };
    int n = 0;
    for (unsigned i = 0; i < sizeof mkz_guardian / sizeof *mkz_guardian; i++) {
        const signed char *p = mkz_guardian[i].at;
        int pieces = mkz_guardian[i].points == 4 ? PIECES : 1;
        float ax = p[0], ay = p[1];
        for (int k = 1; k <= pieces; k++) {
            float t = (float)k / pieces, s = 1 - t, bx, by;
            if (pieces == 1) { bx = p[2]; by = p[3]; }
            else {
                bx = s * s * s * p[0] + 3 * s * s * t * p[2] + 3 * s * t * t * p[4] + t * t * t * p[6];
                by = s * s * s * p[1] + 3 * s * s * t * p[3] + 3 * s * t * t * p[5] + t * t * t * p[7];
            }
            if ((ay <= height) != (by <= height) && n < most) x[n++] = ax + (height - ay) / (by - ay) * (bx - ax);
            ax = bx;
            ay = by;
        }
    }
    qsort(x, (size_t)n, sizeof *x, mkz_left_first);
    return n;
}
/* A color of a row of them, one below the other */
static void mkz_shade(const uint32_t *stops, int count, float where, float *rgb) {
    where = where < 0 ? 0 : where > 1 ? 1 : where;
    int i = (int)(where * (count - 1));
    if (i > count - 2) i = count - 2;
    float part = where * (count - 1) - i;
    for (int c = 0; c < 3; c++) {
        int shift = 16 - 8 * c;
        rgb[c] = (1 - part) * (stops[i] >> shift & 255) + part * (stops[i + 1] >> shift & 255);
    }
}
/* rgba: size * size * 4 bytes */
static void mkz_draw_seal(uint8_t *rgba, int size) {
    static const uint32_t ring[] = {0xf7ffff, 0x84baec, 0x3b4b80, 0x707bbe, 0xc3deff}, enamel[] = {0x1f3676, 0x050720, 0x242e70},
                          ice[] = {0xffffff, 0x85cdff, 0x747fea}, line[] = {0x899cd8, 0x899cd8}, stone[] = {0xbbd5ff, 0xbbd5ff}, edge[] = {0x05081c, 0x05081c};
    enum { FINE = 4, MOST = 32 };
    for (int y = 0; y < size; y++) {
        float across[FINE][MOST];
        int n[FINE];
        for (int j = 0; j < FINE; j++) n[j] = mkz_crossings(((y + (j + .5f) / FINE) / size - .5f) * 100, across[j], MOST);
        for (int x = 0; x < size; x++) {
            float sum[3] = {0}, covered = 0;
            for (int j = 0; j < FINE; j++) for (int i = 0; i < FINE; i++) {
                float u = ((x + (i + .5f) / FINE) / size - .5f) * 100, v = ((y + (j + .5f) / FINE) / size - .5f) * 100, r = sqrtf(u * u + v * v), rgb[3];
                if (r > 50) continue;
                int inside = 0;
                while (inside < n[j] && across[j][inside] < u) inside++;
                if (inside & 1) mkz_shade(ice, 3, (v + 38) / 76, rgb);
                else if (fabsf(fabsf(u) - 36) / 3 + fabsf(v) / 4 < 1) mkz_shade(stone, 2, 0, rgb);
                else if (fabsf(r - 47) < 2.4f) mkz_shade(ring, 5, (v + 51) / 102, rgb);
                else if (fabsf(r - 41) < .7f) mkz_shade(line, 2, 0, rgb);
                else if (r < 42) mkz_shade(enamel, 3, (v + 45) / 90, rgb);
                else mkz_shade(edge, 2, 0, rgb);
                for (int c = 0; c < 3; c++) sum[c] += rgb[c];
                covered++;
            }
            uint8_t *to = rgba + 4 * (y * size + x);
            for (int c = 0; c < 3; c++) to[c] = (uint8_t)(covered ? sum[c] / covered + .5f : 0);
            to[3] = (uint8_t)(covered * 255 / (FINE * FINE) + .5f);
        }
    }
}
#endif
