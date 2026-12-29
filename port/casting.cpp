// The hero and his enemies come into being: where they stand when a level or a stage of it begins, and the
// list that brings enemies in as he goes on.
#include "mkz.h"
#include "play.h"
#include "level.h"
#include "reactions.h"

GLOBAL(u16, hero_kind, 0x800d7f48);
enum { HERO_SLOT = 32, FOE_SLOT = 33, HEALTH = 166 };

// ---- a fighter's object ----------------------------------------------------------------------------------------
PORT(80041e48) void stand_at_ground(void) {
    obj *o = self->me;
    o->y = (S16(0x800d81c6) - table<s16>(0x800accc4)[o->chr]) << 8;
}
PORT(80041d44) void stand_aside(obj *o) {                       // the hero on the left, whoever else on the right
    S16(guest_of(o) + 0x2e) = U16(0x800d81fe) + (o == hero_obj ? 86 : 319 - 86);
}

TRY_WITH(make_fighter, 3, U32(0x800d7f2c))
LIMITS(80041bf0, 0: 0..34)
PORT(80041bf0) obj *make_fighter(s16 chr, s32 shown, s32, s32 *file, s32 how) {
    if (!file) leave();                                         // it is not in memory: nobody comes. The original reads what lies at 0
    const s32 *first = file + *file / 4;                        // the first animation's first picture
    while (*first == 8) first = file + first[2] / 4;
    obj *o = new_object(file + *first / 4, how, file, 0);
    s16 palette = share_palette(guest_of(file) + S32(0x8009034c + (u16)chr * 4) + 4, 256, 0);
    if (palette < 0) leave();
    o->palette = palette - 128;
    o->chr = chr;
    if (chr == 11 || chr == 12) o->look |= 0x2000;
    o->flags |= 0x40;
    if (chr != 12) o->look |= (u16)(shown << 4);
    stand_at_ground();
    self->f3be = 0;
    return o;
}

// ---- the hero ----------------------------------------------------------------------------------------------------
struct start { s32 x, y, z, depth, flags; };                    // of a stage
PORT(80057e3c) void go_to_start(obj *o) {
    if (stage >= 2) {
        const start &s = at_address<start>(U32(0x800ae170 + level * 4))[stage - 1];
        o->x = o->was_x = s.x;
        o->y = o->was_y = s.y;
        o->z = o->was_z = s.z;
        o->depth = fighters_depth = s.depth;
        o->flags |= s.flags;
    } else {
        const s32 *s = table<s32>(0x800ae198) + level * 3;
        o->x = o->was_x = s[0];
        o->y = o->was_y = s[1];
        o->z = o->was_z = 0;
        o->depth = fighters_depth = s[2];
    }
    S32(0x800d82b4) = fighters_depth + 1;
}

PORT(80040da4) void make_hero_object(void) {
    if (U16(0x800d7f58) != hero_kind && (U16(0x800d80e4) != 6 || U16(0x800d82ee) == 1)) U16(0x800d7f58) = hero_kind;
    obj *o = make_fighter(hero_kind, 1, 0, at_address<s32>(U32(0x800d7f2c)), 0);
    o->slot = HERO_SLOT;
    o->tag = 1;
    o->depth = fighters_depth;
    hero_obj = o;
    o->height = S32(0x800ac950);
    stand_aside(o);
    self->me = hero_obj;
    start_script(0);
}
PORT(80040b64) void put_hero(void) {
    u16 pid = self->pid;
    self->pid = 1;
    make_hero_object();
    self->pid = pid;
    ptr<proc> p = spawn(1, begin_hero);
    hero = p;
    p->me = hero_obj;
    p->f3e8 = 36;
    memset(&p->buttons, 0, 0xa0);
    hero->ground = 0;
    keeps_health = 0;                                           // all the same, he has all his health
    hero->buttons = &pad_now;
    insert(hero_obj, &scene);
    go_to_start(hero_obj);
    hero_obj->chr = 4;
    hero_obj->speed = hero_obj->f58 = hero_obj->fall = 0;
    hero_obj->flags |= 0x1000;
    hero->f356 = hero->health = HEALTH;
    own_colours();
}
PORT(80040ae8) void make_hero(void) {
    S16(0x800d82d2) = table<u16>(0x800acc88)[hero_kind];
    put_hero();
    own_colours();
}

// ---- the enemies ---------------------------------------------------------------------------------------------------
// The level's list says who comes where: a number for what to do, and what belongs to it.
enum order { COMES, COMES_HANGING, SET_2, TOGETHER, PAUSE, ONLY_IF = 6, SET_7, SET_8, UNLESS_OPEN, LIST_END = 0xffff };
enum where { OUT_OF_SIGHT, NEAR, ANYWHERE };
struct entry { s32 order, x, y, z, chr, count, where; };
GLOBAL(s16, most_foes, 0x800d7830);
GLOBAL(s32, one_hangs, 0x800d7b24);
GLOBAL(s32, next_x, 0x800d7b80);
GLOBAL(s32, next_y, 0x800d7b84);
GLOBAL(s32, next_z, 0x800d7b88);
GLOBAL(s32, together, 0x800d7b8c);
GLOBAL(s32, next_kind, 0x800d7b94);
GLOBAL(s32, next_state, 0x800d7b98);
GLOBAL(s32, next_hangs, 0x800d7b9c);

PORT(80039a1c) void usual_entry(void) {
    together = 1;
    S32(0x800d7b90) = -1;
    next_kind = next_state = 0;
}
PORT(80039a3c) s32 bring_in(s16 n, s16 chr) {
    for (s32 i = 0; i < most_foes; i++) {
        if (find_process(2 + i, 0xffff) || find_process(0x71 + i, 0xffff)) continue;
        self->a0 = next_z << 8;
        self->a1 = next_state;
        self->a2 = chr;
        self->a3 = n;
        self->a4 = next_kind;
        self->me.at = FOE_SLOT + i;
        self->script.at = 0;
        self->a8 = next_x * -256;
        self->a9 = S32(0x800d7f94) = next_y * -256;
        spawn(0x71 + i, begin_foe);
        return 1;
    }
    return 0;
}

NOT_TRIED(8003955c, it never ends)
PORT(8003955c) void place_foes(void) {
    s32 pause = 0;
    one_hangs = 0;
    while (S32(0x800d76cc)) sleep(2);
    for (;; sleep(2)) {
        sleep(1);
        s32 wide = eye_distance * 160 / S32(0x800d7680), high = eye_distance * 120 / S32(0x800d7680);
        s32 left = view->t[0] - wide, right = view->t[0] + wide, top = view->t[1] - high, bottom = view->t[1] + high, n = -1;
        const s32 *at = at_address<s32>(U32(0x800d7e80));
        usual_entry();
        while (*at != LIST_END) {
            next_hangs = 0;
            switch (*at) {
            case SET_2: S32(0x800d7b90) = at[1]; at += 2; continue;
            case TOGETHER: together = at[1]; at += 2; continue;
            case PAUSE: pause = at[1]; at += 2; continue;
            case SET_7: next_kind = at[1]; at += 2; continue;
            case SET_8: next_state = 1; at++; continue;
            case ONLY_IF:
                at++;
                one_hangs = 0;
                n++;
                if (!(S16(0x800d7e0c) & *at)) { at += 7; continue; }
                break;
            case UNLESS_OPEN:
                if (U8(0x8013bf48)) { at += 7; continue; }
                // falls through
            case COMES_HANGING: next_hangs = 1; // falls through
            case COMES:
                one_hangs = *at == COMES_HANGING;
                n++;
                break;
            }
            const entry &e = *(const entry *)at;
            at += 7;
            next_x = e.x;
            next_y = e.y;
            next_z = e.z;
            bool near_by = e.x >= left - 1000 && right + 1000 >= e.x && e.y >= top - 400 && bottom + 400 >= e.y;
            bool in_sight = left - 40 < e.x && e.x < right + 40 && top - 40 < e.y && e.y < bottom + 40;
            if (e.where == ANYWHERE || (near_by && (e.where == NEAR || !in_sight))) {
                standing &s = standings[n];
                if (s.left == -1) { s.left = e.count; s.now = s.wait = 0; s.together = together; }
                else s.wait--;
                if (s.left > 0 && s.now < s.together && s.wait <= 0 && bring_in(n, e.chr)) { s.left--; s.now++; s.wait = pause; }
            }
            usual_entry();
        }
    }
}

TRY_WHEN(begin_foe, (u16)self->a2 < 35 && U32(U32(0x8009043c + (u16)self->a2 * 4)) >> 24 == 0x80)
PORT(80039b50) void begin_foe(void) {
    if (self->pid - 0x71u < 4) self->pid -= 0x6f;
    s32 kind = self->script.at, slot = self->me.at, x = self->a8, y = self->a9, z = self->a0, n = self->a3;
    u16 chr = self->a2, state = self->a1;
    memset(&self->buttons, 0, 0xa0);
    self->f39c = kind;
    self->f3a0 = next_hangs;
    self->f3d0 = self->a4;
    obj *o = make_fighter(chr, 1, 0, at_address<s32>(U32(U32(0x8009043c + (s16)chr * 4))), 0);
    table<ptr<obj>>(0x8012e978)[self->pid] = {guest_of(o)};
    table<ptr<proc>>(0x8012e9c8)[self->pid] = self;
    self->me = o;
    self->ground = y;
    self->foe_obj = hero_obj;
    self->foe = hero;
    self->health = table<u16>(0x800ac8f8)[o->chr];
    if (o->chr == 18) self->f3ac = 1;
    if (o->chr == 17 || o->chr == 27 || o->chr == 29) S32(0x800d8100) = guest_of((proc *)self);
    o->slot = slot;
    o->depth = fighters_depth;
    o->height = table<s32>(0x800ac940)[o->chr];
    stand_aside(o);
    insert(o, &scene);
    self->state = state == 1 ? 0x400 : 0;
    o->path = 0;
    o->x = o->was_x = x;
    o->y = o->was_y = y;
    o->z = o->was_z = z;
    o->speed = o->fall = 0;
    o->flags = 0x1040;
    o->ff8 = n;
    o->look |= 0x12;
    stop(o);
    set_rate(2);
    if (o->chr == 7) become(foe_arrives);
    if (o->chr == 2 || o->chr == 5 || o->chr == 15) o->flags |= 0x100;
    start_script(0);
    if (self->f39c & 0x8000) become(wait_on_rope);
    foe = self;
    foe_obj = self->me;
    become(foe_arrives);
}

// ---- what scripts and hits switch on and off ------------------------------------------------------------------------
PORT(80039f94) void see_through(void) { self->me->look |= 0x2000; }
PORT(80039fbc) void solid(void) { self->me->look &= ~0x2000; }
PORT(80039fe4) void hide(void) { self->me->look |= HIDDEN; }
PORT(8003a00c) void unhide(void) { self->me->look &= ~HIDDEN; }
PORT(8003a0d4) void look_100(void) { self->me->look |= 0x100; }
PORT(8003a0fc) void script_puff(void) { spawn(0x100, puff); }
PORT(8003a034) void step_back(void) {
    self->me->x -= 0x19000;
    obj *o = self->me;
    if (o->chr != 11) return;                                   // who stays between two walls
    if (o->x < 0x5d00) o->x += 0x32000;
    if (o->x > 0x333cb) o->x -= 0x32000;
}

// ---- who may stay --------------------------------------------------------------------------------------------------
NOT_TRIED(80081aac, it never ends)
PORT(80081aac) void choose_nearest(void) {                      // once a second. The others keep back
    enum { A_SECOND = 60, WAITS = 0x8000, NOBODY = 0x100 };
    for (;;) {
        sleep(A_SECOND);
        if (!hero) continue;
        s32 least = 0x7fffffff;
        proc *nearest = nullptr;
        for (s32 n = 0; n < 3; n++) {
            proc *p = find_process(2 + n, 0xffff);
            if (!p) continue;
            p->f3ac = 1;
            if (p->f39c & WAITS || p->action == FROZEN || p->me->look & NOBODY) continue;
            s32 away = absolute(hero->me->x - p->me->x);
            if (away < least) { least = away; nearest = p; }
        }
        if (nearest) nearest->f3ac = 0;
    }
}
PORT(80081fc0) void remove_fighter(proc *p) { take_out(p->me, &scene); kill(p); }
TRY_WHEN(remove_far, self->pid != 1)
PORT(80081bc0) void remove_far(proc *p) {
    enum { STAYS = 4, LIES_FAR = 0x1f400, WAITS = 0x8000, SIDE = 1600, UP = 320 };
    s32 pictures = eye_distance / S32(0x800d7680), wide = pictures * 160 + SIDE, high = pictures * 120 + UP;
    s32 x = -view->t[0], y = -view->t[1], away = absolute(hero->me->x - p->me->x);
    s32 chr = p->me->chr;
    if (p->state & STAYS || chr == SCORPION || chr == SAREENA || chr == WIND_GOD || chr == 7) return;
    if (p->action == DEAD && away > LIES_FAR && !(p->f39c & WAITS) && S32(0x800d80e0) != 1) {
        standings[p->me->ff8].now--;
        remove_fighter(p);
    }
    const obj *o = p->me;
    s32 at_x = o->x >> 8, at_y = o->y >> 8;
    if (y + high < at_y && one_hangs) standings[o->ff8].now--;
    else if (x + wide < at_x || at_x < x - wide || y + high < at_y || at_y < y - high) { standings[o->ff8].now--; standings[o->ff8].left++; }   // he comes again
    else return;
    remove_fighter(p);
}
PORT(80082000) void remove_fighters(void) { for (int n = 2; n < 5; n++) if (proc *p = find_process(n, 0xffff)) remove_fighter(p); }
NOT_TRIED(8008206c, it never ends)
PORT(8008206c) void remove_far_ones(void) {
    for (;;) {
        sleep(1);
        if (hero) for (int n = 2; n < 5; n++) if (proc *p = find_process(n, 0xffff)) remove_far(p);
    }
}
