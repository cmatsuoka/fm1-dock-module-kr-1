/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-side tests for the KR-1 module: the defaults and tapers, the mixer
 * against a direct libkrypton build, dense-pattern levels, the panel gesture
 * logic, the knob focus view and the settings record. The module
 * code is compiled unchanged; this file supplies the fm1-dock host table. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hb_module.h"
#include "krypton.h"
#include "kr1_display.h"
#include "kr1_mailbox.h"
#include "kr1_settings.h"

extern const hb_module_t hb_module;
extern uint32_t kr1_test_tempo_tenths(void);

static int failures;

#define CHECK(cond, ...) do {                                            \
    if (!(cond)) {                                                       \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);             \
        fprintf(stderr, __VA_ARGS__);                                    \
        fprintf(stderr, "\n");                                           \
        failures++;                                                      \
    }                                                                    \
} while (0)

/* ---- a recording fm1-dock host --------------------------------------- */

static uint32_t now_ms;
static uint32_t tick_count;
static char log_buf[8192];
static size_t log_len;
static char text_buf[16384];
static size_t text_len;
static uint32_t blit_count, blit_w, blit_h;
static uint32_t line_total, line_slanted;
static int32_t line_x0, line_y0, line_x1, line_y1;
static uint32_t full_fill;
static uint32_t pixel_count;
static uint8_t save_buf[256];
static uint32_t save_len;
static uint32_t host_rand_state = 1u;

static void append_text(const char *s)
{
    size_t n = strlen(s);
    if (text_len + n + 2u < sizeof text_buf) {
        memcpy(text_buf + text_len, s, n);
        text_len += n;
        text_buf[text_len++] = '\n';
        text_buf[text_len] = 0;
    }
}

static uint32_t host_ms(void) { return now_ms; }
static uint32_t host_ticks(void) { return tick_count++; }

static void host_log(const char *s)
{
    size_t n = strlen(s);
    if (log_len + n + 2u < sizeof log_buf) {
        memcpy(log_buf + log_len, s, n);
        log_len += n;
        log_buf[log_len++] = '\n';
        log_buf[log_len] = 0;
    }
}

static void host_log_u32(const char *s, uint32_t v)
{
    char b[64];
    snprintf(b, sizeof b, "%s%08x", s, (unsigned)v);
    host_log(b);
}

static void host_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    (void)x; (void)y; (void)c;
    if (w >= 240 && h >= 240)
        full_fill = 1u;
}

static void host_text(int32_t x, int32_t y, int32_t w, uint32_t big,
                      const char *s, uint16_t fg, uint32_t center)
{
    (void)x; (void)y; (void)w; (void)big; (void)fg; (void)center;
    append_text(s);
}

static void host_cv_begin(int32_t w, int32_t h, uint16_t bg)
{
    (void)w; (void)h; (void)bg;
}

static void host_cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    (void)x; (void)y; (void)w; (void)h; (void)c;
}

static void host_cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                         uint16_t c)
{
    (void)c;
    line_total++;
    if (y0 != y1)
        line_slanted++;
    line_x0 = x0;
    line_y0 = y0;
    line_x1 = x1;
    line_y1 = y1;
}

static void host_cv_pixel(int32_t x, int32_t y, uint16_t c)
{
    (void)x; (void)y; (void)c;
    pixel_count++;
}

static void host_cv_text(int32_t x, int32_t y, uint32_t big, const char *s,
                         uint16_t fg)
{
    (void)x; (void)y; (void)big; (void)fg;
    append_text(s);
}

static void host_cv_blit(int32_t x, int32_t y) { (void)x; (void)y; }

/* The host drops LED writes while its module picker is open. Record what
 * actually reached the panel so a full redraw can be checked to re-assert
 * the state instead of trusting the module's cache. */
#define LED_STATE_N 64u
static uint8_t led_state[LED_STATE_N];

static void host_led(uint32_t id, uint32_t on)
{
    if (id < LED_STATE_N)
        led_state[id] = (uint8_t)on;           /* 0 off, 1 lit, 2 the glow */
}

static uint32_t host_rand(void)
{
    host_rand_state = host_rand_state * 1664525u + 1013904223u;
    return host_rand_state;
}

static int host_load(void *p, uint32_t n)
{
    if (save_len != n)
        return -1;
    memcpy(p, save_buf, n);
    return 0;
}

static void host_save(const void *p, uint32_t n)
{
    if (n > sizeof save_buf)
        n = sizeof save_buf;
    memcpy(save_buf, p, n);
    save_len = n;
}

static void host_midi_send(uint32_t st, uint32_t d1, uint32_t d2)
{
    (void)st; (void)d1; (void)d2;
}

static uint32_t host_master(void) { return 0u; }

static void host_blit(int32_t x, int32_t y, int32_t w, int32_t h,
                      const uint16_t *px)
{
    (void)x; (void)y; (void)px;
    blit_count++;
    blit_w = (uint32_t)w;
    blit_h = (uint32_t)h;
}

static int32_t host_text_w(uint32_t big, const char *s)
{
    return (int32_t)strlen(s) * (big ? 16 : 8);
}

/* kr1_alloc.c is not linked here: the tests let libc provide malloc. */
void kr1_arena_reset(void) { }
size_t kr1_arena_used(void) { return 0u; }
size_t kr1_arena_size(void) { return 0u; }

static const hb_host_t host = {
    HB_ABI, sizeof(hb_host_t),
    host_ms, host_ticks, host_log, host_log_u32,
    host_fill, host_text,
    host_cv_begin, host_cv_rect, host_cv_line, host_cv_pixel, host_cv_text,
    host_cv_blit, host_led, host_rand, host_load, host_save, host_midi_send,
    host_master, host_blit, host_text_w
};

static void capture_reset(void)
{
    text_len = 0u;
    text_buf[0] = 0;
    blit_count = blit_w = blit_h = 0u;
    line_total = line_slanted = pixel_count = 0u;
    full_fill = 0u;
}

static int text_has(const char *needle)
{
    return strstr(text_buf, needle) != 0;
}

/* ---- driving the module ---------------------------------------------- */

static const uint8_t GROUP_KEY[16] = {
    0u, 2u, 4u, 6u, 7u, 9u, 11u, 12u, 14u, 16u, 18u, 19u, 21u, 23u, 24u, 26u
};
static const uint8_t ABC_KEY[3] = { 20u, 22u, 25u };

static void module_init_keep(void)
{
    capture_reset();
    now_ms = 0u;
    CHECK(hb_module.init(&host) == 0, "init failed");
}

static void module_init(void)
{
    save_len = 0u;                             /* start from the factory record */
    module_init_keep();
}

static void drain_block(void)
{
    int32_t out[512];
    memset(out, 0, sizeof out);
    hb_module.render(out, 256u);
}

static void ui_button(uint32_t id)
{
    hb_module.ui(HB_EV_BTN_DOWN | id, 0);
}

static void ui_encoder(uint32_t id, int32_t arg)
{
    hb_module.ui(HB_EV_ENC | id, arg);
}

static void ui_key_down(uint32_t id)
{
    hb_module.ui(HB_EV_KEY_DOWN | id, 100);
}

static void ui_key_up(uint32_t id)
{
    hb_module.ui(HB_EV_KEY_UP | id, 0);
}

/* One main-loop pass: draw() applies the long-press threshold while held. */
static void ui_poll(void)
{
    hb_module.draw(0u);
}

static void take_snapshot(kr1_snapshot_t *s)
{
    CHECK(kr1_snapshot_take(s), "snapshot seqlock kept changing");
}

static void goto_rhythm(uint32_t group, uint32_t variation)
{
    uint32_t variation_idx = variation == KRYPTON_VARIATION_C ? 2u
                             : variation == KRYPTON_VARIATION_B ? 1u : 0u;
    int idx = (int)(group * 3u + variation_idx);
    int current = 13 * 3;                       /* the default ROCK 1 A */
    ui_encoder(HB_ENC_PRESETS, idx - current);
    drain_block();
}

static void set_group_controls(uint32_t vol_pct, uint32_t pan_pct)
{
    int dv = ((int)vol_pct - 72) / 2;
    int dp = ((int)pan_pct - 50) / 2;
    uint32_t k;

    ui_button(HB_BTN_SEL);                     /* MAIN -> VOL 1 */
    drain_block();
    for (k = 0u; k < 3u; k++) {
        if (dv)
            ui_encoder(HB_ENC_KNOB1 + k, dv);
    }
    drain_block();
    ui_button(HB_BTN_SEL);                     /* VOL 1 -> VOL 2 */
    drain_block();
    for (k = 0u; k < 3u; k++) {
        if (dv)
            ui_encoder(HB_ENC_KNOB1 + k, dv);
    }
    drain_block();
    ui_button(HB_BTN_FX);                      /* VOLUME -> PAN on VOL 2 */
    drain_block();
    for (k = 0u; k < 3u; k++) {
        if (dp)
            ui_encoder(HB_ENC_KNOB1 + k, dp);
    }
    drain_block();
    ui_button(HB_BTN_SEL);                     /* VOL 2 -> MAIN */
    drain_block();
    ui_button(HB_BTN_SEL);                     /* MAIN -> VOL 1 */
    drain_block();
    for (k = 0u; k < 3u; k++) {
        if (dp)
            ui_encoder(HB_ENC_KNOB1 + k, dp);
    }
    drain_block();
    ui_button(HB_BTN_SEL);                     /* VOL 1 -> VOL 2 */
    ui_button(HB_BTN_SEL);                     /* VOL 2 -> MAIN */
    drain_block();
}

/* ---- defaults and taper ---------------------------------------------- */

static void test_defaults(void)
{
    kr1_settings_t s;

    CHECK(sizeof(kr1_settings_t) <= 240u, "settings record is %u bytes",
          (unsigned)sizeof s);
    kr1_settings_defaults(&s);
    CHECK(s.tempo_bpm == 120u, "default tempo %u", (unsigned)s.tempo_bpm);
    CHECK(s.swing_pct == 50u, "default swing %u", (unsigned)s.swing_pct);
    CHECK(s.swing_mode == KRYPTON_SWING_ONLY, "default swing mode");
    CHECK(s.master_pct == 50u, "default master %u", (unsigned)s.master_pct);
    CHECK(s.group_vol_pct[0] == 72u, "default group volume %u",
          (unsigned)s.group_vol_pct[0]);
    CHECK(s.group_pan_pct[0] == 50u, "default group pan %u",
          (unsigned)s.group_pan_pct[0]);
    CHECK(s.rhythm == KRYPTON_RHYTHM_ROCK_1, "default rhythm");

    /* The kr79 defaults: 0.5 swing (2:1), master 1.0 at half travel, group
     * volume groupGainFromKnob(0.72), centre pan. */
    CHECK(kr1_swing_q16(50u) == 32768, "swing half travel %d",
          (int)kr1_swing_q16(50u));
    CHECK(kr1_swing_display_pct(0u) == 50u, "straight swing reads %u%%",
          (unsigned)kr1_swing_display_pct(0u));
    CHECK(kr1_swing_display_pct(50u) == 67u, "2:1 swing reads %u%%",
          (unsigned)kr1_swing_display_pct(50u));
    CHECK(kr1_swing_display_pct(100u) == 71u, "max swing reads %u%%",
          (unsigned)kr1_swing_display_pct(100u));
    CHECK(kr1_master_q16(50u) == 65536, "master half travel %d",
          (int)kr1_master_q16(50u));
    CHECK(kr1_master_q16(100u) == 131072, "master full travel is 2.0");
    CHECK(kr1_group_volume_q16(72u) == 67948, "group volume 0.72 %d",
          (int)kr1_group_volume_q16(72u));
    CHECK(kr1_group_volume_q16(100u) == 131072, "group volume full");
    CHECK(kr1_group_volume_q16(0u) == 0, "group volume zero");
    CHECK(kr1_group_pan_q16(50u) == 32768, "pan half travel");
}

static void test_settings_record(void)
{
    kr1_settings_t s, t;

    host_save("x", 0);                         /* no record */
    save_len = 0u;
    CHECK(kr1_settings_load(&host, &s) == 0, "empty load should default");
    CHECK(s.swing_pct == 50u, "empty load did not use defaults");

    kr1_settings_defaults(&s);
    s.swing_pct = 7u;
    s.master_pct = 93u;
    s.group_vol_pct[2] = 11u;
    kr1_settings_save(&host, &s);
    CHECK(save_len == sizeof s, "saved %u bytes", (unsigned)save_len);
    CHECK(kr1_settings_load(&host, &t) == 1, "round trip failed");
    CHECK(t.swing_pct == 7u && t.master_pct == 93u &&
          t.group_vol_pct[2] == 11u, "round trip values changed");

    t.version = KR1_SETTINGS_VERSION + 1u;
    host_save(&t, sizeof t);
    CHECK(kr1_settings_load(&host, &s) == 0, "version mismatch accepted");
    CHECK(s.swing_pct == 50u, "version mismatch did not default");

    kr1_settings_defaults(&t);
    t.swing_pct = 250u;
    t.master_pct = 250u;
    t.group_pan_pct[0] = 250u;
    t.midi_ch = 0u;
    kr1_settings_sanitize(&t);
    CHECK(t.swing_pct == 100u && t.master_pct == 100u &&
          t.group_pan_pct[0] == 100u, "sanitize did not clamp");
    CHECK(t.midi_ch == 10u, "sanitize did not restore the MIDI channel");

    t.rhythm = KR1_RHYTHM_NONE(KRYPTON_VARIATION_B);
    kr1_settings_sanitize(&t);
    CHECK(KR1_RHYTHM_IS_NONE(t.rhythm) &&
          KR1_RHYTHM_VARIATION(t.rhythm) == KRYPTON_VARIATION_B,
          "sanitize lost the no-rhythm state");
}

/* ---- golden render against a host libkrypton build ------------------- */

struct render_case {
    uint32_t group, variation;
    uint32_t swing, master, volume, pan;
    const char *name;
};

static void reference_render(const struct render_case *c, int32_t *dst,
                             uint32_t blocks)
{
    krypton_context ref = krypton_create_context(44100u);
    int16_t buf[512];
    uint32_t b, i;
    uint32_t rhythm = (c->group << 4) | c->variation;

    CHECK(ref != 0, "reference context");
    if (!ref)
        return;
    krypton_select_rhythm(ref, rhythm);
    krypton_set_tempo(ref, 120u, 0u);
    krypton_set_swing(ref, kr1_swing_q16(c->swing));
    krypton_set_swing_mode(ref, KRYPTON_SWING_ONLY);
    krypton_set_master_volume(ref, kr1_master_q16(c->master));
    for (i = 0u; i < KRYPTON_VOLUME_GROUP_COUNT; i++) {
        krypton_set_group_volume(ref, (krypton_volume_group)i,
                                 kr1_group_volume_q16(c->volume));
        krypton_set_group_pan(ref, (krypton_volume_group)i,
                              kr1_group_pan_q16(c->pan));
    }
    krypton_stop(ref);
    krypton_start(ref);
    for (b = 0u; b < blocks; b++) {
        krypton_process(ref, buf, 256u);
        for (i = 0u; i < 512u; i++)
            dst[b * 512u + i] = buf[i];
    }
    krypton_destroy_context(ref);
}

static void test_golden_render(void)
{
    static const struct render_case cases[] = {
        { 13u, KRYPTON_VARIATION_A, 50u, 50u, 72u, 50u, "ROCK 1 A defaults" },
        { 3u, KRYPTON_VARIATION_B, 50u, 50u, 72u, 50u, "RUMBA B" },
        { 8u, KRYPTON_VARIATION_C, 100u, 100u, 100u, 100u, "MARCH C full level" },
        { 0u, KRYPTON_VARIATION_A, 0u, 0u, 0u, 50u, "WALTZ A silent" },
    };
    const uint32_t blocks = 24u;
    int32_t *got = malloc(blocks * 512u * sizeof *got);
    int32_t *want = malloc(blocks * 512u * sizeof *want);
    size_t ci;

    CHECK(got != 0 && want != 0, "golden buffers");
    if (!got || !want)
        goto done;
    for (ci = 0; ci < sizeof cases / sizeof cases[0]; ci++) {
        const struct render_case *c = &cases[ci];
        uint32_t i;
        int first = -1;

        module_init();
        goto_rhythm(c->group, c->variation);
        if (c->swing != 50u)
            ui_encoder(HB_ENC_KNOB1, ((int)c->swing - 50) / 2);
        if (c->master != 50u)
            ui_encoder(HB_ENC_KNOB2, ((int)c->master - 50) / 2);
        drain_block();
        set_group_controls(c->volume, c->pan);
        ui_button(HB_BTN_PLAY);
        memset(got, 0, blocks * 512u * sizeof *got);
        for (i = 0u; i < blocks; i++) {
            int32_t out[512];
            uint32_t k;
            memset(out, 0, sizeof out);
            hb_module.render(out, 256u);
            for (k = 0u; k < 512u; k++)
                got[i * 512u + k] = out[k];
        }
        reference_render(c, want, blocks);
        for (i = 0u; i < blocks * 512u; i++) {
            if (got[i] != want[i]) {
                first = (int)i;
                break;
            }
        }
        CHECK(first < 0, "%s differs at frame %d: %d != %d",
              c->name, first < 0 ? -1 : first / 2,
              first < 0 ? 0 : (int)got[first],
              first < 0 ? 0 : (int)want[first]);
        hb_module.release();
    }
done:
    free(got);
    free(want);
}

/* ---- level / clipping ------------------------------------------------ */

static void test_levels(void)
{
    const uint32_t blocks = 512u;              /* ~3 s */
    int32_t *pcm = malloc(blocks * 512u * sizeof *pcm);
    uint32_t i, b;
    int32_t peak = 0;

    CHECK(pcm != 0, "level buffer");
    if (!pcm)
        return;
    module_init();
    goto_rhythm(7u, KRYPTON_VARIATION_B);      /* DISCO 5: a dense pattern */
    ui_encoder(HB_ENC_KNOB2, 25);              /* master to full */
    drain_block();
    set_group_controls(100u, 50u);             /* every group at 2x */
    ui_button(HB_BTN_PLAY);
    memset(pcm, 0, blocks * 512u * sizeof *pcm);
    for (b = 0u; b < blocks; b++) {
        int32_t out[512];
        memset(out, 0, sizeof out);
        hb_module.render(out, 256u);
        for (i = 0u; i < 512u; i++) {
            pcm[b * 512u + i] = out[i];
            if (out[i] > peak)
                peak = out[i];
            if (-out[i] > peak)
                peak = -out[i];
        }
    }
    CHECK(peak > 1000, "dense pattern was silent");
    CHECK(peak <= 32768, "dense pattern reached %d, past 16-bit full scale",
          (int)peak);
    hb_module.release();
    free(pcm);
}

/* ---- panel gestures -------------------------------------------------- */

static void test_group_masks(void)
{
    kr1_snapshot_t s;
    uint16_t chord = (uint16_t)((1u << 5) | (1u << 6) | (1u << 7));
    uint32_t k;

    module_init();
    /* Press a chord, then release every key: all three stay selected. */
    ui_key_down(GROUP_KEY[5]);
    ui_key_down(GROUP_KEY[6]);
    ui_key_down(GROUP_KEY[7]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 7u, "three held keys resolved to group %u",
          (unsigned)s.group);
    CHECK(s.group_buttons == chord, "three held keys passed %04x",
          (unsigned)s.group_buttons);

    ui_key_up(GROUP_KEY[5]);
    ui_key_up(GROUP_KEY[6]);
    ui_key_up(GROUP_KEY[7]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 7u, "short releases changed group to %u",
          (unsigned)s.group);
    CHECK(s.group_buttons == chord, "short releases left mask %04x",
          (unsigned)s.group_buttons);

    /* A long press releases just that latched key as soon as the threshold
     * passes, while it is still held. */
    now_ms += 1600u;
    ui_key_down(GROUP_KEY[7]);
    now_ms += 1600u;
    ui_poll();
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 6u, "long hold gave group %u", (unsigned)s.group);
    CHECK(s.group_buttons == (uint16_t)((1u << 5) | (1u << 6)),
          "long hold left mask %04x", (unsigned)s.group_buttons);
    ui_key_up(GROUP_KEY[7]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == (uint16_t)((1u << 5) | (1u << 6)),
          "long release changed mask to %04x", (unsigned)s.group_buttons);

    /* The rest can be released one key at a time, down to no button. */
    now_ms += 1600u;
    ui_key_down(GROUP_KEY[6]);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(GROUP_KEY[6]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 5u, "second long hold gave group %u",
          (unsigned)s.group);

    now_ms += 1600u;
    ui_key_down(GROUP_KEY[5]);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(GROUP_KEY[5]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == 0u, "all buttons released left mask %04x",
          (unsigned)s.group_buttons);

    /* The empty selection reads (none) and leaves every rhythm key dark. */
    capture_reset();
    hb_module.draw(1u);
    CHECK(text_has("(none)"), "empty selection did not show (none)");
    for (k = 0u; k < 16u; k++)
        CHECK(led_state[HB_LED_KEY(GROUP_KEY[k])] == 0u,
              "group %u LED lit with no selection", (unsigned)k);

    /* 5 and 7 pressed as a chord stay selected after both are released. */
    ui_key_down(GROUP_KEY[5]);
    ui_key_down(GROUP_KEY[7]);
    ui_key_up(GROUP_KEY[5]);
    ui_key_up(GROUP_KEY[7]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 7u, "5/7 chord gave group %u", (unsigned)s.group);
    CHECK(s.group_buttons == (uint16_t)((1u << 5) | (1u << 7)),
          "5/7 chord left mask %04x", (unsigned)s.group_buttons);

    /* A long press while several keys are held together does not unselect. */
    ui_key_down(GROUP_KEY[5]);
    ui_key_down(GROUP_KEY[7]);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(GROUP_KEY[5]);
    ui_key_up(GROUP_KEY[7]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == (uint16_t)((1u << 5) | (1u << 7)),
          "chord long release changed mask to %04x", (unsigned)s.group_buttons);

    /* A short press on one key of a multi-key selection isolates it. */
    ui_key_down(GROUP_KEY[5]);
    ui_key_up(GROUP_KEY[5]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 5u, "short latched 5 press gave group %u",
          (unsigned)s.group);
    CHECK(s.group_buttons == (uint16_t)(1u << 5),
          "short latched 5 press left mask %04x", (unsigned)s.group_buttons);
    hb_module.release();
}

static void test_abc(void)
{
    kr1_snapshot_t s;

    module_init();
    ui_key_down(ABC_KEY[0]);
    ui_key_up(ABC_KEY[0]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_A, "A latch gave %u",
          (unsigned)s.variation);

    ui_key_down(ABC_KEY[1]);
    ui_key_up(ABC_KEY[1]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_B, "B latch gave %u",
          (unsigned)s.variation);

    now_ms += 1600u;                    /* a long hold releases B while held */
    ui_key_down(ABC_KEY[1]);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(ABC_KEY[1]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_NONE, "long B hold gave %u",
          (unsigned)s.variation);

    module_init();                             /* a chord keeps the highest */
    ui_key_down(ABC_KEY[0]);
    ui_key_down(ABC_KEY[2]);
    ui_key_up(ABC_KEY[0]);
    ui_key_up(ABC_KEY[2]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_C, "A/C chord gave %u",
          (unsigned)s.variation);
    hb_module.draw(1);
    CHECK(led_state[HB_LED_KEY(ABC_KEY[0])] == 1u,
          "A not lit in an A/C chord");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[2])] == 1u,
          "C not lit in an A/C chord");

    /* A short press on one bank of a multi-bank selection isolates it. */
    ui_key_down(ABC_KEY[0]);
    ui_key_up(ABC_KEY[0]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_A,
          "short latched A press gave %u", (unsigned)s.variation);
    CHECK(s.variation_buttons == KRYPTON_VARIATION_A,
          "short latched A press left mask %02x",
          (unsigned)s.variation_buttons);
    hb_module.draw(1);
    CHECK(led_state[HB_LED_KEY(ABC_KEY[0])] == 1u,
          "A not lit after isolation");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[2])] == 0u,
          "C still lit after isolation");

    module_init();                     /* a chord long press keeps every bank */
    ui_key_down(ABC_KEY[0]);
    ui_key_down(ABC_KEY[2]);
    ui_key_up(ABC_KEY[0]);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(ABC_KEY[2]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_C,
          "long C during A/C chord gave %u", (unsigned)s.variation);
    hb_module.release();
}

static void test_long_press_unlatched(void)
{
    kr1_snapshot_t s;

    module_init();                             /* ROCK 1 A, group 13 */
    /* A long press on a key that was not latched selects it, like a short
     * press, instead of unselecting it. */
    ui_key_down(GROUP_KEY[5]);
    now_ms += 1600u;
    ui_poll();
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == (uint16_t)(1u << 5),
          "long unlatched key left mask %04x", (unsigned)s.group_buttons);
    ui_key_up(GROUP_KEY[5]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == (uint16_t)(1u << 5),
          "long unlatched release changed mask to %04x",
          (unsigned)s.group_buttons);

    /* The same key, now latched, still clears on a long press. */
    now_ms += 1600u;
    ui_key_down(GROUP_KEY[5]);
    now_ms += 1600u;
    ui_poll();
    drain_block();
    take_snapshot(&s);
    CHECK(s.group_buttons == 0u, "long latched key left mask %04x",
          (unsigned)s.group_buttons);
    ui_key_up(GROUP_KEY[5]);

    module_init();                             /* A latched by default */
    ui_key_down(ABC_KEY[2]);                   /* C, not latched */
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_C,
          "unlatched C registered on key down as %u", (unsigned)s.variation);
    now_ms += 1600u;
    ui_poll();
    ui_key_up(ABC_KEY[2]);
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_C,
          "long unlatched C gave %u", (unsigned)s.variation);

    now_ms += 1600u;
    ui_key_down(ABC_KEY[2]);                   /* C, now latched */
    now_ms += 1600u;
    ui_poll();
    drain_block();
    take_snapshot(&s);
    CHECK(s.variation == KRYPTON_VARIATION_NONE,
          "long latched C gave %u", (unsigned)s.variation);
    ui_key_up(ABC_KEY[2]);
    hb_module.release();
}

static void test_led_resync(void)
{
    kr1_snapshot_t s;

    module_init();
    /* Clear what init wrote, as the host does to LED writes while its module
     * picker is open. A full redraw must re-assert the settings' LEDs even
     * though the module's cache says they are already right. */
    memset(led_state, 0, sizeof led_state);
    hb_module.draw(1);
    CHECK(led_state[HB_LED_KEY(ABC_KEY[0])] == 1u,
          "full redraw did not light A");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[1])] == 0u, "B lit on a full redraw");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[2])] == 0u, "C lit on a full redraw");
    CHECK(led_state[HB_LED_KEY(8u)] == 1u, "swing ONLY not lit");
    CHECK(led_state[HB_LED_KEY(10u)] == 0u, "swing ALL lit");

    take_snapshot(&s);
    CHECK(led_state[HB_LED_KEY(GROUP_KEY[s.group])] == 1u,
          "selected group key LED not lit");

    /* The same after a rhythm change to a different bank. */
    goto_rhythm(3u, KRYPTON_VARIATION_B);
    memset(led_state, 0, sizeof led_state);
    hb_module.draw(1);
    CHECK(led_state[HB_LED_KEY(ABC_KEY[0])] == 0u, "A still lit for B");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[1])] == 1u,
          "full redraw did not light B");
    CHECK(led_state[HB_LED_KEY(ABC_KEY[2])] == 0u, "C lit for B");
    hb_module.release();
}

static void test_button_leds(void)
{
    module_init();
    hb_module.draw(1);
    CHECK(led_state[HB_BTN_GLO] == 2u, "GLO not glowing on MAIN");
    CHECK(led_state[HB_BTN_SEL] == 2u, "SEL not glowing on MAIN");
    CHECK(led_state[HB_BTN_HOME] == 2u, "HOME not glowing on MAIN");
    CHECK(led_state[HB_BTN_SEQ] == 2u, "SEQ not glowing on MAIN");
    CHECK(led_state[HB_BTN_PLAY] == 2u, "PLAY not glowing while stopped");
    CHECK(led_state[HB_BTN_SAVE] == 2u, "SAVE not glowing while stopped");
    CHECK(led_state[HB_BTN_FX] == 0u, "FX lit on MAIN");
    CHECK(led_state[HB_BTN_REC] == 0u, "REC lit on MAIN");

    /* Running: PLAY lit, SAVE no longer valid. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    hb_module.draw(0);
    CHECK(led_state[HB_BTN_PLAY] == 1u, "PLAY not lit while running");
    CHECK(led_state[HB_BTN_SAVE] == 0u, "SAVE glowing while running");

    /* A mixer page lights SEL and makes FX valid. */
    ui_button(HB_BTN_SEL);
    drain_block();
    hb_module.draw(0);
    CHECK(led_state[HB_BTN_SEL] == 1u, "SEL not lit on a mixer page");
    CHECK(led_state[HB_BTN_FX] == 2u, "FX not glowing on a mixer page");

    /* The GLOBAL menu: GLO lit, HOME and SEL glow, PLAY keeps its running
     * state. */
    ui_button(HB_BTN_GLO);
    hb_module.draw(0);
    CHECK(led_state[HB_BTN_GLO] == 1u, "GLO not lit in the menu");
    CHECK(led_state[HB_BTN_HOME] == 2u, "HOME not glowing in the menu");
    CHECK(led_state[HB_BTN_SEL] == 2u, "SEL not glowing in the menu");
    CHECK(led_state[HB_BTN_SEQ] == 0u, "SEQ lit in the menu");
    CHECK(led_state[HB_BTN_PLAY] == 1u, "PLAY unlit while running in the menu");

    ui_button(HB_BTN_HOME);                    /* close the menu */
    hb_module.draw(0);
    CHECK(led_state[HB_BTN_GLO] == 2u, "GLO not glowing after the menu");
    hb_module.release();
}

static void test_ext_sync_arm_stop(void)
{
    kr1_snapshot_t s;

    module_init();
    /* MIDI ON, then SYNC EXT through the GLOBAL menu. */
    ui_button(HB_BTN_GLO);
    ui_button(HB_BTN_SEL);                     /* MIDI: OFF -> ON */
    ui_encoder(HB_ENC_PRESETS, 1);             /* move to the SYNC row */
    ui_button(HB_BTN_SEL);                     /* SYNC: OFF -> EXT */
    ui_button(HB_BTN_HOME);                    /* close the menu */
    drain_block();                            /* apply the MIDI config */

    /* Not armed: the clock's start plays nothing. */
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "unarmed clock start played the sequencer");

    /* PLAY arms the main pattern; it must not start the sequencer. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "PLAY started the sequencer under external sync");

    /* Armed with PLAY: only the PLAY LED blinks, lit then off. */
    now_ms = 0u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 1u, "armed PLAY LED not lit");
    now_ms = 400u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 0u, "armed PLAY LED not blinking off");
    CHECK(led_state[HB_BTN_SEQ] == 2u,
          "SEQ blinked when only PLAY is armed");

    /* The clock's start plays the main pattern. */
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "armed clock start did not start the sequencer");
    CHECK(s.phase == KRYPTON_PLAY_MAIN,
          "PLAY arm did not start the main pattern");
    now_ms = 800u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 1u, "PLAY not lit while running");

    /* The clock's stop stops it and drops the arm: PLAY glows again while
     * stopped, and the next start plays nothing until the user re-arms. */
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "clock stop did not stop the sequencer");
    now_ms = 1200u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 2u, "PLAY did not glow after the clock stop");
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "the clock stop did not drop the arm");
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();

    /* PLAY while stopped re-arms the main pattern. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    now_ms = 1600u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 1u, "re-armed PLAY LED not lit");

    /* SEQ arms the intro: both SEQ and PLAY blink. */
    ui_button(HB_BTN_SEQ);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "SEQ started the sequencer under external sync");
    now_ms = 0u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 1u, "SEQ-armed PLAY LED not lit");
    CHECK(led_state[HB_BTN_SEQ] == 1u, "SEQ-armed SEQ LED not lit");
    now_ms = 400u;
    hb_module.draw(0u);
    CHECK(led_state[HB_BTN_PLAY] == 0u, "SEQ-armed PLAY LED not blinking");
    CHECK(led_state[HB_BTN_SEQ] == 0u, "SEQ-armed SEQ LED not blinking");

    /* The clock's start plays the intro. */
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "SEQ-armed clock start did not start the sequencer");
    CHECK(s.phase == KRYPTON_PLAY_INTRO,
          "SEQ arm did not start the intro, phase %u", s.phase);

    /* Leaving external sync drops the arm as well: re-arm after the stop,
     * toggle SYNC off and back on, and the next start plays nothing. */
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    ui_button(HB_BTN_PLAY);                    /* re-arm after the stop */
    drain_block();
    ui_button(HB_BTN_GLO);
    ui_encoder(HB_ENC_PRESETS, 1);
    ui_button(HB_BTN_SEL);                    /* SYNC: EXT -> OFF */
    ui_button(HB_BTN_HOME);
    drain_block();
    ui_button(HB_BTN_GLO);
    ui_encoder(HB_ENC_PRESETS, 1);
    ui_button(HB_BTN_SEL);                    /* SYNC: OFF -> EXT */
    ui_button(HB_BTN_HOME);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "the re-armed start played after leaving external sync");

    /* Arm PLAY again: the clock's start runs it and PLAY stops it locally. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "MIDI start did not start the sequencer again");
    ui_button(HB_BTN_PLAY);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running,
          "PLAY did not stop the running sequencer under external sync");
    /* The local stop drops the arm: the next start plays nothing. */
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "the local stop did not drop the arm");
    hb_module.release();
}

static void test_ext_sync_gate(void)
{
    kr1_snapshot_t s;
    uint32_t i;

    module_init();
    /* MIDI ON, then SYNC EXT through the GLOBAL menu. */
    ui_button(HB_BTN_GLO);
    ui_button(HB_BTN_SEL);
    ui_encoder(HB_ENC_PRESETS, 1);
    ui_button(HB_BTN_SEL);
    ui_button(HB_BTN_HOME);
    drain_block();

    /* A stop received while armed and stopped is inert: the arm waits. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "a stray stop started the sequencer");
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "the stop event dropped the waiting arm");

    /* A start received while the transport runs is inert: the playhead
     * keeps its step instead of restarting. Step 1 is playing, so two
     * clocks later the step is still 1; a restart would replay step 0. */
    for (i = 0u; i < 8u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.step == 1u, "ext clock step is %u, want 1", s.step);
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    for (i = 0u; i < 2u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "the mid-play start stopped the transport");
    CHECK(s.step == 1u, "the mid-play start restarted, step %u", s.step);

    /* The clock's stop on the running transport stops it and drops the
     * arm; the next start plays nothing. */
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "the unarmed start played the sequencer");

    hb_module.release();
}

static void test_ext_clock_step(void)
{
    kr1_snapshot_t s;
    uint32_t i;

    module_init();
    /* MIDI ON, then SYNC EXT through the GLOBAL menu. */
    ui_button(HB_BTN_GLO);
    ui_button(HB_BTN_SEL);                     /* MIDI: OFF -> ON */
    ui_encoder(HB_ENC_PRESETS, 1);             /* SYNC row */
    ui_button(HB_BTN_SEL);                     /* SYNC: OFF -> EXT */
    ui_button(HB_BTN_HOME);
    drain_block();

    /* Arm the main pattern: the clock's start plays it. */
    ui_button(HB_BTN_PLAY);
    drain_block();

    /* Straight timing (default ONLY mode, ROCK is not the Swing group):
     * steps are 6 clocks each at 24 PPQN. The MIDI start does not move the
     * step; the first clock fires step 0, then one step every 6 clocks.
     * 16 clocks are 2/3 of a quarter, so the step is 2. */
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "ext clock: transport did not start");
    CHECK(s.step == 0u, "ext clock: start moved the step to %u", s.step);
    for (i = 0u; i < 16u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.step == 2u, "ext clock straight step is %u, want 2", s.step);

    /* Fresh start with ALL RHYTHMS: the stop dropped the arm, so re-arm
     * before the start. The fixed 2:1 external swing makes the steps
     * 8, 8, 4, 4 clocks, still 24 per quarter. From a restart, 16 clocks
     * reach step 1, not 2, so the off-beat is delayed. */
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    ui_key_down(10u);                          /* OP5: SWING ALL RHYTHMS */
    drain_block();
    ui_button(HB_BTN_PLAY);                    /* re-arm after the stop */
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    for (i = 0u; i < 16u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.step == 1u, "ext clock swing step is %u, want 1", s.step);
    hb_module.release();
}

static void test_ext_seq_fill(void)
{
    kr1_snapshot_t s;
    uint32_t i;

    module_init();
    /* MIDI ON, then SYNC EXT through the GLOBAL menu. */
    ui_button(HB_BTN_GLO);
    ui_button(HB_BTN_SEL);
    ui_encoder(HB_ENC_PRESETS, 1);
    ui_button(HB_BTN_SEL);
    ui_button(HB_BTN_HOME);
    drain_block();

    /* Arm PLAY and let the clock start the main pattern. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "ext seq fill: not running before SEQ");

    /* SEQ while running is the fill: it keeps the transport running and
     * does not touch the arm. */
    ui_button(HB_BTN_SEQ);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "SEQ while running stopped the transport");

    /* The fill fires at the next bar line, one measure (96 clocks) into the
     * run, and replaces the following measure with the group's fill figure.
     * Half way through the second measure the phase reads the fill. */
    for (i = 0u; i < 100u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "SEQ fill stopped the transport mid-fill");
    CHECK(s.phase == KRYPTON_PLAY_FILL,
          "SEQ fill did not take over at the bar line, phase %u", s.phase);

    /* One measure later, at clock ~193, the fill's last step hands back to
     * the main pattern (at its first step) and the transport keeps running. */
    for (; i < 200u; i++)
        hb_module.midi(0xF8u, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "SEQ fill stopped the transport at the handback");
    CHECK(s.phase == KRYPTON_PLAY_MAIN,
          "fill did not hand back to the main pattern, phase %u", s.phase);

    hb_module.release();
}

static void test_ext_seq_stale_running(void)
{
    kr1_snapshot_t s;

    module_init();
    /* MIDI ON, then SYNC EXT through the GLOBAL menu. */
    ui_button(HB_BTN_GLO);
    ui_button(HB_BTN_SEL);
    ui_encoder(HB_ENC_PRESETS, 1);
    ui_button(HB_BTN_SEL);
    ui_button(HB_BTN_HOME);
    drain_block();

    /* Arm PLAY and let the clock start the main pattern. */
    ui_button(HB_BTN_PLAY);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "stale running: not running before the stop");

    /* The hand-off window the SEQ guard covers: press PLAY (a local stop
     * with the STOP request still queued) and then SEQ before the next
     * render. draw() is what copies the published snapshot into ui()'s
     * view, so refresh it first; ui() then still reads running and the
     * SEQ press must take the fill path instead of arming the intro. */
    hb_module.draw(0u);
    ui_button(HB_BTN_PLAY);
    ui_button(HB_BTN_SEQ);
    drain_block();
    take_snapshot(&s);
    CHECK(s.running, "SEQ with a stop queued stopped the transport");
    CHECK(s.phase == KRYPTON_PLAY_INTRO,
          "SEQ with a stop queued did not start the intro, phase %u", s.phase);

    /* The fill path does not touch the arm: after a stop the next start
     * plays nothing, instead of restarting the intro. */
    hb_module.midi(0xFCu, 0u, 0u);
    drain_block();
    hb_module.midi(0xFAu, 0u, 0u);
    drain_block();
    take_snapshot(&s);
    CHECK(!s.running, "SEQ while the stop was pending re-armed the intro");

    hb_module.release();
}

static void test_presets_wrap(void)
{
    kr1_snapshot_t s;

    module_init();
    ui_encoder(HB_ENC_PRESETS, -40);           /* ROCK 1 A (39) -> 47 */
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 15u && s.variation == KRYPTON_VARIATION_C,
          "wrap back gave group %u variation %u",
          (unsigned)s.group, (unsigned)s.variation);

    ui_encoder(HB_ENC_PRESETS, 1);             /* 47 -> 0 */
    drain_block();
    take_snapshot(&s);
    CHECK(s.group == 0u && s.variation == KRYPTON_VARIATION_A,
          "wrap forward gave group %u variation %u",
          (unsigned)s.group, (unsigned)s.variation);
    hb_module.release();
}

/* ---- knob focus view ------------------------------------------------- */

static void boot_idle(void)
{
    module_init();
    now_ms = 0u;
    hb_module.draw(1u);                        /* the idle view */
}

static void focus_draw(void)
{
    capture_reset();
    hb_module.draw(0u);
}

static void test_focus_view(void)
{
    CHECK(strcmp(kr1_focus_label(KR1_FOCUS_TEMPO, 0u), "SLOW") == 0,
          "tempo start label");
    CHECK(strcmp(kr1_focus_label(KR1_FOCUS_TEMPO, 10u), "FAST") == 0,
          "tempo end label");
    CHECK(strcmp(kr1_focus_label(KR1_FOCUS_MASTER, 0u), "MIN") == 0,
          "master start label");
    CHECK(strcmp(kr1_focus_label(KR1_FOCUS_MASTER, 10u), "MAX") == 0,
          "master end label");
    CHECK(kr1_focus_label(KR1_FOCUS_SWING, 0u) == 0,
          "swing has no text labels");

    boot_idle();

    /* A slow turn moves in tenths of a BPM. */
    ui_encoder(HB_ENC_KNOB4, 1);
    now_ms += 150u;
    focus_draw();
    CHECK(line_slanted == 8u, "large knob drew %u slanted lines",
          (unsigned)line_slanted);
    CHECK(text_has("TEMPO"), "tempo caption");
    CHECK(kr1_test_tempo_tenths() == 1201u, "slow tempo %u",
          (unsigned)kr1_test_tempo_tenths());

    /* A further slow detent keeps the fine step and redraws the pointer. */
    ui_encoder(HB_ENC_KNOB4, 1);
    capture_reset();
    hb_module.draw(0u);
    CHECK(line_total == 1u, "pointer update drew %u lines",
          (unsigned)line_total);
    CHECK(!full_fill, "pointer update repainted the whole screen");
    CHECK(kr1_test_tempo_tenths() == 1202u,
          "slow tempo after pointer update %u",
          (unsigned)kr1_test_tempo_tenths());

    /* A fast turn moves in whole BPM instead of tenths, snapping the leftover
     * fraction away in the direction of the change. */
    now_ms += 20u;
    ui_encoder(HB_ENC_KNOB4, 1);
    focus_draw();
    CHECK(kr1_test_tempo_tenths() == 1230u, "fast tempo %u",
          (unsigned)kr1_test_tempo_tenths());
    CHECK(text_has("123 BPM"), "status line after tempo change");

    /* Reversing the knob always uses the fine step. */
    now_ms += 5u;
    ui_encoder(HB_ENC_KNOB4, -1);
    focus_draw();
    CHECK(kr1_test_tempo_tenths() == 1229u, "reversed tempo %u",
          (unsigned)kr1_test_tempo_tenths());

    /* A fast decrease also lands on a whole BPM, rounding down. */
    now_ms += 20u;
    ui_encoder(HB_ENC_KNOB4, -1);
    focus_draw();
    CHECK(kr1_test_tempo_tenths() == 1200u, "fast decrease tempo %u",
          (unsigned)kr1_test_tempo_tenths());

    ui_encoder(HB_ENC_KNOB1, 1);
    now_ms += 50u;
    focus_draw();
    CHECK(line_slanted == 8u, "swing knob drew %u slanted lines",
          (unsigned)line_slanted);
    CHECK(text_has("SWING"), "swing caption");
    CHECK(text_has("SWING 67%"), "swing value");

    ui_encoder(HB_ENC_KNOB2, 1);
    now_ms += 50u;
    focus_draw();
    CHECK(line_slanted == 8u, "master knob drew %u slanted lines",
          (unsigned)line_slanted);
    CHECK(text_has("MASTER"), "master caption");

    ui_button(HB_BTN_SEL);                     /* MAIN -> VOL 1 */
    focus_draw();
    CHECK(text_has("INSTRUMENTS VOLUME"), "volume mode header");

    /* Group knobs update the mixer in place: turning two before a draw keeps
     * the mixer view and repaints only the two columns. */
    ui_encoder(HB_ENC_KNOB1, 1);
    ui_encoder(HB_ENC_KNOB2, 1);
    now_ms += 50u;
    focus_draw();
    CHECK(line_slanted == 0u, "mixer knobs drew %u knob lines",
          (unsigned)line_slanted);
    CHECK(!text_has(" - VOLUME"), "mixer knob opened the focus caption");
    CHECK(pixel_count > 0u, "mixer columns were not updated");

    ui_button(HB_BTN_FX);                      /* VOLUME -> PAN */
    focus_draw();
    CHECK(text_has("INSTRUMENTS PAN"), "pan mode header");

    ui_encoder(HB_ENC_KNOB1, 1);
    now_ms += 50u;
    focus_draw();
    CHECK(line_slanted == 0u, "pan knob drew %u knob lines",
          (unsigned)line_slanted);
    CHECK(!text_has(" - PAN"), "pan knob opened the focus caption");
    hb_module.release();
}

static void test_shared_top(void)
{
    boot_idle();

    /* Switching to a knob view whose top strip is unchanged leaves the beat
     * lamps, rhythm name and status line alone instead of repainting them. */
    ui_encoder(HB_ENC_KNOB2, 1);               /* master, not part of the top */
    now_ms += 50u;
    capture_reset();
    hb_module.draw(0u);
    CHECK(!full_fill, "knob view repainted the whole screen");
    CHECK(!text_has("ROCK 1"), "knob view redrew the rhythm name");
    CHECK(!text_has("120 BPM"), "knob view redrew the status line");
    CHECK(text_has("MASTER"), "knob view did not draw its caption");

    /* Returning to the main screen keeps the shared top strip as well. */
    ui_button(HB_BTN_HOME);
    now_ms += 50u;
    capture_reset();
    hb_module.draw(0u);
    CHECK(!full_fill, "main view repainted the whole screen");
    CHECK(!text_has("ROCK 1"), "main view redrew the rhythm name");
    CHECK(!text_has("120 BPM"), "main view redrew the status line");
    hb_module.release();
}

/* ---- persistence ---------------------------------------------------- */

static void test_persistence(void)
{
    kr1_settings_t rec;

    /* Rhythm, tempo and swing changes wait for SAVE. */
    module_init();
    ui_encoder(HB_ENC_KNOB1, 25);              /* swing 50 -> 100 */
    drain_block();
    now_ms = 3000u;
    hb_module.draw(1u);
    hb_module.release();
    CHECK(save_len == 0u, "swing was saved without SAVE");

    /* The mixer autosaves about 2 s after the last change while stopped,
     * but it keeps the last SAVEd rhythm instead of the selected one. */
    module_init();
    goto_rhythm(5u, KRYPTON_VARIATION_B);
    set_group_controls(80u, 60u);
    now_ms = 3000u;
    hb_module.draw(1u);
    hb_module.release();
    CHECK(save_len > 0u, "mixer was not autosaved");
    CHECK(kr1_settings_load(&host, &rec) == 1, "autosaved record did not load");
    CHECK(rec.group_vol_pct[0] == 80u && rec.group_pan_pct[0] == 60u,
          "autosaved mixer %u/%u", (unsigned)rec.group_vol_pct[0],
          (unsigned)rec.group_pan_pct[0]);
    CHECK(rec.rhythm == KR1_DEFAULT_RHYTHM,
          "autosave stored the selected rhythm %04x", (unsigned)rec.rhythm);

    /* SAVE is ignored while the transport runs. */
    module_init();
    now_ms = 0u;
    hb_module.draw(1u);                        /* idle screen */
    now_ms = 1000u;
    hb_module.draw(0u);                        /* idle screen */
    ui_button(HB_BTN_PLAY);
    drain_block();
    capture_reset();
    ui_button(HB_BTN_SAVE);
    now_ms = 1100u;
    hb_module.draw(0u);
    CHECK(save_len == 0u, "SAVE ran while playing");
    CHECK(!text_has("SAVED"), "SAVE note while playing");
    ui_button(HB_BTN_PLAY);
    drain_block();

    /* SAVE writes the whole record and acknowledges it on screen. */
    module_init();
    now_ms = 0u;
    hb_module.draw(1u);                        /* idle screen */
    now_ms = 1000u;
    hb_module.draw(0u);                        /* idle screen */
    ui_encoder(HB_ENC_KNOB1, 25);              /* swing 50 -> 100 */
    now_ms += 150u;
    ui_encoder(HB_ENC_KNOB4, 1);               /* tempo 120 -> 120.1 */
    now_ms += 150u;
    ui_encoder(HB_ENC_KNOB4, 1);               /* tempo 120.1 -> 120.2 */
    ui_button(HB_BTN_SEL);                     /* MAIN -> VOL 1, session only */
    drain_block();
    capture_reset();
    ui_button(HB_BTN_SAVE);
    now_ms = 1100u;
    hb_module.draw(0u);
    CHECK(save_len > 0u, "SAVE did not save settings");
    CHECK(text_has("SAVED"), "SAVE did not show the feedback note");
    now_ms = 2700u;
    capture_reset();
    hb_module.draw(0u);
    CHECK(!text_has("SAVED"), "SAVE note did not expire");
    hb_module.release();

    module_init_keep();                        /* loads the saved record */
    now_ms = 0u;
    hb_module.draw(1u);
    now_ms = 2000u;
    hb_module.draw(0u);
    CHECK(text_has("SWING 71%"), "saved swing not restored");
    CHECK(!text_has("INSTRUMENTS VOLUME"), "saved page was restored");
    CHECK(kr1_test_tempo_tenths() == 1202u, "saved fractional tempo %u",
          (unsigned)kr1_test_tempo_tenths());
    hb_module.release();
}

int main(void)
{
    test_defaults();
    test_settings_record();
    test_golden_render();
    test_levels();
    test_group_masks();
    test_abc();
    test_long_press_unlatched();
    test_led_resync();
    test_button_leds();
    test_ext_sync_arm_stop();
    test_ext_sync_gate();
    test_ext_clock_step();
    test_ext_seq_fill();
    test_ext_seq_stale_running();
    test_presets_wrap();
    test_focus_view();
    test_shared_top();
    test_persistence();

    if (failures) {
        fprintf(stderr, "%d test(s) failed\n", failures);
        return 1;
    }
    printf("all KR-1 tests passed\n");
    return 0;
}
