#!/bin/sh
# Side-by-side development preview. Keep the same private signing key for all upgrades.
set -eu
cd "$(dirname "$0")/.."
manifest=$(mktemp)
trap 'rm -f "$manifest"' EXIT HUP INT TERM
sed 's/package="org.leaf.tanuki.fastpreview"/package="org.leaf.tanuki.touchpreview152"/;s/android:label="@string\/app_name"/android:label="Tanuki C Preview (new)"/' Leaf-mobile/AndroidManifest.xml >"$manifest"
ANDROID_MANIFEST="$manifest" sh Leaf-mobile/build-android.sh
