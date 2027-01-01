#!/bin/bash
# Cuts a CrossOver bottle's links to your Mac folders and drives.
# Usage: ./isolate.sh <bottle name>
# Quit everything running in the bottle first. This is not a sandbox, see README.md.
set -euo pipefail

die() { echo "error: $*" >&2; exit 1; }
[ $# -eq 1 ] && [ -n "$1" ] || { sed -n '2,4s/^# //p' "$0"; exit 2; }

app="${CROSSOVER_APP:-/Applications/CrossOver.app}"
[ -d "$app/Contents/SharedSupport/CrossOver" ] || die "CrossOver not found (set CROSSOVER_APP if it is not in /Applications)"
bottle_dir="${CX_BOTTLE_PATH:-$HOME/Library/Application Support/CrossOver/Bottles}/$1"
[ -d "$bottle_dir/drive_c/users/crossover" ] || die "no such bottle: $1"

# Only ever remove the links themselves. No -r and no trailing slash, so rm cannot
# reach the real folders behind them.
for link in "$bottle_dir"/drive_c/users/crossover/*; do
  [ -L "$link" ] || continue
  rm "$link"
  mkdir "$link"
done
link="$bottle_dir/drive_c/users/crossover/Desktop/My Mac Desktop"
if [ -L "$link" ]; then rm "$link"; fi

# CrossOver maps Y: to the home folder and Z: to the whole disk. Wine crashes on start
# if it cannot reach CrossOver's own files through a drive, so Z: gets just those. CrossOver
# saves its menu icons in the bottle folder, so Y: gets that. Without it, icons disappear.
for link in "$bottle_dir"/dosdevices/*; do
  [ "${link##*/}" = "c:" ] && continue
  if [ -L "$link" ]; then rm "$link"; fi
done
ln -s "$app" "$bottle_dir/dosdevices/z:"
ln -s .. "$bottle_dir/dosdevices/y:"

left=$(find "$bottle_dir/dosdevices" "$bottle_dir/drive_c" -type l ! -path '*/dosdevices/[cyz]:')
[ -z "$left" ] || die "links still in the bottle: $left"
