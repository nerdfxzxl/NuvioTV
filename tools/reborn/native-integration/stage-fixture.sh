#!/usr/bin/env bash
set -euo pipefail
legacy="$(realpath "$1")"
out="$2"
mkdir -p "$out/fixture/art/poster" "$out/fixture/fonts"
# Original bundled fonts and icons, plus a small subset of the existing local
# artwork fixture. No private assets, account files, addons or tokens.
cp -a "$legacy/deploy/app/fonts/." "$out/fixture/fonts/"
for n in $(seq -w 0 11); do
  cp "$legacy/deploy/app/art/$n.jpg" "$out/fixture/art/"
  cp "$legacy/deploy/app/art/poster/$n.jpg" "$out/fixture/art/poster/"
done
for dir in icones marcas; do
  if [ -d "$legacy/deploy/app/art/$dir" ]; then cp -a "$legacy/deploy/app/art/$dir" "$out/fixture/art/"; fi
done
