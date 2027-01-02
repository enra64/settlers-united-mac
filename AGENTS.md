# Agent instructions

`CLAUDE.md` is a link to this file. Edit only `AGENTS.md`.

## The idea of this repo

**Single-click runnability.** The user provides the files (`Settlers-United.exe` and the GOG installer, the Ubisoft Connect installer, or both). The scripts do everything else and leave a CrossOver bottle in which the user only has to log in.

- Every fix goes into `setup.sh`, `s4-fixes.sh` or `su-start.c`, so that a fresh setup has it. A manual step in the README is a last resort, for things we cannot automate.
- **`setup.sh` and `s4-fixes.sh` are repeatable.** A second run changes nothing, a run after an interruption completes the bottle, and a run after an update repairs it. Every new step first checks whether its work is done. `tests/run.sh` compares the whole bottle before and after.
- They only touch bottles that `setup.sh` has made, and never while a program is open in them.
- Today the user still drags three files into Terminal (`INSTALL.md`). Changes may make this simpler, never harder.
- Write for people who know nothing about scripts. If a step or message changes, update `INSTALL.md` and `README.md` in the same change.

## Every file is tested

- New or changed behaviour comes with a test in the same change. Fixing a bug starts with a test that fails.
- `tests/run.sh`: fast, with a fake CrossOver. Covers `sidtable.h`, `isolate.sh`, `setup.sh`, `s4-fixes.sh` and `s4/hd-patch-fix.pl`. Run it after every change.
- `tests/integration.sh`: real CrossOver, throwaway bottle, fake launcher. Covers `su-start.exe`. Run it after changes to `su-start.c`, `sidtable.h` or the files it uses, and after CrossOver updates.
- `tests/s4.sh`: real CrossOver, throwaway bottle, test program `s4-graphics.cpp`. Covers the DLLs and plugins in `s4/`. Run it after changes there and after CrossOver updates.
- After a change to a patch or plugin in `s4/`, rebuild with `s4/build.sh` and commit the files from its `out` folder in the same change. Never commit a DLL that does not come from that script.
- After a change to `su-start.c` or `sidtable.h`, rebuild `su-start.exe` (command at the top of `su-start.c`) and commit it in the same change.
- Known gaps: the Direct2D, DirectWrite and imaging fixes, the music and the terrain plugin are only tested by playing. `shortcuts.vbs` is only tested by a real setup, and the "window did not appear" warning in `su-start.c` has no test. Close them when you work there.

## Problems must be visible to the user

Nothing may fail silently. When something we rely on is not as expected, stop and tell the user, like `su-start.exe` does when CrossOver's table of security IDs looks different.

- In the bottle: show a dialog (`fatal` or `complain` in `su-start.c`). Output alone is not enough, because nobody sees it after a double-click.
- In scripts: `die` with one clear sentence.
- Say what is wrong and what to do next, in plain words. Check as early as possible, before long installs and before the launcher starts.
- Add the message to the table in `INSTALL.md`, and test that it appears.

## Before you open a pull request

Run a **fresh setup in a new bottle and get to a running single-player game**. The tests above do not replace this. It applies to every pull request.

1. Run `tests/run.sh`, `tests/integration.sh` and, if you changed something for Settlers IV, `tests/s4.sh`.
2. Run `./setup.sh <GOG .exe> <Settlers-United.exe> <new bottle name>` from the branch you want to merge. It must end with `==> Done.` Run it a second time; that must end the same way. Do not repair the bottle by hand: if something is missing, fix the scripts and start again with another new bottle.
3. Ask your user to open Settlers United from that bottle and log in. Never enter their password or copy a login from another bottle.
4. Have them start a single-player game on the New Engine and confirm picture and sound. Check yourself that the game process keeps running: `s3u.exe` for the New Engine, `s3_united.exe` for the Legacy Engine.
5. If you changed something that affects the Legacy Engine or Settlers IV, test that too. For Settlers IV: into a map, back to the menu, into a map again.
6. In the pull request, state the macOS, CrossOver, SU and engine versions, what you ran, and what the user confirmed. If you could not do a step, do not open the pull request; tell your user what is missing.
7. Delete the test bottle afterwards, but only the one you created.

## Licenses

- The repository is MIT, the folder `s4/` is LGPL 2.1 or later with some exceptions (`s4/README.md`). Do not move code from `s4/` to the rest.
- Every DLL in `s4/` needs its source here: a patch against a named version. Update `s4/README.md` when that changes, also the table of what newer versions make unnecessary.
- No names of private folders and no private mail addresses in patches or DLLs. `s4/build.sh` checks its own output.

## Rules

- Never commit game files, the SU installer, a finished bottle, or a `su-start.exe` taken from a bottle (it carries the SU icon).
- Never print or commit logins. The game's command line contains `--mp-token`, so filter the output of `ps` and the launcher's logs.
- Do not touch the user's other bottles, and do not end a bottle's session while a game is open.
- Do not change SU, game or CrossOver files, and do not bypass protections. The change that `su-start.exe` makes in the launcher's memory stays as small as it is.
- State only what was tested. Mark guesses as guesses.
