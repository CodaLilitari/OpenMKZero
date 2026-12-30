// What the game does all the time: a turn for everybody, the camera, the picture. And what the vertical
// blank and the buttons set off.
#include "mkz.h"
#include "level.h"

enum { ANYBODY = 0x15 };
GLOBAL(s32, picture_time, 0x800d76cc);
GLOBAL(s32, show_objects, 0x800d76d4);
GLOBAL(s32, view_x, 0x800d76a0);                                // for the sky: how far it is turned
GLOBAL(s32, highest_eye, 0x800d7698);

// ---- the camera -------------------------------------------------------------------------------------------------
static void eased(s32 *x, s32 to, s32 part) { if (*x != to) *x = (*x * (1024 - part) + to * part) >> 10; }
static void between(s32 &v, s32 low, s32 high) { if (high < v) v = high; if (v < low) v = low; }

// While there is no hero the original follows what stands at address 0, and the camera is set by that.
static const obj *whom(void) { return hero_obj ? (obj *)hero_obj : table<obj>(0x80000000); }

static void look_ahead(void) {                                  // to where he runs
    if (!S16(0x800d767a)) return;
    if (hero->action == 0x30e) {
        if (hero_obj->flags & MIRRORED) { if ((eye.off_x += 0x800) > 48000) eye.off_x = 48000; }
        else if ((eye.off_x -= 0x800) < -48000) eye.off_x = -48000;
    } else if (absolute(eye.off_x >> 8) <= 8) eye.off_x = 0;
    else eye.off_x += eye.off_x > 0 ? -0x800 : 0x800;
    if (eye.calm_x < 128 && (eye.calm_x += 8) > 128) eye.calm_x = 128;
}

// He walks to the right and left: it follows when he has left the middle.
static void follow(void) {
    const obj *o = whom();
    bool only_across = o->look & 0x80;
    eye.to_x = o->x;
    if (!only_across) eye.to_y = o->y - eye_height;
    eye.to_z = S16(0x800d830a) ? eye.z : o->z - (eye_distance << 8);
    view_x = (angle_to((eye.to_z - o->z) >> 8, 0) + 2048 - 4096) >> 3;
    s32 x = eye.to_x >> 8, y = eye.to_y >> 8, half = eye.calm_x >> 1, half_y = eye.calm_y >> 1;
    s32 middle = (eye.x >> 8) + (eye.off_x >> 8), middle_y = (eye.y >> 8) + (eye.off_y >> 8);
    if (middle + half < x) eye.to_x = o->x - eye.off_x - (eye.calm_x << 7);
    else if (x < middle - half) eye.to_x = o->x - eye.off_x + (eye.calm_x << 7);
    else eye.to_x = eye.x;
    if (!only_across && middle_y + half_y < y) eye.to_y = o->y - eye.off_y - (eye.calm_y << 7) - eye_height;
    else if (!only_across && y < middle_y - half_y) eye.to_y = o->y - eye.off_y + (eye.calm_y << 7) - eye_height;
    else eye.to_y = eye.y;
    if (eye.limited) between(eye.to_x, eye.left, eye.right);
    if (level != 1) view_x += eye.to_x >> 14;
    between(eye.to_y, eye.top, eye.bottom);
    if ((eye.pace += eye.pace_step) > 1024) eye.pace = 1024;
    s32 part = eye.pace, z = eye.z >> 8;
    eye.to_x >>= 8;
    eye.to_y >>= 8;
    eye.to_z >>= 8;
    eye.x >>= 8;
    eye.y >>= 8;
    eased(&eye.x, eye.to_x, part);
    eased(&eye.y, eye.to_y, part);
    if (z != eye.to_z) z = (z * (1024 - part) >> 10) + (eye.to_z * part >> 10);
    eye.x <<= 8;
    eye.y <<= 8;
    eye.z = z << 8;
    eye_angles.x = eye_angles.y = eye_angles.z = 0;
    RotMatrix(&eye_angles, view);
}

// He walks round a curve: it stands beside him, square to the way he goes.
static void follow_round(void) {
    GLOBAL(vec, way, 0x801301e0);
    GLOBAL(vec, unit, 0x800ecb60);
    GLOBAL(svec, away, 0x800d7d70);
    const obj *o = whom();
    u32 flag;
    eye.calm_x = eye.off_x = 0;
    way.x = o->dirz;
    way.y = 0;
    way.z = o->dirx;
    VectorNormal(&way, &unit);
    eye_angles.x = eye_angles.z = 0;
    eye_angles.y = -angle_to(unit.x, unit.z);
    view->t[0] = view->t[1] = view->t[2] = 0;
    RotMatrix(&eye_angles, view);
    SetRotMatrix(view);
    SetTransMatrix(view);
    away.x = eye_distance;
    away.y = away.z = 0;
    RotTrans(&away, &unit, &flag);
    eye.to_x = (unit.x << 8) + o->x;
    eye.to_y = (unit.y << 8) + o->y - eye_height;
    eye.to_z = (unit.z << 8) + o->z;
    s32 angle = angle_to((eye.to_z - o->z) >> 8, (eye.to_x - o->x) >> 8) + 2048;
    view_x = (angle - 4096) >> 4;
    if (eye.limited) between(eye.to_x, eye.left, eye.right);
    if (level != 1) view_x += eye.to_x >> 14;
    between(eye.to_y, eye.top, eye.bottom);
    if ((eye.pace += eye.pace_step) > 1024) eye.pace = 1024;
    s32 part = (csin(eye.pace) + 4096) >> 5, rest = 256 - part;
    eye.to_x >>= 8;
    eye.to_y >>= 8;
    eye.to_z >>= 8;
    eye.x = (((eye.x >> 8) * rest >> 8) + (eye.to_x * part >> 8)) << 8;
    eye.y = (((eye.y >> 8) * rest >> 8) + (eye.to_y * part >> 8)) << 8;
    eye.z = (((eye.z >> 8) * rest >> 8) + (eye.to_z * part >> 8)) << 8;
    eye_angles.y = angle;
    RotMatrix(&eye_angles, view);
}

// It has a curve of its own, and goes along it as he does along his.
static void next_path(s32 by) {
    s32 n = 0;
    for (; n < path_count; n++) if (paths[n].kind & 0x4000 && paths[n].number == eye.path_number + by) { eye.on = &paths[n]; break; }
    eye.path = n;
    eye.along = 0;
    eye.way = {0, 1024, 0, eye.way.w};
    eye.path_number += by;
}
static s32 angle_at_hero(void) { return angle_to((eye.z - whom()->z) >> 8, (eye.x - whom()->x) >> 8) + 2048; }

static void go_along(void) {
    GLOBAL(vec, way, 0x801301e0);
    GLOBAL(vec, unit, 0x800ecb60);
    GLOBAL(vec, to_eye, 0x80130fc8);
    GLOBAL(vec, unit_to_eye, 0x800f8f28);
    static s32 floor;
    const obj *o = whom();
    s32 angle = angle_at_hero(), speed = 0;
    view_x = (angle - 4096) >> 3;
    S32(0x800d769c) = -4096 >> 1;
    way.x = o->dirz;
    way.y = 0;
    way.z = o->dirx;
    VectorNormal(&way, &unit);
    s32 course = angle_to(unit.x, unit.z);
    to_eye.x = (eye.x - o->x) >> 8;
    to_eye.y = 0;
    to_eye.z = (o->z - eye.z) >> 8;
    VectorNormal(&to_eye, &unit_to_eye);
    way.x = unit.x * unit_to_eye.x >> 12;
    way.z = unit.z * unit_to_eye.z >> 12;
    FntFlush(-1);
    s32 off = course - angle + 2048;
    if (off < 0) off += 4096;
    if (off > 1032) speed = (off - 1024) * 0xc0000 >> 7;
    else if (off < 1016) speed = -((1024 - off) * 0xc0000) >> 7;
    if (S32(0x800d7688)) speed = 0;
    if (!eye.stopped) {
        s32 met = walk_path(eye.path, eye.along, speed, &eye.along, &eye.x, &floor, &eye.z, table<obj>(0x80128a28), &eye.way);
        if (!met) next_path(1);
        else if (met < 0 && eye.path_number >= 2) next_path(-1);
    }
    if (eye.stopped && !eye.limited) eye.stopped = 0;
    if (absolute(floor - o->y - 0xb400) >= 256) floor = o->y - 0xb400;
    s32 up = (floor - eye.y) >> 8;
    eye.y = up > 32 ? eye.y + 0x2000 : up < -32 ? eye.y - 0x2000 : floor;
    if (highest_eye < eye.y) eye.y = highest_eye;
    if (eye.limited) {
        if (eye.right < eye.x) { eye.x = eye.right; eye.stopped = 1; }
        if (eye.x < eye.top) { eye.stopped = 1; eye.x = eye.left; }                 // sic
    }
    angle = angle_at_hero();
    if (eye.limited) between(angle, eye.least_angle, eye.most_angle);
    eye_angles.x = eye_angles.z = 0;
    eye_angles.y = angle;
    RotMatrix(&eye_angles, view);
}

static void move_camera(void) {
    s32 how = S32(0x800d76ac);
    if (!how) {                                                 // nothing but a picture
        s32 x = S32(0x80130fd8) >> 8, y = S32(0x80130fdc) >> 8;
        view->t[0] = S32(0x800d76c0) - x;
        view->t[1] = S32(0x800d76c4) + 160 - y;
        S16(0x800d7e00) = x;
        S16(0x800d7e02) = y;
        view->t[2] = 512 - (whom()->z >> 8);
        return;
    }
    if (how != 2) go_along();
    else if (whom()->dirx >= 4080 || !whom()->dirz) follow();
    else follow_round();
    view->t[0] = S32(0x800d76c0) - (eye.x >> 8);
    view->t[1] = S32(0x800d76c4) - (eye.y >> 8);
    view->t[2] = -(eye.z >> 8);
    S16(0x800d7e00) = eye.x >> 8;
    S16(0x800d7e02) = eye.y >> 8;
}

// Keeps the hero and whoever he fights in the picture together. For big ones.
PORT(800335b0) void show_both(void) {
    GLOBAL(s32, first_pace, 0x800d781c);
    GLOBAL(s32, first_reach, 0x800d7820);
    s32 least = self->f380, most = self->f384, far_ = least;
    proc *other = find_process(2, 0xffff);
    if (!other) other = find_process(3, 0xffff);
    eye.limited = 1;
    scene_has_camera = 1;
    auto left_one = [&] { return hero->me->x < other->me->x ? (s32)hero->me->x : (s32)other->me->x; };
    s32 x = left_one() + absolute(hero->me->x - other->me->x) / 2;
    bool first = true;                                          // until it has to come nearer
    do {
        s32 apart = absolute(hero->me->x - other->me->x), want = apart >> 8, middle = (apart >> 1) + left_one();
        want = want < least ? least : want;
        want = want > most ? most : want;
        if (want < far_) { want = far_ - ((far_ - want) >> 3); first = false; }
        else if (want > far_) want = far_ + ((want - far_) >> (first ? first_pace : 3));
        s32 pace = first ? first_pace : 3;
        if (middle < x) middle = x - ((x - middle) >> pace);
        else if (middle > x) middle = x + ((middle - x) >> pace);
        s32 reach = want << (first ? first_reach : 7);
        if (middle < hero->me->x - reach) middle = hero->me->x - reach;
        else if (middle > hero->me->x + reach) middle = hero->me->x + reach;
        if (level == 9 && stage >= 8) middle = middle < -0x4c500 ? -0x4c500 : middle > 0x4c500 ? 0x4c500 : middle;
        x = eye.left = eye.right = middle;
        far_ = eye_distance = want;
        sleep(1);
    } while (other->health);
    eye_distance = least;
    scene_has_camera = 0;
    eye.limited = 0;
    leave();
}

// ---- buttons --------------------------------------------------------------------------------------------------------------
// Whatever is pressed or let go starts a process of its own: 16 for each pad, and 16 for letting go.
struct start { u16 pid, f02; addr func; };
TABLE(start, button_starts, 0x800ac20c, 48);
TABLE(s16, waiting_buttons, 0x80108c28, 16);
GLOBAL(ptr<s16>, waiting_end, 0x800d80b8);

static void start_buttons(void) {
    while (waiting_end != &waiting_buttons[0] && process_available()) {
        waiting_end.at -= 2;
        const start &s = button_starts[*waiting_end];
        if (s.func && pause_state < 3) spawn_at(s.pid, s.func);
    }
}
PORT(80032ab8) void note_buttons(u32 buttons, s32 first) {
    for (s32 n = 0; buttons; n++, buttons >>= 1)
        if (buttons & 1 && waiting_end.at < 0x80108c48) { *waiting_end = n + first; waiting_end.at += 2; }
}
TRY_WITH(translate_buttons, 1, 0x80108be8)
PORT(80032b24) u16 translate_buttons(u32 buttons, const s16 *to) {              // to what the player has chosen
    u32 out = 0;
    for (s32 n = 0; n < 16; n++) if (buttons & 1 << n) out |= to[n];
    return out;
}

static void end_demo(void) {
    S32(0x800d7d48) = 0;
    S16(0x800d8184) = 0;
    demo = 0;
    S16(0x800d77f0) = 0;
}
NOT_TRIED(80032760, it keeps the time of day)
PORT(80032760) void vertical_blank(void) {
    GLOBAL(s32, frames, 0x800d7d44);                            // since the game began
    GLOBAL(s32, played, 0x800d7b68);                            // without pauses
    GLOBAL(u32, pads, 0x800d7f6c);
    GLOBAL(u16, second_pad, 0x800d7f6e);
    GLOBAL(s32, at, 0x800d77f4);                                // in the demo's input
    GLOBAL(s32, mask, 0x800d77f8);
    GLOBAL(u32, was, 0x800d8008);
    GLOBAL(u32, before, 0x800d8018);
    u16 *own = table<u16>(0x80108be8), *other = table<u16>(0x80108c08), *plain = table<u16>(0x80128908);
    frames_passed++;
    frames++;
    if (pause_state < 3) played++;
    S32(0x800d8284) = played * 55 / 60;
    pads = pressed_buttons();
    if (demo == 1 && (pad_now || at > 1020)) end_demo();
    if (game_mode == 25) pads = 0;
    else {
        bool play = game_mode == 2 || game_mode == 7;
        pad_now = translate_buttons(pad_now, (s16 *)(play ? own : plain));
        second_pad = translate_buttons(second_pad, (s16 *)(play ? other : plain));
        if (!demo) pad_now = helped_buttons(pad_now);
    }
    if (demo == 1 && !S16(0x800d77f0)) pad_now = 0;
    if (demo < 0) { demo = 1; at = 0; }
    if (demo == 1 && S16(0x800d77f0)) pad_now = table<u16>(U32(0x800d80e8))[at++ & mask];
    if (demo >= 2) {                                            // this is how a demo was made
        if (demo >= 3) { mask = 2047; at = 0; demo = 2; }
        table<u16>(0x800d7de4)[at++ & mask] = pad_now;
    }
    u32 old = was, older = before;
    was = pads;
    S32(0x800d77ec) = at;
    S16(0x800d80dc) += pad_now;                                 // chance
    before = old;
    u32 changed = pads ^ old;
    if (!changed || game_mode == 22) return;
    if (changed & pads) note_buttons(changed & pads & ~(old | older), 32);
    note_buttons(~pads & old, 0);
}

NOT_TRIED(800313cc, it starts a timer of the console)
PORT(800313cc) void start_buttons_and_clock(void) {
    static const u16 usual[16] = {1, 4, 2, 8, 0x20, 0x40, 0x80, 0x10, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000};
    static const u32 maps[] = {0x80108c08, 0x80108be8, 0x80128908};
    for (u32 map : maps) memcpy(table<u8>(map), usual, sizeof usual);
    guest<>(0x80094858, AT(vertical_blank));
    waiting_end = &waiting_buttons[0];
    S16(0x800d802c) = 0;
    guest<>(0x8009fd94, 0xf2000001, 0xffff, 0x2000);
    guest<>(0x8009fe68, 0xf2000001);
    s32 now = guest<s32>(0x8009fe30, 0xf2000001);
    seed_chance(now, guest<s32>(0x8009fe30, 0xf2000001));
    forget_shared_palettes();
}

// ---- the game ---------------------------------------------------------------------------------------------------------------
static bool running(void) { return pause_state < 3 || pause_state == 5 || pause_state == 6; }

static void meet_levels(void) {                                 // the hero and those he fights
    if (game_mode == 22 || !running()) return;
    if (hero_obj) meet_level(hero_obj);
    for (u16 pid = 2; pid < 4; pid++) if (proc *p = find_process(pid, 0xffff)) meet_level(p->me);
}

static void turn(void) {
    look_ahead();
    if (demo) { text_at(24, 210, 1); print_small(table<u8>(0x8001389c)); }
    SetGeomScreen(S32(0x800d7680));
    begin_picture();
    self.at = 0x800d7e94;
    unpacked_end = U32(0x800d8078);
    start_buttons();
    run_processes();
    meet_levels();
    move_camera();
    SetTransMatrix(view);
    SetRotMatrix(view);
    if (!show_objects) return;
    keep_state_for_picture();
    draw_objects((s32)0x800d7e00, &scene);
    guest<>(0x8009c6f8, 0);
    S32(0x800d8180) = S32(0x800d7d44);
    if (!picture_time) show_own_pictures(0);
    guest<>(0x800945e4, 0);
    if (!picture_time) show_own_pictures(1);
    while (*(volatile u16 *)&frames_passed < 2) wait_for_event(0x800310d8);          // 30 pictures a second
    draw_background();
    if (picture_time) picture_time--;
    else if (!has_own_picture()) show_picture();
}

NOT_TRIED(8002fc84, it is the game)
PORT(8002fc84) void run_game(void) {
    GLOBAL(u32, volumes, 0x800d82d4);
    U32(0x800d8078) = 0x800ecb98;
    volumes = 0x3f3f3f3f;
    guest<>(0x8009594c, 0x800d82d4);
    play_film(14, 0);
    S32(0x800d7dc4) = 0;
    S16(0x800d8094) = 1;
    start_buttons_and_clock();
    free_memory();
    level = -1;
    load_level_sounds();
    u32 end = U32(0x800d7b64) = memory_end();
    keep_memory(end);
    eye.calm_x = eye.calm_y = 128;
    eye.off_x = eye.off_z = 0;
    eye.off_y = -12000;
    eye.pace = 1024;
    eye.pace_step = 64;
    U16(0x800d7fa8) = 0;
    init_processes();
    hero_waits = 0;
    show_loading = 1;
    clear_textures();
    spawn(ANYBODY, begin_menu);
    run_processes();
    put_palette(0x800ac158, 256, 449);
    for (;;) turn();
}

NOT_TRIED(80020474, it is the game)
PORT(80020474) s32 start_game(void) {
    before_main();
    U32(0x800d8078) = 0x800ecb98;
    start_picture();
    start_memory();
    set_brightness(128);
    run_game();
    return 0;
}

// ---- light and dark ------------------------------------------------------------------------------------------------------------
PORT(8007f08c) void go_dark(void) { for (u16 &row : brightness) { if (!row) leave(); row -= 16; } sleep(2); }
PORT(8007f0f8) void go_light(void) { for (u16 &row : brightness) { if (row >= 128) leave(); row += 8; } sleep(2); }

// ---- what the camera sees ----------------------------------------------------------------------------------------
static vec as_seen(s32 x, s32 y, s32 z) {
    vec v = {x + view->t[0], y + view->t[1], z + view->t[2], 0}, out;
    turn_vector(view, &v, &out);
    return out;
}
static s32 seen_across(void) { return eye_distance * 160 / S32(0x800d7680); }
static s32 seen_down(void) { return eye_distance * 120 / S32(0x800d7680); }
PORT(80047bc4) s32 is_leaving_view(const obj *o, s32 margin) {
    vec at = as_seen(o->x >> 8, o->y >> 8, o->z >> 8);
    s32 w = seen_across() / 2 + margin, h = seen_down() / 2 + margin;
    return (o->speed < 0 && at.x < -w) || (o->speed > 0 && w < at.x) || (o->fall < 0 && at.y < -h) || (o->fall > 0 && h < at.y);
}
static bool outside(const vec &at, s32 margin) { return seen_across() + margin < absolute(at.x) || seen_down() + margin < absolute(at.y); }
PORT(80047d9c) s32 is_out_of_view(const obj *o) { return outside(as_seen(o->x >> 8, o->y >> 8, o->z >> 8), 112); }
PORT(80047ef0) s32 place_is_out_of_view(s32 x, s32 y, s32 z) { return outside(as_seen(x, y, z), 48); }
