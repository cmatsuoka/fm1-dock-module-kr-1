# MIDI support

This is the reference for MIDI in the KR-1 module: the host plumbing, the
GLOBAL menu settings, external clock and transport sync, and MIDI note
triggering. The screen side of the GLOBAL menu is in [ui.md](ui.md); the CPU
numbers behind the note-trigger decision are in [performance.md](performance.md).

MIDI input is off until the user turns `MIDI` on in the GLOBAL menu; the
setting defaults to `OFF` and is part of the settings record. External clock
sync is always compiled in. MIDI note triggering is compiled out of the
default build; see the note-triggering section below.

## Host plumbing

The module registers `HB_F_MIDI_RT`, so fm1-dock calls `midi()` with realtime
messages from the audio interrupt, just before `render()`, while notes and
controllers arrive from the main loop.

- Real-time messages are handled in `midi()` itself: `F8` (clock) increments
  a counter, `FA`/`FB` (start/continue) and `FC` (stop) set a transport flag.
  `render()` applies the transport flag and drains the clock counter at its
  start, before it renders audio.
- Clocks are only followed while the sequencer runs; a clock sent while
  stopped is not queued.
- Note messages cross from the main loop into `render()` on a 32-deep
  ring and are drained at the start of the block; a note arriving on a full
  ring is dropped.

## GLOBAL menu settings

| Row | Values | Meaning |
|---|---|---|
| `MIDI` | `OFF` / `ON` | Enable MIDI input (with `SYNC`, external clock and transport). Default `OFF` |
| `SYNC` | `OFF` / `EXT` | Follow the external 24-PPQN MIDI clock. Only used when MIDI is on |
| `CHANNEL` | 1..16 | Note channel, default `10` (the General MIDI percussion channel). Only shown when built with `KR1_MIDI_IN` |

The `MIDI` and `SYNC` rows are always available; `CHANNEL` exists only when
the build defines `KR1_MIDI_IN` (see below). `SYNC` and `CHANNEL` are dimmed
while `MIDI` is `OFF`. All three values are saved in the settings record.

A change posts one `KR1_REQ_MIDI` request to the render side, which updates
the audio-side copy and the library tempo: with `SYNC = EXT` the tempo is
set to follow the clock, otherwise the stored tempo is restored. Leaving
external sync always drops an outstanding arm.

## External sync (`SYNC = EXT`)

With `SYNC = EXT` the transport belongs to the DAW:

- `F8` advances the sequencer at 24 PPQN. The step schedule is the straight
  6-6-6-6 or the fixed 2:1 8-8-4-4, exactly 24 clocks per quarter either
  way, so there is no drift to correct.
- `FA`/`FB` start the transport only when the module is armed: unarmed
  they play nothing, and received while the transport runs they are inert,
  so the playhead keeps its step instead of restarting. `FC` acts only on
  the running transport: it stops it; received while stopped it does
  nothing and a waiting arm survives it.
- While stopped, `PLAY` arms a start that plays the main pattern and `SEQ`
  arms one that plays the group's intro; the next `FA`/`FB` plays what is
  armed and an unarmed start plays nothing. Pressing the arming button
  again takes the arm back.
- The clock's stop drops the arm: the next start plays nothing until the
  user re-arms, so the module does not replay the armed figure on the DAW's
  next loop cycle. Pressing `PLAY` on the running transport also stops it
  locally and drops the arm.
- A `SEQ` press while the transport runs is the regular intro/fill and
  leaves the transport and the arm alone.
- While armed and stopped the arming button blinks (`PLAY` alone, plus
  `SEQ` for the intro); while running `PLAY` is lit.
- The tempo follows the clock, so `KNOB4` does nothing and the status line
  reads `EXT`. The swing feel is locked to the classic 2:1 triplet, so
  `KNOB1` does nothing and the status line reads `SWING 2:1`; the
  `OP4`/`OP5` swing ONLY/ALL switch still selects which rhythms swing.
- Turning MIDI off, or `SYNC` to `OFF`, returns the tempo to the stored
  value and the internal clock, and drops the arm.

### A press against a not-yet-applied stop

The view the buttons see can lag the engine by one block: `ui()` reads the
snapshot `draw()` last copied, while a `PLAY` stop sits in the request ring
until the next `render()`. A `SEQ` press inside that window is treated as a
press on a running transport (the fill) and does not toggle the intro arm:
the SEQ gesture arms the intro only when both the module's own intent at
press time (`run_want`) and the last published state say the transport is
stopped, otherwise it requests the intro/fill like any running press.

## MIDI note triggering (`KR1_MIDI_IN`) — disabled in this build

Triggering the twelve voices from incoming notes is **disabled in the
default build**, and we keep it disabled until sound generation is optimized
enough to allow arbitrary instruments without going over the CPU budget.

The reason is headroom. The render budget is 5.8 ms for a 256-frame block.
On libkrypton `25c03f8` the worst scheduled rhythm is ROCK 9 at 61.1% and
the worst intro/fill is MAMBO/RUMBA/BEGUINE at 70.5%, so the sequencer alone
fits. A single simultaneous hit of all twelve voices reaches 93.2%, and
retriggering that chord while the tails ring, as a played drum part does,
reaches 98.3%; over ROCK 9 at 380 BPM it reaches 99.7%, which still fits.
The difference over an intro/fill is mostly pan, not extra voices: any
non-centered pan switches the mixer from the shared-coefficient centered
path to the full stereo path, which costs about 5 points by itself. Over
the worst panned intro/fill, even a single chord reaches 100.5% (group 4)
and 100.1% (group 15), and the retriggered chord reaches 104.9% and 103.8%.
Centered, the retriggered chord over the group 4 intro reaches 99.9%, so
the voices themselves are not additive; the pan path is what breaks the
budget. A triggered voice can also arrive at an arbitrary point in a block,
so with note triggering compiled in there is no way to promise the render
stays inside the budget.
When sound generation leaves enough headroom for the worst scheduled block
plus all twelve instruments, define `KR1_MIDI_IN` in the default build;
until then it is a measurement or development-build option only. The `MIDI`
and `SYNC` menu rows (clock and transport) are not affected by this and are
always available. The numbers are in [performance.md](performance.md).

When enabled:

- Build: add `-DKR1_MIDI_IN` to the `cflags` line in `kr-1/module.cfg`.
  The GLOBAL menu gains the `CHANNEL` row and the note ring is compiled in.
- A note-on on the selected channel with a non-zero velocity triggers a
  voice at the fixed velocity 127; note-off and other controllers are
  ignored.
- Mapping: the General MIDI percussion map folded onto the twelve voices,
  the same map kr79 uses (GM1 kit notes 35..81 plus the GM2 extensions
  27..34 and 82..87). Several GM notes map to the same voice; notes outside
  that range do nothing. The table is `GM_DRUM` in `kr-1/kr1_module.c`.
- The host's `OPTIONS > MIDI CH` filter still applies first: leave it on
  `ALL` and let the module's `CHANNEL` choose the original channel (when
  the host filters, it rewrites the message to channel 1).

## Persistence

`MIDI`, `SYNC` and (when present) `CHANNEL` are saved in the settings record
with the other automatic saves, debounced from the main loop while the
transport is stopped and on `release()`.

## Tests

`tests/test_kr1.c` covers external sync without note triggering:

- `test_ext_sync_arm_stop`: unarmed starts play nothing, the arm blink, the
  armed start playing the armed figure, the clock's stop dropping the arm,
  re-arming with `PLAY`, and leaving external sync dropping the arm.
- `test_ext_sync_gate`: a stop received while armed and stopped is inert
  (the arm waits), a start received while the transport runs does not
  restart it, and the stop on the running transport drops the arm.
- `test_ext_clock_step`: straight 6-6-6-6 and 2:1 8-8-4-4 step schedules
  from the external clock, and a restart not moving the step.
- `test_ext_seq_fill`: a running `SEQ` press plays the fill at the next bar
  line and hands back to the main pattern without stopping the transport.
- `test_ext_seq_stale_running`: the press window of an armed stop, where
  `SEQ` takes the fill path instead of re-arming the intro.
