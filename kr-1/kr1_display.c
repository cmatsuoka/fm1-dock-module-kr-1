/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>

#include "hb_module.h"
#include "kr1_assets.h"
#include "kr1_display.h"
#include "kr1_font.h"
#include "kr_logo.h"
#include "kr_notes.h"

#define KR1_SPLASH_MS 1000u

#define C_PANEL      HB_RGB(54, 55, 47)
#define C_PANEL_DARK HB_RGB(44, 45, 39)
#define C_PRINT      HB_RGB(231, 223, 199)
#define C_DIM        HB_RGB(184, 176, 154)
#define C_ROW_A      HB_RGB(239, 192, 124)
#define C_ROW_B      HB_RGB(240, 236, 223)
#define C_ROW_C      HB_RGB(154, 201, 122)
#define C_A          HB_RGB(227, 106, 0)
#define C_B          HB_RGB(214, 200, 160)
#define C_C          HB_RGB(63, 155, 24)
#define C_RED        HB_RGB(255, 69, 41)
#define C_BTN        HB_RGB(184, 177, 161)
#define C_KEY        HB_RGB(27, 27, 24)
#define C_KEY_EDGE   HB_RGB(70, 70, 64)
#define C_KEY_HOLE   HB_RGB(13, 13, 12)
#define C_KEY_SHADOW HB_RGB(6, 7, 6)
#define C_LAMP       HB_RGB(107, 95, 79)
#define C_INTRO_BG   HB_RGB(42, 43, 37)
#define C_ORANGE     HB_RGB(227, 106, 0)
#define C_HILITE     HB_RGB(58, 59, 51)

#define KEY_SIZE 20
#define KEY_GAP  4
#define KEY_X    4
#define KEY_YU   114
#define KEY_YL   138

static const hb_host_t *H;

static uint32_t splash_started, splash_done, splash_t0;
static uint32_t have_drawn;
static uint32_t c_view;                         /* 0 idle, 1 detail, 2 presets, 3 focus, 4 menu */
static uint32_t c_group, c_var, c_running, c_beat, c_tempo, c_swing, c_mode, c_lamps;
static uint32_t c_ext;
static uint32_t c_menu_sel, c_midi_on, c_midi_sync, c_midi_ch;
static uint32_t c_detail_group, c_presets_index;
static uint32_t c_page, c_fx_mode, c_save_notice;
static uint32_t c_gv0, c_gv1, c_gv2, c_gv3, c_gv4, c_gv5;
static uint32_t c_gp0, c_gp1, c_gp2, c_gp3, c_gp4, c_gp5;

static uint16_t logo_ram[KR_LOGO_W * KR_LOGO_H];
static uint32_t logo_w, logo_h, logo_ready;

#ifdef KR1_TEST
int kr1_test_logo_missing;
#endif

static const char *const GROUP_NAME[16][3] = {
    { "WALTZ", "JAZZ WALTZ", "ROCK WALTZ" },
    { "BALLAD 1", "BALLAD 2", "BALLAD 3" },
    { "5/4 BEAT 1", "5/4 BEAT 2", "5/4 BEAT 3" },
    { "MAMBO", "RUMBA", "BEGUINE" },
    { "POPS 1", "POPS 2", "POPS 3" },
    { "ROCK 4", "ROCK 5", "ROCK 6" },
    { "ROCK 10", "ROCK 11", "ROCK 12" },
    { "DISCO 4", "DISCO 5", "DISCO 6" },
    { "FOXTROT", "SHUFFLE", "MARCH" },
    { "SWING 1", "SWING 2", "SWING 3" },
    { "BOSSA NOVA 1", "BOSSA NOVA 2", "BOSSA NOVA 3" },
    { "CHA CHA", "SAMBA", "AFRO" },
    { "ENKA", "TANGO", "HABANERA" },
    { "ROCK 1", "ROCK 2", "ROCK 3" },
    { "ROCK 7", "ROCK 8", "ROCK 9" },
    { "DISCO 1", "DISCO 2", "DISCO 3" }
};

/* The six panel volume groups, as the front panel faders are labelled. */
static const char *const VOL_GROUP_NAME[6] = {
    "BASS DRUM", "SNARE", "CYMBAL", "HI-HAT", "TOM / CONGA", "RIM / CLAVES"
};

static uint32_t s_len(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static void s_copy(char *d, const char *s)
{
    while ((*d++ = *s++) != 0)
        ;
}

static void s_add(char *d, const char *s)
{
    while (*d)
        d++;
    s_copy(d, s);
}

static void s_uint(char *d, uint32_t v)
{
    char t[4];
    uint32_t n = 0, i;
    if (v >= 100u)
        t[n++] = (char)('0' + v / 100u % 10u);
    if (v >= 10u)
        t[n++] = (char)('0' + v / 10u % 10u);
    t[n++] = (char)('0' + v % 10u);
    for (i = 0; i < n; i++)
        d[i] = t[i];
    d[n] = 0;
}

static void s_fixed2(char *d, uint32_t q16)
{
    uint32_t h = (q16 * 100u + 32768u) >> 16;
    char t[8];
    uint32_t n = 0;
    if (h >= 1000u)
        t[n++] = (char)('0' + h / 1000u % 10u);
    if (h >= 100u)
        t[n++] = (char)('0' + h / 100u % 10u);
    t[n++] = '.';
    t[n++] = (char)('0' + h / 10u % 10u);
    t[n++] = (char)('0' + h % 10u);
    t[n] = 0;
    s_copy(d, t);
}

static void text_strip(int32_t x, int32_t y, int32_t w, uint32_t big,
                       const char *s, uint16_t fg, uint16_t bg, uint32_t align)
{
    int32_t tw = H->text_w(big, s), tx = 0;
    if (align == 1u)
        tx = (w - tw) / 2;
    else if (align == 2u)
        tx = w - tw;
    if (tx < 0)
        tx = 0;
    H->cv_begin(w, big ? 32 : 16, bg);
    H->cv_text(tx, 0, big, s, fg);
    H->cv_blit(x, y);
}

static void text_strip_bold(int32_t x, int32_t y, int32_t w, uint32_t big,
                            const char *s, uint16_t fg, uint16_t bg,
                            uint32_t align)
{
    int32_t tw = H->text_w(big, s) + 1, tx = 0;
    if (align == 1u)
        tx = (w - tw) / 2;
    else if (align == 2u)
        tx = w - tw;
    if (tx < 0)
        tx = 0;
    H->cv_begin(w, big ? 32 : 16, bg);
    H->cv_text(tx, 0, big, s, fg);
    H->cv_text(tx + 1, 0, big, s, fg);
    H->cv_blit(x, y);
}

/* Real bold for captions: the same text twice, one pixel apart on each axis. */
static void text_strip_heavy(int32_t x, int32_t y, int32_t w, const char *s,
                             uint16_t fg, uint16_t bg, uint32_t align)
{
    int32_t tw = H->text_w(0, s) + 1, tx = 0;
    if (align == 1u)
        tx = (w - tw) / 2;
    else if (align == 2u)
        tx = w - tw;
    if (tx < 0)
        tx = 0;
    H->cv_begin(w, 16, bg);
    H->cv_text(tx, 0, 0, s, fg);
    H->cv_text(tx + 1, 0, 0, s, fg);
    H->cv_text(tx, 1, 0, s, fg);
    H->cv_text(tx + 1, 1, 0, s, fg);
    H->cv_blit(x, y);
}

static int32_t font_text_w(const kr1_font_t *f, const char *s)
{
    int32_t w = 0;
    while (*s) {
        uint32_t ch = (uint8_t)*s++;
        if (ch < f->first || ch > f->last)
            ch = (uint32_t)'?';
        w += (int32_t)f->adv[ch - f->first];
    }
    return w;
}

static void font_glyphs(int32_t x, int32_t y, const kr1_font_t *f,
                        const char *s, uint16_t fg)
{
    while (*s) {
        uint32_t ch = (uint8_t)*s++;
        uint32_t row;
        const uint8_t *g;
        if (ch < f->first || ch > f->last)
            ch = (uint32_t)'?';
        g = f->data + f->off[ch - f->first];
        for (row = 0; row < f->h; row++) {
            uint32_t col;
            for (col = 0; col < f->w; col++) {
                if (g[row * f->bpr + (col >> 3)] & (0x80u >> (col & 7u)))
                    H->cv_pixel(x + (int32_t)col, y + (int32_t)row, fg);
            }
        }
        x += (int32_t)f->adv[ch - f->first];
    }
}

static void font_strip(int32_t x, int32_t y, int32_t w,
                       const kr1_font_t *f, const char *s,
                       uint16_t fg, uint16_t bg, uint32_t align)
{
    int32_t tw = font_text_w(f, s), tx = 0;
    if (align == 1u)
        tx = (w - tw) / 2;
    else if (align == 2u)
        tx = w - tw;
    if (tx < 0)
        tx = 0;
    H->cv_begin(w, (int32_t)f->h, bg);
    font_glyphs(tx, 0, f, s, fg);
    H->cv_blit(x, y);
}

static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r)
            dx++;
        H->fill(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}

/* The disc above, into the current host canvas. H->fill draws to the screen,
 * so the knob art cannot use disc() while it is being composed in a canvas. */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r)
            dx++;
        H->cv_line(cx - dx, cy + dy, cx + dx, cy + dy, c);
    }
}

/* Shadow on the upper rim and highlight on the lower rim of a circular
 * depression; one pixel per row on each side. */
static void rim_arcs(int32_t cx, int32_t cy, int32_t r,
                     uint16_t top, uint16_t bottom)
{
    int32_t dx;
    for (dx = -r; dx <= r; dx++) {
        int32_t y = 0;
        while ((y + 1) * (y + 1) + dx * dx <= r * r)
            y++;
        if (y > 0) {
            H->fill(cx + dx, cy - y, 1, 1, top);
            H->fill(cx + dx, cy + y, 1, 1, bottom);
        }
    }
}

static uint32_t variation_index(uint32_t rhythm)
{
    uint32_t v = rhythm & 0x0Fu;
    if (v == KRYPTON_VARIATION_C)
        return 2u;
    if (v == KRYPTON_VARIATION_B)
        return 1u;
    if (v == KRYPTON_VARIATION_A)
        return 0u;
    return 3u;
}

static uint16_t row_colour(uint32_t vi)
{
    return vi == 0u ? C_ROW_A : vi == 1u ? C_ROW_B : vi == 2u ? C_ROW_C : C_PRINT;
}

static void stage_logo(void)
{
    const uint16_t *p;
    uint32_t w, h, i;

    if (logo_ready)
        return;
#ifdef KR1_TEST
    if (kr1_test_logo_missing)
        return;
#endif
    p = kr1_logo_bitmap(&w, &h);
    if (!p || w == 0u || h == 0u || w * h > sizeof logo_ram / sizeof logo_ram[0])
        return;
    for (i = 0; i < w * h; i++)
        logo_ram[i] = p[i];
    logo_w = w;
    logo_h = h;
    logo_ready = 1u;
}

static void draw_splash(void)
{
    H->fill(0, 0, 240, 240, C_PANEL);
    stage_logo();
    if (logo_ready) {
        H->blit((240 - (int32_t)logo_w) / 2, 42, (int32_t)logo_w,
                (int32_t)logo_h, logo_ram);
    } else {
        text_strip(0, 52, 240, 1, "KR-1", C_PRINT, C_PANEL, 1);
    }
    H->fill(40, 110, 160, 2, C_ORANGE);
    font_strip(0, 120, 240, &kr1_font_display, "KR-1", C_PRINT, C_PANEL, 1);
    font_strip(0, 156, 240, &kr1_font_small_bold, "FOR FM1-DOCK", C_PRINT,
               C_PANEL, 1);
    font_strip(0, 180, 240, &kr1_font_small, "powered by libkrypton 0.3.0",
               C_DIM, C_PANEL, 1);
}

static void draw_beat_lamp(uint32_t i, uint32_t lit)
{
    int32_t x = 24 + (int32_t)i * 27, y = 12;

    /* Clear the cell first: the lit disc is one pixel larger than the dark
     * one, so drawing the dark lamp alone would leave a red ring behind. */
    H->fill(x - 7, y - 7, 14, 14, C_PANEL);
    if (lit)
        disc(x, y, 6, C_RED);
    else
        disc(x, y, 5, C_LAMP);
}

static void draw_beat_lamps(uint32_t running, uint32_t beat)
{
    uint32_t i;

    H->fill(0, 0, 240, 24, C_PANEL);
    for (i = 0; i < 8u; i++)
        draw_beat_lamp(i, running && i == beat);
}

/* Incremental beat-lamp update: on a beat step only the lamp that went dark
 * and the one that lit are touched, so the whole top strip is not flashed
 * over the slow panel bus. Used from every view whose strip is already on
 * screen (the full paints have redrawn it themselves). */
static void update_beat_lamps(uint32_t running, uint32_t beat)
{
    if (running != c_running) {
        draw_beat_lamps(running, beat);
    } else if (running && beat != c_beat) {
        draw_beat_lamp(c_beat, 0u);
        draw_beat_lamp(beat, 1u);
    }
}

static void draw_name(uint32_t group, uint32_t vi)
{
    char buf[40];
    const char *name = group < 16u ? GROUP_NAME[group][vi < 3u ? vi : 0u]
                                   : "KR-1";
    uint32_t col = row_colour(vi);
    int32_t tw;

    s_copy(buf, name);
    tw = font_text_w(&kr1_font_display, buf);
    H->fill(0, 24, 240, 30, C_PANEL);
    if (tw <= 232) {
        font_strip(0, 27, 240, &kr1_font_display, buf, (uint16_t)col,
                   C_PANEL, 1);
    } else {
        /* Two-line fallback for a name that does not fit one line. */
        char a[40], b[40];
        uint32_t n = s_len(buf), split = n / 2u, i;
        while (split > 0u && buf[split] != ' ')
            split--;
        if (split == 0u)
            split = n / 2u;
        for (i = 0; i < split; i++)
            a[i] = buf[i];
        a[split] = 0;
        for (i = split; buf[i] == ' '; i++)
            ;
        s_copy(b, buf + i);
        text_strip(0, 24, 240, 0, a, (uint16_t)col, C_PANEL, 1);
        text_strip(0, 38, 240, 0, b, (uint16_t)col, C_PANEL, 1);
    }
}

static void draw_status(const kr1_settings_t *s, uint32_t running)
{
    char t[16];
    int32_t x, w;
    uint32_t ext = s->midi_on && s->midi_sync;
    const char *run = running ? "RUN" : "STOP";

    H->cv_begin(240, 16, C_PANEL);
    H->cv_text(8, 0, 0, run, running ? C_RED : C_DIM);
    H->cv_text(9, 0, 0, run, running ? C_RED : C_DIM);

    if (ext) {
        s_copy(t, "EXT");
    } else {
        s_uint(t, s->tempo_bpm);
        s_add(t, " BPM");
    }
    H->cv_text(48, 0, 0, t, C_PRINT);
    H->cv_text(49, 0, 0, t, C_PRINT);

    if (ext) {
        s_copy(t, "SWING 2:1");
    } else {
        s_copy(t, "SWING ");
        s_uint(t + s_len(t), kr1_swing_display_pct(s->swing_pct));
        s_add(t, "%");
    }
    x = 112;
    H->cv_text(x, 0, 0, t, C_DIM);

    s_copy(t, s->swing_mode == KRYPTON_SWING_ALL_RHYTHMS ? "ALL" : "ONLY");
    w = H->text_w(0, t);
    H->cv_text(232 - w, 0, 0, t, C_A);
    H->cv_blit(0, 54);
}

static void draw_save_notice(void)
{
    const int32_t x = 72, y = 71, w = 96, h = 18;

    H->fill(x, y, w, h, C_PANEL_DARK);
    H->fill(x, y, w, 1, C_ROW_C);
    H->fill(x, y + h - 1, w, 1, C_ROW_C);
    H->fill(x, y, 1, h, C_ROW_C);
    H->fill(x + w - 1, y, 1, h, C_ROW_C);
    H->text(x, y + 1, w, 0, "SAVED", C_ROW_C, 1);
}

static void draw_key(int32_t x, int32_t y, uint32_t selected, uint16_t outline)
{
    H->fill(x, y, KEY_SIZE, KEY_SIZE, C_KEY);
    H->fill(x, y, KEY_SIZE, 1, C_KEY_EDGE);
    disc(x + KEY_SIZE / 2, y + KEY_SIZE / 2, 5, C_KEY_HOLE);
    rim_arcs(x + KEY_SIZE / 2, y + KEY_SIZE / 2, 5, C_KEY_SHADOW, C_KEY_EDGE);
    if (selected) {
        H->fill(x - 1, y - 1, KEY_SIZE + 2, 2, outline);
        H->fill(x - 1, y + KEY_SIZE - 1, KEY_SIZE + 2, 2, outline);
        H->fill(x - 1, y, 2, KEY_SIZE, outline);
        H->fill(x + KEY_SIZE - 1, y, 2, KEY_SIZE, outline);
    }
}

static void draw_abc_strip(uint32_t vi, int32_t y)
{
    uint32_t c;
    static const uint16_t BTN[3] = { C_A, C_B, C_C };

    for (c = 0; c < 3u; c++) {
        int32_t x = 200, yy = y + (int32_t)c * 28;
        char t[2];
        H->fill(x, yy, 32, 24, BTN[c]);
        t[0] = (char)('A' + (int32_t)c);
        t[1] = 0;
        text_strip_bold(x, yy + 4, 32, 0, t, C_KEY, BTN[c], 1);
        if (vi == c) {
            H->fill(x - 1, yy - 1, 34, 2, C_PRINT);
            H->fill(x - 1, yy + 23, 34, 2, C_PRINT);
            H->fill(x - 1, yy, 2, 24, C_PRINT);
            H->fill(x + 31, yy, 2, 24, C_PRINT);
        }
    }
}

static void draw_keys(uint32_t group, uint32_t vi)
{
    uint32_t c;
    uint16_t outline = row_colour(vi);

    H->fill(0, 90, 240, 92, C_PANEL);
    for (c = 0; c < 8u; c++) {
        uint32_t gl = c;
        uint32_t gu = 8u + c;
        int32_t x = KEY_X + (int32_t)c * (KEY_SIZE + KEY_GAP);
        draw_key(x, KEY_YU, group == gu, outline);
        draw_key(x, KEY_YL, group == gl, outline);
    }

    H->fill(196, 90, 44, 92, C_PANEL);
    draw_abc_strip(vi, 96);
}

static void play_icon(int32_t x, int32_t y)
{
    int32_t i;
    for (i = 0; i < 14; i++) {
        int32_t w = i <= 7 ? i + 1 : 14 - i;
        H->fill(x, y + i, w, 1, C_KEY);
    }
}

/* The transport row's three state elements, each redrawn on its own so a
 * beat-rate change never repaints the whole strip on the slow panel bus. */
static void draw_start_lamp(uint32_t running)
{
    H->fill(4 + 66, 188 + 22, 10, 10, running ? C_RED : C_KEY);
}

static void draw_intro_fill_lamps(uint32_t lamps)
{
    const int32_t y = 188;

    H->fill(94 + 4, y + 3, 8, 8, C_INTRO_BG);
    H->fill(94 + 50, y + 3, 8, 8, C_INTRO_BG);
    disc(94 + 8, y + 7, 3, lamps & KRYPTON_LAMP_INTRO ? C_RED : C_LAMP);
    disc(94 + 54, y + 7, 3, lamps & KRYPTON_LAMP_FILL_IN ? C_RED : C_LAMP);
}

static void draw_swing_switch(uint32_t mode)
{
    const int32_t x = 162, y = 188;

    H->fill(x + 4, y + 20, 66, 20, C_KEY);
    font_strip(x + 4, y + 24, 33, &kr1_font_small_bold, "ONLY",
               mode == KRYPTON_SWING_ONLY ? C_KEY : C_DIM,
               mode == KRYPTON_SWING_ONLY ? C_A : C_KEY, 1);
    font_strip(x + 37, y + 24, 33, &kr1_font_small_bold, "ALL",
               mode == KRYPTON_SWING_ALL_RHYTHMS ? C_KEY : C_DIM,
               mode == KRYPTON_SWING_ALL_RHYTHMS ? C_A : C_KEY, 1);
}

static void draw_bottom(uint32_t running, uint32_t mode, uint32_t lamps)
{
    const int32_t y = 188;

    H->fill(0, 184, 240, 56, C_PANEL);

    H->fill(4, y, 84, 44, C_BTN);
    font_strip(4, y + 4, 84, &kr1_font_small_bold, "START/STOP", C_KEY, C_BTN,
               1);
    play_icon(4 + 12, y + 21);
    draw_start_lamp(running);

    H->fill(94, y, 62, 44, C_INTRO_BG);
    font_strip(94, y + 15, 62, &kr1_font_small_bold, "INTRO", C_DIM,
               C_INTRO_BG, 1);
    font_strip(94, y + 29, 62, &kr1_font_small_bold, "FILL IN", C_DIM,
               C_INTRO_BG, 1);
    draw_intro_fill_lamps(lamps);

    H->fill(162, y, 74, 44, C_INTRO_BG);
    font_strip(162, y + 2, 74, &kr1_font_small_bold, "SWING", C_DIM,
               C_INTRO_BG, 1);
    draw_swing_switch(mode);
}

static void update_bottom(uint32_t running, uint32_t mode, uint32_t lamps)
{
    if (running != c_running)
        draw_start_lamp(running);
    if (lamps != c_lamps)
        draw_intro_fill_lamps(lamps);
    if (mode != c_mode)
        draw_swing_switch(mode);
}

/* The mixer pages replace the rhythm-key bed with the page/mode header and
 * the three knob values; the name, status line and beat lamps stay above. */
static void draw_mixer(const kr1_settings_t *s, uint32_t page)
{
    uint32_t base = page == 2u ? 3u : 0u;
    uint32_t i;

    char hdr[32];

    H->fill(0, 90, 240, 92, C_PANEL);
    s_copy(hdr, "VOL ");
    s_uint(hdr + 4, page);
    s_add(hdr, s->fx_mode == 1u ? " - INSTRUMENTS PAN"
                               : " - INSTRUMENTS VOLUME");
    text_strip_heavy(0, 94, 240, hdr, C_ROW_A, C_PANEL, 1);
    for (i = 0u; i < 3u; i++) {
        uint32_t g = base + i;
        uint32_t pct = s->fx_mode == 1u ? s->group_pan_pct[g]
                                       : s->group_vol_pct[g];
        int32_t x = 2 + (int32_t)i * 79;
        char v[8];
        int32_t vw;

        H->fill(x, 116, 77, 60, C_PANEL_DARK);
        font_strip(x, 120, 77, &kr1_font_small, VOL_GROUP_NAME[g], C_DIM,
                   C_PANEL_DARK, 1);
        if (s->fx_mode == 1u) {
            if (pct == 50u) {
                s_copy(v, "C");
            } else {
                v[0] = pct < 50u ? 'L' : 'R';
                s_uint(v + 1, pct < 50u ? 50u - pct : pct - 50u);
            }
        } else {
            s_uint(v, pct);
            s_add(v, "%");
        }
        vw = font_text_w(&kr1_font_display, v);
        font_strip(x + (77 - vw) / 2, 134, vw, &kr1_font_display, v, C_PRINT,
                   C_PANEL_DARK, 0);
        H->fill(x + 4, 166, 65, 3, C_KEY);
        H->fill(x + 4, 166, (int32_t)(65u * pct / 100u), 3, C_ROW_A);
    }
}

static void draw_idle_full(const kr1_settings_t *s, uint32_t page, uint32_t group,
                           uint32_t vi, uint32_t running, uint32_t beat,
                           uint32_t lamps)
{
    H->fill(0, 0, 240, 240, C_PANEL);
    draw_beat_lamps(running, beat);
    draw_name(group, vi);
    draw_status(s, running);
    if (page != 0u)
        draw_mixer(s, page);
    else
        draw_keys(group, vi);
    draw_bottom(running, s->swing_mode, lamps);
}

static void draw_idle(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      uint32_t page, uint32_t full)
{
    uint32_t group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    uint32_t vi = variation_index(s->rhythm);
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;
    uint32_t tempo = s->tempo_bpm;
    uint32_t swing = s->swing_pct;
    uint32_t mode = s->swing_mode;
    uint32_t ext = (s->midi_on && s->midi_sync) ? 1u : 0u;
    uint32_t lamps = snap->lamps;

    if (full || !have_drawn || c_view != 0u) {
        draw_idle_full(s, page, group, vi, running, beat, lamps);
        have_drawn = 1u;
    } else {
        update_beat_lamps(running, beat);
        if (group != c_group || vi != c_var) {
            draw_name(group, vi);
            if (page == 0u)
                draw_keys(group, vi);
        }
        if (running != c_running || tempo != c_tempo ||
            swing != c_swing || mode != c_mode || ext != c_ext)
            draw_status(s, running);
        if (page != c_page || s->fx_mode != c_fx_mode ||
            s->group_vol_pct[0] != c_gv0 || s->group_vol_pct[1] != c_gv1 ||
            s->group_vol_pct[2] != c_gv2 || s->group_vol_pct[3] != c_gv3 ||
            s->group_vol_pct[4] != c_gv4 || s->group_vol_pct[5] != c_gv5 ||
            s->group_pan_pct[0] != c_gp0 || s->group_pan_pct[1] != c_gp1 ||
            s->group_pan_pct[2] != c_gp2 || s->group_pan_pct[3] != c_gp3 ||
            s->group_pan_pct[4] != c_gp4 || s->group_pan_pct[5] != c_gp5) {
            if (page != 0u)
                draw_mixer(s, page);
            else
                draw_keys(group, vi);
        }
        update_bottom(running, mode, lamps);
    }

    c_view = 0u;
    c_group = group;
    c_var = vi;
    c_running = running;
    c_beat = beat;
    c_tempo = tempo;
    c_swing = swing;
    c_ext = ext;
    c_page = page;
    c_fx_mode = s->fx_mode;
    c_gv0 = s->group_vol_pct[0];
    c_gv1 = s->group_vol_pct[1];
    c_gv2 = s->group_vol_pct[2];
    c_gv3 = s->group_vol_pct[3];
    c_gv4 = s->group_vol_pct[4];
    c_gv5 = s->group_vol_pct[5];
    c_gp0 = s->group_pan_pct[0];
    c_gp1 = s->group_pan_pct[1];
    c_gp2 = s->group_pan_pct[2];
    c_gp3 = s->group_pan_pct[3];
    c_gp4 = s->group_pan_pct[4];
    c_gp5 = s->group_pan_pct[5];
    c_mode = mode;
    c_lamps = lamps;
}

/* ---- key detail view ---------------------------------------------------- */

static void draw_big_key(int32_t x, int32_t y, int32_t w)
{
    int32_t cx = x + w / 2, cy = y + w / 2, r = w * 30 / 100;

    H->fill(x - 2, y - 2, w + 4, w + 4, C_PANEL_DARK);
    H->fill(x, y, w, w, C_KEY);
    H->fill(x - 1, y - 1, w + 2, 1, C_PRINT);
    H->fill(x - 1, y + w, w + 2, 1, C_PRINT);
    H->fill(x - 1, y, 1, w, C_PRINT);
    H->fill(x + w, y, 1, w, C_PRINT);
    H->fill(x + 5, y + 3, w - 10, 1, C_KEY_EDGE);
    disc(cx, cy, r, C_KEY_HOLE);
    rim_arcs(cx, cy, r, C_KEY_SHADOW, C_KEY_EDGE);
}

static void draw_detail_art(uint32_t group, uint32_t vi)
{
    static const int32_t UPPER_ROWS[3] = { 82, 102, 122 };
    static const int32_t LOWER_ROWS[3] = { 162, 182, 202 };
    const int32_t *rows = group >= 8u ? UPPER_ROWS : LOWER_ROWS;
    int32_t key_y = group >= 8u ? 154 : 88;
    int32_t bracket_y = group >= 8u ? 142 : 154;
    int32_t i;

    /* Printed bracket art, with a gap between the key and the bracket. */
    H->fill(44, bracket_y, 141, 1, C_DIM);
    if (group >= 8u) {
        H->fill(44, bracket_y - 4, 1, 4, C_DIM);
        H->fill(184, bracket_y - 4, 1, 4, C_DIM);
        H->fill(120, bracket_y, 1, key_y - bracket_y, C_DIM);
    } else {
        H->fill(44, bracket_y, 1, 4, C_DIM);
        H->fill(184, bracket_y, 1, 4, C_DIM);
        H->fill(120, key_y + 56, 1, bracket_y - (key_y + 56), C_DIM);
    }

    draw_big_key(92, key_y, 56);
    draw_abc_strip(vi, 116);

    for (i = 0; i < 3; i++) {
        int32_t yy = rows[i];
        int on = ((int32_t)vi == i);
        uint16_t bg = on ? C_HILITE : C_PANEL;
        uint16_t col = row_colour((uint32_t)i);
        char letter[2];
        letter[0] = (char)('A' + i);
        letter[1] = 0;
        if (on) {
            H->fill(40, yy - 2, 148, 20, C_HILITE);
            H->fill(40, yy - 2, 148, 1, C_PRINT);
            H->fill(40, yy + 17, 148, 1, C_PRINT);
            H->fill(40, yy - 2, 1, 20, C_PRINT);
            H->fill(187, yy - 2, 1, 20, C_PRINT);
        }
        text_strip_bold(44, yy, 14, 0, letter, col, bg, 0);
        text_strip(60, yy, 128, 0, GROUP_NAME[group][i], col, bg, 0);
    }
}

static void draw_detail(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                        uint32_t page, uint32_t detail_group, uint32_t full)
{
    uint32_t group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    uint32_t vi = variation_index(s->rhythm);
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;
    uint32_t tempo = s->tempo_bpm;
    uint32_t swing = s->swing_pct;
    uint32_t mode = s->swing_mode;
    uint32_t ext = (s->midi_on && s->midi_sync) ? 1u : 0u;

    if (detail_group > 15u)
        detail_group = 0u;

    if (full || !have_drawn || c_view != 1u ||
        detail_group != c_detail_group || group != c_group ||
        vi != c_var || running != c_running || tempo != c_tempo ||
        swing != c_swing || mode != c_mode || ext != c_ext) {
        H->fill(0, 0, 240, 240, C_PANEL);
        draw_beat_lamps(running, beat);
        draw_name(group, vi);
        draw_status(s, running);
        draw_detail_art(detail_group, vi);
        have_drawn = 1u;
    } else {
        update_beat_lamps(running, beat);
    }

    c_view = 1u;
    c_detail_group = detail_group;
    c_group = group;
    c_var = vi;
    c_running = running;
    c_beat = beat;
    c_tempo = tempo;
    c_swing = swing;
    c_ext = ext;
    c_page = page;
    c_fx_mode = s->fx_mode;
    c_gv0 = s->group_vol_pct[0];
    c_gv1 = s->group_vol_pct[1];
    c_gv2 = s->group_vol_pct[2];
    c_gv3 = s->group_vol_pct[3];
    c_gv4 = s->group_vol_pct[4];
    c_gv5 = s->group_vol_pct[5];
    c_gp0 = s->group_pan_pct[0];
    c_gp1 = s->group_pan_pct[1];
    c_gp2 = s->group_pan_pct[2];
    c_gp3 = s->group_pan_pct[3];
    c_gp4 = s->group_pan_pct[4];
    c_gp5 = s->group_pan_pct[5];
    c_mode = mode;
}

/* ---- PRESETS browse overlay --------------------------------------------- */

static int32_t presets_start(uint32_t index)
{
    int32_t start = (int32_t)index - 2;

    if (start < 0)
        start = 0;
    if (start > 43)
        start = 43;
    return start;
}

static void draw_presets_counter(uint32_t index)
{
    char t[12];

    s_uint(t, index + 1u);
    s_add(t, "/48");
    text_strip(140, 58, 80, 0, t, C_DIM, C_PANEL_DARK, 2);
}

static void draw_presets_row(int32_t pos, uint32_t ri, uint32_t index)
{
    int32_t yy = 84 + pos * 26;
    uint32_t g = ri / 3u;
    uint32_t vii = ri % 3u;
    uint32_t on = ri == index;
    uint16_t col = row_colour(vii);
    uint16_t bg = on ? C_HILITE : C_PANEL_DARK;
    char num[4], letter[2];

    H->fill(20, yy - 2, 200, 19, bg);
    if (on) {
        H->fill(20, yy - 2, 200, 1, C_PRINT);
        H->fill(20, yy + 16, 200, 1, C_PRINT);
        H->fill(20, yy - 2, 1, 19, C_PRINT);
        H->fill(219, yy - 2, 1, 19, C_PRINT);
    }
    s_uint(num, g + 1u);
    letter[0] = (char)('A' + (int32_t)vii);
    letter[1] = 0;
    text_strip(24, yy, 22, 0, num, on ? C_PRINT : C_DIM, bg, 0);
    if (on)
        text_strip_bold(50, yy, 140, 0, GROUP_NAME[g][vii], col, bg, 0);
    else
        text_strip(50, yy, 140, 0, GROUP_NAME[g][vii], col, bg, 0);
    text_strip(196, yy, 20, 0, letter, col, bg, 2);
}

static void draw_presets_overlay(uint32_t index)
{
    int32_t start, i;

    H->fill(10, 54, 220, 174, C_PANEL_DARK);
    H->fill(10, 54, 220, 1, C_ORANGE);
    H->fill(10, 227, 220, 1, C_ORANGE);
    H->fill(10, 54, 1, 174, C_ORANGE);
    H->fill(229, 54, 1, 174, C_ORANGE);

    text_strip_bold(20, 58, 170, 0, "PRESETS", C_ROW_A, C_PANEL_DARK, 1);
    draw_presets_counter(index);

    start = presets_start(index);
    for (i = 0; i < 5; i++)
        draw_presets_row(i, (uint32_t)(start + i), index);
}

static void draw_presets(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                         uint32_t index, uint32_t full)
{
    uint32_t group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    uint32_t vi = variation_index(s->rhythm);
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;

    if (index > 47u)
        index = 47u;

    if (full || !have_drawn || c_view != 2u) {
        H->fill(0, 0, 240, 240, C_PANEL);
        draw_beat_lamps(running, beat);
        draw_name(group, vi);
        draw_presets_overlay(index);
        have_drawn = 1u;
    } else {
        if (group != c_group || vi != c_var)
            draw_name(group, vi);
        update_beat_lamps(running, beat);
        if (index != c_presets_index) {
            int32_t old_start = presets_start(c_presets_index);
            int32_t new_start = presets_start(index);
            int32_t pos;
            for (pos = 0; pos < 5; pos++) {
                int32_t ori = old_start + pos, nri = new_start + pos;
                /* Redraw moved rows and the rows whose highlight flipped. */
                if (ori != nri || ori == (int32_t)c_presets_index ||
                    nri == (int32_t)index)
                    draw_presets_row(pos, (uint32_t)nri, index);
            }
            draw_presets_counter(index);
        }
    }

    c_view = 2u;
    c_presets_index = index;
    c_group = group;
    c_var = vi;
    c_running = running;
    c_beat = beat;
}

/* ---- knob focus view ---------------------------------------------------- */

#define FOCUS_CX 120
#define FOCUS_CY 130                           /* large knob centre, below the status line */
#define FOCUS_CY_SMALL 114                     /* small knob centre */
#define FOCUS_CANVAS_Y 74                      /* the knob art's 96-row canvas */
#define FOCUS_R_LARGE 28
#define FOCUS_R_SMALL 22

static uint32_t c_focus, c_focus_group, c_focus_val, c_focus_raw, c_focus_page,
                c_focus_mode;
static uint16_t note_ram[KR_NOTE_STRAIGHT_W * KR_NOTE_STRAIGHT_H > KR_NOTE_SWUNG_W * KR_NOTE_SWUNG_H
                         ? KR_NOTE_STRAIGHT_W * KR_NOTE_STRAIGHT_H
                         : KR_NOTE_SWUNG_W * KR_NOTE_SWUNG_H];

/* Twelve positions 30 degrees apart from 120 degrees (lower left) around the
 * top to 60 degrees (lower right); the bottommost (90 degrees) is omitted. */
static void tick_pos(int32_t cx, int32_t cy, int32_t r, uint32_t i,
                     int32_t *x, int32_t *y)
{
    static const int16_t COS[11] = {
        -16384, -28378, -32767, -28378, -16384, 0,
        16384, 28378, 32767, 28378, 16384
    };
    static const int16_t SIN[11] = {
        28378, 16384, 0, -16384, -28378, -32768,
        -28378, -16384, 0, 16384, 28378
    };
    if (i > 10u)
        i = 10u;
    *x = cx + (int32_t)((int32_t)COS[i] * r / 32768);
    *y = cy + (int32_t)((int32_t)SIN[i] * r / 32768);
}

static void draw_knob(int32_t cx, int32_t cy, int32_t r, uint32_t pos,
                      uint32_t large)
{
    uint32_t i, first, last;
    int32_t x0, y0, x1, y1;

    first = large ? 1u : 0u;
    last = large ? 9u : 10u;
    for (i = first; i <= last; i++) {
        tick_pos(cx, cy, r + 4, i, &x0, &y0);
        tick_pos(cx, cy, r + 9, i, &x1, &y1);
        H->cv_line(x0, y0, x1, y1, C_DIM);
    }
    cv_disc(cx, cy, r + 2, C_HILITE);
    cv_disc(cx, cy, r, C_KEY_EDGE);
    cv_disc(cx, cy, r - 3, C_KEY);
    cv_disc(cx, cy, large ? 7 : 5, C_HILITE);
    tick_pos(cx, cy, 10, pos, &x0, &y0);
    tick_pos(cx, cy, r - 7, pos, &x1, &y1);
    H->cv_line(x0, y0, x1, y1, C_ROW_A);
    cv_disc(x1, y1, 2, C_PRINT);
}

static void blit_note(uint32_t swung, int32_t x, int32_t y)
{
    uint32_t w, h, i;
    const uint16_t *p = swung ? kr1_note_swung(&w, &h) : kr1_note_straight(&w, &h);

    if (!p || w == 0u || h == 0u ||
        w * h > sizeof note_ram / sizeof note_ram[0])
        return;
    for (i = 0; i < w * h; i++)
        note_ram[i] = p[i];
    H->blit(x - (int32_t)w / 2, y - (int32_t)h / 2, (int32_t)w, (int32_t)h,
            note_ram);
}

/* One scale label per tick position; NULL leaves the position unlabelled.
 * The end positions are labelled even on a large knob, whose end ticks are
 * omitted. */
static const char *focus_label(uint32_t kind, uint32_t group, uint32_t fx,
                               uint32_t i, uint32_t *big)
{
    static const char *const DIGIT[10] = {
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"
    };

    *big = 0u;
    switch (kind) {
    case KR1_FOCUS_TEMPO:
        if (i == 0u) {
            *big = 1u;
            return "SLOW";
        }
        if (i == 10u) {
            *big = 1u;
            return "FAST";
        }
        return DIGIT[i];
    case KR1_FOCUS_MASTER:
        if (i == 0u || i == 10u) {
            *big = 1u;
            return i == 0u ? "MIN" : "MAX";
        }
        return 0;
    case KR1_FOCUS_SWING:
        return 0;                              /* note bitmaps at the ends */
    case KR1_FOCUS_GROUP:
    default:
        if (i == 0u || i == 10u) {
            *big = 1u;
            if (fx == 1u)
                return i == 0u ? "L" : "R";
            return i == 0u ? "0" : "MAX";
        }
        return 0;
    }
}

#ifdef KR1_TEST
const char *kr1_focus_label(uint32_t kind, uint32_t group, uint32_t fx,
                            uint32_t i, uint32_t *big)
{
    return focus_label(kind, group, fx, i, big);
}
#endif

static void draw_focus_labels(uint32_t kind, uint32_t group, uint32_t fx,
                              int32_t cy, uint32_t r)
{
    uint32_t i;

    for (i = 0; i <= 10u; i++) {
        uint32_t big = 0u;
        const char *t = focus_label(kind, group, fx, i, &big);
        int32_t x, y;

        tick_pos(FOCUS_CX, cy, (int32_t)r + 20, i, &x, &y);
        if (t) {
            const kr1_font_t *f = big ? &kr1_font_small_bold : &kr1_font_small;
            int32_t lw = font_text_w(f, t);
            font_strip(x - lw / 2, y - (int32_t)f->h / 2, lw, f, t, C_DIM,
                       C_PANEL, 0);
        } else if (kind == KR1_FOCUS_SWING && (i == 0u || i == 10u)) {
            blit_note(i == 10u, x, y);
        }
    }
}

static void draw_focus_value(uint32_t kind, const kr1_settings_t *s,
                             uint32_t group)
{
    char t[24];
    uint32_t pct;

    if (kind != KR1_FOCUS_GROUP) {
        text_strip_heavy(0, 188, 240, kind == KR1_FOCUS_TEMPO ? "TEMPO"
                                 : kind == KR1_FOCUS_SWING ? "SWING"
                                                          : "MASTER",
                         C_DIM, C_PANEL, 1);
        if (kind == KR1_FOCUS_TEMPO) {
            s_uint(t, s->tempo_bpm);
            s_add(t, " BPM");
        } else if (kind == KR1_FOCUS_SWING) {
            s_uint(t, kr1_swing_display_pct(s->swing_pct));
            s_add(t, "%");
        } else {
            s_fixed2(t, (uint32_t)kr1_master_q16(s->master_pct));
        }
        font_strip(0, 204, 240, &kr1_font_display, t, C_PRINT, C_PANEL, 1);
        return;
    }

    if (group > 5u)
        group = 0u;
    pct = s->fx_mode == 1u ? s->group_pan_pct[group] : s->group_vol_pct[group];
    if (s->fx_mode == 1u) {
        if (pct == 50u) {
            s_copy(t, "CENTER");
        } else {
            t[0] = pct < 50u ? 'L' : 'R';
            s_uint(t + 1, pct < 50u ? 50u - pct : pct - 50u);
        }
    } else {
        s_uint(t, pct);
        s_add(t, "%");
    }
    font_strip(0, 168, 240, &kr1_font_display, t, C_PRINT, C_PANEL, 1);
    text_strip_heavy(0, 192, 240, s->fx_mode == 1u ? "INSTRUMENTS PAN"
                                                  : "INSTRUMENTS VOLUME",
                     C_ROW_A, C_PANEL, 1);
    s_copy(t, VOL_GROUP_NAME[group]);
    s_add(t, s->fx_mode == 1u ? " - PAN" : " - VOLUME");
    text_strip(0, 212, 240, 0, t, C_DIM, C_PANEL, 1);
}

static void draw_focus(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                       uint32_t page, uint32_t kind, uint32_t group,
                       uint32_t full)
{
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;
    uint32_t large = kind != KR1_FOCUS_GROUP;
    int32_t r = large ? FOCUS_R_LARGE : FOCUS_R_SMALL;
    int32_t cy = large ? FOCUS_CY : FOCUS_CY_SMALL;
    uint32_t pos = 0u;
    uint32_t raw = 0u;
    uint32_t pct;

    if (group > 5u)
        group = 0u;
    switch (kind) {
    case KR1_FOCUS_TEMPO: {
        /* The panel's reverse-log taper, close enough for the pointer: ten
         * steps from 38 to 380 BPM, the middle one at 120. */
        static const uint16_t BPM_AT[11] = {
            38u, 48u, 60u, 76u, 95u, 120u, 151u, 190u, 239u, 300u, 380u
        };
        raw = s->tempo_bpm;
        pos = 0u;
        while (pos < 10u && s->tempo_bpm >= BPM_AT[pos + 1u])
            pos++;
        break;
    }
    case KR1_FOCUS_SWING:
        raw = s->swing_pct;
        pos = ((uint32_t)s->swing_pct * 10u + 50u) / 100u;
        break;
    case KR1_FOCUS_MASTER:
        raw = s->master_pct;
        pos = (uint32_t)s->master_pct * 10u / 100u;
        break;
    case KR1_FOCUS_GROUP:
        pct = s->fx_mode == 1u ? s->group_pan_pct[group]
                               : s->group_vol_pct[group];
        raw = pct;
        pos = pct * 10u / 100u;
        break;
    default:
        break;
    }
    if (pos > 10u)
        pos = 10u;

    if (full || !have_drawn || c_view != 3u || kind != c_focus ||
        group != c_focus_group || pos != c_focus_val ||
        page != c_focus_page || s->fx_mode != c_focus_mode ||
        running != c_running) {
        H->fill(0, 0, 240, 240, C_PANEL);
        draw_beat_lamps(running, beat);
        draw_name(((uint32_t)s->rhythm >> 4) & 0x0Fu,
                  variation_index(s->rhythm));
        draw_status(s, running);
        H->cv_begin(240, 96, C_PANEL);
        draw_knob(FOCUS_CX, cy - FOCUS_CANVAS_Y, r, pos, large);
        H->cv_blit(0, FOCUS_CANVAS_Y);
        draw_focus_labels(kind, group, s->fx_mode, cy, (uint32_t)r);
        draw_focus_value(kind, s, group);
        have_drawn = 1u;
    } else {
        update_beat_lamps(running, beat);
        /* pos is quantized, so several detents share a pointer position; the
         * text still changes. Repaint status/value when the raw value moves. */
        if (raw != c_focus_raw) {
            if (kind == KR1_FOCUS_TEMPO || kind == KR1_FOCUS_SWING)
                draw_status(s, running);
            draw_focus_value(kind, s, group);
        }
    }

    c_view = 3u;
    c_focus = kind;
    c_focus_group = group;
    c_focus_val = pos;
    c_focus_raw = raw;
    c_focus_page = page;
    c_focus_mode = s->fx_mode;
    c_group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    c_var = variation_index(s->rhythm);
    c_running = running;
    c_beat = beat;
}

/* ---- GLOBAL / MIDI menu ------------------------------------------------- */

static void draw_menu_row(int32_t y, uint32_t sel, const char *label,
                          const char *value, uint32_t dim)
{
    if (sel) {
        H->fill(20, y - 3, 200, 24, C_HILITE);
        H->fill(20, y - 3, 200, 1, C_PRINT);
        H->fill(20, y + 20, 200, 1, C_PRINT);
        H->fill(20, y - 3, 1, 24, C_PRINT);
        H->fill(219, y - 3, 1, 24, C_PRINT);
    }
    H->text(28, y, 112, 0, label, sel ? C_PRINT : C_DIM, 0);
    H->text(150, y, 70, 0, value, dim ? C_DIM : sel ? C_ROW_A : C_PRINT, 0);
}

static void draw_menu(const kr1_settings_t *s, uint32_t sel, uint32_t full)
{
    char t[4];
    uint32_t ext = s->midi_on && s->midi_sync;
    uint32_t dim = s->midi_on ? 0u : 1u;

    if (!full && have_drawn && c_view == 4u && sel == c_menu_sel &&
        s->midi_on == c_midi_on && s->midi_sync == c_midi_sync &&
        s->midi_ch == c_midi_ch)
        return;

    H->fill(0, 0, 240, 240, C_PANEL);
    H->fill(0, 0, 240, 40, C_PANEL_DARK);
    H->text(0, 10, 240, 1, "GLOBAL", C_PRINT, 1);

    draw_menu_row(64, sel == 0u, "MIDI", s->midi_on ? "ON" : "OFF", 0u);
    draw_menu_row(100, sel == 1u, "SYNC", ext ? "EXT" : "OFF", dim);
    s_uint(t, s->midi_ch);
    draw_menu_row(136, sel == 2u, "CHANNEL", t, dim);

    H->text(0, 192, 240, 0, "SELECT: MOVE", C_DIM, 1);
    H->text(0, 212, 240, 0, "ALGORITHM: EDIT", C_DIM, 1);

    have_drawn = 1u;
    c_view = 4u;
    c_menu_sel = sel;
    c_midi_on = s->midi_on;
    c_midi_sync = s->midi_sync;
    c_midi_ch = s->midi_ch;
}

void kr1_display_reset(const hb_host_t *h)
{
    H = h;
    splash_started = 0u;
    splash_done = 0u;
    splash_t0 = 0u;
    have_drawn = 0u;
    logo_ready = 0u;
    c_view = 0xFFFFFFFFu;
    c_save_notice = 0u;
}

void kr1_display_draw(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      const kr1_view_t *view, uint32_t full)
{
    uint32_t notice = view->save_notice ? 1u : 0u;
    uint32_t notice_changed = notice != c_save_notice;
    uint32_t view_before = c_view;

    if (!splash_started) {
        splash_started = 1u;
        splash_t0 = H->ms();
        draw_splash();
        return;
    }
    if (!splash_done) {
        if (H->ms() - splash_t0 < KR1_SPLASH_MS) {
            if (full)
                draw_splash();
            return;
        }
        splash_done = 1u;
        full = 1u;
    }
    if (notice_changed)
        full = 1u;
    if (view->menu_active)
        draw_menu(s, view->menu_sel, full);
    else if (view->presets_active)
        draw_presets(s, snap, view->presets_index, full);
    else if (view->detail_active)
        draw_detail(s, snap, view->page, view->detail_group, full);
    else if (view->focus_kind != KR1_FOCUS_NONE)
        draw_focus(s, snap, view->page, view->focus_kind,
                   view->focus_group, full);
    else
        draw_idle(s, snap, view->page, full);
    if (notice && (full || notice_changed || c_view != view_before))
        draw_save_notice();
    c_save_notice = notice;
}
