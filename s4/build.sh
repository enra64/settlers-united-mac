#!/bin/bash
# Builds every DLL and plugin in this folder from source, on a Mac.
# Usage: s4/build.sh <new work folder>     (no spaces in its path, about 2 GB)
#
# Needs CrossOver 26.3 and: brew install mingw-w64 bison meson ninja
#   1. CrossOver's own Wine source plus patches/crossover-26.3.patch
#        -> wined3d, d2d1, dwrite, windowscodecs
#   2. DXMT v0.72, the version CrossOver 26.3 is based on, plus patches/dxmt
#        -> d3d11, d3d10core, dxgi
#   3. the plugins
# The result is in <work folder>/out. Nothing is installed.
set -euo pipefail
die() { echo "error: $*" >&2; exit 1; }
[ $# -eq 1 ] || { sed -n '2,3s/^# //p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
case "$1" in *[[:space:]]*) die "the work folder must not have spaces in its path";; esac
mkdir -p "$1"; work=$(cd "$1" && pwd)
[ -z "$(ls -A "$work")" ] || die "$work is not empty"
export PATH="/opt/homebrew/opt/bison/bin:$PATH"
for p in curl git python3 flex bison meson ninja i686-w64-mingw32-gcc x86_64-w64-mingw32-gcc; do
  command -v "$p" >/dev/null || die "missing program: $p"
done
cx_dxmt="${CROSSOVER_APP:-/Applications/CrossOver.app}/Contents/SharedSupport/CrossOver/lib/dxmt/i386-windows/d3d11.dll"
[ -f "$cx_dxmt" ] || die "CrossOver not found"
jobs=${JOBS:-6}
strip() { i686-w64-mingw32-strip -o "$2" "$1"; }

echo "==> Sources"
cd "$work"
url=https://media.codeweavers.com/pub/crossover/source/crossover-sources-26.3.0.tar.gz
# For a second build, set CROSSOVER_SOURCES to a copy of that file.
if [ -n "${CROSSOVER_SOURCES:-}" ]; then cp "$CROSSOVER_SOURCES" cx.tar.gz; else curl -fL -o cx.tar.gz "$url"; fi
echo "ac99c8ca4b3848f3e81784135f023df266b61c2345726ea55a50b3e030dd6872  cx.tar.gz" | shasum -a 256 -c - || die "wrong checksum: $url"
tar -xzf cx.tar.gz sources/wine; mv sources/wine wine
patch -d wine -p1 -s --no-backup-if-mismatch < "$here/patches/crossover-26.3.patch"
git -c advice.detachedHead=false clone -q --recurse-submodules --depth 1 -b v0.72 https://github.com/3Shain/dxmt.git dxmt
cat "$here"/patches/dxmt/*.patch | git -C dxmt -c user.name=build -c user.email=build@localhost am -q

echo "==> Wine DLLs (log: $work/wine.log)"
mkdir build; cd build
# Keep folder names of this Mac out of the files.
export SOURCE_DATE_EPOCH=0 CROSSCFLAGS="-g -O2 -ffile-prefix-map=$work/=./"
../wine/configure --enable-archs=i386,x86_64 --without-x --without-wayland --without-freetype \
  --without-gstreamer --without-cups --without-sane --without-gphoto --without-krb5 --without-netapi \
  --without-pcap --without-v4l2 --without-pulse --without-alsa --without-oss --without-usb --without-sdl \
  --without-capi --without-dbus --without-gnutls --without-opencl --without-udev --without-unwind \
  --without-ffmpeg --without-vulkan --without-opengl >../wine.log 2>&1 || die "configure failed"
dlls="wined3d d2d1 dwrite windowscodecs"
make -j"$jobs" $(for d in $dlls; do echo "dlls/$d/i386-windows/$d.dll"; done) >>../wine.log 2>&1 || die "make failed"
cd ..; mkdir -p out/dlls out/plugins
for d in $dlls; do
  strip "build/dlls/$d/i386-windows/$d.dll" "out/dlls/$d.dll"
  # Wine ignores its own DLLs in a game folder. It knows them by this mark, so clear it.
  [ "$(dd if="out/dlls/$d.dll" bs=1 skip=64 count=16 2>/dev/null)" = "Wine builtin DLL" ] || die "$d.dll: mark not found"
  dd if=/dev/zero of="out/dlls/$d.dll" bs=1 seek=64 count=16 conv=notrunc 2>/dev/null
done

echo "==> DXMT (log: $work/dxmt.log)"
# DXMT's Metal shaders need Apple's Metal compiler, which is part of the full Xcode only.
# CrossOver's d3d11.dll contains the same shaders compiled, so take them from there.
python3 -I - "$cx_dxmt" shaders.metallib <<'P'
import re, struct, sys
d = open(sys.argv[1], "rb").read()
libs = [d[m.start():m.start() + n] for m in re.finditer(b"MTLB", d)
        for n in [struct.unpack_from("<Q", d, m.start() + 16)[0]] if 1000 < n < 5000000]
if len(libs) != 1: sys.exit("expected one shader library in CrossOver's d3d11.dll, found %d" % len(libs))
open(sys.argv[2], "wb").write(libs[0])
P
cat > xcrun <<X
#!/bin/bash
while [ \$# -gt 0 ]; do case "\$1" in metallib) lib=1;; -o) o="\$2"; shift;; esac; shift; done
if [ -n "\${lib:-}" ]; then cp "$work/shaders.metallib" "\$o"; else : >"\$o"; fi
X
chmod +x xcrun
printf "[binaries]\nxcrun = '%s/xcrun'\nwindres = 'i686-w64-mingw32-windres'\n" "$work" > native.ini
cat > cross.ini <<X
[binaries]
xcrun = '$work/xcrun'
c = 'i686-w64-mingw32-gcc'
cpp = 'i686-w64-mingw32-g++'
ar = 'i686-w64-mingw32-ar'
strip = 'i686-w64-mingw32-strip'
windres = 'i686-w64-mingw32-windres'
[properties]
needs_exe_wrapper = true
[host_machine]
system = 'windows'
cpu_family = 'x86'
cpu = 'x86'
endian = 'little'
X
meson setup --cross-file cross.ini --native-file native.ini -Dwine_build_path="$work/build" \
  --buildtype release dxmt32 dxmt >dxmt.log 2>&1 || die "meson failed"
ninja -C dxmt32 -j"$jobs" >>dxmt.log 2>&1 || die "ninja failed"
for f in d3d11/d3d11 d3d10/d3d10core dxgi/dxgi; do strip "dxmt32/src/$f.dll" "out/dlls/${f##*/}.dll"; done

echo "==> Plugins"
cd out/plugins
for p in "$here"/plugins/*.c; do n=$(basename "$p" .c); i686-w64-mingw32-gcc -O2 -shared -s -static-libgcc -o "$n.asi" "$p"; done
cd "$work/out"
if grep -rlaF -e "$work" -e "$HOME" .; then die "the files above contain a path of this Mac"; fi

echo "==> Compare with the ready-made files"
for f in dlls/*.dll plugins/*.asi; do
  # The linker puts in the time and a checksum: a few bytes at the start.
  if [ "$(stat -f %z "$f")" = "$(stat -f %z "$here/$f")" ] && [ "$(cmp -l "$f" "$here/$f" | wc -l)" -le 24 ]; then
    echo "same, apart from the time stamp   $f"
  else echo "different   $f"; fi
done
echo "Built with $(i686-w64-mingw32-gcc --version | head -1). Differences are normal with another version of the compiler."
echo "==> Done: $work/out"
