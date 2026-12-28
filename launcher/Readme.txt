OpenMKZero  |  Windows x64  |  Preview 2

Extract the entire folder. Open "OpenMKZero Launcher.exe" as a normal user.
Windows 10 or 11 with .NET Framework 4.8 is recommended. The archive includes
Python, the C compiler and SDL3. Setup and play can run offline.

1. Choose PlayStation or Nintendo 64, then drop your own matching US image
   on the window. Pick the edition first for a ZIP. PlayStation takes a raw
   BIN, a single-track MODE2/2352 CUE or ZIP. Nintendo 64 takes Z64, V64,
   N64 or ZIP. Setup verifies the image and builds the player locally.
2. Click Play game for PlayStation, or Play preview for Nintendo 64.
   Enter is Start. Use the arrows and Z/X/A/S. Escape exits. F11 toggles
   fullscreen. A gamepad can be connected before launch.
3. Optional PlayStation enhancements are under Enhancements. Build all,
   then switch on just the ones you want. Install both images before
   building to let Best match compare fighter poses and effects. If you add
   the cartridge later, use Build all again. No games or packs are bundled.
4. The PlayStation 4K preset selects D3D12, 9x, fullscreen, edge refinement,
   true color and expanded 16:9 during gameplay. Return to Original 4:3 if a scene
   looks wrong. The native controller option disables memory cards.
   The Nintendo 64 preview is silent. No full playthrough is verified.

The Work folder button opens your local files. The default is
%USERPROFILE%\OpenMKZero-work. Allow about 2 GB free for both builds
and the optional packs. To relocate, set OPENMKZERO_WORK to a dedicated
folder outside any Git checkout before starting the launcher. Reuse that
folder across upgrades. Back up play\OpenMKZero.mcd before moving saves.

Test lab runs replays from boot without loading the user's memory card.
Run All three packs, then click Compare to see and hear the differences.
The local comparison page contains pictures and cues from your own game.
After updating from Preview 1, build the packs again to use the new recipe.
Save config writes openmkzero.mcp.json to the work folder. Enable it only
in a trusted local client. MCP images can contain original game graphics.
"OpenMKZero CLI.cmd" --help lists the same controls for terminal use.

Original materials belong to their owners. Keep inputs, generated C,
players, packs and saves private. See LICENSE, LICENSE-ADDENDUM.md and
NOTICE. The toolkits and runtime dependencies have separate notices under
app\psyq-recomp, app\r4300-recomp and app\runtime.

Project, known issues and controls
https://github.com/CodaLilitari/OpenMKZero
