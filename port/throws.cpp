// One takes hold of the other, and throws him. While he holds him the thrower plays the pictures of both.
#include "specials.h"

TRY_AS(1, 3)

enum { HOLDS = 0x504, IS_THROWN = 0x304, OF_HERO = 38 };

// ---- the one who is thrown -------------------------------------------------------------------------------------------
PORT(80078a38) void send_foe(u16 how, addr func) {
    if (how == 1) not_pushed = 64;
    stop(self->foe_obj);
    set_may(self->foe_obj, 0x800acb80);
    proc *he = self->foe;
    he->action = 0;
    he->f3be |= 4;
    send(self->foe, func);
}
PORT(80078730) void be_held_still(void) {                       // as long as the other does the same
    enum { NO_GROUND = 0x7530 };
    self->action = HOLDS;
    do sleep(1); while (self->a9 == self->foe->action);
    s32 y = self->ground;
    if (y >= NO_GROUND) y = self->me->y;
    self->me->y = y;
    end_move(self->me);
}
PORT(800786d8) void hold(u16 action) {
    self->action = action;
    send_foe(1, AT(be_held_still));
    self->foe->a9 = action;
}
LIMITS(80078aec, 0: 0..1, 1: 0..60)
PORT(80078aec) u32 script_for_thrown(u16 list, s16 n) {
    ptr<s32> had = thrown->script;
    acting_as he(thrown);
    set_script(list, n);
    u32 script = self->script.at;
    self->script = had;
    return script;
}
PORT(8007867c) void let_fly(addr how) {
    send_foe(0, how);
    self->foe->in_air = 1;
    self->me->look &= ~0x100;
    self->foe->script.at = self->a9;
}
static void hit_ground(void) {
    sound(0x10);
    sound(0x23);
    shake_a_little();
}
static void be_thrown(u16 harm, s32 speed, s32 rise, s32 gravity = 0x7851) {
    enum { AS_IT_IS = 0xfff };
    obj *o = self->me;
    self->a6 = 0;
    jump(o, speed, rise, gravity, AS_IT_IS, -1);
    take_health(self, &harm);
    turn_round(o);
    not_pushed = 0;
}
PORT(8007821c) void be_thrown_flat(void) {
    be_thrown(30, 0x9e666, -0xe199, 0x9666);
    self->action = IS_THROWN;
    lie_and_get_up();
}
PORT(800782b4) void be_thrown_after_blows(void) { hit_ground(); be_thrown(15, 0x56666, -0x5a3d7); lie_and_get_up(); }
PORT(80078380) void be_thrown_burning(void) { hit_ground(); be_thrown(40, 0x48000, -0x5a3d7); lie_and_get_up(); }
PORT(8007844c) void be_thrown_low(void) { hit_ground(); be_thrown(30, 0x48000, -0x3c28f); lie_and_get_up(); }
PORT(80078518) void be_thrown_hard(void) { hit_ground(); be_thrown(40, 0x56666, -0x5a3d7); lie_and_get_up(); }
PORT(800685f4) void be_thrown_away_burnt(void) {
    obj *o = self->me;
    play_voice(12, 0, my_side(), self->me->chr);
    take_hit(HIT, 0, 0, 0);
    self->a6 = 0;
    jump(o, 0x56666, -0x3c28f, 0x7851, 0xfff, -1);
    lie_and_get_up();
}

// ---- the one who throws ----------------------------------------------------------------------------------------------------
PORT(800787b8) void reach_out(u16 frames) { set_script(0, 35); play_on(frames); }
PORT(800787f0) void take_hold(obj *o) {
    begin_move(o);
    S16(0x800d813e) = 0;
    S16(0x800d811c) = 0;
    play_voice(11, 0, my_side(), self->me->chr);
    not_pushed = 0x300;
    self->a9 = thrown != hero ? script_for_thrown(0, OF_HERO) : script_for_thrown(1, table<s16>(0x800af35c)[o->chr]);
    self->a8 = thrown->me.at;
    set_script(0, 35);
    drop_parts();
    proc *me = self;
    me->foe = thrown;
    me->foe_obj = thrown->me;
    thrown->me->look |= 0x100;
    {
        acting_as he(thrown);
        face_foe(thrown->me);
        own_colours();
        clear_move();
        self->me->look &= ~HIDDEN;
        drop_parts();
        self->foe = me;
        self->foe_obj = me->me;
    }
    if (me == hero) busy = 1;
    hold(HOLDS);
}
LIMITS(800789a8, 1: 0..20, 2: 0..60)
PORT(800789a8) void take_hold_for(obj *o, s16 script, s16 his_script) {     // a special move
    begin_special(o);
    ptr<s32> had = self->script;
    self->a9 = script_for_thrown(0, his_script);
    self->script = had;
    self->a8 = self->foe_obj.at;
    set_script(1, script);
    hold(HOLDS);
    not_pushed = 48;
}
PORT(80077620) void fall_and_land(void) {
    self->a6 = 0;
    jump(self->me, 0, 0x168f5, 0x7851, 0xfff, -1);
    land();
}

NOT_TRIED(80077554, it goes on where a list of the characters says. Those are tried)
PORT(80077554) void throw_him(void) {
    busy = 1;
    become_at(U32(0x800af2e4 + self->me->chr * 4));
}
static void let_hero_through(bool on) { hero_obj->look = on ? hero_obj->look | 0x80 : hero_obj->look & ~0x80; }
PORT(80077a3c) void throw_1(void) {                             // the hero's
    obj *o = self->me;
    give_points(thrown, 12);
    { acting_as he(thrown); drop_load(self->me); drop_form(self->me); }
    take_hold(o);
    thrown->me->look |= 0x8000;
    reach_out(3);
    sleep(3);
    play_both();
    sleep(8);
    thrown->me->look &= ~0x8000;
    go_behind();
    play_both(); sleep(4);
    play_both(); sleep(4);
    play_both(); sleep(4);
    play_both();
    let_fly(AT(be_thrown_flat));
    sleep(2);
    play(o);
    sleep(4);
    play(o);
    sleep(30);
    play_on(4);
    turn_round(o);
    end_move(o);
}
static void smash_him(void) {
    play_both_on(5);
    sound(0x10);
    sound(0x23);
    u16 harm = 15;
    take_health(hero, &harm);
    shake_a_little();
}
PORT(80077bd0) void throw_2(void) {                             // twice to the ground first
    obj *o = self->me;
    take_hold(o);
    let_hero_through(true);
    reach_out(3);
    sleep(3);
    play_both();
    sleep(8);
    go_behind();
    smash_him();
    smash_him();
    play_both_on(5);
    let_hero_through(false);
    let_fly(AT(be_thrown_after_blows));
    sleep(12);
    play(o);
    sleep(5);
    turn_round(o);
    end_move(o);
}
PORT(80077d4c) void throw_3(void) {
    obj *o = self->me;
    take_hold(o);
    let_hero_through(true);
    reach_out(3);
    sleep(3);
    play_both();
    sleep(8);
    go_behind();
    play_both_on(6);
    let_hero_through(false);
    let_fly(AT(be_thrown_low));
    sleep(12);
    play(o);
    sleep(5);
    turn_round(o);
    end_move(o);
}
static void turn_and_end(obj *o, s32 wait) {
    sleep(wait);
    play_on(3);
    turn_round(o);
    end_move(o);
}
PORT(80077e18) void throw_4(void) {
    obj *o = self->me;
    take_hold(o);
    reach_out(3);
    go_behind();
    sleep(3);
    play_both_on(6);
    let_fly(AT(be_thrown_low));
    turn_and_end(o, 30);
}
PORT(80077e9c) void throw_burning(void) {
    obj *o = self->me;
    take_hold(o);
    one_sound(0x14b, 2);
    reach_out(3);
    sleep(3);
    proc *flames = spawn(EFFECT, burn_him);
    flames->f380 = 8;
    flames->f384 = hero.at;
    play_both();
    sleep(8);
    go_behind();
    play_both_on(4);
    let_fly(AT(be_thrown_burning));
    turn_and_end(o, 30);
}
PORT(80077f6c) void throw_5(void) {
    obj *o = self->me;
    take_hold(o);
    let_hero_through(true);
    reach_out(3);
    sleep(3);
    play_both();
    sleep(8);
    go_behind();
    play_both_on(7);
    let_hero_through(false);
    let_fly(AT(be_thrown_low));
    play(o);
    sleep(5);
    end_move(o);
}
PORT(80078028) void throw_6(void) {
    obj *o = self->me;
    take_hold(o);
    let_hero_through(true);
    reach_out(3);
    sleep(4);
    play_both();
    go_behind();
    play_both_on(4);
    let_hero_through(false);
    let_fly(AT(be_thrown_flat));
    play_on(4);
    turn_round(o);
    end_move(o);
}
PORT(800780dc) void throw_7(void) {
    obj *o = self->me;
    take_hold(o);
    reach_out(3);
    go_behind();
    sleep(3);
    play_both_on(4);
    sleep(20);
    play_both_on(4);
    let_fly(AT(be_thrown_hard));
    turn_and_end(o, 30);
}
PORT(80078170) void throw_8(void) {
    obj *o = self->me;
    take_hold(o);
    let_hero_through(true);
    reach_out(2);
    go_behind();
    play_both_on(6);
    let_hero_through(false);
    let_fly(AT(be_thrown_low));
    turn_and_end(o, 30);
}

// What he holds goes where he goes, dx before him, and plays its own pictures.
static bool holds_him(void) { self->part = hero_obj; hero_obj->owner = hero; return hero != self; }
TRY_WHEN(play_with_part, holds_him())
PORT(8006d004) void play_with_part(s32 dx, s32 dy) {
    play(self->me);
    obj *part = self->part, *me = self->me;
    acting_as it(part->owner);
    play(part);
    part->x = me->x + (part->flags & MIRRORED ? -dx : dx);
    part->y = me->y + dy;
}

// ---- special moves begin like this -------------------------------------------------------------------------------------------------
PORT(800729e8) void begin_special(obj *o) {
    stop(o);
    face_foe(o);
    o->look |= 4;
    go_in_front();
    self->f3be |= 0x10;
    set_may(self->me, 0x800acb80);
}
PORT(80072b14) void land_and_end(void) { land(); end_move(self->me); }
PORT(80072a54) void drop_and_end(void) {
    self->a6 = 0;
    jump(self->me, 0, 0, 0x7851, 0xfff, -1);
    become(land_and_end);
}
