// The picture as a whole: starting it, the two halves it is drawn in, and what is behind everything.
#include "mkz.h"

TABLE(frame, frames, 0x801093b0, 2);
GLOBAL(plain_quad, upper, 0x800d8368);
GLOBAL(plain_quad, lower, 0x800d838c);
enum { WIDTH = 320, HEIGHT = 240 };

NOT_TRIED(80026cf4, it waits for the console. port.py compare goes through it)
PORT(80026cf4) void start_picture(void) {
    const matrix light = *table<matrix>(0x800135d4);
    guest<>(0x800952d8);                                        // the disc
    guest<>(0x8009c238, 0);                                     // the picture
    guest<>(0x8009210c, 0x800f8dd8, 0x800f8e00, 34, 34);        // the pads
    guest<>(0x8009212c);
    r8009052c();
    clear_image(0, 0, 1024, 512);
    guest<>(0x8009c4d0, 0);
    guest<>(0x80099da0);                                        // the geometry unit
    SetGeomOffset(WIDTH / 2, HEIGHT / 2);
    SetGeomScreen(256);
    for (frame &f : frames)
        for (u8 *at = f.packets; at < f.packets + sizeof f.packets; at += sizeof(packet)) {
            packet *q = (packet *)at;
            SetPolyGT4(q);
            SetSemiTrans(q, 0);
            memset(&q->r0, 128, 3);
        }
    for (int i = 0; i < 2; i++) {                               // one is shown while the other is drawn
        frames[i].draw[0x16] = 1;                               // with dots between the colours
        guest<>(0x8009af94, frames[i].draw, 0, i * 256, WIDTH, HEIGHT);
        guest<>(0x8009b04c, frames[i].show, 0, 256 - i * 256, WIDTH, HEIGHT);
    }
    SetGeomOffset(WIDTH / 2, HEIGHT / 2);
    SetBackColor(0, 0, 0);
    { fast_stack here; matrix *m = (matrix *)host_of(0x1f800000); *m = light; SetColorMatrix(m); }
    SetFogNearFar(S32(0x800d7608), S32(0x800d760c), 64);
    SetFarColor(0, 0, 0);
    guest<>(0x8009c65c, 1);
    guest<>(0x8009cd6c, frames[0].draw);
    guest<>(0x8009cfc4, frames[0].show);
}

PORT(80027668) void begin_picture(void) {
    frame *f = &frames[(frame *)drawing == &frames[0]];
    drawing = f;
    f->next = (packet *)f->packets;
    f->fa_a4 = f->spare_count = 0;
    f->spare_end = guest_of(f->spare);
    guest<>(0x8009cc00, f->order, 1024);
}
PORT(80026cb8) void show_picture(void) {
    guest<>(0x8009cd6c, drawing->draw);
    guest<>(0x8009cfc4, drawing->show);
    guest<>(0x8009ccf8, &drawing->order[FARTHEST]);
}

// ---- behind everything: black, or the sky of the Wind level ------------------------------------------------------------
static u8 lit(u32 colour) { return colour * brightness[64] / 128; }
static void band(plain_quad &q, s32 top, s32 bottom, u32 above, u32 below) {
    q.x0 = q.x2 = 0;
    q.x1 = q.x3 = 367;
    q.y0 = q.y1 = top;
    q.y2 = q.y3 = bottom;
    q.r0 = q.r1 = lit(above >> 16); q.g0 = q.g1 = lit(above >> 8 & 255); q.b0 = q.b1 = lit(above & 255);
    q.r2 = q.r3 = lit(below >> 16); q.g2 = q.g3 = lit(below >> 8 & 255); q.b2 = q.b3 = lit(below & 255);
}
PORT(80026f94) void draw_background(void) {
    if (S32(0x800d7a9c) > 0 && (level == 5 || level == 2)) return;
    SetPolyG4((packet *)&upper);
    SetPolyG4((packet *)&lower);
    u16 mode = U16(0x800d7eea);
    u32 &entry = drawing->order[FARTHEST];
    if (!S16(0x800d81f0) && (mode == 2 || mode == 25 || mode == 27) && level == 1) {
        s32 up = S32(0x800d769c);
        band(upper, 0, 136 - up, 0, 0x10161c);
        link_in(entry, &upper);
        band(lower, 221 - up, 240, 0x3d4854, 0x303943);
    } else band(lower, 0, 240, 0, 0);
    link_in(entry, &lower);
}

// ---- pictures that move: their images take turns in video memory ---------------------------------------------------------------
struct moving_image { s32 short_ones; s16 w, h; s32 slot; u8 image[1]; };       // short_ones: 16 colours
static const moving_image *send_image(const moving_image *m) {
    const texture &t = textures[m->slot];
    load_image(t.x, t.y, t.w, t.h, guest_of(m->image));
    s32 bytes = (m->short_ones ? m->w >> 1 : m->w) * m->h;
    return (const moving_image *)(m->image + (bytes & ~1) + (bytes & 3 ? 2 : 0));
}
NOT_TRIED(80027718, its argument is a file)
PORT(80027718) void send_one_image(moving_image *m) {
    const texture &t = textures[m->slot];
    load_image(t.x, t.y, t.w, t.h, guest_of(m->image));
}
NOT_TRIED(800277bc, the files it needs belong to other levels)
PORT(800277bc) void move_images(void) {                         // a process: a0 for how long, a8 the images, me how many
    s32 frames = self->a0;
    for (;;) {
        const moving_image *m = at_address<moving_image>(self->a8);
        for (s32 n = 0; n < (s32)self->me.at; n++) {
            m = send_image(m);
            sleep(frames);
        }
    }
}

PORT(800276e4) void grey(obj *o, u8 v) { memset(o->r, v, 12); }
