"""Recompile and build both the local reference and SDL3 player."""
from __future__ import annotations

import concurrent.futures
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import zipfile

from media import prepare_psx
import overrides
from work import (EXE, MEDIA, PORTABLE, PSY, ROOT, WINDOWS, atomic, compiler, digest,
                  files_id, run, save, sha, verified)

SPEC = MEDIA["psx"]
CARD = "OpenMKZero.mcd"                                         # beside the players, for all of them
SDK = "SDL3-3.4.2"
SDK_FILE = "SDL3-devel-3.4.2-VC.zip"
SDK_HASH = "fd4c60400634df13a86b69432b22b32f23bccd6a2f4c6a34b42b471c65eb4fd2"
BIOS_ORIGINAL = "51e88fcdcc88a186139d1eb995dadd14f77073b5ef0a568955c3cf4852ce86fe"
BIOS_FIXED = "c53e0ac4080156b1871ae2282a3387d6339f76d2738154edb52322c4dc5d177d"
BIOS_PATCH = ROOT / "patches/psyq-bios.patch"


def bios_source(work):
    """Apply the local fix to one external build input. Keep the pinned checkout clean."""
    source = PSY / "runtime/bios.c"
    if sha(source) == BIOS_FIXED:
        return source
    verified(source, BIOS_ORIGINAL)
    root = work / "build/psx" / ("bios-" + sha(BIOS_PATCH)[:16])
    output = root / "runtime/bios.c"
    if output.exists():
        return verified(output, BIOS_FIXED)
    patched = overrides.overlay(source, BIOS_PATCH)
    if digest(patched) != BIOS_FIXED:
        raise ValueError("Unexpected BIOS patch result")
    atomic(output, patched)
    return output


def inputs_id():
    return files_id([*(PSY / "recomp").rglob("*.py"), ROOT / "config/psx-us.json",
                     ROOT / "config/media.json", Path(__file__), BIOS_PATCH, ROOT / "tools/work.py",
                     overrides.PATCH, ROOT / "tools/overrides.py", *overrides.HEADERS.glob("*.h")])


def sdl_flags(work, location=None):
    if not WINDOWS:
        def pkg(flag):
            return shlex.split(subprocess.check_output(["pkg-config", flag, "sdl3"],
                                                       text=True, timeout=15))
        return pkg("--cflags"), pkg("--libs"), None, ""
    if location is None and (ROOT / "portable.json").is_file():
        location = PORTABLE / SDK
    sdk = location or work / "deps" / SDK
    if not location and not sdk.exists():
        archive = verified(work / "deps" / SDK_FILE, SDK_HASH)
        with zipfile.ZipFile(archive) as z:
            for name in z.namelist():
                if not name.startswith(SDK + "/"):
                    continue
                rel = name[len(SDK) + 1:]
                if rel in ("lib/x64/SDL3.lib", "lib/x64/SDL3.dll", "LICENSE.txt") or (
                        rel.startswith("include/SDL3/") and rel.endswith(".h")):
                    atomic(sdk / rel, z.read(name))
    inc = sdk / "include"
    lib = sdk / "lib/x64"
    if not (inc / "SDL3/SDL.h").is_file() or not (lib / "SDL3.dll").is_file():
        raise ValueError("Expected an SDL3 VC SDK. See README for --sdl.")
    return (["-I", str(inc)], [str(lib / "SDL3.lib")], lib / "SDL3.dll",
            files_id([*inc.rglob("*.h"), lib / "SDL3.lib", lib / "SDL3.dll"]))


def generate(work, boot, config):
    flags = ["--per-file", "70", "--no-comments"]
    key = digest((files_id([*(PSY / "recomp").rglob("*.py"), config, ROOT / "config/media.json", boot])
                  + json.dumps(flags)).encode())
    target = work / "build" / "psx" / ("gen-" + key[:16])
    record = target / "generation.json"
    if record.exists():
        old = json.loads(record.read_bytes())
        if old["key"] == key and old["files"] == files_id(target.glob("*.[ch]")):
            return target
        raise ValueError(f"Generated directory changed. Move {target} aside before rebuilding.")
    target.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        staging = Path(scratch) / "generated"
        cmd = [sys.executable, "-B", PSY / "recomp/psxrecomp.py", boot, "--out", staging,
               *flags, "--config", config]
        for name in SPEC["overlays"]:
            src = work / "inputs/ovr" / f"{name}.ovr"
            cmd += ["--overlay", f"{name}={src}@{SPEC['overlay_base']}"]
        run(cmd, work)
        save(staging / "generation.json", {"key": key, "files": files_id(staging.glob("*.[ch]"))})
        staging.rename(target)
    return target


def names(work):
    return (work / "play" / ("OpenMKZero-check" + EXE),
            work / "play" / ("OpenMKZero" + EXE))


def build(work, jobs=3, sdl=None, headless=False):
    boot, _ = prepare_psx(work)
    cc = compiler()
    info = subprocess.check_output([cc, "--version"], text=True, timeout=15).splitlines()[0]
    config = ROOT / "config/psx-us.json"
    rt = PSY / "runtime"
    bios = bios_source(work)
    adapted = overrides.presentation(work) if not headless else {}
    if not headless:
        sdl_c, sdl_link, dll, sdl_id = sdl_flags(work, sdl)
    gen = generate(work, boot, config)
    out = work / "build/psx/obj"
    out.mkdir(exist_ok=True, parents=True)
    check, player = names(work)
    check.parent.mkdir(exist_ok=True, parents=True)
    flags = ["-std=c11", "-fwrapv", "-fno-strict-aliasing", "-I", str(rt), "-I", str(gen)]
    if WINDOWS:
        flags.append("-D_CRT_SECURE_NO_WARNINGS")
    else:
        flags += ["-pthread"]
    link = ["-lws2_32"] if WINDOWS else ["-lm", "-pthread"]
    window = [rt / nc for nc in ("play.c", "gpu_hw.c", "png_io.c")]
    shared = ([bios if s.name == "bios.c" else s for s in sorted(rt.glob("*.c")) if s not in window
               and s.name not in ("game_none.c", "headless.c")] +
              sorted((ROOT / "src").glob("*.c")) + sorted(gen.glob("*.c")))
    sources = shared + [rt / "headless.c"] + ([] if headless else window)
    inc_key = files_id([*rt.glob("*.h"), *(ROOT / "src").glob("*.h")])
    gen_key = files_id(gen.glob("*.h"))

    def compile_one(src):
        args = flags + (["-O1", "-w"] if src.parent == gen else ["-O2"])
        headers = inc_key + (gen_key if src.parent == gen else "")
        if src in window:
            args += [*sdl_c, "-I", str(overrides.HEADERS)]
            headers += sdl_id + files_id(overrides.HEADERS.glob("*.h"))
        if src.parent == ROOT / "src":
            args += ["-Wall", "-Wextra", "-Werror"]
        src = adapted.get(src, src)
        key = digest(json.dumps([cc, info, args, headers, sha(src)]).encode())
        obj = out / (src.stem + "-" + key[:18] + ".o")
        if not obj.exists():
            tmp = obj.with_suffix(f".{os.getpid()}.tmp")
            try:
                run([cc, *args, "-c", src, "-o", tmp], out)
                tmp.replace(obj)
            finally:
                tmp.unlink(missing_ok=True)
        return obj

    print(f"Building {len(sources)} units with {info}", flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = dict(zip(sources, pool.map(compile_one, sources)))

    def finish(dest, main, libs):
        with tempfile.TemporaryDirectory(dir=dest.parent) as d:
            candidate = Path(d) / dest.name
            run([cc, *(objects[s].name for s in shared + main), *libs, *link, "-o", candidate], out)
            candidate.replace(dest)
        print(dest, flush=True)
        return sha(dest)

    binaries = {check.name: finish(check, [rt / "headless.c"], [])}
    if not headless:
        binaries[player.name] = finish(player, window, sdl_link)
        if dll:
            binaries[dll.name] = bring_sdl(dll, player.parent)
        if WINDOWS:
            shortcut(work, "Play OpenMKZero (PS1 recompile)", player, ["--card", CARD])
            shortcut(work, "Play OpenMKZero (PS1 recompile, native pad)", player, ["--option", "pad=native", "--disable-device", "sio0"])
    save(work / "play/build.json", {
        "compiler": info, "binaries": binaries, "boot": SPEC["boot_sha256"],
        "bios": sha(bios), "inputs": inputs_id(),
        "config": sha(config), "generated": gen.name,
        "runtime": files_id(rt.glob("*.[ch]")), "host": files_id((ROOT / "src").glob("*.[ch]")),
        "report": (gen / "recomp-report.txt").read_text().splitlines()[:3]})
    return check, player


def bring_sdl(dll, play):
    """Puts SDL beside the players, with its license."""
    target = play / dll.name
    if not target.exists() or sha(target) != sha(dll):
        atomic(target, dll.read_bytes())
    license_file = dll.parents[2] / "LICENSE.txt"
    if license_file.exists():
        shutil.copyfile(license_file, play / "SDL3-license.txt")
    return sha(dll)


def shortcut(work, name, player, options):
    """Starts a player from the work folder, wherever that is and whatever the shell's folder was."""
    atomic(work / (name + ".cmd"), (
        '@echo off\r\nsetlocal DisableDelayedExpansion\r\npushd "%~dp0play" || exit /b 1\r\n'
        f'{player.name} "..\\inputs\\psx\\{SPEC["boot"]}" --disc "..\\inputs\\{SPEC["filename"]}" '
        f'--stack {SPEC["stack"]} --title "OpenMKZero" --stick-dpad {" ".join(options)}\r\n'
        'set "rc=%errorlevel%"\r\npopd\r\nif not "%rc%"=="0" pause\r\nexit /b %rc%\r\n'))


def player_args(work, binary, boot, disc):
    return [str(binary), str(boot), "--disc", str(disc), "--stack", SPEC["stack"]]


def play(work, options, env=None):
    boot, disc = prepare_psx(work)
    _, player = names(work)
    if not player.exists():
        raise ValueError("Run build --recomp without --headless to create the player")
    validate_build(work, [player], True)
    card = [] if "pad=native" in options or "--card" in options else ["--card", CARD]
    return subprocess.call(player_args(work, player, boot, disc) +
                           ["--title", "OpenMKZero", "--stick-dpad", *card,
                            *options], cwd=player.parent, env=env)


def validate_build(work, binaries, window):
    build = json.loads((work / "play/build.json").read_bytes())
    if (build.get("inputs") != inputs_id() or build.get("bios") != BIOS_FIXED
            or build["runtime"] != files_id((PSY / "runtime").glob("*.[ch]"))
            or build["host"] != files_id((ROOT / "src").glob("*.[ch]"))
            or build["config"] != sha(ROOT / "config/psx-us.json")):
        raise ValueError("Build does not match sources, rerun build")
    for path in binaries:
        verified(path, build["binaries"].get(path.name, "rebuild required"))
    if window and WINDOWS:
        verified(work / "play/SDL3.dll", build["binaries"]["SDL3.dll"])
