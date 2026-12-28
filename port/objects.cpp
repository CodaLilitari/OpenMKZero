// Objects: a store of 70, the lists they are drawn from, and the picture each shows.
#include "mkz.h"

enum { OBJECTS = 70 };
TABLE(obj, objects, 0x800e7e98, OBJECTS);
GLOBAL(ptr<obj>, free_objects, 0x800d8168);

// ---- the store ----------------------------------------------------------------------------------------------
PORT(800340cc) void clear_view(void) {
    S16(0x800d7ee8) = S16(0x800d82ac) = S16(0x800d8080) = 0;
    U16(0x800d8064) = 0;
    S16(0x800d81aa) = 0;
}
PORT(800340fc) void clear_lists(void) {
    S32(0x800d7f08) = S32(0x800d7dfc) = S32(0x800d80f0) = S32(0x800d80ec) = 0;
    foe_obj = nullptr;
    hero_obj = nullptr;
    S32(0x800d7fd8) = S32(0x800d7fd4) = S32(0x800d7ef8) = 0;
}
PORT(80033f00) void init_objects(void) {
    clear_view();
    clear_lists();
    S32(0x800d8018) = S32(0x800d8008) = 0;
    S16(0x800d8080) = 1;
    free_objects = objects;
    for (int i = 0; i < OBJECTS; i++) objects[i].next = i + 1 < OBJECTS ? &objects[i + 1] : nullptr;
    scene = nullptr;
}

PORT(80033f84) obj *new_blank(void) {
    obj *o = free_objects;
    if (!o) return nullptr;
    free_objects = o->next;
    memset(o, 0, sizeof *o);
    o->f90 = 0xffff;
    o->scale_x = o->scale_y = 256;
    return o;
}

// All of it but the last two words, which are its own picture's
PORT(80033fe8) void copy_object(obj *to, const obj *from) { memcpy((void *)to, (const void *)from, sizeof *to); }

PORT(80038028) obj *new_plain(void) {
    obj *o = new_blank();
    self->me = o;
    if (!o) return nullptr;
    o->depth = 2;
    for (int i = 0; i < 4; i++) o->r[i] = o->g[i] = o->b[i] = 0x80;
    o->fec = 0;
    return o;
}

// One with a character's file. How: 2 for a fighter, who has a place in video memory for his own pictures;
// with 4 he is the foe, not the hero.
PORT(800380a0) obj *new_object(s32 *picture, s32, s32 *file, s32 how) {
    obj *o = new_plain();
    self->me = o;
    if (!o) return nullptr;
    o->file = file;
    o->look |= 2;
    if (how & 2) {
        o->flags |= 0x40;
        if (how & 4) foe_obj = o;
        else hero_obj = o;
    } else o->flags &= 0xffbf;
    o->pic = &o->own;
    show(o, picture);
    return o;
}

// ---- lists: by depth, then from top to bottom ------------------------------------------------------------------
PORT(80034034) void insert(obj *o, ptr<obj> *list) {
    ptr<obj> *link = list;
    for (obj *p; (p = *link); link = &p->next) {
        if (p->depth < o->depth) break;
        if (p->depth == o->depth && p->y < o->y) break;
    }
    o->next = *link;
    *link = o;
}

PORT(8003478c) void take_out(obj *o, ptr<obj> *list) {
    for (ptr<obj> *link = list; *link; link = &(*link)->next) {
        if (*link != o) continue;
        *link = o->next;
        o->next = free_objects;
        free_objects = o;
        return;
    }
}

PORT(800347e4) void take_out_all(s32 tag, s32 mask, ptr<obj> *list) {
    for (ptr<obj> *link = list; *link;) {
        obj *o = *link;
        if ((tag & mask & 0xffff) != (o->tag & mask)) { link = &o->next; continue; }
        *link = o->next;
        o->next = free_objects;
        free_objects = o;
    }
}

// ---- turning a long vector ---------------------------------------------------------------------------------------
PORT(8003414c) void turn_vector(const matrix *m, const vec *v, vec *out) {
    const s64 x = v->x, y = v->y, z = v->z;
    s32 turned[3];
    for (int i = 0; i < 3; i++)
        turned[i] = (s32)(x * m->m[i][0] >> 12) + (s32)(y * m->m[i][1] >> 12) + (s32)(z * m->m[i][2] >> 12);
    out->x = turned[0];
    out->y = turned[1];
    out->z = turned[2];
}

// The same with the way it is moved. The two halves of each number are turned apart.
PORT(8003452c) void turn_and_move(const matrix *m, const vec *v, vec *out) {
    s32 whole_part[3] = {v->x / 65536, v->y / 65536, v->z / 65536}, made[3];
    for (int i = 0; i < 3; i++) {
        const s16 *row = m->m[i];
        s32 high = (whole_part[0] * row[0] + whole_part[1] * row[1] + whole_part[2] * row[2]) >> 12;
        s32 low = ((s16)v->x * row[0] + (s16)v->y * row[1] + (s16)v->z * row[2]) >> 12;
        made[i] = (high << 16) + low + m->t[i];
    }
    out->x = made[0];
    out->y = made[1];
    out->z = made[2];
}

// ---- the picture an object shows -----------------------------------------------------------------------------------
struct file_picture { s32 image; u16 w, h; s16 left, top; };    // as a character's file has it. A slot may stand before it.

NOT_TRIED(80027a64, its second argument points into a file. play and the like try it)
PORT(80027a64) void show(obj *o, s32 *word) {
    bool same = word == o->shown;
    o->shown = word;
    const file_picture *from = at_address<file_picture>(o->file.at + *word);
    picture *p = o->pic;
    p->image.at = o->file.at + from->image;
    memcpy(&p->w, &from->w, 4);
    o->f84 = *(s32 *)&from->w;
    p->left = o->flags & (MIRRORED | UPSIDE_DOWN);             // here it is the way it is turned
    p->top = 0;
    p->mid = o->flags & MIRRORED ? p->w - from->left : from->left;
    p->foot = o->flags & UPSIDE_DOWN ? p->h - from->top : from->top;
    s16 w = p->w, h = p->h;
    if (!(o->flags & 0x40)) {
        o->w = w;
        o->h = h;
        return;
    }
    // A fighter's picture has to go to video memory, unless it has a slot of its own.
    s32 slot = same ? 0 : *((s32 *)from - 1);
    if (!slot) o->ffa++;
    S32(0x800d76b8) = p->image.at;
    const texture &t = *table<texture>(0x80129ee8 + (u32)(slot ? slot : o->slot) * sizeof(texture));
    o->page = t.page;
    o->clut = palettes[128 + o->palette].clut;
    o->u = t.u;
    o->v = t.v;
    o->w = w;
    o->h = h;
}

// ---- odds and ends --------------------------------------------------------------------------------------------------
PORT(80033e98) s32 pressed_buttons(void) {                       // 0 to 1, as bits, or all of start without a pad
    if (U16(0x800d7eea) == 2 && U8(0x800f8dd8) == 0xff) return 0x800;
    if (U8(0x800f8dd9) != 0x41) return 0;
    return ~(U8(0x800f8dda) << 8 | U8(0x800f8ddb)) & 0xffff;
}
