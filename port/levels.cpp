// How each level begins: its films, its files, what stands in it and who acts. Every one of these is a
// process that loads, starts the others, and leaves.
#include "mkz.h"
#include "level.h"
#include "play.h"

GLOBAL(ptr<obj>, last_object, 0x800d7ef8);

// ---- pieces they are made of ----------------------------------------------------------------------------------
static void text_palette(void) { put_palette(0x800ac158, 256, TEXT_COLOURS); }
static void other_palettes(void) {
    put_palette(0x800bd76c, 256, 138);
    put_palette(0x800bd748, 256, 139);
}
static void fog(void) { SetFogNearFar(S32(0x800d7608), S32(0x800d760c), 64); }
static void two_empty_pictures(void) { begin_picture(); begin_picture(); }
static void straight_view(void) {
    TransMatrix(view, table<vec>(0x800ac0a4));
    RotMatrixYXZ(&eye_angles, view);
    SetRotMatrix(view);
    SetTransMatrix(view);
}

PORT(8002a650) void drop_objects(void) {
    guest<>(0x800945e4, 0);
    init_objects();
    S32(0x800d7a9c) = S32(0x800d7e00) = 0;
}
static void first_object(void) {
    obj *o = new_blank();
    last_object = o;
    scene = o;
}
static obj *next_object(void) {
    obj *o = new_blank();
    last_object = o;
    insert(o, &scene);
    return o;
}
static void nobody_there(void) { hero = nullptr; hero_obj = nullptr; }
static void begin_level_picture(void) { two_empty_pictures(); fog(); drop_objects(); }

static obj *scenery(u32 all) {                                  // an object that is made of meshes
    obj *o = next_object();
    o->flags = 0x80;
    o->f8e = 1;
    o->file.at = U32(0x800d8174);
    o->pic.at = all;
    return o;
}
// One that moves, from a file of its own. The level's count of meshes is not to notice.
static obj *moving_scenery(s32 file, u32 all, u32 known_as, s32 x, s32 y) {
    s32 count = mesh_count;
    take_geometry(at_address<geometry_file>(load_file(file)), nullptr, table<ptr<mesh>>(all));
    obj *o = scenery(U32(all));
    o->look = 0x40;
    o->x = x;
    o->y = y;
    o->z = 0;
    U32(known_as) = guest_of(o);
    mesh_count = count;
    return o;
}
static void size_and_turn(obj *o, s16 size, s16 angle) { o->scale_x = o->scale_y = size; o->fae = angle; }

NOT_TRIED(8008f64c, it reads the disc)
PORT(8008f64c) void put_guard_there(void) {                     // see big_guards.cpp
    enum { FACING_US = 0x400, GUARDS_SIZE = 112, BEHIND = 0x37226 };
    bool there = stage == 9;
    obj *o = moving_scenery(0x4f, 0x800d8314, 0x800d8088, there ? 0x8e8000 : 0x186a000, -0x2d00);
    if (!there) o->z = BEHIND;
    size_and_turn(o, GUARDS_SIZE, FACING_US);
}

static void load_code(s32 file) {                               // the level's own
    free_all_memory();
    free_memory();
    u32 code = load_file(file), end;
    wait_for_picture();
    guest<>(0x8009fd34);
    guest<>(0x8009fc44);
    guest<>(0x8009fd44);
    copy_bytes(at_address<u8>(U32(0x80015134)), at_address<u8>(code), file_size(file));
    U32(0x800d7b64) = end = memory_end();
    keep_memory(end);
    free_memory();
    clear_textures();
}
static void load_pictures(s32 file) { load_level_pictures(at_address<s32>(load_file(file))); free_memory(); }
static void load_moving_pictures(s32 file) { take_meshes(at_address<u32>(load_file(file))); }
static void load_weapons(void) { load_file_for(WEAPONS, 0x90); }
static void load_geometry(s32 file, s32 tables) {
    u32 made = load_file(file), places = load_file(tables);
    take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
}
static void shared_done(void) { shared_end = memory_end(); }

static void set_volumes(s32 music, s32 sound) {
    set_loudness_of_music((u8)(music_volume * music / 100));
    set_loudness_of_sounds((u8)(sound_volume * sound / 100));
}

static void camera_at_hero(void) {
    eye.x = hero_obj->x - eye.off_x - (eye.calm_x << 7);
    eye.y = hero_obj->y - eye_height - eye.off_y - (eye.calm_y << 7);
    eye.z = hero_obj->z - (eye_distance << 8);
}
static s32 first_x(void) { return S32(0x800ae198 + level * 12); }
void nothing_placed(void) { for (int i = 0; i < 400; i++) S16(0x80130348 + 8 * i) = -1; }
void everything_there(void) {
    if (*at_address<s32>(U32(0x800d8210)) > 0) start_moving_images(0);
    memset(&wall_there, 1, 256);
    memset(&floor_there, 1, 256);
}
void enemies_from(u32 list) { U32(0x800d7e80) = list; }

static void loading(s32 what) {                                 // a0 goes to the process that shows it
    self->a0 = what;
    spawn(ANYBODY, loading_screen);
    sleep(8);
}
static void begin_loading(s32 which, s32 pictures) {
    level = which;
    picture_time = pictures;
    two_empty_pictures();
    clear_level_textures();
}
static void gauges(void) { spawn(ANYBODY, show_gauges); }
static void other_company(void) {
    spawn(0x17, push_apart);
    spawn(ANYBODY, show_effects);
    difficulty = kept_difficulty;
}
static void show_level(void) { spawn(0x101, go_light); }       // out of the dark

// ---- the text while it loads ----------------------------------------------------------------------------------------
struct line { s16 x, y; u32 text; };                            // a variable that points to the text
static void write_line(const line &l) { text_at(l.x, l.y, 1); print_small(at_address<u8>(U32(l.text))); }

NOT_TRIED(8002ae74, it goes on until the level is there)
PORT(8002ae74) void show_wait(void) {
    show_loading = 1;
    do { write_line({220, 20, 0x800d7794}); sleep(2); } while (show_loading);
    leave();
}

static void bare_screen(void) {                                 // for text and pictures only
    S32(0x800d7680) = 256;
    S32(0x800d7698) = 0x10000;
    S32(0x800d76a4) = 1;
    show_objects = 0;
    S32(0x800d76ac) = 2;
}
NOT_TRIED(8002aed0, it goes on until the level is there)
PORT(8002aed0) void loading_screen(void) {                      // a0: the level's number, or none
    static const struct { s32 level; line lines[4]; } texts[] = {
        {0, {{63, 50, 0x800d7798}, {61, 100, 0x800d779c}, {65, 130, 0x800d77a0}, {}}},
        {1, {{63, 50, 0x800d7798}, {53, 100, 0x800d77a4}, {52, 130, 0x800d77a8}, {33, 160, 0x800d77ac}}},
        {2, {{63, 50, 0x800d7798}, {53, 100, 0x800d77a4}, {52, 130, 0x800d77a8}, {28, 160, 0x800d77b0}}},
        {3, {{63, 50, 0x800d7798}, {53, 100, 0x800d77a4}, {52, 130, 0x800d77a8}, {30, 160, 0x800d77b4}}},
        {4, {{63, 50, 0x800d7798}, {65, 100, 0x800d77d8}, {69, 130, 0x800d77dc}, {}}},
        {5, {{63, 50, 0x800d7798}, {53, 100, 0x800d77a4}, {52, 130, 0x800d77a8}, {41, 160, 0x800d77b8}}},
        {8, {{63, 50, 0x800d7798}, {43, 100, 0x800d77e0}, {30, 130, 0x800d77e4}, {52, 160, 0x800d77e8}}},
        {9, {{63, 50, 0x800d7798}, {91, 100, 0x800d77bc}, {63, 130, 0x800d77c0}, {27, 160, 0x800d77c4}}},
        {10, {{62, 110, 0x800d77c8}, {}, {}, {}}},              // the Fortress's last two stages
        {11, {{113, 80, 0x800d77cc}, {106, 110, 0x800d77d0}, {75, 140, 0x800d77d4}, {}}}};
    bare_screen();
    two_empty_pictures();
    picture_time = 0;
    next_palette = blending = 0;
    set_brightness(128);
    text_palette();
    two_empty_pictures();
    fog();
    drop_objects();
    unpacked_end = unpack_to;
    straight_view();
    first_object();
    S32(0x800d822c) = 0;
    nobody_there();
    no_music();
    S32(0x800d76b4) = 0;
    show_objects = 1;
    show_loading = 1;
    nothing_here();
    while (show_loading) {
        line wait = {115, 110, 0x800d7794};
        for (const auto &t : texts) {
            if (t.level != self->a0) continue;
            for (const line &l : t.lines) if (l.text) write_line(l);
            wait.x = 220;
            wait.y = 210;
        }
        write_line(wait);
        sleep(2);
    }
    leave();
}

PORT(8007f068) void set_brightness(s16 light) { for (u16 &row : brightness) row = light; }
PORT(80083950) void no_music(void) { stop_all_tunes(); }
PORT(800822a0) void remember_backdrop(void) { U32(0x800d8058) = U32(BACKDROP_FILE); }

// ---- before a level -----------------------------------------------------------------------------------------------------
static void no_limits(void) {
    S32(0x800d7f4c) = S32(0x800d7f44) = eye.top = eye.left = (s32)0x80010000;
    S32(0x800d7f5c) = S32(0x800d7f54) = eye.bottom = eye.right = 0x7fff0000;
}
static void clear_level(void) {
    S32(0x800d7634) = S32(0x800d7630) = 4;                      // how depth goes into the ordering table
    S32(0x800d7fb8) = 3000;
    S32(0x800d7fc0) = 21000;
    S32(0x800d76b4) = S32(0x800d7a98) = 1;
    may_begin = 0;
    hero_waits = 0;
    S16(0x800d8288) = 0;
    S32(0x800d7ec8) = S32(0x800d7674) = 0;
    U8(0x800d7eee) = 0;
    S16(0x800d830a) = S16(0x800d8282) = 0;
    S32(0x800d7e50) = S32(0x800d7a9c) = 0;
    S16(0x800d7d60) = 0;
    no_limits();
}

PORT(800338e0) void reset_game(void) {
    bare_screen();
    stage = 0;
    loaded = S32(0x800d7ac0) = 0;
    busy = 0;
    U8(0x800d7678) = 0;
    S32(0x800d7670) = 0;
    unpack_to = 0x800ecb98;
    credits = S16(0x800d784c);
    lives = S16(0x800d784a) - 1;
    kill_all(0, 0);
    clear_level();
    S32(0x800d7b00) = S32(0x800d7ee4) = 0;
    U8(0x800d8292) = U8(0x800d812a) = U8(0x800d826e) = 0;
    U16(0x800d7f9c) = 0;
    S16(0x800d7840) = 0;
}

static void camera_defaults(void) {
    S32(0x80130fe8) = 0x1000;
    S32(0x80130fe0) = S32(0x80130fe4) = 0x80000;
    S32(0x80130ff0) = 0x400;
    S32(0x80130fec) = 0x8800;
}
static void three_quads(void) {
    static const u32 where[] = {0x8012e958, 0x80130298, 0x801302c0};
    for (u32 at : where) { packet *q = table<packet>(at); SetPolyFT4(q); SetSemiTrans(q, 0); }
}
PORT(80033a94) void prepare_level(void) {
    bare_screen();
    S32(0x800d7634) = 4;
    S32(0x800d7fb8) = 9000;
    S32(0x800d7fc0) = 20000;
    eye.calm_x = eye.calm_y = 128;
    eye.top = (s32)0x80010000;
    eye.bottom = 0x7fff0000;
    eye.pace = 0x400;
    eye.pace_step = 32;
    eye.least_angle = eye.most_angle = eye.f34 = eye.limited = 0;
    eye.y = -0x10000;
    eye_distance = 512;
    S32(0x800d8100) = 0;
    S16(0x800d7b28) = 0;
    U16(0x800d7fa8) = 0;
    S32(0x800d7ac0) = S32(0x800d7b00) = 0;
    busy = 0;
    S32(0x800d7b24) = 1;
    next_palette = blending = 0;
    S32(0x800d76b4) = S32(0x800d8220) = 0;
    unpacked_end = unpack_to;
    camera_defaults();
    S16(0x800d81c6) = 0;
    straight_view();
    three_quads();
    U16(0x800d7f48) = 4;
    S16(0x800d8140) = 64;
    U16(0x800d8126) = 1;
    game_mode = 6;
    S32(0x800d769c) = S32(0x800d76a0) = 0;
    scene_has_camera = 0;
    may_begin = 0;
    hero_waits = 1;
    U8(0x800d812a) = 1;
    S32(0x800d7674) = S32(0x800d7670) = 0;
    U8(0x800d7eee) = U8(0x800d7ad4) = 0;
    U16(0x800d7f9c) = 0;
    S16(0x800d7840) = 0;
}

// A film needs a part of video memory that something else is in.
static void with_room(s32 x, s32 w, u32 bytes, void (*play)(s16), s16 film) {
    on_stack<rect> where;
    u32 kept = take_memory(bytes);
    guest<>(0x800945e4, 0);
    guest<>(0x8009c65c, 0);
    *where.there = {(s16)x, 0, (s16)w, 512};
    guest<>(0x8009ca20, where.there, kept);
    play(film);
    guest<>(0x8009c65c, 0);
    guest<>(0x8009c9bc, where.there, kept);
    free_from(kept);
    blank_screens(320);
}
NOT_TRIED(8002b4e8, it plays a film)
PORT(8002b4e8) void film_between(s16 film) {
    stop_all_tunes();
    free_memory();
    with_room(320, 64, 0x10000, [](s16 which) { play_film(which, 1); }, film);
}

// ---- play begins as soon as the picture is there ----------------------------------------------------------------------------
static void wait_for_light(void) {
    sleep(8);
    while (find_process(0x101, 0xffff)) sleep(2);
    while (picture_time > 0) sleep(2);
}
PORT(80033d58) void start_play(void) {
    wait_for_light();
    hero_waits = (level == TEMPLE && first_scene) || (level == PRISON && prison_scene);
    may_begin = 1;
    U8(0x800d812a) = 0;
    game_mode = 2;
    leave();
}
PORT(80033e28) void start_demo_play(void) {
    wait_for_light();
    hero_waits = 0;
    may_begin = 1;
    leave();
}
PORT(80033544) void run_demo(void) {
    sleep(20);
    sleep(120);
    if (demo) {
        S16(0x800d77f0) = 1;
        do sleep(2); while (demo);
    }
    spawn(0, lose_life);
    leave();
}

static void begin_play(void) {
    if (game_mode == 25) spawn(0x75, start_demo_play);
    else spawn(0x75, start_play);
    leave();
}

// ---- the levels -------------------------------------------------------------------------------------------------------------
NOT_TRIED(8002b688, it reads the disc)
PORT(8002b688) void begin_temple(void) {
    prepare_level();
    stop_all_tunes();
    skip_scene = 0;
    first_scene = 0;
    if (!stage) {
        keeps_health = 0;
        film_between(18);
        other_prison = 0;
        stage = 1;
        hero_waits = 1;
        first_scene = 1;
    }
    stop_all_tunes();
    loading(first_scene ? 0 : -1);
    eye_height = 0x8c00;
    S32(0x800d76a4) = 0;
    begin_loading(TEMPLE, 3);
    if (!loaded) {
        load_code(0x8c);
        load_pictures(0x59);
        load_level_sounds();
        load_moving_pictures(0x58);
        load_weapons();
        U32(0x800d81d8) = U32(WEAPONS);
        load_file_for(0x800d7f98, 0x92);
        load_file_for(0x800d7fa0, 0x93);
        load_file_for(OWN, 0x56);
        load_file_for(BACKDROP_FILE, 0x5b);
        shared_done();
        guest<>(0x80130ff8);
        loaded = 1;
    } else free_from(shared_end);
    load_geometry(0x57, 0x5a);
    begin_level_picture();
    first_object();
    scenery(meshes.at);
    U16(0x800d7f48) = 4;
    nobody_there();
    make_hero();
    if (first_scene) {
        hero_obj->look |= HIDDEN;
        spawn_at(ANYBODY, 0x801320e0);
    }
    camera_at_hero();
    remember_backdrop();
    spawn(ANYBODY, keep_sky);
    guest<>(0x80132854);
    enemies_from(0x80010000);
    other_palettes();
    text_palette();
    wait_for_picture();
    spawn(PLACER, place_foes);
    spawn(ANYBODY, choose_nearest);
    spawn(ANYBODY, remove_far_ones);
    spawn_at(ANYBODY, 0x8013319c);
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    set_brightness(0);
    show_level();
    show_loading = 0;
    show_objects = 1;
    set_volumes(127, 127);
    begin_song(526);
    begin_play();
}

NOT_TRIED(8002c420, it reads the disc)
PORT(8002c420) void begin_wind(void) {
    prepare_level();
    if (demo) game_mode = 25;
    if (!stage && !demo) {
        keeps_health = 0;
        if (!skip_scene) { film_between(6); between_levels(); }
        skip_scene = 0;
    }
    nothing_placed();
    loading(loaded ? -1 : 1);
    eye_distance = S32(0x800d7abc) = 1000;
    begin_loading(WIND, 30);
    bool last = stage == 9;
    if (!loaded || last) {
        load_code(0x8e);
        load_pictures(last ? 0x74 : 0x6e);
        load_moving_pictures(last ? 0x73 : 0x6d);
        load_weapons();
        load_level_sounds();
        shared_done();
    } else free_from(shared_end);
    set_volumes(118, 122);
    no_music();
    u32 made = load_file(last ? 0x72 : 0x6c), places = load_file(last ? 0x75 : 0x6f);
    if (last) load_file_for(0x800d7fc4, 0xa2);
    load_file_for(BACKDROP_FILE, 0x70);
    if (demo) load_file_for(DEMO_INPUT, 0x8f);
    take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
    begin_level_picture();
    S32(0x800d76b0) = -0x1b1000;
    S32(0x80130fdc) = 0;
    S32(0x80130fd8) = first_x();
    first_object();
    scenery(meshes.at);
    nobody_there();
    make_hero();
    camera_at_hero();
    remember_backdrop();
    guest<>(0x80131190);
    text_palette();
    wait_for_picture();
    spawn(ANYBODY, choose_nearest);
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    set_brightness(0);
    show_level();
    if (stage != 9) {                                           // begin_in_wind may have changed it
        enemies_from(0x800103a4);
        spawn(PLACER, place_foes);
        spawn(0x6f, remove_far_ones);
    }
    show_objects = 1;
    guest<>(0x8009c65c, 1);
    S32(0x800d7680) = 200;
    S32(0x800d7b00) = 0;
    show_loading = 0;
    begin_play();
}

NOT_TRIED(8002cb34, it reads the disc)
PORT(8002cb34) void begin_water(void) {
    prepare_level();
    if (!stage) {
        if (!skip_scene) { film_between(4); between_levels(); }
        skip_scene = 0;
        keeps_health = 0;
    }
    loading(loaded ? -1 : 2);
    begin_loading(WATER, 30);
    bool last = stage == 6;
    if (!loaded) {
        load_code(0x8d);
        load_pictures(0x65);
        load_moving_pictures(0x64);
        load_weapons();
        load_level_sounds();
        shared_done();
    } else free_from(shared_end);
    if (last) {
        free_memory();
        clear_textures();
        load_pictures(0x6a);
        load_moving_pictures(0x69);
        load_weapons();
        load_level_sounds();
        shared_done();
    }
    set_volumes(125, 127);
    no_music();
    load_geometry(last ? 0x68 : 0x63, last ? 0x6b : 0x66);
    begin_level_picture();
    S32(0x800d76b0) = -0x1b1000;
    S32(0x80130fdc) = 0;
    S32(0x80130fd8) = first_x();
    first_object();
    scenery(meshes.at);
    nobody_there();
    make_hero();
    camera_at_hero();
    S32(0x800d8100) = 0;
    gauges();
    guest<>(last ? 0x80131144 : 0x801313d8);
    text_palette();
    wait_for_picture();
    other_company();
    if (stage != 6) {                                           // which may have been counted
        enemies_from(0x8001025c);
        if (stage != 4) nothing_placed();
        spawn(PLACER, place_foes);
        spawn(0x6f, remove_far_ones);
    }
    show_objects = 1;
    show_loading = 0;
    spawn(0x75, start_play);
    leave();
}

NOT_TRIED(8002bd10, it reads the disc)
PORT(8002bd10) void begin_earth(void) {
    prepare_level();
    stop_all_tunes();
    if (!stage) {
        keeps_health = 0;
        if (!skip_scene) { film_between(25); between_levels(); }
        skip_scene = 0;
        stage = 1;
    }
    loading(!loaded && stage == 1 ? 3 : -1);
    eye_height = 0x9400;
    begin_loading(EARTH, 30);
    if (!loaded) {
        load_code(0x88);
        load_pictures(0x34);
        load_level_sounds();
        load_moving_pictures(0x33);
        load_weapons();
        load_file_for(OWN, 0x31);
        shared_done();
        guest<>(0x801342c4);
        loaded = 1;
    } else free_from(shared_end);
    load_geometry(0x32, 0x35);
    begin_level_picture();
    first_object();
    S32(0x800d7670) = 0;
    scenery(meshes.at);
    if (stage < 5 && stage != -5) moving_scenery(0x4d, 0x800d81e4, 0x800d8088, 0x205a52, 0xf0000);
    nobody_there();
    make_hero();
    camera_at_hero();
    guest<>(0x80133ef0, eye_height, eye.off_y, hero_obj);
    enemies_from(0x80010178);
    text_palette();
    other_palettes();
    wait_for_picture();
    spawn(PLACER, place_foes);
    spawn(ANYBODY, choose_nearest);
    S16(0x800d7b28) = 1;
    spawn(ANYBODY, remove_far_ones);
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    set_volumes(120, 120);
    begin_song(stage < 5 ? 539 : 540);
    if (stage != 4) load_file_for(0x800d7f90, 0x91);
    else { load_file_for(0x800d7e40, 0x4c); unpack_to = take_memory(0xcb20); }
    show_loading = 0;
    show_level();
    show_objects = 1;
    spawn(0x75, start_play);
    leave();
}

NOT_TRIED(8002d198, it reads the disc)
PORT(8002d198) void begin_prison(void) {
    prepare_level();
    S32(0x800d7634) = 2;
    prison_scene = 0;
    if (!stage) {
        if (!skip_scene) {
            film_between(7);
            if (difficulty < 2) {                               // too easy to see the rest
                credits = 0;
                lives = 0;
                lose_life();
            }
            between_levels();
        }
        skip_scene = 0;
        keeps_health = 0;
        stage = 1;
        hero_waits = 1;
        prison_scene = 1;
    }
    if (!loaded && stage == 5) film_between(other_prison ? 9 : 8);
    loading(!loaded && stage == 1 ? 4 : -1);
    begin_loading(PRISON, 3);
    if (!loaded) {
        load_code(0x8b);
        load_pictures(0x49);
        load_level_sounds();
        load_file_for(0x800d7b50, 0x48);
        load_weapons();
        load_file_for(OWN, 0x46);
        load_file_for(BACKDROP_FILE, 0x4b);
        if (stage < 5) load_file_for(0x800d7f70, 0x53);
        shared_done();
        guest<>(0x801316a4);
        loaded = 1;
    } else free_from(shared_end);
    take_meshes(at_address<u32>(U32(0x800d7b50)));
    load_geometry(0x47, 0x4a);
    begin_level_picture();
    S32(0x800d76b0) = first_x();
    first_object();
    scenery(meshes.at);
    nobody_there();
    remember_backdrop();
    spawn(ANYBODY, only_show_sky);
    spawn(ANYBODY, turn_sky);
    make_hero();
    camera_at_hero();
    guest<>(0x80131dc0, eye_height, eye.off_y, hero_obj);
    enemies_from(0x800108f8);
    nothing_placed();
    spawn(ANYBODY, choose_nearest);
    spawn(ANYBODY, remove_far_ones);
    text_palette();
    other_palettes();
    wait_for_picture();
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    put_guard_there();
    if (stage == 3) load_file_for(0x800d7d20, 0x22);
    if (stage == 2 || stage == 4) { load_file_for(0x800d7ed0, 0x98); load_file_for(0x800d7ec4, 0x97); }
    if (stage >= 5 && stage != 9) {
        if (other_prison) load_file_for(0x800d816c, 0x9e);
        else { load_file_for(0x800d7ed4, 0x99); load_file_for(0x800d7ec4, 0x97); }
    }
    if (stage == 1 && prison_scene) load_file_for(0x800d7fb0, 0x9d);
    if (stage == 9) {
        load_file_for(0x800d7f70, 0x4e);
        load_file_for(0x800d8238, 0x50);
        unpack_to = take_memory(0xcb20);
        S32(0x800d7674) = 0;
    }
    set_volumes(110, 127);
    begin_song(stage < 5 ? 561 : other_prison ? 567 : 563);
    show_loading = 0;
    show_level();
    show_objects = 1;
    spawn(0x75, start_play);
    leave();
}

NOT_TRIED(8002da94, it reads the disc)
PORT(8002da94) void begin_fire(void) {
    prepare_level();
    if (!stage) {
        keeps_health = 0;
        if (!skip_scene) { film_between(26); between_levels(); }
        skip_scene = 0;
    }
    loading(loaded ? -1 : 5);
    begin_loading(FIRE, 30);
    bool last = stage == 5;
    if (!loaded) {
        load_code(0x89);
        load_pictures(0x38);
        load_moving_pictures(0x37);
        load_weapons();
        load_level_sounds();
        shared_done();
    } else free_from(shared_end);
    if (last) {
        free_memory();
        clear_textures();
        load_pictures(0x3e);
        load_moving_pictures(0x3d);
        load_weapons();
        load_level_sounds();
        shared_done();
    }
    set_volumes(125, 127);
    no_music();
    u32 made = load_file(last ? 0x3c : 0x36), places = load_file(last ? 0x3f : 0x39);
    load_file_for(BACKDROP_FILE, 0x3a);
    take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
    begin_level_picture();
    S32(0x80130fdc) = 0;
    S32(0x80130fd8) = S32(0x800d76b0) = first_x();
    first_object();
    scenery(meshes.at);
    nobody_there();
    put_palette(0x800bd748, 256, 139);
    make_hero();
    remember_backdrop();
    spawn(ANYBODY, keep_sky);
    spawn(ANYBODY, turn_sky);
    if (last) begin_fire_god();
    else guest<>(0x80131064);
    text_palette();
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    S32(0x800d76b4) = 0;
    last = stage == 5;                                          // begin_in_fire counts it
    enemies_from(last ? 0x80010d30 : 0x80010b6c);
    nothing_placed();
    spawn(PLACER, place_foes);
    if (!last) spawn(0x6f, remove_far_ones);
    show_loading = 0;
    show_level();
    show_objects = 1;
    spawn(0x75, start_play);
    leave();
}

// Fire's last stage by itself, for a fight with anybody. Only the list of opponents leads here.
NOT_TRIED(8002e130, it reads the disc)
PORT(8002e130) void begin_arena(void) {
    hero_waits = 1;
    bare_screen();
    eye.top = (s32)0x80010000;
    eye.bottom = 0x7fff0000;
    eye.y = -0x10000;
    eye_distance = 600;
    keeps_health = 0;
    stage = 1;
    level = ARENA;
    picture_time = 3;
    two_empty_pictures();
    next_palette = blending = 0;
    load_code(0x89);
    load_pictures(0x3e);
    load_moving_pictures(0x3d);
    load_level_sounds();
    set_volumes(127, 127);
    song_request.which = 256;
    song_request.echo = 1;
    load_weapons();
    u32 made = load_file(0x3c), places = load_file(0x3f);
    load_file_for(BACKDROP_FILE, 0x3a);
    take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
    begin_level_picture();
    S32(0x800d8220) = 0;
    unpacked_end = unpack_to;
    camera_defaults();
    S32(0x80130fdc) = 0;
    S32(0x80130fd8) = S32(0x800d76b0) = first_x();
    three_quads();
    S16(0x800d81c6) = 0;
    straight_view();
    may_begin = 1;
    self->a7 = 15 << 5;
    self->a8 = 10 << 5;
    self->a10 = 6;
    self->a9 = 18;
    first_object();
    S32(0x800d822c) = 0;
    for (s32 n = 0; n < mesh_count && n < 256; n++) S32(0x800d822c) += meshes[n].count;
    scenery(meshes.at);
    nobody_there();
    make_hero();
    remember_backdrop();
    spawn(ANYBODY, keep_sky);
    spawn(ANYBODY, turn_sky);
    begin_duel();
    U16(0x800d7f48) = 4;
    S16(0x800d8140) = 64;
    U16(0x800d8126) = 1;
    game_mode = 2;
    other_palettes();
    wait_for_picture();
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    S32(0x800d76b4) = 0;
    show_level();
    show_objects = 1;
    leave();
}

NOT_TRIED(8002e7f0, it reads the disc)
PORT(8002e7f0) void begin_bridge(void) {
    prepare_level();
    if (demo) game_mode = 25;
    if (!stage && !demo) {
        keeps_health = 0;
        if (!skip_scene) { film_between(10); between_levels(); }
        skip_scene = 0;
    }
    nothing_here();
    loading(loaded ? -1 : 8);
    eye_distance = 600;
    begin_loading(BRIDGE, 30);
    if (!loaded) {
        load_code(0x87);
        load_pictures(0x2d);
        load_moving_pictures(0x2c);
        load_weapons();
        load_level_sounds();
        shared_done();
    } else free_from(shared_end);
    set_volumes(127, 127);
    no_music();
    u32 made = load_file(0x2b), places = load_file(0x2e);
    load_file_for(BACKDROP_FILE, 0x29);
    if (demo) load_file_for(DEMO_INPUT, 0x86);
    take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
    begin_level_picture();
    S32(0x800d8220) = 0;
    unpacked_end = unpack_to;
    camera_defaults();
    S32(0x80130fdc) = 0;
    S32(0x80130fd8) = S32(0x800d76b0) = first_x();
    first_object();
    scenery(meshes.at);
    nobody_there();
    put_palette(0x800bd748, 256, 139);
    text_palette();
    make_hero();
    camera_at_hero();
    remember_backdrop();
    spawn(ANYBODY, keep_sky);
    spawn(ANYBODY, turn_sky);
    obj *o = moving_scenery(0x51, 0x800d8314, 0x800d8088, 0x154a79, -0x500);
    size_and_turn(o, 112, 1024);
    o->look |= HIDDEN;
    S32(0x800d7674) = 0;
    if (!(U8(0x80136a68) & 8)) size_and_turn(moving_scenery(0x30, 0x800d809c, 0x800d81f4, -0x38916, 0x97e00), 128, 0);
    guest<>(0x801310c0);
    S32(0x800d8100) = 0;
    gauges();
    other_company();
    show_loading = 0;
    show_level();
    show_objects = 1;
    begin_play();
}

static bool guarded(void) {                                     // one of the four is still to be beaten here
    return stage >= 2 && stage <= 4 && !(taken_down & 1 << (stage - 2));
}
NOT_TRIED(8002efbc, it reads the disc)
PORT(8002efbc) void begin_fortress(void) {
    prepare_level();
    if (!stage && !skip_scene) between_levels();
    skip_scene = 0;
    if (S32(0x800d7dc4) == 20000 && stage == 1) {               // for a password's sake
        s32 to = pressed_buttons() & 4 ? 8 : pressed_buttons() & 1 ? 9 : 0;
        if (to) { loaded = 0; stage = to; }
    }
    stop_all_tunes();
    if (!stage) { keeps_health = 0; stage = 1; }
    if (!loaded && stage == 8) film_between(11);
    if (!loaded && stage == 9) film_between(S16(0x80135d96) ? 12 : 21);
    loading(loaded ? -1 : stage >= 8 ? stage + 2 : 9);
    begin_loading(FORTRESS, 3);
    if (!loaded) {
        if (stage < 8) {
            load_code(0x8a);
            load_pictures(0x44);
            load_level_sounds();
            load_moving_pictures(0x43);
            load_weapons();
            load_file_for(OWN, 0x41);
            guest<>(0x80133380);
        } else {
            free_memory();
            clear_textures();
            load_pictures(0x61);
            load_level_sounds();
            load_moving_pictures(0x60);
            load_weapons();
            u32 made = load_file(0x5f), places = load_file(0x62);
            load_file_for(BACKDROP_FILE, 0x40);
            take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
            if (stage == 8) {
                load_file_for(0x800d7fb0, 0x9c);
                load_file_for(0x800d81c8, 0x1e);
                S16(0x800d7e0c) = 1;
            } else {
                load_file_for(0x800d7fe8, 0x9f);
                load_file_for(OWN, 0x5e);
                load_file_for(0x80135d88, 0x5c);
                S16(0x800d7e0c) = 2;
            }
        }
        shared_done();
        loaded = 1;
    } else free_from(shared_end);
    load_file_for(BACKDROP_FILE, 0x40);
    if (stage == 9) unpack_to = take_memory(0xcb20);
    if (stage < 8) {
        u32 made = load_file(0x42), places = load_file(0x45);
        if (guarded()) {
            static const struct { u32 variable; s32 file; } guardians[] = {{0x800d8154, 0x1f}, {0x800d81cc, 0x1d}, {0x800d81c8, 0x1c}};
            load_file_for(guardians[stage - 2].variable, guardians[stage - 2].file);
        } else { load_file_for(0x800d7d20, 0x22); load_file_for(0x800d7de8, 0x23); }
        take_geometry(at_address<geometry_file>(made), at_address<u32>(places), &meshes);
    }
    begin_level_picture();
    first_object();
    scenery(meshes.at);
    nobody_there();
    make_hero();
    if (guarded()) hero_obj->flags ^= MIRRORED;
    if (stage == 9) size_and_turn(moving_scenery(0x5d, 0x800d7e6c, 0x800d8088, 0, 0xbb800), 49, 1024);
    camera_at_hero();
    remember_backdrop();
    spawn(ANYBODY, keep_sky);
    spawn(ANYBODY, turn_sky);
    nothing_placed();
    spawn(PLACER, place_foes);
    if (stage < 8) {
        guest<>(0x801333fc);
        enemies_from(0x80010684);
        spawn(ANYBODY, choose_nearest);
        spawn(ANYBODY, remove_far_ones);
    } else {
        guest<>(0x80133274);
        enemies_from(0x80010f64);
    }
    other_palettes();
    text_palette();
    wait_for_picture();
    gauges();
    other_company();
    show_level();
    show_loading = 0;
    show_objects = 1;
    set_volumes(127, 127);
    if (stage == 8) set_loudness_of_music(U8(0x800d7846));
    if (stage == 9) set_loudness_of_music((u8)(music_volume * 80 / 100));
    begin_song(stage < 8 ? guarded() ? (stage == 4 ? 574 : 573) : 572 : stage == 8 ? 580 : 581);
    spawn(0x75, start_play);
    leave();
}

NOT_TRIED(8002b594, it plays films)
PORT(8002b594) void show_ending(void) {
    keeps_health = 0;
    free_all_memory();
    stop_all_tunes();
    free_memory();
    with_room(320, 64, 0x10000, [](s16) {
        play_film(13, 1);
        play_film(2, 1);
        if (!U8(0x800d826e)) return;
        play_film(19, 1);
        play_film(0, 1);
    }, 0);
    credits = 0;
    lives = 0;
    lose_life();
}

// ---- two fights that belong to other levels --------------------------------------------------------------------------
void keep_pieces_moving(void) {
    for (s32 n = 0; n < mesh_count; n++) if (meshes[n].frame_count > 0) { self->a8 = n; spawn(ANYBODY, keep_moving); }
}
static void start_fires(void) {
    S32(0x800d7d24) = 1;
    self->a0 = 0x800bd2d8;
    spawn_at(ANYBODY, 0x80131f68);
}
NOT_TRIED(80085818, it never ends)
PORT(80085818) void stay_in_arena(void) {
    enum { LEFT_END = -0x2cf00, RIGHT_END = 0x35900 };
    for (;; sleep(2)) {
        if (hero_obj->x > RIGHT_END) hero_obj->x = RIGHT_END;
        if (hero_obj->x < LEFT_END) hero_obj->x = LEFT_END;
    }
}
NOT_TRIED(80085a7c, it goes on until there is somebody)
PORT(80085a7c) void song_of_fire_god(void) {
    sleep(60);
    begin_song(0x22c);
    proc *p;
    while (!(p = find_process(2, 0xffff))) sleep(2);
    last_foe = p;
    leave();
}
NOT_TRIED(800858a8, it reads the disc)
PORT(800858a8) void begin_fire_god(void) {
    eye.y = -0x10000;
    S32(0x800d7680) = 256;
    level = FIRE;
    S32(0x800d76ac) = 2;
    eye_distance = 600;
    S32(0x800d7f5c) = 0x7ff00000;
    U32(OWN) = 0;
    load_file_for(0x800d7f7c, 0x21);
    everything_there();
    keep_pieces_moving();
    spawn_at(0x1e, 0x80132608);
    spawn(0x50, stay_in_arena);
    start_fires();
    spawn(ANYBODY, song_of_fire_god);
    spawn(0x50, wait_for_victory);
}
NOT_TRIED(80086120, it never ends)
PORT(80086120) void open_and_close_vents(void) {                // two places where fire comes out, for 15 seconds each time
    struct fire { s32 kind, f04, x; };
    fire *one = table<fire>(0x80135a0c), *other = table<fire>(0x80135a8c);
    s32 x = places[3].x, other_x = places[4].x;
    for (;; sleep(2)) {
        one->x = x;
        other->x = other_x;
        one->kind = other->kind = 7;
        sleep(900);
        one->kind = other->kind = 0;
        sleep(900);
    }
}
struct opponent { u32 variable; s32 file; u32 other_variable; s32 other_file, chr, bank, bank_file; };
NOT_TRIED(80085af8, it reads the disc)
PORT(80085af8) void begin_duel(void) {                          // one after the other, or nobody
    TABLE(opponent, opponents, 0x800ac43c, 16);
    GLOBAL(s32, which, 0x800d7e48);
    enum { FIRST_WAVE = 0x1010, COMMON = 0, LAST = 16 };
    if (which >= 0) {
        const opponent &he = opponents[which];
        S32(0x800d7a9c) = 0;
        everything_there();
        if (he.bank) {
            u32 to = take_memory(file_size(0x76) + file_size(he.bank_file) + file_size(0xb3));
            to += load_tunes(COMMON, to);
            to += load_tunes(he.bank, to);
            load_tunes(LAST, to);
            s32 place = FIRST_WAVE;
            place += load_waves(COMMON, place);
            place += load_waves(he.bank, place);
            load_waves(LAST, place);
        }
        load_file_for(he.variable, he.file);
        if (he.other_variable) load_file_for(he.other_variable, he.other_file);
        self->a0 = self->a1 = self->a3 = 0;
        self->me.at = 0x21;
        self->script.at = 0;
        self->a8 = -0x4215;
        self->a9 = S32(0x800d7f94) = -0x12c00;
        self->a2 = he.chr;
        spawn(0x71, begin_foe);
        S32(0x800d7a9c) = 1;
        hero_waits = 0;
    } else {
        S32(0x800d82e8) = 0;
        may_begin = 0;
        load_file_for(OWN, 0x3b);
        everything_there();
        keep_pieces_moving();
        hang_ropes();
        spawn_at(ANYBODY, 0x80132608);
        spawn(ANYBODY, open_and_close_vents);
    }
    no_music();
    begin_song(0x22c);
    start_fires();
}

PORT(80032d60) void take_level(void) {
    nothing_here();
    unpack_to = 0x800ecb98;
    kill_all(0, 0);
    clear_level();
    forget_shared_palettes();
    text_palette();
    if (demo) spawn(ANYBODY, run_demo);
    nothing_here();
    if (level < 0) level = -level;
    switch (level) {
    case TEMPLE: spawn(ANYBODY, begin_temple); break;
    case WIND: spawn(ANYBODY, begin_wind); break;
    case WATER: spawn(ANYBODY, begin_water); break;
    case EARTH: spawn(ANYBODY, begin_earth); break;
    case PRISON: spawn(ANYBODY, begin_prison); break;
    case FIRE: spawn(ANYBODY, begin_fire); break;
    case BRIDGE: spawn(ANYBODY, begin_bridge); break;
    case FORTRESS: spawn(ANYBODY, begin_fortress); break;
    case ENDING: spawn(ANYBODY, show_ending); break;
    case OPPONENTS: if (S32(0x800d7e48) < 0) { spawn(ANYBODY, begin_opponents); break; }     // falls through
    case ARENA: spawn(ANYBODY, begin_arena); break;
    }
    nothing_here();
    leave();
}

// ---- a new game, and a list of opponents (left in the game by its makers) -----------------------------------------------------
static void load_menu_pictures(void) {
    free_memory();
    clear_textures();
    load_pictures(0x55);
    load_weapons();
    text_palette();
    put_palette(U32(WEAPONS) + 0x800bd518, 256, SECOND_COLOURS);            // sic
}
NOT_TRIED(8002a830, it reads the disc)
PORT(8002a830) void new_game(void) {
    keeps_health = 0;
    stop_all_tunes();
    forget_all_tunes();
    forget_all_waves();
    free_memory();
    shared_done();
    reset_game();
    text_palette();
    picture_time = 30;
    two_empty_pictures();
    S32(0x800d7a98) = 1;
    load_menu_pictures();
    begin_level_picture();
    first_object();
    S32(0x800d822c) = 0;
    nobody_there();
    show_loading = 0;
    skip_scene = level != 0;
    S32(0x800d76b4) = 1;
    spawn(ANYBODY, take_level);
    leave();
}

NOT_TRIED(8002ac74, it reads the disc)
PORT(8002ac74) void begin_opponents(void) {
    bare_screen();
    level = -1;
    keeps_health = 0;
    picture_time = 30;
    two_empty_pictures();
    next_palette = blending = 0;
    load_menu_pictures();
    begin_level_picture();
    unpacked_end = unpack_to;
    straight_view();
    may_begin = 1;
    first_object();
    S32(0x800d822c) = 0;
    nobody_there();
    spawn(ANYBODY, choose_opponent);
    no_music();
    S32(0x800d76b4) = 0;
    show_objects = 1;
    leave();
}

NOT_TRIED(8002aa18, it never ends)
PORT(8002aa18) void choose_opponent(void) {
    enum { DRAGON = 850 };
    s32 now = 0, picture = 0, turns = 0;
    u16 was = 0;
    for (;;) {
        u16 pad = pad_now, pressed = (pad ^ was) & pad;
        was = pad;
        if (pressed & 0x4000) now++;
        if (pressed & 0x1000) now--;
        if (pressed & 8) difficulty = difficulty ? difficulty - 1 : 9;
        if (pressed & 4) difficulty = difficulty < 9 ? difficulty + 1 : 0;
        if (pressed & 12) U8(U32(0x800ac760) + 5) = '0' + difficulty;
        if (now < 0) now = 24;
        if (now > 24) now = 0;
        S32(0x800d7e48) = now;
        text_at(80, 20, 1);
        print_small(table<u8>(0x80013704));
        s32 x = 24, y = 40, n = 0;
        for (ptr<u8> *text = table<ptr<u8>>(0x800ac6f8); *text; text++) {
            text_at(x, y, 1);
            print_small(*text);
            if (n == now) { text_at(x - 22, y - 3, 1); put_small_picture_here(DRAGON + picture, SECOND_COLOURS); }
            y += 12;
            if (++n == 15) { x = 168; y = 40; }
        }
        if (++turns & 1) picture = (picture + 1) % 9;
        sleep(2);
    }
}

// ---- the menu -----------------------------------------------------------------------------------------------------------------------
NOT_TRIED(80031148, it reads the disc)
PORT(80031148) void prepare_menu(void) {
    stop_all_tunes();
    bare_screen();
    S32(0x800d76b4) = 0;
    loaded = 0;
    game_mode = 1;
    free_all_memory();
    free_memory();
    shared_done();
    stage = 0;
    picture_time = 2;
    two_empty_pictures();
    next_palette = blending = 0;
    S32(0x800d7a98) = 1;
    free_memory();
    clear_textures();
    load_pictures(0x54);
    s32 was = level;
    level = FIRE;                                               // for its sounds
    load_level_sounds();
    level = was;
    begin_level_picture();
    unpacked_end = unpack_to;
    straight_view();
    may_begin = 1;
    scene = nullptr;
    S32(0x800d822c) = 0;
    nobody_there();
}
NOT_TRIED(800312f0, it reads the disc)
PORT(800312f0) void back_to_menu(void) {
    show_objects = 1;
    set_brightness(128);
    for (int i = 0; i < 2; i++) { write_line({115, 110, 0x800d7794}); sleep(2); }
    clear_textures();
    prepare_menu();
    spawn(ANYBODY, title_menu);
    show_objects = 1;
    leave();
}
PORT(80031394) void begin_menu(void) {
    spawn(ANYBODY, show_makers);
    show_objects = 1;
    leave();
}
