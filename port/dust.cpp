// Clouds of dust, smoke, sparks and splinters: many small grains with one rule how they fly. Each cloud is an
// object with a mesh that a process builds anew for every picture.
#include "level.h"

struct grain {
    s16 home_x, home_y, home_z, f06;
    s16 x, y, z, f0e;
    s16 speed_x, speed_y, speed_z, f16;
    s16 pull_x, pull_y, pull_z, f1e;
    s16 age, picture, f24, f26;
    ptr<grain> next;
};
struct cloud {
    ptr<grain> grains;
    ptr<face> quads;
    ptr<lights> colours;
    s32 palette;                // counted from 0
    ptr<s32> pictures;          // 10: how many, and their numbers
    s32 f14;
    s16 speed_x, speed_y, speed_z, f1e;
    s16 pull_x, pull_y, pull_z, f26;
    s16 wild_x, wild_y, wild_z, f2e;    // negative: anything up to the pull
    s32 time;                   // 30: how long it goes on
    s32 life;                   // of a grain
    s32 every, at_once;         // new ones come
    s32 width;                  // 40: where they begin
    s32 chance;                 // of ten
    s32 most;
    s32 x, y, z;                // 4c
    s16 phases;                 // 58: that it goes through, with a colour and a size for each
    u8 colour[4][4];
    s16 size[4], f72;
    addr is_over, move, begin;  // 74
};
static_assert(sizeof(grain) == 0x2c && offsetof(cloud, time) == 0x30 && offsetof(cloud, phases) == 0x58 &&
              offsetof(cloud, size) == 0x6a && offsetof(cloud, is_over) == 0x74, "cloud");

static s32 between(s32 a, s32 b, s32 part) { return ((256 - part) * a + part * b) >> 8; }

static void draw_grain(const cloud *c, const grain *g, face &q, lights &light, s32 picture, s32 palette) {
    s32 across = *(const u8 *)&textures[picture].w * 2 - 1, down = (*(const u8 *)&textures[picture].h - 1) << 8;
    q.at[0].w = picture;
    q.at[1].w = palette;
    q.at[2].w = 0;
    q.at[3].w = across;
    q.uv3 = across | down;
    q.uv2 = down;
    s32 phase = (g->age * (c->phases - 1) << 8) / c->life, part = phase & 255;
    s32 n = (phase & 0xf00) < 0x100 ? 0 : (phase & 0xf00) < 0x200 ? 1 : 2;
    q.at[0].x = q.at[3].x = g->x >> 3;
    q.at[0].y = q.at[1].y = g->y >> 3;
    q.at[0].z = q.at[1].z = q.at[2].z = q.at[3].z = g->z >> 3;
    for (int rgb = 0; rgb < 3; rgb++) {
        u8 v = between(c->colour[n][rgb], c->colour[n + 1][rgb], part);
        for (u32 &corner : light.at) ((u8 *)&corner)[rgb] = v;
    }
    s32 size = between(c->size[n], c->size[n + 1], part);
    q.at[1].x = q.at[2].x = q.at[0].x + size;
    q.at[2].y = q.at[3].y = q.at[0].y + size;
}

NOT_TRIED(8005548c, it needs a cloud that is described. port.py compare goes through it)
PORT(8005548c) void run_cloud(void) {                           // a process: a0 is the cloud
    in_frame<mesh, 200, 0x28> m;
    sleep(4);
    cloud *c = at_address<cloud>(self->a0);
    u32 room = take_memory(c->most * (s32)(sizeof(grain) + sizeof(face) + sizeof(lights)));
    c->grains.at = room;
    U32(0x800d7f80) = room;
    c->quads.at = room + c->most * sizeof(grain);
    c->colours.at = room + c->most * (sizeof(grain) + sizeof(face));
    grain *all = c->grains, *idle = all, *flying = nullptr;
    for (s32 n = 0; n < c->most - 1; n++) all[n].next = &all[n + 1];
    all[c->most > 1 ? c->most - 1 : 0].next = nullptr;
    s32 until_next = c->every, palette = c->palette - 128;
    if (!c->pictures.at) c->pictures.at = 0x800adb78;
    s32 last = c->pictures[0] - 1;
    s32 *pictures = &c->pictures[1];
    SetRotMatrix(view);
    SetTransMatrix(view);
    memset(m.there, 0, sizeof *m);
    m->faces = c->quads;
    m->colours = c->colours;
    RotMatrixYXZ(table<svec>(0x800d7ac8), &m->place);
    m->place.t[0] = c->x;
    m->place.t[1] = c->y;
    m->place.t[2] = c->z;
    for (s32 n = 0; n < c->most; n++) {
        static const u8 grey_[16] = {128, 128, 128, 0x3e, 128, 128, 128, 0, 128, 128, 128, 0, 128, 128, 128, 0};
        u8 *light = (u8 *)c->colours[n].at;
        for (int i = 0; i < 16; i++) if (i % 4 != 3 || i == 3) light[i] = grey_[i];
        face &q = c->quads[n];
        const texture &t = textures[pictures[0]];
        s32 across = *(const u8 *)&t.w * 2 - 1, down = (*(const u8 *)&t.h - 1) << 8;
        q.at[2].w = 0;
        q.at[3].w = across;
        q.uv3 = across | down;
        q.uv2 = down;
        q.at[0].w = pictures[0];
        q.at[1].w = palette;
    }
    obj *o = new_blank();
    o->pic = &o->own;
    self->me = o;
    o->file.at = guest_of(m.there);
    o->flags = 0x80;
    m->band = level == 0 ? 1 : 4;
    insert(o, &scene);
    for (; c->time-- > 0; sleep(2)) {
        if (S32(0x800d82e8) > 0) S32(0x800d82e8) = 0;
        m->place.t[0] = c->x;
        m->place.t[1] = c->y;
        m->place.t[2] = c->z;
        for (s32 n = 0; n <= last; n++) {
            u16 &page = textures[pictures[n]].page;
            page = (page & ~0x60) | S32(0x800d7a98) << 5;
        }
        if (--until_next < 0) {
            for (s32 n = c->at_once - 1; n != -1; n--) {
                if (c->chance < dice(10)) continue;
                if (!idle) break;
                grain *g = idle;
                idle = g->next;
                g->next = flying;
                g->age = 0;
                flying = g;
                g->home_x = give_or_take(c->width);
                g->home_y = dice(c->width >> 1);
                g->home_z = give_or_take(c->width);
                g->x = g->home_x;
                g->y = g->home_y;
                g->z = g->home_z;
                g->speed_x = c->speed_x;
                g->speed_y = c->speed_y;
                g->picture = 0;
                g->speed_z = c->speed_z;
                guest<>(c->begin, g, c);
            }
            until_next = c->every;
        }
        // The one after a first grain that goes is passed over this time.
        for (grain *g = flying, *before = flying; g && flying;) {
            if (!guest<s32>(c->is_over, g, c)) {
                guest<>(c->move, g, c);
                before = g;
            } else if (g == flying) {
                flying = g->next;
                g->next = idle;
                idle = g;
                g = before = flying;
                if (!g) break;
            } else {
                before->next = g->next;
                g->next = idle;
                idle = g;
                g = before;
            }
            g = g->next;
        }
        s32 count = 0;
        for (grain *g = flying; g; g = g->next, count++) {
            if (last < g->picture) g->picture = 0;
            draw_grain(c, g, c->quads[count], c->colours[count], pictures[g->picture], palette);
        }
        m->count = count;
    }
    take_out(o, &scene);
    leave();
}

// ---- the rules -------------------------------------------------------------------------------------------------------------
PORT(800561d4) s32 is_old(const grain *g, const cloud *c) { return c->life < g->age; }

static void pull(grain *g) {
    g->speed_x += g->pull_x;
    g->speed_y += g->pull_y;
    g->speed_z += g->pull_z;
}
static void drift(grain *g) {
    g->x += g->speed_x;
    g->y += g->speed_y;
    g->z += g->speed_z;
}
PORT(800561e4) void fly_grain(grain *g) { pull(g); g->age++; drift(g); }
TRY_WITH(whirl_grain, 1, (S32(0x801fc134) = 1 + any(100), 0x801fc100))
PORT(80056254) void whirl_grain(grain *g, const cloud *c) {     // round and round, once in its life
    s32 angle = ((s16)g->age << 12) / c->life * 2;
    g->age++;
    pull(g);
    g->home_x += g->speed_x;
    g->home_y += g->speed_y;
    g->home_z += g->speed_z;
    g->y = g->home_y;
    g->x = g->home_x + (rcos(angle) * c->width >> 12);
    g->z = g->home_z + (rsin(angle) * c->width >> 12);
}
PORT(8005638c) void change_grain(grain *g) {                    // with the next picture every other time
    if (g->age++ & 1) g->picture++;
    pull(g);
    drift(g);
}
PORT(8005641c) void bounce_grain(grain *g, const cloud *c) {
    pull(g);
    g->age++;
    drift(g);
    if (c->width >> 1 < g->y) {
        g->speed_y = -(c->pull_y * 8);
        g->y = c->width >> 1;
    }
}
PORT(800564d4) void begin_grain(grain *g, const cloud *c) {
    g->pull_x = c->wild_x < 0 ? give_or_take(c->pull_x) : c->pull_x;
    g->pull_y = c->wild_y < 0 ? give_or_take(c->pull_y) : c->pull_y;
    g->pull_z = c->wild_z < 0 ? give_or_take(c->pull_z) : c->pull_z;
}
