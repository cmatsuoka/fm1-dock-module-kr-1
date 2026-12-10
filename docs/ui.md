# KR-1 UI guidelines

These are the UI rules for the KR-1 module. This file is the reference for
screen work in this repository.

The module is **KR-1**. KR-55 is the name of the original hardware, not the
module's name.

## First-version scope

The first version is **dry**. libkrypton is built without
`KRYPTON_FX_REVERB`, so there is no reverb bus, no send control and no
`FX: REVERB` mode. When mixer pages exist, FX cycles only **VOLUME** and
**PAN**. Reverb/send can be added later without changing the rest of the UI.

## Screen and graphics constraints

The module uses `HB_F_SCREEN | HB_F_PANEL`: it draws the full 240 x 240
screen and receives keys and buttons.

- Panel: 240 x 240, RGB565.
- Fonts: the host API provides 16 px and 32 px bitmap fonts. The official
  KR-1 design uses the host 16 px font for mid-size text and custom 1 bpp
  glyphs for the small labels and 20 px bold display values. All are ASCII
  32..126; avoid symbols such as a middle dot, which would render as `?`.
- Canvas: at most 240 x 96 pixels. Use it for static art and text strips,
  then blit the result.
- `blit()` reads from RAM and sends bytes as the panel takes them (RGB565,
  high byte first). Generated pixel arrays are byte-swapped for this.
- No PNG/JPEG/SVG decoder, no alpha blending and no image loader. Rasterize
  pictures offline with `kr-1/tools/gen_assets.py`. The generated headers
  are committed; no build step regenerates them (see `scripts/gen-assets.sh`).
- Draw dirty regions only. A full 240 x 240 repaint is 115 KiB over SPI; do
  not do it per frame.

## Palette

The palette follows the kr79 web UI, which is itself a design reference for
the original machine. Convert with the host's `HB_RGB(r, g, b)` helper.

| Role | Hex | Use |
|---|---|---|
| Panel face | `#36372f` | screen background |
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
| Rhythm key face | `#181916` | black keys |
| Rhythm key edge | `#4a4b43` | key outline and dimple highlight |

The on-screen A/B/C **strip** uses the darker button colours; the printed
rhythm names and the active variation use the lighter print-row colours.

## Typography and tone

### Official font scheme

- **Mid-size text** (status line, preset rows, key-detail names, headers and
  captions): the host's 16 px module font.
- **Small labels** (knob tick labels, `START/STOP`, `INTRO`/`FILL IN`,
  `SWING`, `ONLY`/`ALL`): a custom 1 bpp bitmap font, rasterized from
  Determination at its native 12 px size and cropped to a 13 px cell.
- **Display text** (rhythm name, knob values, splash `KR-1`): a custom
  20 px bold 1 bpp bitmap font from DejaVu Sans Mono.
- The host 16 px font has one weight. Bold mid-size text (`RUN`/`STOP`, BPM,
  A/B/C letters, headers and captions) is drawn twice with a 1 px offset.
- The three custom variants cost about **10.1 KiB** of flash
  (small regular, small bold, 20 px bold); the host font adds no glyph data.
  Drawing them into the host canvas adds no module RAM.
- The glyph data is generated into `kr-1/kr1_font.h` by
  `kr-1/tools/gen_font.py` and committed; no build step regenerates it. Use
  `scripts/gen-assets.sh` when the fonts change; do not hand-edit the header.
  The small glyphs are proportional, with a per-glyph advance table.
- Custom glyphs are 1 bpp: hard edges, with no alpha channel or
  antialiasing.

### Tone

- Labels are short and uppercase. The original panel is a rhythm machine, not
  a menu system.
- BPM is critical information and stays bright; swing and mode text is dimmer.
- There is no persistent footer or hint line.
- The idle screen is the rhythm-selection surface, not a generic menu.

## Physical controls

The FM-1 keybed is 27 keys, F3..G5 (16 white, 11 black). The printed legends
on the black keys (`OP1`..`OP6`, `PIT`, `GLO`, `MONO`, `POLY`) belong to the
stock synth firmware; fm1-dock does not use them, so refer to keys by note
name in this document and in the UI.

| Control | Keys | Action |
|---|---|---|
| Rhythm groups | white keys F3..G5 | Groups 1..16, left to right; several held keys form a mask |
| A/B/C | black keys C#5 (`MONO`), D#5 (`POLY`), F#5 | Latch variation A / B / C |
| Swing ONLY/ALL | black keys C#4 (`OP4`), D#4 (`OP5`) | Two-position switch: ONLY / ALL; the active key's LED is lit |
| Unused | other black keys | Inert for now |
| `GLO` | hard button | Open/close the GLOBAL menu (MIDI settings) |

The other hard buttons keep their documented roles: `PLAY` start/stop,
`SEQ` intro/fill, `SEL` pages, `FX` VOLUME/PAN on the volume pages, `HOME`
back to MAIN, and the knobs and `PRESETS`. The selected rhythm's white key,
the selected A/B/C black key and the active swing black key stay lit as
state indicators, whether the transport runs or not; while running, held
rhythm keys light from the asserted mask. `SAVE` writes the settings record
and shows a brief `SAVED` note on the screen; while the transport runs the
press is ignored, because a flash write would stall audio.

## GLOBAL menu (MIDI)

`GLO` opens a full-screen menu; `GLO` or `HOME` closes it. `SELECT` moves
between the rows and `ALGORITHM` edits the highlighted value. No other
control acts while the menu is open.

| Row | Values | Meaning |
|---|---|---|
| `MIDI` | `OFF` / `ON` | Receive MIDI notes (and, with SYNC, clock and transport). Default `OFF` |
| `SYNC` | `OFF` / `EXT` | Follow the external 24-PPQN MIDI clock. Only used when MIDI is on |
| `CHANNEL` | 1..16 | Note channel, default `10` (the General MIDI percussion channel) |

MIDI notes are mapped with the General MIDI percussion map folded onto the
twelve KR-1 voices (the same map kr79 uses: GM1 notes 35..81 plus the GM2
extensions 27..34 and 82..87). Only note-on on the selected channel with a
non-zero velocity triggers a voice; note-off and other controllers are
ignored. The host's `OPTIONS > MIDI CH` filter still applies first: leave it
on `ALL` to let the module's `CHANNEL` choose the original channel (when the
host filters, it rewrites the message to channel 1).

With `SYNC = EXT` the module follows the DAW clock: `F8` advances the
sequencer, `FA`/`FB` start it and `FC` stops it. The tempo follows the clock,
so `KNOB4` (tempo) does nothing; the status line shows `EXT`. The swing feel
is locked to the classic 2:1 triplet, so `KNOB1` (swing amount) does nothing
and the status line shows `SWING 2:1`; the `OP4`/`OP5` swing ONLY/ALL switch
still selects which rhythms swing. Turning MIDI off or SYNC to `OFF` returns
the tempo to the stored value and the internal clock.

## Settings persistence

The settings record holds the rhythm and variation, tempo, swing amount and
mode, master volume and the twelve group volume/pan values, the FX mode and
the MIDI settings (`MIDI`, `SYNC`, `CHANNEL`).
The rhythm, tempo and swing amount/mode are written only when `SAVE` is
pressed; `SAVE` also shows a small `SAVED` note for about 1.5 s. The mixer
values and the other settings are saved from the main loop about 2 s after
the last change, only while the transport is stopped, and on `release()`
(module switch or power-off). Those automatic saves keep the selected
rhythm, tempo and swing at their last SAVEd values. A flash erase would
stall audio during playback. The current page is never written to the
record: it is a session view, and the module always starts on MAIN.

## Idle / main screen

From top to bottom:

1. **Beat lamps** at the very top: eight lamps, one per beat.
2. **Rhythm name**: the current group and variation, always visible and in
   the current A/B/C print-row colour. Use the 20 px bold display font and
   fall back to two lines for a name that does not fit one line.
3. **Status line**: running/stopped, tempo, swing amount and swing mode. The
   BPM is the bright element; the rest is supporting information. With
   external MIDI sync the tempo reads `EXT` and the swing reads `SWING 2:1`.
4. **Rhythm keys**: two rows of eight unlabeled, compact black keys. The
   upper row is groups 9-16, the lower row is groups 1-8. The selected key is
   outlined. Each key has a circular dimple drawn as a depression: shadow on
   the upper rim, highlight on the lower rim. The key grid is vertically
   centred against the A/B/C strip.
5. **A/B/C strip**: a vertical strip of the three orange/cream/green buttons
   to the right of the key grid. It is deliberately smaller than the rhythm
   keys, preserving the original panel's proportions. The selected variation
   is outlined.
6. **Transport row**: START/STOP, INTRO/FILL and the SWING BEAT switch. The
   two intro/fill lamps are red lamps in opposite top corners of the
   INTRO/FILL button rectangle, with a small margin from the edges.

### Beat lamps

- One lamp per beat, using `floor(step / 4) % 8` from the published pattern
  view. This works for 3/4, 4/4, 5/4 and the intro/fill figures.
- Update the lamps only when the beat changes, not every frame.
- While the transport is stopped, do not poll the pattern view or refresh the
  lamps.

### Rhythm name

- Always visible, including under overlays.
- Show the selected rhythm name without an A/B/C suffix, for example `RUMBA`
  rather than `RUMBA B`. The variation is conveyed by the print-row colour
  and the A/B/C strip.
- Use the variation's print-row colour: A orange, B cream, C green.
- Use the 20 px bold display font; wrap to two lines if the name does not
  fit. Never hide the name behind an overlay.

### Status line

The status line is large enough to read at a glance. Tempo is emphasised, for
example:

```text
STOP   120 BPM   SWING 67%   ONLY
```

Running/stopped must be visible, and the BPM must not be a footnote. Swing and
mode text is dimmer than the BPM. The swing figure is the first note's share
of the eighth-note pair: 50% is straight and the 2:1 triplet reads 67%,
following libkrypton's reverse-log taper rather than the knob position.

### Rhythm keys and A/B/C strip

- The 16 rhythm keys are unlabeled, square or close to square, and compact.
- Upper row: groups 9-16. Lower row: groups 1-8.
- The selected key is outlined.
- The A/B/C strip uses the button colours and is smaller than the keys.
- The current variation is outlined in the strip.

### Transport row

- START/STOP uses a cabinet-coloured button with a play triangle and a stop
  square.
- INTRO/FILL has one red lamp per figure in opposite top corners.
- SWING BEAT is a two-position switch drawn with `ONLY` and `ALL`, in the
  `KRYPTON_SWING_ONLY` / `KRYPTON_SWING_ALL_RHYTHMS` order. It reflects the
  physical OP4 / OP5 black keys and lights the selected key's LED.

## Splash screen

- Draw it on the first `draw()` pass of a module start.
- Use the rasterized KR logo, centred, with the text:
  - `KR-1` (20 px bold display font)
  - `FOR FM1-DOCK` (small font)
  - `powered by libkrypton 0.3.0` (small font)
- Hold for about 1 to 1.5 seconds. It must be non-blocking: keep rendering
  audio and do not delay `init()`.
- Fade or clear to the idle screen; no animation framework is needed.
- If the logo data is absent, fall back to the module name in text.

## PRESETS browse overlay (phase 2)

- Turning PRESETS walks a single linear list of all 48 named rhythms, in panel
  order, crossing group boundaries freely.
- Each row is prefixed with the group number, repeated for each rhythm of the
  same group, so the group system is visible without requiring it.
- Show the neighbouring rhythms and use the A/B/C print-row colours.
- Use the host 16 px mid-size font, with the selected row in bold; the
  window may grow to fit the name.
- Selecting a rhythm sets both the group and the variation.
- The persistent rhythm-name line keeps showing the current selection.
- Leave the overlay on a timeout or a key press.

Example rows:

```text
3  5/4 BEAT 3  C
4  MAMBO       A
4  RUMBA       B
4  BEGUINE     C
5  POPS 1      A
```

## Rhythm keys and A/B/C behaviour (phase 2)

- The 16 white keys map to groups 1..16, left to right.
- Key-down adds the group to the asserted mask; key-up removes it (momentary
  combination).
- The library resolves the mask: highest set bit wins, with the WALTZ/BALLAD/
  5/4 meter rules and the Swing-with-a-right-neighbour rule.
- Light key LEDs from the asserted mask while running. With no key held, and
  while stopped, light the currently selected group's key instead, so the
  selected rhythm is always visible; update it only when the selection
  changes, never by polling the pattern view.
- A/B/C are the right-hand black keys C#5 (`MONO`), D#5 (`POLY`) and F#5.
  They latch the variation. A long press on the latched bank releases it to
  `KRYPTON_VARIATION_NONE` (the group's intro/fill loop), or to the highest
  bank still held.
- Multiple A/B/C masks may be passed as a union; show the resolved variation,
  not the raw mask. A short press latches the gesture's highest variation, so
  the result does not depend on the release order.
- `PRESETS` sets group and variation. Pressing a white key afterwards changes
  only the group and keeps the current variation.
- The black keys C#4 (`OP4`) and D#4 (`OP5`) are the swing ONLY/ALL switch;
  light the active position's LED. `GLO` opens the GLOBAL menu (see below).
- `SEQ` calls the library's intro/fill action; draw the two intro/fill lamps
  from the pattern view.

### Key detail view (phase 2)

- While a key is held, show a larger version of that key and its three rhythm
  names.
- For the upper row, the names sit above the key; for the lower row, below it.
- Draw the printed bracket art around the three names, with a connector to the
  key. Leave a readable gap between the key and the bracket.
- Leave a clear gap between the persistent status line and the detail
  content: the lower-row key and the upper-row names must not crowd it.
- Names and A/B/C labels use the row colours at a readable size.
- Repeat the small vertical A/B/C strip on the detail screen.
- Highlight the current variation with a narrower band.
- Do not show a row/group label or a bottom hint.

## Knob focus view (phase 3)

When a knob is turned, switch to a focused knob view. Draw the knob itself
with its pointer and tick marks, a caption and the current value.

### Tick marks

- A full dial has twelve positions, with the bottommost position omitted.
- **Small knobs** draw all eleven remaining ticks.
- **Large knobs** omit the first and last ticks too (nine ticks), because
  those positions carry scale labels or swing symbols.
- Every tick has the same length, colour and line weight.

### Scale labels

- Tick labels use the small font.
- **TEMPO**: `SLOW`, `1` ... `9`, `FAST` at the first, intermediate and last
  positions. End labels are a little larger than the numbers.
- **VOLUME**: `MIN` and `MAX` at the first and last positions.
- **SWING**: rasterized Noto Music symbols at the ends: a beamed eighth-note
  pair and a dotted-eighth + sixteenth pair. Only the rasterized RGB565
  bitmaps are shipped; the font is not.
- **Group volume**: `0` at the first mark and `MAX` at the last.
- **Group pan**: `L` / `R` (a host extension).
- There is no send scale in the first version.

### Captions and size class

Captions use the host 16 px mid-size font in bold; values use the 20 px
bold display font. The caption must be unambiguous, for example:

```text
TEMPO - 120 BPM
SWING - 67%
MASTER - 2.00
HI-HAT - VOLUME - 72%
TOM / CONGA - PAN - CENTER
```

Large knobs are swing, tempo and master volume. Small knobs are the six
instrument-group controls. The focus view preserves that size class so the
user learns which control belongs to which physical group. A large knob is
kept a little smaller than the first mock-ups to leave room for the status
line.

On group pages the mode header reads `INSTRUMENTS VOLUME` or
`INSTRUMENTS PAN`. After a reverb is added later, the mode may read
`FX: REVERB` while the knob caption stays, for example, `CYMBAL - SEND`.

The focused knob returns to the idle rhythm screen after about 1.5 to 2
seconds without a detent, or immediately on a key/button press.

## Update policy

- Beat lamps: update only when the published step changes.
- Stopped transport: do not poll the pattern view or beat lamps. `render()`
  still produces silence and applies pending settings; the UI redraws only on
  state changes, and the selected rhythm, A/B/C and swing key LEDs follow
  those changes.
- Knob focus: redraw the value/arc on each detent; return to idle on timeout.
- Key detail: show while the key is held, or for a short timeout after a tap.
- Splash: draw once, hold about 1 second, then clear to idle.
- Idle: repaint only when the selected rhythm, variation, running state or
  lamps change; cache or draw static key-bed art once.

## Mock-ups

The current official renderings live in `local/screens/` and are
intentionally not committed. `local/kr1-mockups/` keeps the earlier design
references. Open either `index.html` or `contact-sheet.png`; the `@3x.png`
files are the easiest to read.

| File | Screen |
|---|---|
| `01-idle` | idle / main |
| `02-presets` | PRESETS browse |
| `03-knob-tempo-large` | large tempo knob |
| `04-knob-volume-large` | large volume knob |
| `05-knob-swing-large` | large swing knob |
| `06-knob-group-volume-small` | small group volume knob |
| `07-knob-group-pan-small` | small group pan knob |
| `08-knob-group-send-small` | future reverb/send reference only |
| `09-splash` | splash |
| `10-key-detail-lower` | lower-row key detail |
| `11-key-detail-upper` | upper-row key detail |

`08-knob-group-send-small` is not part of the first version. When the
mock-ups and this document disagree, this document wins.

## Mixer pages

`SEL` cycles MAIN -> VOL 1 -> VOL 2 -> MAIN. `HOME` returns to MAIN from any
mixer page or overlay on a short press; holding it for 1.5 s opens the host's
module picker. On the volume pages the rhythm-key bed is replaced by:

- a small page/mode header, `VOL 1 - INSTRUMENTS VOLUME` or
  `VOL 2 - INSTRUMENTS PAN`;
- the three group values of the page as columns: group name, value and a
  level bar.

The rhythm name, the status line and the beat lamps stay visible, and the
transport row stays at the bottom. `FX` cycles only VOLUME -> PAN on these
pages. `KNOB4` is the tempo on every page; on the main page `KNOB1` is swing,
`KNOB2` master volume and `KNOB3` is spare.

The defaults match the kr79 panel: swing and master at half travel (the
classic 2:1 cadence, shown as 67% swing, and the 2.00 master balance point),
group-volume knobs at 72% of travel (kr79's `groupGainFromKnob(0.72)`, just
over unity) and centre pan (50%). The FX mode and the twelve group values are part of the settings
record. The mixer page is a session view: the module always starts on MAIN.

## Asset regeneration

The build compiles the committed generated headers (`kr_logo.h`,
`kr_notes.h`, `kr1_font.h`); it never rasterizes art or runs a font/glyph
generator. Regenerate the headers by hand when the art or fonts change:

```sh
./scripts/gen-assets.sh
```

The PNGs are the original raster art. Recreating them from Noto Music is a
separate optional step (`kr-1/tools/make_note_icons.py`, needs
`NOTO_MUSIC_FONT`) followed by `./scripts/gen-assets.sh`. Commit the PNGs and
the regenerated headers together. Never hand-edit the generated headers.

## Implementation reference

The splash, idle screen, mixer pages, knob focus view, key detail view and
PRESETS overlay are implemented in `kr-1/kr1_display.c`; the page/FX/knob,
white-key, right-hand-black-key A/B/C, OP4/OP5 swing and PRESETS gestures are
in `kr-1/kr1_module.c`. Keep this document in sync when the screen layout or
behaviour changes.
