#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Gets EmuTOS 1.4, the free TOS that comes with the app: its two images, its
# licence, and the source archive that the GPL asks for. All are the EmuTOS
# project's own files, unchanged, checked by their SHA-256 sums.
#   tools/get-emutos.sh [folder]     (default: dist/emutos)

set -euo pipefail
cd "$(dirname "$0")/.."

from=https://sourceforge.net/projects/emutos/files/emutos/1.4
out=${1:-dist/emutos}
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

get() {  # name, sum
    curl --fail --silent --show-error --location --retry 4 --retry-all-errors --max-time 180 \
        -o "$tmp/$1" "$from/$1/download"
    echo "$2  $tmp/$1" | sha256sum --check --quiet
}
get emutos-192k-1.4.zip 59abac06a2d29b0864c5a7cfb2af65f022c337aed34188e174a9a08cc737e4bc
get emutos-256k-1.4.zip aadd90cf0c99925d3f2943149dd51ee4deb6015aefe22ade4a5e6c04fb6f2e9d
get emutos-src-1.4.tar.gz 98977ab2593d9ab81d6fcf9629f6781369912e3fe05c224a35147d5665749702

unzip -p "$tmp/emutos-192k-1.4.zip" emutos-192k-1.4/etos192us.img > "$out/etos192us.img"
unzip -p "$tmp/emutos-256k-1.4.zip" emutos-256k-1.4/etos256us.img > "$out/etos256us.img"
unzip -p "$tmp/emutos-192k-1.4.zip" emutos-192k-1.4/doc/license.txt > "$out/EMUTOS-LICENSE.txt"
cp "$tmp/emutos-src-1.4.tar.gz" "$out/"
wc -c "$out"/*
