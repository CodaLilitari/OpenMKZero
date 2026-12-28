# Comparing the two editions

Run `python -B tools/openmkzero.py assets` with the same external work folder used for setup. It reads the verified US images. The outputs are `assets/comparison.json` and a compact `assets/review.tsv` under the work folder. Neither file contains pixels or extracted game data. Both store metadata. The report includes full hashes so a later decision can be tied to the exact editions.

## What matched

The PlayStation disc has 211 files. The N64 table at `0x000a5160` has 144 big-endian entries containing start, end and a flag. Slot 118 is empty and 58 entries have the flag set. Flagged payloads are left out of direct file matching.

- Three unflagged entries are byte-identical to whole disc files. They are `DINO.BIN` in slot 17 and `BRDGDEMO.BIN` and `WINDDEMO.BIN` in slots 126 and 135. Both demo files are 2,048 bytes. Their presence in the retail editions does not identify a prototype.
- The first 24 normalized 32-bit words agree for 27 character files and eight level `FLUF.BIN` files. These are candidate pairs. In addition, Sub-Zero has a shorter matching prefix and strong pose correspondence. No slot or path had multiple surviving candidates in the verified run.
- Four character files were left unpaired by this method. They are `HANGLID.BIN`, `HEADLESS.BIN`, `HOUND.BIN` and `PGRUNT5.BIN`. A missing match can reflect a different format, packing or layout. It does not establish an omission.

The matcher tests in-file pointers to a sequence, frame, part and image. It checks bounds, alignment, signed placement and duplicate geometry where the format provides it. Commands and indirect sequences it cannot recognize stay unclassified. In each edition, the scanner also identified 4,303 single-part type 5 records. Storage-order comparisons and animation-index comparisons are recorded separately.

| Subject | Disc / cartridge | Observations |
| --- | --- | --- |
| Sub-Zero | `CHARS2/MKSZ.BIN` / slot 107 | 235,144 / 285,152 bytes. First pose 44×110 on both. Of 55 comparable sequence starts, 53 have equal geometry and placement. Index 7 differs at 48×76 / 44×74 and index 13 at 100×38 / 84×28. |
| Scorpion | `CHARS2/SCORPION.BIN` / slot 121 | First pose 56×110. All 209 recognized single-part records agree in geometry and the first 32 normalized payload bytes in storage order. |
| Fire God | `CHARS/FIREGOD.BIN` / slot 5 | First pose 68×132 at (36, 4) on disc and 56×122 at (28, 0) on cartridge. Review framing and placement before choosing. |
| Monk | `CHARS2/MONK.BIN` / slot 108 | First pose 96×110. The 130 single-part records have equal geometry and normalized payload prefixes in storage order. |

The Sub-Zero pairing has independent runtime evidence. At PS1 frame 3,650 the full 235,144 bytes match live RAM. At N64 graphics task 1,330 the full 285,152 bytes match live RDRAM. The checks keep the hashes and addresses in each receipt. This establishes residency. Identifying which individual record is drawn at that instant requires a further observation.

## Choosing a source for higher resolution

The comparison labels only byte-identical files equivalent. Every other pair stays under review. File size, record order, a hash of a compressed prefix and dimensions alone cannot establish the best artwork.

For the first replacement, decode matching poses from each edition with their palettes. Check transparency, edge detail, color banding, compression, frame timing and the original attachment point. Verify the pose against a capture of the game actually displaying it. Keep a record of both hashes, the chosen edition, the transformation and the original logical dimensions. Preserve the hit boxes and ground contact.

Keep generated packs external. The PlayStation runtime already provides optional `--dump-textures` and `--texture-pack` controls for its GPU renderer. Their texture identifiers refer to runtime graphics, so confirm which tile and palette a replacement affects. The project has no selected HD pack yet. The 4× GPU check tests rendering resolution only.
