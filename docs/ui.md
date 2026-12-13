# KR-1 UI guidelines

These are the UI rules for the KR-1 module. This file is the reference for
screen and panel-light work in this repository.

The module is **KR-1**. KR-55 is the name of the original hardware, not the
module's name.

## Scope and display constraints

This version is **dry**. libkrypton is built without
`KRYPTON_FX_REVERB`, so there is no reverb bus, no send control and no
`FX: REVERB` mode. `FX` cycles only **VOLUME** and **PAN**.

The module uses `HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT`: it owns the full
240 x 240 screen, receives all keys and buttons, and gets MIDI clock and
transport in the audio interrupt.

- Panel: 240 x 240, RGB565.
- Canvas: at most 240 x 96 pixels. Compose static art and text strips in the
  canvas, then blit them in one go.
- `blit()` reads from RAM and sends bytes as the panel takes them (RGB565,
  high byte first). Generated pixel arrays are byte-swapped for this.
- No PNG/JPEG/SVG decoder, no alpha blending and no image loader. Pictures
  are rasterized offline; the build only compiles the committed headers.
- Draw changed regions only. A full 240 x 240 repaint is 115 KiB over SPI;
  do not do it per frame.
- The generated picture and font headers are committed and compiled as-is.
  See [Asset regeneration](#asset-regeneration).
- The module targets the FM-1 panel. SMK-37 support is not implemented.

## Typography and tone

### Fonts

- **Mid-size text** (status line, PRESETS rows, key-detail names, headers
  and captions): the host's 16 px module font.
- **Menu title**: the host's 16 px font, used only for `OPTIONS`.
- **Small labels** (knob tick labels, `START/STOP`, `INTRO`/`FILL IN`,
  `SWING`, `ONLY`/`ALL`): a custom 1 bpp bitmap font, rasterized from
  Determination at its native 12 px size and cropped to a 13 px cell.
- **Display text** (rhythm name, group values, knob values): a custom 20 px
  bold 1 bpp bitmap font from DejaVu Sans Mono.
- Both custom fonts cover ASCII 32..90 only: the UI uses uppercase names,
  digits and a few punctuation glyphs. Avoid symbols outside that range,
  such as a middle dot, which would render as `?`.
- The custom glyphs are proportional, with a per-glyph advance table. They
  are hard-edged, with no antialiasing.
- The two custom fonts cost about **4.6 KiB** of flash; the host font adds
  no glyph data. Composing them in the host canvas adds no module RAM.
- The host 16 px font has one weight. Bold mid-size text is drawn twice with
  a 1 px offset; the heavy variant offsets on both axes.

### Tone

- Labels are short and uppercase. The original panel is a rhythm machine, not
  a menu system.
- BPM is critical information and stays bright; the swing amount is dimmer,
  and the swing mode is drawn in the A-button orange.
- There is no persistent footer or hint line. The only hints are the two
  lines shown in the GLOBAL menu.

## Palette

The palette follows the kr79 web UI, which is itself a design reference for
the original machine. Convert with the host's `HB_RGB(r, g, b)` helper.

| Role | Hex | Use |
|---|---|---|
| Panel face | `#36372f` | screen background |
| Panel dark | `#2c2d27` | overlays, mixer cells, PRESETS |
| Highlight | `#3a3b33` | selected row or variation |
| Printed text | `#e7dfc7` | names, main labels |
| Dim print | `#b8b09a` | secondary labels, inactive text |
| Cabinet | `#b8b1a1` | button faces, bevel accents |
| A button | `#e36a00` | orange A key |
| A print | `#efc07c` | orange A names |
| B button | `#d6c8a0` | cream B key |
| B print | `#f0ecdf` | cream B names |
| C button | `#3f9b18` | green C key |
| C print | `#9ac97a` | green C names |
| Pilot / beat / lamps | `#ff4529` | beat flash, intro/fill lamps |
| Lamp off | `#6b5f4f` | unlit beat and intro/fill lamps |
| Rhythm key face | `#1b1b18` | black keys |
| Rhythm key edge | `#464640` | key outline and dimple highlight |
| Rhythm key hole | `#0d0d0c` | dimple shadow |

The on-screen A/B/C **strip** uses the darker button colours; the printed
rhythm names and the active variation use the lighter print-row colours.

## Physical controls and LEDs

The FM-1 keybed is 27 keys, F3..G5 (16 white, 11 black). The printed legends
on the black keys (`OP1`..`OP6`, `PIT`, `GLO`, `MONO`, `POLY`) belong to the
stock synth firmware; fm1-dock does not use them, so refer to keys by note
name in this document and in the UI.

| Control | Keys | Action |
|---|---|---|
| Rhythm groups | white keys F3..G5 | Groups 1..16, left to right; several held keys form a mask |
| A/B/C | black keys C#5 (`MONO`), D#5 (`POLY`), F#5 | Latch variation A / B / C |
| Swing ONLY/ALL | black keys C#4 (`OP4`), D#4 (`OP5`) | Two-position switch: ONLY / ALL; the active key's LED is lit |
| Unused | other black keys | Inert |

Hard buttons:

| Button | Action |
|---|---|
| `PLAY` | Start or stop the selected rhythm; under `SYNC = EXT` it arms a start that plays the main pattern (see the GLOBAL menu) |
| `SEQ` | Intro/fill; a press while stopped also starts the transport. Under `SYNC = EXT` a stopped press arms a start that plays the intro |
| `SEL` | Cycle the pages: MAIN -> VOL 1 -> VOL 2 -> MAIN |
| `FX` | On a volume page, cycle VOLUME -> PAN; no action on MAIN |
| `HOME` | Return to MAIN from a view; close the GLOBAL menu. A 1.5 s hold alone opens the host's module picker |
| `GLO` | Open the GLOBAL menu; close it when it is open |
| `SAVE` | Write the settings record and show `SAVED`; ignored while the transport runs |
| `REC` | Not used; its LED stays off |

`SELECT` and `ALGORITHM` are encoders, not buttons. `KNOB1..4` and `PRESETS`
are the other encoders.

The selected rhythm's white key, each latched A/B/C black key and the active
swing black key stay lit as state indicators, whether the transport runs or
not. While running, held rhythm keys light from the asserted mask.

### Button LEDs

The module follows the fm1-dock panel-light convention used by the sibling
modules:

- **off** (`0`): the button does nothing in the current view;
- **glow** (`2`): the button is valid here (it does something on this page);
- **lit** (`1`): the button's state is active (the open view, the running
  transport).

On MAIN: `GLO`, `SEL`, `HOME` and `SEQ` glow; `PLAY` glows while stopped and
is lit while running; `SAVE` glows only while the transport is stopped,
because a press while playing is ignored; `FX` is off because it only acts
on the mixer pages.

On a mixer page (`VOL 1`/`VOL 2`): `SEL` is lit (a non-MAIN page is open),
`FX` glows, and `GLO`, `HOME`, `SEQ`, `SAVE` and `PLAY` follow the same rules
as on MAIN.

In the GLOBAL menu: `GLO` is lit (the open view's own button), `HOME`,
`SEL` and `PLAY` glow (`SEL` changes the value, `PLAY` starts/stops, or arms
under `SYNC = EXT`, and leaves the menu open), and the other button LEDs are
off. `PLAY` is lit while the transport is running. Under `SYNC = EXT` the
arming button blinks while stopped and waiting for a MIDI start: `PLAY` alone
when armed with `PLAY`, both `PLAY` and `SEQ` when armed with `SEQ`. The arm
survives the clock's stop, so the machine keeps following the DAW's transport.

The host's module picker temporarily drives the `SEL` LED and restores the
module's LED state when it closes. A full redraw re-asserts all button LEDs
rather than trusting the cache.

## Idle / main screen

From top to bottom:

1. **Beat lamps** at the very top: eight lamps, one per beat.
2. **Rhythm name**: the current group and variation, always visible and in
   the current A/B/C print-row colour.
3. **Status line**: running/stopped, tempo, swing amount and swing mode.
4. **Rhythm keys**: two rows of eight unlabeled, compact black keys, or the
   mixer content on a volume page.
5. **Transport row**: START/STOP, INTRO/FILL and the SWING switch.

The 16 rhythm keys and the A/B/C strip occupy the middle band. On a volume
page the mixer replaces both the key bed and the A/B/C strip; the name,
status line and beat lamps stay above, and the transport row stays at the
bottom.

### Beat lamps

- Eight lamps. The lit lamp is `floor(step / 4) % 8` from the published
  pattern view; this works for 3/4, 4/4, 5/4 and the intro/fill figures.
- Update only the lamp that changed when the beat moves; redraw the strip
  when the running state changes.
- While the transport is stopped, do not poll the pattern view or refresh the
  lamps.

### Rhythm name

- Visible on the idle/rhythm-key, mixer, PRESETS, key-detail and knob focus
  views. It is hidden only by the full-screen GLOBAL menu.
- Show the selected rhythm name without an A/B/C suffix, for example `RUMBA`
  rather than `RUMBA B`. The variation is conveyed by the print-row colour
  and the A/B/C strip.
- Use the variation's print-row colour: A orange, B cream, C green.
- Use the 20 px bold display font on a single centred line. Never hide the
  name behind an overlay.

### Status line

```text
STOP   120 BPM   SWING 67%   ONLY
```

- Running/stopped is shown by `RUN`/`STOP`; `RUN` uses the pilot red and
  `STOP` the dim print colour.
- Tempo is emphasised; the swing amount is supporting information, and the
  swing mode (`ONLY`/`ALL`) is drawn in the A-button orange.
- With external MIDI sync the tempo reads `EXT` and the swing reads
  `SWING 2:1`.
- The swing figure is the first note's share of the eighth-note pair: 50% is
  straight and the 2:1 triplet reads 67%, following libkrypton's reverse-log
  taper rather than the knob position.

### Rhythm keys and A/B/C strip

- The 16 rhythm keys are unlabeled, square or close to square, and compact.
- Upper row: groups 9-16. Lower row: groups 1-8.
- The selected key is outlined in the variation's print-row colour.
- Each key has a circular dimple drawn as a depression: shadow on the upper
  rim, highlight on the lower rim.
- The A/B/C strip uses the button colours and is smaller than the keys. The
  current variation is outlined.
- The key grid is vertically centred against the A/B/C strip.

### Transport row

- START/STOP uses a cabinet-coloured button with a play triangle and a
  running lamp (red while running, dark while stopped).
- INTRO/FILL has two red lamps, one for INTRO and one for FILL IN, in
  opposite top corners of its rectangle, with a small margin from the edges.
- SWING is a two-position switch drawn with `ONLY` and `ALL`, in the
  `KRYPTON_SWING_ONLY` / `KRYPTON_SWING_ALL_RHYTHMS` order. It reflects the
  physical OP4 / OP5 black keys and lights the selected key's LED.

## Rhythm selection and A/B/C behaviour

- The 16 white keys map to groups 1..16, left to right.
- Key-down adds the group to the asserted mask. A short release latches it, so
  keys pressed together stay selected together. A short press on a key that is
  already selected alone is ignored; with several keys selected it isolates
  that key. Only a long press changes an already latched key otherwise.
- A long press (hold past 1500 ms) on a latched rhythm key releases just that
  key as soon as the threshold is reached, while the key is still held. This
  lets the user clear the selection key by key, down to no button held. A long
  press on a key that was not already selected acts like a short press. A long
  press during a chord does not unselect, so holding several keys at once never
  clears the selection. The empty mask
  is passed to libkrypton and the rhythm name reads `(none)`.
- The library resolves the mask: highest set bit wins, with the
  WALTZ/BALLAD/5/4 meter rules and the Swing-with-a-right-neighbour rule.
- Light key LEDs from the latched mask. With no key latched, no rhythm key is
  lit and the rhythm name reads `(none)`. Update only when the selection
  changes; never poll the pattern view for this.
- A/B/C are the right-hand black keys C#5 (`MONO`), D#5 (`POLY`) and F#5.
  They latch the variation. A long press (hold past 1500 ms) on a latched bank
  releases just that bank while it is still held; the others stay latched, or
  the variation falls to `KRYPTON_VARIATION_NONE` (the group's intro/fill loop)
  when none remain. A long press on a bank that was not already selected acts
  like a short press. A long press during a chord does not unselect. A short
  press on a bank that is already selected alone is ignored; with several banks
  latched it isolates that bank.
- Multiple A/B/C masks may be passed as a union; show the resolved variation
  in the rhythm name, not the raw mask, and outline every latched A/B/C button.
  A bank that was not already selected latches on key-down, so the variation
  updates without waiting for a release. A short press latches the gesture's
  banks, so the result does not depend on the release order.
- `PRESETS` sets group and variation. Pressing a white key afterwards changes
  only the group and keeps the current variation.
- The black keys C#4 (`OP4`) and D#4 (`OP5`) are the swing ONLY/ALL switch;
  light the active position's LED.
- `GLO` opens the GLOBAL menu (see below).
- `SEQ` calls the library's intro/fill action; the two intro/fill lamps are
  drawn from the pattern view.

### Key detail view

- While a key is held, show a larger version of that key and its three rhythm
  names. The view stays for about 0.5 s after a tap.
- For the upper row, the names sit above the key; for the lower row, below
  it.
- Draw the printed bracket art that groups the three names, with a connector
  to the key. Leave a readable gap between the key and the bracket.
- The current variation's row is filled with the highlight colour and
  outlined in the printed-text colour. The three names and their A/B/C labels
  use the row colours.
- Repeat the small vertical A/B/C strip on the detail screen, in the same
  size, colours and position as the main screen.
- Leave a clear gap between the persistent status line and the detail
  content: the lower-row key and the upper-row names must not crowd it.
- Do not show a row/group label or a bottom hint.

## PRESETS overlay

- Turning `PRESETS` walks a single linear list of all 48 named rhythms, in
  panel order, crossing group boundaries freely.
- Each row is prefixed with the group number, repeated for each rhythm of the
  same group, so the group system is visible without requiring it.
- Show five neighbouring rhythms and a `n/48` counter. The selected row uses
  the host 16 px font in bold and is framed; the others are regular. Names
  use their A/B/C print-row colour.
- Selecting a rhythm sets both the group and the variation. The persistent
  rhythm-name line keeps showing the current selection.
- The overlay closes after about 1.5 s without a detent, or on any other
  control.

Example rows:

```text
3  5/4 BEAT 3  C
4  MAMBO       A
4  RUMBA       B
4  BEGUINE     C
5  POPS 1      A
```

## Knob focus view

Turning a knob switches to a focused knob view. It draws the knob itself
with its pointer and tick marks, a caption and the current value. The
rhythm name, status line and beat lamps stay visible above it.

The pointer follows the knob value continuously between tick marks. A value
change erases and redraws only the pointer, not the whole view; the caption
and value text are repainted only when their text changes.

Large knobs are swing, tempo and master volume. Small knobs are the six
instrument-group controls. The focus view preserves that size class so the
user learns which control belongs to which physical group.

The focused knob returns to the idle screen after about 1.8 s without a
detent, or immediately on a key or button press.

### Tick marks and scale labels

- A full dial has twelve positions, with the bottommost position omitted.
- Small knobs draw all eleven remaining ticks.
- Large knobs omit the first and last ticks too (nine ticks), because those
  positions carry the scale labels or swing symbols.
- Every tick has the same length, colour and line weight.
- Tick labels use the small font.
- TEMPO: `SLOW`, `1` ... `9`, `FAST` at the first, intermediate and last
  positions.
- MASTER: `MIN` and `MAX` at the first and last positions.
- SWING: rasterized Noto Music symbols at the ends: a beamed eighth-note
  pair and a dotted-eighth + sixteenth pair. Only the rasterized RGB565
  bitmaps are shipped; the font is not.
- Group volume: `0` at the first mark and `MAX` at the last.
- Group pan: `L` / `R`.
- There is no send scale in this version.

### Captions and values

- Large knobs: a bold host 16 px caption (`TEMPO`, `SWING`, `MASTER`) above
  a 20 px bold display value (`120 BPM`, `67%`, `1.00`). The master value runs
  from 0.00 to 2.00 across the knob travel.
- Group knobs: the 20 px bold value (`72`, `CENTER`, `L30`/`R30`) above the bold
  header `INSTRUMENTS VOLUME` or `INSTRUMENTS PAN`, with a dim host 16 px
  line naming the group, for example `HI-HAT - VOLUME` or
  `TOM / CONGA - PAN`.
- The caption must be unambiguous. Do not show a send caption in this
  version.

## Mixer pages

`SEL` cycles MAIN -> VOL 1 -> VOL 2 -> MAIN. `HOME` returns to MAIN from a
mixer page, the key-detail view, the PRESETS overlay and the knob focus
view. In the GLOBAL menu `HOME` closes the menu. Holding `HOME` for 1.5 s
alone opens the host's module picker.

On the volume pages the rhythm-key bed and the A/B/C strip are replaced by:

- a page/mode header, `VOL 1 - INSTRUMENTS VOLUME` or
  `VOL 2 - INSTRUMENTS PAN`;
- the three group values of the page as columns: group name, value and a
  level bar.

The group order follows the front-panel faders: `BASS DRUM`, `SNARE`,
`CYMBAL`, `HI-HAT`, `TOM / CONGA`, `RIM / CLAVES`. VOL 1 shows groups 1-3
and VOL 2 groups 4-6.

The rhythm name, the status line and the beat lamps stay visible, and the
transport row stays at the bottom. `FX` cycles only VOLUME -> PAN on these
pages. `KNOB4` is the tempo on every page; on MAIN `KNOB1` is swing,
`KNOB2` master volume and `KNOB3` is spare.

The defaults match the kr79 panel: swing and master at half travel (the
classic 2:1 cadence, shown as 67% swing, and the 1.00 master level with the
knob pointing up), group-volume knobs at 72% of travel (kr79's
`groupGainFromKnob(0.72)`, just over unity) and centre pan (50%). The FX mode
and the twelve group values are part of the settings record. The mixer page is
a session view: the module always starts on MAIN.

## GLOBAL menu (MIDI)

`GLO` opens a full-screen menu; `GLO` or `HOME` closes it. The `PRESETS`
encoder moves between the rows; the `SELECT` encoder or the `SEL` button
changes the highlighted value. `PLAY` still starts and stops the transport
without closing the menu. No other control acts while the menu is open.
The top line reads the module version on the left and the libkrypton version
on the right, and the bottom line is the usual `SEL: CHANGE    HOME: BACK`
hint.

| Row | Values | Meaning |
|---|---|---|
| `MIDI` | `OFF` / `ON` | Enable MIDI input (with `SYNC`, external clock and transport). Default `OFF` |
| `SYNC` | `OFF` / `EXT` | Follow the external 24-PPQN MIDI clock. Only used when MIDI is on |
| `CHANNEL` | 1..16 | Note channel, default `10` (the General MIDI percussion channel). Only shown when built with `KR1_MIDI_IN` |

The `SYNC` and (when present) `CHANNEL` values are dimmed while `MIDI` is
`OFF`.

Triggering instruments from MIDI notes is disabled in the default build: a
note can call into libkrypton at an arbitrary point in the block, and the CPU
headroom is too small to promise it stays inside the budget. Define
`KR1_MIDI_IN` at build time to enable it; this also adds the `CHANNEL` row.
The `MIDI` and `SYNC` rows (clock and transport) are always available.

When `KR1_MIDI_IN` is defined, notes are mapped with the General MIDI
percussion map folded onto the twelve KR-1 voices (the same map kr79 uses:
GM1 notes 35..81 plus the GM2 extensions 27..34 and 82..87). Only a note-on on
the selected channel with a non-zero velocity triggers a voice; note-off and
other controllers are ignored. The host's `OPTIONS > MIDI CH` filter still
applies first: leave it on `ALL` to let the module's `CHANNEL` choose the
original channel (when the host filters, it rewrites the message to channel 1).

With `SYNC = EXT` the module follows the DAW clock: `F8` advances the
sequencer, `FA`/`FB` start it and `FC` stops it. The transport belongs to the
DAW, so `PLAY` and `SEQ` do not start it directly. While stopped, `PLAY` arms
a start that plays the main pattern and `SEQ` arms one that plays the group's
intro; the next `FA`/`FB` plays it, and an unarmed `FA`/`FB` plays nothing. The
arm survives the clock's stop, so the machine keeps following the DAW's
transport until the arming button is pressed again (which takes the arm back)
or MIDI/SYNC is turned off; a press on the running transport stops it locally
and drops the arm. While armed and stopped the arming button blinks (`PLAY`,
plus `SEQ` for the intro); while running `PLAY` is lit. The tempo follows the clock,
so `KNOB4` (tempo) does nothing; the status line shows `EXT`. The swing feel
is locked to the classic 2:1 triplet, so `KNOB1` (swing amount) does nothing
and the status line shows `SWING 2:1`; the `OP4`/`OP5` swing ONLY/ALL switch
still selects which rhythms swing. Turning MIDI off or SYNC to `OFF` returns
the tempo to the stored value and the internal clock.

## Settings persistence

The settings record holds the rhythm and variation, tempo, swing amount and
mode, master volume, the twelve group volume/pan values, the FX mode and the
MIDI settings (`MIDI`, `SYNC`, and `CHANNEL` when built with `KR1_MIDI_IN`).

- `SAVE` writes the whole record and shows a `SAVED` note for about 1.5 s.
  The rhythm, tempo and swing amount/mode are written only on this explicit
  save. A press while the transport runs is ignored, because a flash write
  would stall audio.
- The other settings are saved from the main loop about 2 s after the last
  change, only while the transport is stopped, and on `release()` (module
  switch or power-off). Those automatic saves keep the selected rhythm,
  tempo and swing at their last `SAVE`d values.
- The current page is never written to the record: it is a session view, and
  the module always starts on MAIN.

## Update policy

- Draw changed regions only; keep the state caches in `kr1_display.c` and
  `kr1_module.c` in step with what was last sent to the panel.
- Beat lamps: update only when the published step changes. While the
  transport is stopped, do not poll the pattern view.
- Stopped transport: `render()` still produces silence and applies pending
  settings; the UI redraws only on state changes.
- Button LEDs: update on state change; a full redraw re-asserts every button
  LED.
- The key detail, knob focus and PRESETS views dismiss on a key or button
  press; the GLOBAL menu is closed by `GLO` or `HOME`; the `SAVED` note
  clears on its timeout. The timeouts are stated with each view above.
- Idle: repaint only when the selected rhythm, variation, running state,
  lamps or visible values change; cache or draw static key-bed art once.

## Asset regeneration

The build compiles the committed generated headers (`kr_notes.h`,
`kr1_font.h`); it never rasterizes art or runs a font/glyph generator.

```sh
./scripts/gen-assets.sh
```

Regenerate the headers by hand when the art or fonts change. The PNGs are the
original raster art; recreating them from Noto Music
(`kr-1/tools/make_note_icons.py`, needs `NOTO_MUSIC_FONT`) is an optional
manual step. Commit the PNGs and the regenerated headers together. Never
hand-edit the generated headers.

## Implementation reference

The idle screen, mixer pages, knob focus view, key detail view, PRESETS
overlay and GLOBAL menu are implemented in `kr-1/kr1_display.c`. The
page/FX/knob, white-key, right-hand-black-key A/B/C, OP4/OP5 swing, PRESETS
and button-LED gestures are in `kr-1/kr1_module.c`. Keep this document in
sync when the screen layout or behaviour changes.
