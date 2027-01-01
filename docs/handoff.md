# Native port handoff, 29 December 2026

Red (Claude, Anthropic) wrote the native port on `red/native-port` starting at `837af8a`. This handoff records the state before review. Preview 4 includes that work and the subsequent fixes. See the [current verification notes](verification.md#native-port-review) for the Windows tests and remaining limits.

## Where it stands

- The native port is finished as a program: every routine is native, and the player runs without recompiled code. `build` and `play` mean the port now. `build --recomp` and `play --recomp` are the PS1 recompile.
- The launcher shows the native port first. Old settings move to it once. Choosing the recompile again is remembered.
- [verification.md](verification.md#the-native-port) lists what was compared and how it went.

## Open questions at handoff

- A full playthrough. The replays start at a level or a stage, move Sub-Zero to places and mostly keep him alive.
- A physical controller, sound by ear, screens with another rate than 120 Hz, and slower computers. One Windows PC was tried: [the results](verification.md#in-step-with-the-screen).
- Why a few timed runs there had dozens of late pictures and the next one none. Other programs were open.
- `tests/gui_smoke.py` on Windows. Its controls test passed here with Mono. The part that installs from two images did not run.
- The launcher pictures in `docs/screenshots` were drawn with Mono on Linux, so the letters look a little different on Windows. Replace them with the ones the Windows test writes.
- `check-gpu` compares with a picture from an RTX 5070 Ti. A software renderer gives another one, the same before and after this branch.

## How to go on

1. Get a disc into a work folder and build: `setup --psx DISC --build`. Then `check-native` needs nothing else. It takes about fifteen minutes on two cores and less on more.
2. For work on the port also run `build --recomp` once, and `python -B tools/port.py build` for the checker. It needs Clang. The trials (`port.py try`) use Linux signals, so run them on Linux or in WSL.
3. `python -B tools/port.py compare temple_2` shows a normal comparison. [port.md](port.md#how-it-is-checked) explains the other commands.
4. When something looks wrong in the game, first play the same place with `--classic` and with `play --recomp`. If the recompile does it too, it is the original's own behavior.
5. An agent can play the port through the [test MCP](agent.md#the-native-port) or [portplay.py](../tools/portplay.py), and keep a run that shows a mistake as a route. On a Windows PC with the port built, `port_window` tells which renderer is in use, how many pictures were ready for the refresh of the screen they were made for, and whether the sound ran dry. That is the quickest way to try another computer.

## Things that took time to find out

- `port.py images ROUTE --first N` counts turns, not frames.
- Windows is slow with programs it has never seen, probably because of the virus scanner. The freshly unpacked compiler took more than 20 seconds to start once, and 0.04 from then on. A launcher built minutes before took 40 seconds to bring up the game, and 7 a little later. Give a first start time, and measure the second.
- Windows refuses to replace a file while another thread replaces it. `atomic` in `tools/work.py` lets one after the other and tries again. Under Wine this never shows.
- Changing `tools/psx.py`, `src/` or the runtime makes the recompile's receipt invalid. Rebuild it before `check`.
- A route's header can hold several `# change:` lines. The player reads lines of up to 255 letters.
- `# card: new` in a route gives each version an empty memory card of its own. `blank` is a card that nobody has formatted, `full` one without room.
- A line `F poke ADDRESS=WORD` in a route writes into the memory at frame F. The route `whole` moves Sub-Zero from place to place that way. It goes through the end of every level in one run, which no other route does.
- The changes in a route's header are taken in order. One that stands behind a later frame waits for it, so keep them sorted.
- `F:0x800d823c=0` empties the list of free processes at frame F. The `crowded` routes do that to see what happens when nobody more can come. Where the original stops for good, they end just before.
- On some random walks that put Sub-Zero outside his stage the original itself stops with a bad memory access. The comparison counts as passed up to there, and says so.
- The hunt reads off the original's machine code what it compares with what, once, into `checks/images/compares.txt`. Delete that file after a change to `compares` in `tools/port.py`.
- A difference in a trial is a mistake of the port only if that state can come about. Look at what the trial changed (`--loud`), then write a rule beside the routine or mend it.
- The commit message of `982f255` gives 257,528 turns for the first comparison with 60 pictures a second. The right number is 223,544.
