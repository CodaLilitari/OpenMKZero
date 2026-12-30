# Windows front ends

The [Windows profile](windows.json) pins the download and SHA-256 for [Preview 3 for Windows x64](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.3). The [recomp.board manifest](../.recomp.json) points to this file. The kit already includes the graphical launcher. Players can follow the [setup guide](../README.md#optional-fallback-players) without this file.

Preview 3 has the two recompiled players. In the source after it, `setup --psx … --build` and `play` mean the native port. The profile changes with the release that includes it: see [the release guide](../docs/release.md#the-next-preview).

For third-party launchers, fetch [windows.json from main](https://raw.githubusercontent.com/CodaLilitari/OpenMKZero/main/frontends/windows.json). The copy in a tagged source archive can refer to the previous kit because the new checksum is recorded after publication.

## Use the profile

1. Verify the **Windows ZIP** against `sha256` and extract it intact. Use `directory` inside the extraction folder as the working directory. Resolve the first item of `command` against that directory to get the absolute executable path.
2. Pick an edition from `editions`. Append that edition's `setup` array to `command`. Replace the entire `{work}` and `{image}` arguments with absolute paths. Pass the arguments separately, without a shell or embedded quotes. Use a dedicated work folder outside Git. The executable verifies the image, compiles the selected player offline and returns zero on success. Setup can be repeated. Run one build at a time in a library.
3. Append the top-level `status` array to a fresh copy of `command` and parse stdout as JSON. The field named by `readyKey` should be `ready`. `installed` means the image is present and needs a build. The other edition can be absent.
4. Append `launch` to a fresh copy of `command` to start that edition with the original assets. Append `verify` instead to run its input replay. The N64 player in the pinned Preview 3 download is silent. Development builds support cartridge audio. The PS1 replay avoids the player's memory card.

The image hashes and sizes refer to the canonical raw BIN or big-endian Z64. A ZIP can contain one matching image. A PlayStation CUE must name a single sibling MODE2/2352 BIN. The cartridge reader also accepts byte-swapped and little-endian dumps. No separate BIOS is needed.

For example, run these from the extracted kit folder in PowerShell. Replace both paths with yours.

```powershell
$work = 'E:\Games\OpenMKZero library'
$image = 'D:\Media\Disc 1.cue'
$python = '.\app\runtime\python\python.exe'
$common = @('-X', 'utf8', '-B', 'app/tools/openmkzero.py', '--work', $work)
& $python @common setup --psx $image --build
if ($LASTEXITCODE -ne 0) { throw 'Setup failed' }
$state = & $python @common status | ConvertFrom-Json
if ($state.psx -eq 'ready') { & $python @common play }
```

The GUI uses `OPENMKZERO_WORK` for the same library. `save` and `settings` are relative to it. The CLI does not apply the GUI's visual preferences. Keep the work folder when upgrading and back up the virtual memory card. The program does not update itself.

For maintainers, this profile lives in the repository **outside** the kit it identifies. After publishing a new Windows ZIP, verify the download, update the release URL and SHA-256, and test both setup commands, status and replays from a clean folder. The release tag and its artifacts stay fixed.
