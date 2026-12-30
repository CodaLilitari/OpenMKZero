// The process kernel: starting processes, giving each its turn, sleeping, and going on somewhere else.
//
// The original keeps a stack and a set of saved registers in each process. Here each has a stack of the
// host's instead, so a routine that sleeps is an ordinary C function that returns later.
#include "mkz.h"
#include "enhanced.h"
#include "trials.h"
#include "way.h"

enum { PLACES = 60 };
TABLE(proc, processes, 0x800f9428, PLACES);
TABLE(addr, func_notes, 0x8012e7d0, 16);        // what a fighter went on in during this turn
GLOBAL(s32, func_note_count, 0x800d807c);

// While a process sleeps its pc is this place in the original's sleep(). Anything else means that
// somebody has sent it elsewhere meanwhile: hit it, or killed it and used it again.
enum : u32 { SLEEPING = 0x800389dc };

// The original has 60 places. In the levels of water up to 57 of them were taken at a time, and it goes astray when the one cannot come who
// is to form what somebody throws. The player has as many again for such a moment, in memory that the console does not have. They stand on
// no list of the game's until then. Not with --classic: see extras.cpp.
enum : u32 { MORE_AT = 0x803f0000 };
static_assert(PLACES * sizeof(proc) <= 0x10000);
static ptr<proc> more_free;
static bool is_one_more(const proc *p) { return RAM_SIZE > 0x200000 && guest_of(p) >= MORE_AT; }

static struct thread {
    psx_fiber *fiber;
    bool again, over;
} threads[2 * PLACES];

static thread &thread_of(proc *p) {
    size_t n = is_one_more(p) ? PLACES + (size_t)(p - at_address<proc>(MORE_AT)) : (size_t)(p - processes);
    if (n >= 2 * PLACES) port_stop(guest_of(p), "not a process");
    return threads[n];
}

static void drop(thread &t) {
    psx_fiber_destroy(t.fiber);
    t = {};
}

static void body(void *) {
    u32 start = self->pc;
    memset(&cpu->r[1], 0, 25 * sizeof cpu->r[0]);               // the original leaves the last one's there,
    memset(self->stack, 0, self->sp - guest_of(self->stack));   // and here too
    cpu->r[28] = 0x800d75ac;
    cpu->r[29] = cpu->r[30] = self->sp;
    // A routine that returns starts again: its return address is where the process was told to start.
    for (u32 turns = 0;; turns++) {
        if (turns > 100000) port_stop(start, "a process returns without ever sleeping");
        s16 before = self->sleep;
        cpu->r[31] = start;
        go_to(start);
        if (self->sleep != before) turns = 0;
    }
}

static void to_kernel(void) {
    port_waits(SLEEPING);
    psx_fiber_switch(psx_fiber_main());
}

static void turn(proc *p) {
    thread &t = thread_of(p);
    u32 kept[32];
    memcpy(kept, cpu->r, sizeof kept);
    if (t.fiber && p->pc != SLEEPING) drop(t);
    for (;;) {
        if (!t.fiber) t.fiber = psx_fiber_create(body, nullptr);
        psx_fiber_switch(t.fiber);
        if (!t.again) break;
        drop(t);
    }
    if (t.over) drop(t);
    memcpy(cpu->r, kept, sizeof kept);
}

// ---- the list ---------------------------------------------------------------------------------------
PORT(80038190) void keep_registers(void *) {}

PORT(800383ec) void init_processes(void) {
    first_process = nullptr;
    process_count = 0;
    for (int i = PLACES - 1; i >= 0; i--) processes[i].next = i < PLACES - 1 ? &processes[i + 1] : nullptr;
    free_processes = processes;
    more_free = {};
    for (int i = PLACES - 1; more_can_come && i >= 0; i--) { proc *p = at_address<proc>(MORE_AT) + i; p->next = more_free; more_free = p; }
    self = (proc *)&first_process;
}

static ptr<proc> &free_list(void) {
    return free_processes || !more_can_come ? free_processes : more_free;
}

bool process_available(void) { return bool(free_list()); }

// A new process goes behind the one that starts it, and gets its turn in this same tick.
// When all places are taken nobody comes, and what the starter tells him goes nowhere: hence no plain pointer.
PORT(8003846c) ptr<proc> spawn_at(s16 pid, addr func) {
    ptr<proc> &from = free_list(), p = from;
    if (!p) return p;
    proc *by = self;
    from = p->next;
    p->next = by->next;
    by->next = p;
    process_count++;
    p->pid = pid;
    p->sleep = 1;
    p->pc = func;
    p->sp = p->fp = guest_of(p) + 0x32c;
    p->gp = U32(0x8012e674);
    p->f3dc = p->f3de = 0;
    p->me = by->me;
    p->script = by->script;
    memcpy(&p->a0, &by->a0, 10 * sizeof p->a0);
    return p;
}

static void unlink(ptr<proc> &link) {
    proc *p = link;
    link = p->next;
    ptr<proc> &to = is_one_more(p) ? more_free : free_processes;
    p->next = to;
    to = p;
    process_count--;
}

PORT(8003857c) void kill(proc *p) {
    if (!p || p == self) return;
    for (ptr<proc> *link = &first_process; *link; link = &(*link)->next)
        if (*link == p) { unlink(*link); return; }
}

PORT(80038604) void kill_all(u16 pid, u16 mask) {
    for (ptr<proc> *link = &first_process; *link;) {
        proc *p = *link;
        if ((p->pid & mask) == (pid & mask) && p != self) unlink(*link);
        else link = &p->next;
    }
}

PORT(80038694) proc *find_process(u16 pid, u16 mask) {
    for (proc *p = first_process; p; p = p->next)
        if ((p->pid & mask) == (pid & mask) && p != self) return p;
    return nullptr;
}

PORT(800386f8) void leave(void) {
    if (trying) trial_over(LEFT, 0);
    for (ptr<proc> *link = &first_process; *link; link = &(*link)->next)
        if (*link == self) {
            thread_of(self).over = true;
            unlink(*link);
            self = (proc *)link;                // the kernel goes on from the one before
            to_kernel();
        }
    port_stop(0x800386f8, "a process that is not on the list wants to leave");
}

// Two processes change places in the order of turns. The first of all keeps its place.
PORT(800389ec) void swap_turns(proc *a, proc *b) {
    ptr<proc> *to_a = nullptr, *to_b = nullptr;
    for (proc *p = first_process; p; p = p->next) {
        if (p->next == a) to_a = &p->next;
        if (p->next == b) to_b = &p->next;
    }
    if (!to_a || !to_b) return;
    *to_a = b;
    *to_b = a;
    proc *after = a->next;
    a->next = b->next;
    b->next = after;
}

// Only the current process stays on the list, until the rest is put back.
GLOBAL(ptr<proc>, set_aside, 0x800d8090);
GLOBAL(ptr<proc>, set_aside_next, 0x800d80f8);
PORT(80038aa8) void run_alone(void) {
    proc *next = self->next;
    set_aside = first_process;
    first_process = self;
    self->next = nullptr;
    set_aside_next = next;
}
PORT(80038ae0) void run_together(void) {
    first_process = set_aside;
    set_aside = nullptr;
    self->next = set_aside_next;
}

// ---- turns -----------------------------------------------------------------------------------------
GLOBAL(u16, second_count, 0x800d808e);
PORT(80038a68) void count_frames(void) {
    second_count += frames_passed;
    if (second_count >= 56) second_count = 0;
}

PORT(800387a8) void run_processes(void) {
    self = (proc *)&first_process;
    count_frames();
    S32(0x800d8134) = 0;
    if (pause_state < 3) {
        while (self->next) {
            self = self->next;
            self->sleep -= frames_passed + 1;
            if (self->sleep > 0) continue;
            self->sleep = 0;
            func_note_count = 0;
            for (addr &note : func_notes) note = 0;
            u32 p = guest_of(self);
            turn(self);
            port_trace(p, at_address<proc>(p)->func);
        }
    } else {                                    // paused: only the processes that run the menu
        while (self->next) {
            self = self->next;
            if ((self->pid & 0xff00) != 0x400 || --self->sleep != 0) continue;
            u32 p = guest_of(self);
            turn(self);
            port_trace(p, at_address<proc>(p)->func);
        }
    }
    frames_passed = 0;
    self = nullptr;
}

// ---- what a process calls ----------------------------------------------------------------------------
PORT(800389b8) void sleep(s16 frames) {
    if (trying) { trial_sleep(frames); return; }
    u32 kept[32];
    memcpy(kept, cpu->r, sizeof kept);
    self->sleep = frames;
    self->pc = SLEEPING;
    to_kernel();
    memcpy(cpu->r, kept, sizeof kept);
}

// Goes on in another function with a fresh stack, and never comes back. The process has pc and sp set.
PORT(800382b0) void restart(addr *, addr) {
    if (trying) trial_over(WENT_ON, 0);
    thread_of(self).again = true;
    to_kernel();
    port_stop(0x800382b0, "a process that had gone on elsewhere came back");
}

[[noreturn]] void become_at(addr func) {
    if (self->pid == 2 || self->pid == 3) func_notes[func_note_count++] = self->func;
    self->func = func;
    self->pc = func;
    self->sp = self->fp = guest_of(self) + 0x32c;
    restart(&self->pc, func);
    __builtin_unreachable();
}

// ---- what the host's fibers do instead ------------------------------------------------------------------------------------------
NOT_NEEDED(800381c8, it goes back to where the registers were kept)
NOT_NEEDED(80038224, it keeps the registers)
NOT_NEEDED(80038354, it empties the cache of the processor)
