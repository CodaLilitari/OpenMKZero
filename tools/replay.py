"""Compare fresh PS1 snapshots and a continuous input replay from the same build."""
from __future__ import annotations

import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import threading

from media import prepare_psx
from work import MEDIA, ROOT, atomic, digest, save, sha
from psx import names, player_args, validate_build


def validate_report(code, text, frame_sha, pin):
    if code != 6 or not text.startswith("stop: budget used up at "):
        raise ValueError(f"Unexpected stop ({code}) {text[:220]}")
    found = re.search(r"^virtual time: (\d+) cycles, (\d+) frames$", text, re.M)
    if not found or tuple(map(int, found.groups())) != (pin["cycles"], pin["frames"]):
        raise ValueError("Wrong cycle/frame boundary " + text[:190])
    if frame_sha != pin["sha256_ppm"]:
        raise ValueError("Continuous replay mismatch, got " + frame_sha)
    return {k: pin[k] for k in ("frames", "cycles", "sha256_ppm")}


def continuous(work, binary, boot, disc, folder, pin, script, window, native, card=False):
    label = "fresh-card" if card else "window" if window else "headless"
    report = folder / (label + ".txt")
    frame = folder / (label + ".ppm")
    cmd = player_args(work, binary, boot, disc) + [
        "--frames", str(pin["frames"]), "--input", str(script), "--report", str(report),
        "--frame", str(frame), "--waits", "16"]
    env = dict(os.environ)
    if native:
        cmd += ["--option", "pad=native", "--disable-device", "sio0"]
    if window:
        env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        cmd += ["--unthrottled", "--title", "OpenMKZero", "--stick-dpad"]
    if card:
        cmd += ["--card", str(folder / "blank.mcd")]
    proc = subprocess.run(cmd, cwd=folder, env=env, capture_output=True, timeout=240)
    if not report.exists() or not frame.exists():
        raise RuntimeError(f"{binary.name} produced no complete report ({proc.returncode}) "
                           + proc.stderr.decode(errors="replace")[-600:])
    text = report.read_text(encoding="utf-8", errors="replace")
    result = validate_report(proc.returncode, text, sha(frame), pin)
    if card:
        fresh = folder / "blank.mcd"
        if fresh.stat().st_size != 131072 or "memory card slot 1: formatted, 0 files" not in text:
            raise ValueError("Expected an isolated blank 128 KiB memory card")
        result["blank_card"] = sha(fresh)
        fresh.unlink()
    if native:
        if ("native libpad: 5020 vblank refreshes" not in text
                or re.search(r"^\s*1f80104[0-9a-f] ", text, re.M)):
            raise ValueError("Missing native pad activity or unexpected SIO0 traffic")
        result["sio0"] = "disabled, 5020 native refreshes"
    result["binary"] = sha(binary)
    result["devices"] = [line for line in text.splitlines() if
                         line.startswith(("CD-ROM:", "MDEC:", "SPU:", "controller port:"))]
    print(label, "OK", result["frames"], result["sha256_ppm"], flush=True)
    return result


def checkpoints(binary, boot, disc, folder, pin, script, native):
    from psxagent import Agent, schedule
    from psxdisc import Disc
    spec = MEDIA["psx"]
    expected = pin["agent_checkpoints"]
    checks = {}
    hero = None
    stops = pin["agent_stops"]
    kwargs = dict(disable=["sio0"], options={"pad": "native"}) if native else {}
    with Agent(binary, boot, disc, stack=int(spec["stack"], 0), **kwargs) as g:
        watchdog = threading.Timer(200, lambda: g.child.kill() if g.child.poll() is None else None)
        watchdog.daemon = True
        watchdog.start()
        try:
            for kind, n, bits in schedule(script.read_text(), 0):
                if kind != "step":
                    raise ValueError("Replay must consist of buttons only")
                end = g.frame + n
                while g.frame < end:
                    target = min([end] + [p for p in stops if g.frame < p < end])
                    g.step(target - g.frame, bits=bits)
                    if g.frame != target:
                        raise ValueError(f"Stopped at {g.frame} instead of {target}")
                    if str(g.frame) not in expected:
                        continue
                    label, ref = expected[str(g.frame)]
                    if native and label == "damage":
                        ref = pin["native_pad"]["damage"]
                    got = digest(g.shot())
                    if got != ref:
                        raise ValueError(f"{label} at {g.frame} changed ({got})")
                    if label == "temple":
                        raw = (disc.parent / "ovr/temple.ovr").read_bytes()
                        offset = int(spec["overlay_base"], 0) & 0x1fffff
                        ram = g.ram()
                        # Trailing state is rewritten while the level runs.
                        if ram[offset:offset + 18856] != raw[:18856]:
                            raise ValueError("Temple code differs in live RAM")
                        if ram[0xf8dd8:0xf8ddc] != bytes.fromhex("0041dfff"):
                            raise ValueError("Expected a connected digital pad with Right held")
                        with Disc(str(disc)) as iso:
                            data = iso.read_file(iso.find("/CHARS2/MKSZ.BIN"))
                        address = 0x13ff20
                        if not data or ram[address:address + len(data)] != data:
                            raise ValueError("Sub-Zero file differs in live PlayStation RAM")
                        hero = dict(frame=g.frame, address=address, size=len(data), sha256=digest(data))
                    atomic(folder / f"{label}.png", g.png())
                    checks[str(g.frame)] = got
        finally:
            watchdog.cancel()
    if set(checks) != set(expected) or not hero:
        raise ValueError("Incomplete checkpoints")
    return checks, hero


def check(work, headless=False, native=False):
    dst = work / "checks" / ("temple-native" if native else "temple")
    dst.mkdir(parents=True, exist_ok=True)
    receipt = dst / "result.json"
    receipt.unlink(missing_ok=True)
    boot, disc = prepare_psx(work)
    check_bin, player = names(work)
    validate_build(work, [check_bin] + ([] if headless else [player]), not headless)
    pin = json.loads((ROOT / "checks/temple.json").read_bytes())
    if native:
        pin.update(pin["native_pad"])
    script = ROOT / "checks" / pin["route"]
    with tempfile.TemporaryDirectory(dir=dst) as tmp:
        folder = Path(tmp)
        result = {"headless": continuous(work, check_bin, boot, disc, folder, pin, script, False, native),
                  "controller": "native" if native else "reference",
                  "script": sha(script), "disc": MEDIA["psx"]["sha256"]}
        if not headless:
            result["window"] = continuous(work, player, boot, disc, folder, pin, script, True, native)
            if not native:
                result["fresh_card"] = continuous(work, player, boot, disc, folder,
                                                  {**pin, **pin["fresh_card"]}, script,
                                                  True, False, card=True)
        result["snapshots"], result["character"] = checkpoints(
            check_bin, boot, disc, folder, pin, script, native)
        for p in folder.iterdir():
            if p.is_file():
                p.replace(dst / p.name)
    save(receipt, result)
    print("Passed", receipt)
