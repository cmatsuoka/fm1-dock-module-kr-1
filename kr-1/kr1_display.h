/* SPDX-License-Identifier: GPL-3.0-only */
/* KR-1's screen: the splash and the idle/main rhythm screen. The display
 * never calls libkrypton. It reads the settings for the selected rhythm and
 * the tempo and the mailbox snapshot for the playhead, so everything it shows
 * is safe to read from the main loop while render() owns the engine. */
#ifndef KR1_DISPLAY_H
#define KR1_DISPLAY_H

#include <stdint.h>

#include "hb_module.h"
#include "kr1_mailbox.h"
#include "kr1_settings.h"

/* Transient screen state owned by the module's main loop: a held-key detail
 * view and the PRESETS browse overlay. Neither is persisted. */
typedef struct kr1_view {
    uint32_t detail_active;
    uint32_t detail_group;                      /* 0..15 */
    uint32_t presets_active;
    uint32_t presets_index;                     /* 0..47 */
} kr1_view_t;

void kr1_display_reset(const hb_host_t *h);
void kr1_display_draw(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      const kr1_view_t *view, uint32_t full);

#endif /* KR1_DISPLAY_H */
