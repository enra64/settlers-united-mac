#!/bin/bash
# Builds a CrossOver bottle with Settlers United and your Settlers games, or completes one.
# Usage: ./setup.sh [--s4-hd] <installers...> [bottle name]
# Installers, in any order:
#   Settlers-United.exe          needed for a new bottle
#   setup_the_settlers_3*.exe    Settlers III from GOG; keep its .bin file next to it
#   UbisoftConnectInstaller.exe  for Settlers III or IV from Ubisoft
# Run it again at any time: it does what is missing and leaves the rest alone. So run it again
# after installing Settlers IV in Ubisoft Connect; that puts the Settlers IV fixes in place.
#   --s4-hd  also installs the HD patch for Settlers IV (2.1 GB)
# Set CX_BOTTLE_PATH to put the bottle in another folder, for example on an external disk.
set -euo pipefail

die() { echo "error: $*" >&2; exit 1; }
[ $# -ge 1 ] || { sed -n '2,11s/^# //p' "$0"; exit 2; }

here=$(cd "$(dirname "$0")" && pwd)
gog='' su='' ubi='' bottle='' hd=''
for arg in "$@"; do
  case "${arg##*/}" in
    --s4-hd) hd=--s4-hd;;
    -*) die "unknown option: $arg";;
    [Ss]ettlers-[Uu]nited*.exe) [ -f "$arg" ] || die "Settlers United installer not found: $arg"; su=$arg;;
    [Uu]bisoft[Cc]onnect[Ii]nstaller*.exe) [ -f "$arg" ] || die "Ubisoft Connect installer not found: $arg"; ubi=$arg;;
    patch_*.exe) die "the GOG patch is not needed; use the file that starts with setup_: $arg";;
    *.bin) die "use the .exe with the same name instead of the .bin: $arg";;
    *.exe)
      [ -f "$arg" ] || die "GOG installer not found: $arg"
      [ -f "${arg%.exe}-1.bin" ] \
        || die "the GOG installer is incomplete: $(basename "${arg%.exe}")-1.bin must be in the same folder"
      gog=$arg;;
    *)
      case "$arg" in ''|*/*|.|..) die "not an installer or a bottle name: '$arg'";; esac
      [ -z "$bottle" ] || die "only one bottle name is possible, but there are two: '$bottle' and '$arg'"
      bottle=$arg;;
  esac
done
bottle=${bottle:-SettlersUnited}
cx="${CROSSOVER_APP:-/Applications/CrossOver.app}/Contents/SharedSupport/CrossOver/bin"
bottle_dir="${CX_BOTTLE_PATH:-$HOME/Library/Application Support/CrossOver/Bottles}/$bottle"
c="$bottle_dir/drive_c"
mark="$bottle_dir/made-by-settlers-united-mac"
launcher="$c/Program Files/Settlers United/Settlers United.exe"
s4="$c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/games/thesettlers4/S4_Main.exe"

for f in isolate.sh su-start.exe shortcuts.vbs s4-fixes.sh; do
  [ -f "$here/$f" ] || die "$f is missing next to setup.sh"
done
[ -x "$cx/wine" ] || die "CrossOver not found (set CROSSOVER_APP if it is not in /Applications)"
[ -n "$su" ] || [ -f "$launcher" ] || die "Settlers-United.exe is needed to set up the bottle '$bottle'"

wine() { "$cx/wine" --bottle "$bottle" "$@"; }
# Programs started before a change of cxbottle.conf keep the old settings, and programs with and
# without WINEMSYNC cannot share a session.
end_session() {
  WINEPREFIX="$bottle_dir" "$cx/wineserver" -k || true
  WINEPREFIX="$bottle_dir" "$cx/wineserver" -w
}

if [ ! -e "$bottle_dir" ]; then
  [ -n "$gog$ubi" ] || die "a new bottle needs a game: add the GOG installer or UbisoftConnectInstaller.exe"
  echo "==> Creating bottle $bottle"
  "$cx/cxbottle" --bottle "$bottle" --create --template win10_64 \
    --description "Settlers via Settlers United"
  touch "$mark"
else
  # Bottles from older versions of this script have su-start.exe, but no mark.
  [ -f "$mark" ] || [ -f "$c/su-start.exe" ] \
    || die "the bottle '$bottle' already exists and was not made by this script; choose another name"
  echo "==> Completing bottle $bottle"
  # In a file, because Wine's background processes would keep a pipe open.
  tasks=$(mktemp); wine tasklist >"$tasks" 2>/dev/null </dev/null || { rm "$tasks"; die "could not start the bottle '$bottle'"; }
  open=$(grep -i -o -E '^(Settlers United|S4_Main|s3u|s3_united|S3|upc|UbisoftConnect)\.exe' "$tasks" | sort -u | tr '\n' ' ' || true); rm "$tasks"
  [ -z "$open" ] || die "these programs are still open in the bottle: ${open% }. Save your game, quit them and run this again (Ubisoft Connect: menu, then Exit)"
  end_session
  touch "$mark"
fi

# CrossOver links the bottle to the real home folders. Cut that before anything runs in it.
bash "$here/isolate.sh" "$bottle"

# The installers run from inside the bottle: CrossOver did not accept a macOS path.
stage="$c/su-setup"
rm -rf "$stage"; mkdir -p "$stage"

# Stop now rather than after the long installs if su-start.exe cannot work here.
cp "$here/su-start.exe" "$here/shortcuts.vbs" "$stage/"
wine 'C:\su-setup\su-start.exe' --check \
  || die "su-start.exe does not support this CrossOver version (tested: 26.3); use that version, or look for a newer version of this project"

# Settlers United finds the GOG version through this key.
gog_key='HKLM\Software\WOW6432Node\GOG.com\Games\1207659185'
if [ -n "$gog" ] && ! wine reg query "$gog_key" >/dev/null 2>&1; then
  echo "==> Installing Settlers III (GOG)"
  cp "$gog" "$stage/gog-setup.exe"
  # Inno Setup looks for <installer name>-1.bin and so on, so rename the parts to match.
  for part in "${gog%.exe}"-*.bin; do
    cp "$part" "$stage/gog-setup-${part##*-}"
  done
  wine 'C:\su-setup\gog-setup.exe' /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-
  wine reg query "$gog_key" >/dev/null \
    || die "Settlers III is not registered in the bottle; the GOG install probably failed"
fi

upc="$c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/upc.exe"
if [ -n "$ubi" ] && [ ! -f "$upc" ]; then
  echo "==> Installing Ubisoft Connect"
  cp "$ubi" "$stage/UbisoftConnectInstaller.exe"
  wine 'C:\su-setup\UbisoftConnectInstaller.exe' /S
  [ -f "$upc" ] || die "Ubisoft Connect was not installed; check your internet connection and run this again"
fi

# The original game asks for 800x600 in 16-bit colour, which Mac displays do not offer.
# A Wine virtual desktop emulates that mode. This only affects S3.EXE.
wine reg add \
  'HKCU\Software\Wine\AppDefaults\S3.EXE\Explorer' /v Desktop /d S3 /f >/dev/null
wine reg add \
  'HKCU\Software\Wine\Explorer\Desktops' /v S3 /d 1024x768 /f >/dev/null

# The launcher draws its interface with WebView2. CrossOver starts that with
# --use-gl=swiftshader, which current versions reject, so the window stays grey.
# These flags select software rendering the current way. The launcher ignores the same
# setting under HKCU and in WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS.
wine reg add \
  'HKLM\Software\Policies\Microsoft\Edge\WebView2\AdditionalBrowserArguments' \
  /v 'Settlers United.exe' \
  /d '--disable-gpu --enable-unsafe-swiftshader --use-angle=swiftshader' /f >/dev/null

# The New Engine draws with Direct3D 11. D3DMetal stays black. DXMT works, but lacks
# IDXGISwapChain1::SetRotation, which the engine skips when s3u.exe sees Windows 7.
# WINEMSYNC (faster syncing between processes), a larger sound buffer and DirectSound
# cure choppy, warbling sound in the New Engine. CrossOver drops SDL_AUDIO_DRIVER from
# cxbottle.conf, so that one is set in the registry.
conf="$bottle_dir/cxbottle.conf"
set_env() { # set_env <name> <value>: in cxbottle.conf, replacing an older value
  N=$1 V=$2 perl -ni -e 'next if /^"\Q$ENV{N}\E"\s*=/; print; print qq("$ENV{N}" = "$ENV{V}"\n) if /^\[EnvironmentVariables\]\s*$/' "$conf"
  grep -qxF "\"$1\" = \"$2\"" "$conf" || die "could not set $1 in cxbottle.conf"
}
set_env SDL_AUDIO_DEVICE_SAMPLE_FRAMES 2048
set_env WINEMSYNC 1
set_env CX_GRAPHICS_BACKEND dxmt
end_session
wine reg add 'HKCU\Environment' \
  /v SDL_AUDIO_DRIVER /d directsound /f >/dev/null || die "could not select DirectSound"
wine reg add 'HKCU\Software\Wine\AppDefaults\s3u.exe' \
  /v Version /d win7 /f >/dev/null || die "could not set the Windows version for s3u.exe"

# Zooming freezes the map in the Legacy Engine, on Linux too. The cause is unknown, so switch
# it off, like the Zoom box in the launcher's settings does.
wine reg add 'HKCU\Software\Settlers United\S3\Game' \
  /v Zoom /t REG_DWORD /d 0 /f >/dev/null || die "could not switch off zooming for the Legacy Engine"

# The launcher cannot start without WebView2, and its installer can fail on its own.
has_webview() { compgen -G "$c/Program Files (x86)/Microsoft/EdgeWebView/Application/*/msedgewebview2.exe" >/dev/null; }
if [ ! -f "$launcher" ] || ! has_webview; then
  [ -n "$su" ] || die "WebView2 is missing; run this again with Settlers-United.exe"
  echo "==> Installing Settlers United (downloads Microsoft runtimes, takes a few minutes)"
  cp "$su" "$stage/Settlers-United.exe"
  wine 'C:\su-setup\Settlers-United.exe' --silent --install
  [ -f "$launcher" ] \
    || die "Settlers United was not installed; see settlers-united-installer.log in the bottle's Temp folder"
  has_webview || die "WebView2 is missing; run this script again"
fi

# CrossOver's own icon should start the launcher through su-start.exe (see su-start.c).
# It copies itself to C:\ and takes the launcher's icon, which CrossOver then shows.
wine 'C:\su-setup\su-start.exe' --install || die "could not install su-start.exe"
wine cscript 'C:\su-setup\shortcuts.vbs' >/dev/null \
  || die "could not point the Settlers United shortcuts at su-start.exe"

rm -r "$stage"

# The shortcuts Ubisoft Connect makes for its games name no icon, so CrossOver shows none. Add
# the one Ubisoft Connect registered. Without -w, because winemenubuilder then never ends.
while IFS= read -r -d '' link; do
  id=$(sed -n 's|^URL=uplay://launch/\([0-9]*\)/.*|\1|p' "$link")
  [ -n "$id" ] && ! grep -q '^IconFile=.' "$link" || continue
  icon=$(wine reg query "HKLM\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Uplay Install $id" \
    /v DisplayIcon 2>/dev/null </dev/null | tr -d '\r' | sed -n 's/.*REG_SZ *[Cc]:[\\/]//p' | tr '\\' /) || true
  [ -n "$icon" ] && [ -f "$c/$icon" ] || { echo "Note: no icon found for $(basename "$link" .url). It still starts." >&2; continue; }
  printf 'IconFile=C:\\%s\r\nIconIndex=0\r\n' "${icon//\//\\}" >> "$link"
  win="C:${link#"$c"}"
  wine winemenubuilder.exe -u "${win//\//\\}" >/dev/null 2>&1 </dev/null \
    || echo "Note: CrossOver did not take the icon for $(basename "$link" .url). It still starts." >&2
done < <(find "$c/users/crossover/Desktop" "$c/users/crossover/AppData/Roaming/Microsoft/Windows/Start Menu" -type f -name '*.url' -print0 2>/dev/null)

# Update CrossOver's menu. cxmenu reports an error even when all icons are there, so check
# for the icon itself.
"$cx/cxmenu" --bottle "$bottle" --sync >/dev/null 2>&1 || true
ls "$bottle_dir"/windata/cxmenu/icons/hicolor/256x256/apps/*"Settlers United"*.png >/dev/null 2>&1 \
  || echo "Note: CrossOver has no icon for Settlers United. It still starts." >&2

s4_failed=
if [ -f "$s4" ]; then
  bash "$here/s4-fixes.sh" "$bottle" $hd || s4_failed=1
fi

# Starting programs in the bottle may have brought links back.
bash "$here/isolate.sh" "$bottle"
[ -z "$s4_failed" ] || die "the Settlers IV fixes are not complete, see above; everything else is done"

if [ -f "$upc" ] && [ ! -f "$s4" ]; then
  cat <<X
Settlers from Ubisoft: open Ubisoft Connect from the '$bottle' bottle, log in, install your games
one after the other, and start each one once. Then quit Ubisoft Connect.
Settlers IV also needs its fixes then: run  ./setup.sh ${hd:+$hd }$bottle  again.
X
elif [ -n "$hd" ] && [ ! -f "$s4" ]; then
  echo "Note: the HD patch needs Settlers IV, which is not installed yet." >&2
fi
echo "==> Done. Open Settlers United from the '$bottle' bottle in CrossOver and log in with Discord."
