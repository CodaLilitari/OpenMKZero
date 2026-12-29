// OpenMKZero port: how the native routines are checked against the originals.
//
// In the checker every routine of the game is reached through mkz_port (the build wraps them all). It either runs the
// player's recompiled original or the native routine from port/:
//
//     --option port=off          the originals (the reference)
//     --option port=on           native wherever there is a routine
//     --option port=check        both on the same memory, one after the other, comparing what they did
//     --option only=A,B          native for the routines at these addresses, originals for the rest
//     --option except=A,B        the other way round
//     --option port-report=FILE  calls, comparisons and differences per routine
//     --option blocks=FILE       which parts of the originals ran
//     --option try=FOLDER        start each routine on purpose, in images of the memory (trials.cpp)
//
// Where a run goes, and what is written down of it, is in way.cpp.
// In a comparison the original's result is kept, so one difference does not lead to others.
#include <setjmp.h>
#include <stdlib.h>
#include "nothing.h"
#include "trials.h"
#include "way.h"
extern "C" {
#include "devices.h"
}
#include "level.h"

psx_cpu *cpu;

extern "C" {
#include "hooks.h"
void mkz_transfer(psx_cpu *c, psx_func reference, uint32_t entry);
void mkz_port(psx_cpu *c, psx_func reference, uint32_t entry);
}

// ---- settings --------------------------------------------------------------------------------------
static enum { OFF, ON, CHECK, TRY } mode;
static struct state { bool use; u32 calls, checks, differences, waits; } *states;
static const char *report_file;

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

static void setup(psx_cpu *c) {
    cpu = c;
    const char *how = psx_game_option("port"), *only = psx_game_option("only"), *except = psx_game_option("except");
    if (how && !strcmp(how, "on")) mode = ON;
    else if (how && !strcmp(how, "check")) mode = CHECK;
    else if (how && strcmp(how, "off")) psx_game_option_reject("port");
    list_routines();
    states = (state *)calloc(routine_count + 1, sizeof *states);
    for (unsigned i = 0; i < routine_count; i++)
        states[i].use = only ? listed(only, routines[i].address, routines[i].name) : !listed(except, routines[i].address, routines[i].name);
    read_way();
    if ((report_file = psx_game_option("port-report"))) atexit(report);
    if (psx_game_option("blocks")) atexit(save_blocks);
    if (const char *path = psx_game_option("probe")) run_probe(path);
    if (const char *folder = psx_game_option("try")) { mode = TRY; run_trials(folder); }
    follow_nothing();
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
    const psx_overlay *o = psx_overlay_loaded(LEVEL_CODE);
    for (unsigned i = 0; o && i < o->function_count; i++)
        if (o->functions[i].address == r.address) return o->functions[i].func;
    return nullptr;
}

// In a trial there is no kernel, and the originals run as they are or not at all.
static void enter_trial(psx_cpu *c, psx_func original, u32 entry, unsigned module) {
    if (entry == 0x800389b8u) { trial_sleep((s16)c->r[4]); return; }
    if (entry == 0x800386f8u) trial_over(LEFT, 0);
    if (transfers(entry)) trial_over(WENT_ON, 0);
    const routine *r = routine_at(module, entry);
    if (!r) trial_call(entry, c->r[4], c->r[5]);
    if (!native_side) r = nullptr;
    if (r) r->call(c);
    else original(c);
}

static void enter(psx_cpu *c, psx_func original, u32 entry, unsigned module) {
    if ((entry == 0x80084f04u || entry == 0x8002a830u || entry == 0x80032d60u) && led(c, entry)) return;
    if (mode == TRY) { enter_trial(c, original, entry, module); return; }
    const routine *r = mode == OFF ? nullptr : routine_at(module, entry);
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

void go_to(u32 address) { psx_call(cpu, address, 0); }        // by way of mkz_port, if it is one of the game's
void code_is_loaded(s32) {}                                   // the runtime recognises it by itself

static void turn_ended(uint32_t process) {
    u32 function;
    memcpy(&function, psx_ram + ((process + 0x3F0) & 0x1FFFFF), 4);
    port_trace(process, function);
}

// The rest of the program finds the port through these, when it is linked in.
static struct link { link() { mkz_on_init = setup; mkz_on_turn = turn_ended; mkz_on_wait = port_waits; } } linked;
