/* OpenMKZero - bridge the US PlayStation task switches to C stacks.
 * The translated routine still owns the register context on both sides.
 * A return from its generated C body can enter a different suspended task.
 * No game instructions or SDK routines are reproduced here. */
#include <string.h>
#include "runtime.h"
#include "hooks.h"

enum { MAX_TASKS = 256 };
#define SCHEDULER 0x8012e668u
#define SWAP      0x80038224u
#define RESTORE   0x800381c8u
#define RESTART   0x800382b0u

typedef struct {
    uint32_t context;
    uint32_t continuation;
    psx_fiber *stack;
    psx_cpu *cpu;
    int restart;
} task;

static task tasks[MAX_TASKS];
static task *running;
void mkz_services_setup(void);
void (*mkz_on_init)(psx_cpu *c);
void (*mkz_on_turn)(uint32_t process);
void (*mkz_on_wait)(uint32_t entry);
int (*mkz_on_service)(psx_cpu *c, uint32_t entry);
uint8_t mkz_blocks[MKZ_BLOCKS];
uint32_t mkz_low, mkz_nowhere;

uint32_t mkz_spins;
void mkz_spinning(uint32_t pc) {
    psx_stop(PSX_STOP_SPIN, pc, "a loop here seems to wait: list it in tools/port.py");
}

static void drop(task *t) {
    psx_fiber_destroy(t->stack);
    memset(t, 0, sizeof *t);
}

void psx_game_init(psx_cpu *cpu) {
    for (unsigned i = 0; i < MAX_TASKS; ++i) drop(&tasks[i]);
    running = NULL;
    mkz_services_setup();
    if (mkz_on_init) mkz_on_init(cpu);
}

static void enter_task(void *arg) {
    task *t = arg;
    uint32_t start = t->cpu->r[31];
    /* A few tasks read registers and stack they have not set. For a comparison these hold the same in both versions. */
    if (mkz_in_step) {
        uint32_t low = t->context + 0x10, stack = t->cpu->r[29];        /* where its process has its stack */
        memset(&t->cpu->r[1], 0, 25 * sizeof t->cpu->r[0]);
        if (stack > low && stack <= low + 0x320) memset(psx_ram + (low & 0x1FFFFF), 0, stack - low);
    }
    psx_trace_event(SWAP, "start task %08x at %08x", t->context, start);
    /* Some short-lived tasks return to their own start after a sleep. On
     * hardware jr ra uses that saved address, even at the top of a stack. */
    for (;;) {
        uint64_t before = t->cpu->cycles;
        psx_call(t->cpu, start, SWAP);
        if (t->cpu->cycles == before || !t->cpu->r[31])
            psx_stop(PSX_STOP_ERROR, start, "task %08x has no continuation", t->context);
        start = t->cpu->r[31];
    }
}

static task *lookup(uint32_t context) {
    task *vacant = NULL;
    for (unsigned i = 0; i < MAX_TASKS; ++i) {
        if (tasks[i].context == context) return &tasks[i];
        if (!tasks[i].context && !vacant) vacant = &tasks[i];
    }
    if (!vacant) psx_stop(PSX_STOP_ERROR, SWAP, "task capacity reached");
    return vacant;
}

/* Call from the scheduler only. A transfer without saving the old task
 * discards the old C stack here, after it has switched off that stack. */
static void dispatch(psx_cpu *c, uint32_t next) {
    task *t = lookup(next);
    for (;;) {
        if (t->stack && t->continuation != c->r[31]) drop(t);
        if (!t->stack) {
            t->context = next;
            t->cpu = c;
            t->stack = psx_fiber_create(enter_task, t);
        }
        running = t;
        psx_fiber_switch(t->stack);
        running = NULL;
        if (!t->restart) break;
        drop(t);
    }
    if (!t->continuation) drop(t);
    if (mkz_on_turn) mkz_on_turn(next - 8);      /* the context is at +8 of the process */
}

void mkz_transfer(psx_cpu *c, psx_func reference, uint32_t entry) {
    uint32_t dest = c->r[4], src = c->r[5], resume = c->r[31];
    if (!dest || (dest & 3u)) psx_stop(PSX_STOP_ERROR, entry, "bad context %08x", dest);
    reference(c);
    if (!running) {
        if (entry != SWAP || src != SCHEDULER || dest == SCHEDULER)
            psx_stop(PSX_STOP_ERROR, entry, "unexpected scheduler switch %08x -> %08x", src, dest);
        dispatch(c, dest);
    } else if (dest == SCHEDULER && (entry == RESTORE || (entry == SWAP && src == running->context))) {
        running->continuation = entry == SWAP ? resume : 0;
        psx_fiber_switch(psx_fiber_main());
    } else if (entry == RESTART && dest == running->context) {
        running->restart = 1;
        psx_fiber_switch(psx_fiber_main());
        psx_stop(PSX_STOP_ERROR, entry, "retired stack resumed");
    } else {
        psx_stop(PSX_STOP_ERROR, entry, "task %08x attempted switch to %08x", running->context, dest);
    }
}
