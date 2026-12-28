"""Verify all disc one-shots and the paired sound recipe with both local US images.

Generates two disposable packs. Does not change launcher options or active packs.
"""
import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
import packs
from work import image, save, workspace
from audition import build_probe, check, render
from psxdisc import Disc


SELECTED = {53,250,281,282,283,284,285,286,287,289,291,292,293,294,295,297,299,300,
            301,302,303,305,309,310}


def verify(work, tmp):
    probe = build_probe(tmp)
    filters = packs.Filters(work)
    cart = image(work, "n64")
    plain, best = tmp/"disc", tmp/"best"
    with Disc(str(image(work, "psx"))) as disc:
        entries = {e.path:e for e in disc.entries() if not e.is_dir}
        meta = disc.read_file(entries["/LSDS/SUBZERO.WMD"])
        clips = {i:raw for p,e in entries.items() if p.endswith(".LCD") and "TUNZ" not in p
                 for i,raw,loop in packs.recordings(meta,disc.read_file(e)) if not loop}
        for dest, other in ((plain,None), (best,cart)):
            dest.mkdir()
            result = packs.sounds(dest,disc,entries,other,filters)
            check((result["count"],result["preserved_loops"],result["pcm_frames"]) ==
                  (428,59,14426048), "Sample inventory changed")
            check((result["compared"],result["cartridge"]) ==
                  ((34,len(SELECTED)) if other else (0,0)), "Source counts changed")
    original, mixed = (json.loads((folder/"sources.json").read_bytes()) for folder in (plain,best))
    check(original.keys() == mixed.keys() and len(clips) == len(mixed), "Disc key mismatch")
    ids = set()
    for name, row in mixed.items():
        i = row["id"]
        check(i in clips and i not in ids and original[name]["id"] == i, "Unknown cue")
        ids.add(i)
        check((row["source"] == "cartridge") == (i in SELECTED), f"Source mismatch for {i}")
        check(row["frames"] == original[name]["frames"], f"Frame count changed for {i}")
        check(((plain/name).read_bytes() != (best/name).read_bytes()) == (i in SELECTED),
              f"Unexpected audio difference for {i}")

    cases = [(i,2002,raw) for i,raw in sorted(clips.items())]
    cases.extend((i,p,clips[i]) for i in sorted(SELECTED) for p in (1024,4096))
    dry = render(probe,None,cases)
    a = render(probe,plain,cases)
    b = render(probe,best,cases)
    peak = frames = changes = 0
    for key, (hardware,sample) in dry.items():
        i, pitch = key
        check(hardware == sample == a[key][0] == b[key][0], f"Guest voice changed for {key}")
        delta = a[key][1] != b[key][1]
        check(delta == (i in SELECTED), f"Unexpected dry output for {key}")
        if delta:
            changes += 1
            peak = max(peak, max(map(abs,b[key][1])))
            frames += len(sample)
    check(changes == len(SELECTED)*3 and 0 < peak < 32767, "Missing or clipped alternate")
    return dict(cues=len(clips), selected=sorted(SELECTED), pitches=[1024,2002,4096],
                cases_per_mode=len(cases), modes=["stock","disc","best"], changed=changes,
                selected_peak=peak, selected_frames=frames, guest_equal=True, endx_equal=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work",type=Path,required=True)
    work = workspace(p.parse_args().work)
    out = work/"checks"
    out.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=out) as folder:
        report = verify(work,Path(folder))
    save(out/"sound-smoke.json",report)
    print(json.dumps(report))


if __name__ == "__main__":
    main()
