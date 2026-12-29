// Animations. A character's file begins with two lists of them, 0 to 64 each, then come the scripts and the
// pictures. Every address in it counts from the file's start.
//
// A script is a list of words. A word of 16 or more is a picture to show; 0 ends the script. The rest are
// commands: turn round, move, place another object's picture relative to this one.
#include "mkz.h"

enum command {
    END, JUMP, TURN, STEP_SIDE, STEP, SHOW_AT_ONCE, CALL, SKIP, FOR_CHARACTER, FLIP, PLACE_AT_FOE, NEW_PART,
    WITH_PART, PASS, WITH_PART_NOW, SKIP_TOO, WITH_GLOW
};

// ---- finding a script -----------------------------------------------------------------------------------
static ptr<s32> script_of(obj *o, s32 list, s32 n) {
    return {o->file.at + o->file[(list & 0xffff ? 65 : 0) + n]};
}

LIMITS(80041d78, 1: 0..40)
TRY_WHEN(set_script, self->pid < 5)                             // a fighter's file has the lists
PORT(80041d78) s32 *set_script(s32 list, s16 n) { return self->script = script_of(self->me, list, n); }

// Which of a script's first words the process has come to, or -1
PORT(80041dbc) s32 place_in_script(proc *p, s32 list, s16 n, s16 words) {
    u32 start = script_of(p->me, list, n).at;
    for (s16 i = 0; i < words; i++) if (p->script.at == start + 4 * i) return i;
    return -1;
}

static void to_end_of_part(void) { while (next_word(self)) {} }

LIMITS(80042310, 0: 0..40)
PORT(80042310) void end_of_script2(s16 n) { set_script(1, n); to_end_of_part(); }
LIMITS(80042384, 0: 0..40)
PORT(80042384) void end_of_script(s16 n) { set_script(0, n); to_end_of_part(); }
PORT(800423f8) void next_part(void) { to_end_of_part(); }
PORT(8004242c) void skip_parts(s32 n) { for (n = (n - 1) & 0xffff; n; n--) to_end_of_part(); }
PORT(800424b0) void last_picture(void) { to_end_of_part(); self->script += -2; }
LIMITS(800424fc, 0: 0..40)
PORT(800424fc) void start_script(s16 n) { set_script(0, n); play(self->me); }

// ---- the commands -----------------------------------------------------------------------------------------
// Moves an object the way it faces, along its walkway if it is on one
static void turned_step(obj *o, s32 side, s32 down, vec *out) {
    matrix &turn = *table<matrix>(0x800d8c90);
    o->dirx = o->dirz = 0;
    o->fae = -o->fae;
    RotMatrixYXZ((svec *)&o->dirx, &turn);
    o->fae = -o->fae;
    turn.t[0] = turn.t[1] = turn.t[2] = 0;
    SetRotMatrix(&turn);
    SetTransMatrix(&turn);
    if (!out) return;
    svec by = {(s16)side, (s16)down, 0, 0};
    u32 flag;
    RotTrans(&by, out, &flag);
    out->x <<= 8;
    out->y <<= 8;
    out->z <<= 8;
}

static s32 path_slope(obj *o) { return S32(U32(0x800d80ac) + o->path * 0x270 + U8(guest_of(o) + 0xe2) * 4 - 0xdc); }

PORT(800433ec) void step(obj *o, s16 side, s32 down) {
    if (o->flags & MIRRORED) side = -side;
    vec by;
    turned_step(o, side, down, o->path ? nullptr : &by);
    if (o->path) {
        o->y += down << 8;
        o->along += (u32)(side * 16 * path_slope(o)) >> 8;
    } else {
        o->x += by.x;
        o->y += by.y;
        o->z += by.z;
    }
}

PORT(80043ae0) void turn_round(obj *o) { o->flags ^= MIRRORED; show(o, o->shown); }
PORT(80043b0c) void turn_over(obj *o) { o->flags ^= UPSIDE_DOWN; show(o, o->shown); }

// A second object goes where the first is. If they face different ways it turns too.
PORT(80043584) void put_with(obj *o, obj *part) {
    part->x = o->x;
    part->y = o->y;
    bool other_way = (o->flags ^ part->flags) & MIRRORED;
    if (part->look & 2) { if (other_way) turn_round(part); return; }
    if (other_way) part->flags ^= MIRRORED;
    const picture *p = part->pic;
    s16 &x = S16(guest_of(part) + 0x2e), &y = S16(guest_of(part) + 0x32);
    x -= part->flags & MIRRORED ? p->w + p->left : p->left;
    y += part->flags & UPSIDE_DOWN ? -p->top : p->top;
}

static void place_at_foe(obj *o) {
    o->ff0 = 1;
    s32 word = *self->script, side = (s16)word * 80 / 100, down = (word >> 16) * 85 / 100;
    if (o->flags & MIRRORED) side = -side;
    self->script++;
    obj *foe = self->foe_obj;
    vec by;
    turned_step(o, side, down, o->path ? nullptr : &by);
    if (o->path) {
        o->along = foe->along + (side >> 4) * path_slope(o);
        o->y = foe->y + (down << 8);
        return;
    }
    s32 x = by.x + foe->x;
    o->x = self->f3ae ? o->x + x : x;
    o->y = by.y + foe->y;
    o->z = by.z + foe->z;
}

static void set_colour(obj *o, u8 r, u8 g, u8 b) {
    for (int i = 0; i < 4; i++) { o->r[i] = r; o->g[i] = g; o->b[i] = b; }
}

// A part of the fighter becomes an object of its own: it goes on with this script, and the picture it had
// stays behind as the new one.
static void new_part(obj *o) {
    obj *part;
    addr was = make_part(self->me->file);
    part = self->me;
    self->a8 = guest_of(part);
    part->slot = 0x24;
    self->me->owner.at = was;
    self->me = o;
    self->script++;
    s32 palette = share_palette(0x800bd9e4, 256, 0);
    if (palette < 0) leave();
    part->palette = palette - 128;
    part->pic = &part->own;
    part->chr = o->chr;
    self->part.at = self->a8;
    part->x = o->x;
    part->y = o->y;
    part->depth = fighters_depth;
    part->z = o->z;
    part->flags = o->flags;
    part->look = (o->look & ~0x30) | 0x2000;
    part->flags &= 0xe7ff;
    set_colour(part, 0x80, 0x80, 0x80);
    part->file = o->file;
    part->dirx = part->dirz = 0;
    part->height = self->me->height;
    part->fae = self->me->fae;
    insert(part, &scene);
}

static void with_part(obj *o) {
    self->a8 = self->part.at;
    put_with(o, self->part);
    play(at_address<obj>(self->a8));
    self->me = o;
}

// The glow around the hero's hands and feet: a copy that shows the next word's picture, half transparent
static void with_glow(obj *o) {
    if (!self->glow || S32(0x800d7834)) {
        S32(0x800d7834) = 0;
        obj *glow = new_blank();
        self->glow = glow;
        set_colour(glow, o->r[0], o->g[0], o->b[0]);
        glow->pic = &glow->own;
        glow->height = self->me->height;
        glow->depth = fighters_depth;
        insert(glow, &scene);
        glow->flags = o->flags;
        glow->look = o->look;
    }
    obj *glow = self->glow;
    set_colour(glow, o->r[0], o->g[0], o->b[0]);
    glow->palette = o->palette;
    glow->look &= ~0x30;
    glow->z = self->me->z;
    glow->fec = self->me->fec + 1;
    glow->slot = self->f3e8;
    glow->file = o->file;
    obj *of_hero = hero->glow;
    if (self->state & 0x1000) {
        of_hero->flags |= 0x4000;
        of_hero->look |= 0x2000;
        of_hero->tint_r = of_hero->tint_g = of_hero->tint_b = 0x20;
    } else {
        of_hero->flags &= 0xbfff;
        of_hero->look &= ~0x2000;
        of_hero->tint_r = of_hero->tint_g = of_hero->tint_b = 0x80;
    }
    put_with(o, self->glow);
    s32 picture = next_word(self);
    show(self->glow, at_address<s32>(self->glow->file.at + picture));
}

// Goes on in the script up to the next picture, and shows it. Bit 1 of the answer: the script has ended.
PORT(8004253c) u16 play(obj *o) {
    o->ff0 = 0;
    s32 word = next_word(self);
    if (self == hero && word != WITH_GLOW && self->glow && !S32(0x800d7834)) self->glow->look |= HIDDEN;
    for (; word; word = next_word(self)) {
        switch (word) {
        case JUMP: self->script.at = o->file.at + *self->script; break;
        case TURN: turn_round(o); break;
        case STEP_SIDE: step(o, (s16)next_word(self) * 80 / 100, 0); break;
        case STEP: {
            s32 by = next_word(self);
            step(o, (s16)by * 80 / 100, (by >> 16) * 85 / 100);
            break;
        }
        case SHOW_AT_ONCE: show(o, at_address<s32>(o->file.at + next_word(self))); return YES | 1;
        case CALL: {
            u32 at = self->script.at;
            s32 n = next_word(self);
            if (n) guest<>(table<u32>(0x800acb54)[n], at);
            break;
        }
        case FOR_CHARACTER: {                                   // a character, and where to go on for him
            s32 who = next_word(self);
            if (who == o->chr) self->script.at = o->file.at + *self->script;
            else self->script++;
            break;
        }
        case FLIP: turn_over(o); break;
        case PLACE_AT_FOE: place_at_foe(o); break;
        case NEW_PART: new_part(o); break;
        case WITH_PART: with_part(o); break;
        case WITH_PART_NOW: with_part(o); return NO | 1;
        case SKIP: case SKIP_TOO: self->script++; break;
        case PASS: break;
        case WITH_GLOW:
            with_glow(o);
            word = next_word(self);
            // and then its own
        default: show(o, at_address<s32>(o->file.at + word)); return NO | 1;
        }
    }
    return NO | 2;
}

// ---- playing one -------------------------------------------------------------------------------------------
PORT(80043250) void play_on(u16 frames) {                       // to its end, so many frames to a picture
    obj *o = self->me;
    if (frames & 1 && frames >= 2) frames--;
    for (u16 how; ((how = play(o)) & 3) != 2;)
        if ((how & 0xc000) == NO) sleep(frames);
}
LIMITS(8004306c, 1: 0..40)
PORT(8004306c) void play_script(u16 frames, s16 n) { set_script(0, n); play_on(frames); }
LIMITS(800430a8, 1: 0..40)
PORT(800430a8) void play_script2(u16 frames, s16 n) { set_script(1, n); play_on(frames); }

LIMITS(800430e4, 0: 0..8, 1: 0..40)
PORT(800430e4) void play_from(u16 word, s16 n) {                // one picture of it
    set_script(0, n);
    self->script += word;
    play(self->me);
}
LIMITS(80043188, 0: 0..8, 1: 0..40)
PORT(80043188) void play_from2(u16 word, s16 n) {
    set_script(1, n);
    self->script += word;
    play(self->me);
}

LIMITS(80043140, 0: 0..8, 1: 0..40)
PORT(80043140) void foe_plays_from(u16 word, s16 n) {
    proc *was = self;
    self = was->foe;
    play_from(word, n);
    self = was;
}
LIMITS(800431e4, 0: -1..40)
PORT(800431e4) void foe_plays(s16 n) {
    proc *was = self;
    self = was->foe;
    if (n >= 0) set_script(0, n);
    play(self->me);
    self = was;
}

// One's own script and the foe's at the same time, for a throw: a8 is his object, a9 his script
PORT(80043b38) u16 play_both(void) {
    play(self->me);
    proc *was = self;
    ptr<s32> script = was->foe->script;
    self = was->foe;
    self->script.at = was->a9;
    u16 how = play(at_address<obj>(was->a8));
    was->a9 = self->script.at;
    self->script = script;
    self = was;
    return how;
}
PORT(800432ec) void play_both_on(u16 frames) { while ((play_both() & 3) != 2) sleep(frames); }

PORT(80043340) void play_foe_script(u16 frames) {
    obj *me = self->me;
    ptr<s32> script = self->script;
    self->script.at = self->a9;
    self->me = self->foe_obj;
    play_on(frames);
    self->a9 = self->script.at;
    self->me = me;
    self->script = script;
}

PORT(80043814) void play_back(obj *o, u16 frames) {             // backwards to where it is now
    self->a8 = self->script.at;
    if (*self->script) do self->script++; while (*self->script);
    do {
        self->script += -1;
        show(o, at_address<s32>(self->me->file.at + *self->script));
        sleep(frames);
    } while (self->script.at != (u32)self->a8);
}
LIMITS(80043774, 1: -1..40)
PORT(80043774) void play_script_back(u16 frames, s16 n) {
    if (n >= 0) set_script(0, n);
    play_back(self->me, frames);
}
LIMITS(800437c4, 1: -1..40)
PORT(800437c4) void play_script_back2(u16 frames, s16 n) {
    if (n >= 0) set_script(1, n);
    play_back(self->me, frames);
}

PORT(800438dc) void play_some(u16 frames, s32 pictures) {
    while (play(self->me) != 2) {
        sleep(frames);
        if (!(--pictures & 0xffff)) break;
    }
}

// ---- one that runs along while the process does other things ---------------------------------------------------
PORT(80043958) void set_rate(u16 frames) {
    self->rate = frames;
    self->rate_left = frames == 0xfff ? 0xfff : 1;
}

PORT(80043980) void animate(void) {
    obj *o = self->me;
    if (--self->rate_left) return;
    self->rate_left = self->rate;
    if (!*self->script) return;
    if (o->look & 2) play(o);
    else play_plain(o);
}

// An object without a character's file shows its pictures as they are.
PORT(80043a04) u16 play_plain(obj *o) {
    u32 word = next_word(self);
    if (word == PASS) word = next_word(self);
    if (word >= 16) {
        change_picture(1, at_address<picture>(o->file.at + word), o->flags);
        word = *self->script;
        if (word >= 16) return NO;
    }
    if (word == END) return YES;
    if (word == JUMP) self->script.at = o->file.at + self->script[1];
    return NO;
}
TRY_WHEN(play_plain_on, self->me && !(self->me->look & 2))
PORT(80043cf0) void play_plain_on(u16 frames) {
    obj *o = self->me;
    while (play_plain(o) != YES) sleep(frames);
    self->script++;
    sleep(frames);
}

// Where a picture's own point is, for the way it is turned: into a6 and a7
PORT(80043bc8) void find_centre(const picture *p, u16 flags) {
    self->a6 = (flags & MIRRORED ? p->w - p->left - 1 : p->left) << 16;
    self->a7 = (flags & UPSIDE_DOWN ? p->h - p->top - 1 : p->top) << 16;
}

// Another picture with its point in the same place
PORT(80043d70) void change_picture(u16 only_if_new, picture *p, u16 flags) {
    obj *o = self->me;
    s32 a6 = self->a6, a7 = self->a7;
    if (only_if_new == 1 && o->pic == p && flags == o->flags) return;
    find_centre(o->pic, o->flags);
    s32 x = self->a6, y = self->a7;
    o->f84 = *(s32 *)&p->w;
    o->f94 = p->image.at;
    find_centre(p, flags);
    o->flags = flags;
    o->pic = p;
    o->x += x - self->a6;
    o->y += y - self->a7;
    self->a7 = a7;
    self->a6 = a6;
}
PORT(80043cc0) void turn_plain(obj *o) {
    o->flags ^= MIRRORED;
    change_picture(0, o->pic, o->flags);
}

// ---- how big a picture is ----------------------------------------------------------------------------------------
PORT(8004367c) s32 top_of(obj *o) { return (o->y >> 8) - o->pic->foot; }
PORT(800436b0) s32 bottom_of(obj *o) { return (o->y >> 8) - o->pic->foot + o->pic->h; }
PORT(800436f8) s32 left_of(obj *o) { return (o->x >> 8) - o->pic->mid; }
PORT(8004372c) s32 right_of(obj *o) { return (o->x >> 8) - o->pic->mid + o->pic->w; }
// The same in the level's measure, where a point of a picture is two wide
PORT(80043694) s32 top_edge(obj *o) { return o->y - (o->pic->foot << 9); }
PORT(800436d0) s32 bottom_edge(obj *o) { return o->y - (o->pic->foot << 9) + (o->pic->h << 9); }
PORT(80043710) s32 left_edge(obj *o) { return o->x - (o->pic->mid << 9); }
PORT(8004374c) s32 right_edge(obj *o) { return o->x - (o->pic->mid << 9) + (o->pic->w << 9); }
PORT(800433ac) void stand_on_ground(obj *o) { S16(guest_of(o) + 0x32) += S16(0x800d81c6) - bottom_of(o); }
