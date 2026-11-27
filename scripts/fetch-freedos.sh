#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-CLL-2.0
#
# Fetch the FreeDOS kernel and FreeCOM sources into vendor/freedos/.
#
# These sources are GPLv2. They are NOT part of the CLL-licensed Work. They are
# fetched rather than vendored so the repository does not redistribute them, and
# so a build can be reproduced from upstream.
#
# Override the pinned versions with:
#   FREEDOS_KERNEL_REF=ke2046 FREEDOS_FREECOM_REF=<commit> ./scripts/fetch-freedos.sh

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="$ROOT/vendor/freedos"
KERNEL_URL="https://github.com/FDOS/kernel.git"
FREECOM_URL="https://github.com/FDOS/freecom.git"
KERNEL_REF="${FREEDOS_KERNEL_REF:-ke2046}"
FREECOM_REF="${FREEDOS_FREECOM_REF:-master}"

command -v git >/dev/null 2>&1 || {
    echo "error: git is required" >&2
    exit 1
}

mkdir -p "$DEST"

fetch() {
    local name="$1" url="$2" ref="$3" out="$DEST/$4"

    if [ -d "$out/.git" ]; then
        echo "==> updating $name ($ref)"
        git -C "$out" fetch --depth 1 origin "$ref"
        git -C "$out" checkout --detach FETCH_HEAD
    else
        echo "==> cloning $name ($ref)"
        if ! git clone --depth 1 --branch "$ref" "$url" "$out" 2>/dev/null; then
            git clone --depth 1 "$url" "$out"
            git -C "$out" checkout --detach "$ref"
        fi
    fi

    # Keep the upstream license next to the source.
    local lic
    for lic in LICENSE COPYING LICENSE.txt COPYING.txt; do
        if [ -f "$out/$lic" ]; then
            cp -f "$out/$lic" "$out/LICENSE.upstream"
            break
        fi
    done
}

fetch "FreeDOS kernel" "$KERNEL_URL" "$KERNEL_REF" kernel
fetch "FreeCOM" "$FREECOM_URL" "$FREECOM_REF" freecom

{
    echo "FreeDOS sources fetched by scripts/fetch-freedos.sh"
    echo "Fetched: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo
    echo "kernel   $KERNEL_URL"
    echo "  ref    $KERNEL_REF"
    echo "  commit $(git -C "$DEST/kernel" rev-parse HEAD)"
    echo
    echo "freecom  $FREECOM_URL"
    echo "  ref    $FREECOM_REF"
    echo "  commit $(git -C "$DEST/freecom" rev-parse HEAD)"
    echo
    echo "License: GPL-2.0 (see third-party/GPL-2.0.txt)"
} > "$DEST/VERSIONS.txt"

echo
echo "Fetched into $DEST"
cat "$DEST/VERSIONS.txt"
echo
echo "These sources are GPLv2. If you distribute FreeDOS binaries built from"
echo "them, you must provide the corresponding source. Keep VERSIONS.txt with"
echo "any image you publish."
