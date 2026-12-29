// The hero's ice: what he throws ahead, upwards and at the floor, the statue he leaves behind, and the great
// blast that freezes everybody.
#include "level.h"
#include "specials.h"

TRY_AS(1, 1)

enum { ICE = 0x700, AFTER_IMAGES = 0x123, SPLINTERS_OF_ICE = 0xf74, ICE_X = 0x3200 };       // proc::pid, a place in the file
enum { THROWS_ICE = 0x1a, BLASTS = 0x1f, THROWS_IN_AIR = 0x20 };                            // proc::action
enum { AHEAD, UPWARDS, AT_FLOOR };
GLOBAL(s16, aim, 0x800d7d38);
VALUES(0x800d7d38, 0..2)
GLOBAL(s32, statue_slot, 0x800d7bb0);
GLOBAL(request, hum, 0x80130260);                               // how the ice sounds while it flies

static void restart_hum(void) {
    if (channel_state(7) == 3) stop_tune(7);
    play_kept_sound(0, 7, my_side(), &hum);
}

// ---- pictures of ice --------------------------------------------------------------------------------------------------------
PORT(800735d8) void rings_before_ice(void) { spread_rings(0, 32, 64, 128, 6); leave(); }
PORT(80073614) void rings_of_ice(void) { spread_rings(0, 32, 64, 128, 13); leave(); }
static void burst_of_ice(s32 x, s32 y, s32 z, s32 picture, s32 rate, bool fades, addr rings) {
    ptr<s32> script = self->script;
    self->script.at = SPLINTERS_OF_ICE;
    self->a8 = U32(WEAPONS);
    self->a9 = picture;
    S32(0x800d7ae4) = fades;
    S32(0x800d7ae0) = rate;
    S32(0x800d8218) = x;
    S32(0x800d8224) = y;
    S32(0x800d8228) = z;
    self->f380 = x;
    self->f384 = y;
    self->f388 = 240;
    spawn(EFFECT, burst_open);
    self->script = script;
    ptr<proc> p = spawn_at(EFFECT, rings);
    p->a0 = x;
    p->a1 = y - 0xd600;
    p->a2 = z;
}
PORT(8007462c) void break_ice(void) {                           // a process: at a0, a1, a2
    self->f39c = 0x100;
    play_sound(1, 0, hum.side);
    burst_of_ice(self->a0, self->a1, self->a2, 7, 4, true, AT(rings_of_ice));
    leave();
}
static void ice_breaks_at(const obj *o) {
    self->a0 = o->x;
    self->a1 = o->y + 0x5000;
    self->a2 = o->z;
    spawn(EFFECT, break_ice);
}

// ---- as it flies: a process with the object that he has formed --------------------------------------------------------------------
PORT(80075b10) void end_shot(obj *o) { kill(o->owner); take_out(o, &scene); leave(); }
PORT(80075918) void send_ahead(obj *o, s32 speed, u16 rate) { o->speed = ahead(o, speed); set_rate(rate); }
PORT(80075b84) void show_blow(u16 blow) { self->buttons.at = blow_of(self->me, blow); }       // the computer looks at it
LIMITS(80075958, 1: 0..27)
PORT(80075958) u16 fly_until_it_hits(obj *o, u16 blow) {
    s32 left = 64;
    self->f380 = self->a6;
    show_blow(blow);
    u16 hit;
    do {
        sleep(1);
        hum.side = my_side();
        change_tune(7, &hum);
        animate();
        if (is_out_of_view(self->me)) end_shot(o);
        if (left-- < 0) end_shot(o);
        if (self->f380) guest<>(self->f380);
        show_blow(blow);
        hit = hits_with(o, blow);
        grey(self->me, left * 2);
    } while (hit == NO);
    return hit;
}
PORT(80074744) void ice_hits(void) {
    obj *o = self->me;
    self->f39c = 0x100;
    play_sound(1, 0, hum.side);
    self->action = 0x500;
    self->me->fall = 0;
    self->me->speed = 0;
    s32 y = o->y;
    if (aim == UPWARDS) y = self->me->y - 0x1e00;
    else if (aim == AT_FLOOR) y += 0xc800;
    o->y = y;
    o->x = hero->foe_obj->x;
    burst_of_ice(o->x + (self->me->flags & MIRRORED ? ICE_X : -ICE_X), y, self->me->z, 7, 4, true, AT(rings_of_ice));
    end_shot(o);
}
PORT(800743cc) void fly_as_ice(void) {
    enum { FAST = 0x90000, ASKEW = 0x65d2c, FLOOR_AHEAD = 0x122 };
    self->f39c = 0x100;
    self->script.at = U32(WEAPONS) + U32(U32(WEAPONS) + 0xfbc);
    send_ahead(self->me, aim == AHEAD ? FAST : ASKEW, 4);
    u16 blow = 19;
    if (aim == UPWARDS) {
        self->me->fall = -absolute(self->me->speed);
        blow = 21;
    } else if (aim != AHEAD) {
        obj *o = self->me;
        s32 floor = floor_under(48, (o->x >> 8) + (o->flags & MIRRORED ? -FLOOR_AHEAD : FLOOR_AHEAD), o->y >> 8);
        if (floor != -1) {                                      // it freezes, and whoever comes slips
            self->a0 = floor;
            spawn(ANYBODY, ice_on_floor);
            play(self->me);
            sleep(2);
            play(self->me);
            sleep(2);
            end_shot(self->me);
        }
        self->me->fall = absolute(self->me->speed);
        blow = 22;
    }
    self->a6 = 0;
    fly_until_it_hits(self->me, blow);
    become(ice_hits);
}
static bool has_formed_ice(void) { self->a8 = self->me.at; return true; }
TRY_WHEN(let_ice_fly, has_formed_ice())
PORT(800758bc) void let_ice_fly(addr func) {
    ptr<proc> p = spawn_at(ICE, func);
    p->foe_obj = self->foe_obj;
    p->foe = self->foe;
    obj *ice = at_address<obj>(self->a8);
    p->me = ice;
    ice->tag = ICE;
    p->buttons = nullptr;
    self->part = nullptr;
}

// ---- he throws it --------------------------------------------------------------------------------------------------------------------------
PORT(80075f14) void begin_own(u16 how, u16 action, u16 turns, obj *o) {
    if (how == 0) begin_special(o);
    if (how <= 1) self->action = action;
    if (how == 1 || how == 2) begin_move(o);
    if (turns == 1) turn_round(o);
}
PORT(80074070) void end_throw(void) { busy = 0; end_move(self->me); }
static void play_the_ice(void) {                                // one picture of what he has formed
    ptr<obj> me = self->me;
    self->me.at = self->a8;
    play(at_address<obj>(self->a8));
    self->me = me;
}
static void lower_his_hands(void) {
    static const u8 waits[] = {0, 2, 2, 3, 4, 5, 5};
    for (u8 wait : waits) { play(self->me); if (wait) sleep(wait); }
    end_throw();
}
TRY_WHEN(throw_at_once, has_formed_ice())
PORT(800740d0) void throw_at_once(void) {                       // if somebody stands right before him
    play_the_ice();
    obj *o = self->me;
    o->tag = ICE;
    if (!hits(24)) {
        self->me->tag = 0;
        sleep(2);
        return;
    }
    self->me->tag = 0;
    at_address<obj>(self->a8)->look |= HIDDEN;
    let_ice_fly(AT(ice_hits));
    lower_his_hands();
}
static void tilt_ice(s16 tilt) {
    obj *ice = self->part;
    bool turned = self->me->flags & MIRRORED;
    S16(guest_of(ice) + 0x4e) = turned ? -tilt : tilt;
    ice->off_x = !tilt ? 0 : turned ? 108 : -108;
    ice->off_y = 0;
}
PORT(80073508) void throw_ice(u16 how) {                        // 0 standing, 1 the great blast, 2 in the air
    if (how >= 3) { end_move(self->me); return; }
    become_at(table<u32>(0x800af280)[how]);
}
PORT(80073650) void throw_ice_standing(void) {
    static const struct { s16 script; s32 x, y; s16 tilt; s16 side, down; } ways[] = {
        {36, 0x7000, 0x55f0, 0, 216, 84}, {44, 0x5dc0, 0x1388, -512, 184, 22}, {45, 0x6590, 0x84d0, 512, -124, 0}};
    obj *o = self->me;
    if (find_process(ICE, 0xffff)) end_move(self->me);
    if (self->action == THROWS_ICE) end_move(self->me);
    s32 cost = aim == AT_FLOOR ? 96 : 32;
    if (self->f356 < cost) end_move(self->me);
    self->f356 -= cost;
    begin_own(1, THROWS_ICE, 0, o);
    busy = 1;
    if (aim != UPWARDS && aim != AT_FLOOR) aim = AHEAD;
    const auto &first = ways[aim];
    play_script(3, first.script);
    restart_hum();
    s32 ice = self->a8;
    burst_of_ice(self->me->x + ahead(o, first.x), self->me->y + first.y, self->me->z, 6, 2, false, AT(rings_before_ice));
    self->a8 = ice;
    sleep(2);
    play(self->me);
    const auto &way = ways[aim];                                // it is everybody's: another one may throw by now
    tilt_ice(way.tilt);
    step(self->part, way.side, way.down);
    if (aim == AHEAD) throw_at_once(); else play_the_ice();
    if (aim == UPWARDS) {
        self->me->tag = ICE;
        let_ice_fly(hits(27) ? AT(ice_hits) : AT(fly_as_ice));
        self->me->tag = 0;
    } else let_ice_fly(AT(fly_as_ice));
    lower_his_hands();
}
PORT(80073d0c) void throw_ice_in_air(void) {
    enum { COST = 32 };
    obj *o = self->me;
    if (find_process(ICE, 0xffff)) end_move(self->me);
    if (self->action == THROWS_IN_AIR) end_move(self->me);
    if (self->f356 < COST) { busy = 0; set_may(o, MAY_JUMPING); become(drop_and_end); }
    self->f356 -= COST;
    begin_own(0, THROWS_IN_AIR, 0, o);
    busy = 1;
    play_script2(4, 12);
    S32(0x800d8218) = 0x7000;
    S32(0x800d8224) = 0x55f0;
    restart_hum();
    S32(0x800d7ae4) = 0;
    S32(0x800d7ae0) = 2;
    sleep(2);
    play(self->me);
    self->a0 = ahead_of(self->me, 0x2a00);
    self->a1 = self->me->y + 0x2d00;
    self->a2 = self->me->z;
    spawn(EFFECT, break_ice);
    step(self->part, 192, 56);
    aim = AHEAD;
    let_ice_fly(AT(fly_as_ice));
    set_script(1, 12);
    next_part();
    next_part();
    next_part();
    play_on(4);
    busy = 0;
    set_may(o, MAY_JUMPING);
    become(drop_and_end);
}
PORT(80072654) void ice_ahead(void) {
    if (hero->me->y < hero->ground) throw_ice(2);
    aim = AHEAD;
    throw_ice(0);
}
PORT(800726a4) void ice_upwards(void) { aim = UPWARDS; throw_ice(0); }
PORT(800726cc) void ice_at_floor(void) { aim = AT_FLOOR; throw_ice(0); }

// ---- he jumps back and leaves a statue: whoever touches it freezes -------------------------------------------------------------------------------
PORT(80076740) u16 statue_touches(void) {
    enum { DEAD_ONE = 0x502 };
    blocked = 0;
    s16 top = top_of(self->me), bottom = bottom_of(self->me), left = left_of(self->me), right = right_of(self->me);
    bottom += bottom - top;
    right += (right - left) / 3;
    left -= (right - left) / 3;
    for (int n = 0; n < 4; n++) {
        proc *p = find_process(2 + n, 0xffff);
        if (!p || p->action == DEAD_ONE || !p->health) continue;
        s16 his_top = top_of(p->me), his_bottom = bottom_of(p->me), his_left = left_of(p->me), his_right = right_of(p->me);
        if (his_right < left || his_bottom < top || right < his_left || bottom < his_top) return NO;
        if (p->me->chr != FIRE_GOD && p->me->chr != SHINNOK) {
            hero->foe_obj = p->me;
            hero->foe = p;
            set_may(self->foe_obj, NOTHING);
            make_do(AT(be_frozen), p);
        }
        if (p->me->chr == FIRE_GOD) {                           // it only melts
            sound(0x145);
            ptr<proc> flames = spawn(0x28, burn_where_he_was);
            flames->f380 = 8;
            flames->f388 = -0xa00;
            flames->f384 = self.at;
        }
        return YES;
    }
    return 0;
}
static bool has_statue(void) { return (u32)statue_slot < 1300; }
TRY_WHEN(break_statue, has_statue())
PORT(800765b8) void break_statue(void) {
    ice_breaks_at(self->me);
    sleep(6);
    free_slot(statue_slot);
    take_out(self->me, &scene);
    leave();
}
TRY_WHEN(tremble, has_statue())
PORT(80076650) void tremble(s16 times) {
    obj *o = self->me;
    do for (int way = 0; way < 2; way++) {
        o->x += way ? -0x300 : 0x300;
        for (int n = 0; n < 3; n++) {
            sleep(1);
            if (statue_touches() == YES) break_statue();
        }
    } while (--times > 0);
}
PORT(80076250) void stand_as_statue(void) {
    u32 file = U32(WEAPONS);
    const obj *of = self->me;
    s16 palette = share_palette(file + 0x39608, 256, 0);
    self->f380 = of->tag;
    set_script(0, 0);
    obj *o = new_object(table<s32>(file), 0, table<s32>(file), 1);
    put_with(hero->me, o);
    o->z = hero->me->z;
    o->flags = hero->me->flags;
    o->chr = hero->me->chr;
    statue_slot = reserve_slot(128, 128);
    if (statue_slot < 0) leave();
    o->slot = statue_slot;
    self->ground = 0;
    o->path = 0;
    o->speed = 0;
    o->fall = 0;
    o->look = PLAIN;
    o->height = 110;
    o->palette = palette - 128;
    o->gravity = 0x7851;
    other_colours();
    insert(o, &scene);
    show(o, of->shown);
    ice_breaks_at(self->me);
    self->a8 = 10;
    do { step(o, -3, 0); sleep(1); } while (--self->a8);
    for (int n = 0; n < 42; n++) {
        sleep(1);
        if (statue_touches() == YES) become(break_statue);
    }
    tremble(6);
    become(break_statue);
}
PORT(800760c4) void leave_statue(void) {
    GLOBAL(s32, last_statue, 0x800d7dd0);
    obj *o = self->me;
    stop(o);
    o->look |= 4;
    go_in_front();
    self->f3be |= 0x10;
    set_may(self->me, NOTHING);
    self->action = 0x202;
    last_statue = now;
    ptr<proc> p = spawn(0x204, stand_as_statue);
    p->foe_obj = self->foe_obj;
    p->foe = self->foe;
    set_script(0, 27);
    self->script++;
    set_speed(o, backwards(self->me, 0x64ccc));
    self->a6 = 0;
    jump(o, 13, -0x60000, 0x7851, 3, -1);
    self->action = 0x304;
    face_foe(o);
    set_script(0, 26);
    play(o);
    sleep(3);
    end_move(o);
}

// ---- the great blast ------------------------------------------------------------------------------------------------------------------------------------
struct glow_ball { mesh m; face faces[2]; lights colours[2]; svec turn; };
static void place_ball(mesh *m) {                               // between his hands
    const obj *o = self->me;
    m->place.t[0] = (o->x + (o->flags & MIRRORED ? 0x3000 : -0x3000)) >> 8;
    m->place.t[1] = (o->y - 0x7100) >> 8;
    m->place.t[2] = (o->z - 0x200) >> 8;
}
static void change_light(lights *l, int by) {
    for (int half = 0; half < 2; half++) for (u32 &corner : l[half].at) {
        u8 *light = (u8 *)&corner;
        light[0] += 7 * by;
        light[1] += 8 * by;
        light[2] += 10 * by;
    }
}
static void place_ice_ball(obj *ice) {
    ice->x = hero->me->x + (self->me->flags & MIRRORED ? ICE_X : -ICE_X);
    ice->y = hero->me->y + 0x6400;
    ice->z = hero->me->z - 0x100;
}
static void freeze_everybody(void) {
    enum { NEAR = 0x12fff, HEAVY = 0x200, GONE = 0x100 };
    for (int n = 0; n < 4; n++) {
        proc *p = find_process(2 + n, 0xffff);
        if (!p || p->me->chr == SHINNOK || p->me->chr == FIRE_GOD || p->me->look & GONE) continue;
        bool near_ = absolute(p->me->x - hero->me->x) <= NEAR;
        obj *o = p->me;
        o->palette = share_palette(o->file.at + table<s32>(0x800903c4)[o->chr] + 4, 256, 0) - 128;
        o->clut = palettes[128 + o->palette].clut;
        p->action = FROZEN;
        p->f3b8 = 1;
        make_do(near_ && !(p->state & HEAVY) ? U32(0x800ae230) : U32(0x800ae2c0), p);       // to pieces at once, if he is near
    }
}
static void blast_things(void) {                                // and what else there is in two of the levels
    GLOBAL(ptr<obj>, thing, 0x800d8088);
    auto near_him = [](s32 far_) { return !thing->z && absolute(thing->x - hero_obj->x) < far_; };
    if (S32(0x800d7674) && near_him(0x12d00)) send(at_address<proc>(U32(0x800d7fbc)), AT(blast_hits_guard));
    if (U8(0x800d7678) && near_him(0x25900)) U8(0x80135948) = 1;
}
TRY_WHEN(great_blast, !S32(0x800d7674) && !U8(0x800d7678))
PORT(80074918) void great_blast(void) {
    enum { HELD = 0x10, HUMS = 0x4a, STEPS = 13 };
    in_frame<glow_ball, 240, 16> ball;
    ball->turn = *table<svec>(0x800d7ad8);
    self->action = BLASTS;
    begin_move(self->me);
    busy = 1;
    set_script(0, 36);
    play(self->me);
    sleep(4);
    play(self->me);
    sleep(4);
    s16 palette = share_palette(RINGS, 256, 0);
    sound(HUMS);
    for (lights &half : ball->colours) light_ring(half, 0, 32, 64);
    make_ring(&ball->m, ball->faces, ball->colours, 128, palette - 128, false);
    RotMatrixYXZ(&ball->turn, &ball->m.place);
    place_ball(&ball->m);
    obj *o = new_blank();
    ball->m.band = hero_obj->depth;
    o->file.at = guest_of(&ball->m);
    o->flags = 0x80;
    insert(o, &scene);
    self->f34c = guest_of(o);
    s32 size = 122;
    for (int n = 0; n < STEPS; n++, size -= 6) {
        shape_ring(ball->faces, size, false);
        change_light(ball->colours, 1);
        place_ball(&ball->m);
        sleep(2);
    }
    size += 6;
    s16 white = share_palette(WHITE, 256, 0);
    ptr<obj> me = self->me;
    obj *ice = new_object(table<s32>(U32(WEAPONS) + 0x130), 0, table<s32>(U32(WEAPONS)), 1);
    self->me = me;
    s16 slot = reserve_slot(64, 64);
    if (slot < 0) end_move(self->me);
    ice->f102 = slot;
    ice->chr = SUB_ZERO;
    ice->slot = slot;
    place_ice_ball(ice);
    ice->flags = 0x40;
    ice->height = 110;
    ice->palette = white - 128;
    ice->path = 0;
    ice->speed = 0;
    ice->fall = 0;
    ice->gravity = 0x7851;
    ice->look = GLOWS;
    insert(ice, &scene);
    self->part = ice;
    set_script(1, 11);
    for (int n = 0; pad_now & HELD; n++) {                      // as long as the button is held
        play(ice);
        if (n < 5) shape_ring(ball->faces, size -= 6, false);
        place_ice_ball(ice);
        place_ball(&ball->m);
        sleep(4);
    }
    stop_sound(HUMS);
    for (int n = 0; n < 10; n++) {
        if (!(n & 1)) { sound(0x4b); play(ice); }
        size += 15 + n * 4;
        shape_ring(ball->faces, size, false);
        if (n == 5) { spawn(EFFECT, flash); blast_things(); freeze_everybody(); }
        change_light(ball->colours, -1);
        place_ball(&ball->m);
        sleep(2);
    }
    self->part = nullptr;
    self->f34c = 0;
    free_slot(slot);
    take_out(o, &scene);
    take_out(ice, &scene);
    end_move(self->me);
}
