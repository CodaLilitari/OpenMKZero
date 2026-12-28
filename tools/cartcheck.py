"""Verify a clean run of each N64 milestone, without loading any saved state."""
from __future__ import annotations

import json
import os
from pathlib import Path
import subprocess
import tempfile

from cartridge import directory, ready, SPEC, number
from work import MEDIA, ROOT, atomic, digest, save, sha


def validate(report, expected, frame_hash, window):
    required = dict(bootstrap=True, stop="frame", readback=window, task=1)
    required.update({k: expected[k] for k in ("frames", "steps", "slot", "audio_skipped", "audio")})
    required["audio_submitted"] = expected["audio"]["buffers"] if window else 0
    for name, value in required.items():
        if report.get(name) != value:
            raise ValueError(f"N64 {name} is {report.get(name)}, expected {value}")
    audio = report["audio"]
    if report.get("rsp") != report["frames"] + report["audio_skipped"] + audio["tasks"]:
        raise ValueError("Unaccounted RSP task")
    if audio["tasks"] != audio["buffers"] + audio["pending"] or audio["pending"] not in (0, 1):
        raise ValueError("Unaccounted N64 audio buffer")
    if frame_hash != expected["sha256_ppm"]:
        raise ValueError("N64 framebuffer mismatch " + frame_hash)


def transfer(log, cart, slot):
    _, start, end, packed = list(directory(cart))[slot]
    addr = number(SPEC["overlays"]["base"]) & 0x1fffffff
    for row in log.splitlines()[1:]:
        vi, offset, dest, size = row.split("\t")
        if not packed and (int(offset, 16), int(dest, 16), int(size)) == (start, addr, end - start):
            return dict(field=int(vi), start=start, destination=addr, size=int(size))
    raise ValueError(f"No complete load of cartridge bank {slot}")


def run_case(folder, player, cart, name, expected, window=False):
    label = name + ("-window" if window else "")
    log = folder / (label + ".tsv")
    frame = folder / (label + ".ppm")
    snapshot = folder / "temple.ram"
    args = [player, cart, str(expected["steps"] + 10000000), log,
            snapshot if name == "temple" else "-", frame, str(expected["frames"])]
    args.append("--silent" if expected["audio_skipped"] else "--audio")
    if "route" in expected:
        route = ROOT / "checks" / expected["route"]
        args.append(route)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    proc = subprocess.run(args, cwd=folder, env=env, capture_output=True, timeout=240)
    if proc.returncode or not frame.exists() or not log.exists():
        raise RuntimeError(f"N64 {label} stopped with {proc.returncode}: "
                           + (proc.stderr + proc.stdout)[:1200].decode(errors="replace"))
    report = json.loads(proc.stdout)
    report["sha256_ppm"] = sha(frame)
    validate(report, expected, report["sha256_ppm"], window)
    report["binary"] = sha(player)
    if "route" in expected:
        report["script"] = sha(route)
    if report["slot"]:
        rom = cart.read_bytes()
        report["transfer"] = transfer(log.read_text(), rom, report["slot"])
        if name == "temple":
            slot, start, end, flag = list(directory(rom))[107]
            address = 0x1b3330
            data = rom[start:end]
            if flag or not data or snapshot.read_bytes()[address:address+len(data)] != data:
                raise ValueError("Sub-Zero file differs in live N64 RDRAM")
            report["character"] = dict(slot=slot, frame=report["frames"], address=address,
                                       size=len(data), sha256=digest(data))
            snapshot.unlink()
    # The PPM is authoritative. This preview uses only the PS1 tools' file converter.
    from psxmcp import frame_png
    atomic(folder / (label + ".png"), frame_png(frame.read_bytes())[0])
    print(label, "OK", report["frames"], report["sha256_ppm"], flush=True)
    return report


def check(work, headless=False):
    dst = work / "checks/n64"
    dst.mkdir(parents=True, exist_ok=True)
    receipt = dst / "result.json"
    receipt.unlink(missing_ok=True)
    binary, cart = ready(work, False)
    if not headless:
        player, _ = ready(work, True)
    cases = json.loads((ROOT / "checks/n64.json").read_bytes())
    results = {}
    with tempfile.TemporaryDirectory(dir=dst) as tmp:
        folder = Path(tmp)
        for name in ("boot", "title", "start", "temple", "still", "move", "silent", "combat"):
            results[name] = run_case(folder, binary, cart, name, cases[name])
        if (results["still"]["frames"] != results["move"]["frames"] or
                results["still"]["sha256_ppm"] == results["move"]["sha256_ppm"]):
            raise ValueError("No movement difference at the comparison frame")
        move, silent = results["move"], results["silent"]
        title, start = results["title"], results["start"]
        if (title["frames"] != start["frames"] or title["audio"]["frames"] != start["audio"]["frames"]
                or title["audio"]["active"] or not start["audio"]["active"]):
            raise ValueError("Start did not change the title mix at equal playback time")
        if any(r["audio_skipped"] or not r["audio"]["active"]
               for r in (move, results["temple"], results["combat"])):
            raise ValueError("Missing cartridge audio")
        if (move["sha256_ppm"] != silent["sha256_ppm"] or move["script"] != silent["script"] or
                move["audio"]["tasks"] != silent["audio_skipped"] or silent["audio"]["frames"]):
            raise ValueError("Silent comparison disagrees with the audio replay")
        if not headless:
            results["window"] = run_case(folder, player, cart, "move", cases["move"], True)
        for p in folder.iterdir():
            if p.is_file():
                p.replace(dst / p.name)
    save(receipt, dict(rom=MEDIA["n64"]["sha256"], cases=results))
    print("Passed", receipt)
