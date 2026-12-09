/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>

#include "kr1_mailbox.h"

/* A sequence counter makes each record a seqlock: the writer makes it odd,
 * writes the fields, then makes it even; the reader retries if the sequence
 * changed under it. The audio interrupt is the only reader of requests and
 * the only writer of snapshots. */
static kr1_request_t request;
static kr1_snapshot_t snapshot;
static volatile uint32_t snapshot_seq;

void kr1_request_post(uint32_t kind, int32_t a, int32_t b)
{
    uint32_t seq = request.seq;

    request.seq = seq + 1u;
    __asm__ volatile("" ::: "memory");
    request.kind = kind;
    request.a = a;
    request.b = b;
    __asm__ volatile("" ::: "memory");
    request.seq = seq + 2u;
}

int kr1_request_take(kr1_request_t *out)
{
    uint32_t seq = request.seq;

    if (seq & 1u)
        return 0;
    out->kind = request.kind;
    out->a = request.a;
    out->b = request.b;
    __asm__ volatile("" ::: "memory");
    return request.seq == seq;
}

void kr1_snapshot_clear(void)
{
    uint32_t i;
    uint32_t seq = snapshot_seq;

    snapshot_seq = seq + 1u;
    __asm__ volatile("" ::: "memory");
    snapshot.group = KRYPTON_GROUP_1_WALTZ;
    snapshot.variation = KRYPTON_VARIATION_A;
    snapshot.group_buttons = 1u;
    snapshot.variation_buttons = KRYPTON_VARIATION_A;
    snapshot.step_count = 0u;
    snapshot.beats_per_measure = 0u;
    snapshot.intro_available = 0u;
    snapshot.fill_available = 0u;
    snapshot.running = 0u;
    snapshot.phase = KRYPTON_PLAY_MAIN;
    snapshot.step = 0u;
    snapshot.step_length = 0u;
    snapshot.lamps = 0u;
    for (i = 0; i < KRYPTON_PATTERN_MAX_STEPS; i++)
        snapshot.step_voices[i] = 0u;
    __asm__ volatile("" ::: "memory");
    snapshot_seq = seq + 2u;
}

void kr1_snapshot_publish(const struct krypton_pattern_view *view)
{
    uint32_t i;
    uint32_t seq = snapshot_seq;

    snapshot_seq = seq + 1u;
    __asm__ volatile("" ::: "memory");
    snapshot.group = (uint32_t)view->group;
    snapshot.variation = (uint32_t)view->variation;
    snapshot.group_buttons = view->group_buttons;
    snapshot.variation_buttons = view->variation_buttons;
    snapshot.step_count = view->step_count;
    snapshot.beats_per_measure = view->beats_per_measure;
    snapshot.intro_available = view->intro_available;
    snapshot.fill_available = view->fill_available;
    snapshot.running = view->running;
    snapshot.phase = (uint32_t)view->phase;
    snapshot.step = view->step;
    snapshot.step_length = view->step_length;
    snapshot.lamps = view->lamps;
    for (i = 0; i < KRYPTON_PATTERN_MAX_STEPS; i++)
        snapshot.step_voices[i] = view->step_voices[i];
    __asm__ volatile("" ::: "memory");
    snapshot_seq = seq + 2u;
}

int kr1_snapshot_take(kr1_snapshot_t *out)
{
    uint32_t i;
    uint32_t seq = snapshot_seq;

    if (seq & 1u)
        return 0;
    out->group = snapshot.group;
    out->variation = snapshot.variation;
    out->group_buttons = snapshot.group_buttons;
    out->variation_buttons = snapshot.variation_buttons;
    out->step_count = snapshot.step_count;
    out->beats_per_measure = snapshot.beats_per_measure;
    out->intro_available = snapshot.intro_available;
    out->fill_available = snapshot.fill_available;
    out->running = snapshot.running;
    out->phase = snapshot.phase;
    out->step = snapshot.step;
    out->step_length = snapshot.step_length;
    out->lamps = snapshot.lamps;
    for (i = 0; i < KRYPTON_PATTERN_MAX_STEPS; i++)
        out->step_voices[i] = snapshot.step_voices[i];
    __asm__ volatile("" ::: "memory");
    return snapshot_seq == seq;
}
