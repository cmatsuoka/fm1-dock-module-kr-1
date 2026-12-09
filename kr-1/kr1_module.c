/* SPDX-License-Identifier: GPL-3.0-only */
/* KR-1: the Korg KR-55 rhythm machine as an fm1-dock module.
 *
 * Phase 0 scaffold: create the dry libkrypton context, keep the audio path
 * running (silence while stopped), and exercise the request/snapshot
 * hand-off. The panel, rhythm selection and screen come in later phases.
 *
 * The first version is deliberately built without reverb support:
 * KRYPTON_FX_REVERB is not defined. FX will cycle VOLUME and PAN only.
 */
#include "hb_module.h"
#include "krypton.h"
#include "kr1_arena.h"
#include "kr1_assets.h"
#include "kr1_mailbox.h"

#define KR1_BLOCK 256u
#define KR1_SAMPLE_RATE 44100u

static const hb_host_t *H;
static krypton_context ctx;
static int16_t scratch[2u * KR1_BLOCK];
static uint32_t was_running;

static void log_assets(void)
{
    uint32_t w, h;
    (void)kr1_logo_bitmap(&w, &h);
    H->log_u32("kr1: logo ", w);
    H->log_u32("kr1: logo height ", h);
    (void)kr1_note_straight(&w, &h);
    H->log_u32("kr1: straight note ", w);
    (void)kr1_note_swung(&w, &h);
    H->log_u32("kr1: swung note ", w);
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
        if (r->a == KRYPTON_SWING_ONLY || r->a == KRYPTON_SWING_ALL_RHYTHMS)
            krypton_set_swing_mode(ctx, (krypton_swing_mode)r->a);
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

static int init(const hb_host_t *h)
{
    H = h;
    if (ctx) {
        krypton_stop(ctx);
        krypton_destroy_context(ctx);
        ctx = 0;
    }
    /* The host has cleared .bss, so the library's once-only sine table is
     * gone too: start the arena from zero for this session. */
    kr1_arena_reset();
    ctx = krypton_create_context(KR1_SAMPLE_RATE);
    if (!ctx) {
        H->log("kr1: no context (arena full?)");
        return 1;
    }

    krypton_select_rhythm(ctx, KRYPTON_RHYTHM_ROCK_1);
    krypton_set_tempo(ctx, 120u, 0u);
    krypton_stop(ctx);
    kr1_snapshot_clear();
    was_running = 0u;

    H->log_u32("kr1: arena used ", (uint32_t)kr1_arena_used());
    log_assets();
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
    was_running = 0u;
}

HB_DESC = {HB_ABI, "KR-1", init, release, 0, 0, render, 0, 0, 0, 0, 0, 0};
