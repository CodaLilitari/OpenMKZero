# OpenMKZero

**[Download Preview 3 for Windows x64](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-windows-x64.zip)** · [Release notes](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.3) · [SHA-256 checksums](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-SHA256SUMS.txt) · [Complete source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-source.zip)

OpenMKZero is a native port of *Mortal Kombat Mythologies: Sub-Zero* for PC. The PlayStation game's 1,663 routines are rewritten in C++, and the player contains no recompiled code. **Bring your own US disc.** The launcher builds the player on your computer, and it reads everything the game shows and plays from the disc.

- **As many pictures a second as your screen shows**, from 60 to 240, geometry that does not wobble, and a widescreen view that shows more of each level
- Sub-Zero can turn around by himself, without the turn button
- **Levels** and **Duels** in the options: start anywhere, or fight one of 17 opponents
- Loading takes a moment, not seconds
- Texture, film and sound packs made from your own disc

Each of these can be switched off, and [`--classic`](docs/port.md#play-it) plays the game as it was on the console. Two recompiled players are there as options: one for the same PlayStation disc, one for the Nintendo 64 cartridge.

> **The native port is newer than the download above.** Preview 3 has the two recompiled players only. Until the next preview, [build the port from source](#build-from-source).

On the recorded test routes the port holds the same game memory as the original after every step and mixes the same sound. The routes cover every level, and one of them goes through the end of each to the last gate in a single run, helped along. **No full playthrough has been verified**, by hand or by replay. See [how it is checked](docs/port.md#how-it-is-checked), [the results](docs/verification.md#the-native-port) and [what comes next](docs/roadmap.md).

[The native port](docs/port.md) · [Roadmap](docs/roadmap.md) · [Replay results](docs/verification.md) · [Windows front-end profile](https://github.com/CodaLilitari/OpenMKZero/blob/main/frontends/README.md) · [Tracker manifest](.recomp.json)

Follow OpenMKZero on recomp.board for [PlayStation](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-ps1) and [Nintendo 64](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-n64). The two listings share one project. The board's **Released** status means a public build is available.

![The launcher with the ice dragon and the moonlit temple, the native port selected above the two recompiles, and its picture and control options](docs/screenshots/launcher.png)

## Play on Windows

1. Extract the entire Windows ZIP and open **OpenMKZero Launcher.exe**. The kit includes the compiler, Python and SDL3. Setup works offline on Windows x64 with .NET Framework 4.8. Allow around 2 GB free for all players and the optional packs. From a source checkout, run `python -B tools/openmkzero.py launcher` instead.
2. Leave **Native port** selected and drop a US PlayStation BIN, CUE or ZIP onto the window. The launcher checks the image and builds the player, which takes about a minute. **PS1 recompile** uses the same disc. **N64 recompile** takes a US Z64, V64, N64 or ZIP. You can add either of them at any time.
3. Choose **Play game**. Press Enter for Start. Escape quits. Saves go to a virtual memory card.
4. For a high-end GPU, try **4K preset**. It selects 9× rendering, widescreen gameplay, fullscreen, true color, edge refinement and Direct3D 12. Choose 6× for 2560×1440 or select Vulkan. Menus and films keep their 4:3 framing.

| Native port option | Choices |
| --- | --- |
| Motion | The game makes 30 pictures a second, and the port draws others in between. **Screen rate** draws as many as the screen shows, from 60 to 240 a second in all. **60 fps** draws one in between, and **30 fps** none. **As on PS1** shows the console's picture at the console's exact speed. |
| Turning | **By himself** turns Sub-Zero when you hold the way behind him. **Turn button only** is the original control. |
| Skip films | Goes straight to the menu and from level to level |

The launcher keeps files under `%USERPROFILE%\OpenMKZero-work` by default. Set `OPENMKZERO_WORK` before starting it to choose a different dedicated folder. **Work folder** opens the active location.

### Upgrading to Preview 3

Extract the new ZIP to a separate folder and keep using your existing work folder. Back up `play/OpenMKZero.mcd` before moving saves. The native port and the PS1 recompile use the same memory card. Preview 2 settings and packs carry over. If you are coming from Preview 1, use **Enhancements → Build all** to pick up the newer recipes. Rebuild either player if the launcher prompts you.

The **Compare** button needs a report from the current version. Once all three packs are built, choose **Test lab → All three packs → Run** to refresh it. Your comparison stays on your computer.

Use **Ctrl+1**, **Ctrl+2** or **Ctrl+3** to open Play, Enhancements or Test lab. Tab and the arrow keys move focus. Enter or Space selects a control. F5 refreshes the library.

## Optional enhancements

Open **Enhancements**, click **Build all** and switch on the packs you want. **Best match** compares fighter poses and one-shot sounds if both editions are installed. The packs work with the native port and with the PS1 recompile. The verified US pair supplies 258 cartridge poses and [24 cartridge cues](docs/sound-sources.md) for them. **Disc only** builds the whole set from PlayStation data. If you install a cartridge later, click **Build all** again. The original images remain unchanged.

| Fighters and scenery | Cinematics | Voices and effects |
| --- | --- | --- |
| 2× and 4× texture replacements, with automatic fallback for unmatched tiles | 3× reconstruction during playback, following the original video and audio clocks | 4× oversampled one-shot cues, preserving pitch control, loops and music playback |

[![PlayStation Temple scene with widescreen and all three packs at 2560 by 1440](docs/screenshots/temple.png)](docs/screenshots/temple.png)

| Local packs | Test lab |
| --- | --- |
| [![Enabled texture, movie and sound packs](docs/screenshots/enhancements.png)](docs/screenshots/enhancements.png) | [![Input replays, graphics tests and MCP tools](docs/screenshots/test-lab.png)](docs/screenshots/test-lab.png) |
| [Restored cinematic, 960×720](docs/screenshots/cinema.png) | [Nintendo 64 preview, 320×240](docs/screenshots/n64.png) |

To compare results, go to **Test lab → All three packs → Run**. After the replay, choose **Compare**. Drag the divider across the Temple, fighter poses and cinematic, or listen to matched sound pairs. This private report stays in `checks/enhanced/compare.html`. Run the check again after a pack change.

Read [how the recipes select and process material](docs/enhancements.md) or [set up the local testing MCP](docs/agent.md). No game image, asset pack, generated game code or prebuilt game is distributed.

## The recompiled players

Both were made first, and the port was written and is still checked against the PlayStation one. They translate the program from your own image to C and compile it, so their first build takes several minutes.

| Player | Made with | Verified boundary |
| --- | --- | --- |
| PS1 recompile | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) and [a local BIOS correction](patches/psyq-bios.patch) | Startup, menu, mission, Temple, combat and damage by its own replays, and the port's routes through every level. A separate native controller mode runs with SIO0 switched off. |
| N64 recompile | [r4300-recomp](r4300-recomp/) | Post-boot entry, title, level loading, Temple combat and digital input. Native software display-list rendering, cartridge sound tasks and SDL3 stereo playback. [Audio checks and limits](docs/verification.md#cartridge-sound). The Preview 3 download still has its earlier silent version. |

## Controls and direct launch

Every build leaves a shortcut in the work folder. They run with the original assets. Use the graphical launcher for saved preferences.

- **Play OpenMKZero.cmd** starts the native port.
- **Play OpenMKZero (PS1 recompile).cmd** starts the recompiled PlayStation player with the same memory card.
- **Play OpenMKZero (PS1 recompile, native pad).cmd** uses native digital input with the serial controller and card interface disabled. The timing of combat can differ. This mode leaves your usual card alone.
- **Play OpenMKZero N64.cmd** starts the N64 preview with sound. Hold Tab for muted fast-forward. Release it to resume playback at the current point.
- **Play OpenMKZero N64 (silent).cmd** skips sound tasks and keeps the old timing for comparison. The CLI equivalent is `play-n64 --silent`.

Press Enter for Start. Use the arrow keys or a gamepad D-pad. Escape quits and F11 toggles fullscreen. The two versions of the game have different button layouts.

| Control | PlayStation | Nintendo 64 |
| --- | --- | --- |
| Z, X | Cross, Circle | A, B |
| A, S | Square, Triangle | — |
| Q, E | L1, R1 | L, R |
| 1, 3 | L2, R2 | — |
| Right Shift | Select | — |
| Left Shift | — | Z trigger |
| I, J, K, L | — | C up, left, down, right |

On the N64 preview the left stick also acts as a D-pad and the right stick as C buttons. See the [SDL3 controls](r4300-recomp/docs/sdl3.md). Recorded tests use digital input, without a physical controller.

## Build from source

Use Python 3.10 or newer and Clang, which compiles the recompiled players' C11 and the port's C++17. The port uses no C++ library. The verified hosts are 64-bit Windows with Clang 20.1.8, Microsoft C build tools and SDL 3.4.2 for the recompiled players, and Linux with Clang 18 for all of them. The portable release uses LLVM-MinGW 23.1.8. Set `CC` to the compiler executable if necessary. All commands below start in the source root. The Windows ZIP also has `OpenMKZero CLI.cmd` as a substitute for `python -B tools/openmkzero.py`.

The self-contained source ZIP includes both toolkits. A Git checkout needs the submodules instead.

```powershell
git submodule update --init --recursive
```

Use an external work folder outside every Git checkout. Keep the game files, dependencies, generated C, executables, memory cards, reports and texture packs there. Do not link this folder back into the source tree.

For windowed builds, put the [SDL3 3.4.2 VC development ZIP](https://github.com/libsdl-org/SDL/releases/download/release-3.4.2/SDL3-devel-3.4.2-VC.zip) in `<work>\deps\SDL3-devel-3.4.2-VC.zip`. The build checks its SHA-256 before extracting it. Alternatively pass `--sdl D:\deps\SDL3-3.4.2` after either build command. This directory must contain `include\SDL3` and `lib\x64`. Pass `--headless` to the build and replay commands to skip SDL.

```powershell
$env:OPENMKZERO_WORK = 'E:\OpenMKZero-work'
$env:CC = 'C:\Program Files\LLVM\bin\clang.exe'

# The native port
python -B tools/openmkzero.py setup --psx 'D:\media\disc.cue'
python -B tools/openmkzero.py build
python -B tools/openmkzero.py launcher
# Or use the terminal
python -B tools/openmkzero.py play
python -B tools/openmkzero.py play --classic

# The PS1 recompile, for the same disc
python -B tools/openmkzero.py build --recomp
python -B tools/openmkzero.py play --recomp
```

A single-track MODE2/2352 CUE with a sibling raw BIN, the raw BIN itself or a ZIP with one matching BIN works. Only the US SLUS-00476 image is supported. Setup verifies the raw disc, boot executable and all eight overlays. The build applies the signed-length BIOS correction to an external copy of one source file. Both submodules stay at their pinned commits.

```powershell
# The N64 recompile, which needs no disc
python -B tools/openmkzero.py setup --n64 'D:\media\cart.z64'
python -B tools/openmkzero.py build-n64
python -B tools/openmkzero.py play-n64
```

The N64 path accepts US Rev 0 NMYE in Z64, V64 or N64 byte order, including a ZIP containing exactly one image of the expected size. It canonicalizes byte order and verifies the full digest. Both original hashes are in [config/media.json](config/media.json). The source images are opened read-only. The PlayStation path needs no cartridge. The cartridge path needs no disc.

## Verify

```powershell
python -B -m unittest discover -s tests -v
python -B tools/openmkzero.py check-native
python -B tools/openmkzero.py check
python -B tools/openmkzero.py check-gpu --driver both
python -B tools/openmkzero.py check-n64
python -B tools/openmkzero.py assets
python -B tools/openmkzero.py packs all
python -B tools/openmkzero.py check-packs --driver both --scale 9
python -B tools/openmkzero.py mcp --smoke
```

The unit tests use synthetic data. `check-native` plays eleven routes through all levels with the native port and compares the game's memory with what the original did. `check` and the GPU and pack checks use the PS1 recompile. The replay checks require the corresponding local builds. The GPU comparison needs both drivers or select just `direct3d12` or `vulkan`. The asset comparison requires both verified editions. The checks leave reports and images under `<work>\checks`. They start fresh and avoid your save file. The tools reject binaries that disagree with their build receipts.

The [verification notes](docs/verification.md) describe what has run and what is still experimental. The [asset comparison](docs/assets.md) records evidence for choosing between editions. See [the research log](docs/research.md) for Absolute Zero and prototype evidence, or [the packaging guide](docs/release.md) for the offline distribution.

## Attribution

This is an independent fan project. The original game and associated marks belong to their respective owners. Our code is covered by [LICENSE](LICENSE), [the attribution addendum](LICENSE-ADDENDUM.md) and [NOTICE](NOTICE). The toolkits keep their own notices. Keep the original game and everything produced from it in your private work folder.
