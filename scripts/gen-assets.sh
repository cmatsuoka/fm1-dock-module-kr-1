#!/bin/sh
# Regenerate the KR-1 generated headers by hand.
#
#   ./scripts/gen-assets.sh
#
# This is an offline tool, not part of ./build.sh: the generated headers are
# committed and the build only compiles them. Run it when the art or the fonts
# change, then commit the new headers.
#
# Needs Pillow and the source fonts (Determination in kr-1/tools/fonts and
# DejaVu Sans Mono at its usual system path). The PNGs are the original raster
# art; recreating them from Noto Music is a separate, optional step with
# kr-1/tools/make_note_icons.py.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"

python3 "$ROOT/kr-1/tools/gen_font.py"
python3 "$ROOT/kr-1/tools/gen_assets.py"
