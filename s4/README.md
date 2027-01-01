# Settlers IV fixes: files, origin, license

`../s4-fixes.sh` puts these files into a bottle. You do not need to copy anything by hand.

Everything in this folder is **not** under the MIT License of the rest of the repository. See [License](#license).

## What each file cures

Seen with Settlers IV 2.50.1516 (Ubisoft), HD patch 0.16.1, SU 0.9.273 and CrossOver 26.3 on an M2 Pro.

| File | Without it | Where the fix comes from |
|---|---|---|
| `dlls/d3d11.dll`, `d3d10core.dll`, `dxgi.dll` | HD patch: black window; menu and map covered by black; black window after leaving a map | DXMT v0.72 with five patches, see [below](#what-newer-versions-should-make-unnecessary) |
| `dlls/wined3d.dll` | broken terrain when scrolling without the HD patch; black window after leaving a map | Linux project (scrolling), this project (black window) |
| `dlls/d2d1.dll` | HD patch: the game quits when it makes the minimap; no highlights or team icons | Direct2D of Wine 11.2, patched by the Linux project |
| `dlls/dwrite.dll` | HD patch: crashes at the start and at the statistics button; labels too high | DirectWrite of Wine 11.2, patched by the Linux project, adapted here to work from the game folder |
| `dlls/windowscodecs.dll` | HD patch: the game hangs when you choose a map | Linux project |
| `plugins/S4KeepNX.asi` | everything reacts seconds late | this project, see [below](#why-settlers-iv-was-so-slow) |
| `plugins/S4MusicFix.asi` | two music tracks at once | Linux project |
| `plugins/S4TerrainRefresh.asi` | HD patch: black ground for some seconds in the first map | Linux project |
| `hd-patch-fix.pl` | HD patch: units and buildings are invisible | Linux project, rewritten in Perl |

"Linux project" is [settlers-united-linux](https://github.com/Yakubbu/settlers-united-linux) by Yakubbu. Its faults were observed on Linux. On the Mac, we applied all of its fixes at once and did not check each one alone. The faults this project found itself were reproduced here, and `tests/s4.sh` checks them.

`s4-fixes.sh` also copies the HD patch's `SharpDX*.dll` from `Plugins/HDPatch/lib` to the game folder, or the game ends right after the start. Nothing from Ubisoft, SU or the HD patch is in this repository.

## What newer versions should make unnecessary

CrossOver 26.3 contains an older version of [DXMT](https://github.com/3Shain/dxmt), which translates Direct3D 11 to Metal: its DLLs say `v0.72-25-gf35d839`. DXMT itself has fixed most of our problems since. We expect these fixes in CrossOver once it takes over a newer DXMT. When that happens is not known.

| Patch in `patches/dxmt` | Problem | Fixed in DXMT |
|---|---|---|
| 0001 | no `IDXGISurface`, so Direct2D cannot draw on Direct3D textures; the HD patch needs that | **v0.81** (`a148782`, October 2026) |
| 0002 | `SwapDeviceContextState` is missing; Direct2D calls it for every frame | **v0.81** (`e186434`, October 2026) |
| 0004, first half | new render targets start opaque black instead of transparent. The HD patch lays one over the picture that it never clears | **v0.73** (`34616ae`, January 2026) |
| 0004, second half | a blend state reports two swapped values | **v0.81** (`05e4a9f`, April 2026) |
| 0003 and 0005 | the Metal picture stays above the window after the map is closed | **not fixed** there, as of 14 December 2026 |
| (in `setup.sh`, for Settlers III) | `SetRotation` ends the New Engine | **v0.80** (`719d247`, April 2026) returns an error instead of ending the program. Whether the engine accepts that is not tested |

These need a fix elsewhere, and we know of none so far:

- **Black window after leaving a map:** Wine for macOS shows the drawing surface that was *created* last for a window. Settlers IV draws its menu with DirectDraw and the map with Direct3D 11, in one window. After the map, the menu keeps drawing on its older surface, which stays hidden. Our DXMT leaves a note on the window when it removes its picture, and our `wined3d.dll` then gets itself a new surface. The proper place would be Wine's `winemac.drv`.
- **Slow reactions:** Wine or Rosetta, see below.
- **`CreateWellKnownSid` with the value 65**, for which `su-start.exe` exists: Wine's `kernelbase.dll`, or SU.
- The Linux project's patches to Direct2D, DirectWrite and the imaging DLL: Wine. We have not checked which of them newer versions of Wine have.

**To find out what a new CrossOver has fixed,** run `tests/s4.sh`. At the end it repeats its checks without our DLLs and reports which ones CrossOver passes alone. `s4-fixes.sh` refuses versions other than 26.3, because the Direct3D DLLs depend on a part of CrossOver (`winemetal`) that may change. For a new version, adapt the patches, run `build.sh` and the tests, and only then change the version in `s4-fixes.sh`.

## Why Settlers IV was so slow

`S4_Main.exe` is marked as "NX compatible": its data is never executable. Windows keeps to that. Wine gives it up for the whole program as soon as one DLL without the mark is loaded, and Settlers IV loads three (`mss32.dll`, `Mp3dec.asi`, `binkw32hooked.dll`).

On Apple Silicon, Rosetta must then treat every write to data as a possible change of program code. We measured about 1.2 seconds for the first write to a page that is shared with the graphics chip. Each frame needs such pages, so a button lit up five seconds after the mouse was there.

`S4KeepNX.asi` tells Wine at the start to keep the protection for good. A full frame to the graphics chip and back then takes about 5 ms.

## Build it yourself

```bash
brew install mingw-w64 bison meson ninja
s4/build.sh /tmp/s4-build
```

This downloads 150 MB and takes a few minutes. The ready-made files were made with exactly this script and GCC 13.2. With the same compiler, two builds of the four Wine DLLs differed only in the time stamp.

DXMT's Metal shaders need Apple's Metal compiler, which comes with the full Xcode. The script avoids that by taking the compiled shaders out of the `d3d11.dll` in your CrossOver.

## License

This folder is under the **GNU Lesser General Public License 2.1 or later** ([LICENSE](LICENSE)), with these exceptions:

- `plugins/S4KeepNX.c` and the program built from it: MIT, like the rest of the repository.
- DXMT up to v0.72: MIT, Copyright (c) 2023 Feifan He ([LICENSE.DXMT](LICENSE.DXMT)). Patches 0001 and 0002 come from a later version, which is under the LGPL. So the finished `d3d11.dll`, `d3d10core.dll` and `dxgi.dll` are under the LGPL.
- Libraries inside the Wine DLLs: see [NOTICE](NOTICE).

Sources of the DLLs:

- Wine as in CrossOver 26.3: [crossover-sources-26.3.0.tar.gz](https://media.codeweavers.com/pub/crossover/source/crossover-sources-26.3.0.tar.gz), changed by `patches/crossover-26.3.patch`. Copyright (c) the Wine project authors and CodeWeavers. The patch contains the Direct2D and DirectWrite of Wine 11.2 and patches by Yakubbu, changed on 1 January 2027.
- DXMT: [v0.72](https://github.com/3Shain/dxmt/tree/v0.72), changed by `patches/dxmt`.

You may replace any of these DLLs in your bottle with your own build: copy it over the one in the game folder. `s4-fixes.sh` puts ours back when you run it again.
