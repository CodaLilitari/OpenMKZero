// OpenMKZero port: trying routines out, one at a time, beside the originals.
//
// A run of the game reaches only what its player happens to do. Here every native routine is started on
// purpose: in a copy of the game's memory taken during play, with arguments the game's own code passes
// and with some of what it looks at changed, first the original and then the native one. Both must leave
// the same memory, give the same answer, ask the same of the picture and sound libraries and stop at
// the same place.
//
//     --option try=FOLDER        the memory images (*.ram) to use, and arguments.txt for the choices
//     --option trials=N          per routine and image
//     --option seed=N            the first trial's number, to repeat one
//     --option part=I/N          every Nth routine
//     --option hunt=N            in N images, go after what no trial has reached. FOLDER/compares.txt says what each routine
//                                compares: those places get just such numbers, and what led to something new is built upon
//     --option loud=1            say more about each difference
//     --option probe=FILE        ask one of the disc's own routines instead: "w address word", "c address
//                                arguments..." and "r address count", and it prints the answers
//
// Nobody else is running in a trial. A sleep returns at once, after the objects at hand have moved a
// little, and the trial ends at the last sleep it is allowed.
#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include "trials.h"
#include "way.h"
#include "mkz.h"
extern "C" {
#include "hooks.h"
#include "devices.h"
}

void host_catch(void (*fault)(int));                   // trials_host.cpp
void host_alarm(unsigned seconds);
bool host_was_alarm(int number);
void host_die(int number);
extern unsigned long host_fault_at;
extern bool host_empty_allowed;
void *host_shared(unsigned long size);
int host_apart(void (*what)(unsigned), unsigned n);
unsigned host_files(const char *folder, const char *ending, char **names, unsigned room);

bool trying;
static const trial_rule *rules;
trial_rule::trial_rule(const char *routine, bool (*condition)(void)) : name(routine), holds(condition), next(rules) { rules = this; }
static const trial_cast *casts;
trial_cast::trial_cast(const char *here, u16 from, u16 to) : file(here), low(from), high(to), next(casts) { casts = this; }
static const trial_gift *gifts;
trial_gift::trial_gift(const char *routine, u32 n, u32 (*made)(void)) : name(routine), which(n), value(made), next(gifts) { gifts = this; }

namespace trials {                    // the game has names like these too

// ---- chance: the same number gives the same trial ---------------------------------------------------
static u64 dice;
static u32 roll(u32 sides) {
    dice += 0x9E3779B97F4A7C15ull;
    u64 z = (dice ^ (dice >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (u32)((z ^ (z >> 31)) >> 33) % sides;
}

// ---- what a routine is given ------------------------------------------------------------------------
struct look { u32 at; u8 size; };
struct choices {
    u32 module, address;
    struct { u32 which, value; } *arguments; u32 argument_count;
    look *globals; u32 global_count;
    look *fields; u32 field_count;
    u32 *constants; u32 constant_count;
};
static choices *known;
static u32 known_count;

template <class T> static void add(T *&list, u32 &count, T item) {
    if (!(count & (count - 1))) list = (T *)realloc((void *)list, (count ? 2 * count : 1) * sizeof *list);
    list[count++] = item;
}

static void read_choices(const char *path) {
    FILE *f = fopen(path, "r");
    char kind;
    u32 a, b;
    while (f && fscanf(f, " %c %x %x", &kind, &a, &b) == 3) {
        if (kind == 'R') { choices c = {}; c.module = a; c.address = b; add(known, known_count, c); continue; }
        choices &c = known[known_count - 1];
        if (kind == 'A') add(c.arguments, c.argument_count, {a, b});
        if (kind == 'G') add(c.globals, c.global_count, {a, (u8)b});
        if (kind == 'F') add(c.fields, c.field_count, {a, (u8)b});
        if (kind == 'C') add(c.constants, c.constant_count, a);
    }
    if (f) fclose(f);
}

enum { VARIABLE = 99 };                                         // instead of a module: what stands at address
static struct limit { u32 module, address, argument; s32 low, high; } *limits;
static u32 limit_count;
static u16 variable[0x200000 / 4];                             // words that change in play, seen or written: a bit for each level where they do
enum : u16 { POINTS = 0x4000, STAYS = 0x8000 };                 // and some that hold an address or nothing, or that a trial leaves alone
static void read_limits(const char *path) {
    FILE *f = fopen(path, "r");
    limit l;
    char kind;
    u32 at;
    while (f && fscanf(f, " %c", &kind) == 1) {
        if (kind == 'L') {
            if (fscanf(f, "%x %x %u %x %x", &l.module, &l.address, &l.argument, (u32 *)&l.low, (u32 *)&l.high) != 5) break;
            add(limits, limit_count, l);
        } else if (kind == 'V') {
            if (fscanf(f, "%x %x %x", &at, (u32 *)&l.low, (u32 *)&l.high) != 3) break;
            l.module = VARIABLE;
            l.address = at;
            add(limits, limit_count, l);
        } else if (fscanf(f, "%x", &at) == 1) variable[(at & 0x1fffff) >> 2] |= kind == 'P' ? POINTS : STAYS;
        else break;
    }
    if (f) fclose(f);
}

// What a routine compares: a place, and a number or what stands in another place and more (tools/port.py: compares)
struct way { u8 kind, size, steps; u32 from; s32 step[4]; };    // 0 from an address, 1 from an argument
struct compare { bool later, relative; u32 keep, value; way a, b; };       // later: in a routine it calls
struct compares { u32 module, address; compare *list; u32 count, own; };
static compares *compared_with;
static u32 compared_count;

static bool read_way(FILE *f, way &w) {
    char first[12];
    u32 size, steps;
    if (fscanf(f, " %11s", first) != 1 || first[0] == '-') return false;
    if (fscanf(f, "%x %u %u", &w.from, &size, &steps) != 3 || steps > 4) return false;
    w.kind = first[0] - '0';
    w.size = size;
    w.steps = steps;
    for (u32 i = 0; i < steps; i++) if (fscanf(f, "%d", &w.step[i]) != 1) return false;
    return true;
}
static int level_here;
static void read_compares(const char *path) {
    FILE *f = fopen(path, "r");
    char kind;
    u32 at, module;
    while (f && fscanf(f, " %c", &kind) == 1) {
        if (kind == 'S') { if (fscanf(f, "%x %x", &module, &at) == 2) variable[(at & 0x1fffff) >> 2] |= 1u << module; continue; }
        if (kind == 'R') {
            compares c = {};
            if (fscanf(f, "%x %x", &c.module, &c.address) != 2) break;
            add(compared_with, compared_count, c);
            continue;
        }
        compare c = {};
        u32 later;
        if (fscanf(f, "%u %x %x", &later, &c.keep, &c.value) != 3 || !read_way(f, c.a)) break;
        c.later = later;
        c.relative = read_way(f, c.b);
        compares &of = compared_with[compared_count - 1];
        add(of.list, of.count, c);
        of.own += !later;
    }
    if (f) fclose(f);
}

static bool hunting, anyone_will_do, as_it_is;                 // who acts is the process that runs the routine in the image
static s32 left_out(const routine &r) {                         // NOT_TRIED in the source. 2: a process that a hunt can start as whoever runs it
    for (u32 i = 0; i < limit_count; i++)
        if (limits[i].argument == 99 && limits[i].module == r.module && limits[i].address == r.address) return hunting ? limits[i].low : 1;
    return 0;
}
static bool is_running(const proc *p, const routine &r) {           // as the original left it when it went to sleep: its stack has the way back
    enum { TOP = 0x32c };
    u32 size = 4;
    for (u32 i = 0; i < limit_count; i++)
        if (limits[i].argument == 99 && limits[i].module == r.module && limits[i].address == r.address) size = limits[i].high;
    if (p->func == r.address || p->pc - r.address < size) return true;
    u32 top = guest_of(p) + TOP;
    for (u32 at = p->sp & ~3u; at < top && at > guest_of(p); at += 4) if (U32(at) - r.address < size) return true;
    return false;
}

static const choices *choices_of(const routine &r) {
    static const choices none = {};
    for (u32 i = 0; i < known_count; i++)
        if (known[i].module == r.module && known[i].address == r.address) return &known[i];
    return &none;
}

static u32 some_process(void) {
    proc *found[60];
    u32 n = 0;
    for (proc *p = first_process; p && n < 60; p = p->next) found[n++] = p;
    u32 which = roll(10);
    if (which < 3 && hero) return guest_of(hero);
    if (which < 7)
        for (u32 i = 0, from = roll(n + 1); i < n; i++) {
            proc *p = found[(from + i) % n];
            if (p->pid == 2 || p->pid == 3) return guest_of(p);
        }
    return n ? guest_of(found[roll(n)]) : 0;
}

// The one whose turn it is: anybody, or as the routine's file wants it (TRY_AS). 0 if there is none here.
static u32 who_acts(const routine &r) {
    if (hunting) {
        u32 runs_it[60], count = 0;
        for (proc *p = first_process; p && count < 60; p = p->next) if (is_running(p, r)) runs_it[count++] = guest_of(p);
        if ((as_it_is = count && (roll(8) || left_out(r)))) return runs_it[roll(count)];
        if (left_out(r) == 2 && !anyone_will_do) return 0;
    }
    const trial_cast *cast = casts;
    for (size_t n = strlen(r.file); cast; cast = cast->next) {
        size_t length = strlen(cast->file);
        if (length >= n && !strcmp(cast->file + length - n, r.file)) break;
    }
    if (!cast) return some_process();
    proc *found[60];
    u32 n = 0;
    for (proc *p = first_process; p && n < 60; p = p->next) if (p->pid >= cast->low && p->pid <= cast->high) found[n++] = p;
    return n ? guest_of(found[roll(n)]) : 0;
}

static bool in_ram(u32 a, u32 size = 4) { return a >= 0x80010000u && a + size <= 0x80200000u; }

static u32 some_object(void) {
    if (roll(3) == 0) return guest_of(hero_obj);
    for (int i = 0; i < 8; i++) {
        proc *p = at_address<proc>(some_process());
        if (p && in_ram(p->me.at)) return p->me.at;
    }
    return guest_of(hero_obj);
}

static u32 some_number(const choices &c) {
    static const u32 usual[] = {0, 1, 2, 3, 4, 5, 8, 10, 16, 32, 64, 100, 128, 256, 0x7fff, 0x8000, 0xffffffff, 0x4000, 0xffff};
    u32 which = roll(10);
    if (which < 5 && c.constant_count) return c.constants[roll(c.constant_count)] + (which == 0 ? roll(3) - 1 : 0);
    if (which < 8) return usual[roll(sizeof usual / sizeof *usual)];
    return which == 8 ? roll(64) : 0u - roll(0x10000);
}

enum { SPARE = 0x801fc000, STACK = 0x801fbf00 };              // memory the game never uses, for both
static u32 some_argument(const choices &c, u8 kind, unsigned n) {
    if (kind == ARG_PROC) return some_process();
    if (kind == ARG_OBJ) return some_object();
    if (kind == ARG_LIST) return guest_of(&scene);
    u32 fits = 0;
    for (u32 i = 0; i < c.argument_count; i++) fits += c.arguments[i].which == n;
    if (fits && roll(8)) {
        u32 pick = roll(fits);
        for (u32 i = 0; i < c.argument_count; i++)
            if (c.arguments[i].which == n && !pick--) return c.arguments[i].value;
    }
    if (kind == ARG_DATA) return SPARE + 0x100 * n;
    return some_number(c);
}

// ---- one trial --------------------------------------------------------------------------------------
enum { PAGE = 4096, PAGES = 0x200000 / PAGE, ARGUMENTS = 10, CHANGES = 24, NOTES = 400 };
static u8 base[0x200000], after[0x200000], changed[PAGES];
static u32 spare[0x400 / 4];

static struct trial {
    const routine *r;
    psx_func original;
    u64 seed, lying;            // what makes up the memory that arguments point to
    u32 process, arguments[ARGUMENTS], argument_count, sleeps_allowed;
    struct { u32 at, value; u8 size, after; } changes[CHANGES];      // after so many sleeps
    u32 change_count;
} now;

static struct run {
    ending how;
    u32 detail, answer, sleeps, note_count, call_count;
    struct { u32 entry, a, b; } calls[NOTES];
    u64 notes[NOTES];
    char text[200];
} runs[2], *running;

static jmp_buf out;
static u32 unit[2][32];

static void called(u32 entry, u32 x, u32 y) {
    if (running->call_count < NOTES) running->calls[running->call_count++] = {entry, x, y};
}

static void note(u64 what) {
    if (running->note_count < NOTES) running->notes[running->note_count++] = what;
}

static void put(u32 at, u32 value, u8 size) { memcpy(host_of(at), &value, size); }

static void change_after(u32 sleeps) {
    for (u32 i = 0; i < now.change_count; i++) if (now.changes[i].after == sleeps) put(now.changes[i].at, now.changes[i].value, now.changes[i].size);
}

static void move(obj *o) {
    o->x += (o->flags & MIRRORED ? -o->speed : o->speed) >> 6;
    o->y += o->fall >> 6;
    o->fall += o->gravity * 2;
}

static void fault(int number) {
    if (!trying) { host_die(number); return; }
    trial_over(host_was_alarm(number) ? HUNG : CRASHED, (u32)number);
}

// ---- the libraries: noted, not carried out ------------------------------------------------------------
static u64 content(u32 at, u32 bytes) {
    u64 h = bytes;
    if (!in_ram(at & 0x9fffffffu, bytes)) return at;
    for (u32 i = 0; i < bytes; i++) h = (h ^ host_of(at)[i]) * 0x100000001B3ull;
    return h;
}

// How loud all is: only what the first word asks for counts, the rest of it is whatever lay on the stack.
static u64 common_content(u32 at) {
    static const struct { u8 bit, place, size; } fields[] = {{0, 4, 2}, {1, 6, 2}, {2, 8, 2}, {3, 10, 2}, {6, 16, 2}, {7, 18, 2}, {8, 20, 4}, {9, 24, 4}};
    u64 h = content(at, 4);
    for (const auto &f : fields) if (*(u32 *)host_of(at) >> f.bit & 1) h = (h ^ content(at + f.place, f.size)) * 0x9E3779B97F4A7C15ull;
    return h;
}

static int service(psx_cpu *c, uint32_t entry) {
    // Each letter is an argument: a value, or a pointer to so many bytes (r 8, s 64, d 92, e 20).
    static const struct { u32 entry; const char *arguments; u32 answer; } plain[] = {
        {0x800921cc, "v", 0}, {0x800930d4, "e", 0}, {0x80093a9c, "e", 0}, {0x80093cb0, "vv", 0x800},
        {0x80093d10, "v", 0}, {0x80093d68, "v", 1}, {0x8009c65c, "v", 0}, {0x8009c6f8, "v", 0},
        {0x8009c88c, "rvvv", 0}, {0x8009c9bc, "rv", 0}, {0x8009ca20, "rv", 0}, {0x8009ccf8, "v", 0},
        {0x8009cd6c, "d", 0}, {0x8009cfc4, "e", 0}, {0x8009fe30, "v", 0x1234}, {0x800a8258, "s", 0},
        {0x800a8280, "vv", 0}, {0x800a84ac, "vv", 0}, {0x800a86a8, "s", 0},
    };
    if (!trying) return 0;
    if (entry == 0x8009cc00) return 0;                          // ClearOTagR only writes to memory
    if (entry == 0x800945e4 && ((s32)c->r[4] < 0 || c->r[4] == 1)) { c->r[2] = 0x4321; return 1; }
    if (entry == 0x800a90dc) { memset(host_of(c->r[4]), 0, 24); return 1; }
    if (entry == 0x800a9924) { note(common_content(c->r[4])); return 1; }
    for (const auto &p : plain) {
        if (p.entry != entry) continue;
        u64 h = entry;
        for (unsigned i = 0; p.arguments[i]; i++) {
            u32 v = argument(c, i);
            char k = p.arguments[i];
            u64 w = k == 'v' ? v : content(v, k == 'r' ? 8 : k == 's' ? 64 : k == 'd' ? 92 : 20);
            h = (h ^ w) * 0x9E3779B97F4A7C15ull;
            h ^= h >> 32;
        }
        note(h);
        c->r[2] = p.answer;
        return 1;
    }
    trial_over(WAITED, entry);
}

static void waits(uint32_t entry) { if (trying) trial_over(WAITED, entry); }

// ---- running both ------------------------------------------------------------------------------------
static void begin(void) {
    memcpy(psx_ram + (SPARE & 0x1fffff), spare, sizeof spare);
    change_after(0);
    memset(scratchpad, 0, 0x400);                               // some routines read there before they write
    static psx_cpu fresh;
    fresh.r[28] = 0x800d75ac;
    fresh.r[29] = STACK - 0x40;
    fresh.r[30] = STACK;                                        // some routines read it before they write. In play it is never 0 there
    fresh.r[31] = 0x80000080;
    fresh.cop0[COP0_SR] = 0x40000401;
    *cpu = fresh;
    for (u32 i = 0; i < 32; i++) cpu->gte_ctrl[i] = i < 5 || (i >= 8 && i < 13) || (i >= 16 && i < 21) ? spare[64 + i] : spare[128 + i] >> 8;
    self = at_address<proc>(now.process);
    for (u32 i = 0; i < now.argument_count; i++) {
        if (i < 4) cpu->r[4 + i] = now.arguments[i];
        else put(cpu->r[29] + 4 * i, now.arguments[i], 4);
    }
    psx_next_event = ~(u64)0;
    mkz_spins = 100000000u - 2000000u;
}

static bool can_happen(void) {
    dice = now.seed * 0x9E3779B1u + 7;                          // for any() in a condition, the same both times
    for (const trial_rule *rule = rules; rule; rule = rule->next)
        if (!strcmp(rule->name, now.r->name) && !rule->holds()) return false;
    return true;
}

static bool one(bool native) {
    running = &runs[native];
    running->sleeps = running->note_count = running->call_count = 0;
    running->text[0] = 0;
    begin();
    if (!setjmp(out)) {
        host_alarm(4);
        trying = true;
        if (!can_happen()) trial_over(STOPPED, 0);
        port_side(native);
        host_empty_allowed = native;
        if (native) now.r->call(cpu);
        else now.original(cpu);
        trying = false;
        running->how = RETURNED;
        running->detail = 0;
    }
    host_alarm(0);
    host_empty_allowed = false;
    running->answer = cpu->r[2];
    memcpy(unit[native], cpu->gte_ctrl, sizeof cpu->gte_ctrl);
    return running->how < STOPPED;
}

static void put_base_back(void) {
    for (unsigned p = 0; p < PAGES; p++)
        if (memcmp(psx_ram + p * PAGE, base + p * PAGE, PAGE)) memcpy(psx_ram + p * PAGE, base + p * PAGE, PAGE);
}

static const char *const endings[] = {"returned", "still slept", "left", "went on", "waited", "stopped", "crashed", "hung"};

static bool agrees(bool loud) {
    const run &a = runs[0], &b = runs[1];
    bool good = true;
    unsigned shown = 0;
    auto say = [&](const char *format, auto... values) {
        if (good) {
            printf("%s (%08x) trial %llu in process %08x with", now.r->name, now.r->address, (unsigned long long)now.seed, now.process);
            for (u32 i = 0; i < now.argument_count; i++) printf(" %08x", now.arguments[i]);
            printf("\n");
            for (u32 i = 0; loud && i < now.change_count; i++)
                printf("    changed after %u sleeps: %08x to %x (%u bytes)\n", now.changes[i].after, now.changes[i].at, now.changes[i].value, now.changes[i].size);
        }
        good = false;
        if (shown++ < (loud ? 40u : 6u)) { printf("    "); printf(format, values...); printf("\n"); }
    };
    if (a.how != b.how || a.detail != b.detail) {
        say("the original %s (%08x) after %u sleeps, the native one %s (%08x) after %u", endings[a.how], a.detail, a.sleeps,
            endings[b.how], b.detail, b.sleeps);
        if (b.text[0]) say("it says: %s", b.text);
    }
    u32 mask = now.r->result == RESULT_BYTE ? 0xff : now.r->result == RESULT_HALF ? 0xffff : 0xffffffff;
    if ((a.answer & 0x7fffffff) < 0x800000u && b.answer - 0x80000000u < 0x800000u) mask &= 0x1fffff;      // a mirror of RAM
    if (a.how == RETURNED && b.how == RETURNED && now.r->result != RESULT_NONE && ((a.answer ^ b.answer) & mask))
        say("answer: the original %08x, native %08x", a.answer & mask, b.answer & mask);
    for (u32 i = 0; i < (a.note_count > b.note_count ? a.note_count : b.note_count); i++)
        if (i >= a.note_count || i >= b.note_count || a.notes[i] != b.notes[i]) {
            say("sleep or library call %u of %u and %u differs: %llx %llx", i, a.note_count, b.note_count,
                (unsigned long long)(i < a.note_count ? a.notes[i] : 0), (unsigned long long)(i < b.note_count ? b.notes[i] : 0));
            break;
        }
    // What else they called, for a look at where they part
    for (u32 i = 0; loud && !good && i < a.call_count + b.call_count; i++) {
        bool x = i < a.call_count, y = i < b.call_count;
        if (x && y && a.calls[i].entry == b.calls[i].entry && a.calls[i].a == b.calls[i].a) continue;
        for (u32 k = i < 3 ? 0 : i - 3; k < i + 4; k++) {
            if (k < a.call_count) say("call %u: the original %08x(%x, %x)", k, a.calls[k].entry, a.calls[k].a, a.calls[k].b);
            if (k < b.call_count) say("call %u: native       %08x(%x, %x)", k, b.calls[k].entry, b.calls[k].a, b.calls[k].b);
        }
        break;
    }
    if (b.how >= STOPPED) return good;
    for (u32 i = 0; i < 31 && now.r->address >= 0x80090e70 && now.r->module == MAIN; i++)
        if (unit[0][i] != unit[1][i]) say("the geometry unit's register %u: the original %08x, native %08x", i, unit[0][i], unit[1][i]);
    for (unsigned p = 0; p < PAGES; p++) {
        const u8 *want = changed[p] ? after + p * PAGE : base + p * PAGE, *got = psx_ram + p * PAGE;
        if (!memcmp(want, got, PAGE)) continue;
        for (unsigned o = 0; o < PAGE; o += 4) {
            u32 at = 0x80000000u + p * PAGE + o, x, y, w;
            if ((at >= STACK - (hunting ? 0x10000 : 0x2000) && at < STACK) || port_leftover(at)) continue;
            memcpy(&x, want + o, 4); memcpy(&y, got + o, 4); memcpy(&w, base + p * PAGE + o, 4);
            // One place has several addresses. The original makes others than ours out of a file that is not there.
            if (x == y || ((x & 0x1fffffff) < 0x800000u && y - 0x80000000u < 0x800000u && !((x ^ y) & 0x1fffff))) continue;
            char where[60] = "";
            if (at - 0x800f9428u < 60 * 0x420) {
                u32 n = (at - 0x800f9428u) / 0x420;
                snprintf(where, sizeof where, " = process %u + %x%s", n, (at - 0x800f9428u) % 0x420, 0x800f9428u + n * 0x420 == now.process ? " (self)" : "");
            }
            for (proc *q = first_process; q && !where[0]; q = q->next)
                if (at - q->me.at < sizeof(obj)) snprintf(where, sizeof where, " = object of pid %x + %x", q->pid, at - q->me.at);
            say("%08x: was %08x, the original leaves %08x, native %08x%s", at, w, x, y, where);
        }
    }
    return good;
}

static void keep_within_limits(const routine &r) {
    for (u32 i = 0; i < limit_count; i++) {
        const limit &l = limits[i];
        if (l.module != r.module || l.address != r.address || l.argument >= now.argument_count) continue;
        u32 &a = now.arguments[l.argument];
        if ((s32)a < l.low || (s32)a > l.high) a = l.low + (s32)roll(l.high - l.low + 1);
    }
}
static void lay_out(u64 seed) {                                 // what a pointer to data leads to: numbers of every size, in halves or words
    u64 kept = dice;
    dice = seed;
    for (u32 i = 0, style = 0, range = 1; i < sizeof spare / 4; i++) {
        if (i % 64 == 0) { style = roll(5); range = 1u << (1 + roll(24)); }
        auto half = [&](u32 r) { return (roll(2 * r) - r) & 0xffff; };
        spare[i] = style == 0 ? half(0x8000) << 16 | half(0x8000) : style <= 2 ? half(0x1000) << 16 | half(0x1000)
                 : style == 3 ? roll(2 * range) - range : roll(4) ? 0 : roll(16);
    }
    dice = kept;
}
static u8 change_when;                                          // later ones: does it look again after a pause?
static void change(u32 at, u32 value, u8 size) {
    u32 old = 0;
    if (now.change_count == CHANGES || !in_ram(at, size) || at % size) return;
    memcpy(&old, host_of(at), size);
    bool nobody_comes = hunting && at == 0x800d823c && !value;                              // no process is free any more
    if (size == 4 && in_ram(old) && !nobody_comes) return;      // a pointer stays what it is
    u16 what = variable[(at & 0x1fffff) >> 2];
    if (hunting) {
        if (as_it_is && at - now.process - offsetof(proc, a0) < 11 * 4) return;              // what it was started with
        enum { PROCESSES = 0x800f9428, MOST = 60, OBJECTS = 0x800e7e98, MOST_OBJECTS = 240 };
        if (at - OBJECTS < MOST_OBJECTS * sizeof(obj) && (at - OBJECTS) % sizeof(obj) == offsetof(obj, chr)) return;      // nobody becomes another one
        u32 field = at - PROCESSES < MOST * sizeof(proc) ? (at - PROCESSES) % sizeof(proc) : 0;
        if (field == offsetof(proc, me) || field == offsetof(proc, script) || field == offsetof(proc, pid)) return;       // its own affair
        for (u32 i = 0; i < limit_count; i++)
            if (limits[i].module == VARIABLE && limits[i].address == at && ((s32)value < limits[i].low || (s32)value > limits[i].high)) return;
        if (field == offsetof(proc, on_rope) && !value != !at_address<proc>(at - field)->held) return;                    // it holds what is there
        if (what & STAYS || !(at >= 0x80130ff8u ? what >> level_here & 1 : what & 0x1ff)) return;
        if (what & POINTS && size == 4 && (!in_ram(value) || value & 3) && !nobody_comes) return;
    }
    for (u32 i = 0; i < now.change_count; i++)
        if (now.changes[i].at == at && now.changes[i].after == change_when) { now.changes[i].value = value; now.changes[i].size = size; return; }
    now.changes[now.change_count++] = {at, value, size, change_when};
}

static void choose(const routine &r, const choices &c, u64 seed) {
    dice = seed * 0x2545F4914F6CDD1Dull + r.address;
    now.r = &r;
    now.seed = seed;
    now.process = who_acts(r);
    now.argument_count = r.argument_count < ARGUMENTS ? r.argument_count : ARGUMENTS;
    for (u32 i = 0; i < now.argument_count; i++) now.arguments[i] = some_argument(c, r.arguments[i], i);
    keep_within_limits(r);
    for (const trial_gift *gift = gifts; gift; gift = gift->next)
        if (!strcmp(gift->name, r.name)) now.arguments[gift->which] = gift->value();
    now.sleeps_allowed = roll(4) == 0 ? 0 : 1 + roll(40);
    lay_out(now.lying = seed * 0x9E3779B97F4A7C15ull ^ r.address);
    now.change_count = 0;
    for (u32 n = c.global_count ? roll(5) : 0; n; n--) {
        const look &g = c.globals[roll(c.global_count)];
        change(g.at, g.at == 0x800d76a8 ? roll(12) : some_number(c), g.size);      // there are 12 kinds of level
    }
    // An address that is null now stays null.
    static const u16 addresses[] = {0x33c, 0x340, 0x344, 0x348, 0x350, 0x38c, 0x398, 0x3e0, 0x3e4, 0x3f0,
                                    0x000, 0x004, 0x074, 0x07c, 0x098, 0x0f4};
    for (u32 n = c.field_count ? roll(6) : 0; n; n--) {
        const look &f = c.fields[roll(c.field_count)];
        bool address = false;
        for (u16 a : addresses) address |= f.at == a;
        if (address) continue;
        u32 owner = 0;
        if (f.at >= 0x338 && f.at < 0x420) {
            owner = roll(3) ? now.process : guest_of(hero);
            for (u32 i = 0; i < now.argument_count; i++) if (r.arguments[i] == ARG_PROC && roll(2)) owner = now.arguments[i];
        } else if (f.at < 0x118) {
            proc *p = at_address<proc>(now.process);
            owner = p && in_ram(p->me.at) && roll(3) ? p->me.at : guest_of(hero_obj);
            for (u32 i = 0; i < now.argument_count; i++) if (r.arguments[i] == ARG_OBJ && roll(2)) owner = now.arguments[i];
        }
        // There are 35 characters, 32 bands of depth and so many walkways and floors.
        u32 value = f.at == 0x78 ? roll(35) : f.at == 0x5c || f.at == 0xec ? roll(32) : f.at == 0xdc ? roll(S32(0x800d810c) + 1)
                  : f.at == 0x3d2 ? roll(S32(0x800d7f78)) : some_number(c);
        if (owner) change(owner + f.at, value, f.size);
    }
    // How far the two are apart decides most of what a fighter does.
    if (hero && roll(3) == 0) {
        proc *p = at_address<proc>(now.process);
        if (p && p != hero && in_ram(p->me.at)) change(p->me.at + 0x2c, hero_obj->x + ((s32)roll(0x200) - 0x100) * 256, 4);
    }
}

// ---- the hunt: the numbers that decide something, where they decide it ---------------------------------
static u32 word_now(u32 at) {                                   // as the trial will find it
    if (at == guest_of(&self)) return now.process;
    for (u32 i = 0; i < now.change_count; i++) if (now.changes[i].at == at && now.changes[i].size == 4 && !now.changes[i].after) return now.changes[i].value;
    return in_ram(at) && !(at & 3) ? U32(at) : 0;
}
static u32 end_of(const way &w) {                               // 0: it leads nowhere here
    u32 at = w.kind ? (w.from < now.argument_count ? now.arguments[w.from] : 0) : w.from;
    for (u32 i = 0; i < w.steps; i++) {
        if (i || !w.kind) at = word_now(at);
        if (!in_ram(at)) return 0;
        at += w.step[i];
    }
    return at;
}
static bool stands_at(const way &w, s32 *value) {
    if (w.kind && !w.steps) { *value = w.from < now.argument_count ? (s32)now.arguments[w.from] : 0; return true; }
    u32 at = end_of(w), v = 0;
    if (!in_ram(at, w.size) || at % w.size) return false;
    memcpy(&v, host_of(at), w.size);
    for (u32 i = 0; i < now.change_count; i++) if (now.changes[i].at == at && now.changes[i].after <= change_when) v = now.changes[i].value;
    *value = w.size == 2 ? (s16)v : (s32)v;
    return true;
}
static void bring_about(const compare &c) {
    s32 value = (s32)c.value, other, old = 0;
    if (c.relative) {
        if (!stands_at(c.b, &other)) return;
        value += other;
    }
    if (c.keep && stands_at(c.a, &old)) value |= old & (s32)c.keep;
    if (c.a.kind && !c.a.steps) {
        for (const trial_gift *gift = gifts; gift; gift = gift->next) if (gift->which == c.a.from && !strcmp(gift->name, now.r->name)) return;
        if (c.a.from < now.argument_count && now.r->arguments[c.a.from] == ARG_NUMBER) now.arguments[c.a.from] = (u32)value;
        return;
    }
    change(end_of(c.a), (u32)value, c.a.size);
}
static void bring_together(void) {                              // two who are there: how far apart they are decides most
    enum { GIANT = 0x800d8088 };
    u32 all[] = {guest_of(hero_obj), some_object(), U32(GIANT)};
    u32 one = all[roll(3)], other = all[roll(3)];
    if (one == other || !in_ram(one) || !in_ram(other)) return;
    s32 x, span = 16 << roll(6);
    way place = {0, 4, 0, other + 0x2c, {}};
    if (stands_at(place, &x)) change(one + 0x2c, x + ((s32)roll(2 * span) - span) * 256, 4);
    place.from = other + 0x30;
    if (roll(2) && stands_at(place, &x)) change(one + 0x30, x + (roll(2) ? 0 : ((s32)roll(2 * span) - span) * 256), 4);
}
static void bring_about_some(const compares *of, u32 how_many) {
    auto some_time = [] { change_when = roll(3) || !now.sleeps_allowed ? 0 : 1 + roll(now.sleeps_allowed); };
    some_time();
    if (!roll(5)) bring_together();
    if (!roll(30)) change(0x800d823c, 0, 4);                    // all processes are taken
    while (of && of->count && how_many--) {
        some_time();
        const compare &c = of->list[roll(of->count)];
        bring_about(c.later && of->own && roll(3) ? of->list[roll(of->count)] : c);
    }
    change_when = 0;
}
static const compares *compares_of(const routine &r) {
    for (u32 i = 0; i < compared_count; i++)
        if (compared_with[i].module == r.module && compared_with[i].address == r.address) return &compared_with[i];
    return nullptr;
}
// ---- all of them -------------------------------------------------------------------------------------
static struct tally { u32 trials, compared, differences, ends[8], nulls; } *tallies;
static u8 *verified;

static bool belongs_to_kernel(u32 a) {
    return a == 0x800387a8 || a == 0x800389b8 || a == 0x800386f8 || a == 0x800382b0 || a == 0x80038190 || a == 0x800383ec;
}

static int level_in(void) {
    static const char *const names[MODULES] = {"", "bridge", "earth", "fire", "fortress", "prison", "temple", "water", "wind"};
    const psx_overlay *o = psx_overlay_loaded(0x80130ff8);
    for (int i = 1; o && i < MODULES; i++) if (!strcmp(o->name, names[i])) return i;
    return -1;
}

}

u32 any(u32 count) { return count ? trials::roll(count) : 0; }
bool has_code_of(const char *a) {
    const psx_overlay *o = psx_overlay_loaded(0x80130ff8);
    return o && !strcmp(o->name, a);
}

[[noreturn]] void trial_over(ending how, u32 detail) {
    trials::running->how = how;
    trials::running->detail = detail;
    trying = false;
    longjmp(trials::out, 1);
}

void trial_call(u32 entry, u32 a, u32 b) { trials::called(entry, a, b); }

void trial_sleep(s16 frames) {
    trials::note(0x51EE9000000ull | (u16)frames);
    self->sleep = frames;
    if (++trials::running->sleeps > trials::now.sleeps_allowed) trial_over(SLEPT, trials::running->sleeps);
    u64 kept = trials::dice;
    trials::dice = trials::now.seed * 977 + trials::running->sleeps;
    if (trials::in_ram(self->me.at)) trials::move(self->me);
    if (hero_obj && self->me != hero_obj) trials::move(hero_obj);
    trials::change_after(trials::running->sleeps);
    if (trials::roll(4) == 0 && hero && trials::in_ram(hero->buttons.at)) *hero->buttons ^= 1u << trials::roll(16);
    trials::dice = kept;
}

// The stop of a whole run ends a trial instead. In the checker every other file calls this for psx_stop (tools/port.py).
extern "C" PSX_NORETURN void mkz_stop(psx_stop_kind kind, uint32_t pc, const char *fmt, ...) {
    char text[600];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    if (trying) {
        snprintf(trials::running->text, sizeof trials::running->text, "%s", text);
        trial_over(STOPPED, pc);
    }
    psx_stop(kind, pc, "%s", text);
}

namespace trials {
static u8 touched[sizeof mkz_blocks];                           // what the original went through
static u32 wrong;
static const char *loud;
static bool load_image(const char *folder, const char *name) {
    char path[1000];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "rb");
    if (!f || fread(psx_ram, 1, sizeof base, f) != sizeof base) { printf("cannot read %s\n", path); exit(2); }
    fclose(f);
    memcpy(base, psx_ram, sizeof base);
    return true;
}
// The trial that was chosen: the original, then the native one. False if it says nothing about them.
static bool carry_out(tally &t, const char *image) {
    const routine &r = *now.r;
    memset(mkz_blocks, 0, sizeof mkz_blocks);
    t.trials++;
    mkz_low = mkz_nowhere = 0;
    bool good = one(false) && !mkz_nowhere;
    bool null_read = mkz_low != 0;
    t.ends[runs[0].how]++;
    for (unsigned p = 0; p < PAGES; p++)
        if ((changed[p] = memcmp(psx_ram + p * PAGE, base + p * PAGE, PAGE) != 0)) {
            memcpy(after + p * PAGE, psx_ram + p * PAGE, PAGE);
            memcpy(psx_ram + p * PAGE, base + p * PAGE, PAGE);
        }
    if (!good || (changed[0] && !hunting)) {                    // it wrote where only the kernel may
        if (loud) printf("%s: the original %s (%08x) %s\n", r.name, endings[runs[0].how], runs[0].detail, runs[0].text);
        return false;
    }
    memcpy(touched, mkz_blocks, sizeof touched);
    one(true);
    // The original read on through a null pointer. That is no crash on the console, and mostly it says no more here
    // than that the situation cannot happen. A hunt tells where it was all the same.
    if (null_read && runs[1].how >= STOPPED) {
        static unsigned long places[8];
        u32 told = 0;
        while (told < 8 && places[told] && places[told] != host_fault_at) told++;
        if (hunting && runs[1].how == CRASHED && told < 8 && !places[told]) {
            places[told] = host_fault_at;
            printf("%s (%08x) reads on from nothing, and the native one crashes at %lx. The original %s\n", r.name, r.address, host_fault_at, endings[runs[0].how]);
            for (u32 i = 0; i < now.change_count; i++)
                printf("    after %u sleeps: %08x is %x (%u bytes)\n", now.changes[i].after, now.changes[i].at, now.changes[i].value, now.changes[i].size);
        }
        t.nulls++;
        put_base_back();
        return false;
    }
    if (anyone_will_do && runs[1].how >= STOPPED) { put_base_back(); return false; }         // it was started with numbers that say nothing
    t.compared++;
    if (agrees(loud != nullptr)) for (unsigned i = 0; i < sizeof touched; i++) verified[i] |= touched[i];
    else { t.differences++; wrong++; printf("    image %s\n", image); }
    put_base_back();
    return true;
}
static bool can_be_tried(unsigned n) {
    const routine &r = routines[n];
    return port_uses(n) && !belongs_to_kernel(r.address) && left_out(r) != 1;
}
static bool find_original(const routine &r) {                   // a level's are there when an image of it is
    now.original = port_original(r);
    if (!now.original) printf("%s (%08x): no original\n", r.name, r.address);
    return now.original != nullptr;
}

// In every image each routine gets as many trials
static void try_evenly(const char *folder, char **images, u32 image_count, u32 per_image, u64 first, bool only_one, u32 mine, u32 parts) {
    for (u32 image = 0; image < image_count; image++) {
        load_image(folder, images[image]);
        int level = level_in();
        for (unsigned n = 0; n < routine_count; n++) {
            const routine &r = routines[n];
            if (n % parts != mine || (r.module != MAIN && r.module != level) || !can_be_tried(n) || !find_original(r)) continue;
            const choices &c = *choices_of(r);
            for (u32 k = 0; k < per_image && tallies[n].differences < 3; k++) {
                choose(r, c, only_one ? first : (first + k) * image_count + image);
                if (!now.process) break;
                carry_out(tallies[n], images[image]);
            }
        }
    }
}

// Each routine in some images. A trial in which the original goes where it has not been is kept, and changed further.
// What cannot happen in play can do harm here, so every routine has a process of its own.
static struct { const char *folder; char **images; u32 image_count, some, per_image; u64 first; int levels[1000]; } plan;
static void hunt(unsigned n) {
    enum { KEPT = 48 };
    static trial kept[KEPT];
    static u8 seen[sizeof mkz_blocks];
    const routine &r = routines[n];
    const choices &c = *choices_of(r);
    const compares *of = compares_of(r);
    tally &t = tallies[n];
    u64 chance = plan.first * 0x9E3779B97F4A7C15ull + r.address * 31ull + r.module;
    auto pick = [&](u32 sides) { dice = chance; u32 v = roll(sides); chance = dice; return v; };
    u32 fits = 0;
    for (u32 i = 0; i < plan.image_count; i++) fits += r.module == MAIN || r.module == plan.levels[i];
    bool used[1000] = {};
    enum { LOOKED_AT = 150 };                                   // images, for each routine
    for (u32 good = 0, all = fits, looked = 0; good < plan.some && t.differences < 3 && (looked < LOOKED_AT || !good); fits--, looked++) {
        if (!fits) {                                            // no image has a process that runs it
            if (anyone_will_do || good || !all) break;
            anyone_will_do = true;
            fits = all;
            memset(used, 0, sizeof used);
        }
        u32 which = pick(fits), image = 0;
        for (;; image++) if (!used[image] && (r.module == MAIN || r.module == plan.levels[image]) && !which--) break;
        used[image] = true;
        load_image(plan.folder, plan.images[image]);
        level_here = plan.levels[image] < 0 ? 0 : plan.levels[image];
        if (!find_original(r)) break;
        psx_func original = now.original;
        u32 count = 0, before = t.compared, k = 0;
        bool news_here = !good;
        for (; k < plan.per_image && t.differences < 3; k++) {
            if (k == 24 && (t.compared == before || !news_here)) break;                     // it is not for this moment of the game, or like others
            u64 seed = (u64)pick(0x7fffffff) << 20 | k;
            if (!count || !pick(3)) {
                choose(r, c, seed);
                if (!now.process) { if (k > 20) break; continue; }
                dice = seed;
                now.change_count = 0;                           // nothing at random
                bring_about_some(of, 1 + roll(4));
            } else {
                now = kept[pick(count)];
                as_it_is = is_running(at_address<proc>(now.process), r);
                dice = seed;
                u32 what = roll(8);
                if (what == 0 && now.change_count) { u32 gone = roll(now.change_count--); now.changes[gone] = now.changes[now.change_count]; }
                else if (what == 1) now.sleeps_allowed = roll(roll(3) ? 60 : 400);
                else if (what == 2) now.seed = seed;
                else if (what == 3) now.lying = seed;
                bring_about_some(of, 1 + roll(3));
            }
            lay_out(now.lying);
            keep_within_limits(r);
            now.r = &r;
            now.original = original;
            trial tried = now;
            if (!carry_out(t, plan.images[image])) continue;
            bool news = false;
            for (unsigned i = 0; i < sizeof touched; i++) if (touched[i] && !seen[i]) { seen[i] = 1; news = true; }
            news_here |= news;
            if (news) { kept[count < KEPT ? count : pick(KEPT)] = tried; if (count < KEPT) count++; }
        }
        good += t.compared != before && k > 24;
    }
}
static void find_variables(void) {
    static u8 first_of[MODULES][sizeof base];
    bool has[MODULES] = {};
    for (u32 i = 0; i < plan.image_count; i++) {
        load_image(plan.folder, plan.images[i]);
        int here = plan.levels[i] = level_in();
        if (here < 0) here = 0;
        const u32 *word = (u32 *)base, *first = (u32 *)first_of[here];
        for (u32 w = 0; has[here] && w < sizeof base / 4; w++) variable[w] |= (word[w] != first[w]) << here;
        for (u32 w = 0; w < sizeof base / 4; w++) if (in_ram(word[w]) && !(word[w] & 3)) variable[w] |= POINTS;
        if (!has[here]) { has[here] = true; memcpy(first_of[here], base, sizeof base); }
    }
}

static void run_all(const char *folder) {
    const char *option = psx_game_option("trials"), *seed = psx_game_option("seed"), *part = psx_game_option("part"),
               *result = psx_game_option("try-report"), *some = psx_game_option("hunt");
    u32 per_image = option ? (u32)atoi(option) : 20, mine = 0, parts = 1;
    u64 first = seed ? strtoull(seed, nullptr, 0) : 0;
    loud = psx_game_option("loud");
    if (part) sscanf(part, "%u/%u", &mine, &parts);
    setvbuf(stdout, nullptr, _IOLBF, 0);
    host_catch(fault);
    mkz_on_wait = waits;
    mkz_on_service = service;
    if ((hunting = some)) {
        tallies = (tally *)host_shared(routine_count * sizeof *tallies);
        verified = (u8 *)host_shared(sizeof mkz_blocks);
    }
    if (!tallies || !verified) {
        tallies = (tally *)calloc(routine_count, sizeof *tallies);
        verified = (u8 *)calloc(1, sizeof mkz_blocks);
    }

    char path[1000];
    snprintf(path, sizeof path, "%s/arguments.txt", folder);
    read_choices(path);
    snprintf(path, sizeof path, "%s/limits.txt", folder);
    read_limits(path);
    char *images[1000];
    u32 image_count = host_files(folder, ".ram", images, 1000);
    if (hunting) {
        snprintf(path, sizeof path, "%s/compares.txt", folder);
        read_compares(path);
        plan = {folder, images, image_count, (u32)atoi(some), per_image, first, {}};
        find_variables();
        for (unsigned n = 0; n < routine_count; n++) {
            if (n % parts != mine || !can_be_tried(n)) continue;
            if (int signal = host_apart(hunt, n)) printf("%s (%08x) ended the trials with signal %d\n", routines[n].name, routines[n].address, signal);
            wrong += tallies[n].differences;
        }
    } else try_evenly(folder, images, image_count, per_image, first, seed && per_image == 1, mine, parts);
    if (result) {
        FILE *f = fopen(result, "w");
        for (unsigned n = 0; f && n < routine_count; n++)
            if (tallies[n].trials) {
                const tally &t = tallies[n];
                fprintf(f, "%u\t%08x\t%s\t%u\t%u\t%u", routines[n].module, routines[n].address, routines[n].name, t.trials, t.compared, t.differences);
                for (u32 e : t.ends) fprintf(f, "\t%u", e);
                fprintf(f, "\t%u", t.nulls);
                fprintf(f, "\n");
            }
        if (f) fclose(f);
        snprintf(path, sizeof path, "%s.blocks", result);
        if ((f = fopen(path, "wb"))) { fwrite(verified, 1, sizeof mkz_blocks, f); fclose(f); }
    }
    exit(wrong ? 1 : 0);
}
}

void run_trials(const char *folder) { trials::run_all(folder); }

// How the libraries' routines were measured: the disc's own copy as a black box.
void run_probe(const char *path) {
    FILE *f = fopen(path, "r");
    char line[400];
    while (f && fgets(line, sizeof line, f)) {
        u32 v[9] = {}, n = 0;
        for (char *at = line + 1, *end; n < 9; at = end, n++) {
            v[n] = (u32)strtoul(at, &end, 16);
            if (end == at) break;
        }
        if (line[0] == 'w') for (u32 i = 1; i < n; i++) U32(v[0] + 4 * (i - 1)) = v[i];
        if (line[0] == 'r') for (u32 i = 0; i < v[1]; i++) printf("%08x%c", U32(v[0] + 4 * i), i + 1 < v[1] ? ' ' : '\n');
        if (line[0] == 'c') {
            cpu->r[28] = 0x800d75ac;
            cpu->r[29] = 0x801fbec0;
            cpu->r[31] = 0x80000080;
            for (u32 i = 1; i < n; i++) { if (i <= 4) cpu->r[3 + i] = v[i]; else U32(cpu->r[29] + 4 * (i - 1)) = v[i]; }
            psx_find_function(v[0])(cpu);
            printf("%08x\n", cpu->r[2]);
        }
    }
    exit(0);
}
