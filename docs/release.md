# Building a release on Windows

Users of the [Windows kit](../README.md) do not need this procedure. Maintainers can rebuild it from the reviewed Git tree with initialized submodules. Only the specified toolkit commits are read. The runtime package excludes screenshots, game images, game-derived builds, reports, saved settings and asset packs. The source archive includes both toolkits, notices, tests and the reviewed documentation images listed in [the packaging script](../tools/package.py).

## Inputs

Prepare these three official ZIPs in a dedicated external folder. The [packager](../tools/package.py) validates every digest before reading the dependency files. Keep these files and all test output outside any checkout.

| Distribution | SHA-256 |
| --- | --- |
| [Python 3.13.15 Windows embeddable x64](https://www.python.org/ftp/python/3.13.15/python-3.13.15-embed-amd64.zip) | `d1f04d990aee1253d8569e8e5104e30fa9f5fa830899f14843448872d936a2cf` |
| [LLVM-MinGW 20261215 UCRT x64](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) | `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797` |
| [SDL3 3.4.2 VC](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.2) | `fd4c60400634df13a86b69432b22b32f23bccd6a2f4c6a34b42b471c65eb4fd2` |

The launcher is built with the Windows .NET Framework 4.8 C# compiler. The packager checks the SHA-256 of the original `MoonGate.png` and `Frost.png` illustrations. Both are embedded in the launcher. [The LLVM file list](../launcher/llvm-mingw-files.txt) selects the x64 tools and headers for all three players and the C filters. The native port is C++, but it needs no C++ library: beyond the C headers the list has only the three that the compiler itself asks for in C++. The offline build uses Python's embedded interpreter and a relative module path. No Git or external compiler is needed on the player's machine.

## Build and exercise

Run from a clean, committed checkout. Choose a new output directory each time. For a source ZIP without Git history, follow the regular player build instructions instead.

```powershell
python -B -m unittest discover -s tests -v
python -B tools/package.py --out E:\out\preview-4 `
  --python E:\deps\python-3.13.15-embed-amd64.zip `
  --compiler E:\deps\llvm-mingw-20261215-ucrt-x86_64.zip `
  --sdl E:\deps\SDL3-devel-3.4.2-VC.zip
```

While it assembles the kit, the packager builds the whole native port once with nothing but the packaged files. That needs no disc, takes about a minute and fails if a header or library is missing.

Extract the archived Windows kit before testing. A UI test exercises the real WinForms handlers and settings, using an external folder for screenshots. With `--kit` and both images it performs new installs, builds all packs and runs the MCP check in a disposable library. Without them it tests the controls with an existing library that has all three players and complete packs.

```powershell
python -B tests/gui_smoke.py --work E:\checks\preview-4 `
  --kit E:\out\extracted\OpenMKZero-v0.1.0-preview.4 `
  --psx E:\media\disc.bin --n64 E:\media\cart.z64 --compare
```

The `--compare` option tests the disc alone, adds the cartridge, rebuilds, checks the sound source switch and repeats the presentation test. This extended install check needs a Direct3D 12 device. The two HTML outputs under `checks/gui` embed local game assets. Keep them private. Omit the option for the shorter install check.

Use the released CLI in a separate work folder to run `check-native` and the full [replay matrix](verification.md). Review screenshots directly. Check that both release assets match the published SHA-256 file after download. Pin the verified Windows ZIP in the [front-end profile](https://github.com/CodaLilitari/OpenMKZero/blob/main/frontends/windows.json) on `main` after publication. The tag records the source used to build that ZIP.

## Publishing a preview

1. Keep the version in `config/release.json`, `launcher/Launcher.cs`, `launcher/Launcher.manifest` and the heading in `launcher/Readme.txt` in sync. Update the README, tracker notes and release links.
2. Publish the verified kit, complete source ZIP and checksum file from the same tagged commit. Download each public asset and compare its bytes with the local file.
3. Update the [front-end profile on main](https://github.com/CodaLilitari/OpenMKZero/blob/main/frontends/windows.json) with the verified Windows download and its SHA-256. Keep the tag fixed. A tagged source archive may still pin the previous kit.
4. Exercise every edition using the profile’s command arrays in a clean library. Since Preview 4, `setup --psx IMAGE --build`, `play` and `check-native` select the native player. Use `--recomp` for setup or launch of the PS1 reference player and `check --pad reference` for its replay.

## Rebuilding the optional shader

[The original HLSL](../src/presentation/edges.hlsl) and its small embedded DXIL and SPIR-V arrays are versioned together. To change it, use a SPIR-V enabled [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler/releases/tag/v1.10.2611). Preview 1 used the x64 compiler from `dxc_2026_11_26.zip` with SHA-256 `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113`. Run `python -B tools/shader.py E:\deps\dxc.exe` to regenerate the header or append `--check` to test it without writing. Recompile the player, then repeat `check-packs --driver both --scale 9`.

The patch loader checks all pinned inputs and modifies only private build copies. Keep changes to the upstream toolkits separate from the title-specific overlays.
