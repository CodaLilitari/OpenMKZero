/* The US game calls the older buffer-based TAP interface. In native mode
 * bridge those calls to the digital input service in psyq-recomp. */
#include "runtime.h"

int mkz_pad_native(void);

void mkz_pad(psx_cpu *c, psx_func reference, uint32_t entry) {
    if (!mkz_pad_native()) {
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
