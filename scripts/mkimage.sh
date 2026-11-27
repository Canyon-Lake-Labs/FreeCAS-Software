#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-CLL-2.0
#
# Build build/freecas.img: a bootable FreeDOS 1.4 Lite image with the FreeCAS
# boot configuration and drive tree.
#
# What this image is:
#   - FreeDOS 1.4 kernel + FreeCOM + utilities (GPLv2)
#   - FreeCAS FDCONFIG.SYS / FDAUTO.BAT
#   - the drive/ tree as C:
#
# What this image is NOT:
#   - it does not contain a DOS build of the FreeCAS userland. That port is not
#     finished. See docs/PORTING-TO-FREEDOS.md. If build/dos/freecas.exe exists,
#     it is copied to C:\FREECAS\BIN\FREECAS.EXE and launched automatically.
#
# Requires: curl, unzip, python3, mtools (mcopy, mmd, mdir).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build"
CACHE="$BUILD/cache"
IMG="$BUILD/freecas.img"
BASE_ZIP="$CACHE/FD14-LiteUSB.zip"
BASE_IMG="$CACHE/FD14LITE.img"
BASE_URL="https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/distributions/1.4/FD14-LiteUSB.zip"

need() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "error: $1 is required ($2)" >&2
        exit 1
    }
}

need curl "download the FreeDOS image"
need unzip "extract the FreeDOS image"
need python3 "read the partition offset"
need mcopy "write files into the image (install mtools)"
need mmd "create directories in the image (install mtools)"
need mdir "verify the image (install mtools)"

mkdir -p "$CACHE"

if [ ! -f "$BASE_IMG" ]; then
    if [ ! -f "$BASE_ZIP" ]; then
        echo "==> downloading FreeDOS 1.4 Lite ($(basename "$BASE_URL"))"
        curl -fL --retry 3 --retry-delay 2 -o "$BASE_ZIP" "$BASE_URL"
    fi
    echo "==> extracting FD14LITE.img"
    unzip -o -q "$BASE_ZIP" FD14LITE.img -d "$CACHE"
fi

echo "==> copying base image"
rm -f "$IMG"
cp -f "$BASE_IMG" "$IMG"

# The FreeDOS Lite image is MBR-partitioned. Find the FAT partition offset so
# mtools can address it with image@@offset.
OFFSET="$(python3 - "$IMG" <<'PY'
import struct, sys
with open(sys.argv[1], "rb") as f:
    mbr = f.read(512)
if len(mbr) < 512 or mbr[510:512] != b"\x55\xaa":
    raise SystemExit("not an MBR image")
starts = []
for i in range(4):
    e = mbr[446 + i * 16: 446 + (i + 1) * 16]
    if e[4] != 0:
        starts.append(struct.unpack("<I", e[8:12])[0])
if not starts:
    raise SystemExit("no partition found")
print(min(starts) * 512)
PY
)"

MTOOLS=(-i "${IMG}@@${OFFSET}")

echo "==> writing FreeCAS boot files (partition offset $OFFSET)"
mmd "${MTOOLS[@]}" ::/FREECAS 2>/dev/null || true
mcopy -o "${MTOOLS[@]}" "$ROOT/freedos/FDCONFIG.SYS" ::/FDCONFIG.SYS
mcopy -o "${MTOOLS[@]}" "$ROOT/freedos/FDAUTO.BAT"   ::/FDAUTO.BAT
mcopy -o "${MTOOLS[@]}" "$ROOT/freedos/FREECAS.TXT"  ::/FREECAS/README.TXT

# GPLv2 compliance: the image carries both license texts.
mcopy -o "${MTOOLS[@]}" "$ROOT/LICENSE"                      ::/FREECAS/LICENSE.TXT
mcopy -o "${MTOOLS[@]}" "$ROOT/third-party/GPL-2.0.txt"      ::/FREECAS/GPL2.TXT

echo "==> writing the C: drive tree"
mcopy -s -o "${MTOOLS[@]}" "$ROOT/drive/"* ::/

# The drive tree's AUTOEXEC.BAT is for the hosted shell; replace the root copy
# with the DOS stub so a non-FreeCAS boot path still starts FreeCAS.
mcopy -o "${MTOOLS[@]}" "$ROOT/freedos/AUTOEXEC.BAT" ::/AUTOEXEC.BAT

if [ -f "$ROOT/build/dos/freecas.exe" ]; then
    echo "==> installing the DOS userland"
    mcopy -o "${MTOOLS[@]}" "$ROOT/build/dos/freecas.exe" ::/FREECAS/BIN/FREECAS.EXE
else
    echo "==> no build/dos/freecas.exe; image will boot to a FreeDOS prompt"
fi

# Keep the GPL source record with the image.
cp -f "$ROOT/vendor/freedos/VERSIONS.txt" "$BUILD/freecas-VERSIONS.txt" 2>/dev/null || true

echo
echo "==> verifying"
mdir "${MTOOLS[@]}" ::/ | head -20
echo
mdir "${MTOOLS[@]}" ::/FREECAS | head -20

echo
echo "Built: $IMG"
echo
echo "Test it with:"
echo "  qemu-system-i386 -drive file=$IMG,format=raw -boot c"
echo "  dosbox-x -c \"boot $IMG\""
echo
echo "GPLv2: this image contains FreeDOS binaries. If you distribute it, you must"
echo "provide the corresponding source for those binaries. The exact versions are"
echo "recorded in $BUILD/freecas-VERSIONS.txt."
