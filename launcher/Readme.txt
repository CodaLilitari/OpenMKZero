OpenMKZero  |  Windows x64  |  Preview 5

Extract the entire folder. Open "OpenMKZero Launcher.exe" as a normal user.
Windows 10 or 11 with .NET Framework 4.8 is recommended. The archive includes
Python, Clang for C and C++, and SDL3. Setup and play can run offline.

1. Leave Native port selected and drop your own US PlayStation disc on the
   window as a raw BIN, single-track MODE2/2352 CUE or ZIP. Setup verifies
   the image and builds the player locally. Allow a few minutes.
   Two more editions are optional. PS1 recompile is for the same disc.
   N64 recompile takes a US Z64, V64, N64 or ZIP. Pick the edition first,
   then use Build, or drop its image.
2. Click Play game, or Play preview for the N64 recompile. Enter is Start.
   On Play, choose Keyboard, select a button and press a key. If the new
   key is taken, the two assignments swap. Esc cancels the change. Restore
   defaults resets the selected layout. The launcher saves changes as you
   go. Both PlayStation players share a layout. The N64 has its own.
   In game, Escape exits and F11 toggles fullscreen. You can also connect
   a gamepad before launch.
3. Optional texture, film and sound packs are under Enhancements, for both
   PlayStation editions. Build all, then switch on just the ones you want.
   Install both images before building to let Best match compare fighter
   poses and effects. If you add the cartridge later, use Build all again.
   No games or packs are bundled.
4. The native port uses the turn button by default. Press 1 (L2) to turn.
   Choose Auto turn to let Sub-Zero turn when you hold back. Use the arrows
   to move, A/Z to punch, S/X to kick, Q to use items, E to block and
   3 to run. In-game Options lets you start at any level or pick a duel.
   Motion follows your display up to 240 Hz, locks to 60 or 30 fps, or
   shows the original console picture. Skip films goes straight to the menu.
   The 4K preset selects D3D12, 9x, fullscreen, edge refinement, true color
   and expanded 16:9 during gameplay. Return to Original 4:3 if a scene
   looks wrong. The recompile's Native pad option disables memory cards.
5. Nintendo 64 plays stereo sound from the cartridge. The opening starts
   quietly. Press Enter at the title. Hold Tab for muted fast-forward.
   The optional (silent) shortcut skips sound tasks for comparison.

The native port completed two full unassisted playthroughs on Medium.
Both controller replays started at New Game and cleared all eight levels
without a death or continue. One took the standard exit. The other defeated
giant Shinnok and played the bonus footage. Both returned to the title.
Preview 5 fixes a missed landing on a rising platform in Fire.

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
The native check plays twelve shorter routes across all eight levels.
To replay the complete bonus route, open PowerShell in this folder and run
& ".\OpenMKZero CLI.cmd" mcp --playthrough
Allow several minutes. The test runs without a game window.
For the comparison viewer, build the optional PS1 recompile from the same
disc. Run All three packs, then click Compare to see and hear the
differences. Re-run this check after changing packs or upgrading.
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
