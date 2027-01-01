# The native port

`port/` holds the PlayStation game rewritten in C++: all 1,663 of its routines, for the main program, the sound driver and the eight levels. The native player is built from that folder, a few files in `src/` and the runtime of [psyq-recomp](../psyq-recomp). It has no recompiled code in it. The pictures, models, levels, music and text come from the player's own US disc each time it runs.

The [recompiled player](../README.md#optional-fallback-players) stays. It is the reference for every comparison below, and a second way to play.

## Play it

The launcher starts with the native port. From a terminal:

```powershell
python -B tools/openmkzero.py setup --psx 'D:\media\disc.cue' --build
python -B tools/openmkzero.py play
```

A build takes about half a minute, because there is no translation step.

| `play` option | What it does |
| --- | --- |
| `--pictures screen` (default) | The player draws the scene itself: once for each of the 30 pictures the game makes in a second, and [in between](#pictures-in-between) as often as the screen can show it, up to 240 times a second in all |
| `--pictures 60` | The same with one picture in between |
| `--pictures 30` | None in between |
| `--pictures console` | The game's own picture, with corners cut to whole dots, a moment later than the others, and at the console's exact speed |
| `--turning button` (default) | Press the turn button (L2, or 1 on the keyboard) to turn around. |
| `--turning helped` | With **Auto turn** enabled, Sub-Zero turns when you hold back for eight frames, or two while running. He still backs away from an opponent in front of him. |
| `--level 3` or `--level 3/2` | A new game begins at this level, or at a stage of it: 0 Temple, 1 Wind, 2 Water, 3 Earth, 4 Prison, 5 Fire, 8 Bridge, 9 Fortress |
| `--no-films` | Skips the films |
| `--classic` | As on the console: its own picture, only the turn button, its loading times, its menus and its 60 places for processes |

Without `--classic` the options menu has two more lines.

- **Levels** starts any level with the experience its password would give.
- **Duels** is one fight against any of 17 opponents, in the last hall of Fire. It uses a list of opponents that the game's makers left on the disc, where nothing leads to it any more. After a win the list opens again. After a defeat the fight starts over, as long as there are lives. Shinnok cannot be hurt by blows. Freeze him while he casts and take his amulet with the use button. The god of wind is missing because part of him is in his own level's code.

Everything after `--` goes to the player itself, as with the recompiled one: `-- --renderer gpu --res-scale 6 --widescreen`. In the wide view the port draws the rooms to both sides as well, keeps the gauges at the edges and leaves the menus in the middle. The sky keeps its shape and goes on at both sides. The makers never meant some places to be seen, so the scenery can end before the picture does.

The memory card is `play/OpenMKZero.mcd`, the same file the recompiled player uses.

## How it is put together

The port keeps the game's own data layout. Its structures lie in a copy of the console's memory at the addresses the original uses, and pointers between them are 32-bit addresses (`ptr<T>` in [guest.h](../port/guest.h)). That costs a little beauty and buys two things: the disc's files work as they are, and the memory of both versions can be compared byte by byte.

Every routine starts with a line that says where the original is.

```cpp
PORT(80041d78) s32 *set_script(s32 list, s16 n) {
PORT(earth, 80133334) void work_ceiling(void) {
```

[tools/port.py](../tools/port.py) reads these lines and writes the table of routines into the work folder. Routines call each other by name. Where the game stores the address of a routine, `AT(name)` gives it.

The game is a set of small processes that take turns: a fighter, a falling stone, the pause menu. Each has a stack of its own and calls `sleep(n)` to let the others go on ([process.cpp](../port/process.cpp)). In the port each process is a fiber.

| Files | Contents |
| --- | --- |
| `process`, `game`, `screen`, `buttons`, `chance` | The kernel, one turn of the game, camera, picture, buttons, random numbers |
| `files`, `unpacking`, `level_files`, `textures`, `objects`, `scripts`, `text` | Files and memory, packed pictures, video memory, objects and their animations, letters |
| `drawing`, `scenery`, `skies`, `ropes`, `effects`, `dust` | The level and what moves in it |
| `ground`, `falls`, `blows`, `reactions`, `throws`, `fighters`, `foes`, `choices` | Where one can stand, what a blow does, and what opponents decide |
| `hero`, `hero_specials`, `ice`, `things`, `finds`, `gauges`, `lives` | Sub-Zero, his ice, what he carries |
| `scorpion`, `assassins`, `sareena`, `guards`, `big_guards`, `machine`, `giants`, `stone_giant`, `stone_spirits`, `wind_god`, `water_god`, `fire_god`, `quan_chi`, `shinnok`, `shinnok_giant`, `finishing` | Opponents with moves of their own |
| `temple`, `wind`, `water`, `earth`, `prison`, `fire`, `bridge`, `fortress` | What each level adds |
| `levels`, `casting`, `menus`, `saves`, `card`, `films`, `film_codes` | Beginnings of levels, menus, saving, films |
| `sounds`, `banks`, `player`, `voices` | Sounds, tunes and the driver that plays them |
| `library` | The parts of Sony's libraries that only compute, from their documentation and measured answers |
| `picture`, `helps`, `extras`, `enhanced.h` | What the port adds to the game |
| `alone`, `routines`, `way`, `nothing` | The program without the original, options that lead a run, and what stands at an empty pointer |
| `registry`, `trials`, `trials_host` | The checker, which is never part of the player |

Graphics, sound, disc, pads and memory cards go through [src/services.c](../src/services.c) to the runtime's native versions of Sony's functions. No model of a console device runs.

### Additions stay out of the game

The game itself runs exactly as before, thirty times a second. The player's own picture is drawn from a saved copy of the game's state, and the memory is put back afterwards. The wide view is a matter of this picture alone. Only `--pictures console` widens the projection itself, as the recompile does. Before a film the screen stays dark until the first picture is there. The original can show that one coming in, as noise for five frames. The turning help presses the turn button for the player. The two extra menus only choose where a new game begins. So a run with the new picture can be compared with the original like any other, and it stays in step.

One addition can change what happens, and only where the original goes astray. The game has places for 60 processes, and in the levels of water up to 57 of them were taken in the comparisons. When none is left, nobody comes to form what an opponent is about to throw, and the original can stop with a bad memory access. The player has 60 more places, in memory the console does not have.

### Pictures in between

For a picture between two of the game's own, the player takes the game's state from both and puts everything a part of the way from one to the other: the camera, everybody, lifts, ropes and the sky.

The console knows places in whole units only. Near Sub-Zero one of them is four and a half dots wide in 4K, so a quarter of a small step would be nothing or too much. [picture.cpp](../port/picture.cpp) adds to every corner what the whole units leave out. Measured at 3× in a slow walk with 240 pictures a second: without that, the floor stood still in every fourth picture and moved by 1.05 dots in the others. Now it moves by 0.86 dots in each.

What hides what does not change before the next picture of the game. The console decides that by a rough sum, and in between two walls could change places to and fro.

### In step with the screen

The console showed 59.81 pictures a second. On a screen with 60 or 120 refreshes a second, one of them has to stay for a refresh too long every few seconds. More of them do when one takes longer to draw than the one before it. [pace.h](../src/presentation/pace.h) avoids both on Windows, which says when the screen refreshes.

- The game goes as fast as the screen if that differs by less than 1%. At 60, 120 and 240 refreshes the game and its music are 0.3% faster than on the console.
- A screen with 120, 180 or 240 refreshes shows a new picture with each of them.
- Each picture is handed over in the middle between two refreshes, or 3 ms before one where that is earlier. So a millisecond more or less does not matter. When one is late, the next one takes its place, and nothing piles up.
- The game goes on as late as possible, and only then the buttons are read.
- The queue of the sound is kept as short as the sound device allows. For that the sound is played a few hundredths of a percent faster or slower.
- Pictures in between are left out when there is no time for them. If that happens often, there are none for ten seconds, then for twenty and so on. So a slow computer keeps the game's speed.

Other screens get the console's rate or a multiple of it, evenly spaced: 60 pictures a second at 75 or 100 Hz, 120 at 144 or 165 Hz. The same goes for Linux, which does not say when the screen refreshes. `--pictures console` and `--classic` leave all of this out, and so do the recompiled players. `-- --option pace=console` leaves out only this. No comparison is affected: how fast the game runs does not change what happens in it.

### Empty pointers

The console protects no memory. Where the game follows an empty pointer, it reads or writes what lies at the start of memory and goes on, and in some corners of the game it relies on that. A native program would end there. [nothing.cpp](../port/nothing.cpp) answers such an access with the same place in the game's memory and notes it in the player's output. It knows the instructions of x86-64 only.

## How it is checked

All comparisons need the owner's disc. Reports stay in the work folder.

| Command | What it does | Needs the recompile |
| --- | --- | --- |
| `openmkzero.py check-native` | Plays twelve shorter routes across all eight levels, including the assisted `whole` and the moving floor in `fire_platform`. Each must match the recorded turn count and the digest of its entire trace in [checks/native.json](../checks/native.json). The default uses a wide view with interpolated frames. Use `--pictures console` for the original projection. | No |
| `openmkzero.py check-native unassisted` | Compares the full controller run, from boot through the bonus ending and back to the title. This longer route runs only when named. | No |
| `openmkzero.py mcp --playthrough` | Replays the same buttons over stdio with films on and a fresh New Game. Checks the first room, all eight levels, the amulet, the giant's health, the gate and the ending. [How to repeat it](agent.md#replay-the-full-game). | No |
| `openmkzero.py check-native --beside ROUTE` | The same with the original running at the same time | Yes |
| `port.py compare ROUTE` | Both versions with the same input. The memory must agree after every turn of every process. `--alone` takes the finished player instead of the checker. | Yes |
| `port.py soak LEVEL --seeds 1-9` | Compares random walks that turn up all over a level, with random difficulty, experience and things, and with every special move. It keeps those on which the versions part. | Yes |
| `port.py check ROUTE` | Runs each routine twice during a route, original and native, on the same memory | Yes |
| `port.py try FILE` | Starts single routines in saved memory images, with arguments the game uses and some of the state changed | Yes |
| `port.py try FILE --hunt 6` | The same, aimed at what no trial has reached. It reads off the original's code what each routine compares with what and puts just such numbers there, also while the routine sleeps. A trial that takes the original somewhere new is kept and changed further. | Yes |
| `port.py find ROUTE` | Halves the set of native routines until the one that makes the first difference is left | Yes |
| `port.py coverage`, `port.py compared --list` | Counts what is native, and which parts of the originals have run in a comparison | No, yes |

A comparison leaves out what the port does not have: each sleeping process's saved registers and stack, the main program's stack, and a few leftover words that nothing reads. Those are named in the source with `LEFT_OVER` and a reason.

Three things to know when a comparison differs:

- In a comparison new processes start with empty registers and stacks in both versions, so a variable the original forgot to set reads as zero. The exception is a variable the compiler kept in `$fp`: it reads as true.
- `port.py compare` names the first differing turn and lists the memory words that differ there, with the process they belong to.
- A trial can bring about what never happens in play, a fighter without an animation for instance. `--loud` lists what it changed first. A rule that keeps such trials out stands beside the routine: `LIMITS`, `TRY_WHEN`, `TRY_WITH`, `TRY_AS`.

Most mistakes of the port that were left after the recorded routes were of one kind: a value the original reads again after a pause and the port had read once, or the other way round. The walks and the hunt found them.

The [verification notes](verification.md#the-native-port) have the results and what is still untested.

## Rules for working on it

- Write a routine by what it does, not line by line. Use the structures and give things names. Name what is still unknown by its offset (`f3ae`) until its use is clear.
- Listings from decompilers and recompilers are private reading material. They stay out of the repository.
- Sony's library functions come from documentation and from measured answers, never from their code.
- Do not copy from other projects unless their license allows it here, and then credit them.
- The game's behavior changes only behind an option, and `--classic` turns every such option off.
- A process can fail to start: there are 60 places in a comparison. `spawn` gives a `ptr<proc>` that can be written through all the same. Keep it one.
- After a change run `port.py try` for the file, once with `--hunt 6`, `port.py compare` for a route that reaches it, and `openmkzero.py check-native`.
