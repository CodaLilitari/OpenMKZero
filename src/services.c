/* OpenMKZero - the console's services, answered natively.
 *
 * The US game reaches the PlayStation only through Sony's libraries. No function of its own touches a
 * hardware register. Each entry point listed here can run the player's recompiled library over the
 * toolkit's device models (the reference) or go straight to psyq-recomp's native version. With every
 * family native, all eight device models can be switched off.
 *
 *     --option services=native      every family
 *     --option services=reference   none (the default, for comparisons)
 *     --option services=cd,gpu      the families named, for finding a difference
 *
 * The library entry points were named by what they do and by the strings they print. This file holds
 * their addresses and nothing of their code. */
#include <string.h>
#include "cdda.h"
#include "hooks.h"
#include "runtime.h"

enum {
    ETC = 1, API = 2, PAD = 4, CD = 8, PRESS = 16, GPU = 32, SPU = 64, CARD = 128,
    ALL = 255
};

typedef void (*service)(psx_cpu *c, uint32_t entry);

#define RESET_CALLBACK 0x800947c8u

static void cd_init(psx_cpu *c, uint32_t entry) { psx_libcd_direct_init(c, entry, RESET_CALLBACK); }
static void gpu_reset(psx_cpu *c, uint32_t entry) { psx_libgpu_direct_reset_graph(c, entry, RESET_CALLBACK); }
static void spu_init(psx_cpu *c, uint32_t entry) { psx_libspu_init(c, entry, RESET_CALLBACK); }

/* CdReset: the game only calls it to recover from a failed read. A disc image does not need it. */
static void cd_reset(psx_cpu *c, uint32_t entry) { (void)entry; c->r[2] = 1; }

static const struct { uint32_t entry; unsigned family; service native; } services[] = {
    {0x800921ccu, SPU,   psx_libspu_set_reverb},
    {0x80092e30u, SPU,   spu_init},
    {0x800930d4u, SPU,   psx_libspu_set_reverb_mode_param},
    {0x80093a9cu, SPU,   psx_libspu_set_reverb_depth},
    {0x80093cb0u, SPU,   psx_libspu_write},
    {0x80093d10u, SPU,   psx_libspu_set_transfer_start_addr},
    {0x80093d68u, SPU,   psx_libspu_is_transfer_completed},
    {0x800945e4u, ETC,   psx_libetc_vsync},
    {0x800947c8u, ETC,   psx_libetc_reset_callback},
    {0x800947f8u, ETC,   psx_libetc_interrupt_callback},
    {0x80094828u, ETC,   psx_libetc_dma_callback},
    {0x80094858u, ETC,   psx_libetc_vsync_callback},
    {0x8009488cu, ETC,   psx_libetc_vsync_callbacks},
    {0x800948bcu, ETC,   psx_libetc_stop_callback},
    {0x800948ecu, ETC,   psx_libetc_restart_callback},
    {0x8009491cu, ETC,   psx_libetc_check_callback},
    {0x8009492cu, ETC,   psx_libetc_get_intr_mask},
    {0x80094944u, ETC,   psx_libetc_set_intr_mask},
    {0x800952a8u, CD,    psx_libcd_direct_st_set_ring},
    {0x800952d8u, CD,    cd_init},
    {0x80095428u, CD,    cd_reset},
    {0x80095534u, CD,    psx_libcd_direct_sync},
    {0x800955a4u, CD,    psx_libcd_direct_control},
    {0x80095808u, CD,    psx_libcd_direct_control_b},
    {0x8009594cu, CD,    psx_libcd_direct_mix},
    {0x800979c8u, CD,    psx_libcd_direct_read},
    {0x80097accu, CD,    psx_libcd_direct_read_sync},
    {0x80097bc8u, CD,    psx_libcd_direct_stream_start},
    {0x80097cdcu, CD,    psx_libcd_direct_stream_stop},
    {0x80097e50u, CD,    psx_libcd_direct_st_set_stream},
    {0x80097ed8u, CD,    psx_libcd_direct_st_free_ring},
    {0x80097fccu, CD,    psx_libcd_direct_st_get_next},
    {0x800980b0u, CD,    psx_libcd_direct_st_cd_interrupt},
    {0x80098c5cu, PRESS, psx_libpress_dec_dct_reset},
    {0x80098dc8u, PRESS, psx_libpress_dec_dct_in},
    {0x80098e44u, PRESS, psx_libpress_dec_dct_out},
    {0x80098edcu, PRESS, psx_libpress_dec_dct_in_callback},
    {0x80098f00u, PRESS, psx_libpress_dec_dct_out_callback},
    {0x8009c238u, GPU,   gpu_reset},
    {0x8009c4d0u, GPU,   psx_libgpu_direct_set_debug},
    {0x8009c65cu, GPU,   psx_libgpu_direct_set_disp_mask},
    {0x8009c6f8u, GPU,   psx_libgpu_direct_draw_sync},
    {0x8009c88cu, GPU,   psx_libgpu_direct_clear_image},
    {0x8009c9bcu, GPU,   psx_libgpu_direct_load_image},
    {0x8009ca20u, GPU,   psx_libgpu_direct_store_image},
    {0x8009cc00u, GPU,   psx_libgpu_direct_clear_otag_r},
    {0x8009ccf8u, GPU,   psx_libgpu_direct_draw_otag},
    {0x8009cd6cu, GPU,   psx_libgpu_direct_put_draw_env},
    {0x8009cfc4u, GPU,   psx_libgpu_direct_put_disp_env},
    {0x8009fd94u, API,   psx_libapi_set_rcnt},
    {0x8009fe30u, API,   psx_libapi_get_rcnt},
    {0x8009fe68u, API,   psx_libapi_start_rcnt},
    {0x8009fe9cu, API,   psx_libapi_stop_rcnt},
    {0x8009ff0cu, CARD,  psx_libmcrd_init},
    {0x8009ff3cu, CARD,  psx_libmcrd_end},
    {0x8009ff5cu, CARD,  psx_libmcrd_start},
    {0x8009ffbcu, CARD,  psx_libmcrd_stop},
    {0x8009fffcu, CARD,  psx_libmcrd_exist},
    {0x800a0258u, CARD,  psx_libmcrd_accept},
    {0x800a0ac8u, CARD,  psx_libmcrd_read_file},
    {0x800a0d84u, CARD,  psx_libmcrd_write_file},
    {0x800a12c8u, CARD,  psx_libmcrd_sync},
    {0x800a13b8u, CARD,  psx_libmcrd_create_file},
    {0x800a17c8u, CARD,  psx_libmcrd_format},
    {0x800a8258u, SPU,   psx_libspu_set_voice_attr},
    {0x800a8280u, SPU,   psx_libspu_set_reverb_voice},
    {0x800a84acu, SPU,   psx_libspu_set_key},
    {0x800a86a8u, SPU,   psx_libspu_set_key_on_with_attr},
    {0x800a90dcu, SPU,   psx_libspu_get_all_keys_status},
    {0x800a9924u, SPU,   psx_libspu_set_common_attr},
};

static unsigned native_families;
int mkz_in_step;
int mkz_own_picture, mkz_view_is_wide;
struct mkz_triangles mkz_triangles;
struct mkz_clock mkz_clock;
uint32_t mkz_film_sector;

int mkz_services_native(void) { return native_families == ALL; }

/* The old name of one family: --option pad=native. */
int mkz_pad_native(void) { return (native_families & PAD) != 0; }

static unsigned parse(const char *text) {
    static const struct { const char *name; unsigned bits; } names[] = {
        {"native", ALL}, {"reference", 0}, {"etc", ETC}, {"api", API}, {"pad", PAD}, {"cd", CD},
        {"press", PRESS}, {"gpu", GPU}, {"spu", SPU}, {"card", CARD},
    };
    unsigned bits = 0;
    while (*text) {
        size_t n = strcspn(text, ",");
        unsigned i = 0;
        while (i < sizeof names / sizeof *names && (strlen(names[i].name) != n || strncmp(names[i].name, text, n))) ++i;
        if (i == sizeof names / sizeof *names) return ~0u;
        bits |= names[i].bits;
        text += n + (text[n] == ',');
    }
    return bits;
}

void mkz_services_setup(void) {
    const char *mode = psx_game_option("services"), *pad = psx_game_option("pad");
    native_families = mode ? parse(mode) : 0;
    if (native_families == ~0u) { psx_game_option_reject("services"); native_families = 0; }
    /* The game notes how long drawing and each process take. Two versions of it never take the same time,
     * so a comparison of their memory stops this clock. Only those notes and the random seed use it. */
    const char *clock = psx_game_option("clock");
    if (clock && !(mkz_in_step = !strcmp(clock, "still"))) psx_game_option_reject("clock");
    psx_quiet_allowed |= mkz_in_step;
    if (pad && !strcmp(pad, "native")) native_families |= PAD;
    else if (pad && strcmp(pad, "reference")) psx_game_option_reject("pad");
}

/* Asking for the time or the last frame drawn changes nothing, and setting the same thing twice is as good
 * as once. Everything else a comparison of two versions must not do twice. Which voices are heard is not
 * the same the second time, since the first has released some. */
static int repeatable(const psx_cpu *c, uint32_t entry, unsigned family) {
    if (entry == 0x800945e4u) return (int32_t)c->r[4] < 0 || c->r[4] == 1;
    if (entry == 0x8009fe30u) return 1;
    if (family == SPU) return entry != 0x80092e30u && entry != 0x800a90dcu;
    if (family == GPU) return entry != 0x8009c238u && entry != 0x8009ccf8u;
    return 0;
}

/* Every service entry point goes through here (config/psx-us.json, "wrappers"). */
void mkz_service(psx_cpu *c, psx_func reference, uint32_t entry) {
    unsigned low = 0, high = sizeof services / sizeof *services;
    while (low < high) {
        unsigned middle = (low + high) / 2;
        if (services[middle].entry < entry) low = middle + 1; else high = middle;
    }
    if (low == sizeof services / sizeof *services || services[low].entry != entry)
        psx_stop(PSX_STOP_ERROR, entry, "no service is listed for this entry point");
    if (mkz_on_service && mkz_on_service(c, entry)) return;
    if (mkz_on_wait && !repeatable(c, entry, services[low].family)) mkz_on_wait(entry);
    if (mkz_in_step && entry == 0x8009fe30u) { c->r[2] = 0x1234; return; }
    if (native_families & services[low].family) services[low].native(c, entry);
    else reference(c);
}

#ifdef MKZ_ALONE
/* ---- the native player (port/alone.cpp) ----------------------------------------------------------------
 * There is no recompiled library behind it. What the recompiled player leaves to that is little: three calls
 * that only pass on to the console's kernel, and the first and last things the sound driver does. */
static void allocate(psx_cpu *c, uint32_t entry) { psx_bios_call(c, 'A', 0x33, entry); }
static void open_event(psx_cpu *c, uint32_t entry) { psx_bios_call(c, 'B', 0x08, entry); }
static void enable_event(psx_cpu *c, uint32_t entry) { psx_bios_call(c, 'B', 0x0C, entry); }
static void nothing(psx_cpu *c, uint32_t entry) { (void)c; (void)entry; }

static const struct { uint32_t entry; service native; } others[] = {
    {0x8009210cu, psx_libpad_init_direct}, {0x8009212cu, psx_libpad_start_com},
    {0x8009f33cu, allocate}, {0x8009fc94u, open_event}, {0x8009fcd4u, enable_event},
    {0x800a81dcu, nothing}, {0x800a989cu, nothing}, {0x800a98f0u, psx_libspu_set_transfer_mode},
};
static void answer(psx_cpu *c, uint32_t entry, uint32_t pc) { (void)pc; mkz_service(c, NULL, entry); }
static void answer_other(psx_cpu *c, uint32_t entry, uint32_t pc) {
    (void)pc;
    for (unsigned i = 0; i < sizeof others / sizeof *others; ++i)
        if (others[i].entry == entry) { others[i].native(c, entry); return; }
}
void mkz_services_answer(void) {
    native_families = ALL;
    for (unsigned i = 0; i < sizeof services / sizeof *services; ++i) psx_register_native(services[i].entry, answer);
    for (unsigned i = 0; i < sizeof others / sizeof *others; ++i) psx_register_native(others[i].entry, answer_other);
}
#endif
