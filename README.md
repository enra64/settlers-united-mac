# Settlers United on macOS (Settlers III and IV)

Play Settlers III and IV through [Settlers United](https://settlers-united.com) (SU) on an Apple Silicon Mac, without a Windows VM.
One script builds a [CrossOver](https://www.codeweavers.com/crossover) bottle from your own game and SU installers, and completes it when you run it again.

**On Linux?** Use [settlers-united-linux](https://github.com/Yakubbu/settlers-united-linux) by Yakubbu. Most of the Settlers IV fixes here come from that project.

**Unofficial.** This project is not affiliated with or endorsed by Settlers United, Ubisoft, GOG or CodeWeavers. Please do not report problems with this setup to the SU team as SU bugs.

**New to this?** Follow the [step-by-step installation for beginners](INSTALL.md). You do not need to know anything about scripts.

## Read this first

To get the game to start, `su-start.exe` changes 16 bytes in the memory of the running SU launcher. It adds a value that CrossOver's Windows emulation lacks, and changes no SU, game or CrossOver file ([details](#why-su-startexe-exists)).
**The SU team has not approved this, and it could be mistaken for tampering.** Ask them before you use it for ranked or other online games. You use it at your own risk.

## What works

Tested on an M2 Pro with macOS 27.3, CrossOver 26.3 and SU 0.9.273.

| | State |
|---|---|
| SU launcher, lobby, Discord login | Works |
| Single player, New Engine (511) | Works, picture and sound are good |
| Single player, Legacy Engine (454) | Works, with the display limits below |
| Settlers III from Ubisoft, single player | Works with the New Engine (514), picture and sound are good. The Legacy Engine (454) starts and reaches the map. Both with SU 0.9.276 |
| Multiplayer lobby, Legacy Engine, against the computer | Starts; longest game so far under 3 minutes |
| Multiplayer lobby, New Engine, alone | Starts (512); closed again after a few seconds |
| Multiplayer with other people | **Not tested** |
| SU's old network mode (VPN) | Does not work: the launcher says its VPN is not supported under Wine |
| Settlers IV from Ubisoft, single player, with the HD patch | Works: menu, map, and back to the menu. 55 to 75 frames per second at 3440x1440, while a backup was running. The intro video stuttered (not looked at again since the last fixes). No long game yet |
| Settlers IV without the HD patch | Started and menu seen with an earlier state of the fixes, **not tested** since |
| Settlers IV, multiplayer | **Not tested** |
| Settlers III from Ubisoft | Original game starts to the menu; the intro video has sound but no picture. Through SU **not tested** |

## Setup

You need:

- CrossOver 26.3 (paid, has a trial)
- `Settlers-United.exe` from <https://settlers-united.com>
- a Discord account for the SU login
- at least one game:
  - **Settlers III from GOG:** the offline installer (Windows) for [The Settlers 3: Ultimate Collection](https://www.gog.com/game/the_settlers_3_ultimate_collection), an `.exe` and a large `-1.bin`, kept in the same folder. The `patch_*.exe` is not needed.
  - **Settlers III or IV from Ubisoft** (History Edition): [UbisoftConnectInstaller.exe](https://static3.cdn.ubi.com/orbit/launcher_installer/UbisoftConnectInstaller.exe) and your Ubisoft account
- disk space: about 5 GB for Settlers III from GOG with both engines, about 15 GB with both Ubisoft games and the HD patch as well

Give `setup.sh` the installers you have, in any order:

```bash
./setup.sh ~/Downloads/setup_the_settlers_3_*.exe ~/Downloads/Settlers-United.exe
```

This takes about 4 minutes, plus downloads. Leave the bottle alone until the script has finished.
The bottle is called `SettlersUnited`; add another name at the end if you like. GOG and Ubisoft games can share a bottle.

### Run it again at any time

`setup.sh` does what is missing and leaves the rest alone. Close all programs of the bottle first; it stops if one is open. Use this

- to continue after an error or an interruption: the same command again
- to add a game later: `./setup.sh ~/Downloads/UbisoftConnectInstaller.exe`
- to repair the settings, for example after a CrossOver or SU update: `./setup.sh`
- to get the fixes of a newer version of this project: `./setup.sh`

If your bottle has another name, add it at the end. The script only touches bottles that it has made.

### Games from Ubisoft

1. Include `UbisoftConnectInstaller.exe`:

   ```bash
   ./setup.sh ~/Downloads/UbisoftConnectInstaller.exe ~/Downloads/Settlers-United.exe
   ```

2. Open **Ubisoft Connect** from the bottle in CrossOver and log in. It is slow, and pasting did not work: type your password.
3. Install your games, **one after the other**. Clicking a second download while the first was running blocked both.
4. Start each game once from Ubisoft Connect, then quit Ubisoft Connect completely (menu, **Exit**).
5. For Settlers IV, run `setup.sh` again. It puts the fixes in place, and with `--s4-hd` also the HD patch (a download of 2.1 GB):

   ```bash
   ./setup.sh --s4-hd
   ```

6. Start the games through Settlers United. With both editions of Settlers III in the bottle, choose the one you want under **Settings > Game > Directory**.

**After switching the HD patch off and on in SU,** close the game and run `./setup.sh` again: SU then puts its original file back, and units become invisible.

### On another disk

To put the bottle on another disk, set CrossOver's own variable and then link the bottle, so that CrossOver lists it:

```bash
export CX_BOTTLE_PATH="/Volumes/My Disk/Bottles"
./setup.sh ~/Downloads/setup_the_settlers_3_*.exe ~/Downloads/Settlers-United.exe
ln -s "$CX_BOTTLE_PATH/SettlersUnited" "$HOME/Library/Application Support/CrossOver/Bottles/"
```

Then open **Settlers United** in CrossOver, log in with Discord and start Settlers III. The launcher downloads the game engine on first use.

Always start it with that icon, which runs `su-start.exe`. When SU updates itself, `su-start.exe` closes the launcher that the update starts and opens it again properly, so its window appears twice.

## Known problems

- **"This CrossOver version is not supported"** or another error from "Settlers United on macOS": CrossOver does not look the way `su-start.exe` expects, usually after an update. It then starts nothing, because Settlers III could not run. Use CrossOver 26.3, or look for a newer version of this project.
- **The launcher window has a fixed size** (1920x1080, or smaller to fit your screen). Resizing it crashes WebView2 because of a [CrossOver Wine bug](https://github.com/frankea/winecx-gptk/pull/8). To change the size, edit `WIDTH` and `HEIGHT` in `su-start.c` and rebuild.
- **Legacy Engine, picture cut off:** the engine keeps its "In-Game Resolution" even if your screen is smaller. Set it to at most your screen's size, and change it when you switch screens. On a MacBook's own display that is the size CrossOver works with, for example 1512x982, not the full 3024x1964. If the picture is too tall, its bottom edge is off the screen.
- **The map does not scroll at the bottom edge:** use the Down arrow key. The [Linux project](https://github.com/Yakubbu/settlers-united-linux) sees this too.
- **Legacy Engine, zoom breaks the picture:** after zooming, the map is no longer redrawn and selection boxes leave white rectangles. `setup.sh` therefore turns zooming off. In a bottle from an older version, turn off **Zoom** under "Interface" in the launcher's settings. If the map is frozen already, zoom out completely (reported on Linux, not tested here). Switching the bottle to DXVK does not help.
- **The lobby switches to the Legacy Engine** when you add a computer opponent. This seems to be how SU works, not a fault of this setup.
- **Double-clicking the icon does nothing:** an old session of the bottle may be stuck. Close any game, then end the session with the command below (change the name if your bottle is called differently) and start again.

  ```bash
  WINEPREFIX="$HOME/Library/Application Support/CrossOver/Bottles/SettlersUnited" /Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin/wineserver -k
  ```

- **Two Settlers United icons in the Dock:** one belongs to CrossOver's helper app. It is harmless.
- **"User Login Error: The update of the user data failed"** on start usually means that nobody is logged in. It also appears when your login has expired (log in again) or the SU server cannot be reached (try again later).
- The launcher crashed once in its network encryption (`nettle_chacha_poly1305_encrypt`). Cause unknown.
- If `setup.sh` says that WebView2 is missing, run it again with the same files.
- **The launcher crashes right after the start,** with "divide by zero" in its log: seen once. Start it again.
- **"A timeout occurred", or `s3u.exe` crashes on every start:** the launcher runs without `su-start.exe`. In bottles made before January 2027, an SU update caused this by replacing the icons. Close SU, run `setup.sh` again with the name of your bottle, and start SU with its icon.
- **Settlers IV, "Missing support for Direct X 11_1":** a message of the HD patch. Confirm it, the game works with Direct3D 11.0.
- **Settlers IV, slow:** the HD patch draws two optional effects, ambient occlusion and sharpening. How much they cost is not measured.
- Starting the launcher from a background shell job can cause choppy sound, because zsh lowers the priority of such jobs.

## Access to your Mac files

CrossOver normally links a bottle's Documents, Downloads, Music, Pictures, Videos and desktop to your real folders, and maps `Y:` to your home folder and `Z:` to the whole disk.
`setup.sh` calls `isolate.sh`, which replaces the folder links with empty folders, points `Y:` at the bottle's own folder (CrossOver saves the menu icons there) and `Z:` at `CrossOver.app`. Without `Z:`, Wine crashes on start.

To do this to a bottle that already exists, quit everything in it and run:

```bash
./isolate.sh <bottle name>
```

**This is not a sandbox.** It prevents accidents and casual access. A Windows program that knows it runs under Wine can still reach every file your user can, through paths like `\\?\unix\etc\hosts`. Only run software you trust.
Changing the bottle's settings, copying a bottle (`cxbottle --copy`) or upgrading CrossOver may bring the links back; run `isolate.sh` again after that.
The message "wine: could not open working directory" is harmless.

## How it works

`setup.sh` installs both programs and works around these problems. All settings stay inside the bottle.

| Problem | Fix |
|---|---|
| The launcher window stays grey: CrossOver starts WebView2 with `--use-gl=swiftshader`, which current versions reject ([background](https://github.com/MicrosoftEdge/WebView2Feedback/issues/5720)) | Registry policy with flags that select software rendering the current way |
| New Engine: black picture with D3DMetal, lag with DXVK | DXMT as graphics translation |
| New Engine quits on DXMT, which lacks `SetRotation` | Report Windows 7 to `s3u.exe` only, so that the engine skips the call |
| New Engine: choppy, warbling sound | `WINEMSYNC=1`, `SDL_AUDIO_DRIVER=directsound`, `SDL_AUDIO_DEVICE_SAMPLE_FRAMES=2048` |
| Legacy Engine: zooming freezes the map | Zooming switched off in SU's settings (`Zoom`=0). A workaround, the cause is unknown |
| The original `S3.EXE` wants 800x600 in 16-bit colour, which Mac displays lack | Wine virtual desktop for `S3.EXE` only |
| The launcher crashes when resized, and the game does not start | `su-start.exe`, see below |

Settlers IV needs more: seven changed DLLs, three small plugins and a repaired HD patch. `s4-fixes.sh` puts them in place, and [s4/README.md](s4/README.md) explains each one.

### What should become unnecessary

CrossOver 26.3 contains a version of DXMT (the graphics translation) from around v0.72. Newer DXMT versions already have several of our fixes, up to v0.81 from December 2026. Once CrossOver takes that over, we expect to drop:

- three of the DXMT fixes for Settlers IV's HD patch: drawing with Direct2D, black layers, wrong blend values
- perhaps the Windows 7 setting for `s3u.exe`, because DXMT no longer ends the program at `SetRotation`

Still needed then, as far as we know: the fix for the black window after leaving a map, the one for the slow reactions, and `su-start.exe`. The [full list with versions](s4/README.md#what-newer-versions-should-make-unnecessary) also says how to check a new CrossOver.

### Why su-start.exe exists

`su-start.exe` starts the SU launcher and does four things:

1. **Window:** it sets the window size before WebView2 starts, then locks it.
2. **VPN:** it sets `SU_DISABLE_VPN=1`. The first Discord login got lost right after the launcher's VPN step, and worked with this setting.
3. **Game start:** the launcher creates a pipe, `siedler-lobby`, through which the game talks to it. For that it calls `CreateWellKnownSid` with the value 65 (`WinUntrustedLabelSid`), which CrossOver 26.3 rejects with error 87. The game then says "Please restart Settlers United and try launching the game again." or exits. `su-start.exe` puts the missing value into the table in CrossOver's `kernelbase.dll`, only in the memory of the running launcher. If CrossOver already supports the value, it changes nothing. If the table looks different than expected, it shows an error and does not start the launcher. If the change fails afterwards, it closes the launcher and shows an error. `setup.sh` runs the same check (`su-start.exe --check`) before the long installs.
4. **Updates:** an SU update restarts the launcher without `su-start.exe` and points the icons at the launcher itself. So `su-start.exe` keeps running until the launcher ends. After an update it restores the icons from `C:\su-start.lnk` and starts the launcher again.

The proper place for the third fix is CrossOver or SU. Once either has it, this part can go.

The source is `su-start.c` and `sidtable.h`. To build it yourself, install mingw-w64 (`brew install mingw-w64`) and run:

```bash
x86_64-w64-mingw32-gcc -O2 -Wall -s -mwindows -o su-start.exe su-start.c -lpsapi
```

## Tests

```bash
tests/run.sh
```

takes seconds and needs no CrossOver or game: it tests the table search, `isolate.sh`, `setup.sh` and `s4-fixes.sh` against a fake CrossOver in a temp folder, including interrupted and repeated runs.

```bash
tests/integration.sh
```

takes about a minute and needs CrossOver and mingw-w64. It runs `su-start.exe` with a fake launcher in a throwaway bottle, including the error dialogs, and opens a few windows. Run it after every CrossOver update.

```bash
tests/s4.sh
```

also takes about a minute. It installs the Settlers IV fixes in a throwaway bottle and checks with a small program that they draw correctly and without stalls. It then tries the same without our DLLs, to show what CrossOver can do alone. None of the tests starts SU or a game.

## Alternatives

- [settlers-united-linux](https://github.com/Yakubbu/settlers-united-linux): the same idea for Linux, for the History Editions of Settlers III and IV.
- [s4-native](https://github.com/rengare/s4-native): translates the GOG version of Settlers III to native code. macOS support is experimental.
- [Wusel Engine](https://github.com/wusel-engine/wusel-engine): a new open-source engine with a macOS build and early Settlers III support.

Neither documents joining SU lobbies.

## License

The files in this repository are under the [MIT License](LICENSE), **except the folder `s4`**: most of it is from Wine, DXMT and the [Linux project](https://github.com/Yakubbu/settlers-united-linux) and under the LGPL 2.1 or later, see [s4/README.md](s4/README.md#license). The licenses cover nothing else: Settlers United, the Settlers games, the HD patch, Ubisoft Connect, CrossOver and the Microsoft runtimes keep their own terms, and their names belong to their owners.

This repository contains no files from SU, the games or the HD patch. Everyone supplies their own copies. Please never commit or share the game, the SU installer or a finished bottle, and that includes the `su-start.exe` inside a bottle: it carries the SU icon, which `setup.sh` copies from your own installation.
