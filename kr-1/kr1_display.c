/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>

#include "hb_module.h"
#include "kr1_assets.h"
#include "kr1_display.h"
#include "kr1_font.h"
#include "kr_logo.h"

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
static uint32_t c_view;                         /* 0 idle, 1 detail, 2 presets */
static uint32_t c_group, c_var, c_running, c_beat, c_tempo, c_swing, c_mode, c_lamps;
static uint32_t c_detail_group, c_presets_index;

static uint16_t logo_ram[KR_LOGO_W * KR_LOGO_H];
static uint32_t logo_w, logo_h, logo_ready;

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

static int32_t font_text_w(const kr1_font_t *f, const char *s)
{
    int32_t n = 0;
    while (s[n])
        n++;
    return n * (int32_t)f->w;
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
        x += (int32_t)f->w;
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
    font_strip(0, 120, 240, &kr1_font_20_bold, "KR-1", C_PRINT, C_PANEL, 1);
    font_strip(0, 156, 240, &kr1_font_9_bold, "FOR FM1-DOCK", C_PRINT,
               C_PANEL, 1);
    font_strip(0, 180, 240, &kr1_font_9, "powered by libkrypton 0.3.0", C_DIM,
               C_PANEL, 1);
}

static void draw_beat_lamps(uint32_t running, uint32_t beat)
{
    uint32_t i;

    H->fill(0, 0, 240, 24, C_PANEL);
    for (i = 0; i < 8u; i++) {
        int32_t x = 24 + (int32_t)i * 27, y = 12;
        if (running && i == beat) {
            disc(x, y, 6, C_RED);
        } else if (i == 0u) {
            disc(x, y, 6, C_RED);
            disc(x, y, 4, C_PANEL);
            disc(x, y, 2, C_LAMP);
        } else {
            disc(x, y, 5, C_LAMP);
        }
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
    if (vi < 3u) {
        uint32_t n = s_len(buf);
        buf[n++] = ' ';
        buf[n++] = (char)('A' + (int32_t)vi);
        buf[n] = 0;
    }
    tw = font_text_w(&kr1_font_20_bold, buf);
    H->fill(0, 24, 240, 30, C_PANEL);
    if (tw <= 232) {
        font_strip(0, 27, 240, &kr1_font_20_bold, buf, (uint16_t)col,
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

static void draw_status(uint32_t running, uint32_t tempo, uint32_t swing,
                        uint32_t mode)
{
    char t[16];
    int32_t x, w;
    const char *run = running ? "RUN" : "STOP";
    const char *sw = "SWING ";

    H->cv_begin(240, 16, C_PANEL);
    H->cv_text(8, 0, 0, run, running ? C_RED : C_DIM);
    H->cv_text(9, 0, 0, run, running ? C_RED : C_DIM);

    s_uint(t, tempo);
    s_add(t, " BPM");
    H->cv_text(48, 0, 0, t, C_PRINT);
    H->cv_text(49, 0, 0, t, C_PRINT);

    s_copy(t, sw);
    s_uint(t + s_len(t), swing);
    s_add(t, "%");
    x = 112;
    H->cv_text(x, 0, 0, t, C_DIM);

    s_copy(t, mode == KRYPTON_SWING_ALL_RHYTHMS ? "ALL" : "ONLY");
    w = H->text_w(0, t);
    H->cv_text(232 - w, 0, 0, t, C_A);
    H->cv_blit(0, 54);
}

static void draw_key(int32_t x, int32_t y, uint32_t selected, uint16_t outline)
{
    H->fill(x, y, KEY_SIZE, KEY_SIZE, C_KEY);
    H->fill(x, y, KEY_SIZE, 1, C_KEY_EDGE);
    disc(x + KEY_SIZE / 2, y + KEY_SIZE / 2, 5, C_KEY_HOLE);
    H->fill(x + KEY_SIZE / 2 - 3, y + KEY_SIZE / 2 + 4, 7, 1, C_KEY_EDGE);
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

static void draw_bottom(uint32_t running, uint32_t mode, uint32_t lamps)
{
    int32_t x, y;

    H->fill(0, 184, 240, 56, C_PANEL);

    x = 4;
    y = 188;
    H->fill(x, y, 84, 44, C_BTN);
    font_strip(x, y + 4, 84, &kr1_font_9_bold, "START/STOP", C_KEY, C_BTN, 1);
    play_icon(x + 12, y + 21);
    H->fill(x + 66, y + 22, 10, 10, running ? C_RED : C_KEY);

    x = 94;
    H->fill(x, y, 62, 44, C_INTRO_BG);
    disc(x + 8, y + 7, 3, lamps & KRYPTON_LAMP_INTRO ? C_RED : C_LAMP);
    disc(x + 54, y + 7, 3, lamps & KRYPTON_LAMP_FILL_IN ? C_RED : C_LAMP);
    font_strip(x, y + 15, 62, &kr1_font_9_bold, "INTRO", C_DIM, C_INTRO_BG, 1);
    font_strip(x, y + 29, 62, &kr1_font_9_bold, "FILL IN", C_DIM,
               C_INTRO_BG, 1);

    x = 162;
    H->fill(x, y, 74, 44, C_INTRO_BG);
    font_strip(x, y + 2, 74, &kr1_font_9_bold, "SWING", C_DIM, C_INTRO_BG, 1);
    H->fill(x + 4, y + 20, 66, 20, C_KEY);
    {
        uint16_t lc = mode == KRYPTON_SWING_ONLY ? C_A : C_KEY;
        uint16_t rc = mode == KRYPTON_SWING_ALL_RHYTHMS ? C_A : C_KEY;
        font_strip(x + 4, y + 24, 33, &kr1_font_9_bold, "ONLY",
                   mode == KRYPTON_SWING_ONLY ? C_KEY : C_DIM, lc, 1);
        font_strip(x + 37, y + 24, 33, &kr1_font_9_bold, "ALL",
                   mode == KRYPTON_SWING_ALL_RHYTHMS ? C_KEY : C_DIM, rc, 1);
    }
}

static void draw_idle_full(uint32_t group, uint32_t vi, uint32_t running,
                           uint32_t beat, uint32_t tempo, uint32_t swing,
                           uint32_t mode, uint32_t lamps)
{
    H->fill(0, 0, 240, 240, C_PANEL);
    draw_beat_lamps(running, beat);
    draw_name(group, vi);
    draw_status(running, tempo, swing, mode);
    draw_keys(group, vi);
    draw_bottom(running, mode, lamps);
}

static void draw_idle(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      uint32_t full)
{
    uint32_t group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    uint32_t vi = variation_index(s->rhythm);
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;
    uint32_t tempo = s->tempo_bpm;
    uint32_t swing = s->swing_pct;
    uint32_t mode = s->swing_mode;
    uint32_t lamps = snap->lamps;

    if (full || !have_drawn || c_view != 0u) {
        draw_idle_full(group, vi, running, beat, tempo, swing, mode, lamps);
        have_drawn = 1u;
    } else {
        if (running != c_running || beat != c_beat)
            draw_beat_lamps(running, beat);
        if (group != c_group || vi != c_var) {
            draw_name(group, vi);
            draw_keys(group, vi);
        }
        if (running != c_running || tempo != c_tempo ||
            swing != c_swing || mode != c_mode)
            draw_status(running, tempo, swing, mode);
        if (running != c_running || mode != c_mode || lamps != c_lamps)
            draw_bottom(running, mode, lamps);
    }

    c_view = 0u;
    c_group = group;
    c_var = vi;
    c_running = running;
    c_beat = beat;
    c_tempo = tempo;
    c_swing = swing;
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
    H->fill(cx - r + 2, cy + r - 2, 2 * r - 4, 1, C_KEY_EDGE);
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
                        uint32_t detail_group, uint32_t full)
{
    uint32_t group = ((uint32_t)s->rhythm >> 4) & 0x0Fu;
    uint32_t vi = variation_index(s->rhythm);
    uint32_t running = snap->running ? 1u : 0u;
    uint32_t beat = running ? ((snap->step / 4u) & 7u) : 0xFFFFFFFFu;
    uint32_t tempo = s->tempo_bpm;
    uint32_t swing = s->swing_pct;
    uint32_t mode = s->swing_mode;

    if (detail_group > 15u)
        detail_group = 0u;

    if (full || !have_drawn || c_view != 1u ||
        detail_group != c_detail_group || group != c_group ||
        vi != c_var || running != c_running || tempo != c_tempo ||
        swing != c_swing || mode != c_mode) {
        H->fill(0, 0, 240, 240, C_PANEL);
        draw_beat_lamps(running, beat);
        draw_name(group, vi);
        draw_status(running, tempo, swing, mode);
        draw_detail_art(detail_group, vi);
        have_drawn = 1u;
    } else if (running != c_running || beat != c_beat) {
        draw_beat_lamps(running, beat);
    }

    c_view = 1u;
    c_detail_group = detail_group;
    c_group = group;
    c_var = vi;
    c_running = running;
    c_beat = beat;
    c_tempo = tempo;
    c_swing = swing;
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
        if (running != c_running || beat != c_beat)
            draw_beat_lamps(running, beat);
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

void kr1_display_reset(const hb_host_t *h)
{
    H = h;
    splash_started = 0u;
    splash_done = 0u;
    splash_t0 = 0u;
    have_drawn = 0u;
    logo_ready = 0u;
    c_view = 0xFFFFFFFFu;
}

void kr1_display_draw(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      const kr1_view_t *view, uint32_t full)
{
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
    if (view->presets_active)
        draw_presets(s, snap, view->presets_index, full);
    else if (view->detail_active)
        draw_detail(s, snap, view->detail_group, full);
    else
        draw_idle(s, snap, full);
}
