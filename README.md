<p align="center">
  <img src="screenshots/02-running.png" alt="Main screen, running">
  <img src="screenshots/03-mixer-volume.png" alt="Instrument volumes"><br>
  <img src="screenshots/06-knob-tempo.png" alt="Tempo knob">
  <img src="screenshots/09-key-detail.png" alt="Rhythm key detail">
</p>

# KR-1

KR-1 is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module
inspired by the Korg KR-55 drum machine. The sound engine is
[libkrypton](https://github.com/cmatsuoka/libkrypton), an integer-only
reimplementation of the KR-55's twelve analogue voices and masked-ROM rhythm
sequencer.

## Features

- Twelve drum voices: bass drum, snare, cymbal, closed and open hi-hat, low
  and high conga, bass tom, tom-tom, rimshot, claves and cowbell.
- Sixteen rhythm groups with A/B/C variations (48 named rhythms), including
  intro and fill-in figures.
- Start/stop, tempo (38-380 BPM), master volume and swing amount.
- Mixer pages for the six panel volume groups: volume or pan per group, with
  a knob focus view for every knob.
- External MIDI sync over a 24 PPQN clock. The transport follows the DAW's
  start/continue/stop, but only plays when armed: `PLAY` arms the main pattern,
  `SEQ` arms the intro.

## Controls

| Control | Action |
|---|---|
| `PLAY` | Start or stop the selected rhythm |
| `SEQ` | Intro/fill-in |
| `KNOB4` | Tempo, 38-380 BPM (every page) |
| `SEL` | Cycle the pages: MAIN -> VOL 1 -> VOL 2 -> MAIN |
| `HOME` | Return to the MAIN page (short press; a long hold opens the module picker) |
| `FX` | On a volume page, cycle VOLUME -> PAN |
| MAIN `KNOB1` / `KNOB2` | Swing amount / master volume |
| VOL 1 `KNOB1..3` | Groups 1-3 (bass drum, snare, cymbal) |
| VOL 2 `KNOB1..3` | Groups 4-6 (hi-hat, tom/conga, rimshot/cowbell/claves) |
| White keys (F3-G5) | Select rhythm groups 1-16, left to right; several held keys form a mask |
| Black keys C#5 / D#5 / F#5 (`MONO` / `POLY` / F#) | Latch variation A / B / C; hold the latched one to release to none |
| Black keys C#4 / D#4 (`OP4` / `OP5`) | Swing switch: `ONLY` / `ALL`; the active key's LED is lit |
| `PRESETS` | Browse all 48 rhythms in one linear list |
| `GLO` | Open the GLOBAL menu: MIDI on/off, external clock sync (and note channel when built with `KR1_MIDI_IN`) |
| `SAVE` | Write current tempo and swing settings (ignored while playing) |

In the GLOBAL menu `PRESETS` moves between rows and `SELECT` (or `SEL`)
changes the value. With sync on, the external clock drives the tempo and locks the swing
to 2:1.

## Building

Requirements:

- The JieLi Linux toolchain (`JIELI_TOOLCHAIN`, the directory containing
  `pi32v2/` and `common/`).
- An fm1-dock checkout. By default `build.sh` looks for `../fm1-dock`; set
  `FM1_DOCK` to use another location.

```sh
JIELI_TOOLCHAIN=/opt/jieli ./build.sh
```

`build.sh` fetches the pinned libkrypton commit into `vendor/`, then builds
the module with fm1-dock's `tools/hbmod.py`. The result is:

```text
$FM1_DOCK/build/modules/kr-1.dock
```

To build against a local libkrypton checkout instead of the pinned commit:

```sh
KRYPTON_SOURCE=/path/to/libkrypton ./build.sh
```

Deploy the `.dock` file to an FM-1 or fm1-emu with the usual fm1-dock tools.

To build and run it in [fm1-emu](https://github.com/joakimeriksson/fm1-emu)'s
`fm1-live` (with an `fm1-emu` checkout beside this one, or set `FM1_LIVE`):

```sh
./scripts/run-emu.py --play
```

Add `-i` (`--interactive`) to open fm1-live's window and audio and play the
panel with the mouse, keyboard or MIDI instead of running headless:

```sh
./scripts/run-emu.py -i
```

## Tests

The host-side tests compile the module unchanged against a recording fm1-dock
host table and compare its audio with a direct libkrypton build:

```sh
./tests/run-tests.sh          # defaults, tapers, golden render, levels,
                              # gestures, focus view, persistence
./tests/run-tests.sh --build  # also build and verify the .dock and RAM budget
./tests/run-tests.sh --emu    # also run a dense rhythm in fm1-emu and check
                              # the worst render time against the block budget
./tests/run-tests.sh --all    # both
```

