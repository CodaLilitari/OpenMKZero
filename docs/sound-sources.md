# Choosing the sound source

**Disc only** reconstructs 428 one-shot voices and effects. **Best match** starts with the same set. With both verified US images installed, it compares 34 denser cartridge candidates and selects 24. That leaves 404 WAVs identical to the disc-only build. The PlayStation player consumes this pack. The N64 player independently [runs the cartridge's audio tasks](verification.md#cartridge-sound) and needs no pack.

## What the comparison measures

A higher sample count can reflect a different pitch, padding, compression noise or a different take. The [US recipe](../recipes/us-v1.json) lists an explicit set of candidate IDs and rational alignment ratios. It never chooses an entire bank based on platform.

The PlayStation WMD table has 608 entries, including material outside the effect banks. The builder uses the LCD index and WMD length for each recording, stops at the first ADPCM end flag, deduplicates identical recordings and skips looped cues and music banks. The disc waveforms in the comparison have 28 leading silent samples. The code checks the onset before aligning the cartridge waveform.

| Disc IDs screened | Cartridge ID | Cartridge samples per disc sample |
| --- | --- | --- |
| 53 | Same | 2 |
| 281–287, 289, 291–294 | Disc ID − 10 | 11025 / 5512 |
| 250–251, 295–313 | Disc ID − 10 | 11025 / 7795 |

These ratios come from comparing waveform alignment over the cue. They describe relative sample density. The game chooses the playback pitch at run time. The comparisons use the original disc pitch timeline for both sides.

[The decoder](../tools/soundbank.py) uses the waveform's own second-order, eight-predictor codebook. It reads each nine-byte VADPCM frame as two groups of eight samples. [The offline filter](../recipes/filters.c) aligns the decoded result to the four-phase disc grid with 1,024 fractional phases and a 160-tap windowed sinc kernel.

| Test | Condition for selection |
| --- | --- |
| Timing and headroom | Within 32 disc samples of the aligned duration, silent lead-in, no full-scale source values, no predicted overflow |
| Whole waveform | Correlation at least 0.98 on disc sample phases and energy difference within 1 dB |
| Local similarity | Correlation at least 0.95 in each quarter containing more than 1% of either signal's energy |
| Extra bandwidth | Relative power at least −34 dB after a high-pass filter set 8% above the disc Nyquist frequency |
| Quiet sections | High-band power in the strongest quarter of windows exceeds the quietest quarter by at least 12 dB |

The high-pass output is used for measurement only. The tests favor extra detail that follows the cue and reject some kinds of broadband noise. They cannot guarantee a subjective improvement. The selected signal is matched to the reference energy. Short fades preserve the original onset and return to the disc tail. The sample count, pitch control and end flags remain tied to the PlayStation voice.

## Evidence from both US images

- **Selected** 53, 250, 281–287, 289, 291–295, 297, 299–303, 305, 309 and 310. The weakest accepted whole-cue correlation was 0.985312. The lowest active-quarter correlation was 0.974109.
- **Kept on disc for similarity** 251.
- **Kept on disc for bandwidth or contrast** 296, 298, 304, 306–308 and 311–313.

For a per-cue record, see `sources.json` in the active `assets/packs/sounds-…` folder. Both modes generate 14,426,048 mono samples. See the [controlled SPU and replay checks](verification.md#cartridge-sound-comparisons) for the limits of the evidence.

## Format references

The [archived MKMSZ Randomizer sound notes](https://github-wiki-see.page/m/smeagol44/MKMSZ-Randomizer/wiki/Sounds-and-Music) gave the starting offsets. The verified US cartridge has a revision 2 `SN64` bank at `0x947c80`. A 683-entry patch table padded to an even count and 740 layer records precede 598 waveform entries at `0x94c138`. Codebooks begin at `0x950490`. Waveform offsets relative to `0x9b0650` account for the contiguous data up to `0xd2da50`, exclusive. This bank lies outside the character file table.

The [VADPCM codec description](https://depp.github.io/skelly64/vadpcm/codec/) explains the residuals and predictor history. The project reads samples only from the installed local images. Its [synthetic tests](../tests/test_soundbank.py) exercise scaling, sign extension, history, saturation and candidate rejection without any game media.
