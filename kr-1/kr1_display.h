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

void kr1_display_reset(const hb_host_t *h);
void kr1_display_draw(const kr1_settings_t *s, const kr1_snapshot_t *snap,
                      uint32_t full);

#endif /* KR1_DISPLAY_H */
