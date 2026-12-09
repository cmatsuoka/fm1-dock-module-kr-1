#!/usr/bin/env bash
#
# Fetch/prepare libkrypton for the KR-1 module.
#
# The engine is libkrypton. Its sources are taken from KRYPTON_SOURCE and
# copied into KRYPTON_DIR, where they are compiled. The source tree is never
# written to: it may be a checkout that belongs to somebody else.
#
# By default the pinned upstream commit is fetched from KRYPTON_REPO. Point
# KRYPTON_SOURCE at a local checkout to build from the filesystem instead.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
KRYPTON_REPO="${KRYPTON_REPO:-https://github.com/cmatsuoka/libkrypton.git}"
# Pinned for reproducibility. Update deliberately.
KRYPTON_COMMIT="${KRYPTON_COMMIT:-9f3a20fc37aed0564764487aa95cfc2c84aadb8a}"
# A local checkout to build from instead of the pinned commit.
KRYPTON_SOURCE="${KRYPTON_SOURCE:-}"
# Where the git checkout is kept, and the clean source copy the build uses.
KRYPTON_SRC_DIR="${KRYPTON_SRC_DIR:-$ROOT/vendor/krypton-src}"
KRYPTON_DIR="${KRYPTON_DIR:-$ROOT/vendor/krypton}"

if [ -z "$KRYPTON_SOURCE" ]; then
    KRYPTON_SOURCE="$KRYPTON_SRC_DIR"

    if [ ! -d "$KRYPTON_SOURCE/.git" ]; then
        rm -rf "$KRYPTON_SOURCE"
        mkdir -p "$(dirname "$KRYPTON_SOURCE")"
        git clone "$KRYPTON_REPO" "$KRYPTON_SOURCE"
    else
        # Keep an existing cache pointed at the requested repository.
        git -C "$KRYPTON_SOURCE" remote set-url origin "$KRYPTON_REPO"
    fi

    if ! git -C "$KRYPTON_SOURCE" fetch --depth 1 origin "$KRYPTON_COMMIT"; then
        cat >&2 <<MSG
error: the pinned engine commit could not be fetched.

  $KRYPTON_COMMIT

The commit has to be in the upstream repository:

  git -C $KRYPTON_SOURCE fetch origin $KRYPTON_COMMIT

A local checkout of the library can be used instead:

  KRYPTON_SOURCE=/path/to/libkrypton ./scripts/vendor-krypton.sh
MSG
        exit 1
    fi

    # The checkout is forced so the pinned commit is what gets built.
    git -C "$KRYPTON_SOURCE" checkout --force --detach "$KRYPTON_COMMIT"
fi

if [ ! -d "$KRYPTON_SOURCE/src" ] || [ ! -d "$KRYPTON_SOURCE/include" ]; then
    echo "error: the library sources are missing: $KRYPTON_SOURCE" >&2
    exit 1
fi

# Compile a copy of the sources so the checkout they come from stays untouched
# and every machine builds the same tree. No docs/, tests/ or examples/.
rm -rf "$KRYPTON_DIR"
mkdir -p "$KRYPTON_DIR"
cp -R "$KRYPTON_SOURCE/include" "$KRYPTON_DIR/include"
cp -R "$KRYPTON_SOURCE/src" "$KRYPTON_DIR/src"
if [ -f "$KRYPTON_SOURCE/LICENSE" ]; then
    cp "$KRYPTON_SOURCE/LICENSE" "$KRYPTON_DIR/LICENSE"
fi

echo "vendored libkrypton $KRYPTON_COMMIT into ${KRYPTON_DIR#$ROOT/}"
