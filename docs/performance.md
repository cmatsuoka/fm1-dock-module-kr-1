# Performance report

Worst render block as a percentage of the 5.8 ms budget (139,296
TIMER4 ticks), measured 2026-12-12 with `FM1_STRICT=1` at 240 MHz on
libkrypton `7282ecb`, using fm1-emu's `fm1-live` 0.5.1
(commit `45f9f0e53`, 2026-12-09). Lower is better.

## Per-rhythm cost

Each rhythm plays for about 4.4 s after `PLAY`, with swing 50 %, ONLY,
master 50 % and the group volumes at their defaults. The pan setting made
no measurable difference (at most 0.2 points), so only the centered runs
are shown.

| Rhythm | 120 BPM | 380 BPM |
|---|---:|---:|
| ROCK 9 | 77.3% | 75.8% |
| DISCO 6 | 74.3% | 75.3% |
| 5/4 BEAT 2 | 65.6% | 65.8% |
| SAMBA | 64.1% | 64.4% |
| AFRO | 64.0% | 64.6% |
| ROCK 6 | 59.3% | 58.8% |
| ROCK 10 | 59.1% | 61.5% |
| CHA CHA | 57.8% | 58.6% |
| BOSSA NOVA 3 | 54.7% | 60.3% |
| RUMBA | 50.9% | 51.4% |
| ROCK 8 | 50.0% | 51.8% |
| MAMBO | 49.3% | 49.6% |
| DISCO 5 | 48.1% | 45.8% |
| ROCK 7 | 48.1% | 45.8% |
| DISCO 2 | 47.7% | 45.8% |
| ROCK 3 | 47.7% | 45.8% |
| ROCK WALTZ | 46.7% | 51.2% |
| ROCK 12 | 46.6% | 44.2% |
| DISCO 4 | 46.5% | 44.1% |
| BEGUINE | 46.3% | 49.6% |
| ROCK 11 | 46.2% | 45.8% |
| SWING 2 | 45.8% | 46.0% |
| 5/4 BEAT 3 | 45.7% | 44.1% |
| ROCK 2 | 44.3% | 44.5% |
| DISCO 1 | 43.6% | 45.7% |
| JAZZ WALTZ | 43.6% | 44.2% |
| POPS 3 | 43.4% | 45.7% |
| ROCK 4 | 43.4% | 45.7% |
| 5/4 BEAT 1 | 41.9% | 44.4% |
| SWING 1 | 41.9% | 44.4% |
| WALTZ | 41.8% | 44.2% |
| BALLAD 3 | 39.6% | 44.3% |
| SWING 3 | 38.4% | 38.4% |
| POPS 1 | 36.3% | 36.6% |
| ROCK 5 | 36.0% | 35.7% |
| MARCH | 35.6% | 35.7% |
| ROCK 1 | 35.6% | 35.7% |
| TANGO | 35.6% | 35.7% |
| DISCO 3 | 35.1% | 35.7% |
| HABANERA | 35.1% | 35.6% |
| SHUFFLE | 35.1% | 35.7% |
| BALLAD 2 | 30.9% | 35.5% |
| BOSSA NOVA 2 | 30.5% | 30.4% |
| BOSSA NOVA 1 | 30.4% | 30.4% |
| FOXTROT | 28.3% | 28.3% |
| POPS 2 | 27.2% | 27.8% |
| ENKA | 22.3% | 22.3% |
| BALLAD 1 | 22.2% | 27.6% |

## Intro/fill cost per group

Intro and fill-in figures are one per group; each row covers all three
rhythms. Each run selects the group with variation NONE, starts the
transport stopped and triggers the figure with `SEQ`. `c` is centered;
*pan* has all six group pans off center.

| # | Rhythms | 120 c | 120 pan | 380 c | 380 pan |
|---:|---|---:|---:|---:|---:|
| 1 | WALTZ / JAZZ WALTZ / ROCK WALTZ | 65.8% | 69.9% | 66.9% | 71.1% |
| 2 | BALLAD 1 / BALLAD 2 / BALLAD 3 | 74.9% | 79.3% | 74.7% | 79.2% |
| 3 | 5/4 BEAT 1 / 5/4 BEAT 2 / 5/4 BEAT 3 | 72.5% | 77.1% | 69.7% | 74.4% |
| 4 | MAMBO / RUMBA / BEGUINE | 84.6% | 89.4% | 84.6% | 89.5% |
| 5 | POPS 1 / POPS 2 / POPS 3 | 49.4% | 53.6% | 47.0% | 51.1% |
| 6 | ROCK 4 / ROCK 5 / ROCK 6 | 68.0% | 72.1% | 67.6% | 71.8% |
| 7 | ROCK 10 / ROCK 11 / ROCK 12 | 55.4% | 59.3% | 64.6% | 69.0% |
| 8 | DISCO 4 / DISCO 5 / DISCO 6 | 30.0% | 33.6% | 30.0% | 33.7% |
| 9 | FOXTROT / SHUFFLE / MARCH | 30.9% | 34.6% | 30.8% | 34.4% |
| 10 | SWING 1 / SWING 2 / SWING 3 | 37.0% | 40.6% | 46.0% | 49.9% |
| 11 | BOSSA NOVA 1 / BOSSA NOVA 2 / BOSSA NOVA 3 | 33.3% | 37.2% | 33.3% | 37.2% |
| 12 | CHA CHA / SAMBA / AFRO | 48.6% | 52.9% | 48.6% | 52.7% |
| 13 | ENKA / TANGO / HABANERA | 54.4% | 58.7% | 54.4% | 58.7% |
| 14 | ROCK 1 / ROCK 2 / ROCK 3 | 67.9% | 72.1% | 67.5% | 71.7% |
| 15 | ROCK 7 / ROCK 8 / ROCK 9 | 86.9% | 91.7% | 85.1% | 89.7% |
| 16 | DISCO 1 / DISCO 2 / DISCO 3 | 67.5% | 71.8% | 67.5% | 71.7% |
