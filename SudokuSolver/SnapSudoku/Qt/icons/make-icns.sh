#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright 2026 Vijayakumar Balakrishnan
#
# Make the macOS app icon from the square artwork: make-icns.sh <artwork.png> <out.icns>
# The artwork is scaled into Apple's icon grid (824 px of a 1024 px canvas,
# centred, transparent margin) and saved at every size an .icns holds.
# Run by CMake whenever icons/app-icon.png changes.
set -eu

artwork=$1
output=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# Scale the artwork to 824 px, then pad it to a transparent 1024 px canvas
sips -s format png -z 824 824 "$artwork" --out "$work/art.png" >/dev/null
sips --padToHeightWidth 1024 1024 "$work/art.png" --out "$work/canvas.png" >/dev/null

iconset="$work/SnapSudoku.iconset"
mkdir "$iconset"
for size in 16 32 128 256 512; do
    sips -z $size $size "$work/canvas.png" --out "$iconset/icon_${size}x${size}.png" >/dev/null
    double=$((size * 2))
    sips -z $double $double "$work/canvas.png" --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$iconset" -o "$output"
