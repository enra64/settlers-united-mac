# Settlers United on macOS (Settlers III)

Play Settlers III through [Settlers United](https://settlers-united.com) (SU) on an Apple Silicon Mac, without a Windows VM.
One script builds a [CrossOver](https://www.codeweavers.com/crossover) bottle from your own game and SU installers.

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
| Multiplayer lobby, Legacy Engine, against the computer | Starts; longest game so far under 3 minutes |
| Multiplayer lobby, New Engine, alone | Starts (512); closed again after a few seconds |
| Multiplayer with other people | **Not tested** |
| SU's old network mode (VPN) | Does not work: the launcher says its VPN is not supported under Wine |
| Settlers IV, other Settlers III editions | Not tested |

## Setup

You need:

- CrossOver (paid, has a trial)
- the offline installer (Windows) for [The Settlers 3: Ultimate Collection](https://www.gog.com/game/the_settlers_3_ultimate_collection) from GOG: an `.exe` and a large `-1.bin`, kept in the same folder. The `patch_*.exe` is not needed.
- `Settlers-United.exe` from <https://settlers-united.com>
- a Discord account for the SU login
- about 5 GB of disk space for the bottle with both engines

```bash
./setup.sh ~/Downloads/setup_the_settlers_3_*.exe ~/Downloads/Settlers-United.exe
```

This takes about 4 minutes, plus downloads. Leave the bottle alone until the script has finished.
The bottle is called `SettlersUnited`; pass another name as the third argument if you like.

To put the bottle on another disk, set CrossOver's own variable and then link the bottle, so that CrossOver lists it:

```bash
export CX_BOTTLE_PATH="/Volumes/My Disk/Bottles"
./setup.sh ~/Downloads/setup_the_settlers_3_*.exe ~/Downloads/Settlers-United.exe
ln -s "$CX_BOTTLE_PATH/SettlersUnited" "$HOME/Library/Application Support/CrossOver/Bottles/"
```

Then open **Settlers United** in CrossOver, log in with Discord and start Settlers III. The launcher downloads the game engine on first use.

Always start it with that icon, which runs `su-start.exe`. If an SU update resets the icon, run `C:\su-start.exe` in the bottle instead.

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
- If `setup.sh` says that WebView2 is missing, delete the bottle in CrossOver and run the script again.
- Starting the launcher from a background shell job can cause choppy sound, because zsh lowers the priority of such jobs.

## Access to your Mac files

CrossOver normally links a bottle's Documents, Downloads, Music, Pictures, Videos and desktop to your real folders, and maps `Y:` to your home folder and `Z:` to the whole disk.
`setup.sh` calls `isolate.sh`, which replaces the folder links with empty folders, points `Y:` at the bottle's own folder (CrossOver saves the menu icons there) and `Z:` at `CrossOver.app`. Without `Z:`, Wine crashes on start.

To do this to a bottle that already exists, quit everything in it and run:

```bash
./isolate.sh <bottle name>
```

**This is not a sandbox.** It prevents accidents and casual access. A Windows program that knows it runs under Wine can still reach every file your user can, through paths like `\\?\unix\etc\hosts`. Only run software you trust.
Changing the bottle's settings or upgrading CrossOver may bring the links back; run `isolate.sh` again after that.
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

### Why su-start.exe exists

`su-start.exe` starts the SU launcher and does three things:

1. **Window:** it sets the window size before WebView2 starts, then locks it.
2. **VPN:** it sets `SU_DISABLE_VPN=1`. The first Discord login got lost right after the launcher's VPN step, and worked with this setting.
3. **Game start:** the launcher creates a pipe, `siedler-lobby`, through which the game talks to it. For that it calls `CreateWellKnownSid` with the value 65 (`WinUntrustedLabelSid`), which CrossOver 26.3 rejects with error 87. The game then says "Please restart Settlers United and try launching the game again." or exits. `su-start.exe` puts the missing value into the table in CrossOver's `kernelbase.dll`, only in the memory of the running launcher. If CrossOver already supports the value, it changes nothing. If the table looks different than expected, it shows an error and does not start the launcher. If the change fails afterwards, it closes the launcher and shows an error. `setup.sh` runs the same check (`su-start.exe --check`) before the long installs.

The proper place for the third fix is CrossOver or SU. Once either has it, this part can go.

The source is `su-start.c` and `sidtable.h`. To build it yourself, install mingw-w64 (`brew install mingw-w64`) and run:

```bash
x86_64-w64-mingw32-gcc -O2 -Wall -s -mwindows -o su-start.exe su-start.c -lpsapi
```

## Tests

```bash
tests/run.sh
```

takes seconds and needs no CrossOver or game: it tests the table search, `isolate.sh` and `setup.sh` against a fake CrossOver in a temp folder.

```bash
tests/integration.sh
```

takes about a minute and needs CrossOver and mingw-w64. It runs `su-start.exe` with a fake launcher in a throwaway bottle, including the error dialogs, and opens a few windows. Run it after every CrossOver update. Neither test starts SU or the game.

## Alternatives

- [settlers-united-linux](https://github.com/Yakubbu/settlers-united-linux): the same idea for Linux, for the History Editions of Settlers III and IV.
- [s4-native](https://github.com/rengare/s4-native): translates the GOG version of Settlers III to native code. macOS support is experimental.
- [Wusel Engine](https://github.com/wusel-engine/wusel-engine): a new open-source engine with a macOS build and early Settlers III support.

Neither documents joining SU lobbies.

## License

The files in this repository are under the [MIT License](LICENSE). It covers nothing else: Settlers United, Settlers III, CrossOver and the Microsoft runtimes keep their own terms, and their names belong to their owners.

This repository contains no files from SU or the game. Everyone supplies their own copies. Please never commit or share the game, the SU installer or a finished bottle, and that includes the `su-start.exe` inside a bottle: it carries the SU icon, which `setup.sh` copies from your own installation.
