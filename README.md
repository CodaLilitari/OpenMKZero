# OpenMKZero

OpenMKZero is an in-progress Windows port of *Mortal Kombat Mythologies: Sub-Zero*. It starts with two independent static recompilations from your own US game media. The PlayStation version is the main player. The Nintendo 64 version is an experimental second player and an independent source for asset comparison.

Both use SDL3. Both have reached the first Temple encounter on recorded button input. The project has no verified full playthrough. The N64 preview is silent. No game image, movie, sound, sprite, firmware, SDK, generated translation or prebuilt game is shipped here.

| Path | Toolchain | Verified boundary |
| --- | --- | --- |
| PlayStation | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) and [a local BIOS correction](patches/psyq-bios.patch) | Startup, menu, mission, Temple, combat and damage. A separate native controller mode runs with SIO0 switched off. |
| Nintendo 64 | [r4300-recomp](https://github.com/CodaLilitari/r4300-recomp/tree/b5ad70360617b280ce93237dc0f1618785f1d3b9) | Post-boot entry, title, level loading, Temple and digital input. Native software display-list rendering and SDL3 presentation. Audio tasks explicitly skipped after the first graphics test. |

## Start an existing build

Open the work folder used during setup. The Windows build writes these launchers there.

- **Play OpenMKZero.cmd** starts the PlayStation player. It keeps the virtual card at `play/OpenMKZero.mcd`. Start here.
- **Play OpenMKZero (native pad).cmd** uses native digital input with the serial controller and card interface disabled. The timing of combat can differ. This mode leaves your usual card alone.
- **Play OpenMKZero N64 (silent).cmd** starts the N64 preview. Hold Tab to run the intro without the pacing delay.

Press Enter for Start. Use the arrow keys or a gamepad D-pad. Escape quits and F11 toggles fullscreen. The two versions have different button layouts.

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

Use Python 3.10 or newer, Git and a C11 compiler. The verified host is 64-bit Windows with Clang 20.1.8, Microsoft C build tools and SDL 3.4.2. Set `CC` to the compiler executable if necessary. All commands below start in the source root.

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
python -B tools/openmkzero.py play
```

A single-track MODE2/2352 CUE with a sibling raw BIN, the raw BIN itself or a ZIP with one matching BIN works. Only the US SLUS-00476 image is supported. Setup verifies the raw disc, boot executable and all eight overlays. The build applies the signed-length BIOS correction to an external copy of one source file. Both submodules stay at their published commits.

```powershell
# Optional, independent Nintendo 64 path
python -B tools/openmkzero.py setup --n64 'D:\media\cart.z64'
python -B tools/openmkzero.py build-n64
python -B tools/openmkzero.py play-n64
```

The N64 path accepts US Rev 0 NMYE in Z64, V64 or N64 byte order, including a ZIP containing exactly one image of the expected size. It canonicalizes byte order and verifies the full digest. Both original hashes are in [config/media.json](config/media.json). The source images are opened read-only. The PlayStation path needs no cartridge. The cartridge path needs no disc.

## Verify

```powershell
python -B -m unittest discover -s tests -v
python -B tools/openmkzero.py check
python -B tools/openmkzero.py check-gpu --driver both
python -B tools/openmkzero.py check-n64
python -B tools/openmkzero.py assets
```

The unit tests use synthetic data. The replay checks require the corresponding local builds. The GPU comparison needs both drivers or select just `direct3d12` or `vulkan`. The asset comparison requires both verified editions. The checks leave reports and images under `<work>\checks`. They start fresh and avoid your save file. The tools reject binaries that disagree with their build receipts.

The [verification notes](docs/verification.md) describe what has run and what is still experimental. The [asset comparison](docs/assets.md) records how to select sources without changing timing or collision geometry. See [the research log](docs/research.md) for Absolute Zero and prototype evidence. Project status follows [the recomp.board specification](https://recomp.fyi/spec) in [`.recomp.json`](.recomp.json).

## Attribution

This is an independent fan project. The original game and associated marks belong to their respective owners. Our code is covered by [LICENSE](LICENSE), [the attribution addendum](LICENSE-ADDENDUM.md) and [NOTICE](NOTICE). The toolkits keep their own notices. Keep the original game and everything produced from it in your private work folder.
