#!/bin/sh
# Restore losslessly packed reference assets. No network access required.
set -eu
cd "$(dirname "$0")"
for name in reference-sculpts.lmf6 reference-terrain-desktop.ltg; do
    [ -f "$name" ] && continue
    tmp=$(mktemp -d .unpack-XXXXXX)
    if cat "$name".tar.gz.part* | tar -xz -C "$tmp" && [ -s "$tmp/$name" ]; then
        mv "$tmp/$name" "$name"
        rmdir "$tmp"
    else
        rm -rf "$tmp"
        echo "Could not unpack $name" >&2
        exit 1
    fi
done
