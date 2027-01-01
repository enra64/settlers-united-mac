#!/bin/bash
# Fast tests. They need no CrossOver, no game and no network, and only touch a temp folder.
# Usage: tests/run.sh
set -uo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
fails=0
ok() { if [ "$1" -eq 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fails=$((fails+1)); fi; }
# check <description> <command...>   /   refuse: the command must fail
check() { local d=$1; shift; "$@" >/dev/null 2>&1; ok $? "$d"; }
refuse() { local d=$1; shift; if "$@" >/dev/null 2>&1; then ok 1 "$d"; else ok 0 "$d"; fi; }

# --- a fake CrossOver and home folder -------------------------------------------------
unset CX_BOTTLE_PATH
export HOME="$tmp/home" CROSSOVER_APP="$tmp/CrossOver.app" CALLS="$tmp/calls"
bin="$CROSSOVER_APP/Contents/SharedSupport/CrossOver/bin"
bottles="$HOME/Library/Application Support/CrossOver/Bottles"
mkdir -p "$bin" "$bottles" "$HOME/Documents" "$HOME/Desktop"
echo precious > "$HOME/Documents/keep.txt"; echo precious > "$HOME/Desktop/keep.txt"

make_bottle() { # like CrossOver: folders and drives linked to the Mac
  local b="$bottles/$1"
  mkdir -p "$b/drive_c/users/crossover/Desktop" "$b/dosdevices"
  ln -s "$HOME/Documents" "$b/drive_c/users/crossover/Documents"
  ln -s "$HOME/Desktop" "$b/drive_c/users/crossover/Desktop/My Mac Desktop"
  ln -s ../drive_c "$b/dosdevices/c:"; ln -s "$HOME" "$b/dosdevices/y:"; ln -s / "$b/dosdevices/z:"
  printf '[Bottle]\n"Version" = "1"\n[EnvironmentVariables]\n"OTHER" = "1"\n' > "$b/cxbottle.conf"
}
export bottles; export -f make_bottle
cat > "$bin/cxbottle" <<'X'
#!/bin/bash
make_bottle "$2"
X
cat > "$bin/wine" <<'X'
#!/bin/bash
b="$bottles/$2"; shift 2; echo "wine $*" >> "$CALLS"
case "$*" in
  *su-start.exe\ --check) exit "${CHECK_RC:-0}";;
  *gog-setup.exe*) ls "$b/drive_c/su-setup" > "$CALLS.stage";;
  *Settlers-United.exe*)
    mkdir -p "$b/drive_c/Program Files/Settlers United" "$b/drive_c/Program Files (x86)/Microsoft/EdgeWebView/Application/1"
    touch "$b/drive_c/Program Files/Settlers United/Settlers United.exe"
    [ -n "${NO_WEBVIEW:-}" ] || touch "$b/drive_c/Program Files (x86)/Microsoft/EdgeWebView/Application/1/msedgewebview2.exe";;
esac
X
printf '#!/bin/bash\nexit 0\n' | tee "$bin/wineserver" > "$bin/cxmenu"
chmod +x "$bin"/*

# --- su-start.c -----------------------------------------------------------------------
check "sidtable: compiles" cc -Wall -Werror -fsanitize=address,undefined -o "$tmp/t" "$repo/tests/test_sidtable.c"
"$tmp/t"; ok $? "sidtable: finds exactly the expected entry"

# --- isolate.sh -----------------------------------------------------------------------
make_bottle iso; b="$bottles/iso"
check "isolate: runs" "$repo/isolate.sh" iso
check "isolate: Mac files are untouched" grep -q precious "$HOME/Documents/keep.txt" "$HOME/Desktop/keep.txt"
check "isolate: Documents is a real, empty folder" test -d "$b/drive_c/users/crossover/Documents" -a ! -L "$b/drive_c/users/crossover/Documents" -a ! -e "$b/drive_c/users/crossover/Documents/keep.txt"
check "isolate: desktop link is gone" test ! -e "$b/drive_c/users/crossover/Desktop/My Mac Desktop"
check "isolate: Y: is the bottle" test "$(readlink "$b/dosdevices/y:")" = ..
check "isolate: Z: is CrossOver" test "$(readlink "$b/dosdevices/z:")" = "$CROSSOVER_APP"
check "isolate: C: is kept" test "$(readlink "$b/dosdevices/c:")" = ../drive_c
check "isolate: can run twice" "$repo/isolate.sh" iso
ln -s "$HOME" "$b/drive_c/sneaky"
refuse "isolate: reports links it does not know" "$repo/isolate.sh" iso
refuse "isolate: refuses an unknown bottle" "$repo/isolate.sh" nope
refuse "isolate: refuses an empty name" "$repo/isolate.sh" ""

# --- setup.sh -------------------------------------------------------------------------
in="$tmp/my files"; mkdir "$in"; gog="$in/setup_the_settlers_3_(1).exe"; su="$in/Settlers-United.exe"
touch "$gog" "$in/setup_the_settlers_3_(1)-1.bin" "$su"
refuse "setup: refuses a missing GOG installer" "$repo/setup.sh" "$in/no.exe" "$su" a
refuse "setup: refuses a missing SU installer" "$repo/setup.sh" "$gog" "$in/no.exe" a
refuse "setup: refuses swapped files" "$repo/setup.sh" "$su" "$gog" a
refuse "setup: refuses the .bin as game file" "$repo/setup.sh" "$in/setup_the_settlers_3_(1)-1.bin" "$su" a
touch "$in/setup_alone.exe"
refuse "setup: refuses a GOG installer without its .bin" "$repo/setup.sh" "$in/setup_alone.exe" "$su" a
refuse "setup: refuses an existing bottle" "$repo/setup.sh" "$gog" "$su" iso
check "setup: none of these created a bottle" test ! -e "$bottles/a"

: > "$CALLS"
CHECK_RC=1 refuse "setup: stops if su-start.exe does not support CrossOver" "$repo/setup.sh" "$gog" "$su" old
refuse "setup: ...before the GOG install" grep -q gog-setup "$CALLS"
NO_WEBVIEW=1 refuse "setup: stops if WebView2 is missing" "$repo/setup.sh" "$gog" "$su" noweb

: > "$CALLS"; b="$bottles/good"; conf="$b/cxbottle.conf"
check "setup: runs through" "$repo/setup.sh" "$gog" "$su" good
check "setup: GOG .bin is renamed to match the .exe" grep -qx gog-setup-1.bin "$CALLS.stage"
for line in '"CX_GRAPHICS_BACKEND" = "dxmt"' '"WINEMSYNC" = "1"' '"SDL_AUDIO_DEVICE_SAMPLE_FRAMES" = "2048"' '"OTHER" = "1"'; do
  check "setup: cxbottle.conf has $line once" test "$(grep -cxF "$line" "$conf")" = 1
done
check "setup: DirectSound is set" grep -qF 'SDL_AUDIO_DRIVER /d directsound' "$CALLS"
check "setup: s3u.exe sees Windows 7" grep -qF 'AppDefaults\s3u.exe /v Version /d win7' "$CALLS"
check "setup: zooming is off for the Legacy Engine" grep -qF 'S3\Game /v Zoom /t REG_DWORD /d 0' "$CALLS"
check "setup: su-start.exe is installed" grep -qF 'su-start.exe --install' "$CALLS"
check "setup: installers are removed" test ! -e "$b/drive_c/su-setup"
check "setup: bottle is isolated" test -z "$(find "$b" -type l ! -path '*/dosdevices/[cyz]:')"

# CX_BOTTLE_PATH is CrossOver's own variable for another bottle folder.
std=$bottles; export bottles="$tmp/other disk"; mkdir "$bottles"
CX_BOTTLE_PATH="$bottles" check "setup: uses CX_BOTTLE_PATH" "$repo/setup.sh" "$gog" "$su" moved
check "setup: ...and isolates the bottle there" test "$(readlink "$bottles/moved/dosdevices/z:")" = "$CROSSOVER_APP"
check "setup: ...and leaves the normal folder alone" test ! -e "$std/moved"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failed"; exit 1; }
