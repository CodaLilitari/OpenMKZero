// The films. The disc delivers a film's pictures one by one; each is unpacked in upright slices, and a slice goes to
// video memory as soon as it is ready. Two pictures there are shown in turn.
#include "mkz.h"
#include "enhanced.h"

struct film {                                                   // how each file is to be played
    s32 deep;                                                   // 24 bits for a dot
    s32 first, last;                                            // pictures
    s32 x, y, w, h;
};
static_assert(sizeof(film) == 0x1c, "film");
TABLE(film, films, 0x800bbcb4, 192);

struct decoder {
    u32 codes[2]; s32 now;                                      // a picture, unpacked by half
    u32 slices[2]; s32 slice_now;
    rect area[2]; s32 area_now;                                 // of video memory
    rect slice;
    volatile s32 done;
    s32 deep;
};
static_assert(sizeof(decoder) == 0x3c && offsetof(decoder, slice) == 0x2c, "decoder");
GLOBAL(decoder, unpacker, 0x800e3090);
GLOBAL(s16, how_it_ended, 0x800d81dc);                          // 1: a button. 2, 3: the disc brings nothing
GLOBAL(s32, was_last, 0x800d7c18);
GLOBAL(u32, film_memory, 0x800d7c00);
GLOBAL(s32, picture_w, 0x800d7b38);
GLOBAL(s32, picture_h, 0x800d7b3c);

static void unpack_slice(decoder *d) { guest<>(0x80098e44, d->slices[d->slice_now], d->slice.w * d->slice.h / 2); }
static void next_area(decoder *d) {
    d->area_now = !d->area_now;
    d->slice.x = d->area[d->area_now].x;
    d->slice.y = d->area[d->area_now].y;
}
static s32 in_words(s32 width, bool deep) { return deep ? width * 3 / 2 : width; }

NOT_TRIED(800853f0, it is called when a slice is ready)
PORT(800853f0) void slice_is_ready(void) {
    decoder *d = &unpacker;
    GLOBAL(s32, disc_waits, 0x800f9194);
    if (d->deep && disc_waits) { guest<>(0x800980b0); disc_waits = 0; }
    s32 ready = d->slice_now;
    on_stack<rect> to;
    *to.there = d->slice;
    d->slice_now = !d->slice_now;
    d->slice.x += d->slice.w;
    if (d->slice.x < d->area[d->area_now].x + d->area[d->area_now].w) unpack_slice(d);
    else { d->done = 1; next_area(d); }
    guest<>(0x8009c9bc, (rect *)to, d->slices[ready]);
}
NOT_TRIED(80085308, it plays a film)
PORT(80085308) void set_up_decoder(decoder *d, s16 x, s16 y, s16 other_x, s32 other_y, const film *f) {
    d->now = d->slice_now = d->area_now = 0;
    d->codes[0] = U32(0x800d7c04);
    d->codes[1] = U32(0x800d7c08);
    d->slices[0] = U32(0x800d7c0c);
    d->slices[1] = U32(0x800d7c10);
    d->area[0].x = d->slice.x = x;
    d->area[0].y = d->slice.y = y;
    d->area[1].x = other_x;
    d->area[1].y = other_y;
    d->slice.w = f->deep ? 24 : 16;
    d->done = 0;
}
NOT_TRIED(800857cc, it waits for the disc)
PORT(800857cc) void stream_from(const u8 *place) {
    enum { SET_PLACE = 2, STREAM = 0x1c0 };
    do while (!guest<s32>(0x800955a4, SET_PLACE, place, 0)) {} while (!guest<s32>(0x80097bc8, STREAM));
}
NOT_TRIED(80085378, it plays a film)
PORT(80085378) void start_film(const u8 *place, addr when_ready, const film *f) {
    enum { SECTORS = 32 };
    guest<>(0x80098c5c, 0);
    guest<>(0x80098f00, when_ready);
    guest<>(0x800952a8, film_memory, SECTORS);
    guest<>(0x80097e50, f->deep, f->first, -1, 0, 0);
    stream_from(place);
}

struct sector_head { u16 f00[4]; s32 number; u32 f0c; u16 w, h; };
struct next_picture { u32 data; ptr<sector_head> head; };
NOT_TRIED(80085620, it waits for the disc)
PORT(80085620) u32 picture_from_disc(decoder *d, const film *f) {
    on_stack<next_picture> it;
    s32 left = 0x800000;
    while (guest<s32>(0x80097fcc, &it->data, (u32 *)&it->head)) {
        if (!--left) { how_it_ended = 3; return 0; }
        wait_for_event(0x80085620);
    }
    const sector_head *head = it->head;
    if (head->number >= f->last) was_last = 1;
    picture_w = head->w;
    picture_h = head->h;
    d->area[0].w = d->area[1].w = in_words(picture_w, f->deep);
    d->area[0].h = d->area[1].h = d->slice.h = picture_h;
    return it->data;
}
NOT_TRIED(80085578, it plays a film)
PORT(80085578) void take_picture(decoder *d, const film *f) {
    u32 data = picture_from_disc(d, f);
    if (!data) { how_it_ended = 2; return; }
    d->now = !d->now;
    DecDCTvlc(at_address<packed>(data), at_address<u16>(d->codes[d->now]));
    guest<>(0x80097ed8, data);
}
NOT_TRIED(80085734, it plays a film)
PORT(80085734) void wait_for_slices(decoder *d) {
    for (s32 left = 0x800000; !d->done; wait_for_event(0x80085734)) if (!--left) { d->done = 1; next_area(d); }
    d->done = 0;
}

static bool may_skip(s32 n, s32 pictures) {
    enum { A_SECOND = 31 };
    if (n == 1 || n == 3 || n == 5 || n == 17 || n == 20) return true;
    return pictures >= A_SECOND && n != 15 && n != 24 && n != 14;
}
NOT_TRIED(80084f04, it plays a film)
PORT(80084f04) s32 play_film(s32 n, s32 deep) {
    enum { RING = 0x10000, CODES = 0x28000, SLICE = 0x2d00, START_OR_CROSS = 0x840, PAUSE = 9 };
    if (films_are_off()) return 0;
    if (has_own_picture()) guest<>(0x8009c65c, 0);              // dark until the first one is there. The original can show it coming in, as noise
    s32 pictures = 0, shown;
    film *f = &films[n];
    decoder *d = &unpacker;
    how_it_ended = 0;
    u32 free = film_memory = take_memory(4);
    U32(0x800d7c04) = free += RING;
    U32(0x800d7c08) = free += CODES;
    U32(0x800d7c0c) = free += CODES;
    U32(0x800d7c10) = free += SLICE;
    U32(0x800d7c14) = free + SLICE;
    on_stack<u32> place;
    *place.there = U32(0x80012f28 + n * 4);
    f->deep = d->deep = deep;
    set_up_decoder(d, f->x, f->y, f->x, f->y + 256, f);
    film_plays((const u8 *)place.there);
    start_film((const u8 *)place.there, AT(slice_is_ready), f);
    take_picture(d, f);
    was_last = 0;
    for (;;) {
        guest<>(0x80098dc8, d->codes[d->now], f->deep ? 3 : 2);
        unpack_slice(d);
        take_picture(d, f);
        wait_for_slices(d);
        guest<>(0x800945e4, 0);
        shown = !d->area_now;
        {
            on_stack<shown_area> now_;
            SetDefDispEnv(now_, 0, shown << 8, in_words(f->w, f->deep), f->h);
            if (f->deep) { now_->deep = f->deep; now_->in_memory.w = now_->in_memory.w * 2 / 3; }
            guest<>(0x8009cfc4, (shown_area *)now_);
        }
        guest<>(0x8009c65c, 1);
        pictures++;
        if (was_last == 1) break;
        if (pressed_buttons() & START_OR_CROSS && may_skip(n, pictures)) how_it_ended = 1;
        if (!how_it_ended) continue;
        u8 *loud = table<u8>(0x800d82d4);                       // it fades
        loud[0] -= 10;
        if (loud[0] & 0x80) loud[0] = 0;
        loud[1] = loud[2] = loud[3] = loud[0];
        guest<>(0x8009594c, loud);
        if (!loud[0]) break;
    }
    guest<>(0x80098f00, 0);
    guest<>(0x80097cdc);
    guest<>(0x80095808, PAUSE, 0, 0);
    film_plays(nullptr);
    set_disc_volume();
    free_from(film_memory);
    return shown;
}
