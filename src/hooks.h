/* What the optional parts of a build ask of each other. A build without the native port leaves these empty. */
#ifndef MKZ_HOOKS_H
#define MKZ_HOOKS_H
#include "runtime.h"
extern void (*mkz_on_init)(psx_cpu *c);              /* the registry of native routines (port/registry.cpp) */
extern void (*mkz_on_turn)(uint32_t process);        /* a process has had its turn */
extern void (*mkz_on_wait)(uint32_t entry);          /* a routine waits, or does something that cannot be repeated */

extern int (*mkz_on_service)(psx_cpu *c, uint32_t entry);   /* answers a library call itself if it says so */

/* In the checker the CPU takes no time (tools/port.py, in_step). A loop that waits goes from one event to
 * the next; one that spins without being known to wait is an error that names it. */
extern int mkz_in_step;                              /* --option clock=still: this run is to be compared with another */
extern uint32_t mkz_spins;
void mkz_spinning(uint32_t pc);
#define MKZ_LOOP(c, pc) do { if (PSX_UNLIKELY(++mkz_spins > 100000000u)) mkz_spinning(pc); PSX_LOOP(c, pc); } while (0)
#define MKZ_WAIT(c, pc) do { mkz_spins = 0; psx_wait_event(c, pc); } while (0)

/* Memory accesses that left the RAM the game has: to the kernel's part, and to nowhere. */
extern uint32_t mkz_low, mkz_nowhere;
static inline void mkz_strayed(uint32_t address) {
    uint32_t physical = address & 0x1FFFFFFFu;
    if (physical < 0x10000u) mkz_low++;
    else if (physical - 0x1F800000u >= 0x400u && physical >= 0x800000u) mkz_nowhere++;
}

/* The native player can draw its own picture (port/picture.cpp). The renderer tells it whether the view is wide, and leaves the
 * gauges to it. */
extern int mkz_own_picture, mkz_view_is_wide;

/* The triangles of these pictures, and those that got their exact corners. That should be all of them. */
extern struct mkz_triangles { uint64_t all, exact; } mkz_triangles;

/* A fast screen can show several pictures until the console's next vertical blank. The window (src/presentation/pace.h) says how many there should be,
 * whether there is time for the n-th, and shows that one. The last one is shown with the blank. Without a window these are empty. */
extern struct mkz_clock { int (*pictures)(int most); int (*time_for)(int n); void (*show)(int n); } mkz_clock;

/* What the window knows of the picture it hands over (pace.h), for whoever measures it (gpu_bridge.h). In nanoseconds: when that should be, or 0 if no
 * refresh of the screen waits for it, and how much later the picture was ready. Before that, how much too late the game had come to the end of
 * the turn before, and how much it overslept then. */
extern struct mkz_plan { double when, ready, behind, overslept; } mkz_plan;

/* Where on the disc the film starts that is playing, or 0. The native player reads films without the disc drive's model, which knows it otherwise. */
extern uint32_t mkz_film_sector;

/* Which parts of the originals have run, block by block, for the checker's coverage. */
enum { MKZ_BLOCKS = 65536 };
extern uint8_t mkz_blocks[MKZ_BLOCKS];
#define MKZ_BLOCK(n) (mkz_blocks[n] = 1)
#endif
