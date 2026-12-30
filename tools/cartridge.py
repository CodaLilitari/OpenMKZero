"""Build the private N64 translation, including the eight banked level programs."""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from work import EXE, MEDIA, N64, ROOT, WINDOWS, atomic, compiler, digest, files_id, image, run, save, sha, verified

SPEC = json.loads((ROOT / "config/n64-us.json").read_bytes())
sys.path.insert(0, str(N64))
from r4300 import number, translate
from vr4300.graph import Image


def directory(blob, cfg=SPEC):
    count, table = cfg["assets"]["count"], number(cfg["assets"]["table"])
    if len(blob) < table + 12 * count:
        raise ValueError("Missing cartridge directory")
    for slot in range(count):
        start, end, packed = struct.unpack_from(">III", blob, table + 12 * slot)
        if not (0 <= start <= end <= len(blob) and not ((start | end) & 15)
                and packed in (0, 1) and (start or not end)):
            raise ValueError(f"Unexpected cartridge entry {slot}")
        yield slot, start, end, packed


def emit_all(work, blob):
    cfg = SPEC
    gen = work / "build" / "r4300" / "generated"
    gen.mkdir(parents=True, exist_ok=True)
    sources = []
    stats = {}
    overlays = cfg["overlays"]
    base = number(overlays["base"])
    table = list(directory(blob))
    header = ['/* Generated locally from the verified cartridge map. */']
    rows = []

    def unit(label, spec):
        output = gen / label
        report = translate(blob, spec, output, 96)
        if report["unknown"]:
            raise ValueError(f"Unknown opcode in {label} at " + report["unknown"][0])
        sources.extend(output / name for name in report["sources"])
        stats[label] = {k: report[k] for k in ("words", "blocks", "unresolved_jump_sites")}
        stats[label]["entries"] = len(report["roots"])
        stats[label]["units"] = len(report["sources"])
        return [int(a, 16) for a in report["outside_targets"]]

    # Direct calls in an overlay can be the only references to a resident
    # leaf. Seed both directions of the link before emitting any C.
    resident = set(map(number, cfg["roots"]))
    first, last = number(cfg["base"]), number(cfg["scan"]["text_end"])
    for slot, length in overlays["slots"].items():
        idx, offset, end, packed = table[int(slot)]
        img = Image(blob, base, offset, number(length))
        for pc in range(base, img.limit, 4):
            insn = img.fetch(pc)
            if insn.op in ("j", "jal") and first <= insn.target < last:
                resident.add(insn.target)
        for (ptr,) in struct.iter_unpack(">I", blob[offset + number(length):end]):
            if first <= ptr < last and not ptr % 4:
                resident.add(ptr)
    bank_calls = unit("main", dict(cfg, roots=sorted(resident)))
    for slot, length in overlays["slots"].items():
        idx, offset, end, packed = table[int(slot)]
        if packed or not 0 < number(length) <= end - offset:
            raise ValueError(f"Bad bank size in cartridge slot {idx}")
        name = f"bank_{idx}"
        limit = base + number(length)
        # A resident call into this range may name a leaf in just one bank.
        # Split other banks at that PC too, without inferring a function boundary.
        roots = [base, *(a for a in bank_calls if base < a < limit)]
        spec = dict(name=name, base=base, offset=offset, size=end-offset, roots=roots,
                    scan=dict(text_end=limit, data_at=limit, after_jump=True))
        unit(name, spec)
        header.append(f"extern const r43_program {name}_compiled;")
        rows.append(f"    {{{idx}, {offset:#x}u, {end-offset:#x}u, &{name}_compiled}},")
    header += [f"#define BANK_BASE {base:#x}u", "static const bank banks[] = {", *rows, "};"]
    atomic(gen / "banks.h", "\n".join(header) + "\n")
    save(gen / "stats.json", stats)
    print("N64 translation", sum(r["words"] for r in stats.values()), "words across",
          len(stats), "address maps", flush=True)
    return sources, gen, stats


def binary(work, window=False):
    return work / "play" / ("OpenMKZero-N64" + ("" if window else "-check") + EXE)


def build(work, jobs=3, sdl=None, headless=False):
    cc = compiler()
    if not headless:
        from psx import sdl_flags
        sdl_c, sdl_link, dll, sdl_id = sdl_flags(work, sdl)
    info = subprocess.check_output([cc, "--version"], text=True, timeout=15).splitlines()[0]
    cart = image(work, "n64")
    generated, gen, stats = emit_all(work, cart.read_bytes())
    out = gen.parent / "obj"
    out.mkdir(parents=True, exist_ok=True)
    rt = N64 / "runtime"
    common = ["-std=c11", "-fno-strict-aliasing", "-ffp-contract=off", "-Wall", "-Wextra",
              "-I", str(rt), "-I", str(gen)]
    if WINDOWS:
        common += ["-D_CRT_SECURE_NO_WARNINGS"]
    host = ROOT / "n64/bringup.c"
    frontend = N64 / "frontend"
    keyboard = ROOT / "src/presentation/keymap.h"
    sources = sorted(rt.glob("*.c")) + generated
    headers = files_id(rt.glob("*.h"))
    bank_id = sha(gen / "banks.h")

    def compile_one(source, window=False):
        translated = gen in source.parents
        flags = common + (["-O1"] if translated else ["-O2", "-Werror"])
        if window:
            flags += ["-DMKZ_FRONTEND", "-I", str(frontend), "-I", str(keyboard.parent), *sdl_c]
        key = digest(json.dumps([info, flags, headers, sha(source),
                                (bank_id if source == host else "") +
                                (sdl_id + sha(frontend / "r43_sdl.h") + sha(keyboard) if window else "")]).encode())
        obj = out / (source.parent.name + "-" + source.stem + "-" + key[:16] + ".o")
        if not obj.exists():
            tmp = obj.with_suffix(f".{os.getpid()}.tmp")
            try:
                run([cc, *flags, "-c", source, "-o", tmp], out, timeout=150)
                tmp.replace(obj)
            finally:
                tmp.unlink(missing_ok=True)
        return obj

    print("N64 C11 build", len(sources) + (1 if headless else 3), "units", info, flush=True)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        objs = list(pool.map(compile_one, sources))
    dest = binary(work)
    dest.parent.mkdir(exist_ok=True, parents=True)
    def link(target, window):
        entries = [compile_one(host, window)]
        if window:
            entries.append(compile_one(frontend / "r43_sdl.c", True))
        with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
            exe = Path(tmp) / target.name
            args = [p.name for p in objs + entries] + (sdl_link if window else [])
            run([cc, *args, *([] if WINDOWS else ["-lm"]), "-o", exe], out, timeout=180)
            exe.replace(target)
        print(target, flush=True)
        return sha(target)

    outputs = {dest.name: link(dest, False)}
    if not headless:
        player = binary(work, True)
        outputs[player.name] = link(player, True)
        if dll:
            target = dest.parent / dll.name
            if not target.exists() or sha(target) != sha(dll):
                atomic(target, dll.read_bytes())
            outputs[dll.name] = sha(dll)
            license_file = dll.parents[2] / "LICENSE.txt"
            if license_file.exists():
                shutil.copyfile(license_file, dest.parent / "SDL3-license.txt")
        if WINDOWS:
            for suffix, flag in (("", ""), (" (silent)", " --silent")):
                atomic(work / f"Play OpenMKZero N64{suffix}.cmd", (
                    '@echo off\r\nsetlocal DisableDelayedExpansion\r\npushd "%~dp0play" || exit /b 1\r\n'
                    f'OpenMKZero-N64.exe "..\\inputs\\{MEDIA["n64"]["filename"]}"{flag}\r\n'
                    'set "rc=%errorlevel%"\r\npopd\r\nif not "%rc%"=="0" pause\r\nexit /b %rc%\r\n'))
    receipt = {"sha256": sha(dest), "compiler": info, "translation": stats, "rom": sha(cart),
               "sources": source_id(), "binaries": outputs}
    save(dest.parent / "n64-build.json", receipt)
    return dest


def source_id():
    return files_id([*(N64 / "runtime").glob("*.[ch]"), *(N64 / "vr4300").glob("*.py"),
                     *(N64 / "frontend").glob("*.[ch]"),
                     N64 / "r4300.py", *(ROOT / "n64").glob("*.[ch]"), ROOT / "config/n64-us.json",
                     ROOT / "src/presentation/keymap.h", Path(__file__)])


def ready(work, window):
    cart = image(work, "n64")
    build = json.loads((work / "play/n64-build.json").read_bytes())
    if build["sources"] != source_id() or build["rom"] != sha(cart):
        raise ValueError("N64 build is stale, rerun build-n64")
    player = binary(work, window)
    verified(player, build["binaries"].get(player.name, "rebuild required"))
    if window and WINDOWS:
        verified(player.parent / "SDL3.dll", build["binaries"]["SDL3.dll"])
    return player, cart


def play(work, silent=False):
    player, cart = ready(work, True)
    args = [player, cart]
    if silent:
        args.append("--silent")
    return subprocess.call(args, cwd=player.parent)
