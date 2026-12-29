// OpenMKZero port: where a run goes, and what is written down on the way. The checker (registry.cpp) and the native player
// (alone.cpp) share this, so that one can be compared with the other.
//
//     --option trace=FILE        a checksum of the game's memory after each process's turn
//     --option dump=N:FILE       the memory after turn N
//     --option images=N/M/K:NAME the memory after turn N and every M turns more, K times: NAME-<turn>.ram
//     --option watch=FILE        where the hero and his foe are and what they do, frame by frame: to write routes with
//     --option level=N[/STAGE]   a new game begins there
//     --option movies=off        no films
//     --option health=keep       nobody can kill the hero
//     --option change=LIST       at a frame the hero stands elsewhere, at a place or on one of the floors, whoever he
//                                fights has other health, or a word or a part of one is another:
//                                1500:hero=4622/240 1500:floor=12 1550:foe=1 1600:0x800d8074.2=3
#include <stdarg.h>
#include <stdlib.h>
#include "level.h"
#include "registry.h"
#include "way.h"
extern "C" {
#include "devices.h"
}

void port_stop(u32 where, const char *what, ...) {
    char text[400];
    va_list ap;
    va_start(ap, what);
    vsnprintf(text, sizeof text, what, ap);
    va_end(ap);
    psx_stop(PSX_STOP_ERROR, where, "%s", text);
}

// ---- what is written down -----------------------------------------------------------------------------
static FILE *trace_file, *watch_file;
static u64 trace_turns, dump_turn = ~(u64)0;
static const char *dump_file;
static struct { u32 next, step, count; const char *name; } images;

// Where a run goes. Both versions are led there in the same way, between two routines.
static struct { int level = -1, stage; bool no_films, keeps_health, begun; } way;
bool films_are_off(void) { return way.no_films; }
enum { TO_HERO = 0, TO_FOE = -1, TO_FLOOR = -2 };               // change::size, if it is no number of bytes
struct change { u32 frame, address; s32 value, y; int size; };
static change changes[64];
static int change_count, changes_done;
static void read_changes(const char *text) {
    for (int n = 0; *text; text += n) {
        change c = {};
        int more = 0;
        if (sscanf(text, " %u:hero=%d/%d%n", &c.frame, &c.value, &c.y, &(n = 0)) == 3 && n) c.size = TO_HERO;
        else if (sscanf(text, " %u:foe=%d%n", &c.frame, &c.value, &(n = 0)) == 2 && n) c.size = TO_FOE;
        else if (sscanf(text, " %u:floor=%d%n", &c.frame, &c.value, &(n = 0)) == 2 && n) c.size = TO_FLOOR;
        else {
            unsigned long long address;
            if (sscanf(text, " %u:%llx%n", &c.frame, &address, &(n = 0)) != 2 || !n) psx_game_option_reject("change");
            c.address = (u32)address;
            c.size = 4;
            if (sscanf(text + n, ".%d%n", &c.size, &more) == 1) n += more;
            if (sscanf(text + n, "=%i%n", &c.value, &(more = 0)) != 1 || !more) psx_game_option_reject("change");
            n += more;
        }
        if (change_count == sizeof changes / sizeof *changes) psx_game_option_reject("change");
        changes[change_count++] = c;
        while (text[n] == ' ') n++;
    }
}
static void put_hero(s32 x, s32 y) {
    hero_obj->x = hero_obj->was_x = eye.x = x * 256;
    hero_obj->y = hero_obj->was_y = y * 256;
    eye.y = hero_obj->y - eye_height;
}
static void put_hero_on_floor(u32 n) {                          // one not too far away, if he can be moved
    if (!hero_obj || !hero || !hero->health || hero->on_rope || hero_waits) return;
    s32 near_by[200], count = 0;
    for (s32 i = 0; i < floor_count && count < 200; i++) {
        s32 x = floors[i].x - (hero_obj->x >> 8), y = floors[i].y - (hero_obj->y >> 8);
        if (floor_there[i] && x > -2500 && x < 2500 && y > -1200 && y < 1200) near_by[count++] = i;
    }
    if (!count) return;
    const platform &f = floors[near_by[n % (u32)count]];
    put_hero(f.x + (f.points[0].x + f.points[f.count - 1].x) / 2, f.y + f.points[f.count / 2].y);
    hero_obj->z = hero_obj->was_z = f.z * 256;
    hero_obj->path = 0;
    hero_obj->grip = 0;
}
static void change_things(void) {
    for (; changes_done < change_count && psx_frames >= changes[changes_done].frame; changes_done++) {
        const change &c = changes[changes_done];
        if ((c.size == TO_HERO && !hero_obj) || (c.size == TO_FOE && !foe)) return;            // when he is there
        if (c.size == TO_HERO) put_hero(c.value, c.y);
        else if (c.size == TO_FLOOR) put_hero_on_floor((u32)c.value);
        else if (c.size == TO_FOE) foe->health = (u16)c.value;
        else if (c.size == 1) U8(c.address) = c.value;
        else if (c.size == 2) S16(c.address) = c.value;
        else if (c.size == 4) S32(c.address) = c.value;
    }
}
void read_way(void) {
    if (const char *list = psx_game_option("change")) read_changes(list);
    const char *level = psx_game_option("level"), *films = psx_game_option("movies"), *health = psx_game_option("health");
    if (level && sscanf(level, "%d/%d", &way.level, &way.stage) < 1) psx_game_option_reject("level");
    if (films && !(way.no_films = !strcmp(films, "off"))) psx_game_option_reject("movies");
    if (health && !(way.keeps_health = !strcmp(health, "keep"))) psx_game_option_reject("health");
    const char *dump = psx_game_option("dump"), *trace = psx_game_option("trace");
    if (trace && !(trace_file = fopen(trace, "wb"))) psx_game_option_reject("trace");
    if (const char *path = psx_game_option("watch")) watch_file = fopen(path, "w");
    if (dump) {
        char *end;
        dump_turn = strtoull(dump, &end, 0);
        dump_file = *end == ':' ? end + 1 : "turn.ram";
    }
    if (const char *text = psx_game_option("images"))
        if (sscanf(text, "%u/%u/%u", &images.next, &images.step, &images.count) == 3 && strchr(text, ':')) images.name = strchr(text, ':') + 1;
}
bool led(psx_cpu *c, u32 entry) {                        // whether that was all there is to do
    if (entry == 0x80084f04u && films_are_off()) { c->r[2] = 0; return true; }
    if (entry == 0x8002a830u && way.level >= 0) S32(0x800d76a8) = way.level;          // a new game
    if (entry == 0x80032d60u && way.level >= 0 && !way.begun) { way.begun = true; stage = (s16)way.stage; }
    return false;
}

// The two frames keep the address of a list nobody uses. Drawing a mesh puts a register there that it has
// not set, and nothing reads it. The geometry library keeps the address it was called from.
static const u32 leftovers[] = {0x80118e4cu, 0x801288f4u, 0x800d2308u};
enum { LEFTOVERS = sizeof leftovers / sizeof *leftovers };
static const left_over *left_overs;                           // and what single levels leave: see LEFT_OVER
left_over::left_over(const char *a, u32 b, u32 c) : level(a), from(b), to(c), next(left_overs) { left_overs = this; }
static bool is_there(const left_over *o) { return !strcmp(o->level, "main") || has_code_of(o->level); }
bool port_leftover(u32 at) {
    for (u32 a : leftovers) if (a == at) return true;
    for (const left_over *o = left_overs; o; o = o->next) if (at >= o->from && at < o->to && is_there(o)) return true;
    return false;
}

// ---- following a whole run ------------------------------------------------------------------------
static u64 mix(u64 h, u64 v) { h = (h ^ v) * 0x9E3779B97F4A7C15ull; return h ^ (h >> 29); }

static u64 checksum(u32 from, u32 to, u64 h) {
    u32 a = from;
    for (; a + 32 <= to; a += 32) {
        u64 v[4];
        memcpy(v, psx_ram + a, 32);
        h = mix(h, v[0]) + mix(~h, v[1]);
        h = mix(h, v[2]) + mix(~h, v[3]);
    }
    for (; a < to; a += 4) { u32 v; memcpy(&v, psx_ram + a, 4); h = mix(h, v); }
    return h;
}

// The second to fourth corner of a shaded quad keep an unused byte beside their colour. It comes from the
// level's file, or, for a quad that a process has built on its stack, from whatever lay there.
static void clear_unused_colours(void) {
    for (frame *f = frames; f < frames + 2; f++)
        for (packet *q = (packet *)f->packets; (u8 *)(q + 1) <= (u8 *)&f->next; q++)
            if ((q->code & 0xfc) == 0x3c) q->p1 = q->p2 = q->p3 = 0;
}

// Two versions of the game are in step if their memory agrees, apart from what only the original uses:
// each process's saved registers and stack, the scheduler's own, and the main program's stack.
static u64 memory_checksum(void) {
    enum { PROCESSES = 0xF9428, SIZE = 0x420, COUNT = 60 };
    u32 kept[LEFTOVERS];
    clear_unused_colours();
    for (int i = 0; i < LEFTOVERS; i++) { memcpy(&kept[i], host_of(leftovers[i]), 4); memset(host_of(leftovers[i]), 0, 4); }
    for (const left_over *o = left_overs; o; o = o->next) if (is_there(o)) memset(host_of(o->from), 0, o->to - o->from);
    u64 h = checksum(0x10000, PROCESSES, 1);
    for (unsigned i = 0; i < COUNT; i++) {
        u32 p = PROCESSES + i * SIZE;
        u32 next; memcpy(&next, psx_ram + p, 4);
        h = mix(h, next);
        for (u32 a = p + 0x338; a < p + SIZE; a += 4) { u32 v; memcpy(&v, psx_ram + a, 4); h = mix(h, v); }
    }
    h = checksum(PROCESSES + COUNT * SIZE, 0x12E660, h);
    h = checksum(0x12E6A0, 0x1F8000, h);
    for (int i = 0; i < LEFTOVERS; i++) memcpy(host_of(leftovers[i]), &kept[i], 4);
    return h;
}

static void save(const char *name) {
    FILE *f = fopen(name, "wb");
    if (f) { fwrite(psx_ram, 1, 0x200000, f); fclose(f); }
}

static void write_who(const proc *p, const obj *o) {
    if (p && o) fprintf(watch_file, "\t%u %d/%d%s action %x health %u", o->chr, o->x >> 8, o->y >> 8, o->flags & MIRRORED ? " <" : " >",
                        p->action, p->health);
}
static void write_watch(void) {
    static u32 last;
    if (last == psx_frames || (game_mode != 2 && game_mode != 25)) return;            // in play, or in a demo
    last = (u32)psx_frames;
    fprintf(watch_file, "%u\t%d/%d", last, level, stage);
    write_who(hero, hero_obj);
    if (foe) write_who(foe, foe->me);
    fputc('\n', watch_file);
}

void port_trace(u32 process, u32 function) {
    if (way.keeps_health && hero && hero->health) hero->health = 166;
    change_things();
    if (watch_file) write_watch();
    if (trace_file) {
        struct { u64 checksum; u32 frame, process, function, pid; } line;
        line.checksum = memory_checksum();
        line.frame = (u32)psx_frames;
        line.process = process;
        line.function = function;
        line.pid = 0;
        memcpy(&line.pid, psx_ram + ((process + 0x3D8) & 0x1FFFFF), 2);
        fwrite(&line, sizeof line, 1, trace_file);
    }
    if (images.count && trace_turns == images.next) {
        char name[1000];
        snprintf(name, sizeof name, "%s-%06u.ram", images.name, images.next);
        save(name);
        images.count--;
        images.next += images.step;
    }
    if (trace_turns++ == dump_turn && dump_file) {
        save(dump_file);
        psx_stop(PSX_STOP_BUDGET, 0, "turn %llu", (unsigned long long)dump_turn);
    }
}
