# Verified scope

The native port comes first here. It is compared with the PS1 recompile, which has tests of its own below. The N64 recompile provides a second rendition of the same scenes and a separate test of its compiler. Use [the commands in the README](../README.md) to regenerate all results. Captures, logs and binaries remain external.

## The native port

### Unassisted playthrough

On 1 January 2027, the Windows native checker completed two full unassisted playthroughs on **Medium**. Each started at New Game and cleared all eight levels with both spare lives and the continue intact. One took the standard exit. The [`unassisted`](../checks/routes/unassisted.txt) route defeated giant Shinnok and returned to the title after the credits and bonus films. Preview 5 includes the Fire fix used in both runs.

Practice used separate checkpoints to work out the route. The verification session started fresh over MCP stdio, with `place=new`, `safe=false`, `films=true` and no memory card. After the opening Start presses the client sent only ordinary controller input, including the manual Turn button. It declined each save prompt. There were no restores, memory edits, level starts, passwords, automatic turns or health overrides. The native test clock and short loading times make the run repeatable. This was an accelerated headless test.

The server saved exactly the controller file it was asked to play, including all 2,342 button holds and the neutral time to frame 216,288. The 3,237 gameplay observations over MCP and a separate replay with 71,227 native health readings agreed on the low point of 109 out of 166. The native log first recorded it in Fire at frame 90,463. Sub-Zero reached the final gate at full health. The test captured 205 pictures directly from the game. Captures, including disc footage, stay in the private test library.

| Frame | Check |
| ---: | --- |
| 2,101 | Temple, first room, full health and zero experience |
| 20,961 / 37,586 / 55,056 | Wind, Earth and Water |
| 81,066 / 86,229 | Fire and the landing on moving floor 16 |
| 104,196 / 128,376 | Prison and Bridge |
| 148,904 / 151,800 | Four Vitality potions after the hidden detour, then the Fortress |
| 186,912 / 189,736 | Sareena intervenes against Quan Chi, then Sub-Zero takes Shinnok's amulet |
| 190,112–190,940 | Five blasts and four refills take the giant from 498 health through 398, 298, 198 and 98 to zero |
| 191,358 / 191,608 | The portal closes and the game selects the bonus ending |
| 201,008 / 208,908 / 216,288 | Credits, bonus footage and the Start menu |

For the **standard ending**, follow the same inputs up to frame 190,112. Hold `l2` for 6 frames, then `right+r2` for 81 frames. Release all buttons and wait through frame 207,603. The portal closed at 190,199 with the giant still on 498 health. The bonus flag stayed off and the game returned to the title. After the films, [`show_ending`](../port/levels.cpp) clears the counters and calls [`lose_life`](../port/lives.cpp) to show Game Over and return to the menu. This accounts for the brief `no credit left` state after the credits.

On Linux the standalone native checker and the original PlayStation program running in the comparison tool agreed on all **1,727,123 process turns** for the bonus route and **1,721,929** for the standard exit. The last image matched its reference in both cases. The two routes share their first 2,300 button holds and 1,718,756 process turns. The digests below identify the bonus route, including the 2,123 turns after the last periodic checkpoint.

| SHA-256 | Digest |
| --- | --- |
| Button file, LF line endings | `73cb50f74fe1acca17e8ef6f74d79267d14d138e8e32534f7781e2a11327beae` |
| Entire process trace | `c9fd9e2b40b098d20dccd88791555293c16725bad3e1cb5f093be2fc7bb2d36e` |

The Windows MCP replay produced the same states and PNG hashes at all 22 checkpoints with Clang 20.1.8 and with the kit's Clang 23.1.8. All 79 synthetic tests passed with the SDL3 SDK installed. The twelve shorter Windows routes matched all 885,554 recorded turns.

The full Windows `screen` replay with a wide view and Linux `console` replay both matched the bonus route's turn digest. Their final title images differed only at the two spinning dragons beside Start. A separate 92-frame Windows title check found all nine poses in both modes. The same images appeared four input frames earlier in `screen` mode, consistent with the [two presentation paths](../port/picture.cpp). This headless menu check does not measure physical input latency.

The first practice comparison diverged at frame 86,229. On floor 16 the game combines moving-floor type `0x77` with edge and ceiling flags to make `0x8877`. The native collision check compared the entire value, lost the floor's upward motion and caught Sub-Zero on the edge. Reading the low byte restores the landing. The [short regression](../checks/routes/fire_platform.txt) starts at Fire 5/3 and reproduces the missed landing on the old build at frame 1,658, turn index 23,827. The corrected run agrees with the original for all 24,334 turns. The four intermediate marks alone would have missed this difference.

Two issues affected inspection over MCP. Reading an unaligned list of blade indices in Earth interrupted an earlier attempt. The reader now requests aligned words and selects the requested bytes. On the Bridge, one spike zone also changes the drawing order. The inspector now checks the trap list even when that event is present. A separate check of the loaded Bridge found all ten spike zones and three crushers in range of their respective coordinates. Both fixes have synthetic tests.

### Earlier native checks

The US disc, Linux and Clang 18 unless a line says otherwise. [The port's notes](port.md#how-it-is-checked) explain the commands. A turn is one process's share of one picture, and the game's memory is compared after each of them.

| Check | Result |
| --- | --- |
| Routines | 1,663 of 1,663 are native, for 675,340 bytes of the original's code. Another 533 on the disc are not needed: 445 have no caller, and the rest are parts of other routines or belong to the driver's and the system's own start. |
| Recorded routes | All 130 routes in `checks/routes` agree to the end with the finished player: 6,267,460 turns. They lead through every level, against every opponent, and through menus, passwords, saving and films. |
| From level to level | One of these routes, `whole`, goes through the end of every level in a single run: from the Temple's scroll past the gods of wind, water and fire, out of the Prison and over the Bridge to Quan Chi, Shinnok, the gate and the title. Changes to the memory move Sub-Zero from place to place and weaken his opponents, and nobody can kill him. 163,578 turns. With the films between the levels it was 185,569 turns and 19 minutes. |
| `check-native` | All eleven routes, including `whole`, matched through the last turn in both modes on Windows x64 with Clang 20.1.8. Each run checked 861,220 process turns, including 26,220 beyond the last 5,000-turn checkpoints. |
| Random walks | 232 walks with random input through all 56 stages a game can begin at: 13,936,408 turns. Five earlier ones showed mistakes in the port. Those are mended, and the five walks agree now. The last 56 ran after that without a difference. On some walks the original stops by itself. |
| Sound and video memory | `whole` with all films, ten more routes and the opening films: every sample of the mix is the same as the original's, 40 minutes in all, and so is the video memory at the end |
| Saving | A route beats the god of wind, saves, quits, loads the game and goes on. Both versions leave byte-identical memory cards. |
| Single routines | 25.5 million trials of 1,503 routines with numbers taken from the original's own comparisons. In 22.3 million of them both versions came to an end that could be compared. The last two rounds, 8.8 million trials, found nothing that can come about in play. Five routines never got through in a trial. |
| Reach | 94.2% of the original's instructions have run in a comparison: 302,467 of 321,124 in the routines the port replaces. Much of the rest cannot run in play. |
| The player's own picture | Looked at in all levels, in 4:3 and wide, with menus, pause and saving. It does not change the game: see `check-native`. In 29 scenes the middle of the wide picture was laid over the 4:3 one. Only the gauges differ, as they should. In 1,676 wide pictures from 87 routes a program looked for holes in the skies and found none. |
| Exact corners | The first 1,000 vertical blanks of 127 routes, in the wide view: all 105.5 million triangles got the port's exact corners. `port_window` counts them, too. |
| Pictures in between | 340 stretches of eight vertical blanks on 118 routes with 240 pictures a second, a third of them wide. A program looked for spots that differ from the picture before and the one after although those two are alike. Whatever stood out was looked at. What is left is natural: something turns back at that moment, moves fast, or changes to the next picture of its animation. |
| Without a graphics card | The CPU renderer shows the port's own pictures, too, in the old 4:3 shape. Only looked at, and only on Linux |
| Packs | Textures, films and sounds of the packs are found and used. Edge refinement works. |
| Test MCP | Its smoke test passes for all three players on Linux and for the port with the Windows kit under Wine. There `port_window` also ran a route in a window and measured its pictures, on a software renderer. |
| Extra menus | All 17 duels were won once by script and returned to the list. A level was started from the list. |
| Windows under Wine 9 | The kit's own Python and compiler (Clang 23.1.8) built the port in 34 seconds. That build passed `check-native` on all eleven routes. With a window and Vulkan it drew the same frame as on Linux, dot for dot. |
| A Windows PC | Windows 11, Core i9-12900K, GeForce RTX 5070 Ti, 3840×2160 at 120 Hz. The kit built the port in 62 seconds, `check-native` passed on all eleven routes, and so did the port's part of the MCP smoke test. Direct3D 12 and Vulkan drew the same last picture of a route at 3×, 6× and 9×, dot for dot. |
| By hand on that PC | Started from the launcher and played with the keyboard, in a window and full screen, at 60 and then at 120 pictures a second: through the menus, into the first two rooms, a few blows exchanged with the first guard, pause |

### Replay regression checks

Run these from the checkout against a separate work folder with a verified US PlayStation image and a native build.

```powershell
if (-not $env:OPENMKZERO_WORK) { $env:OPENMKZERO_WORK = Join-Path $HOME 'OpenMKZero-work' }
python -B -m unittest discover -s tests
python -B tools/openmkzero.py check-native
python -B tools/openmkzero.py check-native --pictures console
python -B tools/openmkzero.py check-native fire_platform
python -B tools/openmkzero.py check-native unassisted
python -B tools/openmkzero.py check-native unassisted --pictures console
python -B tools/openmkzero.py mcp --playthrough
python -B tests/reserve_buttons.py --work $env:OPENMKZERO_WORK
python -B tools/port.py compare --alone temple_2 water_4 crowded_7
```

- The screen and console runs compare the entire trace and turn count against the original. The 5,000-turn checkpoints narrow down where a mismatch began. Changing an input near the end of `temple_2` left the count at 39,269 and every checkpoint intact. The first difference was at turn index 38,991. The full check rejected it.
- The Water Temple test queues Turn while the first 60 process slots are occupied. It checks that a reserve slot consumes the request exactly once.
- A comparison requires a fresh report, the requested frame count and complete records. A failed retry must leave the cumulative coverage intact. The standalone comparison verified 143,621 turns across the three routes on Windows and Linux. Rebuilding the checker alone preserved the validated Windows player and SDL3 library.
- The launcher test saves a binding, swaps two keys, switches between layouts and restores defaults. The SDL test sends key presses and releases through the event queue. These checks do not exercise a physical keyboard or gamepad.

### In step with the screen

Measured on the same PC with `port_window`: real windows, normal speed, 3× to 9× in 4K. A picture is in time if the graphics card has finished it before the refresh it was made for.

| Pictures [in step with the screen](port.md#in-step-with-the-screen) | Runs | Not in time |
| --- | --- | ---: |
| `--pictures screen`, so 120 a second | Eighteen of 20 to 40 seconds: Direct3D 12 and Vulkan, in a window and full screen. One is of the films, which stay at 60. | 286 of 52,873 |
| `--pictures 60` and `30` | One of each, at 9× | 0 of 1,798 |

Thirteen of these runs had at most two late pictures. The other five had 11, 19, 55, 64 and 129. That differs from run to run and not with the driver: the fight with the god of fire had 129, 11 and 2 with Vulkan and 64 with Direct3D 12. In that last run the graphics card was done within 4 ms every time, so it was the game that came late, probably because other programs kept the PC busy. The 55 came with a standstill of a second. The graphics card needed about a millisecond for a picture, at 9×, too. The sound's queue ran dry once or not at all in every run but the one with the standstill.

When pictures are handed over as soon as they are ready, as with `--pictures console`, 149 of 3,597 stayed for another number of refreshes than the two they should. Nobody has measured the time from a button to the screen.

What all of this does not show:

- **A real-time playthrough by a person.** The [full input replay](#unassisted-playthrough) checks the native game headlessly. The older `whole` route uses assists.
- **Other computers.** One PC with one screen was tried. Screens with 60, 144 or 240 Hz or a variable rate were not, and neither were weaker graphics cards.
- **A physical controller, or sound by ear.**
- **The original's own mistakes.** The port keeps them. On some random walks that put Sub-Zero outside his stage, the original stops with a bad memory access, and the comparison ends there. It can also stop when all 60 places for processes are taken. For that one the finished player [has more places](port.md#additions-stay-out-of-the-game).

The random walks and the hunt found eleven mistakes of the port that no recorded route had shown. A gate in Earth shut two frames late, a sweep did not hurt the stone giant, and the player crashed when an opponent ducked while the ice was still forming. All eleven are mended.

## PlayStation recompile

The US boot program enters at `0x80090e70`. The disc supplies the initial stack `0x801fff00`. The recompiler reports 2,309 candidate functions and 153,291 instructions. Eight level overlays share `0x80130ff8`. Their hashes in [media.json](../config/media.json) identify the versions used. Counts include heuristic discoveries. They do not measure the percentage of a native port.

The local [PSY-Q patch](../patches/psyq-bios.patch) corrects the BIOS A0 memory fills. One startup call hands the BIOS a KSEG0 value where a signed length is expected. Treating it as a positive count lets it run through mapped memory. A(28h) and A(2Bh) now reject a null destination or nonpositive signed length. See [psx-spx BIOS memory functions](https://psx-spx.consoledev.net/kernelbios/). The fix has a small synthetic regression test for both entries, guard bytes, return values and a normal fill. The local patched toolkit suite ran 279 tests, with 7 skips and no failures. The build applies only the runtime hunk to an external file and checks its complete SHA-256.

[The task bridge](../src/tasks.c) maintains host stacks across guest context transfers. The translated scheduler still owns its register state. [The pad bridge](../src/pad.c) optionally replaces two digital TAP calls with native libpad. This is the first device that can be turned off. Passing `--option pad=native --disable-device sio0` disables the reference serial device. The ordinary player keeps the serial device for the memory card.

### Input and output checks

[The button route](../checks/temple.txt) runs from boot. Each test starts with a fresh process. It uses Start, Right and Triangle. No scene jumps, game-state writes or save states are used. The continuous tests require the expected budget stop, frame, cycle count and PPM digest in [temple.json](../checks/temple.json). The PS1 runner returns 6 when it reaches the requested budget. That return code alone never passes a check.

| Mode | Frames | Virtual cycles | Observed boundary |
| --- | ---: | ---: | --- |
| Reference, no card | 5,020 | 2,842,470,285 | Equal CPU and SDL3 software output |
| Reference, new card | 5,020 | 2,842,470,279 | Separate SDL3 pin, temporary formatted blank 128 KiB card |
| Native digital pad | 5,020 | 2,842,470,271 | Equal CPU and SDL3 software output, 5,020 native refreshes, SIO0 off |
| SDL3 GPU at 4× | 3,650 | 2,066,722,832 | Direct3D 12 and Vulkan produced the same 1280×960 PPM |

The reference reported 7,794 sectors read, 185,100 MDEC macroblocks decoded and 3,701,120 samples mixed. The software checks use dummy SDL drivers. These counters establish activity. Listening quality, a real display, physical controls and game save/load are separate tests.

The stepped checks stop at the title (2,630), mission (3,320), Temple (3,650), encounter (4,400) and damage (4,810). Both pad modes agree through the encounter. At the damage checkpoint their outputs differ, so each has its own pin. The fresh-card run differs from the no-card reference at the continuous endpoint as well. Keep these modes separate when investigating game timing.

At frame 3,650 the test compares the first 18,856 bytes of Temple code with live RAM and checks the digital pad packet for Right held. It also compares the entire resident Sub-Zero file against the disc at physical offset `0x13ff20`. See `checks/temple/result.json` and `checks/temple-native/result.json` under the work folder.

The optional hardware check requests a specific GPU driver. It verifies the renderer line, dimensions and full RGB output with a fixed route. Vulkan uses SDL's offscreen video driver here. The driver warns about an unavailable headless surface extension. The GPU rendered to an offscreen target and returned a complete matching frame. This check does not exercise a window swapchain. See `checks/gpu/direct3d12.json` and `checks/gpu/vulkan.json`.

### Widescreen, edge refinement and local packs

The 4:3 GPU comparison above uses original textures. The separate `check-packs` command starts fresh for each API, scene and setting. It verifies the renderer, timing, image dimensions, GPU upload status, HUD, [two live sprite and palette matches](assets.md) and actual sound hits. It also checks that edge refinement changes the scene while preserving a HUD crop and leaving the cinematic unchanged.

The Windows RTX 5070 Ti run returned these identical PNG hashes on Direct3D 12 and Vulkan at 9×. They are observations for this host. Other GPUs can have different rasterization behavior.

| Scene | Settings | Output | SHA-256 of PNG |
| --- | --- | --- | --- |
| Temple | Original assets, widescreen | 3840×2160 | `9d1a205f32477bf35f1eefaf984d12193538cd751fe23ad107e3639cc30a5d7f` |
| Temple | All packs, both source editions | 3840×2160 | `d0ea23f7fe2a5042423308429c1890334bb6b3595ea1d04ce575e9a135f41f90` |
| Temple | All packs and edge refinement | 3840×2160 | `0fc4f3fb579e273612f46324da48cfd0de97aaacbba0a59b60b92ab13d32b90d` |
| Temple movie | Original | 320×240 | `6bd986d3142963c81e34734c3d45659e8ac00b9b17ed9b5a448805af70db3a06` |
| Temple movie | Restored, edge switch off or on | 960×720 | `8d94c5fbd185f7e0ba14917819ebc1ccacd7fb155764e901c5d6bdfa22525763` |

The [opening movie route](../checks/cinema.txt) stops at 3,540 frames and 2,004,436,567 cycles. The enhanced pass reconstructed 483 distinct pictures and retained 2,224 repeated display submissions. At Temple frame 3,650, the renderer had uploaded 60 distinct replacements with zero failures and adjusted 122 HUD frames. The 5,020-frame fight sample recorded 136 uploads with zero failures and 25 one-shot sound replacements.

Widening the GTE projection can change arithmetic seen by the game. The wide route ends at 2,066,722,835 cycles at frame 3,650 and 2,842,470,266 cycles at 5,020. Compare only runs with the same aspect and controller mode. The 16:9 preset can expose missing background geometry beyond the original frame. Use 4:3 for the reference.

The separate audio comparison runs in 4:3 without a card. Both mixes produced 3,701,120 stereo frames at 44.1 kHz, with 456 voices keyed on. Of those frames 367,434 changed. The enhanced mix peaked at 15,609 in signed 16-bit units with no clipping. Timing remained at 2,842,470,285 cycles. The test discards both temporary WAVs.

### Cartridge sound comparisons

Preview 2 adds a [cartridge comparison](sound-sources.md) to the PlayStation sound recipe. A controlled probe loads each original VAG into the same SPU implementation used by the player. It checks the dry voice before stereo panning and reverb. Only the event scheduler and interrupt line are stubbed.

```powershell
python -B tests/sound_smoke.py --work E:\OpenMKZero-work
```

Supply an external library with both US images. The test builds two disposable packs without modifying the active pointers. The report at `checks/sound-smoke.json` covers these cases.

| Test | Observed |
| --- | --- |
| Disc and paired inventory | 428 WAVs each, identical names and lengths, 404 byte-identical, 24 changed |
| Baseline cases | All 428 at pitch 2002 |
| Additional cases | All 24 selected cues at pitches 1024 and 4096 |
| Voice runs | 476 each for stock, Disc only and Best match, 1,428 total |
| Paired playback | Only the intended 72 cases changed relative to the disc pack, peak magnitude 27,660 |
| Timing | Original hardware voice samples remained identical. ENDX and the replacement envelope ended at the predicted frame for every test. |

The 25 live hits in the Temple replay above come from disc sounds. The 24 cartridge substitutions come from later banks. The probe verifies lookup, output and voice timing for those sounds independently of the game. It does not establish that later rooms or encounters work.

The private comparison page uses independent dry probes. Six examples use observed Temple cue IDs and pitch values. Three additional pairs use a fixed pitch for cartridge comparisons when available. They keep their own test envelope and matched listening levels. The page never embeds the full game mix. The separate `psx_audio` MCP call produced the same Temple measurements and left a paused session at frame 3,650 and cycle 2,066,722,832.

## Nintendo 64 recompile

[The cartridge map](../config/n64-us.json) covers a resident image and eight interchangeable programs, in slots 127 through 134. Together the generator reports 202,973 distinct word locations across nine address maps, 36,492 basic blocks and 186 unresolved indirect jump sites. Some instructions have multiple meanings across different banks. Detection can include data or miss code. Unknown execution stops instead of switching to an interpreter.

The [host](../n64/bringup.c) starts at the post-boot handoff at `0x80000400`. It checks an actual guest clear of 2,329,200 bytes, a sentinel at the end, stack `0x802e83c0` and PC `0x80000450` after 1,746,909 steps. It coalesces pairs of idle instructions up to the next known event. It uses an approximate count and device timing model. No boot firmware is included.

| Check | Graphics tasks | Input | Result |
| --- | ---: | --- | --- |
| Boot | 1 | None | First complete display list, before the first sound task |
| Title | 900 | None | Start/Options menu and a zero-valued mix |
| Start | 900 | Start at frame 870 | First audible cue at VI field 1,790 |
| Temple | 1,330 | Three Start presses | Loaded slot 132 and rendered the room |
| Still | 1,540 | Same Start presses | Control image |
| Move | 1,540 | Start, Right and face buttons | Different position and frame from the control |
| Silent | 1,540 | Movement replay with `--silent` | Original movement image and Preview 3 timing |
| Combat | 2,100 | [Extended encounter](../checks/n64-combat.txt) | First opponent visible, 4,001 sound tasks completed |
| SDL3 | 1,540 | Movement replay | Same image and stereo mix as headless, RGB555 readback and 2,880 buffers submitted |

The Temple run observes a 19,536-byte transfer from ROM offset `0x000ca510` to physical `0x002ece30` at VI field 2,555. A bank becomes executable only after its full contents agree with the cartridge. A later overlapping write through cartridge DMA retires the mapping. The test also checks the entire character file in RDRAM at `0x001b3330`.

The toolkit has a software Fast3D-family subset with approximate lighting, blending, coverage, depth, clipping and texture sampling. See [the runtime contract](../r4300-recomp/docs/runtime.md). It is possible to reach a scene with incorrect rendering. Screenshots need inspection alongside hashes.

[The reference pins](../checks/n64.json) cover CPU steps, graphics tasks, sound tasks, mix metrics, slot and framebuffer. Fresh results go to `checks/n64/result.json`. The hidden SDL3 window reads every RGB channel back at 1:1, with comparison at the guest framebuffer's five bits per channel.

### Cartridge sound

The development player runs each type 2 task with the [bounded RSP interpreter](../r4300-recomp/docs/runtime.md#cartridge-audio). The cartridge supplies the signal-processor program and sample data. The guest receives the remaining length of the active audio transfer and can queue one more. That feedback lets it vary buffer size to maintain the nominal 22,048 Hz output. SDL3 converts big-endian stereo to the playback device format. With no working device the live player reports a warning and continues. The bounded SDL test fails on an output error.

Run `python -B tools/openmkzero.py check-n64` for the following comparisons. The tests write metrics and checksums without exporting audio.

- With no input through frame 900, all 573,568 stereo frames were zero. Pressing Start produced 3,510 nonzero frames at the same duration. In a separate check, the [independent VADPCM decoder](../tools/soundbank.py) and the RSP agreed on all 103 successive 16-sample blocks of the first non-looping cue, bank entry 536. The comparison used SP data memory before resampling at fields 1,790 through 1,798.
- At frame 1,540 the movement and standing routes have different pictures and the same sound. The movement run executes 2,881 audio tasks, sends 2,880 buffers and leaves one queued at the stop. The mix contains 1,058,624 stereo frames, 446,366 nonzero, with an absolute peak of 6,319. FNV-1a covers every byte of the interleaved 16-bit stream before SDL conversion.
- The five original framebuffer hashes are unchanged. Relative to Preview 3, the CPU step changes are 0 at boot, +2 at title, −1,169 at Temple, +9,075 standing and +9,074 moving. The explicit silent replay retains the old 4,943,852,052-step movement result and skips exactly 2,881 tasks.
- The combat replay produced 1,470,208 stereo frames with a peak of 7,732. A separate control continued the standing route to frame 2,100. It had the same duration, a peak of 6,325 and a different checksum. The first differing waveform transfer occurred at field 3,133.

Separate paced Windows tests used SDL's WASAPI output and measured postmix callbacks before zeroing their output. All 938 measured blocks from fields 2,600 through 3,163 contained a stereo signal. The time between first and last buffer submissions was 47.980 seconds against 47.983 seconds of guest time.

An instrumented live run injected SDL keyboard events through frame 2,100. Holding Tab cleared the queue. The first nonzero callback followed release by about 72 ms. All 2,805 measured blocks from field 2,600 to the end carried distinct left and right samples. With an unavailable audio driver the live player warned once and continued to a scripted Escape. The automated suite uses dummy drivers and checks submission and readback. These tests do not establish speaker quality or a sample-perfect match to original hardware. Later levels, other audio programs and a full playthrough remain unverified.

A fresh build with the Preview 3 kit's LLVM-MinGW 23.1.8 and SDL 3.4.2 matched the Clang 20.1.8 development results at Start and in combat. The combat window passed RGB555 readback and accepted 4,000 audio buffers. Both tests compiled the updated sources. The published Preview 3 archive itself contains the older silent player.

## Windows Preview 1 release checks

The [published kit](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.1) passed a fresh installation from two user-supplied ZIPs with system Python and Clang absent from the search path. The launcher handlers built both editions, created all three packs, saved the MCP configuration and ran its smoke test. The extracted launcher executable rendered all four test views. The three populated views from the controls test matched the documentation PNGs byte for byte.

In a separate library, the [front-end commands](../frontends/windows.json) installed a CUE with its raw BIN and a Z64 without a file dialog. Both repeated installs, readiness checks and replay commands passed. The PS1 player created its 128 KiB card at the declared location. This does not verify saving or loading progress in the game.

After release, a Windows test ran SDL's `windows` video driver on a separate, inactive test desktop. The player created a borderless window covering that desktop's 1280×720 display. It rendered the Temple at **3840×2160 internally**, using the 4K preset, all three enhancements, unthrottled input replay and no card. Both drivers issued additional edge-filter draws through the window presentation path. The hashes below are from the game's internal readback, before monitor scaling.

| Texture source | Direct3D 12 and Vulkan matching PNG SHA-256 at frame 3,650 |
| --- | --- |
| PlayStation disc only | `eb486ddeddc1f012d67862dee8a92b61a02bd5ec2a93b2fa4afe67205305934d` |
| Disc and matched cartridge poses | `0fc4f3fb579e273612f46324da48cfd0de97aaacbba0a59b60b92ab13d32b90d` |

The source build and the installed Windows kit produced the same two-edition result with both graphics drivers. Each of those four runs recorded 60 replacement uploads, zero failed uploads and 122 HUD frames. Physical 4K output, controller hardware, refresh pacing and sustained frame rates remain untested.

## Windows Preview 2 release checks

The [Windows kit](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.2) and the complete source ZIP were built from [ae11b7b](https://github.com/CodaLilitari/OpenMKZero/commit/ae11b7b93b61369b444b1197d506e84b03f8c910). Both archives and the checksum file were downloaded anonymously after publication and matched the local release. The [source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.2/OpenMKZero-v0.1.0-preview.2-source.zip) passed all 32 synthetic tests.

The [extended launcher check](release.md#build-and-exercise) used a fresh library with no system Python or C compiler on the search path. It installed the PlayStation ZIP, built and checked all packs, then installed the cartridge ZIP and repeated the checks. The sound selector changed from 24 cartridge cues to zero and back to 24 while keeping the paired textures. The launcher wrote the local MCP configuration and passed the stdio smoke test. The three populated launcher views were byte-identical to the documentation PNGs.

Both private reports passed all five tabs, comparison controls and single-clip playback tests at 1340×920 and 580×820. The game ran at 4× in those tests. Six listening pairs were identical between the two reports. The paired report gained three later sound examples. The disc-only fighter output matched the disc side of the paired comparison. The original Temple and movie frames matched across reports. Only the enhanced Temple images changed with the texture source. The separate 9× development report matched the nine paired listening examples byte for byte.

The [Windows front-end profile](../frontends/windows.json) installed the disc through its CUE sheet and the big-endian cartridge into a separate library with spaces in its path. Both editions passed initial setup, repeat setup, readiness checks and input replays. An 80-frame PlayStation boot created a 131,072-byte memory card in the test library. The next reference replay left its SHA-256 unchanged. Saving and loading gameplay progress still need a separate test.

### Normal-speed fullscreen replay

The [5,020-frame input sequence](../checks/temple.txt) was also run without `--unthrottled` on an RTX 5070 Ti. The source-built Windows player used the 4K settings, all three paired packs, SDL's Windows video driver and a dummy audio output. Each borderless window covered an inactive 1280×720 test desktop. The last image came from the **3840×2160 internal target**.

| Driver | End-to-end elapsed | Emulated duration | Texture uploads | Edge draws |
| --- | ---: | ---: | ---: | ---: |
| Direct3D 12 | 84.824 s | 83.927 s | 136 | 1,637 |
| Vulkan | 84.738 s | 83.927 s | 136 | 1,637 |

Both runs reached 2,842,470,266 cycles, 807 HUD frames, 25 sound replacements and zero failed texture uploads. The final PNG SHA-256 was `6cf8817ea530744a9cefa73345a890afffa7f2b63c15e76b4dbf8bae90f5f620` for both. Elapsed time includes startup, capture and shutdown. These individual observations do not measure per-frame latency, physical monitor scanout, speaker quality or sustained performance in later rooms.

## Native port review

On 30 December 2026 the native Linux checker with Clang 21 matched the recorded Windows reference for all 130 scripts in console mode. The scripts covered 740,221 frames and 6,267,460 process turns. Each run had to reach the requested frame with the same trace length and complete SHA-256 digest. All four resulting memory cards matched. Of the 130 scripts, 125 use health protection or other state changes.

- All eleven pinned routes matched in both display modes on Windows and Linux. A deliberately changed input near the end of the Temple route passed the old intermediate checkpoints and diverged after 38,991 turns. The full digest caught it. Invalid retries failed without reusing earlier comparisons.
- In the Water stage a turn at frame 780 went through using the reserve process slots. The standalone comparison preserved the verified window player and SDL3. Windowed MCP checks used disposable cards, including blank and full cards.
- On Windows the launcher built all three players from a clean library, tested both pack combinations and returned to Play. The keyboard editor received simulated presses for all 16 disc bindings and 14 cartridge bindings. At 30 fps all nine default and rebound input pairs matched in their traces and final images. At display rate two top-edge pixels varied in a running scene even between runs with identical original keys. The process traces still matched.
- The [unassisted playthrough](#unassisted-playthrough) followed this review. Physical controller testing remains open.

## Windows Preview 5 release checks

We built [Preview 5](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.5) from [e6f4963](https://github.com/CodaLilitari/OpenMKZero/commit/e6f496366aff98612b81b0fc3d36f20459c85b95). All 79 tests passed in the checkout and again from the complete source ZIP. We downloaded both public ZIPs and the [checksum file](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.5/OpenMKZero-v0.1.0-preview.5-SHA256SUMS.txt) without signing in. Each matched the local file byte for byte.

The kit’s build log counts 1,705 native routines and zero placeholders. The [symbol table](../symbols/us.tsv) identifies 1,607 game routines, 56 sound routines and 42 library functions. The coverage figure of 1,663 above counts game and sound routines.

A clean install of the Windows kit repeated [both unassisted playthroughs](#unassisted-playthrough). The standard route used the alternate exit inputs documented above. The bonus route used the bundled button file.

| Native ending | Local MCP replay | Complete trace against the original PlayStation program |
| --- | --- | --- |
| Standard | All 3,585 states, the start image and 18 captures matched the recording | 1,721,929 turns matched in console mode |
| Bonus | All 22 checkpoints and their images matched the recording | 1,727,123 turns matched in widescreen with screen-rate pictures |

These were accelerated tests. The following shorter checks include separate level starts and assisted fixtures.

- **Install and upgrade.** The [front-end profile](https://github.com/CodaLilitari/OpenMKZero/blob/main/frontends/windows.json) built all three players offline and launched the correct editions. A copy of a Preview 4 library needed only a native rebuild. Its Wind save, settings and three packs stayed byte-identical after both disc players started.
- **Native port.** All twelve shorter routes matched 885,554 turns in each picture mode tested, screen and console. The Turn input reached the game once at frame 780 during the wave in Water.
- **Presentation.** Direct3D 12 and Vulkan each reproduced all eight [gameplay and film images](../README.md#graphics-comparisons) pixel for pixel, including the 4K Bridge. The launcher passed keyboard remapping, conflict handling, preference and pack-source checks. Best match chose 24 of 428 cues from the cartridge.
- **Optional players.** Both PS1 controller paths matched their own headless and SDL3 images at frame 5,020. The N64 replay reached combat at frame 2,100. Its movement replay matched video and stereo data at frame 1,540 and submitted 2,880 buffers to the dummy audio driver. All three players passed the MCP smoke test.

## Windows Preview 4 release checks

We built the [Windows kit and complete source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.4) from [59471af](https://github.com/CodaLilitari/OpenMKZero/commit/59471afc8447cef93aca64cc52325ef52fc6326d). All 63 tests passed from the extracted source. Both archives and the [checksum file](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.4/OpenMKZero-v0.1.0-preview.4-SHA256SUMS.txt) matched their public downloads byte for byte. We checked the Windows ZIP against the committed files and the three pinned dependencies. The kit built all three players offline with system Python and Clang off the search path.

### Fresh install and upgrade

The launcher installed the native port first, added the PS1 reference player, built all three packs from the disc alone, then installed the cartridge and repeated the comparisons. **Best match** selected 24 of 428 sound cues from the cartridge. Switching to **Disc only** brought that count to zero. The test switched back, checked the local MCP connection and returned to Play. The Play, Enhancements and Test lab captures with the 4K preset matched the documentation outside the version label.

We also upgraded a disposable Preview 3 library. Preview 4 recognized both images, requested fresh builds and kept the original packs. A card with one Wind-stage save matched byte for byte before and after rebuilding all three players and starting both disc players. The Vulkan, 6×, widescreen and edge settings carried over. The old comparison was unavailable until a new run completed.

### Player checks

The [Windows front-end profile](https://github.com/CodaLilitari/OpenMKZero/blob/main/frontends/windows.json) installed a single-track CUE and a Z64 in a separate library. Its three launch commands selected the intended players. The verification runs left the shared 128 KiB test card unchanged.

| Check | Result |
| --- | --- |
| Native port | All 11 pinned routes matched in both screen and console modes. Each mode covered 98,461 frames and 861,220 process turns, through the last turn of each route. The reserve-slot test delivered one Turn input at frame 780 in Water. |
| Native rendering | Direct3D 12 reproduced the RGB pixels of all eight [gameplay and film captures](../README.md#graphics-comparisons). Vulkan also reproduced the 3840 × 2160 Bridge capture. |
| PS1 reference | The two controller paths each reached frame 5,020 with matching headless and SDL3 images within that path. The reference run also passed its fresh-card check. |
| Pack comparison | The optional PS1 player gave the same pixels with Direct3D 12 and Vulkan in all six comparisons. The Temple frames were 3840 × 2160. The film frames were 320 × 240 and 960 × 720. Sound tests recorded 25 replacements in 3,701,120 sample frames. |
| N64 | The cartridge replay reached combat at frame 2,100. At frame 1,540 the SDL3 and headless movement runs agreed on the image and stereo data. SDL accepted all 2,880 buffers through the dummy audio driver. |
| Local MCP | Native start, step, look and stop passed. PS1 start, state, step, capture and stop passed. Both cartridge smoke calls passed. |

These Preview 4 checks include assisted routes. The [unassisted playthrough](#unassisted-playthrough) used the later source build. Physical controller behavior and listening quality remain unverified.

## Windows Preview 3 release checks

The [Windows kit and complete source ZIP](https://github.com/CodaLilitari/OpenMKZero/releases/tag/v0.1.0-preview.3) were built from [d233278](https://github.com/CodaLilitari/OpenMKZero/commit/d233278fc59151cfccb65ec698ab34c1dacd6b0e). Anonymous downloads of both archives and the [checksum file](https://github.com/CodaLilitari/OpenMKZero/releases/download/v0.1.0-preview.3/OpenMKZero-v0.1.0-preview.3-SHA256SUMS.txt) matched the local SHA-256 values. The complete source ZIP passed 34 synthetic tests, including a check against mismatched launcher and release versions.

### Installation and upgrades

With system Python and Clang off the search path, the extracted launcher rendered Play, Enhancements, Test lab and the Nintendo 64 page against an empty library. A fresh installation through the packaged launcher code built the PlayStation player, generated all three packs and ran the comparison. Adding the cartridge built the Nintendo 64 player. Switching the sound source to **Disc only** and back to **Best match** changed the cartridge count from 24 to zero and back to 24 out of 428 cues. The local MCP configuration and handshake passed.

The 4× reports shared six listening examples. The paired report added three, and all nine matched the 9× source build byte for byte. The enhanced disc poses matched the reference side of the paired comparison. The 9× Direct3D 12 and Vulkan runs agreed across all six image pairs, including the 3840×2160 Temple scene. The launcher invalidates comparison reports from earlier releases. **Test lab → All three packs → Run** generated a current report and re-enabled **Compare**.

### Windows front-end profile

The [Preview 3 profile](https://github.com/CodaLilitari/OpenMKZero/blob/241116e0e0a3c58d9cf674efb95ddc77fa87bee8/frontends/windows.json) installed a CUE and Z64 into a second disposable library with spaces in its path. Both editions passed repeat setup and reported ready. An 80-frame PlayStation boot created a 128 KiB card. Its SHA-256 stayed unchanged through these checks.

| Check | Result |
| --- | --- |
| PlayStation input | Reference and native pad modes each passed their own 5,020-frame checks. Headless and SDL3 software output agreed within each mode. |
| Nintendo 64 input | Boot, title, Temple, idle and movement passed. Headless and SDL3 movement output matched at frame 1,540. |
| GPU readback | Direct3D 12 and Vulkan matched the 4× reference at frame 3,650. |
| Local MCP | PlayStation start, state, step, capture and stop passed. Nintendo 64 replay and input each passed the one-frame smoke check. |

### Launcher presentation

The launcher draws the OpenMKZero name, carved Sub-Zero lettering and dragon seal in [Ice.cs](../launcher/Ice.cs). [Temple.cs](../launcher/Temple.cs) caches the background, renders the snow in the top band and leaves the controls on the stone below. The design draws on the title screens of both editions, the moonlit balcony in the [Shaolin Temples](https://www.trmk.org/games/mortal_kombat_mythologies_sub_zero/walkthrough/stage1.html), the [Wind Element](https://www.trmk.org/games/mortal_kombat_mythologies_sub_zero/walkthrough/stage2.html) and the stonework of the [Water Element](https://www.trmk.org/games/mortal_kombat_mythologies_sub_zero/walkthrough/stage4.html). The two original illustrations are embedded at build time. No network or game data is needed to draw the window.

The [GUI smoke test](../tests/LauncherSmoke.cs) uses disposable preferences. It checks snowfall across two times, settings saved before the option existed, the saved toggle, unchanged launch commands, and the size and hit areas of the controls across three window sizes. With both editions and a temporary 4K configuration, the packaged launcher code reproduced the [Play](screenshots/launcher.png), [Enhancements](screenshots/enhancements.png) and [Test lab](screenshots/test-lab.png) screenshots byte for byte.

A separate Windows session checked the animation timer during first focus, page changes, toggling snow, minimize and restore, focus changes, a busy task and hiding the window. The timer stopped while inactive and resumed with focus. Additional offscreen checks covered 75%, 100%, 125%, 175% and 200% drawing scales, wide margins, an empty library and the silent Nintendo 64 page. These are launcher checks. They do not extend gameplay coverage.

## Next evidence to collect

1. Play the native port through in real time on a Windows PC with a physical controller and Direct3D 12. [The roadmap](roadmap.md#next) has the list.
2. Extend the two live pose checks to more rooms and costumes. Keep substitutions optional and check both editions independently.
3. Compare the N64 mix with a hardware capture and check later levels for new RSP operations. Test physical gamepads separately.
