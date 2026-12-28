// Whether a blow hits, and what follows: a blow is a box before the one who strikes, a body another one, and
// both turn with the way they stand in the level.
#include "level.h"
#include "specials.h"

TRY_AS(1, 4)

struct blow {                                                   // on the disc
    s16 x, y, w, h;                                             // for one who looks left, from his own point
    u8 if_blocked, if_hit;                                      // what it does to the other: a number of a reaction
    u8 hurt_if_blocked, hurt;                                   // health
    u16 how;                                                    // 1: it must come closer. 2: only who crouches blocks it
    u8 worth_if_blocked, worth;                                 // points for the hero
};
TABLE(addr, when_hit, 0x800ae210, 64);
TABLE(addr, when_blocked, 0x800ae310, 28);

// ---- boxes in space --------------------------------------------------------------------------------------------------
struct solid_box { vec corner[8], middle, place; };
struct planes { svec normal[6]; vec through[6]; };
TABLE(svec, body_corners, 0x8012e810, 2);                       // left top and right bottom, from his own point
TABLE(svec, blow_corners, 0x8012e908, 2);
GLOBAL(planes, around_body, 0x80128948);
GLOBAL(planes, around_blow, 0x80128b40);
GLOBAL(matrix, turned, 0x800d8c90);

PORT(800479b0) void normal_of(const vec *a, const vec *b, const vec *c, svec *normal) {
    vec along = {b->x - a->x, b->y - a->y, b->z - a->z, 0}, down = {c->x - b->x, c->y - b->y, c->z - b->z, 0};
    vec v = {down.y * along.z - down.z * along.y, down.z * along.x - down.x * along.z, down.x * along.y - down.y * along.x, 0};
    VectorNormalS(&v, normal);
}
PORT(80047ab4) s32 is_inside(const vec *point, const planes *box) {       // seen from the front
    for (int n = 0; n < 6; n++) {
        const vec &on = box->through[n];
        vec away = {point->x - on.x, point->y - on.y, 0, 0};
        svec way;
        VectorNormalS(&away, &way);
        if (way.x * box->normal[n].x + way.y * box->normal[n].y > 0) return 0;
    }
    return 1;
}
static bool overlap(const vec *points, const planes *box) {     // the corners and the middle
    for (int n = 0; n < 9; n++) if (is_inside(points + n, box)) return true;
    return false;
}
static void set_corners(svec *c, s32 left, s32 top, s32 right, s32 bottom) {
    c[0].x = left;
    c[0].y = top;
    c[0].z = 0;
    c[1].x = right;
    c[1].y = bottom;
    c[1].z = 0;
}
static void set_place(vec *v, const obj *o) { v->x = o->x >> 8; v->y = o->y >> 8; v->z = o->z >> 8; }
// Around an object, as deep as it is wide, and turned the way the object is. Half its depth is the answer.
static s32 set_up(const obj *o, const svec *c, svec *local, solid_box *box, planes *sides) {
    enum { FEET_AT = 216 };
    static const u8 faces[6][3] = {{0, 1, 2}, {1, 5, 6}, {4, 0, 3}, {5, 4, 7}, {4, 5, 0}, {3, 2, 6}};
    svec turn = {0, (s16)-o->fae, 0, 0};
    set_place((vec *)turned.t, o);
    turned.t[1] -= FEET_AT;
    RotMatrix(&turn, &turned);
    SetRotMatrix(&turned);
    SetTransMatrix(&turned);
    s32 half = absolute(c[0].x - c[1].x) >> 1;
    for (int n = 0; n < 8; n++) {
        local[n].x = c[(n & 3) == 1 || (n & 3) == 2].x * 2;
        local[n].y = c[n >> 1 & 1].y * 2;
        local[n].z = n < 4 ? -half : half;
        u32 flag;
        RotTrans(&local[n], &box->corner[n], &flag);
    }
    for (int n = 0; n < 6; n++) {
        const vec *first = &box->corner[faces[n][0]];
        normal_of(first, &box->corner[faces[n][1]], &box->corner[faces[n][2]], &sides->normal[n]);
        memcpy(&sides->through[n], first, 12);
    }
    vec sum = {0, 0, 0, 0};
    for (const vec &v : box->corner) { sum.x += v.x; sum.y += v.y; sum.z += v.z; }
    box->middle.x = sum.x >> 3;
    box->middle.y = sum.y >> 3;
    box->middle.z = sum.z >> 3;
    return half;
}
static s32 body_box(const obj *o, s32 left, s32 top, s32 right, s32 bottom, solid_box *box) {
    vec *place = table<vec>(0x8012e8d8);
    set_place(place, o);
    set_corners(body_corners, left - place->x, top - place->y, right - place->x, bottom - place->y);
    return set_up(o, body_corners, table<svec>(0x8012e990), box, &around_body);
}
static s32 blow_box(const obj *o, const blow *b, solid_box *box) {
    set_place(table<vec>(0x8012e948), o);
    s16 left = (o->flags & MIRRORED ? -b->x : b->x - b->w) * 90 / 100, top = b->y * 94 / 100;
    set_corners(blow_corners, left, top, left + b->w * 90 / 100, top + b->h * 94 / 100);
    return set_up(o, blow_corners, table<svec>(0x801301f0), box, &around_blow);
}

// ---- who is hit ------------------------------------------------------------------------------------------------------------------------
enum { ONLY_ASK = 1, NOBODY = 0x100, UNSEEN = 10 };
static void burns_there(proc *p, s32 longer) {                  // the ice melts on the god of fire
    S16(0x800d82b0) = 0x145;
    proc *flames = spawn(0x28, burn_where_he_was);
    flames->f380 = longer;
    flames->f384 = guest_of(p);
    flames->f388 = -0x3c00;
}
static void may_nothing(const obj *who) { (guest_of(who) == hero_obj.at ? hero_may : foe_may).at = 0x800acb80; }

static u16 strike_hero(const blow *b, u16 how) {
    enum { LEAPS = 0x302, ON_EDGE = 0x30d, ON_EDGE_TOO = 0x30f };
    const obj *striker = self->me;
    blocked = 0;
    if (hero->me->look & NOBODY) return NO;
    s32 top = top_of(hero->me), bottom = bottom_of(hero->me), left = left_of(hero->me), right = right_of(hero->me);
    narrow(&left, &right, absolute(right - left), b->how);
    solid_box *blow_ = table<solid_box>(0x800f90d8), *body = table<solid_box>(0x800f8f38);
    blow_box(striker, b, blow_);
    body_box(hero->me, left, top, right, bottom, body);
    if (!overlap(blow_->corner, &around_body) && !overlap(body->corner, &around_blow)) return NO;
    if (b->if_blocked == 6 && !b->if_hit && hero->action == LEAPS) return NO;
    if (wall_between(hero->me, self->me)) return NO;
    if (how == ONLY_ASK) return YES;
    may_nothing(hero->me);
    self->state |= 2;
    hero->foe_obj = self->me;
    hero->foe = self;
    self->foe = hero;
    self->foe_obj = hero->me;
    hero->f3c4 = self->action;
    s16 low;
    u16 hurt;
    if (hero_blocks(&low, b->how) == YES) {
        blocked = 1;
        hurt = b->hurt_if_blocked;
        if ((s16)hero->health - hurt > 0) {
            hero->func = when_blocked[b->if_blocked];
            send(hero, hero->func);
            take_health(hero, &hurt);
            return YES;
        }
    }
    hurt = b->hurt;
    take_health(hero, &hurt);
    U32(0x800d7d80) = self.at;
    hero->func = hero->action == ON_EDGE || hero->action == ON_EDGE_TOO ? AT(be_swept_from_edge) : when_hit[b->if_hit];
    make_do(hero->func, hero);
    return YES;
}

static bool lets_it_pass(proc *p) {                             // no matter how it is meant
    enum { THROWS_ICE = 0x1a, RUNS_FREEZING = 0x1e, SLIDES_FAST = 0x215, FLIES_OFF = 0x50b };
    u16 does = hero->action;
    if (does == THROWS_ICE && p->me->chr == UNSEEN && p->me->look & 0x2000) return true;
    if (p->action == FROZEN && does == RUNS_FREEZING) return true;
    if (p->me->chr == FIRE_GOD && does == RUNS_FREEZING) { burns_there(p, 5); return true; }
    return p->action == FLIES_OFF && does == SLIDES_FAST;
}
static bool feels_nothing(const proc *p, const obj *striker) {
    enum { ICE = 0x700, BUSY = 0x21, BLOWS_WIND = 0x117, ARM = 0x40 };
    const obj *o = p->me;
    bool from_behind = striker->speed > 0 ? o->flags & MIRRORED : striker->speed < 0 && !(o->flags & MIRRORED);
    if (o->chr == SHINNOK && striker->tag == ICE && p->action != BUSY && p->action != FROZEN && from_behind) return true;
    if (o->chr == WIND_GOD && p->action == BLOWS_WIND) return true;
    if (o->chr == FIRE_GOD && striker->tag == ICE) return true;
    return o->chr == SHINNOK && o->tag == ARM;
}
static u16 strike_foes(addr which, const blow *b, u16 how) {
    enum { ICE = 0x700, FACES = 0x50, STEAL = 0x619, NEVER_FAR = 0x2fffff };
    if (S32(0x800d7670) && strike_giant(which) == YES) return YES;
    if (S32(0x800d7674) && strike_guard(which) == YES) return YES;
    if (U8(0x800d7eee) && guest<u32>(0x801363f0, which) == YES) return YES;
    const obj *striker = self->me;
    u16 count = 0;
    for (int n = 0; n < 3; n++) {
        proc *p = find_process(2 + n, 0xffff);
        if (!p) {                                               // faces in the walls of the Earth feel only the ice
            if (level != EARTH || which != blow_of(hero_obj, 19)) continue;
            p = find_process(FACES + n, 0xffff);
            if (!p) continue;
        }
        if (p->action == DEAD || !p->health || p->action == STEAL) continue;
        blocked = 0;
        if (p->me->look & NOBODY) continue;
        if (hero_obj->flags & MIRRORED ? hero_obj->x < p->me->x : p->me->x < hero_obj->x) continue;
        s32 top = top_of(p->me) + FEET - p->me->height, bottom = bottom_of(p->me) + FEET - p->me->height;
        s32 left = left_of(p->me), right = right_of(p->me), width = absolute(right - left);
        narrow(&left, &right, p->me->chr == 0 ? width * 2 : width, b->how);
        solid_box *blow_ = table<solid_box>(0x8012e838), *body = table<solid_box>(0x8012e730);
        s32 reach = blow_box(striker, b, blow_);
        memcpy(&blow_->place, turned.t, 12);
        reach += body_box(p->me, left, top, right, bottom, body);
        memcpy(&body->place, turned.t, 12);
        s32 x = blow_->middle.x - body->middle.x, y = blow_->middle.y - body->middle.y, z = blow_->middle.z - body->middle.z;
        s32 away = x * x + y * y + z * z;
        bool touches = (u32)away <= NEVER_FAR && SquareRoot0(away) < reach;
        if (!touches && !overlap(blow_->corner, &around_body) && !overlap(body->corner, &around_blow)) continue;
        if (wall_between(p->me, self->me)) return NO;
        if (lets_it_pass(p)) continue;
        if (how == ONLY_ASK) return YES;
        if (striker->tag == ICE) { S32(0x800d7ff8) = p->me->x; S32(0x800d7ffc) = p->me->y; }
        may_nothing(self->foe_obj);
        hero->foe_obj = p->me;
        hero->foe = p;
        p->foe = hero;
        p->foe_obj = hero->me;
        p->f3c4 = self->action;
        s16 low;
        u16 hurt;
        if (is_blocking(p, &low) == YES) {
            hurt = b->hurt_if_blocked;
            blocked = 1;
            if (p->pid == FACES + n) {
                S32(0x800d7ff8) = (striker->speed > 0 ? left : right) << 8;
                p->health--;
            } else {
                if (p->me->chr == UNSEEN || p->me->chr == WIND_GOD) { solid(); unhide(); }
                send(p, when_blocked[b->if_blocked]);
                take_health(p, &hurt);
                give_points(p, b->worth_if_blocked);
            }
        } else {
            hurt = b->hurt;
            if (!feels_nothing(p, striker)) {
                make_do(when_hit[b->if_hit], p);
                take_health(p, &hurt);
                give_points(p, b->worth);
            }
            if (p->me->chr == FIRE_GOD && striker->tag == ICE) burns_there(p, 8);
        }
        count++;
    }
    return count ? YES : NO;
}

TRY_WITH(strikes, 0, U32(U32(0x80010fc8 + self->me->chr * 4) + any(24) * 4))
LIMITS(8003d7ac, 1: 0..1)
TRY_WHEN(strikes, !S32(0x800d7670) && !S32(0x800d7674) && !U8(0x800d7eee))
PORT(8003d7ac) s32 strikes(addr which, u16 how) {
    enum { HERO = 1, HIS_ICE = 0x700 };
    if (which >> 28 != 8 || !hero) return NO;
    const blow *b = at_address<blow>(which);
    return self->pid != HERO && self->pid != HIS_ICE ? strike_hero(b, how) : strike_foes(which, b, how);
}
