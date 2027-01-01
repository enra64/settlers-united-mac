#!/bin/bash
# Tests su-start.exe in the real CrossOver, with a fake launcher in a throwaway bottle.
# Needs CrossOver and mingw-w64, but no game and no SU. Takes about a minute and briefly
# opens a few windows. Run it after every CrossOver update.
# Usage: tests/integration.sh
set -uo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
cx="${CROSSOVER_APP:-/Applications/CrossOver.app}/Contents/SharedSupport/CrossOver/bin"
name="su-start-test-$$"; b="$HOME/Library/Application Support/CrossOver/Bottles/$name"
tmp=$(mktemp -d); fails=0
cleanup() { WINEPREFIX="$b" "$cx/wineserver" -k; "$cx/cxbottle" --bottle "$name" --delete --force; rm -rf "$tmp"; }
trap 'cleanup >/dev/null 2>&1' EXIT
ok() { if [ "$1" -eq 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fails=$((fails+1)); fi; }
# Output goes to files: Wine's background processes would keep a pipe open.
run() { local out=$1; shift; "$cx/wine" --bottle "$name" "$@" >"$tmp/$out" 2>"$tmp/$out.err" </dev/null; }
build() { x86_64-w64-mingw32-gcc -O2 -Wall -Werror -s -mwindows "$@" -lpsapi || { echo "build failed"; exit 1; }; }

[ -x "$cx/wine" ] || { echo "CrossOver not found"; exit 2; }
"$cx/cxbottle" --bottle "$name" --create --template win10_64 >"$tmp/create" 2>&1 </dev/null || { cat "$tmp/create"; exit 1; }
"$repo/isolate.sh" "$name" || exit 1
c="$b/drive_c"; mkdir -p "$c/Program Files/Settlers United"
build -o "$c/fake.exe" "$repo/tests/fake-launcher.c"
build -o "$c/dialog.exe" "$repo/tests/read-dialog.c"
build -DSYSTEM_LABEL_TYPE=99 -o "$c/unknown-table.exe" "$repo/su-start.c"
build -DPATCH_TRIES=0 -o "$c/patch-fails.exe" "$repo/su-start.c"
cp "$repo/su-start.exe" "$c/su-start.exe"

# expect_dialog <program> <text>: it must show an error and exit with 1
expect_dialog() {
  run dialog 'C:\dialog.exe' & local d=$!
  run start "C:\\$1.exe"; local rc=$?; wait $d
  ok $((rc != 1)) "$1: exits with an error"
  grep -qF "$2" "$tmp/dialog"; ok $? "$1: dialog explains it"
}

run check 'C:\su-start.exe' --check; ok $? "--check accepts this CrossOver"
run check2 'C:\unknown-table.exe' --check; ok $(($? != 1)) "--check rejects an unknown table"
expect_dialog su-start "could not be started"
cp "$c/fake.exe" "$c/Program Files/Settlers United/Settlers United.exe"
expect_dialog unknown-table "table of security IDs looks different"
expect_dialog patch-fails "not found in the running launcher"
# A launcher that survived would write its result within 5 seconds.
sleep 6; test ! -e "$c/result.txt"; ok $? "after an error no launcher is left running"

run start 'C:\su-start.exe'; ok $? "normal start: no error"
grep -q 'sid65=1 last=0 resizable=0 moved=1 vpn_off=1' "$c/result.txt"; ok $? "normal start: launcher is patched, sized and locked"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failed"; tail -n 20 "$tmp"/{check,check2,dialog,start} "$c/result.txt"; exit 1; }
