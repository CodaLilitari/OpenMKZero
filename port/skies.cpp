// The sky behind a level: it turns with the camera, clouds pass, fire flickers, and there is a storm.
#include "level.h"
#include "play.h"

struct strip { u8 r, g, b, end; s32 x, y; s16 left, top; s32 how; s16 palette, texture; };      // see draw_strips
struct strips { s32 x, y, f08, f0c; strip first[1]; };
struct corner { s32 x, y; };
enum { LAYERS = 8, SKY = 0x200, STILL_LAYER = 0, CLOUDS = 3 };
GLOBAL(ptr<s32>, sky_file, 0x800d8058);                         // where each of its layers stands in the file
TABLE(corner, layers_at_first, 0x80108ba8, LAYERS);
static strips *layer(s32 n) { return at_address<strips>(U32(BACKDROP_FILE) + sky_file[n]); }

static obj *show_sky(void) {
    obj *o = new_blank();
    o->flags = SKY;
    o->file = sky_file;
    insert(o, &scene);
    return o;
}
PORT(800823e8) void only_show_sky(void) { show_sky(); leave(); }
NOT_TRIED(800822c0, it never ends)
PORT(800822c0) void keep_sky(void) {
    enum { ASIDE = 340, FAR_ENOUGH = 640 };
    obj *o = show_sky();
    const s32 *file = o->file;
    strips *still = at_address<strips>(guest_of(file) + file[STILL_LAYER]), *clouds = at_address<strips>(guest_of(file) + file[CLOUDS]);
    o->r[0] = o->g[0] = o->b[0] = 0;
    s32 home = clouds->x += ASIDE;
    for (;;) {
        if (level == TEMPLE) {                                  // clouds pass
            for (s32 n = 0; n < FAR_ENOUGH; n++) {
                still->x++;
                clouds->x--;
                sleep(8);
            }
            clouds->x = home;
            continue;
        }
        if (level == FIRE || level == ARENA) {                  // the light of a fire
            o->r[0] = o->g[0] = dice(12) - 48;
            o->b[0] = -48;
        }
        sleep(2);
    }
}
NOT_TRIED(80082afc, it never ends)
PORT(80082afc) void turn_sky(void) {
    GLOBAL(s32, new_sky, 0x800d7b2c);
    GLOBAL(s32, view_x, 0x800d76a0);
    GLOBAL(s32, view_y, 0x800d769c);
    if (new_sky) {
        for (s32 n = 0; n < LAYERS; n++) layers_at_first[n] = {layer(n)->x, layer(n)->y};
        new_sky = 0;
    }
    for (;; sleep(2)) for (s32 n = 0; n < LAYERS; n++) {
        layer(n)->x = layers_at_first[n].x + view_x;
        layer(n)->y = layers_at_first[n].y + view_y;
    }
}

// ---- the storm: lightning far away, near, and so near that the whole picture is white ------------------------------------
enum { THUNDER = 0x8013c708 };
static void thunder(s32 n) { play_kept_sound(n, 13, 0, table<request>(THUNDER)); }
static void light(strip *s, u8 r, u8 g, u8 b) { s->r = r; s->g = g; s->b = b; }
static void darker(strip *s, u8 by) { s->r -= by; s->g -= by; s->b -= by; }
static void wait_a_while(void) { sleep(dice(2) << 6); }

static void far_lightning(strip *s) {
    enum { GLIMMER = 0x50, AWAY = 0x400 };
    const strip was = *s;
    wait_a_while();
    light(s, GLIMMER, GLIMMER, GLIMMER);
    s->x = dice(0x17c) - 32;
    s->y = dice(32) + 56;
    s32 by = 0x200;
    for (s32 left = dice(20) + 39; left != -1; left--) {        // it goes out now and then
        if (dice(16) >= 15 || by < 0) {
            thunder((dice(15) & 1) | 100);
            s->x += by;
            by = -by;
        }
        darker(s, 1);
        sleep(2);
    }
    light(s, was.r, was.g, was.b);
    s->x += AWAY;
}
static void near_lightning(strip *all) {
    enum { AWAY = 0x200 };
    strip *s = &all[2];
    const strip was = *s;
    wait_a_while();
    s->x = dice(0x17c) - 32;
    s->y = dice(32) + 32;
    s32 pause = dice(8) + 10;
    strip *glow = &all[pause < 9];
    glow->x = s->x - 32;
    glow->y = s->y - 32;
    sleep(pause);
    thunder(0x68);
    light(s, 255, 255, 255);
    for (s32 left = dice(5) + 24; left != -1; left--) {
        darker(s, 8);
        darker(glow, 2);
        sleep(2);
    }
    s->x += AWAY;
    light(glow, was.r, was.g, was.b);
    glow->x += AWAY;
    light(s, was.r, was.g, was.b);
}
static void nearest_lightning(strip *all, plain_quad *white) {
    enum { AWAY = 0x200 };
    TABLE(s32, clouds, 0x800af3f4, 4);                          // that it lights up
    static const u8 off[4][2] = {{32, 32}, {0, (u8)-32}, {96, 0}, {72, 30}};
    strip *s = &all[3];
    const strip was = *s;
    wait_a_while();
    s->x = dice(0x17c) - 32;
    s->y = dice(32) + 56;
    s32 pause = dice(8);
    for (int n = 0; n < 4; n++) {
        all[clouds[n]].x = s->x + off[n][0];
        all[clouds[n]].y = s->y + (s8)off[n][1];
    }
    thunder(99);
    link_in(drawing->order[0], white);
    sleep(pause + 10);
    light(s, 255, 255, 255);
    for (s32 left = dice(5) + 24; left != -1; left--) {
        darker(s, 8);
        for (s32 n : clouds) darker(&all[n], 2);
        sleep(2);
    }
    s->x += AWAY;
    for (s32 n : clouds) { light(&all[n], was.r, was.g, was.b); all[n].x += AWAY; }
    light(s, was.r, was.g, was.b);
}
NOT_TRIED(80082430, it never ends)
PORT(80082430) void keep_storm(void) {
    in_frame<plain_quad, 96, 16> white;                         // with one colour: the corners stand closer together
    SetPolyF4((packet *)white.there);
    static const s16 corners[4][2] = {{0, 0}, {368, 0}, {0, 240}, {368, 240}};
    memcpy((u8 *)white.there + 8, corners, sizeof corners);
    white->r0 = white->g0 = white->b0 = 255;
    obj *o = show_sky();
    strip *all = at_address<strips>(U32(BACKDROP_FILE) + *o->file)->first;
    for (;;) {
        s32 n = dice(16);
        if (n >= 6) far_lightning(&all[dice(10) < 6]);
        else if (n == 1 || n == 2) near_lightning(all);
        else nearest_lightning(all, white.there);
    }
}
