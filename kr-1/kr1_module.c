/* SPDX-License-Identifier: GPL-3.0-only */
/* KR-1: the Korg KR-55 rhythm machine as an fm1-dock module.
 *
 * Phase 1: a playable drum machine with the minimum usable panel screen.
 * libkrypton owns the sound; this file only hands it settings from the main
 * loop through a request mailbox and publishes the pattern view back for the
 * display. The first version is deliberately built without reverb support:
 * KRYPTON_FX_REVERB is not defined, so FX will cycle VOLUME and PAN only in a
 * later phase.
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

static void mark_dirty(void)
{
    dirty = 1u;
    t_dirty = H->ms();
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
    default:
        break;
    }
}

static void publish_if_needed(void)
{
    struct krypton_pattern_view view;
    uint32_t running;

    if (!ctx)
        return;
    running = (uint32_t)krypton_running(ctx);
    /* While stopped, do not poll the pattern view: the UI has nothing to
     * animate. One snapshot on the running -> stopped edge keeps its state
     * current. */
    if (running || was_running) {
        if (krypton_get_pattern_view(ctx, &view))
            kr1_snapshot_publish(&view);
    }
    was_running = running;
}

static void render(int32_t *out, uint32_t n)
{
    kr1_request_t r;

    if (kr1_request_take(&r))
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
    t_dirty = H->ms();
    H->led(HB_BTN_PLAY, 0u);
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
    was_running = 0u;
    run_want = 0u;
}

static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    int32_t v;

    switch (HB_EV_KIND(ev)) {
    case HB_EV_BTN_DOWN:
        if (id == HB_BTN_PLAY) {
            run_want = !run_want;
            kr1_request_post(run_want ? KR1_REQ_START : KR1_REQ_STOP, 0, 0);
            H->led(HB_BTN_PLAY, run_want ? 1u : 0u);
        }
        break;
    case HB_EV_ENC:
        switch (id) {
        case HB_ENC_KNOB4:                  /* tempo */
            v = (int32_t)set.tempo_bpm + 2 * arg;
            if (v < 38)
                v = 38;
            else if (v > 380)
                v = 380;
            if ((uint16_t)v != set.tempo_bpm || set.tempo_frac_q16 != 0u) {
                set.tempo_bpm = (uint16_t)v;
                set.tempo_frac_q16 = 0u;
                kr1_request_post(KR1_REQ_TEMPO, v, 0);
                mark_dirty();
            }
            break;
        case HB_ENC_KNOB2:                  /* master volume */
            v = (int32_t)set.master_pct + 2 * arg;
            if (v < 0)
                v = 0;
            else if (v > 100)
                v = 100;
            if ((uint8_t)v != set.master_pct) {
                set.master_pct = (uint8_t)v;
                kr1_request_post(KR1_REQ_MASTER, v, 0);
                mark_dirty();
            }
            break;
        case HB_ENC_KNOB1:                  /* swing amount */
            v = (int32_t)set.swing_pct + 2 * arg;
            if (v < 0)
                v = 0;
            else if (v > 100)
                v = 100;
            if ((uint8_t)v != set.swing_pct) {
                set.swing_pct = (uint8_t)v;
                kr1_request_post(KR1_REQ_SWING,
                                 kr1_pct_q16((uint32_t)v), 0);
                mark_dirty();
            }
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

static void draw(uint32_t full)
{
    kr1_snapshot_t s;

    if (kr1_snapshot_take(&s))
        snapshot = s;
    kr1_display_draw(&set, &snapshot, full);

    /* Save from the main loop only, debounced and only while stopped: a
     * flash erase would stall audio if it ran during playback. */
    if (dirty && !run_want && H->ms() - t_dirty > 2000u) {
        dirty = 0u;
        kr1_settings_save(H, &set);
    }
}

HB_DESC = {HB_ABI, "KR-1", init, release, 0, 0, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL, 0};
