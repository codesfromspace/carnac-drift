#pragma once
/* SPDX-License-Identifier: GPL-3.0-only
 * DRIFT (Carnac Drift, 2026-12-30): one knob that lets a sound wander by itself. Each layer has its own slow, never
 * repeating walks over both oscillators' SCAN, the cutoffs, the tuning and the reverb send. A walk goes from one random
 * point to the next in 5 .. 20 s, easing in and out, so it never steps and has no period to hear. At 0 every offset is
 * exactly 0 and the synth renders bit for bit as Carnac OS does (test_drift.c, test_render_hash.c). */
#include <stdint.h>
#include "PresetStructures.h"

typedef struct {
    int32_t scan_q8[2];              /* OSC1 / OSC2 SCAN, Q8 knob units, both ways (folded back at the knob's ends) */
    int32_t cut_up_q8;               /* the cutoffs, Q8 knob units: .. up */
    int32_t cut_down_q15;            /* .. or down, as a share of the knob, so a closed filter never shuts for good */
    int32_t cents;                   /* the layer's tuning */
    int32_t reverb;                  /* added to REVERB SEND, 0.. */
} DriftOut;

extern volatile uint8_t drift_amount;    /* the knob, 0 (off) .. 127 */
extern DriftOut drift_out[NLAYER];       /* this tick's offsets: written between the voices' runs, read by both cores */

void drift_begin_tick(void);             /* once a control tick, with the layer-wide work */
void drift_stir(uint32_t x);             /* mixes the moment of a key press into the walks: no two evenings alike */

/* a glided SCAN knob (Q8) with a layer's walk on it, folded back at 0 and 127 */
static inline int32_t drift_fold_q8(int32_t v)
{
    const int32_t top = 127 << 8;
    if (v < 0) v = -v;
    if (v > top) v = 2 * top - v;
    return v < 0 ? 0 : v;
}
/* a cutoff (Q8 knob units) with the walk on it: exactly q8 when DRIFT is off */
static inline int32_t drift_cut_q8(const DriftOut *d, int32_t q8)
{
    return q8 + d->cut_up_q8 - (int32_t)(((int64_t)q8 * d->cut_down_q15) >> 15);
}
