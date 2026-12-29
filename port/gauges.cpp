// The gauges at the top of the picture: his health, the power for his ice, his lives, and the health of a
// foe who has a gauge of his own.
#include "play.h"
#include "giants.h"

enum { BAR_ART = 17, LEFT_ART, MIDDLE_ART, RIGHT_ART, FACE_ART, POWER_ART, ART_COLOURS = 0x90 };          // in video memory
enum { MOST_HEALTH = 166, MOST_POWER = 166, PARTS = 8, HERO_X = 35, FOE_X = 195, DOWN = 20 };
GLOBAL(ptr<picture>, bar_art, 0x800d7bcc);
GLOBAL(ptr<picture>, left_art, 0x800d7bd0);
GLOBAL(ptr<picture>, middle_art, 0x800d7bd4);
GLOBAL(ptr<picture>, right_art, 0x800d7bd8);
GLOBAL(ptr<picture>, face_art, 0x800d7bdc);
GLOBAL(ptr<picture>, power_art, 0x800d7be0);

static void take_art(ptr<picture> &art, s32 place, s16 slot, bool glows) {
    u32 file = U32(0x800d7f2c);
    u32 at = file + U32(file + U32(file + U32(file + place)));
    unpacked_end = unpack_to;
    art.at = at;
    unpack(table<u32>(file + U32(at)));
    if (glows) blending = 1;
    load_picture(unpack_to, (art->w + 3) & ~3, art->h, slot);
}

// How bright the level is just now
static s32 light_now(void) { return brightness[palettes[272].row]; }
PORT(8007a880) void dim_picture(packet *q, s32 part) {          // to so many 128ths
    for (int n = 0; n < 4; n++) for (int rgb = 0; rgb < 3; rgb++) {
        u8 &v = ((u8 *)q)[4 + 12 * n + rgb];
        v = v * part / 128;
    }
}
static void draw_art(const picture *art, s16 slot, s32 x, s32 y) {
    packet *q = new_packet();
    q->length = 12;
    q->code = 0x3c;
    q->clut = palettes[ART_COLOURS].clut;
    q->r0 = q->g0 = q->b0 = q->r1 = q->g1 = q->b1 = q->r2 = q->g2 = q->b2 = q->r3 = q->g3 = q->b3 = 128;
    q->page = textures[slot].page;
    q->x0 = q->x2 = x;
    q->x1 = q->x3 = x + art->w;
    q->y0 = q->y1 = y;
    q->y2 = q->y3 = y + art->h;
    set_corners(q, textures[slot].u, textures[slot].v, art->w, art->h);
    link_in(drawing->order[2], q);
    if (light_now() != 128) dim_picture(q, light_now());
}
static void draw_frame(s32 x, s32 y) {
    draw_art(left_art, LEFT_ART, x, y);
    x += left_art->w;
    for (int n = 0; n < PARTS; n++, x += middle_art->w) draw_art(middle_art, MIDDLE_ART, x, y);
    draw_art(right_art, RIGHT_ART, x, y);
}

struct rgb8 { u8 r, g, b; };
static void draw_shaded(s32 left, s32 right, s32 top, s32 bottom, const rgb8 (&c)[4]) {
    plain_quad *q = (plain_quad *)new_packet();
    q->length = 8;
    q->code = 0x38;
    SetSemiTrans((packet *)q, 1);
    q->r0 = c[0].r; q->g0 = c[0].g; q->b0 = c[0].b;
    q->r1 = c[1].r; q->g1 = c[1].g; q->b1 = c[1].b;
    q->r2 = c[2].r; q->g2 = c[2].g; q->b2 = c[2].b;
    q->r3 = c[3].r; q->g3 = c[3].g; q->b3 = c[3].b;
    q->x0 = q->x2 = left;
    q->x1 = q->x3 = right;
    q->y0 = q->y1 = top;
    q->y2 = q->y3 = bottom;
    link_in(drawing->order[0], q);
    if (light_now() != 128) dim(q, light_now());
}
static void add_light(void) {                                   // the quads before it in the list shine
    packet *q = new_packet();
    SetDrawTPage(q, 0, 0, GetTPage(1, 1, 0, 0));
    link_in(drawing->order[0], q);
}
static void draw_bar(s32 left, s32 right, s32 y, rgb8 middle) { // bright in the middle
    draw_shaded(left, right, y - 4, y + 2, {{}, {}, middle, middle});
    draw_shaded(left, right, y + 2, y + 8, {middle, middle, {}, {}});
    add_light();
}

static void draw_gauges(s32 y, s32 health, s32 power, s32 foe_health) {
    belongs on_the_left(AT_LEFT);
    draw_frame(HERO_X, y - 1);
    draw_art(face_art, FACE_ART, 4, y - 1);
    draw_art(power_art, POWER_ART, HERO_X + 1, y + 8);
    if (s32 wide = (bar_art->w * ((health << 8) / MOST_HEALTH * 10)) >> 8) {
        u8 red = ((MOST_HEALTH - health) * 0xff00 / MOST_HEALTH) >> 8, blue = (health * 0xc800 / MOST_HEALTH) >> 8;
        draw_bar(HERO_X + 2, HERO_X + 2 + wide, y, {red, blue, blue});
    }
    if (last_foe) {
        belongs on_the_right(AT_RIGHT);
        draw_frame(FOE_X, y - 1);
        s32 all = health_at_first[last_foe->me->chr];
        if (s32 wide = (bar_art->w * ((foe_health << 8) / all * 10)) >> 8) {
            u8 red = ((all - foe_health) * 0xff00 / all) >> 8, green = (foe_health * 0xe600 / all) >> 8;
            s32 right = bar_art->w * 10 + FOE_X + 2;
            draw_bar(right - wide, right, y, {red, green, 0});
        }
    }
    if (s32 wide = ((power_art->w - 4) * ((power << 8) / MOST_POWER)) >> 8) {
        const rgb8 blue = {0, 0, 255}, white = {255, 255, 255};
        draw_shaded(HERO_X + 3, HERO_X + 3 + wide, y + 9, y + 12, {blue, white, blue, white});
        add_light();
    }
    text_at(10, y + 1, 1);
    print_big_number(lives >= 10 ? 9 : (s32)lives, 1, 0x35c, 0x800bd4f0);
}

static s32 follows(s32 shown, s32 health) { return (s16)(health - shown) < -3 ? shown - 3 : health; }    // it falls slowly
PORT(80078b5c) void show_gauges(void) {                         // a process
    enum { NEXT_POWER = 3 };
    GLOBAL(s16, all_at_once, 0x800d7842);
    self->pid = 0x12;
    put_palette(0x800bd57c, 256, ART_COLOURS);
    take_art(left_art, 0xf98, LEFT_ART, false);
    take_art(middle_art, 0xf9c, MIDDLE_ART, false);
    take_art(right_art, 0xfa0, RIGHT_ART, false);
    take_art(bar_art, 0xf94, BAR_ART, true);
    take_art(face_art, 0xfc0, FACE_ART, true);
    take_art(power_art, 0xfc4, POWER_ART, true);
    // They come in from above, and slower and slower.
    s32 y = -middle_art->h * 256, way = (DOWN + middle_art->h) << 9, slower = -way / 100;
    if (slower * 100 != -way) slower--;
    s32 speed = slower * -10, until_power = NEXT_POWER, foe_health = 0;
    bool moves = true;
    sleep(4);
    for (s32 health = hero->health, power = hero->f356;; sleep(2)) {
        if (until_power-- < 0) {
            if (++hero->f356 > MOST_POWER) hero->f356 = MOST_POWER;
            until_power = NEXT_POWER;
        }
        if (all_at_once == 1) {
            all_at_once = 0;
            health = hero->health;
            power = hero->f356;
        }
        health = follows(health, hero->health);
        power += hero->f356 < power ? -1 : power < hero->f356 ? 1 : 0;
        if (last_foe) foe_health = follows(foe_health, last_foe->health);
        if (moves) {
            y += speed + (slower >> 1);
            speed += slower;
            if (y >> 8 >= DOWN) { y = DOWN << 8; moves = false; }
        }
        if (y >> 8 > -middle_art->h) draw_gauges(y >> 8, health, power, foe_health);
    }
}
