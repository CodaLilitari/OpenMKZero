OpenMKZero  |  Windows x64  |  Preview 3

Extract the entire folder. Open "OpenMKZero Launcher.exe" as a normal user.
Windows 10 or 11 with .NET Framework 4.8 is recommended. The archive includes
Python, the C compiler and SDL3. Setup and play can run offline.

1. Leave Native port selected and drop your own US PlayStation disc on the
   window: a raw BIN, a single-track MODE2/2352 CUE or a ZIP. Setup verifies
   the image and builds the player locally. This takes about a minute.
   Two more editions are optional. PS1 recompile is for the same disc.
   N64 recompile takes a US Z64, V64, N64 or ZIP. Pick the edition first,
   then use Build, or drop its image.
2. Click Play game, or Play preview for the N64 recompile. Enter is Start.
   Use the arrows and Z/X/A/S. Escape exits. F11 toggles fullscreen. A
   gamepad can be connected before launch.
3. Optional texture, film and sound packs are under Enhancements, for both
   PlayStation editions. Build all, then switch on just the ones you want.
   Install both images before building to let Best match compare fighter
   poses and effects. If you add the cartridge later, use Build all again.
   No games or packs are bundled.
4. Options of the native port: Motion shows as many pictures as your
   screen does (up to 240 a second), 60 or 30 of them, or the console's
   own. Press 1 (L2) to turn, as on the console. Choose Auto turn to let
   Sub-Zero turn when you hold back. Skip films goes straight to the game.
   In the game, Options
   has two more lines: Levels begins at any level, and Duels is one fight
   against an opponent of your choice.
   The 4K preset selects D3D12, 9x, fullscreen, edge refinement, true color
   and expanded 16:9 during gameplay. Return to Original 4:3 if a scene
   looks wrong. The recompile's Native pad option disables memory cards.
5. Nintendo 64 plays stereo sound from the cartridge. The opening starts
   quietly. Press Enter at the title. Hold Tab for muted fast-forward.
   The optional (silent) shortcut skips sound tasks for comparison.
   No full playthrough of any edition is verified.

The two dragon seals mark the active page. Blue stones mark enabled
options. Snowfall at the upper right remembers your choice. The snow
pauses during play, builds and checks, and when you switch windows.
Ctrl+1, Ctrl+2 and Ctrl+3 open Play, Enhancements and Test lab.
Tab moves focus. Enter selects a control.

The Work folder button opens your local files. The default is
%USERPROFILE%\OpenMKZero-work. Allow about 2 GB free for all builds
and the optional packs. To relocate, set OPENMKZERO_WORK to a dedicated
folder outside any Git checkout before starting the launcher.

Upgrading? Extract the new ZIP separately and reuse your work folder.
Back up play\OpenMKZero.mcd before moving saves. The native port and the
PS1 recompile share it. Earlier settings and packs carry over, and the
launcher starts with the native port once. From Preview 1, choose
Enhancements > Build all again. Rebuild any player if prompted.

Test lab runs replays from boot without loading the user's memory card.
Native port plays parts of every level and compares the game's memory with
what the original did. It takes a few minutes.
Run All three packs after an upgrade to enable Compare for this version.
Click Compare to see and hear the differences.
The local comparison page contains pictures and cues from your own game.
Save config writes openmkzero.mcp.json to the work folder. Enable it only
in a trusted local client. MCP images can contain original game graphics.
"OpenMKZero CLI.cmd" --help lists the same controls for terminal use.

Original materials belong to their owners. Keep inputs, generated C,
players, packs and saves private. See LICENSE, LICENSE-ADDENDUM.md and
NOTICE. The toolkits and runtime dependencies have separate notices under
app\psyq-recomp, app\r4300-recomp and app\runtime.

Project, known issues and controls
https://github.com/CodaLilitari/OpenMKZero
