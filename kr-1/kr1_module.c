/* SPDX-License-Identifier: GPL-3.0-only */
/* KR-1: the Korg KR-55 rhythm machine as an fm1-dock module.
 *
 * Phases 0-3: the dry engine, the rhythm-selection panel, the mixer pages and
 * the knob focus view. libkrypton owns the sound; this file only hands it
 * settings from the main loop through a request mailbox and publishes the
 * pattern view back for the display. The first version is deliberately built
 * without reverb support: KRYPTON_FX_REVERB is not defined, so FX cycles
 * VOLUME and PAN only.
 */
#include "hb_module.h"
#include "krypton.h"
#include "kr1_arena.h"
#include "kr1_assets.h"
#include "kr1_display.h"
#include "kr1_mailbox.h"
#include "kr1_settings.h"

#define KR1_BLOCK 256u
#define KR1_SAMPLE_RATE 44100u

static const hb_host_t *H;
static krypton_context ctx;
static int16_t scratch[2u * KR1_BLOCK];
static uint32_t was_running;

static kr1_settings_t set;
static kr1_snapshot_t snapshot;
static uint32_t run_want;
static uint32_t dirty;
static uint32_t t_dirty;
/* Bumped by ui() for every selection or intro/fill change. render() polls the
 * pattern view when it sees a value it has not polled for yet; a monotonic
 * counter cannot lose an update the way a clear-on-read flag can. */
static volatile uint32_t snapshot_want;
static uint32_t snapshot_seen;

/* The sixteen white keys of F3..G5, left to right, are groups 1..16. The
 * black keys (group -1) are not rhythm selectors. */
static const int8_t KEY_TO_GROUP[27] = {
    0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1,
    8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15
};
static const uint8_t GROUP_TO_KEY[16] = {
    0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26
};

/* The right-hand black keys MONO, POLY and F#5 are A/B/C; the OP4/OP5 pair
 * is the two-position swing ONLY/ALL switch. GLO is reserved for the future
 * global/MIDI menu. */
static const uint8_t ABC_KEY[3] = { 20u, 22u, 25u };
static const uint32_t ABC_VARIATION[3] = {
    KRYPTON_VARIATION_A, KRYPTON_VARIATION_B, KRYPTON_VARIATION_C
};
#define SWING_KEY_ONLY 8u                       /* OP4, C#4 */
#define SWING_KEY_ALL 10u                       /* OP5, D#4 */

#define KR1_ABC_HOLD_MS 500u
#define KR1_DETAIL_TAP_MS 500u
#define KR1_PRESETS_TIMEOUT_MS 1500u
#define KR1_FOCUS_TIMEOUT_MS 1800u

static uint16_t key_mask;                       /* rhythm keys held, group bit n = group n+1 */
static uint32_t abc_down;                       /* A/B/C banks held, KRYPTON_VARIATION_* bits */
static uint32_t abc_peak;                       /* union held during the current A/B/C gesture */
static uint32_t abc_down_ms[3];

static uint32_t detail_active;
static uint32_t detail_group;
static uint32_t detail_t0;

static uint32_t presets_active;
static uint32_t presets_index;
static uint32_t presets_t0;

static uint16_t led_mask;
static uint32_t led_variation = ~0u;
static uint32_t led_swing_mode = ~0u;

/* Knob focus view: which knob was turned last and when, so it returns to the
 * idle screen on a timeout. The page and FX mode themselves are persisted. */
static uint32_t focus_kind;
static uint32_t focus_group;
static uint32_t focus_t0;

static kr1_view_t ui_view;

static void mark_dirty(void)
{
    dirty = 1u;
    t_dirty = H->ms();
}

static uint32_t cur_group(void)
{
    return ((uint32_t)set.rhythm >> 4) & 0x0Fu;
}

static uint32_t cur_variation(void)
{
    return (uint32_t)set.rhythm & 0x0Fu;
}

static uint32_t highest_group(uint16_t mask)
{
    uint32_t g = 0u;
    while (mask >> (g + 1u))
        g++;
    return g;
}

static uint32_t variation_index(uint32_t variation)
{
    if (variation == KRYPTON_VARIATION_C)
        return 2u;
    if (variation == KRYPTON_VARIATION_B)
        return 1u;
    return 0u;
}

/* The library's A/B/C priority chain: C beats B beats A. */
static uint32_t resolve_variation(uint32_t mask)
{
    if (mask & KRYPTON_VARIATION_C)
        return KRYPTON_VARIATION_C;
    if (mask & KRYPTON_VARIATION_B)
        return KRYPTON_VARIATION_B;
    if (mask & KRYPTON_VARIATION_A)
        return KRYPTON_VARIATION_A;
    return KRYPTON_VARIATION_NONE;
}

static void request_snapshot(void)
{
    snapshot_want = snapshot_want + 1u;
}

static void set_selection(uint32_t group, uint32_t variation)
{
    if (group > 15u)
        group = 15u;
    set.rhythm = (uint16_t)((group << 4) | (variation & 0x0Fu));
}

static void post_select_mask(uint32_t variation)
{
    uint16_t mask = key_mask;
    if (mask == 0u)
        mask = (uint16_t)(1u << cur_group());
    kr1_request_post(KR1_REQ_SELECT, mask, (int32_t)variation);
    request_snapshot();
}

static void post_select(void)
{
    post_select_mask(cur_variation());
}

static void focus_show(uint32_t kind, uint32_t group)
{
    focus_kind = kind;
    focus_group = group;
    focus_t0 = H->ms();
    mark_dirty();
}

/* The knob a group page's KNOB1..3 drives: groups 1-3 on page 1, 4-6 on
 * page 2, zero-based. */
static uint32_t page_group_base(void)
{
    return set.page == 2u ? 3u : 0u;
}

static void post_group_value(uint32_t group)
{
    uint32_t pct = set.fx_mode == 1u ? set.group_pan_pct[group]
                                    : set.group_vol_pct[group];
    kr1_request_post(set.fx_mode == 1u ? KR1_REQ_GROUP_PAN
                                      : KR1_REQ_GROUP_VOLUME,
                     (int32_t)group, (int32_t)pct);
}

static uint32_t preset_index_from_rhythm(void)
{
    return cur_group() * 3u + variation_index(cur_variation());
}

static void update_key_leds(uint32_t running)
{
    uint16_t mask = running ? key_mask : 0u;
    uint32_t g;

    /* While running the held keys light as performance lamps; with none held,
     * and while stopped, the selected rhythm's key stays lit. */
    if (mask == 0u)
        mask = (uint16_t)(1u << cur_group());
    if (mask == led_mask)
        return;
    for (g = 0u; g < 16u; g++)
        H->led(HB_LED_KEY(GROUP_TO_KEY[g]),
               (mask >> g) & 1u ? 1u : 0u);
    led_mask = mask;
}

/* A/B/C and swing show their state on the black keys' LEDs, on or off the
 * transport: they are settings, not performance lamps. */
static void update_control_leds(void)
{
    uint32_t var = cur_variation();
    uint32_t mode = set.swing_mode == KRYPTON_SWING_ALL_RHYTHMS ? 1u : 0u;
    uint32_t i;

    if (var != led_variation) {
        for (i = 0u; i < 3u; i++)
            H->led(HB_LED_KEY(ABC_KEY[i]),
                   var == ABC_VARIATION[i] ? 1u : 0u);
        led_variation = var;
    }
    if (mode != led_swing_mode) {
        H->led(HB_LED_KEY(SWING_KEY_ONLY), mode == 0u ? 1u : 0u);
        H->led(HB_LED_KEY(SWING_KEY_ALL), mode == 1u ? 1u : 0u);
        led_swing_mode = mode;
    }
}

static void apply_request(const kr1_request_t *r)
{
    if (!ctx)
        return;
    switch (r->kind) {
    case KR1_REQ_START:
        krypton_start(ctx);
        break;
    case KR1_REQ_STOP:
        krypton_stop(ctx);
        break;
    case KR1_REQ_RHYTHM:
        krypton_select_rhythm(ctx, (uint32_t)r->a);
        break;
    case KR1_REQ_TEMPO:
        krypton_set_tempo(ctx, (uint16_t)r->a, (uint16_t)r->b);
        break;
    case KR1_REQ_SWING:
        krypton_set_swing(ctx, r->a);
        break;
    case KR1_REQ_SWING_MODE:
        if (r->a == KRYPTON_SWING_ONLY ||
            r->a == KRYPTON_SWING_ALL_RHYTHMS)
            krypton_set_swing_mode(ctx, (krypton_swing_mode)r->a);
        break;
    case KR1_REQ_MASTER:
        krypton_set_master_volume(ctx, kr1_pct_q16((uint32_t)r->a));
        break;
    case KR1_REQ_GROUP_VOLUME:
        if (r->a >= 0 && r->a < KRYPTON_VOLUME_GROUP_COUNT)
            krypton_set_group_volume(ctx, (krypton_volume_group)r->a,
                                     kr1_pct_q16((uint32_t)r->b));
        break;
    case KR1_REQ_GROUP_PAN:
        if (r->a >= 0 && r->a < KRYPTON_VOLUME_GROUP_COUNT)
            krypton_set_group_pan(ctx, (krypton_volume_group)r->a,
                                  kr1_pct_q16((uint32_t)r->b));
        break;
    case KR1_REQ_INTRO_FILL:
        krypton_intro_fill(ctx);
        break;
    case KR1_REQ_SELECT:
        krypton_select_rhythms(ctx, (uint32_t)r->a,
                               (krypton_variation)r->b);
        break;
    default:
        break;
    }
}

static void publish_if_needed(void)
{
    struct krypton_pattern_view view;
    uint32_t running;
    uint32_t want;

    if (!ctx)
        return;
    running = (uint32_t)krypton_running(ctx);
    want = snapshot_want;
    /* While stopped, do not poll the pattern view: the UI has nothing to
     * animate. Poll on the running -> stopped edge and once for each
     * selection change so the intro/fill lamps and playhead stay current. */
    if (running || was_running || want != snapshot_seen) {
        snapshot_seen = want;
        if (krypton_get_pattern_view(ctx, &view))
            kr1_snapshot_publish(&view);
    }
    was_running = running;
}

static void render(int32_t *out, uint32_t n)
{
    kr1_request_t r;

    while (kr1_request_take(&r))
        apply_request(&r);
    if (!ctx)
        return;
    while (n > 0u) {
        uint32_t frames = n > KR1_BLOCK ? KR1_BLOCK : n;
        uint32_t i;

        krypton_process(ctx, scratch, frames);
        for (i = 0; i < 2u * frames; i++)
            out[i] += (int32_t)scratch[i];
        out += 2u * frames;
        n -= frames;
    }
    publish_if_needed();
}

static void apply_all_settings(void)
{
    uint32_t g;

    krypton_select_rhythm(ctx, set.rhythm);
    krypton_set_tempo(ctx, set.tempo_bpm, set.tempo_frac_q16);
    krypton_set_swing(ctx, kr1_pct_q16(set.swing_pct));
    krypton_set_swing_mode(ctx, set.swing_mode == KRYPTON_SWING_ALL_RHYTHMS
                                     ? KRYPTON_SWING_ALL_RHYTHMS
                                     : KRYPTON_SWING_ONLY);
    krypton_set_master_volume(ctx, kr1_pct_q16(set.master_pct));
    for (g = 0; g < KRYPTON_VOLUME_GROUP_COUNT; g++) {
        krypton_set_group_volume(ctx, (krypton_volume_group)g,
                                 kr1_pct_q16(set.group_vol_pct[g]));
        krypton_set_group_pan(ctx, (krypton_volume_group)g,
                              kr1_pct_q16(set.group_pan_pct[g]));
    }
}

static int init(const hb_host_t *h)
{
    uint32_t group, variation;

    H = h;
    if (ctx) {
        krypton_stop(ctx);
        krypton_destroy_context(ctx);
        ctx = 0;
    }
    /* The host has cleared .bss, so the library's once-only sine table is
     * gone too: start the arena from zero for this session. */
    kr1_arena_reset();
    kr1_request_reset();
    (void)kr1_settings_load(H, &set);
    /* The mixer page is a session view, not something to restore: a module
     * start always shows the rhythm keys. */
    set.page = 0u;

    ctx = krypton_create_context(KR1_SAMPLE_RATE);
    if (!ctx) {
        H->log("kr1: no context (arena full?)");
        return 1;
    }

    apply_all_settings();
    krypton_stop(ctx);
    group = ((uint32_t)set.rhythm >> 4) & 0x0Fu;
    variation = (uint32_t)set.rhythm & 0x0Fu;
    /* Seed the snapshot once, stopped: render() cannot run before init()
     * returns, so reading the engine here is safe. This fills the intro/fill
     * availability and the lamp bits the cleared snapshot would leave dark. */
    kr1_snapshot_clear(group, variation);
    {
        struct krypton_pattern_view view;
        if (krypton_get_pattern_view(ctx, &view))
            kr1_snapshot_publish(&view);
        (void)kr1_snapshot_take(&snapshot);
    }

    was_running = 0u;
    run_want = 0u;
    dirty = 0u;
    snapshot_want = 0u;
    snapshot_seen = 0u;
    t_dirty = H->ms();
    key_mask = 0u;
    abc_down = 0u;
    abc_peak = 0u;
    abc_down_ms[0] = abc_down_ms[1] = abc_down_ms[2] = 0u;
    detail_active = 0u;
    detail_group = 0u;
    presets_active = 0u;
    presets_index = 0u;
    led_mask = 0u;
    led_variation = ~0u;
    led_swing_mode = ~0u;
    focus_kind = KR1_FOCUS_NONE;
    focus_group = 0u;
    focus_t0 = 0u;
    ui_view.detail_active = 0u;
    ui_view.detail_group = 0u;
    ui_view.presets_active = 0u;
    ui_view.presets_index = 0u;
    ui_view.focus_kind = KR1_FOCUS_NONE;
    ui_view.focus_group = 0u;
    {
        uint32_t g;
        for (g = 0u; g < 16u; g++)
            H->led(HB_LED_KEY(GROUP_TO_KEY[g]), 0u);
    }
    H->led(HB_BTN_PLAY, 0u);
    update_key_leds(0u);
    update_control_leds();
    kr1_display_reset(H);

    H->log_u32("kr1: arena used ", (uint32_t)kr1_arena_used());
    H->log_u32("kr1: rhythm ", (uint32_t)set.rhythm);
    H->log_u32("kr1: tempo ", (uint32_t)set.tempo_bpm);
    H->log("kr1: ready, dry build (no reverb)");
    return 0;
}

static void release(void)
{
    if (ctx) {
        krypton_stop(ctx);
        krypton_destroy_context(ctx);
        ctx = 0;
    }
    if (dirty) {
        dirty = 0u;
        kr1_settings_save(H, &set);
    }
    H->led(HB_BTN_PLAY, 0u);
    {
        uint32_t g;
        for (g = 0u; g < 16u; g++)
            H->led(HB_LED_KEY(GROUP_TO_KEY[g]), 0u);
        for (g = 0u; g < 3u; g++)
            H->led(HB_LED_KEY(ABC_KEY[g]), 0u);
    }
    H->led(HB_LED_KEY(SWING_KEY_ONLY), 0u);
    H->led(HB_LED_KEY(SWING_KEY_ALL), 0u);
    led_mask = 0u;
    led_variation = ~0u;
    led_swing_mode = ~0u;
    was_running = 0u;
    run_want = 0u;
}

static int32_t abc_key_index(uint32_t id)
{
    uint32_t i;
    for (i = 0u; i < 3u; i++)
        if (id == ABC_KEY[i])
            return (int32_t)i;
    return -1;
}

static void abc_press(uint32_t i)
{
    if (abc_down == 0u)
        abc_peak = 0u;
    abc_down |= 1u << i;
    abc_peak |= 1u << i;
    abc_down_ms[i] = H->ms();
}

static void abc_up(uint32_t i)
{
    uint32_t held;

    if (!(abc_down & (1u << i)))
        return;
    abc_down &= ~(1u << i);
    held = H->ms() - abc_down_ms[i];
    /* A long press on the latched bank releases it; a bank still held
     * underneath takes over. A short release keeps the highest variation of
     * the gesture latched, so the result does not depend on release order. */
    if (held >= KR1_ABC_HOLD_MS && cur_variation() == ABC_VARIATION[i])
        abc_peak &= ~(1u << i);
    set_selection(cur_group(), resolve_variation(abc_peak));
    post_select_mask(abc_peak);
    mark_dirty();
}

static void set_swing_mode(uint32_t mode)
{
    if (mode != KRYPTON_SWING_ONLY && mode != KRYPTON_SWING_ALL_RHYTHMS)
        return;
    if (set.swing_mode == mode)
        return;
    set.swing_mode = (uint8_t)mode;
    kr1_request_post(KR1_REQ_SWING_MODE, (int32_t)mode, 0);
    mark_dirty();
}

static void key_down(uint32_t id)
{
    int32_t g, a;

    presets_active = 0u;
    focus_kind = KR1_FOCUS_NONE;
    a = abc_key_index(id);
    if (a >= 0) {
        abc_press((uint32_t)a);
        return;
    }
    if (id == SWING_KEY_ONLY || id == SWING_KEY_ALL) {
        set_swing_mode(id == SWING_KEY_ALL ? KRYPTON_SWING_ALL_RHYTHMS
                                           : KRYPTON_SWING_ONLY);
        return;
    }
    if (id >= 27u)
        return;
    g = KEY_TO_GROUP[id];
    if (g < 0)
        return;                             /* the other black keys are inert */
    key_mask |= (uint16_t)(1u << (uint32_t)g);
    set_selection(highest_group(key_mask), cur_variation());
    post_select();
    detail_active = 1u;
    detail_group = (uint32_t)g;
    detail_t0 = H->ms();
    mark_dirty();
}

static void key_up(uint32_t id)
{
    int32_t g, a;
    uint16_t was;

    a = abc_key_index(id);
    if (a >= 0) {
        abc_up((uint32_t)a);
        return;
    }
    if (id == SWING_KEY_ONLY || id == SWING_KEY_ALL)
        return;
    if (id >= 27u)
        return;
    g = KEY_TO_GROUP[id];
    if (g < 0)
        return;
    was = key_mask;
    key_mask &= (uint16_t)~(1u << (uint32_t)g);
    /* Releasing the last key keeps the group that was playing; releasing one
     * of several keeps the library's highest-remaining resolution. */
    set_selection(key_mask ? highest_group(key_mask)
                           : (was ? highest_group(was) : cur_group()),
                  cur_variation());
    post_select();
    if (key_mask)
        detail_group = highest_group(key_mask);
    detail_t0 = H->ms();
    mark_dirty();
}

static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    int32_t v;

    switch (HB_EV_KIND(ev)) {
    case HB_EV_BTN_DOWN:
        detail_active = 0u;
        presets_active = 0u;
        focus_kind = KR1_FOCUS_NONE;
        if (id == HB_BTN_HOME) {
            /* HOME is ours on a short press; a 1.5 s hold alone is the host's
             * module picker. Return to the rhythm-key page from any view. */
            set.page = 0u;
            mark_dirty();
        } else if (id == HB_BTN_PLAY) {
            run_want = !run_want;
            kr1_request_post(run_want ? KR1_REQ_START : KR1_REQ_STOP, 0, 0);
            H->led(HB_BTN_PLAY, run_want ? 1u : 0u);
        } else if (id == HB_BTN_SEQ) {
            /* A stopped intro/fill press starts the transport, so the next
             * PLAY press must stop it instead of restarting from step 1. */
            if (!run_want) {
                run_want = 1u;
                H->led(HB_BTN_PLAY, 1u);
            }
            kr1_request_post(KR1_REQ_INTRO_FILL, 0, 0);
            request_snapshot();
        } else if (id == HB_BTN_SEL) {
            set.page = (uint8_t)((set.page + 1u) % 3u);
            mark_dirty();
        } else if (id == HB_BTN_FX) {
            /* Only the volume pages have a parameter mode: the main page's
             * knobs are swing, master, a spare and tempo. */
            if (set.page != 0u) {
                set.fx_mode = (uint8_t)((set.fx_mode + 1u) % 2u);
                mark_dirty();
            }
        }
        /* HB_BTN_GLO is reserved for the future global/MIDI menu. */
        break;
    case HB_EV_KEY_DOWN:
        key_down(id);
        break;
    case HB_EV_KEY_UP:
        key_up(id);
        break;
    case HB_EV_ENC:
        if (id == HB_ENC_PRESETS) {
            int32_t idx = presets_active
                              ? (int32_t)presets_index
                              : (int32_t)preset_index_from_rhythm();
            uint32_t g, var;

            idx += arg;
            while (idx < 0)
                idx += 48;
            idx %= 48;
            presets_index = (uint32_t)idx;
            presets_active = 1u;
            presets_t0 = H->ms();
            detail_active = 0u;
            focus_kind = KR1_FOCUS_NONE;
            key_mask = 0u;
            g = (uint32_t)idx / 3u;
            var = 1u << ((uint32_t)idx % 3u);   /* A=1, B=2, C=4 */
            set_selection(g, var);
            kr1_request_post(KR1_REQ_RHYTHM, (int32_t)set.rhythm, 0);
            request_snapshot();
            mark_dirty();
            break;
        }
        detail_active = 0u;
        presets_active = 0u;
        if (id == HB_ENC_KNOB4) {           /* tempo on every page */
            v = (int32_t)set.tempo_bpm + 2 * arg;
            if (v < 38)
                v = 38;
            else if (v > 380)
                v = 380;
            focus_show(KR1_FOCUS_TEMPO, 0u);
            if ((uint16_t)v != set.tempo_bpm || set.tempo_frac_q16 != 0u) {
                set.tempo_bpm = (uint16_t)v;
                set.tempo_frac_q16 = 0u;
                kr1_request_post(KR1_REQ_TEMPO, v, 0);
                mark_dirty();
            }
            break;
        }
        /* KNOB1..3: swing, master and the spare on the main page; the three
         * group controls of the current page on the volume pages. */
        if (id < HB_ENC_KNOB1 || id > HB_ENC_KNOB3)
            break;
        if (set.page == 0u) {
            if (id == HB_ENC_KNOB1) {       /* swing amount */
                v = (int32_t)set.swing_pct + 2 * arg;
                if (v < 0)
                    v = 0;
                else if (v > 100)
                    v = 100;
                focus_show(KR1_FOCUS_SWING, 0u);
                if ((uint8_t)v != set.swing_pct) {
                    set.swing_pct = (uint8_t)v;
                    kr1_request_post(KR1_REQ_SWING,
                                     kr1_pct_q16((uint32_t)v), 0);
                    mark_dirty();
                }
            } else if (id == HB_ENC_KNOB2) {   /* master volume */
                v = (int32_t)set.master_pct + 2 * arg;
                if (v < 0)
                    v = 0;
                else if (v > 100)
                    v = 100;
                focus_show(KR1_FOCUS_MASTER, 0u);
                if ((uint8_t)v != set.master_pct) {
                    set.master_pct = (uint8_t)v;
                    kr1_request_post(KR1_REQ_MASTER, v, 0);
                    mark_dirty();
                }
            }
            /* KNOB3 is spare on the main page. */
            break;
        }
        {
            uint32_t g = page_group_base() + (id - HB_ENC_KNOB1);
            uint8_t *val = set.fx_mode == 1u ? &set.group_pan_pct[g]
                                             : &set.group_vol_pct[g];
            v = (int32_t)*val + 2 * arg;
            if (v < 0)
                v = 0;
            else if (v > 100)
                v = 100;
            focus_show(KR1_FOCUS_GROUP, g);
            if ((uint8_t)v != *val) {
                *val = (uint8_t)v;
                post_group_value(g);
                mark_dirty();
            }
        }
        break;
    default:
        break;
    }
}

static void draw(uint32_t full)
{
    kr1_snapshot_t s;
    uint32_t now = H->ms();

    if (kr1_snapshot_take(&s))
        snapshot = s;

    if (detail_active && key_mask == 0u &&
        now - detail_t0 > KR1_DETAIL_TAP_MS)
        detail_active = 0u;
    if (presets_active && now - presets_t0 > KR1_PRESETS_TIMEOUT_MS)
        presets_active = 0u;
    if (focus_kind != KR1_FOCUS_NONE && now - focus_t0 > KR1_FOCUS_TIMEOUT_MS)
        focus_kind = KR1_FOCUS_NONE;

    update_key_leds(snapshot.running ? 1u : 0u);
    update_control_leds();

    ui_view.detail_active = detail_active;
    ui_view.detail_group = detail_group;
    ui_view.presets_active = presets_active;
    ui_view.presets_index = presets_index;
    ui_view.focus_kind = focus_kind;
    ui_view.focus_group = focus_group;
    kr1_display_draw(&set, &snapshot, &ui_view, full);

    /* Save from the main loop only, debounced and only while stopped: a
     * flash erase would stall audio if it ran during playback. */
    if (dirty && !run_want && !snapshot.running && now - t_dirty > 2000u) {
        dirty = 0u;
        kr1_settings_save(H, &set);
    }
}

HB_DESC = {HB_ABI, "KR-1", init, release, 0, 0, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL, 0};
