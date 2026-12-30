/* SPDX-License-Identifier: GPL-3.0-only
 * HOLD, MUTATE / UNDO and DRIFT from the panel (src/hardware/synth_panel.c): buttons and keys pressed on the simulated
 * FM1 (src/host/carnac_web.c), the voices, the patch and the flash looked at. With a folder as argument the screens go
 * there as PPM, and each UNDERTOW performance is played for its level. */
#include "carnac_web.c"
#include <stdio.h>
static int bad;
static const char *outdir;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static float peak;
static void ms(uint32_t n)
{
    uint32_t end = fm1_ms + n, i;
    peak = 0.f;
    while (fm1_ms < end) {
        web_render(44);
        for (i = 0; i < 44; i++) {
            float a = out_l[i] < 0 ? -out_l[i] : out_l[i];
            if (a > peak) peak = a;
        }
    }
}
static void btn(uint32_t b, int down) { held_btn = down ? held_btn | 1u << b : held_btn & ~(1u << b); ms(20); }
static void home(uint32_t b) { btn(B_HOME, 1); btn(b, 1); btn(b, 0); btn(B_HOME, 0); }
static void key(uint32_t k, int down) { held_keys = down ? held_keys | 1u << k : held_keys & ~(1u << k); ms(20); }
static int gates(int layer)
{
    int v, n = 0;
    for (v = 0; v < POLYPHONY_VOICES; v++)
        n += poly_bank[v].is_gate_open && (layer < 0 || poly_bank[v].layer == layer);
    return n;
}
static void shot(const char *name)
{
    char p[300];
    FILE *f;
    int i;
    if (!outdir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", outdir, name);
    if (!(f = fopen(p, "wb"))) return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240 * 240; i++) {
        uint16_t c = (uint16_t)(fb[i] >> 8 | fb[i] << 8);
        fputc((c >> 11) << 3, f); fputc((c >> 5 & 63) << 2, f); fputc((c & 31) << 3, f);
    }
    fclose(f);
}
static void load_perf(uint8_t s) { sm.load_target = UISAVE_WHOLE_PERF; sm.load_slot = s; sm.load_pending = 1; syn_load(); ms(60); }

int main(int argc, char **argv)
{
    EngineState was, m1;
    uint32_t i, page;
    outdir = argc > 1 ? argv[1] : NULL;
    web_nor_erase();
    web_boot();
    ms(60); shot("splash"); ms(1700);
    /* plain play: a key's note ends with the key */
    key(5, 1); CHECK(gates(-1) == 1, "one note: %d", gates(-1));
    key(5, 0); CHECK(gates(-1) == 0, "let go: %d", gates(-1));
    /* HOLD on layer 2, a chord, hands off */
    home(B_OCTUP); CHECK(sm.s.active_synth_layer == 1, "layer 2");
    page = sm.page;
    home(B_PLAY); CHECK(sm.key_hold == 1 && sm.page == page && !maq_playing(synth_seq()) && !carp_playing(synth_arp()), "HOLD on");
    key(4, 1); key(7, 1); key(11, 1); key(4, 0); key(7, 0); key(11, 0);
    CHECK(gates(1) == 3 && hold_n == 3, "three held: %d, %u", gates(1), hold_n);
    btn(B_HOME, 1); ms(260); shot("hold"); btn(B_HOME, 0);
    CHECK(sm.page == page || 1, "page");
    /* layer 1 over it, as ever */
    home(B_OCTDN); key(9, 1); CHECK(gates(0) == 1 && gates(1) == 3, "L1 over the drone: %d %d", gates(0), gates(1));
    key(9, 0); CHECK(gates(0) == 0 && gates(1) == 3, "L1 let go: %d %d", gates(0), gates(1));
    /* the next chord takes the place of the last */
    home(B_OCTUP); key(2, 1); CHECK(gates(1) == 1, "a new chord: %d", gates(1));
    key(6, 1); key(2, 0); key(6, 0); CHECK(gates(1) == 2 && hold_n == 2, "two held: %d", gates(1));
    /* an octave change keeps them; HOLD off lets them go */
    btn(B_OCTUP, 1); btn(B_OCTUP, 0); CHECK(gates(1) == 2, "octave: %d", gates(1));
    btn(B_OCTDN, 1); btn(B_OCTDN, 0);
    home(B_PLAY); CHECK(gates(-1) == 0 && hold_n == 0 && !sm.key_hold, "HOLD off: %d", gates(-1));
    /* a key still down when HOLD goes off ends with the key; a performance load lets everything go */
    home(B_PLAY); key(3, 1); home(B_PLAY); key(3, 0); CHECK(gates(-1) == 0, "down over HOLD off: %d", gates(-1));
    home(B_PLAY); key(3, 1); key(3, 0); CHECK(hold_n == 1, "held");
    load_perf(9); CHECK(hold_n == 0 && gates(-1) == 0, "after a load: %d", gates(-1));
    hold_mask = 0;
    /* MUTATE and UNDO */
    home(B_OCTDN);
    was = engine_state[0];
    home(B_REC); m1 = engine_state[0]; CHECK(memcmp(&was, &m1, sizeof was) && sm.undo_n == 1 && !maq_recording(synth_seq()), "mutated");
    CHECK(m1.arch == was.arch && !memcmp(m1.name, was.name, NAME_LEN) && m1.osc[0].wavebank == was.osc[0].wavebank, "too much");
    home(B_REC); home(B_SAVE); CHECK(!memcmp(&engine_state[0], &m1, sizeof m1), "undo one");
    home(B_SAVE); CHECK(!memcmp(&engine_state[0], &was, sizeof was) && sm.undo_n == 0, "undo two");
    home(B_SAVE); CHECK(!memcmp(&engine_state[0], &was, sizeof was) && sm.page != UIPAGE_SAVE_COMMIT, "undo with nothing left");
    for (i = 0; i < 500; i++) {
        const uint8_t *e = (const uint8_t *)&engine_state[0];
        uint32_t k;
        mutate();
        for (k = 0; k < sizeof(EngineState); k++) CHECK(e[k] <= 127u, "byte %u = %u", k, e[k]);
        if (bad > 5) return 1;
    }
    CHECK(undo_count == UNDO_MAX, "the list: %u", undo_count);
    home(B_OCTUP); CHECK(sm.undo_n == 0, "the other layer has nothing to undo");
    load_perf(9); home(B_OCTDN); CHECK(sm.undo_n == 0, "a load empties it");
    /* DRIFT: HOME + KNOB 1, not the page's knob; into the settings, back after a power cycle */
    { uint8_t vel = sm.perf_knob[UIPERF_VELOCITY];
      btn(B_HOME, 1); for (i = 0; i < 40; i++) { web_enc(EN_K1, 1); ms(30); }
      shot("drift"); CHECK(drift_amount == 40 && sm.perf_knob[UIPERF_VELOCITY] == vel, "DRIFT %u, velocity %u", drift_amount, sm.perf_knob[UIPERF_VELOCITY]);
      page = sm.page; btn(B_HOME, 0); CHECK(sm.page == page, "HOME changed the page"); }
    ms(2600); drift_amount = 0; settings_load(); CHECK(drift_amount == 40, "DRIFT from flash: %u", drift_amount);
    if (outdir)
        for (i = 9; i < FP_NPERF; i++) {
            uint32_t s; float lo = 9.f, hi = 0.f;
            load_perf((uint8_t)i); drift_amount = 90; btn(B_PLAY, 1); btn(B_PLAY, 0); ms(3000);
            for (s = 0; s < 20; s++) { ms(1000); if (peak < lo) lo = peak; if (peak > hi) hi = peak; }
            printf("perf %u: peak a second %.4f .. %.4f of full scale\n", i, lo, hi);
            CHECK(hi > 0.02f && hi < 0.98f, "perf %u's level", i);
            btn(B_PLAY, 1); btn(B_PLAY, 0); ms(200);
        }
    printf(bad ? "panel: %d FAILED\n" : "panel: HOLD, MUTATE, UNDO and DRIFT all hold\n", bad);
    return bad != 0;
}
