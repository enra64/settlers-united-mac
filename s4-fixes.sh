#!/bin/bash
# Makes Settlers IV (Ubisoft) playable in a bottle that setup.sh has made. setup.sh calls this.
# Usage: ./s4-fixes.sh <bottle name> [--s4-hd]
#   --s4-hd   also download and install the HD patch (2.1 GB)
# Safe to run again: it only changes what is not in place yet. Close Settlers IV first.
# Run it again after switching the HD patch off and on in Settlers United.
set -euo pipefail

die() { echo "error: $*" >&2; exit 1; }
{ [ $# -eq 1 ] || { [ $# -eq 2 ] && [ "$2" = --s4-hd ]; }; } && [ -n "$1" ] || { sed -n '2,6s/^# //p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
bottle=$1 hd=${2:-}
app="${CROSSOVER_APP:-/Applications/CrossOver.app}"; cx="$app/Contents/SharedSupport/CrossOver/bin"
bottle_dir="${CX_BOTTLE_PATH:-$HOME/Library/Application Support/CrossOver/Bottles}/$bottle"
s4="$bottle_dir/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/games/thesettlers4"
game_key='HKCU\Software\Settlers United\S4\Game'
hd_plugin=0.16.1 hd_plugin_sum=df28dbe34ebe85c9919d7bca7fae44c37a1c70872b53dbdefbb373a89ef1dc42
hd_assets=0.10.0-Beta hd_assets_sum=a68ed90b2acddf67fbbf12f9b2ee7e1372ce6b020d30c4a894a357b384b2041a

[ -x "$cx/wine" ] || die "CrossOver not found (set CROSSOVER_APP if it is not in /Applications)"
[ -f "$s4/S4_Main.exe" ] || die "Settlers IV is not installed in the bottle '$bottle'; install it with Ubisoft Connect first"
# The Direct3D DLLs talk to a part of CrossOver that can change with every version.
version=$(defaults read "$app/Contents/Info.plist" CFBundleShortVersionString 2>/dev/null || true)
case "$version" in 26.3|26.3.*) ;; *) die "the Settlers IV fixes are made for CrossOver 26.3, yours is ${version:-unknown}; look for a newer version of this project";; esac

# In a file, because Wine's background processes would keep a pipe open.
log=$(mktemp); trap 'rm -f "$log"' EXIT
wine() { "$cx/wine" --bottle "$bottle" "$@" >"$log" 2>/dev/null </dev/null; }
changed=0
put() { # put <from> <to>: replaces by renaming, so that an interrupted copy leaves no broken file
  cmp -s "$1" "$2" && return
  cp "$1" "$2.new" && mv "$2.new" "$2" || die "could not write $2"
  echo "    placed ${2##*/}"; changed=1
}

wine tasklist || die "could not start the bottle '$bottle'"
if grep -qi '^S4_Main\.exe' "$log"; then die "Settlers IV is running; close it and run this again"; fi

if [ -n "$hd" ]; then
  installed=; if wine reg query "$game_key" /v HDPatchAssetsVersionInstalled; then
    installed=$(tr -d '\r' <"$log" | awk '/HDPatchAssetsVersionInstalled/{print $NF}'); fi
  if [ -n "$installed" ] && [ -f "$s4/Plugins/S4HD-Patch.asi" ]; then
    echo "    HD patch is installed (graphics $installed)"
  else
    echo "==> Installing the HD patch (2.1 GB)"
    # S4HD_FILES: a folder that already has plugin.zip and assets.zip
    files=${S4HD_FILES:-$bottle_dir/drive_c/s4hd-download}; mkdir -p "$files"
    base=${S4HD_URL:-https://assets.settlers4-hd.com}
    fetch() { # fetch <name> <address> <checksum>: continues an interrupted download
      [ "$(shasum -a 256 "$files/$1" 2>/dev/null | cut -d' ' -f1)" = "$3" ] && return
      [ -z "${S4HD_FILES:-}" ] || die "$1 in $files is missing or damaged"
      # curl reports success for some failures, so look for the file too.
      curl -fL --retry 5 -C - -o "$files/$1" "$2" && [ -f "$files/$1" ] \
        || die "could not download the HD patch; run this again to continue"
      [ "$(shasum -a 256 "$files/$1" | cut -d' ' -f1)" = "$3" ] || { rm "$files/$1"; die "the download $1 was damaged; run this again"; }
    }
    fetch plugin.zip "$base/plugin/$hd_plugin/plugin.zip" "$hd_plugin_sum"
    fetch assets.zip "$base/assets/$hd_assets/assets.zip" "$hd_assets_sum"
    mkdir -p "$s4/Plugins/HDPatch"
    unzip -qo "$files/assets.zip" -d "$s4/Plugins/HDPatch" && unzip -qo "$files/plugin.zip" -d "$s4/Plugins" \
      || die "could not unpack the HD patch; is the disk full?"
    # Settlers United's own installer stops early under Wine, so tell it that all is in place.
    # "Installed" comes last: without it, the next run starts over.
    for v in PluginVersionDownloaded:$hd_plugin AssetsVersionDownloaded:$hd_assets PluginVersionInstalled:$hd_plugin AssetsVersionInstalled:$hd_assets; do
      wine reg add "$game_key" /v "HDPatch${v%%:*}" /d "${v#*:}" /f || die "could not register the HD patch"
    done
    wine reg add "$game_key" /v HDPatch /t REG_DWORD /d 1 /f || die "could not switch on the HD patch"
    [ -n "${S4HD_FILES:-}" ] || rm -r "$files"
    changed=1
  fi
fi

echo "==> Settlers IV fixes"
for f in "$here"/s4/dlls/*.dll; do
  [ "${f##*/}" = windowscodecs.dll ] || put "$f" "$s4/${f##*/}"
done
for f in "$here"/s4/plugins/*.asi; do put "$f" "$s4/${f##*/}"; done

# This DLL is found by its registration, so it has to replace the one in the bottle.
# Keep the original, which carries Wine's mark. A CrossOver update may bring in a new one.
wic="$bottle_dir/drive_c/windows/syswow64/windowscodecs.dll"
if [ "$(dd if="$wic" bs=1 skip=64 count=16 2>/dev/null | tr -d '\0')" = "Wine builtin DLL" ]; then
  cp "$wic" "$wic.orig" || die "could not save $wic"
fi
put "$here/s4/dlls/windowscodecs.dll" "$wic"

overrides='HKCU\Software\Wine\AppDefaults\S4_Main.exe\DllOverrides'
for f in "$here"/s4/dlls/*.dll; do
  n=${f##*/}; wine reg add "$overrides" /v "${n%.dll}" /d native,builtin /f || die "could not set the DLL override for $n"
done
wine --dll windowscodecs=n 'C:\windows\syswow64\regsvr32.exe' /s 'C:\windows\syswow64\windowscodecs.dll' || true
wine reg query 'HKLM\Software\Classes\CLSID\{E6CD0116-EEBA-4161-AA85-27DD9FB3A895}' /reg:32 \
  || die "could not register windowscodecs.dll"

if [ -f "$s4/Plugins/S4HD-Patch.asi" ]; then
  for f in "$s4"/Plugins/HDPatch/lib/SharpDX*.dll; do [ ! -f "$f" ] || put "$f" "$s4/${f##*/}"; done
  result=$(perl "$here/s4/hd-patch-fix.pl" "$s4") || die "the HD patch could not be fixed; switch it off in Settlers United, or look for a newer version of this project"
  if [ "$result" = fixed ]; then echo "    fixed S4HD-Patch.asi"; changed=1; fi
fi
if [ "$changed" = 1 ]; then echo "    Settlers IV is ready"; else echo "    everything is in place already"; fi
