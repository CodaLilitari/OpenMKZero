"""Build and start the native player: the game's routines from port/, without a recompiled program behind them.

Nothing of the game goes into it. It reads the player's own disc when it runs, and there is no translation step, so a build takes
about a minute. tools/port.py compares it with the original, turn by turn."""
from __future__ import annotations

import concurrent.futures
import itertools
import json
import os
import subprocess

import overrides
import port
import psx
from media import prepare_psx
from work import EXE, PSY, ROOT, WINDOWS, atomic, compiler, digest, files_id, run, save, sha, verified

# How the game is shown and played. The first of each is what the launcher begins with; the last is as it was on the console.
PICTURES = ("screen", "60", "30", "console")
TURNING = ("helped", "button")


def names(work):
    return work / "play" / ("OpenMKZero-native-check" + EXE), work / "play" / ("OpenMKZero-native" + EXE)


def sources(work, headless):
    """(shared, the checker's front end, the window's)"""
    rt = PSY / "runtime"
    memory = work / "build/psx/native/memory.c"                 # the port reads and writes the 1 KB scratchpad directly
    text = (rt / "memory.c").read_text(encoding="utf-8").replace("static uint8_t scratchpad[", "uint8_t scratchpad[", 1)
    if not memory.exists() or memory.read_text(encoding="utf-8") != text:
        atomic(memory, text)
    window = [rt / name for name in ("play.c", "gpu_hw.c", "png_io.c")]
    elsewhere = {"game_none.c", "headless.c", "bios.c", "memory.c", *(s.name for s in window)}
    shared = [psx.bios_source(work), memory, *(s for s in sorted(rt.glob("*.c")) if s.name not in elsewhere),
              ROOT / "src/services.c", *(s for s in sorted(port.PORT.glob("*.cpp")) if s.name not in port.CHECKER)]
    return shared, [rt / "headless.c"], [] if headless else window


def build(work, jobs=3, sdl=None, headless=False):
    cc = compiler()
    info = subprocess.check_output([cc, "--version"], text=True, timeout=15).splitlines()[0]
    port.table(work)
    made, rt = work / "build/psx/port", PSY / "runtime"
    shared, front, window = sources(work, headless)
    adapted = {} if headless else overrides.presentation(work)
    sdl_c, sdl_link, dll, sdl_id = ([], [], None, "") if headless else psx.sdl_flags(work, sdl)
    out = work / "build/psx/obj"
    out.mkdir(exist_ok=True, parents=True)
    common = ["-O2", "-DMKZ_ALONE", "-fwrapv", "-fno-strict-aliasing", "-I", str(rt), "-I", str(ROOT / "src")]
    common.append("-D_CRT_SECURE_NO_WARNINGS" if WINDOWS else "-pthread")
    headers = files_id([*rt.glob("*.h"), *(ROOT / "src").glob("*.h")])
    ours = files_id([*port.PORT.glob("*.h"), *port.PORT.glob("*.inc"), made / "functions.h", *rt.glob("*.h")])
    table = files_id([made / "table.inc"])

    def compile_one(source):
        native = source.suffix == ".cpp"
        args, seen = [*(port.CXX if native else ["-std=c11"]), *common], headers
        if native:
            args += ["-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-unused-function", "-I", str(port.PORT), "-I", str(made)]
            seen = ours + (table if source.name in ("routines.cpp", "alone.cpp") else "")
        if source in window:
            args += [*sdl_c, "-I", str(overrides.HEADERS)]
            seen += sdl_id + files_id(overrides.HEADERS.glob("*.h"))
        source = adapted.get(source, source)
        key = digest(json.dumps([cc, info, args, seen, sha(source)]).encode())
        obj = out / f"{source.stem}-{key[:18]}.o"
        if not obj.exists():
            tmp = obj.with_suffix(f".{os.getpid()}.tmp")
            try:
                run([cc, *args, "-c", source, "-o", tmp], out)
                tmp.replace(obj)
            finally:
                tmp.unlink(missing_ok=True)
        return obj

    everything = [*shared, *front, *window]
    print(f"Building {len(everything)} units with {info}", flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = dict(zip(everything, pool.map(compile_one, everything)))
    link = ["-lws2_32"] if WINDOWS else ["-lm", "-pthread"]

    def finish(target, main, libraries):
        target.parent.mkdir(exist_ok=True, parents=True)
        tmp = target.with_name(f".{os.getpid()}-{target.name}")
        try:
            run([cc, *(objects[s].name for s in [*shared, *main]), *libraries, *link, "-o", tmp], out)
            tmp.replace(target)
        finally:
            tmp.unlink(missing_ok=True)
        print(target, flush=True)
        return sha(target)

    check, player = names(work)
    binaries = {check.name: finish(check, front, [])}
    if not headless:
        binaries[player.name] = finish(player, window, sdl_link)
        if dll:
            binaries[dll.name] = psx.bring_sdl(dll, player.parent)
        if WINDOWS:
            psx.shortcut(work, "Play OpenMKZero", player, [*settings(), "--card", psx.CARD])
    save(work / "play/native.json", {"compiler": info, "binaries": binaries, "sources": identity()})
    return check, player


def settings(pictures=PICTURES[0], turning=TURNING[0], begin=None, films=True, classic=False):
    """What the player is told. classic: as it was on the console. Otherwise the disc answers at once, apart from films, and the options
    have two more lines: any level, and duels. The player's own pictures keep step with the screen."""
    if classic:
        pictures, turning = PICTURES[-1], TURNING[-1]
    args = ["--option", "pictures=" + pictures, "--option", "turning=" + turning]
    if not classic:
        args += ["--instant-cd", "--option", "extras=on"]
    if pictures != PICTURES[-1]:
        args += ["--option", "pace=screen"]
    if begin:
        args += ["--option", "level=" + begin]
    if not films:
        args += ["--option", "movies=off"]
    return args


def play(work, options, env=None, **how):
    """how: see settings. The memory card is the recompiled player's, too."""
    boot, disc = prepare_psx(work)
    player = names(work)[1]
    if not player.exists():
        raise ValueError("Run build to create the native player")
    validate(work, [player])
    args = [*psx.player_args(work, player, boot, disc), "--title", "OpenMKZero", "--stick-dpad", *settings(**how)]
    if "--card" not in options:
        args += ["--card", psx.CARD]
    return subprocess.call([*args, *options], cwd=player.parent, env=env)


def check(work, routes=(), pictures=PICTURES[0]):
    """Plays through parts of every level without a window. The game's memory must be what it was in the original's run after every
    turn of every process (port.py pin wrote that down). Drawing the pictures must not change it, so they are drawn, too, and for a wide view."""
    player = names(work)[0]
    validate(work, [player])
    pins = json.loads(port.PINS.read_bytes())
    unknown = set(routes) - set(pins)
    if unknown:
        raise ValueError("Nothing is written down for " + ", ".join(sorted(unknown)))

    def one(route):
        folder = work / "checks/native" / route
        folder.mkdir(parents=True, exist_ok=True)
        trace = folder / "turns"
        trace.unlink(missing_ok=True)
        p = port.start(work, player, route, folder, "pictures=" + pictures, "view=wide", "trace=" + str(trace))
        found = port.marks(trace) if trace.exists() else []
        same = sum(1 for _ in itertools.takewhile(lambda x: x[0] == x[1], zip(found, pins[route])))
        good = same == len(pins[route])
        print(f"{route}: {'OK ' if good else 'PARTS '} in step with the original for {same * port.MARK} turns" +
              ("" if good else f", not for {len(pins[route]) * port.MARK}" + (f" (signal {-p.returncode})" if p.returncode < 0 else "")), flush=True)
        return good

    with concurrent.futures.ThreadPoolExecutor(max(2, (os.cpu_count() or 2) // 2)) as pool:
        results = list(pool.map(one, routes or pins))
    if not all(results):
        raise ValueError("The native port parts from the original")


def validate(work, binaries):
    built = json.loads((work / "play/native.json").read_bytes())
    if built.get("sources") != identity():
        raise ValueError("The native player does not match its sources, rerun build")
    for path in binaries:
        verified(path, built["binaries"].get(path.name, "rebuild required"))
    if WINDOWS and "SDL3.dll" in built["binaries"]:
        verified(work / "play/SDL3.dll", built["binaries"]["SDL3.dll"])


def identity():
    return files_id([*port.PORT.glob("*.cpp"), *port.PORT.glob("*.h"), *port.PORT.glob("*.inc"), *(ROOT / "src").glob("*.[ch]"),
                     *(PSY / "runtime").glob("*.[ch]"), *overrides.HEADERS.glob("*.h"), overrides.PATCH, psx.BIOS_PATCH])
