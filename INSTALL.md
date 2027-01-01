# Step-by-step installation for beginners

You do not need to know anything about scripts or programming. You download three things, drag them into a window and wait.
Plan about 30 minutes, most of it downloads.

**Before you start:** this is an unofficial fan project. To get the game to start, it changes a small piece of the running Settlers United launcher in memory. The Settlers United team has not approved this, so ask them before you use it for online games. Playing with other people is not tested yet.

## 1. What you need

- a Mac with an Apple chip (click the Apple logo in the top left corner, then **About This Mac**: it says "Apple M1", "M2" or similar)
- about 10 GB of free space; you get part of it back at the end
- **The Settlers 3: Ultimate Collection** [from GOG](https://www.gog.com/game/the_settlers_3_ultimate_collection). Other editions are not tested.
- a [Discord](https://discord.com) account, which Settlers United uses for the login
- **CrossOver**, a paid app that runs Windows programs on a Mac. There is a free trial.

## 2. Install CrossOver

1. Download CrossOver from [codeweavers.com](https://www.codeweavers.com/crossover).
2. Open the download and move CrossOver to your **Applications** folder.
3. Open CrossOver once. If it or macOS offers to install something called Rosetta, agree.
4. Quit CrossOver again.

This project was tested with CrossOver 26.3. If yours is newer and does not work, the installation tells you so.

## 3. Download the files

Everything goes into your normal **Downloads** folder. Do not open the `.exe` files: they are Windows programs and do nothing on a Mac by themselves.

1. **The game:** log in to [gog.com](https://www.gog.com), open your game library and click The Settlers 3. Look for the **offline installers** (or "offline backup installers") and choose **Windows** as the system. Download both parts:
   - one file that starts with `setup_the_settlers_3` and ends in `.exe`
   - one large file with almost the same name that ends in `-1.bin`

   Keep both in the same folder and do not rename them. You can ignore a file that starts with `patch_`.
2. **Settlers United:** download `Settlers-United.exe` from [settlers-united.com](https://settlers-united.com).
3. **This project:** on its [GitHub page](https://github.com/enra64/settlers-united-mac), click the green **Code** button, then **Download ZIP**. If you get a `.zip` file, double-click it. You now have a folder called `settlers-united-mac-main`.

## 4. Run the installation

1. Press **Cmd + Space**, type `Terminal` and press **Return**. A window with text opens. This is where you drag the files.
2. Type the word `bash` and then **one space**. Do not press Return yet.
3. Open your Downloads folder in Finder and drag these three files into the Terminal window, **in this order**:
   1. `setup.sh` from the folder `settlers-united-mac-main` (Finder may show it just as `setup`)
   2. the GOG file that starts with `setup_the_settlers_3` and ends in `.exe` (**not** the `.bin`)
   3. `Settlers-United.exe`

   Each time, the location of the file appears as text. It should now look roughly like this, all in one go:

   ```text
   bash /Users/you/Downloads/settlers-united-mac-main/setup.sh /Users/you/Downloads/setup_the_settlers_3_….exe /Users/you/Downloads/Settlers-United.exe
   ```

4. Click the Terminal window and press **Return**.
5. If macOS asks whether Terminal may access your Downloads folder, click **Allow**.

Now wait. It takes about 5 minutes, longer with slow internet. Lots of technical messages are normal, and so are pauses. Do not open CrossOver or close the window in the meantime.

It worked when the last line starts with **`==> Done.`** You can then close Terminal.

## 5. Play

1. Open **CrossOver** and choose **SettlersUnited** in the list of bottles. A bottle is CrossOver's word for a small separate Windows.
2. Double-click **Settlers United**.
3. Log in with Discord. Your browser opens for this; afterwards, go back to the launcher.
4. Choose Settlers III and start it. The first time, the launcher downloads the game engine.

Choose the **New Engine** if you can: it gives the better picture.
If you play against the computer in a multiplayer lobby, the launcher switches to the **Legacy Engine**. You cannot zoom in that one, because zooming freezes the map. Set the resolution in the game to at most the size of your screen. If the map does not scroll at the bottom edge, use the Down arrow key.
Do not worry that you cannot change the size of the launcher window. That is on purpose, because resizing would crash it.

Once the game runs, you can delete the downloads to free up space. Keep the two GOG files if you might want to install again.

## If something goes wrong

If the installation stops, the reason is at the bottom of the Terminal window, in a line that starts with `error:`.

| You see | What to do |
|---|---|
| `GOG installer not found` or `Settlers United installer not found` | A file is missing or was moved. Repeat step 4. |
| `the first file must be` or `the second file must be` | The files were dragged in the wrong order, or you took the `.bin`. Repeat step 4. |
| `the GOG installer is incomplete` | Put the `-1.bin` file in the same folder as the GOG `.exe`, with its original name, and repeat step 4. |
| `CrossOver not found` | Move CrossOver to your Applications folder and repeat step 4. |
| `bottle 'SettlersUnited' already exists` | There is a leftover from an earlier attempt. Delete the bottle (see below), then repeat step 4. |
| `Settlers III is not registered in the bottle` | The GOG download may be damaged. Download both GOG files again, delete the bottle and repeat step 4. |
| `WebView2 is missing` | Delete the bottle and repeat step 4. |
| `does not support this CrossOver version`, or a window that says so | Your CrossOver version is too new or too old. Use 26.3, or look for a newer version of this project. |
| Double-clicking **Settlers United** does nothing | Restart your Mac and try again. |
| "User Login Error" in the launcher | Usually you are just not logged in yet, or your login has expired: log in again. If logging in fails too, the Settlers United server may be down: try again later. |

More is listed under [Known problems](README.md#known-problems). If you ask someone for help, send them the last 20 lines or so from the Terminal window.

## Start over or remove everything

In CrossOver, right-click the bottle **SettlersUnited** and delete it. This removes the game, the launcher **and your saved games in it**. Your own files and other bottles are not affected.
