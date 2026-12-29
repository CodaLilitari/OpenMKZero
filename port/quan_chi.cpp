// Quan Chi: skulls and spirits, the whirl that pulls the hero near, and his end, which the hero gives him.
#include "specials.h"
#include "level.h"

TRY_AS(2, 3)

enum { SPIRITS = 0x4ebd0, SPIRITS_IN_PRISON = 0x1cebc, IN_HANDS = 108 };
static bool is_he(void) { return self->me->chr == QUAN_CHI && has_file(0x800d7fb0); }
static bool forms_it(void) { return is_he() && with(&proc::f380, self.at); }

// ---- light ----------------------------------------------------------------------------------------------------------------------
PORT(8006ce34) void spread_rings(s32 r, s32 g, s32 b, s32 size, s32 frames_) {      // around a0, a1, a2
    s32 x = self->a0, y = self->a1, z = self->a2, floor = floor_under(0, x >> 8, y >> 8);
    auto colour_it = [&] { self->a4 = r; self->a5 = g; self->a6 = b; };
    if (floor != -1) {
        self->a0 = x;
        ring_grows(size, -8, 6, 4);
        S32(0x800d7dcc) = 24;
        self->a2 = z;
        colour_it();
        self->a1 = floors[floor].y << 8;
        spawn(ANYBODY, spread_flat_ring);
    }
    sleep(1);
    ring_grows(size, -1, frames_, 2);
    self->a0 = x;
    self->a1 = y;
    self->a2 = z;
    colour_it();
    spawn(ANYBODY, spread_upright_ring);
}
PORT(8006cfc8) void rings_of_quan_chi(void) { spread_rings(32, 64, 0, 80, 13); leave(); }
static void spark(s32 x, s32 up) { spark_at(x, self->me->y - up, self->me->z, AT(rings_of_quan_chi)); }

// What bursts at the hero
static void go_to_hero(s32 lower) {
    enum { BESIDE = 0x1e00 };
    stop(self->me);
    self->me->x = hero->me->x + (self->me->flags & MIRRORED ? BESIDE : -BESIDE);
    self->me->y += lower;
    one_sound(0x1c4, 4);
}
static void part_is_over(void) { take_out(self->me, &scene); free_slot(self->me->f102); leave(); }
static bool has_slot(void) { return (u16)self->me->f102 < 1300; }

// ---- away, and back beside the hero -------------------------------------------------------------------------------------------------------
TRY_WHEN(form_cloud, forms_it())
PORT(8006d0d8) void form_cloud(void) {
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 1, IN_HANDS, 84, 118, &slot, level != PRISON ? SPIRITS : SPIRITS_IN_PRISON);
    give_part(he, slot);
    show_as_part(1);
}
static void use_colours(obj *o, s32 place) {
    o->palette = share_palette(o->file.at + place, 256, 0) - 128;
    o->clut = palettes[128 + o->palette].clut;
}
TRY_WHEN(go_and_come, is_he())
PORT(8006d1b4) void go_and_come(void) {
    enum { GONE = 0x100 };
    obj *o = self->me;
    begin_move(o);
    set_script(1, 0);
    play_on(2);
    play_sound(0x1e9, 0, side_of_x(self->me->x));
    spawn(SHOT, form_cloud)->f380 = self.at;
    sleep(2);
    { acting_as it(self->part->owner); set_script(1, 1); }
    self->me->look |= GONE;
    for (int n = 0; n < 8; n++) { play_with_part(0, 0); sleep(1); }
    if (level != PRISON) {
        appear_beside_hero(o);
        { acting_as it(self->part->owner); end_of_script(66); }
        end_of_script(65);
        next_part();
        for (int n = 0; n < 3; n++) {
            if (n == 0) use_colours(o, 0x4ebd4);
            if (n == 1) { use_colours(o, 0x4ea4c); self->me->look &= ~GONE; }
            obj *cloud = self->part;
            { acting_as it(cloud->owner); play(cloud); }
            play(o);
            sleep(2);
        }
    }
    drop_parts();
}

// ---- a skull that carries the hero along -----------------------------------------------------------------------------------------------------
TRY_WHEN(form_skull, forms_it())
PORT(8006d4b0) void form_skull(void) {
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 3, IN_HANDS, 80, 80, &slot, SPIRITS);
    self->me->y -= 0x1c00;
    give_part(he, slot);
    show_as_part(3);
}
TRY_WHEN(skull_flies_back, has_slot())
PORT(8006d584) void skull_flies_back(void) {
    obj *o = self->me;
    o->speed = o->flags & MIRRORED ? 0x50000 : -0x50000;
    o->fall = -0x50000;
    for (int n = 0; n < 20; n++) { play(o); sleep(2); }
    stop_sound(0x1cd);
    part_is_over();
}
TRY_WHEN(skull_pushes_hero, has_slot())
PORT(8006d654) void skull_pushes_hero(void) {
    enum { IS_PUSHED = 0x61d };
    obj *o = self->me;
    stop(o);
    set_rate(4);
    s32 off = o->flags & MIRRORED ? 0xb400 : -0xb400;
    do {
        animate();
        o->x = hero->me->x + off;
        sleep(1);
    } while (hero->action == IS_PUSHED);
    skull_flies_back();
}
TRY_WHEN(fly_as_skull, has_slot())
PORT(8006d710) void fly_as_skull(void) {
    obj *o = self->me;
    sound(0x1cd);
    set_speed(o, ahead(o, 0x60000));
    set_rate(2);
    do {
        if (hits(18)) {
            if (blocked == 1) become(skull_flies_back);
            become(skull_pushes_hero);
        }
        animate();
        sleep(1);
    } while (!is_leaving_view(o, 60));
    stop_sound(0x1cd);
    part_is_over();
}
PORT(8006d95c) void throw_skull(void) {
    obj *o = self->me;
    begin_move(o);
    voice(0, 2);
    set_script(1, 2);
    play(o);
    spawn(SHOT, form_skull)->f380 = self.at;
    sleep(2);
    set_script(1, 2);
    ptr<proc> maker = self->part->owner;
    { acting_as it(maker); set_script(1, 3); }
    sound(2);
    for (int n = 0; n < 3; n++) { play_with_part(0, 0); sleep(4); }
    spark(ahead_of(o, 0x5a00), 0x9000);
    bool hit = hits(16);
    if (!hit) { play_with_part(0, 0); sleep(4); hit = hits(17); }
    if (!hit) { play_with_part(0, 0); sleep(4); }
    drop_part_as(maker, !hit ? AT(fly_as_skull) : blocked == 1 ? AT(skull_flies_back) : AT(skull_pushes_hero));
    play(o);
    sleep(60);
    end_of_script(67);
    play_on(3);
}

// ---- a ball that becomes faster --------------------------------------------------------------------------------------------------------------------
TRY_WHEN(form_ball_of_light, forms_it())
PORT(8006dc8c) void form_ball_of_light(void) {
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 5, IN_HANDS, 60, 60, &slot, SPIRITS);
    give_part(he, slot);
    show_as_part(5);
}
TRY_WHEN(fly_as_ball_of_light, has_slot())
PORT(8006dd48) void fly_as_ball_of_light(void) {
    obj *o = self->me;
    sound(0x1cc);
    s32 faster = ahead(o, 0x5000);
    o->speed = ahead(o, 0x20000);
    end_of_script(70);
    set_rate(2);
    bool hit;
    do {
        set_speed(o, o->speed + faster);
        if ((hit = hits(19))) break;
        animate();
        sleep(1);
    } while (!is_leaving_view(self->me, 160));
    stop_sound(0x1cc);
    if (hit) {
        go_to_hero(0x5000);
        spark(self->me->x, 0xd000);
        end_of_script(70);
        next_part();
        play_on(3);
    }
    part_is_over();
}
PORT(8006e034) void throw_ball_of_light(void) {
    obj *o = self->me;
    begin_move(o);
    voice(0, 2);
    set_script(1, 4);
    play(o);
    spawn(SHOT, form_ball_of_light)->f380 = self.at;
    sleep(2);
    set_script(1, 4);
    ptr<proc> maker = self->part->owner;
    { acting_as it(maker); set_script(1, 5); }
    for (int n = 0; n < 7; n++) {
        play_with_part(0, 0);
        sleep(4);
        if (!(n & 1)) sound(0x13);
    }
    spark(ahead_of(o, 0x5000), 0x8000);
    drop_part_as(maker, AT(fly_as_ball_of_light));
    sleep(60);
    end_of_script(69);
    play_on(3);
}

// ---- a pillar that lifts him ---------------------------------------------------------------------------------------------------------------------------
TRY_WHEN(stand_as_pillar, is_he())
PORT(8006e24c) void stand_as_pillar(void) {
    s32 slot;
    make_shot_here(self->me->chr, 7, IN_HANDS, 40, 120, &slot, SPIRITS);
    self->me->x += ahead(self->me, 0xfa00);
    spark(self->me->x, 0x4000);
    sound(0x1c8);
    set_script(1, 7);
    for (int n = 0; n < 40; n++) {
        play(self->me);
        sleep(3);
        if (!hits(n < 2 ? 20 + n : 22)) continue;
        hero->me->x = self->me->x;
        set_rate(3);
        for (int i = 0; i < 52; i++) { animate(); sleep(1); }
        break;
    }
    end_of_script(72);
    play_on(3);
    stop_sound(0x1c8);
    take_out(self->me, &scene);
    free_slot(slot);
    leave();
}
PORT(8006e4d8) void raise_pillar(void) {
    begin_move(self->me);
    set_script(1, 6);
    play_on(4);
    spawn(SHOT, stand_as_pillar)->f380 = self.at;
    play_on(4);
    sleep(80);
    play_on(4);
}

// ---- the whirl ----------------------------------------------------------------------------------------------------------------------------------------------
static bool pulls_me(void) { self->f380 = foe && foe->me ? foe.at : hero.at; return true; }
TRY_WHEN(be_drawn_near, pulls_me())
PORT(8006e54c) void be_drawn_near(void) {                       // the hero: f380 pulls him
    enum { BESIDE = 0x3c00, TREMBLES = 0x400, THERE = 0xa00 };
    obj *o = self->me;
    proc *he = at_address<proc>(self->f380);
    take_hit(HIT, 0, 1, 0);
    o->look |= 4;
    stop(o);
    set_script(0, 32);
    last_picture();
    play(o);
    s32 beside = hero->me->flags & MIRRORED ? BESIDE : -BESIDE, tremble = TREMBLES;
    bool comes = hero->me->flags & MIRRORED ? he->me->x < o->x : o->x < he->me->x;
    if (is_in_air() == YES) o->fall = 0x20000;
    auto held = [&] { return he->action != FROZEN && !(he->f3be & 4); };
    if (comes) {
        s32 far_;
        do {
            if (is_in_air() == NO) o->fall = 0;
            set_speed_to(self, o, absolute(he->me->x + beside - o->x) * 8);
            sleep(1);
            self->me->x += tremble;
            far_ = absolute(he->me->x + beside - o->x);
            tremble = -tremble;
        } while (held() && far_ > THERE);
    }
    o->x = he->me->x + beside;
    face_foe(o);
    stop(o);
    for (int n = 0; n < 20; n++) {
        sleep(1);
        self->me->x += tremble;
        tremble = -tremble;
        if (!held()) break;
    }
    end_move(o);
}
TRY_WHEN(drawn_leaf, is_he())
PORT(8006e7ac) void drawn_leaf(void) {                          // it flies towards him
    s32 slot;
    make_shot_here(self->me->chr, 12, IN_HANDS, 20, 90, &slot, SPIRITS);
    self->me->x += ahead(self->me, 0xd200);
    set_speed(self->me, ahead(self->me, -0x78000));
    self->me->y += 0x3700;
    play_script_back(3, 77);
    vanish_from(slot);
}
TRY_WHEN(blown_leaf, is_he())
PORT(8006e8c4) void blown_leaf(void) {
    s32 slot;
    make_shot_here(self->me->chr, 12, IN_HANDS, 20, 90, &slot, SPIRITS);
    self->me->x += ahead(self->me, 0x6400);
    set_speed(self->me, ahead(self->me, 0x38000));
    self->me->y += 0x3700;
    set_script(1, 12);
    play_on(3);
    vanish_from(slot);
}
PORT(8006e9e0) void draw_hero_near(void) {
    enum { WHIRL = 0x1c9 };
    obj *o = self->me;
    auto pull = [] { hero->f380 = self.at; make_do(AT(be_drawn_near), hero); };
    begin_move(o);
    set_script(1, 8);
    play_on(4);
    sound(WHIRL);
    bool hit = false;
    for (int n = 0, leaf = 1; n < 30; n++, leaf++) {
        if (leaf == 4) { spawn(SHOT, blown_leaf); leaf = 0; }
        sleep(1);
        if (!hit) hit = strike(blow_of(o, 23), 0) == YES;
        if (hit && !blocked) { pull(); break; }
    }
    set_rate(3);
    for (int n = 0, leaf = 1; n < 20; n++, leaf++) {
        if (leaf == 3) { spawn(SHOT, drawn_leaf); leaf = 0; }
        if (!hit && (hit = strike(blow_of(o, 23), 0) == YES) && !blocked) pull();
        animate();
        sleep(1);
    }
    sleep(34);
    stop_sound(WHIRL);
    end_of_script(73);
    next_part();
    play_on(4);
    if (hit && !blocked) become(by_distance);
}

// ---- fire from above, and from the ground -----------------------------------------------------------------------------------------------------------------------
TRY_WHEN(form_fire, forms_it())
PORT(8006ecb8) void form_fire(void) {                           // f384 before him
    proc *he = at_address<proc>(self->f380);
    s32 slot;
    make_shot_here(self->me->chr, 10, IN_HANDS, 110, 40, &slot, SPIRITS);
    give_part(he, slot);
    self->me->x += ahead(self->me, self->f384);
    show_as_part(10);
}
TRY_WHEN(burst_as_fire, has_slot())
PORT(8006edb8) void burst_as_fire(void) {
    go_to_hero(0x1e00);
    spark(self->me->x, 0xe000);
    set_script(1, 13);
    play_on(2);
    part_is_over();
}
TRY_WHEN(fly_as_fire, has_slot())
PORT(8006ef60) void fly_as_fire(void) {
    set_speed(self->me, ahead(self->me, 0x70000));
    set_rate(2);
    do {
        animate();
        sleep(1);
        if (hits(26)) become(burst_as_fire);
    } while (!is_leaving_view(self->me, 80));
    part_is_over();
}
static void throw_fire(s16 script, s32 before, s32 spark_x, s32 spark_up, s32 first_blow) {
    voice(0, 2);
    set_script(1, script);
    for (int n = 0; n < 3; n++) { play(self->me); sleep(3); }
    play(self->me);
    sound(0x1c3);
    ptr<proc> p = spawn(SHOT, form_fire);
    p->f384 = before;
    p->f380 = self.at;
    sleep(2);
    spark(ahead_of(self->me, spark_x), spark_up);
    ptr<proc> maker = self->part->owner;
    { acting_as it(maker); set_script(1, 10); }
    for (int n = 0; n < 2; n++) { play_with_part(before, 0); sleep(3); }
    bool hit = hits(first_blow);
    if (!hit) { play_with_part(before, 0); sleep(3); hit = hits(first_blow + 1); }
    drop_part_as(maker, hit ? AT(burst_as_fire) : AT(fly_as_fire));
}
PORT(8006f10c) void throw_fire_in_air(void) {
    begin_special(self->me);
    throw_fire(9, 0x6e00, 0x9600, 0xc000, 27);
    sleep(60);
    fall_and_land();
}
PORT(8006f42c) void throw_fire_standing(void) {
    begin_move(self->me);
    throw_fire(11, 0, 0x2800, 0xb800, 24);
    sleep(50);
    end_of_script(76);
    play_on(4);
}

// ---- his end ---------------------------------------------------------------------------------------------------------------------------------------------------------
GLOBAL(s32, hero_is_sent, 0x800d7d3c);
PORT(8006c81c) void be_hurled_away(void) {                      // up, over the edge behind them, and down
    play_voice(12, 0, my_side(), self->me->chr);
    at_me();
    spawn(ANYBODY, bleed_both_ways);
    self->in_air = 1;
    self->action = 0x504;
    self->f3be |= 4;
    self->me->look &= ~HAS_SHADOW;
    set_speed(self->me, backwards(self->me, 0x14000));
    self->me->fall = -0x100000;
    set_script(0, 30);
    set_rate(4);
    for (int n = 0, behind = 0; n < 100; n++) {
        animate();
        sleep(1);
        self->me->fall += 0xc000;
        if (self->me->fall > 0 && !behind) {
            self->me->z += 0x3c00;
            self->me->depth += 13;
            behind = 1;
        }
    }
    stop(self->me);
    kill_all(PLACER, 0xffff);
    self->pid = ANYBODY;
    for (;;) sleep(1);
}
static bool one_waits(void) { return find_process(2, 0xffff) || find_process(3, 0xffff) || find_process(4, 0xffff) || find_process(5, 0xffff); }
TRY_WHEN(hurl_him_away, one_waits())
PORT(8006ca38) void hurl_him_away(void) {                       // the hero walks up to him
    enum { STANDS = 0x303, NEAR = 0x6e00 };
    obj *o = self->me;
    take_hit(HIT, 0, 0, 0);
    proc *he = nullptr;
    for (int n = 0; n < 4 && !he; n++) he = find_process(2 + n, 0xffff);
    face_foe(o);
    set_script(0, 0);
    set_rate(4);
    int n = 0;
    do do { n++; animate(); sleep(1); } while (he->action != STANDS); while (n < 20);
    face_foe(o);
    set_script(0, 1);
    set_rate(6);
    set_speed(o, ahead(self->me, 0x50000));
    do { animate(); sleep(1); } while (absolute(o->x - he->me->x) > NEAR);
    stop(o);
    set_script(0, 4);
    play_on(3);
    sleep(20);
    voice(0, 2);
    set_script(0, 11);
    play_on(3);
    he->me->flags = he->me->x < o->x ? he->me->flags & ~MIRRORED : he->me->flags | MIRRORED;
    make_do(AT(be_hurled_away), he);
    shake_a_little();
    sleep(40);
    play_on(4);
    set_script(0, 0);
    play_on(8);
}
PORT(8006cc80) void send_hero_to_him(void) {                    // a process
    enum { STANDS = 0x303 };
    hero->f3dc = 0;
    set_may(self->me, NOTHING);
    do sleep(1); while (hero->action != STANDS);
    hero->f3dc = 0;
    hero_waits = 1;
    set_may(self->me, NOTHING);
    make_do(AT(hurl_him_away), hero);
    hero_is_sent = 1;
    leave();
}
TRY_WHEN(wait_for_his_end, has_code_of("fortress"))
PORT(8006cd3c) void wait_for_his_end(void) {
    enum { STANDS = 0x303 };
    hero_is_sent = 0;
    S16(0x80135d94) = 1;
    self->me->look |= 0x100;
    spawn(ANYBODY, send_hero_to_him);
    if (self->action != STANDS) { set_script(0, 33); play_on(4); }
    self->action = STANDS;
    set_script(0, 0);
    set_rate(4);
    for (u32 n = 1;; n++) {
        animate();
        sleep(1);
        if (!(n & 63) && !hero_is_sent) spawn(ANYBODY, send_hero_to_him);
    }
}
