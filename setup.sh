#!/bin/bash
# Builds a CrossOver bottle with Settlers III (GOG) and Settlers United.
# Usage: ./setup.sh <GOG setup_*.exe> <Settlers-United.exe> [bottle name]
# Keep the GOG .bin file next to the GOG .exe.
# Set CX_BOTTLE_PATH to put the bottle in another folder, for example on an external disk.
set -euo pipefail

die() { echo "error: $*" >&2; exit 1; }
[ $# -ge 2 ] || { sed -n '2,5s/^# //p' "$0"; exit 2; }

here=$(cd "$(dirname "$0")" && pwd)
gog=$1 su=$2 bottle=${3:-SettlersUnited}
cx="${CROSSOVER_APP:-/Applications/CrossOver.app}/Contents/SharedSupport/CrossOver/bin"
bottle_dir="${CX_BOTTLE_PATH:-$HOME/Library/Application Support/CrossOver/Bottles}/$bottle"

[ -f "$gog" ] || die "GOG installer not found: $gog"
[ -f "$su" ] || die "Settlers United installer not found: $su"
case "${gog##*/}" in [Ss]ettlers-[Uu]nited*) die "the first file must be the GOG installer, not Settlers United";; *.exe) ;; *) die "the first file must be the GOG .exe: $gog";; esac
case "${su##*/}" in setup_*|*.bin) die "the second file must be Settlers-United.exe, not the GOG installer";; *.exe) ;; *) die "the second file must be Settlers-United.exe: $su";; esac
[ -f "${gog%.exe}-1.bin" ] \
  || die "the GOG installer is incomplete: $(basename "${gog%.exe}")-1.bin must be in the same folder"
for f in isolate.sh su-start.exe shortcuts.vbs; do
  [ -f "$here/$f" ] || die "$f is missing next to setup.sh"
done
[ -x "$cx/wine" ] || die "CrossOver not found (set CROSSOVER_APP if it is not in /Applications)"
[ ! -e "$bottle_dir" ] || die "bottle '$bottle' already exists; pass another name as third argument"

echo "==> Creating bottle $bottle"
"$cx/cxbottle" --bottle "$bottle" --create --template win10_64 \
  --description "Settlers III via Settlers United"

# CrossOver links the bottle to the real home folders. Cut that before anything runs in it.
bash "$here/isolate.sh" "$bottle"

# The installers run from inside the bottle: CrossOver did not accept a macOS path.
stage="$bottle_dir/drive_c/su-setup"
mkdir -p "$stage"
cp "$gog" "$stage/gog-setup.exe"
# Inno Setup looks for <installer name>-1.bin and so on, so rename the parts to match.
for part in "${gog%.exe}"-*.bin; do
  [ -f "$part" ] && cp "$part" "$stage/gog-setup-${part##*-}"
done
cp "$su" "$stage/Settlers-United.exe"

# Stop now rather than after the long installs if su-start.exe cannot work here.
cp "$here/su-start.exe" "$here/shortcuts.vbs" "$stage/"
"$cx/wine" --bottle "$bottle" 'C:\su-setup\su-start.exe' --check \
  || die "su-start.exe does not support this CrossOver version (tested: 26.3); delete the bottle '$bottle' in CrossOver"

echo "==> Installing Settlers III (GOG)"
"$cx/wine" --bottle "$bottle" 'C:\su-setup\gog-setup.exe' \
  /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-

# Settlers United finds the GOG version through this key.
"$cx/wine" --bottle "$bottle" reg query \
  'HKLM\Software\WOW6432Node\GOG.com\Games\1207659185' >/dev/null \
  || die "Settlers III is not registered in the bottle; the GOG install probably failed"

# The original game asks for 800x600 in 16-bit colour, which Mac displays do not offer.
# A Wine virtual desktop emulates that mode. This only affects S3.EXE.
"$cx/wine" --bottle "$bottle" reg add \
  'HKCU\Software\Wine\AppDefaults\S3.EXE\Explorer' /v Desktop /d S3 /f >/dev/null
"$cx/wine" --bottle "$bottle" reg add \
  'HKCU\Software\Wine\Explorer\Desktops' /v S3 /d 1024x768 /f >/dev/null

# The launcher draws its interface with WebView2. CrossOver starts that with
# --use-gl=swiftshader, which current versions reject, so the window stays grey.
# These flags select software rendering the current way. The launcher ignores the same
# setting under HKCU and in WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS.
"$cx/wine" --bottle "$bottle" reg add \
  'HKLM\Software\Policies\Microsoft\Edge\WebView2\AdditionalBrowserArguments' \
  /v 'Settlers United.exe' \
  /d '--disable-gpu --enable-unsafe-swiftshader --use-angle=swiftshader' /f >/dev/null

# The New Engine draws with Direct3D 11. D3DMetal stays black. DXMT works, but lacks
# IDXGISwapChain1::SetRotation, which the engine skips when s3u.exe sees Windows 7.
# WINEMSYNC (faster syncing between processes), a larger sound buffer and DirectSound
# cure choppy, warbling sound in the New Engine. CrossOver drops SDL_AUDIO_DRIVER from
# cxbottle.conf, so that one is set in the registry.
conf="$bottle_dir/cxbottle.conf"
perl -pi -e 's/^(\[EnvironmentVariables\])$/$1\n"CX_GRAPHICS_BACKEND" = "dxmt"\n"WINEMSYNC" = "1"\n"SDL_AUDIO_DEVICE_SAMPLE_FRAMES" = "2048"/' "$conf"
grep -q '^"CX_GRAPHICS_BACKEND" = "dxmt"$' "$conf" || die "could not select DXMT in cxbottle.conf"
# Programs with and without WINEMSYNC cannot share a session, so begin a new one.
WINEPREFIX="$bottle_dir" "$cx/wineserver" -k || true
WINEPREFIX="$bottle_dir" "$cx/wineserver" -w
"$cx/wine" --bottle "$bottle" reg add 'HKCU\Environment' \
  /v SDL_AUDIO_DRIVER /d directsound /f >/dev/null || die "could not select DirectSound"
"$cx/wine" --bottle "$bottle" reg add 'HKCU\Software\Wine\AppDefaults\s3u.exe' \
  /v Version /d win7 /f >/dev/null || die "could not set the Windows version for s3u.exe"

# Zooming freezes the map in the Legacy Engine, on Linux too. The cause is unknown, so switch
# it off, like the Zoom box in the launcher's settings does.
"$cx/wine" --bottle "$bottle" reg add 'HKCU\Software\Settlers United\S3\Game' \
  /v Zoom /t REG_DWORD /d 0 /f >/dev/null || die "could not switch off zooming for the Legacy Engine"

echo "==> Installing Settlers United (downloads Microsoft runtimes, takes a few minutes)"
"$cx/wine" --bottle "$bottle" 'C:\su-setup\Settlers-United.exe' --silent --install
[ -f "$bottle_dir/drive_c/Program Files/Settlers United/Settlers United.exe" ] \
  || die "Settlers United was not installed; see settlers-united-installer.log in the bottle's Temp folder"

# The launcher cannot start without WebView2, and its installer can fail on its own.
compgen -G "$bottle_dir/drive_c/Program Files (x86)/Microsoft/EdgeWebView/Application/*/msedgewebview2.exe" >/dev/null \
  || die "WebView2 is missing; delete the bottle in CrossOver and run this script again"

# CrossOver's own icon should start the launcher through su-start.exe (see su-start.c).
# It copies itself to C:\ and takes the launcher's icon, which CrossOver then shows.
"$cx/wine" --bottle "$bottle" 'C:\su-setup\su-start.exe' --install || die "could not install su-start.exe"
"$cx/wine" --bottle "$bottle" cscript 'C:\su-setup\shortcuts.vbs' >/dev/null \
  || die "could not point the Settlers United shortcuts at su-start.exe"

rm -r "$stage"

# Update CrossOver's menu. cxmenu reports an error even when all icons are there, so check
# for the icon itself.
"$cx/cxmenu" --bottle "$bottle" --sync >/dev/null 2>&1 || true
ls "$bottle_dir"/windata/cxmenu/icons/hicolor/256x256/apps/*"Settlers United"*.png >/dev/null 2>&1 \
  || echo "Note: CrossOver has no icon for Settlers United. It still starts." >&2

# Starting programs in the bottle may have brought links back.
bash "$here/isolate.sh" "$bottle"
echo "==> Done. Open Settlers United from the '$bottle' bottle in CrossOver and log in with Discord."
