/* SPDX-License-Identifier: GPL-3.0-only
 * DRIFT (dsp/drift.h): off is exactly nothing, on moves everything slowly, inside its limits, each layer on its own,
 * and turning it off comes back to exactly nothing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp/drift.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
#define MAXI(a, b) ((a) > (b) ? (a) : (b))
int main(void)
{
    static const DriftOut zero[NLAYER];
    int32_t sc = 0, up = 0, dn = 0, ce = 0, rv = 0, jump = 0, last = 0, differ = 0;
    long i;
    const long s = 44100 / 16;
    for (i = 0; i < 10 * s; i++) drift_begin_tick();
    CHECK(!memcmp(drift_out, zero, sizeof zero), "offsets while off");
    for (i = 0; i <= 127 << 8; i++) {
        CHECK(drift_fold_q8((int32_t)i) == i && drift_cut_q8(&zero[0], (int32_t)i) == i, "not the identity at %ld", i);
        if (bad) break;
    }
    drift_amount = 127;
    for (i = 0; i < 1800 * s; i++) {             /* half an hour */
        const DriftOut *o = &drift_out[0];
        int32_t f;
        drift_begin_tick();
        sc = MAXI(sc, abs(o->scan_q8[0])); up = MAXI(up, o->cut_up_q8); dn = MAXI(dn, o->cut_down_q15);
        ce = MAXI(ce, abs(o->cents)); rv = MAXI(rv, o->reverb); differ |= o->scan_q8[0] != drift_out[1].scan_q8[0];
        jump = MAXI(jump, abs(o->scan_q8[0] - last)); last = o->scan_q8[0];
        CHECK(o->cut_up_q8 >= 0 && o->cut_down_q15 >= 0 && o->reverb >= 0, "a sign");
        f = drift_fold_q8(18 * 256 + o->scan_q8[0]);
        CHECK(f >= 0 && f <= 127 << 8 && drift_cut_q8(o, 40 * 256) >= 20 * 256, "out of range");
        if (bad) return 1;
    }
    printf("half an hour at 127: scan +-%.1f, cutoff +%.1f / -%.0f %%, +-%d cents, reverb +%d, largest step %.2f knob\n",
           sc / 256., up / 256., dn / 327.68, ce, rv, jump / 256.);
    CHECK(sc > 40 * 256 && sc <= 52 * 256 && up > 18 * 256 && dn > 9000 && ce >= 8 && ce <= 11 && rv > 25, "reach");
    CHECK(jump <= 13, "a step of %d: audible", jump);
    CHECK(differ, "the layers walk together");
    drift_amount = 0;
    for (i = 0; i < 5 * s; i++) drift_begin_tick();
    CHECK(!memcmp(drift_out, zero, sizeof zero), "offsets left after it was turned off");
    printf(bad ? "drift: %d FAILED\n" : "drift: all checks passed\n", bad);
    return bad != 0;
}
