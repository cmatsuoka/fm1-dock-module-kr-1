# Changelog

Notable changes to KR-1. Version 1 is the first release.

## Version 2

- The tempo knob is rate sensitive: slow turns step 0.1 BPM and faster turns
  step up to 5 BPM. A whole-BPM step rounds to an integer in the direction of
  the turn instead of carrying a leftover fraction.
- Group knobs on the volume pages update the mixer in place instead of opening
  the focus view. Only the value and level bar of the changed column are
  redrawn, so the instrument names no longer flicker.
- Updated libkrypton to 0.4.3, which lowers the render cost. The worst rhythm
  is now ROCK 9 at 61.1% of the block budget and the worst intro/fill is 70.5%.

## Version 1

Initial version. 48 rhythms with intro/fill in, tempo and swing control, MIDI
sync, and adjustable volume and pan per instrument group.
