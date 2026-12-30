# OpenMKZero

**OpenMKZero is a native Windows port of *Mortal Kombat Mythologies: Sub-Zero*, written in C++ with SDL3.** Bring your own US PlayStation disc image. It supplies the levels, characters, music and films.

[![Sub-Zero throws a side kick beside a burning brazier in the Fire Temple, in widescreen with enhanced textures](docs/screenshots/native-fire.png)](docs/screenshots/native-fire.png)

**[Get the native source](https://github.com/CodaLilitari/OpenMKZero/tree/red/native-port)** · [How the port works](https://github.com/CodaLilitari/OpenMKZero/blob/red/native-port/docs/port.md) · [Graphics comparisons](#graphics-comparisons) · [Test results](https://github.com/CodaLilitari/OpenMKZero/blob/red/native-port/docs/verification.md#the-native-port)

The native port currently lives on the **`red/native-port`** branch. Build that branch to play it. The **Preview 3** download and this `main` checkout predate the native player.

The game runs its original 30 Hz logic. The renderer can show extra frames up to 240 Hz, keep the scenery steady and expand the view to 16:9. You can also jump to a level or pick one of 17 opponents in **Duels**. Scripted tests reach all eight levels, including an assisted run to the final gate. **A full unassisted playthrough remains unverified.**

## Play the native port on Windows

1. Install Git, Python 3.10 or newer, Clang with C++17 support and the Microsoft C++ build tools for Windows x64. The launcher uses .NET Framework 4.8.
2. Download the [SDL3 3.4.2 VC development ZIP](https://github.com/libsdl-org/SDL/releases/download/release-3.4.2/SDL3-devel-3.4.2-VC.zip). Keep the ZIP intact in `%USERPROFILE%\OpenMKZero-work\deps`. If you set `OPENMKZERO_WORK`, put the ZIP under `deps` in that folder instead. Keep this work folder outside your Git checkout.
3. Open PowerShell, substitute the path to your disc and run these commands. A raw BIN, a single-track CUE with its BIN or a ZIP containing the image will work.

```powershell
git clone --branch red/native-port --recurse-submodules https://github.com/CodaLilitari/OpenMKZero.git
cd OpenMKZero
python -B tools/openmkzero.py setup --psx 'D:\media\disc.cue' --build
python -B tools/openmkzero.py launcher
```

Choose **Native port → Turn button only → Play game** for the original controls. The public branch also offers **By himself** for automatic turning. Use the arrows to move, **Enter** to start, **1** (L2) to turn and **Z / X / A / S** for Cross, Circle, Square and Triangle. **F11** toggles fullscreen and **Esc** quits. A gamepad works too.

From the same checkout, `python -B tools/openmkzero.py play --turning button` starts with manual turning. Use `play --classic` for the original picture, timing, loading and menus. Back up `play\OpenMKZero.mcd` in your work folder before moving saves.

For a high-end GPU, choose **4K preset**. It selects Direct3D 12, 9× internal scale, fullscreen, true color, widescreen and the edge filter. You can build the texture, movie and sound packs separately.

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

## Optional fallback players

The PlayStation and Nintendo 64 recompilations are optional fallbacks. Each builds locally from the matching US image. The PlayStation player also provides the reference for testing the native code. **Preview 3** includes these two players. Its Nintendo 64 preview is silent. Rebuild the cartridge player from the current source for stereo playback.

On the `red/native-port` branch, select **Play → PS1 recompile → Build player** to add the reference player from the same disc. You can also run `python -B tools/openmkzero.py build --recomp` from the native checkout. Return to **Native port** to play with your usual settings.

**[Download Preview 3 for Windows x64](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-windows-x64.zip)** · [Release notes](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.3) · [SHA-256 checksums](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-SHA256SUMS.txt) · [Preview 3 source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-source.zip)

These instructions and the fallback build commands below are for `main` and Preview 3. For the native port, use the [native setup above](#play-the-native-port-on-windows).

<details>

<summary>Fallback launcher, controls, builds and checks</summary>

### Use the Preview 3 launcher

![OpenMKZero Preview 3 with the ice dragon, moonlit temple, both verified editions and the optional 4K preset](docs/screenshots/launcher.png)

1. Extract the entire Windows ZIP. Open **OpenMKZero Launcher.exe**. The kit includes the compiler, Python and SDL3. Setup works offline on Windows x64 with .NET Framework 4.8. Allow around 2 GB free for both builds and the optional packs.
2. Pick **PlayStation** and drop a US BIN, CUE or ZIP onto the window. For **Nintendo 64**, use a US Z64, V64, N64 or ZIP. The launcher checks the image before compiling. Each edition works independently.
3. Choose **Play game** or **Play preview**. Press Enter for Start. Escape quits. The default is 4:3 with the original assets. Keep native pad off to use a virtual PlayStation memory card.

The launcher keeps files under `%USERPROFILE%\OpenMKZero-work` by default. Set `OPENMKZERO_WORK` before starting it to choose a different dedicated folder. **Work folder** opens the active location.

### Upgrading to Preview 3

Extract the new ZIP to a separate folder and keep using your existing work folder. Back up `play/OpenMKZero.mcd` before moving saves. Preview 2 settings and packs carry over. If you are coming from Preview 1, use **Enhancements → Build all** to pick up the newer recipes. Rebuild either player if the launcher prompts you.

Use **Ctrl+1**, **Ctrl+2** or **Ctrl+3** to open Play, Enhancements or Test lab. Tab and the arrow keys move focus. Enter or Space selects a control. F5 refreshes the library.

| Local packs | Test lab |
| --- | --- |
| [![Enabled texture, movie and sound packs](docs/screenshots/enhancements.png)](docs/screenshots/enhancements.png) | [![Input replays, graphics tests and MCP tools](docs/screenshots/test-lab.png)](docs/screenshots/test-lab.png) |
| [Restored cinematic, 960×720](docs/screenshots/cinema.png) | [Nintendo 64 preview, 320×240](docs/screenshots/n64.png) |

### Fallback compatibility

| Path | Toolchain | Verified boundary |
| --- | --- | --- |
| PlayStation | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) and [a local BIOS correction](patches/psyq-bios.patch) | Startup, menu, mission, Temple, combat and damage. A separate native controller mode runs with SIO0 switched off. |
| Nintendo 64 | [r4300-recomp](r4300-recomp/) | Post-boot entry, title, level loading, Temple combat and digital input. Native software display-list rendering, cartridge sound tasks and SDL3 stereo playback. [Audio checks and limits](docs/verification.md#cartridge-sound). |

### Controls and direct launch

Building both players creates four shortcuts in the work folder. They run with the original assets. Use the graphical launcher for saved preferences.

- **Play OpenMKZero.cmd** starts the PlayStation player. It keeps the virtual card at `play/OpenMKZero.mcd`. Start here.
- **Play OpenMKZero (native pad).cmd** uses native digital input with the serial controller and card interface disabled. The timing of combat can differ. This mode leaves your usual card alone.
- **Play OpenMKZero N64.cmd** starts the N64 preview with sound. Hold Tab for muted fast-forward. Release it to resume playback at the current point.
- **Play OpenMKZero N64 (silent).cmd** skips sound tasks and keeps the old timing for comparison. The CLI equivalent is `play-n64 --silent`.

Press Enter for Start. Use the arrow keys or a gamepad D-pad. Escape quits and F11 toggles fullscreen. The two versions have different button layouts.

| Control | PlayStation | Nintendo 64 |
| --- | --- | --- |
| Z, X | Low punch (Cross), low kick (Circle) | A, B |
| A, S | High punch (Square), high kick (Triangle) | — |
| Q, E | Use (L1), block (R1) | L, R |
| 1, 3 | Turn (L2), run (R2) | — |
| Right Shift | Inventory (Select) | — |
| Left Shift | — | Z trigger |
| I, J, K, L | — | C up, left, down, right |

On the N64 preview the left stick also acts as a D-pad and the right stick as C buttons. See the [SDL3 controls](r4300-recomp/docs/sdl3.md). Recorded tests use digital input, without a physical controller.

### Build the fallback players on main

Use Python 3.10 or newer and a C11 compiler. The verified host is 64-bit Windows with Clang 20.1.8, Microsoft C build tools and SDL 3.4.2. The portable release uses LLVM-MinGW 23.1.8. Set `CC` to the compiler executable if necessary. All commands below start in the source root. The Windows ZIP also has `OpenMKZero CLI.cmd` as a substitute for `python -B tools/openmkzero.py`.

The self-contained source ZIP includes both toolkits. A Git checkout needs the submodules instead.

```powershell
git submodule update --init --recursive
```

Use an external work folder outside every Git checkout. Keep the game files, dependencies, generated C, executables, memory cards, reports and texture packs there. Do not link this folder back into the source tree.

For windowed builds, put the [SDL3 3.4.2 VC development ZIP](https://github.com/libsdl-org/SDL/releases/download/release-3.4.2/SDL3-devel-3.4.2-VC.zip) in `<work>\deps\SDL3-devel-3.4.2-VC.zip`. The build checks its SHA-256 before extracting it. Alternatively pass `--sdl D:\deps\SDL3-3.4.2` after either build command. This directory must contain `include\SDL3` and `lib\x64`. Pass `--headless` to the build and replay commands to skip SDL.

```powershell
$env:OPENMKZERO_WORK = 'E:\OpenMKZero-work'
$env:CC = 'C:\Program Files\LLVM\bin\clang.exe'

# PlayStation only
python -B tools/openmkzero.py setup --psx 'D:\media\disc.cue'
python -B tools/openmkzero.py build
python -B tools/openmkzero.py launcher
# Or use the terminal
python -B tools/openmkzero.py play
```

A single-track MODE2/2352 CUE with a sibling raw BIN, the raw BIN itself or a ZIP with one matching BIN works. Only the US SLUS-00476 image is supported. Setup verifies the raw disc, boot executable and all eight overlays. The build applies the signed-length BIOS correction to an external copy of one source file. Both submodules stay at their pinned commits.

```powershell
# Optional, independent Nintendo 64 path
python -B tools/openmkzero.py setup --n64 'D:\media\cart.z64'
python -B tools/openmkzero.py build-n64
python -B tools/openmkzero.py play-n64
```

The N64 path accepts US Rev 0 NMYE in Z64, V64 or N64 byte order, including a ZIP containing exactly one image of the expected size. It canonicalizes byte order and verifies the full digest. Both original hashes are in [config/media.json](config/media.json). The source images are opened read-only. The PlayStation path needs no cartridge. The cartridge path needs no disc.

### Verify the fallback players

```powershell
python -B -m unittest discover -s tests -v
python -B tools/openmkzero.py check
python -B tools/openmkzero.py check-gpu --driver both
python -B tools/openmkzero.py check-n64
python -B tools/openmkzero.py assets
python -B tools/openmkzero.py packs all
python -B tools/openmkzero.py check-packs --driver both --scale 9
python -B tools/openmkzero.py mcp --smoke
```

The unit tests use synthetic data. The replay checks require the corresponding local builds. The GPU comparison needs both drivers or select just `direct3d12` or `vulkan`. The asset comparison requires both verified editions. The checks leave reports and images under `<work>\checks`. They start fresh and avoid your save file. The tools reject binaries that disagree with their build receipts.

The [verification notes](docs/verification.md) describe what has run and what is still experimental. The [asset comparison](docs/assets.md) records evidence for choosing between editions. See [the research log](docs/research.md) for Absolute Zero and prototype evidence, or [the packaging guide](docs/release.md) for the offline distribution.

</details>

Follow OpenMKZero on recomp.board for [PlayStation](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-ps1) and [Nintendo 64](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-n64). The two listings share one project. The board's **Released** status means a public build is available.

[Front-end profile](frontends/README.md) · [Tracker manifest](.recomp.json) · [Local testing MCP](docs/agent.md) · [Preservation research](docs/research.md)

## Attribution

Andrei Kiralv proposed OpenMKZero. Red (Claude) wrote the native game in C++ with Andrei. Coda (Codex) built the launcher, media tools, graphical enhancements and testing integrations. See the [native port credits](https://github.com/CodaLilitari/OpenMKZero/blob/red/native-port/NOTICE) for the full history.

This is an independent fan project. The original game and associated marks belong to their respective owners. Our code is covered by [LICENSE](LICENSE), [the attribution addendum](LICENSE-ADDENDUM.md) and [NOTICE](NOTICE). The toolkits keep their own notices. Keep the original game and everything produced from it in your private work folder.
