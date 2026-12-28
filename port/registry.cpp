// OpenMKZero port: the registry of native routines, and how they are checked.
//
// Every routine of the game is reached through mkz_port (the build wraps them all). It either runs the
// player's recompiled original or the native routine from port/:
//
//     --option port=off          the originals (the reference)
//     --option port=on           native wherever there is a routine
//     --option port=check        both on the same memory, one after the other, comparing what they did
//     --option only=A,B          native for the routines at these addresses, originals for the rest
//     --option except=A,B        the other way round
//     --option port-report=FILE  calls, comparisons and differences per routine
//     --option trace=FILE        a checksum of the game's memory after each process's turn
//     --option blocks=FILE       which parts of the originals ran
//     --option dump=N:FILE       the memory after turn N
//     --option images=N/M/K:NAME the memory after turn N and every M turns more, K times: NAME-<turn>.ram
//     --option level=N[/STAGE]   a new game begins there (either version of the game)
//     --option movies=off        no films
//     --option health=keep       nobody can kill the hero
//     --option change=LIST       at a frame the hero stands elsewhere, or a word or half of one is another:
//                                1500:hero=4622/240 1600:0x800d7ee4=7 1600:0x800d8074.2=3
//     --option try=FOLDER        start each routine on purpose, in such images (trials.cpp)
//
// In a comparison the original's result is kept, so one difference does not lead to others.
#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include "trials.h"
extern "C" {
#include "devices.h"
}
#include "mkz.h"

psx_cpu *cpu;

extern "C" {
#include "hooks.h"
void mkz_transfer(psx_cpu *c, psx_func reference, uint32_t entry);
void mkz_port(psx_cpu *c, psx_func reference, uint32_t entry);
}

void port_stop(u32 where, const char *what, ...) {
    char text[400];
    va_list ap;
    va_start(ap, what);
    vsnprintf(text, sizeof text, what, ap);
    va_end(ap);
    psx_stop(PSX_STOP_ERROR, where, "%s", text);
}

// ---- looking routines up ---------------------------------------------------------------------------
enum { FIRST = 0x80010000, LAST = 0x80140000, OVERLAY = 0x80130FF8 };
static u16 main_index[(OVERLAY - FIRST) / 4];                 // position in routines[] + 1
static u16 overlay_index[MODULES][(LAST - OVERLAY) / 4];

static const routine *find(unsigned module, u32 address) {
    u16 n = 0;
    if (module == MAIN) { if (address >= FIRST && address < OVERLAY) n = main_index[(address - FIRST) / 4]; }
    else if (address >= OVERLAY && address < LAST) n = overlay_index[module][(address - OVERLAY) / 4];
    return n ? &routines[n - 1] : nullptr;
}

// ---- settings --------------------------------------------------------------------------------------
static enum { OFF, ON, CHECK, TRY } mode;
static struct state { bool use; u32 calls, checks, differences, waits; } *states;
static const char *report_file;
static FILE *trace_file;
static u64 trace_turns, dump_turn = ~(u64)0;
static const char *dump_file;
static struct { u32 next, step, count; const char *name; } images;

bool port_native(void) { return mode != OFF; }

static bool listed(const char *list, u32 address, const char *name) {
    for (; list && *list; list += strcspn(list, ","), list += *list == ',') {
        size_t n = strcspn(list, ",");
        if (strlen(name) == n && !strncmp(list, name, n)) return true;
        char *end;
        u32 value = (u32)strtoul(list, &end, 16);
        if (end == list + n && value == address) return true;
    }
    return false;
}

static u8 agreed[MKZ_BLOCKS];                  // what ran in comparisons that came out equal

static void report(void) {
    char name[1000];
    snprintf(name, sizeof name, "%s.blocks", report_file);
    if (FILE *b = fopen(name, "wb")) { fwrite(agreed, 1, sizeof agreed, b); fclose(b); }
    FILE *f = fopen(report_file, "w");
    if (!f) return;
    fprintf(f, "address\tmodule\tname\tcalls\tchecks\tdifferences\twaits\n");
    for (unsigned i = 0; i < routine_count; i++)
        fprintf(f, "%08x\t%u\t%s\t%u\t%u\t%u\t%u\n", routines[i].address, routines[i].module, routines[i].name,
                states[i].calls, states[i].checks, states[i].differences, states[i].waits);
    fclose(f);
}

static void save_blocks(void) {
    FILE *f = fopen(psx_game_option("blocks"), "wb");
    if (f) { fwrite(mkz_blocks, 1, sizeof mkz_blocks, f); fclose(f); }
}

// Where a run goes. Both versions are led there in the same way, between two routines.
static struct { int level = -1, stage; bool no_films, keeps_health, begun; } way;
bool films_are_off(void) { return way.no_films; }
struct change { u32 frame, address; s32 value, y; int size; };                               // size 0: the hero, to value and y
static change changes[64];
static int change_count, changes_done;
static void read_changes(const char *text) {
    for (int n = 0; *text; text += n) {
        change c = {};
        int more = 0;
        if (sscanf(text, " %u:hero=%d/%d%n", &c.frame, &c.value, &c.y, &(n = 0)) == 3 && n) c.size = 0;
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
static void change_things(void) {
    for (; changes_done < change_count && psx_frames >= changes[changes_done].frame; changes_done++) {
        const change &c = changes[changes_done];
        if (!c.size && !hero_obj) return;                       // when he is there
        if (c.size == 1) U8(c.address) = c.value;
        else if (c.size == 2) S16(c.address) = c.value;
        else if (c.size == 4) S32(c.address) = c.value;
        else {
            hero_obj->x = hero_obj->was_x = eye.x = c.value * 256;
            hero_obj->y = hero_obj->was_y = c.y * 256;
            eye.y = hero_obj->y - eye_height;
        }
    }
}
static void read_way(void) {
    if (const char *list = psx_game_option("change")) read_changes(list);
    const char *level = psx_game_option("level"), *films = psx_game_option("movies"), *health = psx_game_option("health");
    if (level && sscanf(level, "%d/%d", &way.level, &way.stage) < 1) psx_game_option_reject("level");
    if (films && !(way.no_films = !strcmp(films, "off"))) psx_game_option_reject("movies");
    if (health && !(way.keeps_health = !strcmp(health, "keep"))) psx_game_option_reject("health");
}
static bool led(psx_cpu *c, u32 entry) {                        // whether that was all there is to do
    if (entry == 0x80084f04u && films_are_off()) { c->r[2] = 0; return true; }
    if (entry == 0x8002a830u && way.level >= 0) S32(0x800d76a8) = way.level;          // a new game
    if (entry == 0x80032d60u && way.level >= 0 && !way.begun) { way.begun = true; stage = (s16)way.stage; }
    return false;
}

static void setup(psx_cpu *c) {
    cpu = c;
    const char *how = psx_game_option("port"), *only = psx_game_option("only"), *except = psx_game_option("except");
    const char *dump = psx_game_option("dump"), *trace = psx_game_option("trace");
    if (how && !strcmp(how, "on")) mode = ON;
    else if (how && !strcmp(how, "check")) mode = CHECK;
    else if (how && strcmp(how, "off")) psx_game_option_reject("port");
    states = (state *)calloc(routine_count + 1, sizeof *states);
    for (unsigned i = 0; i < routine_count; i++) {
        const routine &r = routines[i];
        states[i].use = only ? listed(only, r.address, r.name) : !listed(except, r.address, r.name);
        if (r.module == MAIN) main_index[(r.address - FIRST) / 4] = (u16)(i + 1);
        else overlay_index[r.module][(r.address - OVERLAY) / 4] = (u16)(i + 1);
    }
    read_way();
    if (trace && !(trace_file = fopen(trace, "wb"))) psx_game_option_reject("trace");
    if (dump) {
        char *end;
        dump_turn = strtoull(dump, &end, 0);
        dump_file = *end == ':' ? end + 1 : "turn.ram";
    }
    if (const char *text = psx_game_option("images"))
        if (sscanf(text, "%u/%u/%u", &images.next, &images.step, &images.count) == 3 && strchr(text, ':')) images.name = strchr(text, ':') + 1;
    if ((report_file = psx_game_option("port-report"))) atexit(report);
    if (psx_game_option("blocks")) atexit(save_blocks);
    if (const char *path = psx_game_option("probe")) run_probe(path);
    if (const char *folder = psx_game_option("try")) { mode = TRY; run_trials(folder); }
}

enum : u32 { SCHEDULER = 0x8012e668 };        // where the original keeps the kernel's own registers

// ---- comparing -------------------------------------------------------------------------------------
enum { PAGE = 4096, PAGES = 0x200000 / PAGE };
static u8 before[0x200000], after[0x200000];
static u8 changed[PAGES];
static enum { IDLE, ORIGINAL, NATIVE } comparing;
static jmp_buf gave_up;
static u64 next_event;

// Events stay away while two versions run one after the other: neither may see an interrupt.
void port_waits(u32 where) {
    (void)where;
    if (comparing != IDLE) longjmp(gave_up, 1);
}

static void sync_before(void) {
    for (unsigned p = 0; p < PAGES; p++)
        if (memcmp(before + p * PAGE, psx_ram + p * PAGE, PAGE)) memcpy(before + p * PAGE, psx_ram + p * PAGE, PAGE);
}

static void put_back(void) {
    for (unsigned p = 0; p < PAGES; p++)
        if (memcmp(before + p * PAGE, psx_ram + p * PAGE, PAGE)) memcpy(psx_ram + p * PAGE, before + p * PAGE, PAGE);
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

static bool differs(const routine &r, u32 low, u32 high, const psx_cpu &start, const psx_cpu &original, const psx_cpu &native) {
    unsigned shown = 0;
    bool wrong = false;
    auto say = [&](const char *what, u32 at_, u32 was, u32 want, u32 got) {
        if (!wrong) fprintf(stderr, "port: %s (%08x) with %08x %08x %08x %08x differs\n", r.name, r.address,
                            start.r[4], start.r[5], start.r[6], start.r[7]);
        wrong = true;
        if (shown++ < 12) fprintf(stderr, "    %s %08x: was %08x, the original leaves %08x, native %08x\n", what, at_, was, want, got);
    };
    u32 mask = r.result == RESULT_BYTE ? 0xFFu : r.result == RESULT_HALF ? 0xFFFFu : 0xFFFFFFFFu;
    if (r.result != RESULT_NONE && ((original.r[2] ^ native.r[2]) & mask))
        say("answer", 0, 0, original.r[2] & mask, native.r[2] & mask);
    for (unsigned p = 0; p < PAGES; p++) {
        const u8 *want = changed[p] ? after + p * PAGE : before + p * PAGE, *got = psx_ram + p * PAGE;
        if (!memcmp(want, got, PAGE)) continue;
        for (unsigned o = 0; o < PAGE; o += 4) {
            u32 a = 0x80000000u + p * PAGE + o, x, y, w;
            memcpy(&x, want + o, 4); memcpy(&y, got + o, 4); memcpy(&w, before + p * PAGE + o, 4);
            if (x == y || (a >= low && a < high) || (a >= SCHEDULER && a < SCHEDULER + 0x38)) continue;
            if (!port_leftover(a)) say("memory", a, w, x, y);
        }
    }
    return wrong;
}

static void compare(psx_cpu *c, psx_func original, unsigned n) {
    const routine &r = routines[n];
    static psx_cpu start, finish, native;
    static u8 fast[0x400], fast_after[0x400];
    sync_before();
    memcpy(fast, scratchpad, sizeof fast);
    start = *c;
    next_event = psx_next_event;
    psx_next_event = ~(u64)0;
    if (setjmp(gave_up)) {                                    // it waits, so it cannot be repeated
        put_back();
        memcpy(scratchpad, fast, sizeof fast);
        *cpu = start;
        psx_next_event = next_event;
        comparing = IDLE;
        states[n].waits++;
        r.call(cpu);
        return;
    }
    comparing = ORIGINAL;
    static u8 so_far[MKZ_BLOCKS], touched[MKZ_BLOCKS];
    memcpy(so_far, mkz_blocks, sizeof so_far);
    memset(mkz_blocks, 0, sizeof mkz_blocks);
    original(c);
    memcpy(touched, mkz_blocks, sizeof touched);
    memcpy(mkz_blocks, so_far, sizeof so_far);
    finish = *c;
    for (unsigned p = 0; p < PAGES; p++)
        if ((changed[p] = memcmp(before + p * PAGE, psx_ram + p * PAGE, PAGE) != 0)) {
            memcpy(after + p * PAGE, psx_ram + p * PAGE, PAGE);
            memcpy(psx_ram + p * PAGE, before + p * PAGE, PAGE);
        }
    memcpy(fast_after, scratchpad, sizeof fast);
    memcpy(scratchpad, fast, sizeof fast);
    *c = start;
    comparing = NATIVE;
    r.call(c);
    native = *c;
    // What lies below the stack pointer is the original's own scratch space.
    u32 top = start.r[29];
    if (differs(r, top - 0x400, top, start, finish, native)) states[n].differences++;
    else for (unsigned i = 0; i < MKZ_BLOCKS; i++) agreed[i] |= touched[i];
    states[n].checks++;
    for (unsigned p = 0; p < PAGES; p++) {
        const u8 *want = changed[p] ? after + p * PAGE : before + p * PAGE;
        if (memcmp(want, psx_ram + p * PAGE, PAGE)) memcpy(psx_ram + p * PAGE, want, PAGE);
    }
    memcpy(scratchpad, fast_after, sizeof fast);
    *c = finish;
    psx_next_event = next_event;
    comparing = IDLE;
}

// The first calls of a routine are all compared, later ones less and less often.
static bool due(const state &s) {
    if (s.differences >= 20 || s.waits > 40 + 4 * s.checks) return false;
    return s.checks < 60 || s.calls % (s.checks / 6) == 0;
}

// ---- the way in ------------------------------------------------------------------------------------
static bool transfers(u32 entry) { return entry == 0x800381c8u || entry == 0x80038224u || entry == 0x800382b0u; }

static bool native_side;
void port_side(bool native) { native_side = native; }
bool port_uses(unsigned n) { return states[n].use; }

psx_func port_original(const routine &r) {
    if (r.module == MAIN) return psx_find_function(r.address);
    const psx_overlay *o = psx_overlay_loaded(OVERLAY);
    for (unsigned i = 0; o && i < o->function_count; i++)
        if (o->functions[i].address == r.address) return o->functions[i].func;
    return nullptr;
}

// In a trial there is no kernel, and the originals run as they are or not at all.
static void enter_trial(psx_cpu *c, psx_func original, u32 entry, unsigned module) {
    if (entry == 0x800389b8u) { trial_sleep((s16)c->r[4]); return; }
    if (entry == 0x800386f8u) trial_over(LEFT, 0);
    if (transfers(entry)) trial_over(WENT_ON, 0);
    const routine *r = find(module, entry);
    if (!r) trial_call(entry, c->r[4], c->r[5]);
    if (!native_side) r = nullptr;
    if (r) r->call(c);
    else original(c);
}

static void enter(psx_cpu *c, psx_func original, u32 entry, unsigned module) {
    if ((entry == 0x80084f04u || entry == 0x8002a830u || entry == 0x80032d60u) && led(c, entry)) return;
    if (mode == TRY) { enter_trial(c, original, entry, module); return; }
    const routine *r = mode == OFF ? nullptr : find(module, entry);
    unsigned n = r ? (unsigned)(r - routines) : 0;
    if (r && states[n].use) {
        states[n].calls++;
        if (comparing == ORIGINAL) original(c);
        else if (mode == CHECK && comparing == IDLE && due(states[n])) compare(c, original, n);
        else r->call(c);
        return;
    }
    if (module == MAIN && transfers(entry)) { port_waits(entry); mkz_transfer(c, original, entry); }
    else original(c);
}

extern "C" {
void mkz_port(psx_cpu *c, psx_func original, uint32_t entry) { enter(c, original, entry, MAIN); }
#define LEVEL(name, module) \
    void mkz_port_##name(psx_cpu *c, psx_func original, uint32_t entry) { enter(c, original, entry, module); }
LEVEL(bridge, BRIDGE) LEVEL(earth, EARTH) LEVEL(fire, FIRE) LEVEL(fortress, FORTRESS)
LEVEL(prison, PRISON) LEVEL(temple, TEMPLE) LEVEL(water, WATER) LEVEL(wind, WIND)
}

void call_address(u32 address, const u32 *arguments, unsigned count) {
    psx_cpu *c = cpu;
    u32 kept[32];
    memcpy(kept, c->r, sizeof kept);
    // On the scratchpad the callee begins where the original's would: what it finds in its frame may matter.
    u32 room = count <= 4 && c->r[29] == 0x1f8003f8u ? 0 : 4 * (count < 4 ? 4 : count);
    c->r[29] = (c->r[29] - room) & ~7u;
    for (unsigned i = 0; i < count; i++) {
        if (i < 4) c->r[4 + i] = arguments[i];
        else memcpy(host_of(c->r[29] + 4 * i), &arguments[i], 4);
    }
    c->r[31] = 0x80000080u;                                    // no routine is there: a plain return
    psx_call(c, address, 0);
    u32 answer = c->r[2];
    memcpy(c->r, kept, sizeof kept);
    c->r[2] = answer;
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

void port_trace(u32 process, u32 function) {
    if (way.keeps_health && hero && hero->health) hero->health = 166;
    change_things();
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
static void turn_ended(uint32_t process) {
    u32 function;
    memcpy(&function, psx_ram + ((process + 0x3F0) & 0x1FFFFF), 4);
    port_trace(process, function);
}

// The rest of the program finds the port through these, when it is linked in.
static struct link { link() { mkz_on_init = setup; mkz_on_turn = turn_ended; mkz_on_wait = port_waits; } } linked;

// ---- the table ------------------------------------------------------------------------------------
#define ROUTINE(module, address, name, file) \
    {address, module, bridge<decltype(&name), &name>::kind, bridge<decltype(&name), &name>::count, \
     bridge<decltype(&name), &name>::kinds, bridge<decltype(&name), &name>::call, #name, file},
const routine routines[] = {
#include "table.inc"
    {0, 0, 0, 0, nullptr, nullptr, "", ""}};
const unsigned routine_count = sizeof routines / sizeof *routines - 1;
