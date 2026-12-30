/* SPDX-License-Identifier: GPL-3.0-only */
/* UNDERTOW: the start-up screen. A black sun over black water, its rim the only light, its reflection pulled apart by
 * the swell. In the GLOBAL > THEME's colours. The picture is this firmware's own: Carnac OS's name and its standing
 * stones identify OrbVorgis's firmware, not a modified one (LICENSING.md). The palette, the themes' colours, the
 * dithering and the runes below are Carnac OS's src/carnac_splash.c (OrbVorgis), which this file replaces.
 *
 * A 120 x 120 grid of 2 x 2 screen pixels, drawn in two bands. A unity-build fragment: #include it after
 * ui_seq_draw.c. It only draws: no state kept between calls.
 *
 *   undertow_splash(version, theme)   version small at the foot
 *   sp_notice                         set (two lines) before the call: they stand on the water instead of the reflection
 *                                     (the firmware without its waves) */

#define SP_A 120                     /* the art grid: SP_A x SP_A pixels of 2 x 2 */
#define SP_BAND 120                  /* screen rows a band */

static int32_t sp_y0;                /* the band being drawn: its first screen row */
static const uint16_t *sp_col;       /* the palette being drawn in, RGB565 (sp_theme's) */
static const char *sp_notice[2];     /* set: the empty field and these two lines (at most 20 runes each) */

/* ----------------------------------------------------------- palette --- */
enum {
    P_NIGHT, P_INDIGO, P_PURPLE, P_MAUVE, P_EMBER, P_GLOW, P_STAR, P_MOON, P_MOONDK, P_FOG, P_FOGDK, P_TREE, P_FIELD,
    P_FIELDDK, P_GRASS, P_OUTLINE, P_SHADOW, P_MID, P_LIT, P_HILITE, P_LICHEN, P_LICHENLT, P_TXTTOP, P_TXTMID, P_TXTLOW,
    P_GRASSLT, P_COUNT
};
/* the synth's orange on black (ui_seq_draw.c SQ_PAL, ORANGE), as a ramp: nothing but black, browns and oranges */
static const uint8_t SP_PAL[P_COUNT][3] = {
    {10, 5, 0}, {26, 12, 0}, {54, 26, 2}, {100, 46, 6}, {176, 80, 10}, {255, 160, 50}, {255, 200, 110},     /* sky */
    {255, 222, 160}, {80, 38, 6}, {140, 66, 14}, {86, 40, 6}, {22, 10, 0}, {60, 30, 3}, {34, 16, 1},       /* sun, mist */
    {86, 44, 6}, {8, 4, 0}, {34, 15, 1}, {104, 50, 8}, {184, 92, 18}, {244, 146, 50}, {140, 72, 16},        /* field, stone */
    {255, 190, 100}, {255, 214, 150}, {255, 140, 30}, {178, 98, 21}, {150, 80, 14},                         /* title, grass */
};

static int32_t sp_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the THEME's splash: each SP_PAL colour sits, by its brightness, between two of ORANGE's page tones (ui_seq_draw.c
 * SQ_PAL: black, SURF, DIM, MID, THEME, TEXT, ACCENT, and ACCENT half way to white) and takes the same place between
 * the theme's own: ORANGE's levels in another hue, as the page palettes are made. FIRE's run ember to flame, GRANITE's
 * grey. ORANGE itself is SP_PAL as drawn. */
static const uint8_t SP_STOP[] = {SQC_BG, SQC_SURF, SQC_DIM, SQC_MID, SQC_THEME, SQC_TEXT, SQC_ACCENT, SQC_ACCENT};
#define SP_NSTOP ((int32_t)sizeof SP_STOP)

static void sp_stop(uint32_t pal, int32_t i, int32_t c[3])
{
    uint32_t v = SQ_PAL[pal][SP_STOP[i]];
    c[0] = (int32_t)((v >> 11) * 255u / 31u);
    c[1] = (int32_t)(((v >> 5) & 63u) * 255u / 63u);
    c[2] = (int32_t)((v & 31u) * 255u / 31u);
    if (i == SP_NSTOP - 1)                                                          /* the pale one: ACCENT to white */
        c[0] = (c[0] + 255) / 2, c[1] = (c[1] + 255) / 2, c[2] = (c[2] + 255) / 2;
}

static int32_t sp_lum(const int32_t c[3]) { return (77 * c[0] + 150 * c[1] + 29 * c[2]) >> 8; }

static uint16_t sp_565(const int32_t c[3])
{
    return (uint16_t)(((uint32_t)(c[0] >> 3) << 11) | ((uint32_t)(c[1] >> 2) << 5) | (uint32_t)(c[2] >> 3));
}

static void sp_theme(uint32_t theme, uint16_t out[P_COUNT])
{
    uint32_t pal = seq_theme_pal(theme), p;
    for (p = 0; p < P_COUNT; p++) {
        int32_t c[3] = {SP_PAL[p][0], SP_PAL[p][1], SP_PAL[p][2]}, a[3], b[3], la, lb, l = sp_lum(c), i, k;
        if (pal != SQPAL_ORANGE) {
            for (i = 1; i < SP_NSTOP - 1; i++) {                                   /* ORANGE's stops it falls between */
                sp_stop(SQPAL_ORANGE, i, a);
                if (sp_lum(a) >= l)
                    break;
            }
            sp_stop(SQPAL_ORANGE, i - 1, a);
            sp_stop(SQPAL_ORANGE, i, b);
            la = sp_lum(a);
            lb = sp_lum(b);
            l = lb > la ? sp_clamp((l - la) * 256 / (lb - la), 0, 256) : 256;
            sp_stop(pal, i - 1, a);
            sp_stop(pal, i, b);
            for (k = 0; k < 3; k++)
                c[k] = a[k] + (b[k] - a[k]) * l / 256;
        }
        out[p] = sp_565(c);
    }
}

static const uint8_t SP_BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static uint32_t sp_hash(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0xC2B2AE3Du;
    h ^= h >> 13;
    return h;
}


/* a .. b by t256 (0..256), ordered-dithered at art pixel (x, y) */
static uint32_t sp_dith(uint32_t a, uint32_t b, int32_t t256, int32_t x, int32_t y)
{
    return (uint32_t)(sp_clamp(t256, 0, 256) >> 4) > SP_BAYER[y & 3][x & 3] ? b : a;
}

/* one art pixel: a 2 x 2 block, clipped to the band by cv_pset */
static void sp_px(int32_t x, int32_t y, uint32_t p)
{
    uint16_t v = sp_col[p < P_COUNT ? p : P_NIGHT];
    int32_t sy = 2 * y - sp_y0;
    if ((uint32_t)x >= SP_A || sy < -1 || sy >= SP_BAND)
        return;
    cv_pset(2 * x, sy, v);
    cv_pset(2 * x + 1, sy, v);
    cv_pset(2 * x, sy + 1, v);
    cv_pset(2 * x + 1, sy + 1, v);
}

/* --------------------------------------------------- sun and water --- */
#define SP_CX 60
#define SP_CY 56                     /* the sun's centre */
#define SP_R 20
#define SP_SEA 82                    /* the water's first row */

static uint32_t sp_black_sun(int32_t x, int32_t y)
{
    int32_t dx = x - SP_CX, dy = y - SP_CY, d = dx * dx + dy * dy, t;
    if (d < SP_R * SP_R)
        return P_NIGHT;
    if (d < (SP_R + 1) * (SP_R + 1))
        return P_MOON;
    t = d - SP_R * SP_R;                                                            /* 0 at the rim */
    if (t < 160) return sp_dith(P_GLOW, P_EMBER, t * 256 / 160, x, y);
    if (t < 520) return sp_dith(P_EMBER, P_MAUVE, (t - 160) * 256 / 360, x, y);
    if (t < 1300) return sp_dith(P_MAUVE, P_PURPLE, (t - 520) * 256 / 780, x, y);
    if (t < 3000) return sp_dith(P_PURPLE, P_INDIGO, (t - 1300) * 256 / 1700, x, y);
    if ((sp_hash((uint32_t)x, (uint32_t)y) & 255u) == 7u)
        return P_MAUVE;                                                             /* a few stars */
    return sp_dith(P_INDIGO, P_NIGHT, (t - 3000) / 12, x, y);
}

static uint32_t sp_water(int32_t x, int32_t y)
{
    int32_t r = y - SP_SEA, dx = x - SP_CX, w, k;
    uint32_t h = sp_hash((uint32_t)y, 77u);
    if (r == 0)
        return P_OUTLINE;
    dx += (int32_t)(h % 9u) - 4;                                                    /* each row dragged its own way */
    if (dx < 0) dx = -dx;
    w = 22 - r / 3 + (int32_t)((h >> 8) % 7u) - 3;
    k = (int32_t)(sp_hash((uint32_t)(x + (int32_t)(h & 15u)) >> 2, (uint32_t)y) & 15u);
    if (!sp_notice[0] && (h >> 12) % 3u != 0u && dx < w && k > 3 + r / 5)
        return sp_dith(P_GLOW, P_MAUVE, dx * 200 / w + r * 5, x, y);
    return k == 0 ? P_FIELD : k < 3 ? P_FIELDDK : P_NIGHT;                          /* the swell */
}

/* ------------------------------------------------------------- title --- */
/* s in the rune face, a rune pixel = scale x scale art pixels: a dark outline and a drop, then the ember fill */
static void sp_runes(int32_t x, int32_t y, const char *s, int32_t scale, int32_t track, uint32_t a, uint32_t b,
                     uint32_t c)
{
    int32_t pass, i, j, u, k, x0, h = SQ_RUNE_H * scale;
    for (pass = 0; pass < 2; pass++)
        for (x0 = x, i = 0; s[i]; i++, x0 += (SQ_RUNE_W + 1 + track) * scale) {
            const uint8_t *g = sq_rune_glyph(s[i]);
            for (j = 0; j < SQ_RUNE_H; j++)
                for (u = 0; u < SQ_RUNE_W; u++) {
                    if (!((g[j] >> (SQ_RUNE_W - 1 - u)) & 1u))
                        continue;
                    for (k = 0; k < scale * scale; k++) {
                        int32_t px = x0 + u * scale + k % scale, py = y + j * scale + k / scale, t;
                        if (pass == 0) {
                            sp_px(px - 1, py, P_OUTLINE);
                            sp_px(px + 1, py, P_OUTLINE);
                            sp_px(px, py - 1, P_OUTLINE);
                            sp_px(px + 1, py + 1, P_OUTLINE);
                            sp_px(px, py + 1, P_OUTLINE);
                            continue;
                        }
                        t = (py - y) * 256 / h;
                        sp_px(px, py, t < 128 ? sp_dith(a, b, t * 2, px, py) : sp_dith(b, c, (t - 128) * 2, px, py));
                    }
                }
        }
}

static int32_t sp_runes_w(const char *s, int32_t scale, int32_t track)
{
    int32_t n = 0;
    while (s[n])
        n++;
    return n ? (n * (SQ_RUNE_W + 1 + track) - 1 - track) * scale : 0;
}

static void undertow_splash(const char *version, uint32_t theme)
{
    int32_t band, x, y, k;
    uint16_t col[P_COUNT];
    sp_theme(theme, col);
    sp_col = col;
    for (band = 0; band < 2 * SP_A; band += SP_BAND) {
        sp_y0 = band;
        cv_begin(240, SP_BAND, 0);
        for (y = band / 2; y < (band + SP_BAND) / 2; y++)
            for (x = 0; x < SP_A; x++)
                sp_px(x, y, y < SP_SEA ? sp_black_sun(x, y) : sp_water(x, y));
        sp_runes((SP_A - sp_runes_w("UNDERTOW", 2, 0)) / 2, 6, "UNDERTOW", 2, 0, P_TXTTOP, P_TXTMID, P_TXTLOW);
        if (sp_notice[0])
            for (k = 0; k < 2; k++)
                sp_runes((SP_A - sp_runes_w(sp_notice[k], 1, 0)) / 2, 86 + 11 * k, sp_notice[k], 1, 0, P_TXTTOP,
                         P_TXTMID, k ? P_TXTMID : P_TXTLOW);
        if (version)                                                                /* the foot: version, origin */
            sp_runes(3, SP_A - 11, version, 1, 0, P_TXTTOP, P_TXTMID, P_TXTMID);
        sp_runes(SP_A - 3 - sp_runes_w("FROM CARNAC OS", 1, 0), SP_A - 11, "FROM CARNAC OS", 1, 0, P_TXTTOP, P_TXTMID,
                 P_TXTMID);
        cv_blit(0, (uint32_t)band);
    }
    sp_col = 0;
}
