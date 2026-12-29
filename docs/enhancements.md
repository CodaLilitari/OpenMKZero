# Picture and sound

Open **Enhancements** in the Windows launcher and choose **Best match** or **Disc only** for textures and sound. **Build all** verifies and reuses good caches. Each **Rebuild** button regenerates just that pack. Turn on the switches you want, return to **Play** and launch the native port or the PS1 recompile. The packs are the same for both. All enhancements start off. Changes take effect the next time you run the game. The cartridge preview stays independent.

[![Three installed packs on the Enhancements page](screenshots/enhancements.png)](screenshots/enhancements.png)

## Display

| Control | Behavior |
| --- | --- |
| Original 4:3 | Default projection and framing. Use this for comparisons and if a later scene shows a seam. |
| Widescreen 16:9 | Shows more space at both sides. The native port draws the neighboring rooms for it and keeps the gauges at the edges, and the game does not notice. The PS1 recompile widens the 3D projection, and a game-specific HUD pass corrects the health bar. Its projection arithmetic can affect the virtual clock. Both return to 4:3 for pure 2D screens and movies. |
| Internal scale | The 320×240 game view at 4× is 1280×960 in 4:3. Wide 6× and 9× generate 2560×1440 and 3840×2160 readbacks. The final window fits the chosen aspect on your display. |
| 4K preset | Fullscreen Direct3D 12, 9×, true color, nearest texture sampling, wide projection and edge refinement. This button leaves the pack switches and controller mode alone. |
| Edge refinement | The GPU looks for high-contrast corners across both axes and blends those pixels. A separate bounded contrast step brings out lower-contrast detail. This last pass skips pure 2D screens and movies and protects the upper-left HUD area. |
| Motion, Turning, Skip films | Options of the native port. See [its notes](port.md#play-it). |
| Color, Native pad | Options of the PS1 recompile. Native pad replaces the digital controller service and turns off SIO0. **This disables the memory card.** Leave it off for normal play. |

The 4K preset was tested with an RTX 5070 Ti. The [validation runs](verification.md#windows-preview-1-release-checks) used offscreen GPU readback and a separate Windows fullscreen test. They establish internal output size, virtual timing and image comparisons on that machine. Monitor refresh, frame pacing and performance during a complete game have separate test requirements.

## What the recipes build

The [recipe settings](../recipes/us-v1.json), [offline filtering code](../recipes/filters.c) and [pack builder](../tools/packs.py) use the verified US disc. The N64 cartridge can supply matching fighter poses and one-shot sounds. It is optional. The launcher never downloads replacement media, model weights or commercial plugins.

**Textures.** The builder reads 4,716 single-part type 5 pose records from the PlayStation banks and tests scenery tile and palette combinations across 12 level sheets. It builds a compressed file with 13,108 candidate keys for this edition. A key includes size, bit depth and every original color word, including transparency information. Some candidates may never appear during play. The GPU uploads a replacement only on a matching key. Unknown or unsupported tiles use the original.

With both images installed, two normalized palettes must match, the pose must have the same dimensions and placement, and transparent coverage must agree. A candidate must increase distinct dictionary blocks, reduce the measured block-grid artifact score by more than 2% and stay within eight mean channel levels of the disc image. Under these tests 258 poses use the cartridge, represented by 516 keys across two palettes. These thresholds are conservative heuristics. **Disc only** is available for subjective comparisons. The [live pose test](assets.md) checks two of these substitutions in the first room.

Stage tiles and the shared hero bank are enlarged 4×. Other poses use 2×. The filter interpolates along edges, limits overshoot and excludes transparent black from color interpolation. The original pose geometry still controls placement. The local source report records each cartridge decision.

**Cinematics.** The builder reads 20,406 frame headers from 28 PlayStation STR files. The pack contains sector ranges, dimensions and per-clip cleaning thresholds. At playback, the display path uses those profiles to reduce small compression seams, blends a small part of the previous picture only when pixels agree and rejects large changes at cuts. A clamped cubic reconstruction produces 960×720 from 320×240 or 768×720 from 256×240. The player presents both at 4:3. The existing MDEC decoder, frame order and XA audio remain in charge of time. Repeated display frames reuse the previous result.

[![Cinematic replay at frame 3540](screenshots/cinema.png)](screenshots/cinema.png)

**Voices and effects.** WMD metadata gives the recording lengths in 21 LCD banks. There are 487 unique recordings after removing duplicate entries and end padding. The recipe leaves 59 looped cues on the original path. It reconstructs the other 428 with a four-phase, 160-tap Blackman-windowed sinc filter. Peak protection only attenuates when an interpolated value would overflow. The 176,400 Hz intermediate is four times the nominal 44,100 Hz SPU reference. The game still controls pitch and produces a 44,100 Hz stereo mix. Oversampling improves interpolation between samples. It cannot recover lost high-frequency content. Music banks and XA streams are excluded.

**Best match** also compares 34 explicitly mapped cartridge cues with the disc. On the verified US pair it selects 24, retaining 404 from the disc. This uses additional source samples beyond what oversampling alone can provide. The [selection report](sound-sources.md) details the checks on timing, similarity, level and high-frequency energy.

## Compare the results

1. Build the three packs. Choose a graphics driver and scale on **Play**. Use **Test lab → All three packs → Run**. It always compares both states, even when the pack switches are off.
2. Click **Compare** to open the last verified report in your default browser. The file is self-contained and works offline. Drag across a picture to compare, double-click a detail to zoom or use Home and End on the divider. **Fighter poses** compares two actual uploads to disc originals. With a paired texture pack, both sides get the same 4× filter to isolate the source choice.
3. Open **Sounds**. Listen to six one-shot pairs from the Temple banks. With a paired sound pack there are three more from later banks. These are controlled mono voice tests. The separate stereo test reports the results for the full Temple replay.
4. Keep `checks/enhanced/compare.html` private. It embeds pictures and effects from your media. The launcher checks the file and its pack references before opening it. Rerun the test if the installed packs change.

## Design references

The [OpenMKSF launcher](https://github.com/CodaLilitari/OpenMKSF/tree/859d34d7197b045639b17ed6e5f26eb08f771450/launcher) informed offline setup, source verification and testing. [OpenMKGold's HD packs](https://github.com/CodaLilitari/OpenMKGold/blob/coda/native-game/docs/hd-packs.md) informed the independent switches, local pack generation and playback-time cinematic filtering. Earlier low-resolution cinematic restoration experiments informed the cut and motion checks. This implementation uses the PlayStation clocks, original palette masks and title-specific sound tables.

## Use the terminal

```powershell
python -B tools/openmkzero.py packs all
python -B tools/openmkzero.py packs textures --source psx
python -B tools/openmkzero.py packs textures --source auto
python -B tools/openmkzero.py packs sounds --source psx
python -B tools/openmkzero.py packs sounds --source auto
python -B tools/openmkzero.py play --packs textures,sounds -- --res-scale 6 --widescreen
python -B tools/openmkzero.py play --packs all --edges --fullscreen -- --renderer gpu --gpu-driver direct3d12 --res-scale 9 --widescreen --true-color
python -B tools/openmkzero.py check-packs --driver both --scale 9
```

Pass `--force` to `packs` to regenerate valid files too. The launcher checks the selected files against the local receipt before starting the game. If the recipe changes, build the packs again. Previously built generations remain under `assets/packs` in the private work folder. A paired set uses roughly 436 MiB. Allow at least 800 MiB free before rebuilding textures. Move old generations aside only after checking which directories the three JSON pointers reference.
