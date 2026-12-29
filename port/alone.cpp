// OpenMKZero port: the game by itself, with none of its translated code. This file stands where the recompiled program and the checker's
// registry.cpp stand otherwise. The runtime starts the game here and calls its routines by their addresses; what Sony's libraries did comes
// from src/services.c and library.cpp. The player's own disc still has everything the game shows and plays, and its tables.
#include "level.h"
#include "enhanced.h"
#include "nothing.h"
#include "trials.h"
#include "way.h"
extern "C" {
#include "devices.h"
#include "hooks.h"
void mkz_services_setup(void);
void mkz_services_answer(void);
}

psx_cpu *cpu;
void begin_own_picture(void);                  // picture.cpp
void begin_helps(void);                        // helps.cpp
void begin_extras(void);                       // extras.cpp

// ---- which routines there are ------------------------------------------------------------------------
static unsigned module;                        // the level whose code was loaded last
static u32 first_words[256];                   // of its routines. In the menus the game uses this memory for other things
void code_is_loaded(s32 file) {
    module = (unsigned)(file - FIRST_CODE_FILE) + BRIDGE;
    unsigned n = 0;
    for (unsigned i = 0; i < routine_count; i++) if (routines[i].module == module) first_words[n++] = U32(routines[i].address);
}
bool has_code_of(const char *level) {
    static const char *const names[] = {"", "bridge", "earth", "fire", "fortress", "prison", "temple", "water", "wind"};
    if (!module || strcmp(names[module], level)) return false;
    unsigned n = 0;
    for (unsigned i = 0; i < routine_count; i++) if (routines[i].module == module && first_words[n++] != U32(routines[i].address)) return false;
    return true;
}
void go_to(u32 address) {
    if (led(cpu, address) || added_routine(address)) return;
    if (const routine *r = routine_at(address < LEVEL_CODE ? MAIN : module, address)) r->call(cpu);
    else if (address >= LEVEL_CODE && goes_without()) cpu->r[2] = 0;
    else psx_call(cpu, address, 0);
}

// ---- what the checker has instead ----------------------------------------------------------------------
bool trying;
void trial_sleep(s16) {}
void trial_over(ending, u32) { port_stop(0, "there are no trials in this player"); }
u32 any(u32) { return 0; }
bool port_native(void) { return true; }
void port_waits(u32) {}

void film_plays(const u8 *place) {                             // minute, second and seventy-fifth, two decimal digits each
    auto number = [](u8 digits) { return (digits >> 4) * 10u + (digits & 15); };
    enum { LEAD_IN = 150 };
    mkz_film_sector = place ? (number(place[0]) * 60 + number(place[1])) * 75 + number(place[2]) - LEAD_IN : 0;
}

// ---- what the runtime starts -----------------------------------------------------------------------------
extern "C" {
void (*mkz_on_init)(psx_cpu *c);
void (*mkz_on_turn)(uint32_t process);
void (*mkz_on_wait)(uint32_t entry);
int (*mkz_on_service)(psx_cpu *c, uint32_t entry);
uint32_t mkz_spins;

void psx_game_init(psx_cpu *c) {
    cpu = c;
    list_routines();
    mkz_services_setup();
    mkz_services_answer();
    read_way();
    psx_memory_set_ram_4mb(1);
    psx_quiet_allowed = 1;                                     // some waits are long, and nothing here can go astray in a loop of the CPU's
    follow_nothing();
    if (const char *loading = psx_game_option("loading")) {    // short: as with --instant-cd, for who steps the game (tools/portplay.py)
        if (strcmp(loading, "short")) psx_game_option_reject("loading");
        psx_libcd_direct_set_instant(1);
    }
    begin_own_picture();
    begin_helps();
    begin_extras();
}
static void begin(psx_cpu *c) {                                // what is done before a program's main()
    enum { GP = 0x800d75ac, HEAP = 0x80130ffc, HEAP_SIZE = 0xc7008, INIT_HEAP = 0x39 };
    c->r[4] = HEAP;
    c->r[5] = HEAP_SIZE;
    psx_bios_call(c, 'A', INIT_HEAP, 0);
    c->r[28] = GP;
    start_game();
}

#define ROUTINE(module, address, name, file) ROUTINE_##module(address, name)
#define ROUTINE_MAIN(address, name) {address, bridge<decltype(&name), &name>::call},
#define ROUTINE_BRIDGE(address, name)
#define ROUTINE_EARTH(address, name)
#define ROUTINE_FIRE(address, name)
#define ROUTINE_FORTRESS(address, name)
#define ROUTINE_PRISON(address, name)
#define ROUTINE_TEMPLE(address, name)
#define ROUTINE_WATER(address, name)
#define ROUTINE_WIND(address, name)
extern const psx_function recomp_functions[] = {                // the name the runtime knows a program's routines by
    {0x80090e70, begin},
#include "table.inc"
};
extern const unsigned recomp_function_count = sizeof recomp_functions / sizeof *recomp_functions;
extern const psx_overlay *const recomp_overlays[] = {nullptr};
extern const unsigned recomp_overlay_count = 0;
}
