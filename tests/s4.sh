#!/bin/bash
# Tests s4-fixes.sh and the DLLs in s4/ in the real CrossOver, in a throwaway bottle.
# Needs CrossOver 26.3 and mingw-w64, but no game, no HD patch and no SU. Takes about a minute
# and opens small windows. Run it after changes to s4/ or s4-fixes.sh.
# Usage: tests/s4.sh           set CX_BOTTLE_PATH to use another disk
# At the end it also runs the same checks without our DLLs. Once CrossOver passes one of them by
# itself, that fix may no longer be needed.
set -uo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
cx="${CROSSOVER_APP:-/Applications/CrossOver.app}/Contents/SharedSupport/CrossOver/bin"
name="s4-test-$$"; b="${CX_BOTTLE_PATH:-$HOME/Library/Application Support/CrossOver/Bottles}/$name"
tmp=$(mktemp -d); fails=0
cleanup() { WINEPREFIX="$b" "$cx/wineserver" -k; WINEPREFIX="$b" "$cx/wineserver" -w; "$cx/cxbottle" --bottle "$name" --delete --force; rm -rf "$tmp"; }
trap 'cleanup >/dev/null 2>&1' EXIT
ok() { if [ "$1" -eq 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fails=$((fails+1)); fi; }
run() { local out=$1; shift; (cd / && "$cx/wine" --bottle "$name" "$@" >"$tmp/$out" 2>"$tmp/$out.err" </dev/null); }

[ -x "$cx/wine" ] || { echo "CrossOver not found"; exit 2; }
i686-w64-mingw32-g++ -O2 -Wall -Werror -static -D_WIN32_WINNT=0x0a00 -Wl,--nxcompat -o "$tmp/S4_Main.exe" \
  "$repo/tests/s4-graphics.cpp" -lddraw -ld3d11 -ldxgi -ld2d1 -ld3dcompiler -lole32 -luuid -ldxguid \
  && echo 'int nothing(void) { return 0; }' | i686-w64-mingw32-gcc -shared -s -Wl,--disable-nxcompat -o "$tmp/old.dll" -x c - \
  || { echo "build failed"; exit 1; }
"$cx/cxbottle" --bottle "$name" --create --template win10_64 >"$tmp/create" 2>&1 </dev/null || { cat "$tmp/create"; exit 1; }
"$repo/isolate.sh" "$name" || exit 1
perl -pi -e 's/^(\[EnvironmentVariables\])$/$1\n"CX_GRAPHICS_BACKEND" = "dxmt"\n"WINEMSYNC" = "1"/' "$b/cxbottle.conf"
WINEPREFIX="$b" "$cx/wineserver" -k; WINEPREFIX="$b" "$cx/wineserver" -w

game="$b/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/games/thesettlers4"
win='C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\games\thesettlers4'
mkdir -p "$game" "$b/drive_c/plain"; cp "$tmp/S4_Main.exe" "$tmp/old.dll" "$game/"; cp "$tmp/S4_Main.exe" "$tmp/old.dll" "$b/drive_c/plain/"

"$repo/s4-fixes.sh" "$name" >"$tmp/fix1" 2>&1; ok $? "s4-fixes.sh runs"
"$repo/s4-fixes.sh" "$name" >"$tmp/fix2" 2>&1; ok $? "s4-fixes.sh runs again"
grep -q 'everything is in place already' "$tmp/fix2"; ok $? "...and finds nothing to do"

# After "menu shown", the surface macOS shows must be a newer one than after "map closed".
menu_is_visible() {
  perl -ne '$now = $1 if /macdrv_client_surface_present (\S+)/;
    if (/^##### map closed/) { $map = $now }
    if (/^##### menu shown/) { $n++; $good++ if $now ne $map }
    END { exit !($n == 3 && $good == 3) }' "$tmp/$1.err"
}
checks() { # checks <folder> <label>
  run "$2-layer" "$1\\S4_Main.exe" layer "C:\\$2-layer.txt" & local p1=$!
  run "$2-surface" --debugmsg +macdrv "$1\\S4_Main.exe" surface "C:\\$2-surface.txt"; local r2=$?
  wait $p1; local r1=$?
  # alone, because it measures time
  run "$2-nx" "$1\\S4_Main.exe" nx "C:\\$2-nx.txt" $([ "$2" = plain ] || echo plugin); local r3=$?
  results="$r1 $r2 $(menu_is_visible "$2-surface"; echo $?) $r3"
}
names=("picture behind an empty layer (HD patch)" "menu and map in one window" "menu is visible after leaving a map" "no stalls with old DLLs")
show() { for t in layer surface nx; do sed "s/^/      /" "$b/drive_c/$1-$t.txt"; done; }

checks "$win" fixed; i=0
for r in $results; do ok "$r" "with our DLLs: ${names[$i]}"; i=$((i+1)); done
checks 'C:\plain' plain; i=0
for r in $results; do
  if [ "$r" -eq 0 ]; then echo "note  CrossOver alone passes: ${names[$i]}"; else echo "ok    still needed: ${names[$i]}"; fi; i=$((i+1))
done

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failed"; cat "$tmp/fix1" "$tmp/fix2"; show fixed; exit 1; }
