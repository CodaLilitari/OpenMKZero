/* The US game calls the older buffer-based TAP interface. In direct mode
 * bridge those calls to the native, digital input service in psyq-recomp. */
#include <string.h>
#include "runtime.h"

static int native_pad;

void mkz_pad_setup(void) {
    const char *mode = psx_game_option("pad");
    native_pad = mode && !strcmp(mode, "native");
    if (mode && !native_pad && strcmp(mode, "reference"))
        psx_game_option_reject("pad");
}

void mkz_pad(psx_cpu *c, psx_func reference, uint32_t entry) {
    if (!native_pad) {
        reference(c);
        return;
    }
    if (entry == 0x8009210cu) {
        if (c->r[6] < 4 || c->r[7] < 4)
            psx_stop(PSX_STOP_ERROR, entry, "TAP packet too small");
        psx_libpad_init_direct(c, entry);
    } else {
        psx_libpad_start_com(c, entry);
    }
}
