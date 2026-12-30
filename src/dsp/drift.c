/* SPDX-License-Identifier: GPL-3.0-only
 * DRIFT's walks (drift.h). */
#include "drift.h"
#include "synth_voice.h"                 /* SYNTH_CTRL_PERIOD */

enum { DW_SCAN1, DW_SCAN2, DW_CUT, DW_PITCH, DW_REVERB, DW_N };

/* the furthest each walk goes, at 127 */
#define DR_SCAN    52.f                  /* knob steps either way */
#define DR_CUT_UP  26.f                  /* knob steps (13.4 an octave) */
#define DR_CUT_DN  0.42f                 /* of the knob */
#define DR_CENTS   11.f
#define DR_REVERB  38.f                  /* knob steps, only up */

#define DR_EVERY 4u                      /* the walks move every 4th control tick: 689 times a second */
#define DR_HZ (44100.f / (float)SYNTH_CTRL_PERIOD / (float)DR_EVERY)
#define DR_MIN_S 5.f
#define DR_MAX_S 20.f

volatile uint8_t drift_amount;
DriftOut drift_out[NLAYER];

static struct { float from, to, t, step; } dr_walk[NLAYER][DW_N];
static float dr_depth;                      /* the knob, gliding: a turn never clicks */
static uint32_t dr_rng = 0x51A7D21Fu;
static uint8_t dr_wait;

static float dr_unit(void)               /* 0..1 */
{
    dr_rng ^= dr_rng << 13;
    dr_rng ^= dr_rng >> 17;
    dr_rng ^= dr_rng << 5;
    return (float)(dr_rng >> 8) * (1.f / 16777216.f);
}

void drift_stir(uint32_t x)
{
    dr_rng ^= x * 0x9E3779B1u;
    if (dr_rng == 0u)
        dr_rng = 0x51A7D21Fu;
}

static int32_t dr_int(float x) { return (int32_t)(x + (x >= 0.f ? 0.5f : -0.5f)); }

void drift_begin_tick(void)
{
    uint32_t l, i;
    float want = (float)drift_amount * (1.f / 127.f), k;
    if (dr_depth == 0.f && want == 0.f)
        return;                          /* off: the offsets are 0 */
    if (++dr_wait < DR_EVERY)
        return;
    dr_wait = 0u;
    want *= 0.35f + 0.65f * want;        /* fine at the low end */
    dr_depth += (want - dr_depth) * 0.01f;     /* ~0.15 s */
    if (want == 0.f && dr_depth < 0.002f)
        dr_depth = 0.f;
    k = dr_depth;
    for (l = 0; l < NLAYER; l++) {
        DriftOut *o = &drift_out[l];
        float v[DW_N];
        for (i = 0; i < DW_N; i++) {
            float t = dr_walk[l][i].t + dr_walk[l][i].step;
            if (t >= 1.f || dr_walk[l][i].step == 0.f) {
                dr_walk[l][i].from = dr_walk[l][i].step == 0.f ? 0.f : dr_walk[l][i].to;
                dr_walk[l][i].to = 2.f * dr_unit() - 1.f;
                dr_walk[l][i].step = 1.f / ((DR_MIN_S + (DR_MAX_S - DR_MIN_S) * dr_unit()) * DR_HZ);
                t = 0.f;
            }
            dr_walk[l][i].t = t;
            v[i] = dr_walk[l][i].from + (dr_walk[l][i].to - dr_walk[l][i].from) * t * t * (3.f - 2.f * t);
        }
        o->scan_q8[0] = dr_int(k * v[DW_SCAN1] * (DR_SCAN * 256.f));
        o->scan_q8[1] = dr_int(k * v[DW_SCAN2] * (DR_SCAN * 256.f));
        o->cut_up_q8 = v[DW_CUT] > 0.f ? dr_int(k * v[DW_CUT] * (DR_CUT_UP * 256.f)) : 0;
        o->cut_down_q15 = v[DW_CUT] < 0.f ? dr_int(-k * v[DW_CUT] * (DR_CUT_DN * 32768.f)) : 0;
        o->cents = dr_int(k * v[DW_PITCH] * DR_CENTS);
        o->reverb = v[DW_REVERB] > 0.f ? dr_int(k * v[DW_REVERB] * DR_REVERB) : 0;
    }
}
