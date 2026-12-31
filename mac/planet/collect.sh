#!/bin/bash
# Puts the planet page and the pictures it needs into one folder: collect.sh <target>
# Needs the submodule: git submodule update --init
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
TOOLS="$HERE/../../tools"
ART="$TOOLS/feedbackplanet/assets/planet_assets"
[ -d "$ART" ] || { echo "feedbackplanet fehlt: git submodule update --init" >&2; exit 1; }

mkdir -p "$1/art/buildings" "$1/art/planets" "$1/art/plants" "$1/art/sky" "$1/art/icons"
cp "$HERE/index.html" "$HERE/planet.css" "$HERE/planet.js" "$HERE/planet-data.js" "$1/"
cp "$ART"/buildings/*.png "$TOOLS"/planet_landmarks/*.png "$1/art/buildings/"
for p in magr vebl saye nebl mobl mapu; do cp "$ART/planets/$p.png" "$1/art/planets/"; done
cp "$ART"/trees_front/tree/*.png "$ART"/trees_front/bush/*.png "$1/art/plants/"
cp "$ART"/sky/*.png "$1/art/sky/"
# Small plants for the main window
for p in ma4 pi2 ei4 ro1 bu1; do cp "$ART/tree_icons/$p.png" "$1/art/icons/"; done
