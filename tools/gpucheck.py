"""Compare explicit offscreen SDL3 GPU output with the verified US Temple frame."""
from __future__ import annotations

import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

from media import prepare_psx
from psx import names, player_args, validate_build
from replay import validate_report
from work import MEDIA, ROOT, WINDOWS, atomic, digest, save, sha


def png(rgb, width, height):
    """Lossless RGB8 output for the full-resolution GPU readback."""
    stride = width * 3
    if not width or not height or len(rgb) != stride * height:
        raise ValueError("Incomplete RGB readback")

    def section(key, data):
        return struct.pack(">I", len(data)) + key + data + struct.pack(">I", zlib.crc32(key + data))

    scanlines = b"".join(b"\0" + rgb[k:k+stride] for k in range(0, len(rgb), stride))
    return (b"\x89PNG\r\n\x1a\n" + section(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + section(b"IDAT", zlib.compress(scanlines)) + section(b"IEND", b""))


def check(work, driver):
    boot, disc = prepare_psx(work)
    player = names(work)[1]
    validate_build(work, [player], True)
    dst = work / "checks/gpu"
    dst.mkdir(exist_ok=True, parents=True)
    receipt = dst / f"{driver}.json"
    receipt.unlink(missing_ok=True)
    pin = json.loads((ROOT / "checks/temple.json").read_bytes())
    route = ROOT / "checks" / pin["route"]
    reference = pin["gpu"]
    with tempfile.TemporaryDirectory(dir=dst) as tmp:
        folder = Path(tmp)
        report, frame = folder / "report.txt", folder / "frame.ppm"
        args = player_args(work, player, boot, disc) + [
            "--stick-dpad", "--input", route, "--frames", str(reference["frames"]),
            "--renderer", "gpu", "--gpu-driver", driver, "--res-scale", "4",
            "--unthrottled", "--report", report, "--frame", frame]
        video = "offscreen" if driver == "vulkan" else "dummy"
        env = dict(os.environ, SDL_VIDEODRIVER=video, SDL_AUDIODRIVER="dummy")
        for setting in ("OPENMKZERO_EDGES","OPENMKZERO_FULLSCREEN","OPENMKZERO_CINEMA"):
            env.pop(setting, None)
        proc = subprocess.run(args, env=env, cwd=folder, timeout=240, capture_output=True)
        if not frame.exists() or not report.exists():
            raise RuntimeError(f"No {driver} readback: " + proc.stderr.decode(errors="replace")[-600:])
        log = report.read_text(errors="replace")
        backend = re.search(r"^renderer: SDL3 GPU \(([^,]+), 4x internal scale, 4:3, nearest, 24-bit true color\)$",
                            log, re.M)
        if not backend or backend[1] != driver:
            raise ValueError("Renderer or settings changed")
        data = frame.read_bytes()
        header = b"P6\n1280 960\n255\n"
        if not data.startswith(header) or len(data) != len(header) + 1280 * 960 * 3:
            raise ValueError("Expected the complete 1280x960 RGB24 framebuffer")
        result = validate_report(proc.returncode, log, digest(data), reference)
        result.update(renderer=backend[0], binary=sha(player), script=sha(route),
                      disc=MEDIA["psx"]["sha256"], video_driver=video,
                      diagnostics=proc.stderr.decode(errors="replace").splitlines())
        if WINDOWS:
            result["SDL3"] = sha(player.parent / "SDL3.dll")
        atomic(dst / f"{driver}.png", png(data[len(header):], 1280, 960))
        report.replace(dst / f"{driver}.txt")
        frame.replace(dst / f"{driver}.ppm")
    save(receipt, result)
    print("GPU", driver, "OK", result["frames"], result["sha256_ppm"], flush=True)
