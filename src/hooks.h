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
extern uint32_t mkz_spins;
void mkz_spinning(uint32_t pc);
#define MKZ_LOOP(c, pc) do { if (PSX_UNLIKELY(++mkz_spins > 100000000u)) mkz_spinning(pc); PSX_LOOP(c, pc); } while (0)
#define MKZ_WAIT(c, pc) do { mkz_spins = 0; psx_wait_event(c, pc); } while (0)

/* Which parts of the originals have run, block by block, for the checker's coverage. */
enum { MKZ_BLOCKS = 65536 };
extern uint8_t mkz_blocks[MKZ_BLOCKS];
#define MKZ_BLOCK(n) (mkz_blocks[n] = 1)
#endif
