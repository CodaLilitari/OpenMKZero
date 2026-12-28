"""End-to-end input-only presentation checks. All readbacks and comparison data stay private."""
from __future__ import annotations

from array import array
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import wave

import gpucheck
import library
import media
import packs
import pixels
import psx
from work import ROOT, MEDIA, atomic, digest, save, sha

# Clocks are pinned separately. Widening changes GTE output used by the guest.
SCENES = {
    "temple": ("temple.txt", 3650, 2066722835),
    "fight": ("temple.txt", 5020, 2842470266),
    "cinema": ("cinema.txt", 3540, 2004436567),
}
DRIVERS = ("direct3d12", "vulkan")
SCALES = (4, 6, 9)


def require(condition, text):
    if not condition:
        raise ValueError(text)


def clock(p, log, cycles, frames):
    require(p.returncode == 6 and log.startswith("stop: budget used up at ") and
            f"\nvirtual time: {cycles} cycles, {frames} frames\n" in log,
            f"Expected frame {frames}, cycle {cycles}. Got {p.returncode}: {log[:196]}")


def live_poses(work, path, vram, log):
    """Tie scene geometry, sprite data, palette, source decision and live GPU upload together."""
    from psxdisc import Disc
    require(len(vram) == 1048576, "Expected a 1 MiB VRAM snapshot")
    folder, _ = packs.available(work, "textures")
    decisions = json.loads((folder / "sources.json").read_bytes())["hero"]
    with Disc(str(path)) as iso:
        blob = iso.read_file(iso.find("/CHARS2/MKSZ.BIN"))
    poses = list(pixels.poses(blob, "<"))
    colors = dict(pixels.palettes(blob, "<", poses[-1].address))
    seen = set(re.findall(r"^atlas key: ([0-9a-f]{16})$", log, re.M))
    result = []
    for idx, x, y, clut, offset in ((221, 512, 256, 0x7c80, 0x39500), (225, 384, 0, 0x7f00, 0x39584)):
        pose, rgb = poses[idx], colors[offset]
        texels = pixels.decode(blob, "<", pose)
        actual = b"".join(vram[(i*1024+x)*2:(i*1024+x)*2+pose.width] for i in range(y, y+pose.height))
        start = ((clut >> 6)*1024 + (clut & 63)*16)*2
        require(actual == texels and rgb == vram[start:start+len(rgb)], f"VRAM changed for pose {idx}")
        words = b"".join(rgb[i*2:i*2+2] for i in actual)
        value = 14695981039346656037
        for byte in struct.pack("<HHB", pose.width, pose.height, 1) + words:
            value = ((value ^ byte)*1099511628211) & 0xffffffffffffffff
        key = f"{value:016x}"
        require(key in seen, f"Expected pose {idx} in the GPU atlas uploads ({key})")
        if decisions:
            require(decisions[idx]["index"] == idx and decisions[idx]["choice"] == "cartridge",
                    f"Texture source changed for pose {idx}")
        result.append(dict(index=idx, key=key, source="NMYE" if decisions else "SLUS-00476"))
    return result


def render(work, scene, driver, scale, enhanced=True, edges=False):
    """One fresh GPU replay, returning a small receipt and a PNG without exposing file paths."""
    require(scene in SCENES and driver in DRIVERS and scale in SCALES, "Unknown GPU check")
    route, frames, cycles = SCENES[scene]
    boot, disc = media.prepare_psx(work)
    player = psx.names(work)[1]
    psx.validate_build(work, [player], True)
    flags, env = library.presentation(work, "all" if enhanced else "", edges=edges)
    env.update(SDL_VIDEODRIVER="dummy" if driver=="direct3d12" else "offscreen",
               SDL_AUDIODRIVER="dummy", OPENMKZERO_TRACE_TILES="1")
    root = work/"checks"
    script = ROOT/"checks"/route
    with tempfile.TemporaryDirectory(dir=root) as d:
        folder = Path(d)
        report, frame, vram = folder/"video.txt", folder/"shot.ppm", folder/"vram"
        args = psx.player_args(work, player, boot, disc) + [
            "--stick-dpad", "--input", script, "--frames", str(frames), "--renderer", "gpu",
            "--gpu-driver", driver, "--res-scale", str(scale), "--unthrottled", "--widescreen",
            "--report", report, "--frame", frame, *flags]
        if scene == "temple" and enhanced:
            args += ["--vram-out", vram]
        p = subprocess.run(args, cwd=folder, env=env, capture_output=True, timeout=300)
        if not report.exists() or not frame.exists():
            raise RuntimeError(f"GPU capture failed ({driver}): "+p.stderr.decode(errors="replace")[-500:])
        log = report.read_text(errors="replace")
        clock(p, log, cycles, frames)
        require(f"renderer: SDL3 GPU ({driver}, {scale}x internal scale, 16:9-wide," in log, "Wrong renderer")
        data = frame.read_bytes()
        if scene == "cinema":
            w, h = (960, 720) if enhanced else (320, 240)
        else:
            h = scale*240
            w = (h*16+4)//9
        header = f"P6\n{w} {h}\n255\n".encode()
        require(data.startswith(header), f"Unexpected output size {data[:18]!r}, expected {w}x{h}")
        png = gpucheck.png(data[len(header):], w, h)
        gpu = re.search(r"^OpenMKZero GPU: (\d+) atlas uploads, 0 failed, (\d+) HUD frames, (\w+) viewport$",
                        log, re.M)
        require(gpu and gpu[3] == ("standard" if scene=="cinema" else "wide"), "Bad viewport or tile failures")
        result = dict(scene=scene, frames=frames, cycles=cycles, enhanced=enhanced, driver=driver,
                      width=w, height=h, scale=scale, binary=sha(player), route=sha(script), sha256_ppm=digest(data),
                      sha256_png=digest(png), uploads=int(gpu[1]), hud_frames=int(gpu[2]))
        if scene=="temple":
            result["hud_patch"] = digest(b"".join(data[i:i+3*(w//2)] for i in
                range(len(header), len(header)+(h*3//20)*w*3, w*3)))
        if edges:
            draw = re.search(r"^Edge filter: (\d+) game draws$", log, re.M)
            require(draw and (scene=="cinema" or int(draw[1])>0), "Missing edge filter pass")
            result["edge_draws"] = int(draw[1])
        if enhanced:
            film = re.search(r"^Cinema: (\d+) reconstructed, (\d+) retained, (\d+) cuts, (\d+) profiled, (3x|standby)$",
                             log, re.M)
            require(film and int(film[4])>0 and film[5]==("3x" if scene=="cinema" else "standby"),
                    "Movie reconstruction did not follow the scene")
            result.update(reconstructed=int(film[1]), retained=int(film[2]), cuts=int(film[3]), profiled=int(film[4]))
            if scene!="cinema":
                audio = re.search(r"^audio pack: (\d+) VAGs \((\d+) hits\), 0 XA tracks", log, re.M)
                tile = re.search(r"\((\d+) HD triangle hits\)", log)
                require(audio and int(audio[2])>0 and tile and int(tile[1])>0 and
                        result["uploads"]>0 and result["hud_frames"]>0, "Expected live HD uploads, HUD and sound hits")
                result.update(audio_hits=int(audio[2]), triangles=int(tile[1]))
            if scene=="temple":
                result["live_poses"] = live_poses(work, disc, vram.read_bytes(), log)
        else:
            require(result["uploads"]==0 and "Cinema:" not in log and "audio pack:" not in log,
                    "Unexpected replacement in control run")
        return result, png


def audio_check(work):
    """Compare two complete SPU mixes, then discard both recordings."""
    boot, disc = media.prepare_psx(work)
    player = psx.names(work)[0]
    psx.validate_build(work, [player], False)
    pin = json.loads((ROOT/"checks/temple.json").read_bytes())
    installed = packs.available(work, "sounds", verify=True)
    require(installed, "Build the sound pack before comparing audio")
    info = dict(cues=installed[1]["count"], cart_sounds=installed[1]["cartridge"])
    (work/"checks").mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=work/"checks") as d:
        root = Path(d)
        for k in ("original", "sounds"):
            flags, env = library.presentation(work, "" if k=="original" else "sounds")
            path, report = root/(k+".wav"), root/(k+".txt")
            p = subprocess.run(psx.player_args(work, player, boot, disc) +
                               ["--input", ROOT/"checks"/pin["route"], "--frames", str(pin["frames"]),
                                "--report", report, "--sound", path, *flags],
                               cwd=root, capture_output=True, env=env, timeout=240)
            log = report.read_text(errors="replace")
            clock(p, log, pin["cycles"], pin["frames"])
            require("SPU: 3701120 samples mixed, 456 voices keyed on" in log, "Sound timing changed")
            if k=="sounds":
                match = re.search(r"^audio pack: (\d+) VAGs \((\d+) hits\), 0 XA tracks", log, re.M)
                require(match and int(match[2])>0, "Missing sound replacements")
                info["hits"] = int(match[2])
            with wave.open(str(path),"rb") as stream:
                require(stream.getparams()[:4] == (2, 2, 44100, 3701120), "Unexpected audio rate or length")
            info[k] = sha(path)
        frames = changed = peak = 0
        with wave.open(str(root/"original.wav"),"rb") as a, wave.open(str(root/"sounds.wav"),"rb") as b:
            while True:
                one, two = a.readframes(32768), b.readframes(32768)
                require(len(one)==len(two) and len(two)%4==0, "Truncated stereo pair")
                if not one:
                    break
                frames += len(one)//4
                pcm = array("h", two)
                if sys.byteorder=="big":
                    pcm.byteswap()
                peak = max(peak, max(pcm), -min(pcm))
                changed += sum(x!=y for x,y in zip(memoryview(one).cast("I"), memoryview(two).cast("I")))
        require(frames==3701120 and 0<changed<frames and peak<32767, "Clipping or unchanged stereo mix")
        return dict(info, frames=frames, changed=changed, peak=peak, cycles=pin["cycles"])


def check(work, driver, scale):
    import compare
    require(all(packs.available(work,k) for k in packs.KINDS), "Build all three packs first")
    generation = library.pack_fingerprints(work)
    dst = work/"checks/enhanced"
    dst.mkdir(parents=True, exist_ok=True)
    receipt = dst/f"{driver}-{scale}x.json"
    receipt.unlink(missing_ok=True)
    images = {}
    drivers = DRIVERS if driver=="both" else (driver,)
    for api in drivers:
        for scene in ("temple","cinema"):
            for mode in ("original", "enhanced", "edges"):
                label = f"{api}-{scale}x-{scene}-{mode}"
                result, png = render(work, scene, api, scale, mode!="original", mode=="edges")
                images[label] = result
                atomic(dst/(label+".png"), png)
                print(label,"OK",result["width"],result["height"],result["sha256_png"],flush=True)
                if mode=="enhanced":
                    require(images[label.removesuffix("enhanced")+"original"]["sha256_ppm"]!=result["sha256_ppm"],
                            "No presentation change")
                if mode=="edges":
                    before = images[label.removesuffix("edges")+"enhanced"]
                    if scene=="temple":
                        require(before["sha256_ppm"]!=result["sha256_ppm"] and before["hud_patch"]==result["hud_patch"],
                                "Edge pass did not refine the scene independently of the HUD")
                    else:
                        require(before["sha256_ppm"]==result["sha256_ppm"], "The edge filter changed the cinematic")
                if api!=drivers[0]:
                    require(images[label.replace(api, drivers[0])]["sha256_ppm"]==result["sha256_ppm"],
                            "GPU drivers disagree at "+label)
    audio = audio_check(work)
    print("Audio OK",audio["frames"],"frames,",audio["hits"],"replacements,",audio["changed"],"frames changed",flush=True)
    require(generation == library.pack_fingerprints(work), "Packs changed during the replay")
    print("Building private comparison",flush=True)
    viewer = compare.write(work, drivers[0], scale, images, audio)
    require(generation == library.pack_fingerprints(work), "Packs changed during comparison")
    save(dst/"compare.json", dict(viewer, packs=generation, version=library.VERSION))
    save(receipt, dict(images=images, audio=audio, disc=MEDIA["psx"]["sha256"], comparison=viewer))
    print("Compare",dst/"compare.html")
    print("Passed",receipt)
