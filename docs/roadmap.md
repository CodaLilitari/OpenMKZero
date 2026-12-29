# Roadmap

The aim is the best way to play *Mythologies: Sub-Zero* on a PC: a native port that behaves like the original where it should and improves on it where the player wants that. The recompiled players stay as the reference and as options.

## Done

1. **The console's services are native.** Graphics, sound, disc, films, pads, memory cards and timers go to native code. All eight device models can be switched off.
2. **The port can be checked.** One tool compares single routines, single calls, whole runs and random walks with the original ([how](port.md#how-it-is-checked)). An [MCP server](agent.md) lets an agent play it step by step and keep what it did as a test.
3. **The whole game is native.** All 1,663 routines are written in C++. The player has no recompiled code in it.
4. **The first improvements.** As many pictures as the screen shows, up to 240 a second, exact geometry, a wide view that draws the neighboring rooms, short loading times, the turning help, the level list, the duels, and room for more to happen at once than the original can take.
5. **The launcher has three editions**, with the native port first.

## Next

These need a person at a PC.

1. Play the port from the first Temple room to the end, and note the level and place of whatever looks, sounds or feels wrong. No replay does that yet.
2. Try a physical controller, listen to the sound, and run the port on other computers. So far it has run on [one Windows PC](verification.md#in-step-with-the-screen) with a fast graphics card and a 120 Hz screen. `port_window` of the [test MCP](agent.md#the-native-port) measures how evenly the pictures come.
3. Review the `red/native-port` branch and merge it. Then make the next preview with the port in it and update the [front-end profile](../frontends/README.md) as [the release guide](release.md#the-next-preview) says.

## Later

- **Textures without bends.** Every surface is split into four before it is drawn, which hides most of the console's texture bending. A depth value for each corner in psyq-recomp's renderer would remove it.
- **An analog stick that does more than the D-pad.** Walking and running could follow how far it is pushed.
- **The rest of the comparison.** About 94% of the originals' code has run beside the port. `port.py compared --list` names the rest. Much of it cannot run at all: a flyer who drops bombs but stands in no level, for instance, or messages for the makers.
- **A round moon in the wide view.** The sky is stretched by a third to fill it, and the moon and the clouds with it.
- **Small blemishes of the original**, as options: the screen with Sub-Zero's things shows a few stray dots, and some rooms end before the wide view does.
- **The god of wind as a duel.** He needs data from his own level beside Fire's.
- **More names.** Fields that are still called by their offset (`f3ae`) get a name when somebody finds out what they are for.

## Not planned

- Rewriting the N64 version. Its recompile stays for comparison and for its sounds and poses.
- Shipping anything from the disc or the cartridge.
