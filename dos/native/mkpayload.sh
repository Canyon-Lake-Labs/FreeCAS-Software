#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-CLL-2.0
#
# Build the native DOS desktop and text shell, then assemble the payload tree
# the FreeCAS base expects:
#
#   build/payload/FREECAS/BIN/FREECAS.EXE   (graphical desktop)
#   build/payload/FREECAS/BIN/FCSHELL.EXE   (text shell)

set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"

if [ -z "${WATCOM:-}" ]; then
    for d in "$HOME/.cache/openwatcom" /opt/watcom /usr/local/watcom "$HOME/watcom"; do
        if [ -x "$d/binl/wcc" ]; then
            WATCOM="$d"
            break
        fi
    done
fi

if [ -z "${WATCOM:-}" ] || [ ! -x "$WATCOM/binl/wcc" ]; then
    echo "error: OpenWatcom not found. Set WATCOM=/path/to/openwatcom." >&2
    echo "       Download: https://github.com/open-watcom/open-watcom-v2/releases" >&2
    exit 1
fi

make -C "$HERE/../desktop" WATCOM="$WATCOM"
make -C "$HERE" WATCOM="$WATCOM"

OUT="$ROOT/build/payload/FREECAS/BIN"
mkdir -p "$OUT"
cp -f "$HERE/../desktop/freecas.exe" "$OUT/FREECAS.EXE"
cp -f "$HERE/fcshell.exe" "$OUT/FCSHELL.EXE"

echo
echo "payload ready: $ROOT/build/payload"
echo "  $OUT/FREECAS.EXE   desktop"
echo "  $OUT/FCSHELL.EXE   text shell"
echo
echo "Build the image in the base repo with:"
echo "  make image FREECAS_PAYLOAD=$ROOT/build/payload"
