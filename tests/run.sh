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
# Remembers registry values in <bottle>/reg, one "key|name|data" per line.
b="$bottles/$2"; shift 2; echo "wine $*" >> "$CALLS"
ubi="$b/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher"; touch "$b/reg"
case "$*" in
  *su-start.exe\ --check) exit "${CHECK_RC:-0}";;
  *su-start.exe\ --install) cp "$b/drive_c/su-setup/su-start.exe" "$b/drive_c/";;
  tasklist) printf 'Image Name   PID\n%s   8\n' "${OPEN:-services.exe}";;
  reg\ add*)
    key=$3; shift 3; name=''; data=''
    while [ $# -gt 0 ]; do case $1 in /v) name=$2; shift;; /d) data=$2; shift;; esac; shift; done
    grep -vF "$key|$name|" "$b/reg" > "$b/reg.new"; echo "$key|$name|$data" >> "$b/reg.new"; sort "$b/reg.new" > "$b/reg"; rm "$b/reg.new";;
  reg\ query*)
    name=''; [ "${4:-}" != /v ] || name=$5
    line=$(grep -F "$3|$name|" "$b/reg") || exit 1
    printf '%s\r\n    %s    REG_SZ    %s\r\n' "$3" "$name" "${line##*|}";;
  *gog-setup.exe*)
    ls "$b/drive_c/su-setup" > "$CALLS.stage"
    [ -n "${NO_GOG:-}" ] || echo 'HKLM\Software\WOW6432Node\GOG.com\Games\1207659185||' >> "$b/reg";;
  *UbisoftConnectInstaller.exe*) [ -n "${NO_UBI:-}" ] || { mkdir -p "$ubi"; touch "$ubi/upc.exe"; };;
  *regsvr32.exe*) echo 'HKLM\Software\Classes\CLSID\{E6CD0116-EEBA-4161-AA85-27DD9FB3A895}||' >> "$b/reg"; sort -u -o "$b/reg" "$b/reg";;
  *Settlers-United.exe*)
    mkdir -p "$b/drive_c/Program Files/Settlers United" "$b/drive_c/Program Files (x86)/Microsoft/EdgeWebView/Application/1"
    touch "$b/drive_c/Program Files/Settlers United/Settlers United.exe"
    [ -n "${NO_WEBVIEW:-}" ] || touch "$b/drive_c/Program Files (x86)/Microsoft/EdgeWebView/Application/1/msedgewebview2.exe";;
esac
X
printf '#!/bin/bash\nexit 0\n' | tee "$bin/wineserver" > "$bin/cxmenu"
chmod +x "$bin"/*
crossover_version() { /usr/libexec/PlistBuddy -c "Delete :CFBundleShortVersionString" -c "Add :CFBundleShortVersionString string $1" "$CROSSOVER_APP/Contents/Info.plist" >/dev/null 2>&1; }
crossover_version 26.3
# says <text> <command...>: the command must fail with this message
says() { local t=$1 out; shift; out=$("$@" 2>&1) && return 1; grep -qF -- "$t" <<<"$out"; }
# a fingerprint of everything in a bottle
state() { (cd "$1" && find . -type f ! -name '*.orig' -exec shasum {} + | sort; find . -type l -exec readlink {} + | sort); }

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
in="$tmp/my files"; mkdir "$in"; gog="$in/setup_the_settlers_3_(1).exe"; su="$in/Settlers-United.exe"; ubi="$in/UbisoftConnectInstaller (1).exe"
touch "$gog" "$in/setup_the_settlers_3_(1)-1.bin" "$su" "$ubi" "$in/setup_alone.exe" "$in/patch_the_settlers_3.exe"
check "setup: refuses a missing GOG installer" says "GOG installer not found" "$repo/setup.sh" "$in/no.exe" "$su" a
check "setup: refuses a missing SU installer" says "Settlers United installer not found" "$repo/setup.sh" "$gog" "$in/Settlers-United(9).exe" a
check "setup: refuses a missing Ubisoft installer" says "Ubisoft Connect installer not found" "$repo/setup.sh" "$su" "$in/UbisoftConnectInstaller.exe" a
check "setup: refuses the .bin as game file" says "use the .exe" "$repo/setup.sh" "$in/setup_the_settlers_3_(1)-1.bin" "$su" a
check "setup: refuses the GOG patch" says "patch is not needed" "$repo/setup.sh" "$in/patch_the_settlers_3.exe" "$su" a
check "setup: refuses a GOG installer without its .bin" says "incomplete" "$repo/setup.sh" "$in/setup_alone.exe" "$su" a
check "setup: refuses two bottle names" says "only one bottle name" "$repo/setup.sh" "$gog" "$su" a b
check "setup: refuses a path as bottle name" says "not an installer or a bottle name" "$repo/setup.sh" "$gog" "$su" ../a
check "setup: refuses unknown options" says "unknown option" "$repo/setup.sh" --hd "$gog" "$su" a
check "setup: needs SU for a new bottle" says "Settlers-United.exe is needed" "$repo/setup.sh" "$gog" a
check "setup: needs a game for a new bottle" says "needs a game" "$repo/setup.sh" "$su" a
before=$(state "$bottles/iso")
check "setup: refuses a bottle it did not make" says "not made by this script" "$repo/setup.sh" "$gog" "$su" iso
check "setup: ...and leaves it alone" test "$before" = "$(state "$bottles/iso")"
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


# again, with games from Ubisoft Connect, whose shortcuts have no icon
ubidir="$b/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher"; mkdir -p "$ubidir/data"; touch "$ubidir/data/s3.ico"
url="$b/drive_c/users/crossover/Desktop/The Settlers 3.url"; other="$b/drive_c/users/crossover/Desktop/other.url"
printf '[InternetShortcut]\r\nURL=uplay://launch/11784/0\r\n' > "$url"; printf '[InternetShortcut]\r\nURL=https://example.org/\r\n' > "$other"
echo 'HKLM\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Uplay Install 11784|DisplayIcon|C:/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/data/s3.ico' >> "$b/reg"; sort -o "$b/reg" "$b/reg"
: > "$CALLS"; check "icons: runs through" "$repo/setup.sh" good
check "icons: shortcut names the icon" grep -qF 'IconFile=C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\data\s3.ico' "$url"
check "icons: CrossOver is told" grep -qF 'winemenubuilder.exe -u C:\users\crossover\Desktop\The Settlers 3.url' "$CALLS"
refuse "icons: other shortcuts stay as they are" grep -q IconFile "$other"

# again in the same bottle
before=$(state "$b"); : > "$CALLS"
check "again: runs through with the same files" "$repo/setup.sh" "$su" "$gog" good
check "again: changes nothing" test "$before" = "$(state "$b")"
check "again: needs no files" "$repo/setup.sh" good
check "again: still changes nothing" test "$before" = "$(state "$b")"
refuse "again: starts no installer" grep -q -i -e gog-setup -e 'Settlers-United.exe' "$CALLS"
OPEN=s3u.exe check "again: stops while a game is open" says "still open in the bottle: s3u.exe" "$repo/setup.sh" good
OPEN="Settlers United.exe" check "again: stops while SU is open" says "Settlers United.exe" "$repo/setup.sh" good
perl -pi -e 's/^"WINEMSYNC".*/"WINEMSYNC" = "0"/; s/^"CX_GRAPHICS_BACKEND".*//' "$conf"
ln -s "$HOME/Desktop" "$b/drive_c/users/crossover/Downloads"
check "again: repairs settings and links" "$repo/setup.sh" good
check "again: ...WINEMSYNC" test "$(grep -F WINEMSYNC "$conf")" = '"WINEMSYNC" = "1"'
check "again: ...DXMT" test "$(grep -cxF '"CX_GRAPHICS_BACKEND" = "dxmt"' "$conf")" = 1
check "again: ...links" test ! -L "$b/drive_c/users/crossover/Downloads"
rm "$b/made-by-settlers-united-mac"
check "again: accepts a bottle from an older version" "$repo/setup.sh" good

# an interrupted setup can be continued
NO_GOG=1 check "interrupted: GOG install failed" says "GOG install probably failed" "$repo/setup.sh" "$gog" "$su" part
check "interrupted: the same command completes it" "$repo/setup.sh" "$gog" "$su" part
check "interrupted: a missing WebView2 can be added" "$repo/setup.sh" "$gog" "$su" noweb
check "interrupted: no leftovers" test ! -e "$bottles/part/drive_c/su-setup" -a ! -e "$bottles/noweb/drive_c/su-setup"

# --- Ubisoft and Settlers IV ----------------------------------------------------------
NO_UBI=1 check "ubisoft: says if its installer failed" says "Ubisoft Connect was not installed" "$repo/setup.sh" "$ubi" "$su" ubi
b="$bottles/ubi"; out=$("$repo/setup.sh" "$ubi" "$su" ubi 2>&1); ok $? "ubisoft: works without GOG"
grep -qF 'install your games' <<<"$out"; ok $? "ubisoft: says what to do next"
check "ubisoft: can be added to a GOG bottle" "$repo/setup.sh" "$ubi" good
check "ubisoft: ...is there" test -f "$bottles/good/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/upc.exe"
check "gog: can be added to a Ubisoft bottle" "$repo/setup.sh" "$gog" ubi
check "gog: ...is there" grep -q 1207659185 "$b/reg"

check "s4: says if the game is missing" says "Settlers IV is not installed" "$repo/s4-fixes.sh" ubi
s4="$b/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/games/thesettlers4"; wic="$b/drive_c/windows/syswow64/windowscodecs.dll"
mkdir -p "$s4" "${wic%/*}"; touch "$s4/S4_Main.exe"
original() { { head -c 64 /dev/zero; printf 'Wine builtin DLL%s' "$1"; } > "$wic"; }
original one
crossover_version 27.0
check "s4: refuses another CrossOver" says "made for CrossOver 26.3, yours is 27.0" "$repo/s4-fixes.sh" ubi
check "s4: ...setup.sh says so too" says "fixes are not complete" "$repo/setup.sh" ubi
check "s4: ...and nothing was placed" test "$(ls "$s4")" = S4_Main.exe
crossover_version 26.3
OPEN=S4_Main.exe check "s4: stops while the game is open" says "Settlers IV is running" "$repo/s4-fixes.sh" ubi
check "s4: setup.sh puts the fixes in place" "$repo/setup.sh" ubi
for f in "$repo"/s4/dlls/*.dll "$repo"/s4/plugins/*.asi; do
  n=${f##*/}; t="$s4/$n"; [ "$n" != windowscodecs.dll ] || t=$wic
  check "s4: $n is in place" cmp "$f" "$t"
  case $n in *.dll) check "s4: $n is used" grep -qF "S4_Main.exe\\DllOverrides|${n%.dll}|native,builtin" "$b/reg";; esac
done
check "s4: the original windowscodecs.dll is kept" grep -qa 'DLLone' "$wic.orig"
before=$(state "$b")
check "s4: again" "$repo/s4-fixes.sh" ubi
check "s4: ...changes nothing" test "$before" = "$(state "$b")"
check "s4: ...and keeps the original" grep -qa 'DLLone' "$wic.orig"
original two; echo broken > "$s4/d3d11.dll"
check "s4: repairs changed files" "$repo/s4-fixes.sh" ubi
check "s4: ...all of them" test "$before" = "$(state "$b")"
check "s4: ...and keeps the newer original" grep -qa 'DLLtwo' "$wic.orig"

# The HD patch, with a small stand-in that has the same code around the faulty place
hdp="$tmp/hd"; mkdir -p "$hdp/a/lib" "$hdp/p/HDPatch/shader"; touch "$hdp/a/lib/SharpDX.dll" "$hdp/p/HDPatch/shader/x.cso"
asi() { printf 'head\xff\x75\x10\xff\x75\x0c\xe8abcd'"$1"'tail' > "$2"; }
asi '\x83\xc4\x2c\x5d\xc2\x14\x00\xcc' "$hdp/p/S4HD-Patch.asi"; asi '\x83\xc4\x2c\x99\x5d\xc2\x14\x00' "$hdp/fixed"
(cd "$hdp/a" && zip -qr ../assets.zip .); (cd "$hdp/p" && zip -qr ../plugin.zip .)
S4HD_FILES="$hdp" check "hd: refuses files with a wrong checksum" says "missing or damaged" "$repo/s4-fixes.sh" ubi --s4-hd
refuse "hd: ...and is not registered" grep -q HDPatch "$b/reg"
# the same script with the checksums of the stand-in
alt="$tmp/alt"; mkdir "$alt"; cp -R "$repo/s4" "$repo"/*.sh "$repo"/su-start.exe "$repo"/shortcuts.vbs "$alt/"
sum() { shasum -a 256 "$1" | cut -d' ' -f1; }
perl -pi -e "s/hd_plugin_sum=\w+/hd_plugin_sum=$(sum "$hdp/plugin.zip")/; s/hd_assets_sum=\w+/hd_assets_sum=$(sum "$hdp/assets.zip")/" "$alt/s4-fixes.sh"
mkdir -p "$tmp/web/plugin/0.16.1" "$tmp/web/assets/0.10.0-Beta"; cp "$hdp/plugin.zip" "$tmp/web/plugin/0.16.1/"
S4HD_URL="file://$tmp/web" check "hd: says if the download fails" says "could not download" "$alt/setup.sh" --s4-hd ubi
cp "$hdp/assets.zip" "$tmp/web/assets/0.10.0-Beta/"
S4HD_URL="file://$tmp/web" check "hd: the next run downloads and installs it" "$alt/setup.sh" --s4-hd ubi
check "hd: units fix is in" cmp "$hdp/fixed" "$s4/Plugins/S4HD-Patch.asi"
check "hd: ...and the original kept" cmp "$hdp/p/S4HD-Patch.asi" "$s4/Plugins/S4HD-Patch.asi.orig"
check "hd: its libraries are beside the game" test -f "$s4/SharpDX.dll"
check "hd: SU knows about it" test "$(grep -c 'HDPatch.*Installed|0\.1' "$b/reg")" = 2
check "hd: the download is removed" test ! -e "$b/drive_c/s4hd-download"
before=$(state "$b")
S4HD_URL="file:///nowhere" check "hd: again, without downloading" "$alt/setup.sh" --s4-hd ubi
check "hd: ...changes nothing" test "$before" = "$(state "$b")"
cp "$hdp/p/S4HD-Patch.asi" "$s4/Plugins/"   # what SU does when the patch is switched off and on
check "hd: repairs it after SU put the original back" "$repo/setup.sh" ubi
check "hd: ...fully" test "$before" = "$(state "$b")"
echo unknown > "$s4/Plugins/S4HD-Patch.asi"
check "hd: refuses an unknown version" says "could not be fixed" "$repo/s4-fixes.sh" ubi
check "hd: ...and leaves it alone" grep -qx unknown "$s4/Plugins/S4HD-Patch.asi"

# CX_BOTTLE_PATH is CrossOver's own variable for another bottle folder.
std=$bottles; export bottles="$tmp/other disk"; mkdir "$bottles"
CX_BOTTLE_PATH="$bottles" check "setup: uses CX_BOTTLE_PATH" "$repo/setup.sh" "$gog" "$su" moved
check "setup: ...and isolates the bottle there" test "$(readlink "$bottles/moved/dosdevices/z:")" = "$CROSSOVER_APP"
check "setup: ...and leaves the normal folder alone" test ! -e "$std/moved"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failed"; exit 1; }
