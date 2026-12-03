# Building Open It UP: EXTRA Reimplementation

You only need this if you want to modify the game or prefer to compile it yourself. To just play, see the [README](README.md).

Download this repository and open a terminal in its folder. Then run the script for your platform. On macOS and Windows, the result is saved in a folder on your **Desktop**, and the script tells you where it went.

| Version | Command | Output |
|---|---|---|
| Web | `sh run-web.sh` | `build-web/`, served on `localhost:8000` |
| macOS | `sh run-mac.sh` | `Desktop/Open It UP EXTRA/` |
| Windows, from a PC | `run-windows.bat` | `Desktop\Open It UP EXTRA\` |
| Windows, from macOS or Linux | `sh run-windows.sh` | `Desktop/Open It UP EXTRA (Windows)/` |

Building downloads [libchdr](https://github.com/rtissera/libchdr) (BSD-3) and, on macOS and Windows, [SDL2](https://github.com/libsdl-org/SDL) (zlib) and [minimp3](https://github.com/lieff/minimp3) (CC0, to play the MP3 music), all pinned to an exact commit. The web version plays the music with the browser. The first build takes a few minutes.

Rebuilding only replaces the program, so the `Data` folder next to it is kept.

## Web

**Requirements:** [Emscripten](https://emscripten.org), CMake 3.20 or newer, Git and Python 3.10 or newer. On macOS: `brew install emscripten cmake git python`. On Windows, use WSL.

```sh
sh run-web.sh
```

The game reads its files from the browser while it runs, so it is built with Asyncify (Emscripten 3.1 or newer). The script builds the game and starts a local server. Leave it running and open <http://localhost:8000/piu.html>. Press `Ctrl+C` to stop it.

To distribute it, you need these six files from `build-web/`:

- `piu.html`, `piu.js`, `piu.wasm`
- `piu_extract.js`, `piu_extract.wasm`, `extract_worker.js`

## macOS

**Requirements:** macOS 11 or newer, Apple's command line tools (`xcode-select --install`), CMake 3.20 or newer and Git. With Homebrew: `brew install cmake git`.

```sh
sh run-mac.sh
```

The app is saved in `Desktop/Open It UP EXTRA/` and opens by itself. If a copy was already open, the script closes it first. macOS may ask for permission to use the Desktop: accept it. Build details are written to `build-mac.log`.

## Windows

The Windows version of EXTRA has not been tested on a Windows PC yet.

**From a Windows PC.** Requirements: Windows 10 or newer, [CMake](https://cmake.org/download/) 3.20 or newer, [Git](https://git-scm.com/download/win) and Visual Studio with the **Desktop development with C++** workload. Double-click `run-windows.bat` or run it in a terminal.

```bat
run-windows.bat
```

The game is saved in `Desktop\Open It UP EXTRA\` and opens by itself. Build details are written to `build-windows.log`.

**From macOS or Linux.** Requirements: CMake, Git and mingw-w64. On macOS: `brew install cmake git mingw-w64`.

```sh
sh run-windows.sh
```

The game is saved in `Desktop/Open It UP EXTRA (Windows)/`. Copy that folder to a Windows PC and open `Open It UP EXTRA.exe`. Nothing else needs to be installed.

## Packaging a release

On a Mac with all the requirements above installed, run:

```sh
sh package-release.sh
```

It builds the three versions and leaves these files in `release/`, ready to upload to a GitHub release:

- `OpenItUPEXTRA-Windows.exe`
- `OpenItUPEXTRA-macOS.zip`, with the `.app`
- `OpenItUPEXTRA-Web.zip`, with the six web files

The script stops without packing anything if a program contains the path of the account that built it.

## Tests

The tests do not need any game files.

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

## The 60 FPS limit

The game is limited to 60 frames per second because that is how it was made, and some things depend on the frames drawn. To see what happens without the limit, uncomment `#define PIU_UNLOCK_FPS` in `src/core/frame_limiter.h`. Do it at your own risk.

## Project structure

| Folder | Contents |
|---|---|
| `src/core` | Game rules, screens, the 3D BGA player and clock, independent of the platform |
| `src/render` | OpenGL drawing |
| `src/extractor` | CHD reading (the data track, in the disc's second session) and conversion of EXTRA's formats |
| `src/platform` | Web and desktop adapters |
| `assets/icons` | Game icon |
| `cmake` | Building for Windows from macOS or Linux |
| `web` | Launcher of the browser version and the extraction worker |
| `tests` | Engine tests |
| `tools` | Generates the font data of the setup screens and the icon |

## How EXTRA's files are read

All of this was read from EXTRA's own program (R4 v5.10, 21 March 2001) and checked against every file of the disc. F2 System kept The Collection's resource files, encryption and older chart format, and added its own sprite sheets, chart format, container and 3D scenes.

- **Data folder.** The data track keeps the game data in `PIU`: `AUDIO`, `BGA`, `STEP`, `TITLE` and `GAME.CFG`.
- **Music** (`AUDIO/*.AUD`) and **title pictures** (`TITLE/*.PNZ`): a 4-byte Adler-32, then the data with each byte bit-reversed and XORed with a 1 KB table, starting at the checksum. The table is read from the game program on the user's own disc (the same table as Perfect Collection's, at another address); it is not in this repository. Inside are MP3s and 640x480 PNGs. Files are named by song with two digits: `NN` the song, `DNN` its preview, `RNN` its Rush version (the song re-recorded at 1.2 times its tempo, played with a code); `01` to `03` the intro, selection and how-to-play music. `TITLE/TNN.PNZ` is the picture shown while a song loads.
- **`GAME.CFG`**: text, with `//` comments. `MODENAME <mode> n` starts a list, and each `SONG song level type` line adds a song to it (type 2: the Double version). The lists are NORMAL, HARD, XX, DOUBLE, REMIX and BATTLE.
- **Resource files** (`BGA/*.DAT`), two kinds:
  - The Collection's: a 24-byte header, with an Adler-32 checksum of the contents and of each file inside. The older BGAs (`.BGA` and `.SPR`) and the screens' sprite sheets (`.SP2`) are inside, with PNG textures.
  - F2's own container, not encrypted: a name, a count, a signature and 40-byte entries (name, offset, size). It holds the **3D BGAs**: a scene (`main.vsl`), models (`.tc`), lists of pictures for animated textures (`.ifl`) and PNG textures. The Repeatorment Remix's (`52.DAT`) are 24-bit BMPs instead, which the game reads when there is no PNG of the same name; the extractor turns them into PNGs.
- **Sprite sheets** (`.SP2`): text. Each `T` line names a piece, its texture and two rectangles, on screen and on the texture; texture coordinates are always over 256.
- **3D scenes.** `main.vsl` names up to 99 models and gives, for each frame of the song, up to three of them with their own frame. A model has materials (a color per frame, a picture or an `.ifl` list, an optional alpha picture) and objects (triangles and a matrix per frame). The camera is fixed: a 73.74° perspective from 3.2 units away, with no depth test and back faces culled. Black is transparent in pictures with no alpha.
- **Steps** (`STEP/NN_<chart>.NOT`): `N1`/`N2` Normal, `H1`/`H2` Hard and Battle, `X1`/`X2` Crazy, `XD` Crazy Double, `DB` Double, `1`/`2` Remix (1 for one player, 2 for two). Two formats: the SE's, and F2's "pump 5.0": a 16-byte header with the number of rows, 200 bytes of up to ten BPMs, their start and change times and the rows per beat, then three arrays of one 16-bit mask per row (taps, the starts of long notes and their ends), one bit per panel.

The library the extractor writes: `game.cfg`, `piu.bin`, `png/` (textures, the title pictures in `png/title/`), `spr/`, `bga/`, `f2/` (the 3D scenes and models), `charts/` and `mp3/`.
