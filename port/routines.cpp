// OpenMKZero port: the list of native routines. tools/port.py makes it from the PORT lines.
#include "mkz.h"
#include "registry.h"

#define ROUTINE(module, address, name, file) \
    {address, module, bridge<decltype(&name), &name>::kind, bridge<decltype(&name), &name>::count, \
     bridge<decltype(&name), &name>::kinds, bridge<decltype(&name), &name>::call, #name, file},
const routine routines[] = {
#include "table.inc"
    {0, 0, 0, 0, nullptr, nullptr, "", ""}};
const unsigned routine_count = sizeof routines / sizeof *routines - 1;

enum { FIRST = 0x80010000, LAST = 0x80140000 };
static u16 main_index[(LEVEL_CODE - FIRST) / 4];               // position in routines[] + 1
static u16 level_index[MODULES][(LAST - LEVEL_CODE) / 4];

void list_routines(void) {
    for (unsigned i = 0; i < routine_count; i++) {
        const routine &r = routines[i];
        (r.module == MAIN ? main_index[(r.address - FIRST) / 4] : level_index[r.module][(r.address - LEVEL_CODE) / 4]) = (u16)(i + 1);
    }
}
const routine *routine_at(unsigned module, u32 address) {
    u16 n = 0;
    if (module == MAIN) { if (address >= FIRST && address < LEVEL_CODE) n = main_index[(address - FIRST) / 4]; }
    else if (address >= LEVEL_CODE && address < LAST) n = level_index[module][(address - LEVEL_CODE) / 4];
    return n ? &routines[n - 1] : nullptr;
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
    go_to(address);
    u32 answer = c->r[2];
    memcpy(c->r, kept, sizeof kept);
    c->r[2] = answer;
}
