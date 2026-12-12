#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Host-side KR-1 tests. The module code is compiled unchanged with a recording
# fm1-dock host table; libkrypton is built for the host beside it.
#
#   tests/run-tests.sh          the C tests
#   tests/run-tests.sh --build  also run ./build.sh and check the .dock
#   tests/run-tests.sh --emu    also run a dense rhythm in fm1-emu and check
#                               the worst render time against the block budget
#   tests/run-tests.sh --all    --build and --emu
set -eu

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FM1_DOCK="${FM1_DOCK:-$ROOT/../fm1-dock}"
CC="${CC:-cc}"
OUT="$ROOT/build/tests"

if [ ! -f "$FM1_DOCK/firmware/dock/hb_module.h" ]; then
    echo "error: no fm1-dock checkout at $FM1_DOCK (set FM1_DOCK)" >&2
    exit 1
fi
if [ ! -d "$ROOT/vendor/krypton/src" ]; then
    "$ROOT/scripts/vendor-krypton.sh"
fi

mkdir -p "$OUT"
"$CC" -std=gnu99 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
    -DKR1_TEST -DKRYPTON_RENDER_RING1_BUS -DKRYPTON_RENDER_LTI -DKRYPTON_OPEN_HAT_PRIORITY \
    -I"$FM1_DOCK/firmware/dock" \
    -I"$ROOT/kr-1" \
    -I"$ROOT/vendor/krypton/include" \
    -I"$ROOT/vendor/krypton/src" \
    "$ROOT/tests/test_kr1.c" \
    "$ROOT/kr-1/kr1_module.c" \
    "$ROOT/kr-1/kr1_mailbox.c" \
    "$ROOT/kr-1/kr1_settings.c" \
    "$ROOT/kr-1/kr1_display.c" \
    "$ROOT/kr-1/kr1_assets.c" \
    "$ROOT"/vendor/krypton/src/*.c \
    -o "$OUT/test_kr1"
"$OUT/test_kr1"

do_build=0
do_emu=0
for arg in "$@"; do
    case "$arg" in
        --build) do_build=1 ;;
        --emu) do_emu=1 ;;
        --all) do_build=1; do_emu=1 ;;
        *) echo "error: unknown option $arg" >&2; exit 2 ;;
    esac
done

if [ "$do_build" = 1 ]; then
    if [ -z "${JIELI_TOOLCHAIN:-}" ]; then
        for d in /opt/jieli "$HOME/.jieli/toolchain"; do
            if [ -x "$d/pi32v2/bin/clang" ]; then
                JIELI_TOOLCHAIN="$d"
                export JIELI_TOOLCHAIN
                break
            fi
        done
    fi
    "$ROOT/build.sh"
    INFO="$(python3 "$FM1_DOCK/tools/hbmod.py" --info "$FM1_DOCK/build/modules/kr-1.dock")"
    echo "$INFO"
    case "$INFO" in
        *"ok"*) ;;
        *) echo "error: the built module did not verify" >&2; exit 1;;
    esac
    BSS="$(printf '%s\n' "$INFO" | sed -n 's/.*bss \([0-9]*\) B.*/\1/p')"
    if [ -n "$BSS" ] && [ "$BSS" -gt $((272 * 1024)) ]; then
        echo "error: module .bss $BSS B exceeds the 272 KiB budget" >&2
        exit 1
    fi
fi

if [ "$do_emu" = 1 ]; then
    if [ ! -x "${FM1_LIVE:-$ROOT/../fm1-emu/target/release/fm1-live}" ] &&
       [ ! -x "$HOME/work/fm1-emu/target/release/fm1-live" ]; then
        echo "skip: no fm1-live (set FM1_LIVE for the emulator CPU check)" >&2
        exit 0
    fi
    # A dense pattern (ROCK 6 C) from the default ROCK 1 A. The emulator is
    # the integration/CPU check; the host tests are the byte-exact audio test.
    "$ROOT/scripts/run-emu.py" --no-build --ms 3800 --keys "1200:e6:-22,1600:12" --out "$OUT/emu" >/dev/null
    line="$(grep 'render:' "$OUT/emu/log.txt" | tail -1)"
    worst="$(printf '%s\n' "$line" | sed -n 's/.*worst \([0-9][0-9]*\) .*/\1/p')"
    overruns="$(printf '%s\n' "$line" | sed -n 's/.* \([0-9][0-9]*\) overruns.*/\1/p')"
    if [ -z "$worst" ] || [ -z "$overruns" ]; then
        echo "error: no render timing in $OUT/emu/log.txt" >&2
        exit 1
    fi
    budget=$((5800 * 24))
    target=$((2900 * 24))
    echo "CPU: worst $worst ticks of $budget (target $target), $overruns overruns"
    if [ "$overruns" -ne 0 ] || [ "$worst" -gt "$budget" ]; then
        echo "error: the dense render exceeded the block budget" >&2
        exit 1
    fi
fi
