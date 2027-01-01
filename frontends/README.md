# Windows front ends

The [Windows profile](windows.json) pins one public Windows ZIP and its SHA-256. The [tracker manifest](../.recomp.json) points here for launcher integration. Players can use the [graphical launcher](../README.md#play-on-windows) directly.

Preview 4 adds the native player as the default. Use each edition’s `readyKey` to distinguish the native player (`native`), the optional PlayStation reference player (`psx`) and Nintendo 64 (`n64`). Two players use the same PlayStation image. Preview 3 has only the two fallback players and its cartridge player is silent.

For third-party launchers, fetch [windows.json from main](https://raw.githubusercontent.com/CodaLilitari/OpenMKZero/main/frontends/windows.json). The copy in a tagged source archive can refer to the previous kit because the new checksum is recorded after publication.

## Use the profile

1. Verify the **Windows ZIP** against `sha256` and extract it intact. Use `directory` inside the extraction folder as the working directory. Resolve the first item of `command` against that directory to get the absolute executable path.
2. Pick an edition from `editions`. Append that edition's `setup` array to `command`. Replace the entire `{work}` and `{image}` arguments with absolute paths. Pass the arguments separately, without a shell or embedded quotes. Use a dedicated work folder outside Git. The executable verifies the image, compiles the selected player offline and returns zero on success. Setup can be repeated. Run one build at a time in a library.
3. Append the top-level `status` array to a fresh copy of `command` and parse stdout as JSON. The field named by `readyKey` should be `ready`. `installed` means the image is present and needs a build. Other editions can be absent.
4. Append `launch` to a fresh copy of `command` to start that edition with the original assets. Append `verify` instead to run its input replay. The disc checks use private memory cards. Since Preview 4 the cartridge player supports stereo audio.

The image hashes and sizes refer to the canonical raw BIN or big-endian Z64. A ZIP can contain one matching image. A PlayStation CUE must name a single sibling MODE2/2352 BIN. The cartridge reader also accepts byte-swapped and little-endian dumps. No separate BIOS is needed.

For example, to start the native player with Preview 4, run these from the extracted kit folder in PowerShell. Replace both paths with yours.

```powershell
$work = 'E:\Games\OpenMKZero library'
$image = 'D:\Media\Disc 1.cue'
$python = '.\app\runtime\python\python.exe'
$common = @('-X', 'utf8', '-B', 'app/tools/openmkzero.py', '--work', $work)
& $python @common setup --psx $image --build
if ($LASTEXITCODE -ne 0) { throw 'Setup failed' }
$state = & $python @common status | ConvertFrom-Json
if ($state.native -eq 'ready') { & $python @common play }
```

The GUI uses `OPENMKZERO_WORK` for the same library. `save` and `settings` are relative to it. Use the graphical launcher to apply saved display settings and keyboard bindings. Keep the work folder when upgrading and back up the virtual memory card. The program does not update itself.

For maintainers, this profile lives in the repository **outside** the kit it identifies. After publishing a new Windows ZIP, verify the download, update the release URL and SHA-256, and test all setup commands, status and replays from a clean folder. The release tag and its artifacts stay fixed.
