#!/bin/sh
# Build the out-of-tree KR-1 module through fm1-dock's tools/hbmod.py.
#
#   ./build.sh
#   FM1_DOCK=/path/to/fm1-dock JIELI_TOOLCHAIN=/opt/jieli ./build.sh
#
# Set KRYPTON_SOURCE to build libkrypton from a local checkout instead of
# fetching the pinned commit.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")" && pwd)"
FM1_DOCK="${FM1_DOCK:-$ROOT/../fm1-dock}"

if [ ! -f "$FM1_DOCK/tools/hbmod.py" ]; then
    echo "error: no fm1-dock checkout at $FM1_DOCK (set FM1_DOCK)" >&2
    exit 1
fi

"$ROOT/scripts/vendor-krypton.sh"

# hbmod.py resolves absolute paths; Docker needs the project mounted at the
# same path, which build.py takes from HB_MOUNT.
case ":${HB_MOUNT:-}:" in
    *":$ROOT:"*) ;;
    *) HB_MOUNT="$ROOT${HB_MOUNT:+:$HB_MOUNT}" ;;
esac
export HB_MOUNT

exec python3 "$FM1_DOCK/tools/hbmod.py" "$ROOT/kr-1"
