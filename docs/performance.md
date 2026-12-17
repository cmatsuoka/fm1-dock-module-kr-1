# Performance report

Worst render block as a percentage of the 5.8 ms budget (139,296
TIMER4 ticks), measured 2026-12-15 with `FM1_STRICT=1` at 240 MHz on
libkrypton `25c03f8` (ring2 generator, tom/cowbell engine and end-gate
trims, on top of the ring1 and bus-scratch trims), using fm1-emu's
`fm1-live` 0.5.1 (commit `45f9f0e53`, 2026-12-09). Lower is better.

## Per-rhythm cost

Each rhythm plays for about 4.4 s after `PLAY`, with swing 50 %, ONLY,
master 50 % and the group volumes at their defaults. The pan setting made
no measurable difference (at most 0.2 points), so only the centered runs
are shown.

| Rhythm | 120 BPM | 380 BPM |
|---|---:|---:|
| ROCK 9 | 61.1% | 60.1% |
| DISCO 6 | 58.3% | 59.9% |
| 5/4 BEAT 2 | 53.3% | 53.4% |
| AFRO | 52.8% | 53.2% |
| SAMBA | 51.2% | 51.4% |
| ROCK 10 | 46.0% | 48.2% |
| BOSSA NOVA 3 | 43.3% | 48.2% |
| ROCK 6 | 47.7% | 46.8% |
| CHA CHA | 45.6% | 46.3% |
| RUMBA | 43.0% | 43.7% |
| MAMBO | 41.6% | 42.0% |
| BEGUINE | 39.2% | 42.0% |
| ROCK WALTZ | 37.3% | 40.9% |
| ROCK 8 | 39.8% | 40.7% |
| ROCK 3 | 39.1% | 37.3% |
| DISCO 2 | 39.1% | 37.3% |
| DISCO 5 | 38.9% | 37.1% |
| ROCK 7 | 38.9% | 37.1% |
| ROCK 11 | 37.8% | 37.1% |
| ROCK 12 | 37.7% | 35.8% |
| DISCO 4 | 37.7% | 35.8% |
| POPS 3 | 34.9% | 37.1% |
| ROCK 4 | 34.9% | 37.1% |
| DISCO 1 | 35.1% | 37.1% |
| SWING 2 | 36.7% | 36.8% |
| 5/4 BEAT 3 | 36.7% | 35.8% |
| ROCK 2 | 35.4% | 35.3% |
| JAZZ WALTZ | 35.1% | 35.2% |
| BALLAD 3 | 31.4% | 35.2% |
| SWING 1 | 33.8% | 35.2% |
| WALTZ | 33.7% | 35.1% |
| 5/4 BEAT 1 | 33.6% | 35.0% |
| SWING 3 | 30.6% | 30.6% |
| SHUFFLE | 30.1% | 30.0% |
| TANGO | 30.0% | 30.1% |
| HABANERA | 30.1% | 30.0% |
| DISCO 3 | 30.1% | 30.0% |
| ROCK 5 | 30.0% | 29.9% |
| ROCK 1 | 29.9% | 30.0% |
| MARCH | 29.9% | 29.9% |
| BALLAD 2 | 26.1% | 29.8% |
| POPS 1 | 29.0% | 29.1% |
| BOSSA NOVA 1 | 26.0% | 26.0% |
| BOSSA NOVA 2 | 26.0% | 26.0% |
| FOXTROT | 23.8% | 23.9% |
| POPS 2 | 23.4% | 23.8% |
| BALLAD 1 | 18.9% | 23.7% |
| ENKA | 19.0% | 19.0% |

## Intro/fill cost per group

Intro and fill-in figures are one per group; each row covers all three
rhythms. Each run selects the group with variation NONE, starts the
transport stopped and triggers the figure with `SEQ`. `c` is centered;
*pan* has all six group pans fully left.

| # | Rhythms | 120 c | 120 pan | 380 c | 380 pan |
|---:|---|---:|---:|---:|---:|
| 1 | WALTZ / JAZZ WALTZ / ROCK WALTZ | 48.3% | 51.9% | 61.0% | 64.7% |
| 2 | BALLAD 1 / BALLAD 2 / BALLAD 3 | 56.0% | 59.9% | 60.3% | 64.4% |
| 3 | 5/4 BEAT 1 / 5/4 BEAT 2 / 5/4 BEAT 3 | 56.2% | 60.4% | 56.7% | 60.6% |
| 4 | MAMBO / RUMBA / BEGUINE | 66.2% | 70.6% | 66.2% | 70.5% |
| 5 | POPS 1 / POPS 2 / POPS 3 | 40.8% | 44.1% | 46.4% | 49.9% |
| 6 | ROCK 4 / ROCK 5 / ROCK 6 | 49.5% | 53.0% | 55.4% | 59.1% |
| 7 | ROCK 10 / ROCK 11 / ROCK 12 | 53.9% | 57.7% | 53.8% | 57.8% |
| 8 | DISCO 4 / DISCO 5 / DISCO 6 | 29.9% | 33.2% | 35.9% | 39.4% |
| 9 | FOXTROT / SHUFFLE / MARCH | 24.9% | 27.9% | 25.0% | 28.1% |
| 10 | SWING 1 / SWING 2 / SWING 3 | 33.8% | 37.0% | 35.2% | 38.4% |
| 11 | BOSSA NOVA 1 / BOSSA NOVA 2 / BOSSA NOVA 3 | 31.6% | 35.1% | 31.5% | 35.2% |
| 12 | CHA CHA / SAMBA / AFRO | 45.8% | 49.4% | 46.3% | 50.2% |
| 13 | ENKA / TANGO / HABANERA | 42.7% | 46.3% | 42.7% | 46.4% |
| 14 | ROCK 1 / ROCK 2 / ROCK 3 | 55.9% | 59.7% | 55.8% | 59.7% |
| 15 | ROCK 7 / ROCK 8 / ROCK 9 | 64.4% | 68.5% | 62.7% | 66.7% |
| 16 | DISCO 1 / DISCO 2 / DISCO 3 | 49.8% | 53.4% | 55.6% | 59.5% |

## MIDI note triggering cost

The `KR1_MIDI_IN` measurement build (50,960 B against the 49,592 B default
dry build) was run with MIDI on and the transport stopped, then over the
worst rhythm and the worst intro/fill. The chord fires one General MIDI
note for every voice; the repeated runs send it again every 250 ms while
the previous tails are still ringing, which is what a played drum part
does.

| Run | Worst block |
|---|---:|
| all twelve voices, one chord, centered | 93.2% |
| all twelve voices, retriggered, centered | 98.3% |
| all twelve voices, one chord, all pans left | 100.9% (1 overrun) |
| all twelve voices, retriggered, all pans left | 103.5% (6 overruns) |
| ROCK 9 at 380 BPM, no notes (control) | 59.8% |
| ROCK 9 at 380 BPM plus the retriggered chord | 99.7% |
| group 4 intro at 380 BPM centered, no notes | 66.5% |
| group 4 intro at 380 BPM centered plus one chord | 94.2% |
| group 4 intro at 380 BPM centered plus the retriggered chord | 99.9% |
| group 4 intro at 380 BPM panned, no notes (control) | 70.9% |
| group 4 intro at 380 BPM panned plus one chord | 100.5% (1 overrun) |
| group 4 intro at 380 BPM panned plus the retriggered chord | 104.9% (11 overruns) |
| group 15 intro at 120 BPM panned, no notes (control) | 68.9% |
| group 15 intro at 120 BPM panned plus one chord | 100.1% (1 overrun) |
| group 15 intro at 120 BPM panned plus the retriggered chord | 103.8% (12 overruns) |

The extra cost of the chord over an intro/fill is mostly **pan**, not
extra voices. Any non-centered pan makes `mixer_centred()` false and moves
the block from `render_block_centred()` (one shared coefficient per voice)
to `render_block_stereo()` (two coefficients per voice plus two channel
accumulators). Panning the chord by itself moves it from 98.3% to 103.5%;
the sequencer then adds only about 1-2 points on top, because the voices
are monophonic and the conga/tom and open/closed-hat pairs are mutually
exclusive. Centered, even the retriggered chord over the group 4 intro
fits at 99.9%. The documented worst scheduled case is panned, however, and
there the chord crosses 100%, so note triggering stays compiled out of the
default build; the clock and transport side of MIDI is unaffected. See
[midi.md](midi.md).
