// The special moves of the computer's fighters, as their lists of choices name them (see foes.cpp).
#include "specials.h"

TRY_AS(2, 3)

// ---- the god of water ---------------------------------------------------------------------------------------------------
GLOBAL(s32, last_sink, 0x800d75ac);
PORT(8001f194) void do_spit(void) { spit(); done(); }
PORT(8001f1bc) void do_columns(void) {
    if (!find_process(SHOT, 0xffff)) raise_columns(); else sleep(1);
    done();
}
PORT(8001f208) void do_sink(void) {
    if (now - last_sink < 200) done();
    last_sink = now;
    sink();
    done();
}
PORT(8001f260) void do_sink_again(void) { last_sink = now; sink(); done(); }
PORT(8001f294) void do_ball(void) { throw_ball_ahead(); done(); }
PORT(8001f2bc) void do_ball_down(void) { self->me->look &= ~HIDDEN; throw_ball_down(); done(); }

// ---- everybody ---------------------------------------------------------------------------------------------------------------
PORT(8001f300) void do_throw(void) {
    enum { WALL = 260, REACH = 80 };
    if (hero_in_air() == NO && can_throw(self->me, REACH) == YES && wall_between_us(self, WALL) == NO) {
        thrown = hero;
        throw_him();
    }
    done();
}

// ---- the god of fire ------------------------------------------------------------------------------------------------------------
PORT(8001f394) void do_burning_uppercut(void) { burning_uppercut(); done(); }
PORT(8001f3bc) void do_rise(void) { rise_and_come_down(); done(); }
PORT(8001f3e4) void do_hold_and_burn(void) {
    if (wall_between_us(self, 300) == YES) done();
    if (hero_in_air() == NO) hold_and_burn();
    done();
}
PORT(8001f448) void do_burst(void) { make_burst_ahead(); done(); }
PORT(8001f470) void do_breathe(void) { breathe_fire(); }

// ---- Kia and Jataaka ------------------------------------------------------------------------------------------------------------------
PORT(8001f490) void do_blade(void) { throw_blade(); done(); }
PORT(8001f4b8) void do_light(void) { throw_light(); done(); }
PORT(8001f4e0) void do_slash(void) { slash(); done(); }
PORT(8001f508) void do_leap_and_slash(void) { leap_and_slash(); done(); }
PORT(8001f530) void do_slash_twice(void) { slash_twice(); done(); }

// ---- guards ----------------------------------------------------------------------------------------------------------------------------------
PORT(8001f558) void do_knife(void) { throw_knife_high(); done(); }
PORT(8001f580) void do_low_knife(void) { duck(); throw_knife_low(); done(); }
PORT(8001f5b0) void do_leap_and_stab(void) { leap_and_stab(); done(); }
PORT(8001f5d8) void do_slow_blow_3(void) { slow_blow_3(); done(); }
PORT(8001f600) void do_slow_blow_2(void) { slow_blow_2(); done(); }
PORT(8001f628) void do_slow_blow_0(void) { slow_blow_0(); done(); }
PORT(8001f650) void do_go_back(void) { nothing_special_3(); become(go_far_back); }
PORT(8001f814) void do_come_near(void) { nothing_special_1(); become(come_near); }
PORT(8001f8ac) void do_go_back_too(void) { nothing_special_2(); become(go_far_back); }
PORT(8001fcf8) void do_stamp(void) { if (hero_in_air() == NO) stamp(); done(); }

// ---- Scorpion --------------------------------------------------------------------------------------------------------------------------------------
PORT(8001f6e8) void do_leap_round(void) {
    enum { BEHIND = 321, BEFORE = 551 };
    s32 left, right;
    room_beside(self->me, &left, &right);
    bool hero_right = foe_on_right(self) != NO;
    if ((hero_right ? left : right) >= BEHIND && (hero_right ? right : left) >= BEFORE) leap_round();
    done();
}
PORT(8001f77c) void do_spear(void) { throw_spear(); done(); }

// ---- the god of wind: what he does stands with his level -----------------------------------------------------------------------------------------------
NOT_TRIED(8001f7a4, it goes on in the wind)
PORT(8001f7a4) void do_wind_1(void) { if (is_in_air() == NO) guest<>(0x8013b934); done(); }
NOT_TRIED(8001f7ec, it goes on in the wind)
PORT(8001f7ec) void do_wind_2(void) { guest<>(0x8013a054); done(); }

PORT(8001f964) void do_hold_and_kick(void) { if (wall_between_us(self, 260) == NO) hold_and_kick(); done(); }

// ---- the cloaked ones: they aim ------------------------------------------------------------------------------------------------------------------------------
PORT(8001f9ac) void do_cast_ahead(void) { cast_ahead(); done(); }
PORT(8001f9d4) void do_cast_low(void) { duck(); cast_low(); done(); }
PORT(8001fa34) void do_cast_up(void) { cast_up(); done(); }
PORT(8001fa5c) void do_cast_down(void) { cast_down(); done(); }
PORT(8001fa84) void do_cast(void) {
    enum { NEAR = 450, STEEP = 128, TOO_STEEP = 511 };
    const obj *his = hero->me, *o = self->me;
    s32 away = (his->x - o->x) >> 8;
    if (his->x < o->x) away = -away;
    if (away && absolute(away) < NEAR) {
        s32 slope = (his->y - o->y) / away;
        if (slope < -TOO_STEEP || slope > TOO_STEEP) done();
        if (slope < -STEEP) become(do_cast_up);
        if (slope > STEEP) become(do_cast_down);
        if (hero_is_low() == YES) become(do_cast_low);
    }
    become(do_cast_ahead);
}

// ---- Quan Chi --------------------------------------------------------------------------------------------------------------------------------------------------------
PORT(8001fd34) void do_ball_of_light(void) {
    enum { IS_LIFTED = 0x61e, HARD = 7 };
    throw_ball_of_light();
    if (hero->action == IS_LIFTED && difficulty >= HARD) {      // he comes down again: that is the moment
        set_script(0, 0);
        set_rate(6);
        do {
            const obj *his = hero->me, *o = self->me;
            s32 away = absolute(his->x - o->x);
            bool comes = (his->speed < 0 && o->x < his->x) || (his->speed > 0 && his->x < o->x);
            if (comes && away > 0x5000 && away < 0x7800) become(do_23);
            if (comes && away > 0x2800 && away < 0x6400) become(do_22);
            animate();
            sleep(1);
        } while (hero->action != IS_LIFTED);
    }
    done();
}
PORT(800200e8) void do_whirl(void) { if (hero_reels() == NO) draw_hero_near(); done(); }
PORT(80020128) void fire_when_above(void) { if (hero->me->y + 0x8200 >= self->me->y) throw_fire_in_air(); }
PORT(800201ac) void do_pillar(void) {
    enum { IS_LIFTED = 0x61e, HARD = 7 };
    raise_pillar();
    if (hero->action == IS_LIFTED) {
        if (difficulty < HARD) become(come_near);
        jump_up(AT(fire_when_above));
        done();
    }
    done();
}
PORT(800202a0) void do_fire(void) { throw_fire_standing(); done(); }
PORT(800202c8) void do_go_and_come(void) { go_and_come(); done(); }
PORT(800202f0) void do_skull(void) { throw_skull(); done(); }

// ---- Sareena -----------------------------------------------------------------------------------------------------------------------------------------------------------------
static bool hero_stands(void) { return hero_is_low() == NO && hero_in_air() == NO; }
PORT(80020318) void do_flying_whirl(void) { flying_whirl(); done(); }
PORT(80020340) void do_kick_from_above(void) { kick_from_above(); done(); }
PORT(80020368) void do_her_shot(void) { throw_her_shot(); done(); }
PORT(80020390) void do_kick_and_step_back(void) { if (hero_stands()) kick_and_step_back(); done(); }
PORT(800203e4) void do_two_slow_kicks(void) { if (hero_in_air() == NO) two_slow_kicks(); done(); }
PORT(80020420) void do_two_slow_blows(void) { if (hero_stands()) two_slow_blows_of_hers(); done(); }
