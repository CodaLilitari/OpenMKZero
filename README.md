# OpenMKZero

**OpenMKZero is a native Windows port of *Mortal Kombat Mythologies: Sub-Zero*, written in C++ with SDL3.** Bring your own US PlayStation disc image. It supplies the levels, characters, music and films.

[![Sub-Zero throws a side kick beside a burning brazier in the Fire Temple, in widescreen with enhanced textures](docs/screenshots/native-fire.png)](docs/screenshots/native-fire.png)

**[Download Preview 5 for Windows x64](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.5/OpenMKZero-v0.1.0-preview.5-windows-x64.zip)** · [Release notes](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.5) · [SHA-256 checksums](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.5/OpenMKZero-v0.1.0-preview.5-SHA256SUMS.txt) · [Complete source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.5/OpenMKZero-v0.1.0-preview.5-source.zip)

**The native port completed two full unassisted playthroughs, one for each ending.** Both [recorded controller runs](docs/verification.md#unassisted-playthrough) started at New Game on Medium, used the original Turn button and cleared all eight levels without losing a life or using a continue.

- **Standard ending** — Sub-Zero escaped through the gate while giant Shinnok was still standing.
- **Bonus ending** — Sub-Zero defeated giant Shinnok, then the game played the credits and bonus footage.

Both runs returned to the title screen. We played them through the local MCP test server, then replayed the inputs against the original PlayStation program. Every recorded process turn matched. Preview 5 fixes a missed landing on a rising platform in Fire that the playthrough uncovered.

[Graphics comparisons](#graphics-comparisons) · [Build from source](#build-from-source) · [How it works](docs/port.md) · [Test results](docs/verification.md#the-native-port) · [Roadmap](docs/roadmap.md)

The game runs its original 30 Hz logic. The renderer can show extra frames up to 240 Hz, keep the scenery steady and expand the view to 16:9. Start anywhere with **Levels** or pick one of 17 opponents in **Duels**.

## Play on Windows

The kit includes the launcher, Python, Clang and SDL3. You can set up and play offline. The game and enhancement packs stay on your computer.

1. Extract the entire Windows ZIP into a new folder. Open **OpenMKZero Launcher.exe**. We recommend 64-bit Windows 10 or 11 with .NET Framework 4.8.
2. Leave **Native port** selected. Drop your US PlayStation BIN, single-track CUE or ZIP on the window. The launcher verifies the image and builds the player locally. If the disc is already installed, select **Build player** when prompted.
3. Select **Play game**. Use **Enter** to start, the arrows to move, **1** (L2) to turn, and **Z / X / A / S** for Cross, Circle, Square and Triangle. **F11** toggles fullscreen. **Esc** exits.

[![The Play page with Native port and Turn button only selected, Keyboard and the 4K preset](docs/screenshots/launcher.png)](docs/screenshots/launcher.png)

### Keyboard and turning

**Turn button only** is the default on a fresh setup. Backing up keeps Sub-Zero facing the same way until you press Turn. Choose **Auto turn** if you want holding back to turn him when there’s no opponent in front of him. Your existing choice carries over.

To change any binding, open **Play → Keyboard**, select a button and press the new key. For example, choose **Turn / L2** and press **Space**. The new key replaces the old one. If another button already uses the key, the two assignments swap. **Esc** cancels a pending change. **Restore defaults** resets the selected layout.

The launcher saves changes automatically. The two PlayStation players share a layout and the Nintendo 64 player has its own. Launch through the GUI to use saved keys. Direct shortcuts use the [default keys](#controls-and-direct-launch). Gamepads and recorded inputs keep their original controls.

[![Keyboard editor showing the current key for each PlayStation controller button](docs/screenshots/keyboard.png)](docs/screenshots/keyboard.png)

| Setting | What it changes |
| --- | --- |
| Motion | **Screen rate** follows the display up to 240 Hz. **60 fps** adds one frame between each pair of original frames. **30 fps** uses the game’s original frame count. **As on PS1** uses the console’s picture and speed. |
| Turning | **Turn button only** corresponds to `--turning button`. **Auto turn** corresponds to `--turning helped`. |
| Skip films | Goes straight to the menu and skips the films between levels. |
| 4K preset | Selects Direct3D 12, 9× internal scale, fullscreen, true color, widescreen and edge filtering. |

Use **Ctrl+1**, **Ctrl+2** or **Ctrl+3** for Play, Enhancements or Test lab. Tab and the arrow keys move focus. Enter or Space activates the selected control. F5 refreshes the library.

The launcher uses `%USERPROFILE%\OpenMKZero-work` by default. Set `OPENMKZERO_WORK` before launch to use a different dedicated folder outside any checkout. Back up `play\OpenMKZero.mcd` before moving saves. Both disc players use the same memory card.

**Upgrading from an earlier preview?** Keep your work folder and back up the memory card. Extract Preview 5 separately, open its launcher and rebuild the native player from your installed disc to pick up the Fire fix. Rebuild other players when prompted. If you use the optional comparison viewer, run its check again after upgrading.

## Graphics comparisons

Each pair shows the same frame of the same replay. Open either image at full size to inspect the details.

**Wind Temple** · Widescreen reveals the pillar to the left of the lightning and more of the sky beyond the windmill. Both views use the same texture pack.

| Original 4:3 view | Expanded 16:9 view |
| --- | --- |
| [![Wind Temple with lightning at the left edge](docs/screenshots/wind-43.png)](docs/screenshots/wind-43.png) | [![The same jump platform with the extra pillar visible on the left](docs/screenshots/wind-wide.png)](docs/screenshots/wind-wide.png) |

**Water Temple** · Look at the edges of Sub-Zero’s raised leg, the brickwork and the grating. Both captures are 1280 × 720.

| Disc textures | Texture pack and edge filter |
| --- | --- |
| [![High kick in the Water Temple using disc textures](docs/screenshots/water-base.png)](docs/screenshots/water-base.png) | [![Same kick with texture replacements and edge filtering](docs/screenshots/water-hd.png)](docs/screenshots/water-hd.png) |

**Opening film** · The optional movie pack reconstructs the image at three times the original width and height. Playback follows the disc’s audio and video clocks.

| Disc frame · 320 × 240 | Movie pack · 960 × 720 |
| --- | --- |
| [![The gold seal on the book in the opening film](docs/screenshots/film-original.png)](docs/screenshots/film-original.png) | [![The same seal and light reflections with the movie pack enabled](docs/screenshots/film-enhanced.png)](docs/screenshots/film-enhanced.png) |

**The Bridge** · [Open the 3840 × 2160 capture](docs/screenshots/bridge-4k.png) to see the native renderer at 9× internal scale with widescreen, true color, the texture pack and edge filtering. The character sprites still reflect the resolution of the original artwork.

[![Sub-Zero kicks a mounted opponent against the orange sky on the Bridge](docs/screenshots/bridge-4k.png)](docs/screenshots/bridge-4k.png)

<details>
<summary>How these frames were captured</summary>

The native Windows player rendered these scenes with Direct3D 12. We saved the game output as PNGs. The gameplay shots use 3× internal scale except for the Bridge. The enhanced captures use packs built locally from the verified US media.

For the gameplay shots, start at the stage in the script’s `level` header, disable films and replay the recorded button presses with `--option clock=still`. Omit the `health` and `change` settings used by the automated checks. They change the Bridge health bar and the player’s position in Wind. For the opening film, start at boot with films enabled.

| Scene | Replay in `checks/routes` | Frame |
| --- | --- | ---: |
| Fire | `fire_4` | 956 |
| Wind | `wind_9` | 716 |
| Water | `water_2` | 970 |
| Opening film | `films` | 2,130 |
| Bridge | `bridge_9` | 764 |

</details>

## Optional enhancements

In **Enhancements**, select **Build all** and turn on the packs you want. **Disc only** works with the PlayStation image alone. If you also have the US Nintendo 64 cartridge image, **Best match** checks both editions for matching poses and sound effects. The verified pair contributes 258 cartridge poses and [24 sound cues](docs/sound-sources.md). Rebuild the packs if you add the cartridge later. The source images stay unchanged.

| Pack | What it does |
| --- | --- |
| Textures | Replaces matching fighter and scenery tiles at 2× or 4×. Unmatched tiles keep the original artwork. |
| Movies | Reconstructs film frames at 3× during playback. |
| Sounds | Oversamples one-shot effects at 4× while retaining pitch control, loops and music timing. |

The native player can use these packs as soon as you build them. The optional comparison viewer also needs the [PS1 reference player](#optional-fallback-players). Once both are ready, choose **Test lab → All three packs → Run**, then **Compare**. Drag the divider over matching frames and listen to the sound pairs. The report stays in `checks/enhanced/compare.html` in your work folder. Run the comparison again whenever you change the packs.

[How the recipes work](docs/enhancements.md) · [Comparing the two editions](docs/assets.md) · [Temple at 2560 × 1440](docs/screenshots/temple.png) · [Another film frame](docs/screenshots/cinema.png)

| Local packs | Test lab |
| --- | --- |
| [![Enabled texture, movie and sound packs](docs/screenshots/enhancements.png)](docs/screenshots/enhancements.png) | [![Input replays, graphics tests and MCP tools](docs/screenshots/test-lab.png)](docs/screenshots/test-lab.png) |
| [Restored cinematic, 960×720](docs/screenshots/cinema.png) | [Nintendo 64 preview, 320×240](docs/screenshots/n64.png) |

## Optional fallback players

The PlayStation and Nintendo 64 recompilations are optional fallbacks in the same Windows kit. The PlayStation player also provides the reference for testing the native code. For the Nintendo 64 player, choose **N64 recompile** and drop in your US Z64, V64, N64 or ZIP. It plays stereo audio from the cartridge and works without a disc.

Select **Play → PS1 recompile → Build player** to add the reference player from the same disc. You can also run `python -B tools/openmkzero.py build --recomp` from the native checkout. Return to **Native port** to play with your usual settings.

| Player | Made with | Verified boundary |
| --- | --- | --- |
| PS1 recompile | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) and [a local BIOS correction](patches/psyq-bios.patch) | Startup, menu, mission, Temple, combat and damage by its own replays, and the port's routes through every level. A separate native controller mode runs with SIO0 switched off. |
| N64 recompile | [r4300-recomp](r4300-recomp/) | Post-boot entry, title, level loading, Temple combat and digital input. Native software display-list rendering, cartridge sound tasks and SDL3 stereo playback. [Audio checks and limits](docs/verification.md#cartridge-sound). |

Follow OpenMKZero on recomp.board for [PlayStation](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-ps1) and [Nintendo 64](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-n64). The two listings share one project. The board's **Released** status means a public build is available.

[Front-end profile](frontends/README.md) · [Tracker manifest](.recomp.json) · [Local testing MCP](docs/agent.md) · [Preservation research](docs/research.md)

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
| Z, X | Low punch (Cross), low kick (Circle) | A, B |
| A, S | High punch (Square), high kick (Triangle) | — |
| Q, E | Use (L1), block (R1) | L, R |
| 1, 3 | Turn (L2), run (R2) | — |
| C, V | L3, R3 | — |
| Right Shift | Inventory (Select) | — |
| Left Shift | — | Z trigger |
| I, J, K, L | — | C up, left, down, right |

On the N64 preview the left stick also acts as a D-pad and the right stick as C buttons. See the [SDL3 controls](r4300-recomp/docs/sdl3.md). Recorded tests use digital input, without a physical controller.

## Build from source

Use Python 3.10 or newer and Clang, which compiles the recompiled players' C11 and the port's C++17. The port uses no C++ library. We tested the native window on 64-bit Windows with Clang 20.1.8, Microsoft C++ build tools and SDL 3.4.2. The Linux checker also runs under Clang 18 and 21. The portable release uses LLVM-MinGW 23.1.8. Set `CC` to the compiler executable if necessary. All commands below start in the source root.

The complete source ZIP linked above includes both toolkits. If you cloned the Git repository, initialize the pinned submodules from the source root.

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
python -B tools/openmkzero.py check-native --pictures console
python -B tools/openmkzero.py check-native unassisted
python -B tools/openmkzero.py mcp --playthrough
python -B tools/openmkzero.py check
python -B tools/openmkzero.py check-gpu --driver both
python -B tools/openmkzero.py check-n64
python -B tools/openmkzero.py assets
python -B tools/openmkzero.py packs all
python -B tools/openmkzero.py check-packs --driver both --scale 9
python -B tools/openmkzero.py mcp --smoke
```

The unit tests use synthetic data. `check-native` runs twelve shorter checks, including the Fire landing. Add `unassisted` to compare the full bonus route with the original at every recorded process turn. To replay those buttons through the local test server and verify the bonus ending, use [`mcp --playthrough`](docs/agent.md#replay-the-full-game). Each full check takes several minutes. The [verification notes](docs/verification.md#unassisted-playthrough) also describe the inputs for the standard exit.

`check` and the GPU and pack checks use the PS1 recompile. The replay checks require the corresponding local builds. The GPU comparison needs both drivers or select just `direct3d12` or `vulkan`. The asset comparison requires both verified editions. The checks leave reports and images under `<work>\checks`. They start fresh and avoid your save file. The tools reject binaries that disagree with their build receipts.

The [verification notes](docs/verification.md) describe what has run and what is still experimental. The [asset comparison](docs/assets.md) records evidence for choosing between editions. See [the research log](docs/research.md) for Absolute Zero and prototype evidence, or [the packaging guide](docs/release.md) for the offline distribution.

## Attribution

This is an independent fan project. The original game and associated marks belong to their respective owners. Our code is covered by [LICENSE](LICENSE), [the attribution addendum](LICENSE-ADDENDUM.md) and [NOTICE](NOTICE). The toolkits keep their own notices. Keep the original game and everything produced from it in your private work folder.
