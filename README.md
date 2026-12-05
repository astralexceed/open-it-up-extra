# Open It UP: EXTRA Reimplementation

An open-source reimplementation of the **Pump It Up EXTRA** (R4 v5.10, March 2001) engine, made to play the game on modern platforms without the original arcade hardware. It follows Open It UP: 1st, 2nd, 3rd, 3rd SE, The Collection and Perfect Collection Reimplementation.

EXTRA was not made by Andamiro but by **F2 System**, which made it for the series during a legal dispute. F2 started from The Collection's program, kept its main loop, service menu, sound and files, and rewrote the rest: the selection screen, the arrows, the judgment with long notes, the results and a real-time 3D engine for the BGAs. Everything here was read again from EXTRA's own program.

> **Version 1.0.** The whole machine runs: attract loop and demo, title, the selection screen, the game with its long notes, the 3D BGAs, results, the bonus stage and the service menu. There is very little footage of the original to compare with, and **the 3D BGAs have not been compared with the original yet**, so expect small differences.

> This repository contains no game files. You need your own copy to play.

> **Web version:** it only works from a web server. Double-clicking `piu.html` will not load the game. See [Web version](#web-version).

## About

Open It UP replicates the behavior of the original binary: game rules, timing, scoring, the life bar, screens, the service menu and game modes. The goal is to behave like the machine, not to reinterpret it. That is why the game runs at a fixed 60 frames per second, at any resolution you want, and why **the original's bugs are kept on purpose** (see [Original bugs kept on purpose](#original-bugs-kept-on-purpose)): they are part of how the machine played.

- **Open source.** All the code in this repository is under the [MIT](LICENSE) license. Anyone can study it, fix it or port it.
- **BYOG: bring your own game.** The engine includes no images, music, charts, models or code from the original game. The launcher reads a backup of your own copy and extracts the files once, on your own computer. Nothing is uploaded anywhere.
- **100% AI-assisted.** This project was made entirely with the help of artificial intelligence. We aim to make the game available and preserve it, not to produce handcrafted work. Fixes are welcome.
- **Preservation.** We support the preservation and rescue of abandonware. Arcade games depend on hardware that ages and disappears, and this is an attempt to keep this one playable.

### What EXTRA brings

- **A new selection screen.** One screen does everything: a wheel of five modes at the bottom, a carousel of song titles in the middle, the level, a 60-second timer and a small equalizer. From October to April it snows on it.
- **66 songs**, with new numbers (04 to 72), in six lists: Normal 40, Hard 48, Extra Expert (XX) 11, Double 49, Remix 10 and Battle 46. Extra Expert and Remix also have a Double version of each song.
- **Long notes.** Arrows you hold down; 64 of the 345 charts use them, in a new chart format with up to ten tempos per song.
- **3D BGAs in real time.** 30 songs and the intro play 3D scenes drawn by F2's own engine, not videos. Here they are drawn at your screen's resolution. The other songs play The Collection's kind of BGA.
- **Rush.** A code plays the songs 20% faster: most songs have a second recording on the disc at 1.2 times their tempo, and the arrows follow it.
- **Eight arrow skins**, chosen with codes.
- **STAGE COUNT**, a new option of the service menu: three songs and a bonus stage, or two and a bonus stage. A remix counts as three songs.
- **New rules.** A GOOD no longer breaks the combo, and the PERFECT is back to The Collection's ±33 ms at 150 BPM.
- **New codes.** The earlier games' codes are gone; EXTRA has its own.
- **Gone:** Event mode and the LANGUAGE option of the service menu, and Perfect Collection's date.
- **MP3 music** on the disc, encrypted like Perfect Collection's. The extractor decrypts it with the key from your own copy of the game; this program does not include it.

## Download and play

Download your version from the **Releases** section of this repository. None of them include game files.

| Version | File | Status |
|---|---|---|
| Windows | `.exe` | New, in testing |
| macOS (Apple Silicon) | `.zip` with the `.app` | New, in testing |
| Web | `.zip` (needs a web server, see [below](#web-version)) | New, in testing |

You will need these files from your own copy:

| File | Purpose | Required? |
|---|---|---|
| EXTRA's CHD (any file name) | BGAs and 3D scenes, steps, sprites, title pictures, the music and the key to read it | Yes |
| `piu10.u9` | Extra sound effects (grades, coins, menus and more), the same file the O.B.G. uses | No, but those effects will be missing |

To make the CHD from a BIN/CUE backup, use `chdman` (part of MAME's tools, for example from `brew install rom-tools`):

```
chdman createcd -i game.cue -o game.chd
```

EXTRA's disc, like Perfect Collection's, has two silent audio tracks before the data track, in a first session; keep them in the CUE, the extractor finds the data track by itself. The launcher checks the disc's contents, not the file's name: the CHD of another Pump It Up is not accepted.

**Windows.** Put the `.exe` in its own folder and open it. The program is not signed, so Windows may block it: choose **More info > Run anyway**.

**macOS.** Unzip the file, put the `.app` in its own folder and open it. It is not signed by Apple, so macOS will block it the first time: allow it in **System Settings > Privacy & Security > Open Anyway**.

To modify the game or compile it yourself, see [BUILDING.md](BUILDING.md).

### Web version

The web version **needs a web server**. If you double-click `piu.html`, the browser opens it as a local file and blocks the storage the game needs, so it will not load.

1. Unzip `OpenItUPEXTRA-Web.zip` into its own folder.
2. Open a terminal in that folder and start a local server ([Python](https://www.python.org/downloads/) required; on Windows, use `py` if `python3` is not found):

   ```sh
   python3 -m http.server 8000 --bind 127.0.0.1
   ```

3. Open <http://localhost:8000/piu.html> in a recent browser with WebGL 2 (Chrome, Edge, Firefox or Safari). Keep the terminal open while you play; `Ctrl+C` stops the server.

Any other web server works too. To put it online, upload the contents of the `.zip` to a static host served over **HTTPS**. Never upload the game files: each visitor picks their own copy, and it is extracted in their browser.

### Updating and saved data

Download the new version and replace the program. On Windows and macOS, keep the `Data` folder next to it so you don't have to extract again. On the web, reload the page with `Cmd+Shift+R` or `Ctrl+Shift+R`. If the release notes say so, extract the game again.

| Version | Extracted files | Settings, controls and the machine's settings |
|---|---|---|
| Web | That site's browsing data | That site's browsing data |
| macOS and Windows | `Data` folder, next to the game | `Data/settings.json` and `Data/eeprom.bin` |

On the web, clearing the site's data means extracting again. If macOS or Windows cannot write next to the program, they use `~/Library/Application Support/Open It UP EXTRA` or `%LOCALAPPDATA%\Open It UP EXTRA`. Other versions of Open It UP keep their files apart, so they can live side by side.

## How to play

1. In the launcher, choose the game's CHD (any file name) and, if you have it, `piu10.u9`. You only do this once.
2. Adjust the settings, such as the aspect ratio and screen filter (turn on [AUTO PLAY](#auto-play) if you play without a dance pad), then press **Launch game**. Launching is like turning the machine on: it starts with no credits.
3. Insert coins. By default, 5 coins are 1 credit, and each player pays one credit.
4. Step on the **center** of your pad on the title screen.
5. On the selection screen, the **upper corners** turn the wheel of modes and the **lower corners** move the songs. Step on the **center** to hear the song in the middle, and on the center again to play it, before the 60 seconds run out.
6. Step on each arrow as it reaches the fixed arrows at the top. Keep long notes held down to their end.

With SHOW HELP on, a how-to-play screen comes before the selection. While nobody plays, the attract loop shows the logo, the 3D intro, the title and a demo song.

A second player can join on the selection screen by stepping on their center panel, if there is a credit.

### Controls

These are the default keys.

| Panel | Player 1 | Player 2 |
|---|---|---|
| Up-left ↖ | `Q` | `U` |
| Up-right ↗ | `E` | `O` |
| Center ● | `S` | `K` |
| Down-left ↙ | `Z` | `M` |
| Down-right ↘ | `C` | `.` |

| Action | Key |
|---|---|
| Insert coin | `5` or `6` |
| Service menu: open and move (TEST) | `F2` |
| Service menu: select (SERVICE) | `F3` |
| CLEAR button | `F4` |
| Back to the launcher (turns the machine off) | `Esc` |
| Close the game | `Cmd+Q` on macOS, `Alt+F4` on Windows |

On some Macs the `F` keys need `Fn`. Game keys do not work in the launcher. Outside the service menu, SERVICE also counts as a coin. CLEAR empties the coins, and during a song it leaves the song.

**Four arrows at once.** Some rows ask for four panels of one pad together, like the last row of Starian in Hard (the four corners). The machine reads every panel, but many keyboards cannot register certain combinations of four keys at once, so one of them is lost. If that happens, try other keys for those panels, or play with a dance pad or a controller.

To change them, open **Additional settings > Map controls** in the launcher. Click a panel, coin or service button, press the key you want, and press **Save** when you are done. A key cannot be used for two things. **Reset** restores the defaults, and `Esc` cancels. `Esc` cannot be assigned.

### Audio calibration

If the music feels out of step with the arrows, open **Additional settings > Calibrate audio** in the launcher. Listen to the beat, press any key on each one 20 times, and press **Save**. The arrows then wait for what you actually hear. It does not change the game's rules or timing windows. Calibrate again if you change speakers or headphones. **Set to 0** turns it off.

### Adaptive aspect ratio

**Adaptive (fills the screen)** in **Aspect ratio** stretches the game to the whole window, or the whole screen in fullscreen, whatever its shape: 16:10 like many Macs, 21:9, or a window you resized. **Original (4:3)** keeps the shape of the arcade monitor and **Widescreen (16:9)** stretches it to 16:9. Adaptive is not part of the original game.

### CRT Filter

**Screen filter** lets you play as if on an arcade monitor. **CRT Filter** works with every aspect ratio. **CRT Filter (Bezel)** is only offered with **Widescreen (16:9)**: the game keeps its 4:3 shape inside a 16:9 bezel. Both have soft scanlines on the game's 480 lines, the fine grid of a tube and a little glow around bright things. The game is still drawn at your screen's resolution, so nothing gets blurry. They only change how it looks, not the game, and they are not part of the original game.

The bezel is `Data/crt/bezel.png`, next to the game; it is written there the first time you use **CRT Filter (Bezel)**. To use another one, replace that file with a PNG of any size whose middle is see-through: the game puts the picture in the see-through window, and the frame's shadow falls on its edges. If the file cannot be read, the game goes back to the one it carries. The web version uses `bezel.png` next to `piu.html`.

### AUTO PLAY

To follow the songs without a dance pad, turn on **AUTO PLAY (every arrow PERFECT)** in **Additional settings**. The machine steps every arrow on its exact time, holds every long note and judges them PERFECT, and the pads and long notes look stepped and held; your own steps still light the pads but do not count. It works in every mode, with one or two players.

Songs played with AUTO PLAY count like any other: the score and the grade show them, and they can earn the [bonus stage](#stages-and-the-bonus-stage). It is saved with the other settings, so remember to turn it off when you want to play for real. It is not part of the original game and does not change the demo.

### Anti screen burn

The original draws the life bar and its low-life warning on every other frame, so they flicker 30 times a second (on a CRT they looked half bright). Shown for a long time, that flicker can leave marks on some modern screens. Turn on **Anti screen burn (no flicker)** in **Additional settings** and they stay on screen without flickering, at the brightness the flicker gives to the eye. It only changes how they look, not the game, and it is not part of the original game.

## The selection screen

- **Modes.** The wheel at the bottom has five modes: **Normal**, **Hard**, **Extra Expert** (XX), **Double** and **Remix**. The upper corners turn it, one mode at a time, and it goes round. With two players, Double becomes **Battle**.
- **Songs.** The carousel shows the mode's list. The lower corners move it one song at a time, and it goes round. Holding a corner keeps moving: a song every 22 frames, a mode every 62. Right after a move the screen ignores the panels for a moment, until the animation ends.
- **Playing.** The center plays the preview of the song in the middle; the center again plays the song. Moving cancels it. When the 60 seconds run out, the song in the middle is played.
- **Level and Double.** The level of the song shows under it. In Extra Expert and Remix, the songs with a Double mark are played on both pads by one player; with two players they leave the list.
- **Played songs leave their list** until the game ends.
- **Hidden songs.** Extra Expert gets one more song at the end of its list after each stage, three in all.
- **Loading.** The machine reads from the CD while the screen waits: black after each song, then STAGE CLEARED while it reads the results; black again after the results, then NEXT while it reads the selection, whose music starts and ends during it; and the song's picture before each song. Loading takes no time here, so the port follows footage of the machine: 1.75 seconds of black, 3.5 of STAGE CLEARED, about 0.7 of black, NEXT for 2 seconds before the music and until it ends (about 9 in all), and 4 seconds for the song's picture. They are estimates.

## Game modes

| Mode | Players | Steps | Songs |
|---|---|---|---|
| Normal | 1 or 2 | Normal | 40 |
| Hard | 1 or 2 | Hard | 48 |
| Extra Expert (XX) | 1 or 2 | Extra Expert (or Double with the Double mark) | 11, each also in Double, and 3 hidden |
| Double | 1 | Double, one player on both pads | 49 |
| Battle | 2 (the Double slot with two players) | Hard, the same for both | 46 |
| Remix | 1 or 2 | Remix (or Double with the Double mark) | 10, each also in Double |

The mode is chosen again before every song, so one game can mix them.

- **Battle.** Both players dance the same steps, and the life bar shows who is ahead. Nobody fails a song. The rating ignores MISS and gives a BAD 0.1 (see [Life, score and grades](#life-score-and-grades)). The results show who won, and the seven digits under each player are their rating × 100,000, not their score.
- **Double.** One player uses both pads, with 10 panels.

### Stages and the bonus stage

STAGE COUNT, in the service menu, decides how long a game is:

| STAGE COUNT | Songs | Bonus stage |
|---|---|---|
| Stage 3 + 1 (default) | 3 | A 4th song if the first three were rated 0.9 or more |
| Stage 2 + 1 | 2 | A 3rd song if both were rated 0.9 or more |

- With two players, the better rating of each song counts.
- **A remix counts as three songs**, and a game ends when the count reaches four. With Stage 3 + 1, a remix as the first song leaves room for one more; anywhere else, a remix ends the game.
- **Battle** plays three songs and has no bonus stage.

## Long notes

A long note is an arrow with a tail. Step on its start like any arrow, then keep the panel down to its end: each row of the note counts as a PERFECT while the panel is held and as a MISS when it is not.

## Life, score and grades

PERFECT and GREAT raise the life bar and the combo; GOOD keeps the combo as it is; BAD and MISS break it and take life, a MISS much more. LEVEL, in the service menu, sets how fast the life bar fills.

The song ends early (HEY MAN, then GAME OVER) when the life bar runs out or after 51 MISS in a row. STAGE BREAK sets from which stage the life bar can run out; with the default, **OFF**, it never runs out, and only the 51 MISS end a song. With two players, both must fail.

The score gives 1,000 for a PERFECT and 500 for a GREAT, plus 1,000 more for each one while the combo is above 3.

Each song ends with a rating: your PERFECT count plus 0.9 of each GREAT, 0.6 of each GOOD, minus 0.5 of each BAD and 1 of each MISS, plus 0.03 of your best combo, all divided by the number of judgments. A long note gives a judgment for each of its rows. If neither player reaches 0.6, the song is FAILED and the game ends.

| Grade | Rating |
|---|---|
| The best | 1.0 or more, with no MISS |
| Second | 0.9 or more |
| Third | 0.8 or more |
| Fourth | 0.7 or more |
| Fifth | 0.6 or more |
| Failed | below 0.6: the game ends |

The results show the score, the counts, the best combo and the grade; the announcer says the better grade of the two players. Center skips them after about 4 seconds.

The windows are the BPM / 30, / 15 + 2 and / 10 + 3 sixtieths of a beat for PERFECT, GREAT and GOOD: at 150 BPM about ±33, ±80 and ±120 ms. The first BPM of the song sets them for the whole song. Calibrate the audio from the launcher if every step feels early or late.

## Codes

Enter them by stepping on the panels on the selection screen. The keys shown are the defaults. Each player has their own; the ones marked *shared* act on both players. Entering a code again turns it off.

The panels also move the screen, so type fast: after a move the screen ignores the panels for a moment, and the center that ends a code does not mark the song. Each code ends on the center, except the first and the one that does nothing.

| Code | Sequence | P1 keys | P2 keys | Effect |
|---|---|---|---|---|
| Clear all | ↙ ↘ ↙ ↘ ↙ ↘ ↙ ↘ | `Z C Z C Z C Z C` | `M . M . M . M .` | Removes that player's codes, the skin and the shared codes. |
| **Rush** (shared) | ↖ ↗ ↙ ↘ ↖ ↗ ↙ ↘ ● | `Q E Z C Q E Z C S` | `U O M . U O M . K` | Every song 20% faster: the machine plays the song's Rush recording (its `R` file, at 1.2 times the BPM) and the arrows follow that tempo; the BGA keeps the song's own pace. Songs with no Rush recording keep their music and show an icon. |
| Speed | ↖ ↗ ↖ ↗ ● | `Q E Q E S` | `U O U O K` | X2, then X4, then X8, then off. |
| Random speed | ↖ ↗ ↖ ↗ ↖ ↗ ↖ ↗ ● | `Q E Q E Q E Q E S` | `U O U O U O U O K` | The speed changes by itself to X2 or X4 every few beats. |
| Vanish | ↖ ↗ ↙ ↘ ● | `Q E Z C S` | `U O M . K` | Arrows fade out before reaching the top. Again: no arrows (they still count); again: off. |
| Appear | ↖ ↗ ↙ ↘ ↙ ↘ ↖ ↗ ● | `Q E Z C Z C Q E S` | `U O M . M . U O K` | Arrows fade out halfway up and come back near the top, and while hidden they change panels. Turns off Vanish and Random. |
| Mirror | ↘ ↙ ↗ ↖ ↘ ↙ ↗ ↖ ● | `C Z E Q C Z E Q S` | `. M O U . M O U K` | Mirrors the arrows. |
| Random | ↖ ↗ ↖ ↗ ↙ ↘ ↙ ↘ ● | `Q E Q E Z C Z C S` | `U O U O M . M . K` | Each row's arrows fall on random panels. Long notes stay where they are. |
| Sync (shared) | ↘ ↙ ↗ ↖ ↗ ↖ ↘ ↙ ● | `C Z E Q E Q C Z S` | `. M O U O U . M K` | With two players, P2 gets P1's arrows. Its icon says SYNC. |
| Couple (shared) | ↘ ↙ ↘ ↙ ↗ ↖ ↗ ↖ ● | `C Z C Z E Q E Q S` | `. M . M O U O U K` | Shows the COUPLE icon and turns off Sync. Cheat lists of the time say P2 dances P1's steps mirrored, but nothing else in this program reads it: the steps do not change. |
| Union (shared) | ↗ ↖ ↗ ↖ ↘ ↙ ↘ ↙ ● | `E Q E Q C Z C Z S` | `O U O U . M . M K` | Double only: every arrow also appears on its mirror panel of the other pad, so two people can dance a Double song together, one on each pad, for one credit. A mistake by either one counts. |
| Nothing | ↖ ↖ ↖ ↖ ↖ ↖ ↖ ↖ | `Q Q Q Q Q Q Q Q` | `U U U U U U U U` | Recognized, and does nothing. |

### Arrow skins

Eight codes change the arrows' look, for both players. They are named here after their pictures' files. Clear all goes back to the normal arrows, and so does the intro of the attract loop.

| Skin | Sequence | P1 keys | P2 keys |
|---|---|---|---|
| Snow (snowmen and snowflakes) | ↙ ↗ ↙ ↗ ↙ ↗ ↖ ● | `Z E Z E Z E Q S` | `M O M O M O U K` |
| Dung (poop) | ↙ ↗ ↙ ↗ ↙ ↗ ↗ ● | `Z E Z E Z E E S` | `M O M O M O O K` |
| Ultra (stars, moons and suns) | ↙ ↗ ↙ ↗ ↙ ↗ ↙ ● | `Z E Z E Z E Z S` | `M O M O M O M K` |
| UFO (spaceships) | ↙ ↗ ↙ ↗ ↙ ↗ ↘ ● | `Z E Z E Z E C S` | `M O M O M O . K` |
| Pine (pineapples) | ↘ ↖ ↘ ↖ ↘ ↖ ↖ ● | `C Q C Q C Q Q S` | `. U . U . U U K` |
| Jockey (faces) | ↘ ↖ ↘ ↖ ↘ ↖ ↗ ● | `C Q C Q C Q E S` | `. U . U . U O K` |
| Octo (octopuses and fish) | ↘ ↖ ↘ ↖ ↘ ↖ ↙ ● | `C Q C Q C Q Z S` | `. U . U . U M K` |
| Godori (cards of the Korean game) | ↘ ↖ ↘ ↖ ↘ ↖ ↘ ● | `C Q C Q C Q C S` | `. U . U . U . K` |

## Service menu

Press `F2` at any time to open it.

| Option | Values | Default |
|---|---|---|
| LEVEL | 1.Easy, 2.Normal, 3.Hard (how fast the life bar fills) | 2.Normal |
| STAGE BREAK | Off, 1 to 3 Stage (from which stage the life bar can run out) | Off |
| STAGE COUNT | Stage 3 + 1, Stage 2 + 1 (see [Stages](#stages-and-the-bonus-stage)) | Stage 3 + 1 |
| DEMO SOUND | Off, On (the demo's music, and the intro's on the first of every seven intros) | Off |
| SHOW HELP | Off, On (the how-to-play screen) | Off |
| COIN SETTING (in COIN OPTION) | Free, or 1 to 10 coins per credit | 5 |

The footer shows `PUMP IT UP (R4/v5.10)` and `Mar 21 2001`. The main page shows `Lock OK` and `Err`, the count of the checks of the sound board's lock; the port has no board, so they are always OK.

**DEFAULT SETTING** puts the options back to their defaults. Use **SAVE AND EXIT** to save. Settings persist after closing the game. Credits are lost when the machine is turned off, as on the original. The service menu also has I/O TEST, EEPROM TEST, SCREEN TEST and SOUND TEST.

With COIN SETTING on **FREE**, nobody needs a credit, and coins are not counted.

The original machine also lights the cabinet lamps; that is not reproduced.

## Secrets and curiosities

All of these come from the original program; the port keeps them as they were.

- **Snow.** The selection and title screens snow from October to April, by the machine's clock (here, your computer's month).
- **Hidden Extra Expert songs.** After each stage, one more song joins the end of the Extra Expert list, three in all, with Double versions.
- **Codes inside codes.** The Speed code is the end of the Random speed code, and the Vanish code is the end of the Rush code. The program checks the longer ones first, so typing them gives only the longer code.
- **The intro's music.** With DEMO SOUND on, the intro has music only the first time after the machine is turned on and every seventh time after that; the others are silent. To hear it, turn DEMO SOUND on, save, and turn the machine off and on.
- **A borrowed preview.** The preview of the Repeatorment Remix on the disc is a piece of Extra, one of the songs it mixes, not of the remix itself. The machine plays it as it is, and so does the port.
- **A chart nobody loads.** The disc has a 10-panel chart of Starian (`11_B4`), lighter than its Double, that the program never loads.
- **A mode that never came.** The Couple code lights its icon and nothing more: the program only reads it to draw the icon. Cheat lists of the time describe it as P2 dancing P1's steps mirrored, which Perfect Collection's own code for that did.
- **A favorite demo.** The demo picks one of 19 songs, and one of them is in the list twice, so it plays more often. The demo always plays the Hard steps at X2.
- **Event mode is still there.** The program keeps Event mode's scoring and rules, but the service menu sets GAME MODE back to NORMAL whenever its game options are opened, so it cannot be turned on.
- **Battle's effects.** The program still has The Collection's effects for the rival in Battle, but nothing gives them out.
- **A perfect game skips GAME OVER.** If nobody gets a GOOD, BAD or MISS in the whole game, the machine goes straight back to the attract loop. It takes **two players**, and a demo can spoil it (see below). It is what is left of the SE's ending.
- **The ending.** The program has an `ending` screen that only its developers' command line can open. It is not reproduced.
- **A keyboard for its developers.** The program also reads a PC keyboard, which the cabinet does not have: F1, F2 and F3 are TEST, SERVICE and CLEAR, F4 changes the arrow skin, F5 turns Rush on and off, F6 the Sync code with speed 2, F12 ends the song with both players perfect, Esc goes back to the attract loop and Alt+X quits. The port leaves that keyboard out.
- **Three BGAs with older numbers.** The BGAs of Pump Jump, I Will Accept You and Freestyle keep the numbers they had in the previous games inside their files (501, 506 and 308), so the program has a short list just to find those three.
- **F2's tools on the disc.** The disc keeps F2's own conversion tools and packing scripts next to the BGAs.

### Original bugs kept on purpose

These look like mistakes of the original program, not choices. Open It UP keeps them, because fixing them would give a different experience from the machine's.

| Bug | What happens | Why |
|---|---|---|
| A perfect game needs two players | Playing alone, a game with no mistakes still shows GAME OVER. | The game counts the mistakes of both sides of the pad without checking who joined, so the empty side misses all its arrows. |
| The demo spoils a perfect game | After a demo song, the next game cannot skip GAME OVER, however well it is played. | The same count includes the demo's steps, and it only goes back to zero at a GAME OVER. |
| P2's codes erase P1's typing | When player 2 enters a code, the panels player 1 was typing are forgotten; player 2's are kept. | Both players' code check clears player 1's list of panels. |
| Battle remembers the song before | When Battle is chosen after a song of another mode, both players start with their counts from that song. A player who joined late starts with a MISS for every arrow of it, so their bar is empty and they are far behind. | The program clears the players' counts before every song except in Battle after the first stage, as in The Collection, where Battle took the whole credit. In EXTRA the mode is chosen before each song, and the side of a player who has not joined misses every arrow. |
| Glows all at once | The buttons of the selection screen and the chosen title draw their three growing echoes at the same time, not one after another. | The program tests each echo with "or" where "and" was meant. |
| One flash for every column | When an arrow is hit, the second, stronger flash of its column follows the timing of the down-left column. | The program reads the down-left column's counter for every column. |

## Disclaimer

This is a fan project with no affiliation with Andamiro, F2 System or the Pump It Up rights holders. Trademarks and game content belong to their respective owners. Only use files obtained from a legal backup of your own copy.

## Thanks

The setup screens use the [Inter](https://github.com/rsms/inter) typeface, under the [SIL Open Font License](assets/fonts/OFL-Inter.txt).

To the whole Pump It Up community: to everyone who has kept the machines alive, documented the game and kept dancing for more than 25 years. This is for you. We hope you enjoy it.
