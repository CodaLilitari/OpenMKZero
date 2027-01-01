"""The native port: its registry, its checks against the original, and how much of the game it covers.

    port.py table                 read the PORT lines in port/: prototypes, addresses, the registry
    port.py coverage [--list]     count what is native
    port.py build                 build the checker in the work folder
    port.py images ROUTE...       copies of the game's memory for the trials
    port.py try [FILE,...]        start each routine on purpose in those images, original and native
    port.py compared [--list]     how much of the originals has run in a comparison
    port.py check ROUTE...        call by call during a run: original and native on the same memory
    port.py compare ROUTE...      whole runs: the game's memory after every process's turn
    port.py soak [LEVEL...]       the same with walks at random all over the levels: --seeds 1-9 for more of them
    port.py find ROUTE            the routine that makes the first difference of a compare
    port.py pin ROUTE...          write down what the original does there, for openmkzero.py check-native

A ROUTE is NAME, a file in checks/routes, or NAME:FRAMES. Nothing here writes game code or data into the
checkout. The checker is built from the player's own disc, as the recompiled player is.
"""
from __future__ import annotations

import argparse
import collections
import concurrent.futures
import csv
import functools
import hashlib
import json
import operator
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from work import PSY, ROOT, atomic, compiler, digest, files_id, run, save, sha, workspace
import psx
from media import prepare_psx

PORT = ROOT / "port"
CHECKER = {"registry.cpp", "trials.cpp", "trials_host.cpp"}     # only there,
PLAYER = {"alone.cpp", "extras.cpp", "helps.cpp", "picture.cpp"} # and only in the player without the originals (native.py)
MAP = ROOT / "symbols/us.tsv"
UNUSED = ROOT / "symbols/us-unused.tsv"          # what nothing on the disc calls or points to
LEVELS = ("bridge", "earth", "fire", "fortress", "prison", "temple", "water", "wind")
DEFINITION = re.compile(r"^PORT\((?:(\w+), )?([0-9a-f]{8})\) (.*?)(\w+)\((.*?)\) \{", re.M)
NOT_NEEDED = re.compile(r"^NOT_NEEDED\((?:([a-z]+), )?([0-9a-f]{8}(?: [0-9a-f]{8})*), .*\)$", re.M)
LEFT_OVER = re.compile(r"^LEFT_OVER\(\w+, (0x[0-9a-f]+), (0x[0-9a-f]+), .*\)$", re.M)
PLACEHOLDER = re.compile(r"\br(8[0-9a-f]{7})\b")


def definitions():
    """(level or 'main', address) -> (name, signature, file) for every native routine."""
    found, names = {}, {}
    for path in sorted(PORT.glob("*.cpp")):
        for m in DEFINITION.finditer(path.read_text(encoding="utf-8")):
            level, address, returns, name, arguments = m.groups()
            key = (level or "main", int(address, 16))
            if key in found or name in names:
                raise ValueError(f"{name} ({address}) is defined twice")
            if key[0] != "main" and key[0] not in LEVELS:
                raise ValueError(f"{path.name}: no level is called {level}")
            found[key] = (name, f"{returns}{name}({arguments})", path.name)
            names[name] = key
    return found


def routes_known():
    with MAP.open(encoding="utf-8", newline="") as f:
        return [(r["module"], int(r["address"], 16), int(r["bytes"]), r["kind"]) for r in csv.DictReader(f, delimiter="\t")]


def table(work):
    """Writes functions.h and table.inc into the work folder, and puts names in the sources.
    Placeholders (r800389b8) stand for routines without a native version. Once there is one, the
    sources get its name, and the compiler checks every call against its signature."""
    folder = work / "build/psx/port"
    folder.mkdir(parents=True, exist_ok=True)
    found = definitions()
    renamed = {f"r{a:08x}": name for (level, a), (name, _, _) in found.items() if level == "main"}
    used = set()
    for path in sorted([*PORT.glob("*.cpp"), PORT / "mkz.h"]):
        text = path.read_text(encoding="utf-8")
        new = PLACEHOLDER.sub(lambda m: renamed.get(m.group(0), m.group(0)), text)
        if new != text:
            atomic(path, new)
        used |= set(PLACEHOLDER.findall(new))
    own = {n for path in [*PORT.glob("*.cpp"), *PORT.glob("*.h")] if path.name not in ("mkz.h", "guest.h") for n in re.findall(r"^struct (\w+) \{", path.read_text(encoding="utf-8"), re.M)}
    said = set(re.findall(r"\w+", " ".join(signature for _, signature, _ in found.values())))
    lines = ["// Written by tools/port.py from the PORT lines. Do not edit.", "#pragma once",
             *(f"struct {n};" for n in sorted(own & said))]
    for (level, address), (name, signature, _) in sorted(found.items(), key=lambda i: (i[1][2], i[0][1])):
        lines.append(f"{signature};")
    lines.append("")
    for (level, address), (name, _, _) in sorted(found.items(), key=lambda i: (i[0][0] != "main", i[0])):
        lines.append(f"template <> inline constexpr u32 at<&{name}> = 0x{address:08x};")
    lines += ["", "// Not native yet: called by address, with whatever arguments the call has."]
    lines += [f"inline constexpr todo r{a}{{0x{a}}};" for a in sorted(used)]
    atomic(folder / "functions.h", "\n".join(lines) + "\n")
    rows = [f'ROUTINE({level.upper()}, 0x{address:08x}, {name}, "{file}")' for (level, address), (name, _, file) in
            sorted(found.items(), key=lambda i: (i[0][0] != "main", i[0]))]
    atomic(folder / "table.inc", "\n".join(["// Written by tools/port.py from the PORT lines. Do not edit.", *rows]) + "\n")
    answers = work / "checks/images/answers.txt"
    if answers.exists():
        wanted = {(m, int(a, 16)) for m, a in (line.split() for line in answers.read_text().splitlines())}
        for key, (name, signature, _) in found.items():
            if key in wanted and re.match(r"(\[\[noreturn\]\] )?void ", signature):
                print(f"warning: {name} ({key[1]:08x}) answers nothing, but the original's callers use its answer")
    print(f"{len(found)} native routines, {len(used)} placeholders")
    return found


def without_need():
    """What the port does without: routines nothing uses, and those the port says why (NOT_NEEDED)."""
    with UNUSED.open(encoding="utf-8", newline="") as f:
        unused = {(r["module"], int(r["address"], 16)) for r in csv.DictReader(f, delimiter="\t")}
    for path in PORT.glob("*.cpp"):
        unused |= {(level or "main", int(address, 16)) for level, some in NOT_NEEDED.findall(path.read_text(encoding="utf-8")) for address in some.split()}
    return unused


def map_functions(work):
    """Addresses and sizes of the game's own functions, for symbols/us.tsv."""
    rows = []
    for module, p in programs(work):
        for entry in p.entries:
            if module == "main" and entry >= 0x800abe7c:
                continue
            amid = 0x800a81dc <= entry < 0x800a9164 or 0x800a987c <= entry < 0x800a9cb8         # Sony's, between the parts of the driver
            kind = "game" if module != "main" or entry < 0x80090e70 else "sound" if 0x800a29e4 <= entry and not amid else "library"
            rows.append(f"{module}\t{entry:08x}\t{4 * len(p.functions[entry].body)}\t{kind}")
    atomic(MAP, "module\taddress\tbytes\tkind\n" + "\n".join(rows) + "\n")
    print(len(rows), "functions in", MAP)


def coverage(listing=False):
    found, unused = definitions(), without_need()
    total, done, spare = collections.Counter(), collections.Counter(), collections.Counter()
    size, native = collections.Counter(), collections.Counter()
    for module, address, length, kind in routes_known():
        if kind == "library":
            continue
        group = module if module != "main" else kind
        key = (module, address)
        if key in unused and key not in found:
            total[group] += 0
            spare[group] += 1
            continue
        total[group] += 1
        size[group] += length
        if key in found:
            done[group] += 1
            native[group] += length
        elif listing:
            print(f"{module} {address:08x} {length}")
    print(f"{'part':10} {'routines':>13} {'bytes':>17} {'':8} not needed")
    for group in total:
        print(f"{group:10} {done[group]:5} / {total[group]:5} {native[group]:7} / {size[group]:7}  {100 * native[group] / size[group]:5.1f}% {spare[group]:10}")
    print(f"{'together':10} {sum(done.values()):5} / {sum(total.values()):5} {sum(native.values()):7} / {sum(size.values()):7}  "
          f"{100 * sum(native.values()) / sum(size.values()):5.1f}% {sum(spare.values()):10}")


# ---- the checker -----------------------------------------------------------------------------------
CXX = ["-x", "c++", "-std=c++17", "-nostdinc++", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics"]      # no C++ library is needed


def wrapped_config(work):
    """The recompiler's settings with every routine of the game going through the registry."""
    config = json.loads((ROOT / "config/psx-us.json").read_bytes())
    levels = {name: {} for name in LEVELS}
    for module, address, _, kind in routes_known():
        key = f"0x{address:08x}"
        if module != "main":
            levels[module][key] = f"mkz_port_{module}"
        elif config["wrappers"].get(key) in (None, "mkz_transfer"):
            config["wrappers"][key] = "mkz_port"
    config["overlay_wrappers"] = levels
    path = work / "build/psx/port-config.json"
    text = json.dumps(config, indent=1).encode()
    if not path.exists() or path.read_bytes() != text:
        atomic(path, text)
    return path


# Loops that wait for an interrupt: the frame count, the disc, the sound driver. src/hooks.h has the other half.
WAITS = {0x800310d8, 0x8008565c, 0x800857b4}


def in_step(gen):
    """The generated code on a CPU that takes no time. Two versions of the game never take the same time,
    so a comparison of whole runs lets the clock move only where the game waits for it. Where a block's
    cycles were counted, it is noted that the block ran."""
    out = gen.with_name(gen.name + "-step-" + digest(repr((2, sorted(WAITS))).encode())[:8])
    done = out / "blocks.tsv"
    if not done.exists():
        out.mkdir(exist_ok=True)
        blocks, owner = [], None
        for path in sorted(gen.glob("*.[ch]")):
            lines = []
            for line in path.read_text(encoding="utf-8").splitlines():
                m = re.match(r"(?:static )?void f_(?:([a-z]+)_)?([0-9A-F]{8})(?:_reference)?\(psx_cpu \*c\) \{", line)
                if m:
                    owner = (m.group(1) or "main", m.group(2).lower())
                m = re.match(r"\s*c->cycles \+= (\d+);$", line)
                if m:
                    line = f"    MKZ_BLOCK({len(blocks)});"
                    blocks.append((*owner, m.group(1)))
                lines.append(re.sub(r"PSX_LOOP\(c, 0x([0-9a-fA-F]+)u\)", lambda m: f"MKZ_{'WAIT' if int(m.group(1), 16) in WAITS else 'LOOP'}(c, 0x{m.group(1)}u)", line))
            (out / path.name).write_text("\n".join(lines) + "\n", encoding="utf-8")
        done.write_text("\n".join("\t".join(b) for b in blocks) + "\n")
    return out


def programs(work):
    """The recompiler's analysis of the main program and of each level's."""
    sys.path.insert(0, str(PSY))
    from recomp import psxrecomp
    from recomp.mips import analysis, emit
    boot, _ = prepare_psx(work)
    image = analysis.Image.from_bytes(boot.read_bytes())
    base = int(psx.SPEC["overlay_base"], 0)
    overlays = []
    for name in LEVELS:
        blob = (work / "inputs/ovr" / f"{name}.ovr").read_bytes()
        overlays.append(psxrecomp.Overlay(name, blob, analysis.Image(base, blob, tables=image), set(), emit.Options(), {}, False))
    program, levels = psxrecomp.analyse_together(image, set(), {}, overlays)
    return [("main", program), *zip(LEVELS, levels)]


def answers_used(program, entry, func):
    """The routines this one calls and then looks at the answer of."""
    body, found = set(func.body), set()
    for a in func.body:
        if program.image.insn(a).op != "jal":
            continue
        seen, paths = set(), [a + 8]
        while paths:
            x = paths.pop()
            while x in body and x not in seen:
                seen.add(x)
                i = program.image.insn(x)
                slot = program.image.insn(x + 4) if i.has_delay_slot else None
                if 2 in i.reads or slot and 2 in slot.reads:
                    found.add(program.image.insn(a).target)
                    paths = []
                    break
                if 2 in i.writes or i.links or i.kind == "jr":
                    break
                if slot:
                    gone = 2 in slot.writes
                    if i.target in body and not gone:
                        paths.append(i.target)
                    if gone or i.ends_block:
                        break
                    x += 4
                x += 4
    return found


def choices(work):
    """What the trials choose from, read off the player's own program: the constants each routine is called
    with, and the variables and constants it looks at."""
    path = work / "checks/images/arguments.txt"
    if path.exists():
        return path
    size = {"lb": 1, "lbu": 1, "lh": 2, "lhu": 2, "lw": 4}
    found, used = collections.defaultdict(set), set()
    for module, program in programs(work):
        for entry, func in program.functions.items():
            me = (module, entry)
            used |= {(module if a >= 0x80130ff8 else "main", a) for a in answers_used(program, entry, func)}
            known, call, starts = {28: 0x800d75ac}, None, set(func.labels)
            for table in func.jump_tables.values():
                starts |= set(table.targets)
            for a in func.body:
                i = program.image.insn(a)
                if a in starts:
                    known = {28: 0x800d75ac}
                op, value = i.op, None
                if op == "lui":
                    value = i.uimm << 16
                elif op == "addiu" and i.rs in known:
                    value = known[i.rs] + i.imm
                elif op == "addiu" and i.rs == 0:
                    value = i.imm
                elif op == "ori" and (i.rs == 0 or i.rs in known):
                    value = known.get(i.rs, 0) | i.uimm
                elif op == "addu" and i.rt == 0 and i.rs in known:
                    value = known[i.rs]
                elif op == "addu" and i.rs == 0 and (i.rt == 0 or i.rt in known):
                    value = known.get(i.rt, 0)
                if op in size:
                    if i.rs in known:
                        found[me].add(("G", (known[i.rs] + i.imm) & 0xffffffff, size[op]))
                    elif i.rs not in (0, 29) and 0 <= i.imm < 0x420:
                        found[me].add(("F", i.imm, size[op]))
                if op in ("slti", "sltiu") or op == "addiu" and i.rs == 0 or op == "addiu" and i.rs not in (28, 29) and i.rs not in known:
                    found[me] |= {("C", i.imm & 0xffffffff, 0), ("C", -i.imm & 0xffffffff, 0)}
                elif op in ("andi", "xori", "ori") and i.uimm:
                    found[me].add(("C", i.uimm, 0))
                for r in i.writes:
                    known.pop(r, None)
                if value is not None:
                    known[i.rt if op != "addu" else i.rd] = value & 0xffffffff
                if call is not None:
                    where = (module if call >= 0x80130ff8 else "main", call)
                    found[where] |= {("A", r - 4, known[r]) for r in range(4, 8) if r in known}
                    known = {r: v for r, v in known.items() if 16 <= r < 24 or r >= 28}
                call = i.target if op == "jal" else None
    path.parent.mkdir(parents=True, exist_ok=True)
    order = ("main", *LEVELS)
    with path.open("w") as f:
        for (module, entry), items in sorted(found.items(), key=lambda x: (order.index(x[0][0]), x[0][1])):
            f.write(f"R {order.index(module):x} {entry:x}\n")
            for kind, x, y in sorted(items):
                if kind != "G" or 0x80010000 <= x < 0x80200000:
                    f.write(f"{kind} {x:x} {y:x}\n")
    path.with_name("answers.txt").write_text("".join(f"{module} {a:08x}\n" for module, a in sorted(used)))
    return path


def compares(work):
    """What each routine holds against a number or against something else, for the hunt: where that stands, as a way over pointers from a
    fixed address or from an argument, and the number. Those of the routines it calls come after its own. First the variables: fixed
    addresses that somebody writes to."""
    path = work / "checks/images/compares.txt"
    if path.exists():
        return path
    size = {"lb": 1, "lbu": 1, "lh": 2, "lhu": 2, "lw": 4}
    order = ("main", *LEVELS)
    own, calls, written = collections.defaultdict(set), collections.defaultdict(list), set()

    def study(module, program, entry, func):
        insn, body, me = program.image.insn, set(func.body), (module, entry)
        most = max([len(t.targets) for t in func.jump_tables.values()], default=0)
        tables = {t for table in func.jump_tables.values() for t in table.targets}

        def note(o, value, against=None):
            """o is compared with value, or with value more than what stands in against."""
            if o is None:
                return
            if o[0] == "plus":
                note(o[1], value - o[2], against)
            elif o[0] == "minus" and against is None:
                note(o[1], value, o[2])
                note(o[2], -value, o[1])
            elif o[0] == "and" and against is None:
                own[me] |= {(~o[2] & 0xffffffff, value & o[2], o[1], None), (~o[2] & 0xffffffff, o[2], o[1], None)}
            elif o[0] in ("at", "of", "arg"):
                if against is not None and against[0] == "plus":
                    value, against = value + against[2], against[1]
                if against is None or against[0] in ("at", "of", "arg"):
                    own[me].add((0, value & 0xffffffff, o, against))

        def both(x, y, values):
            if y is None or x is None:
                return
            if y[0] == "is":
                for v in values:
                    note(x, y[1] + v)
            elif x[0] == "is":
                for v in values:
                    note(y, x[1] - v)
            else:
                for v in values:
                    note(x, v, y)
                    note(y, -v, x)

        def step(i, now):
            """What an instruction leaves behind in now: register -> what is known of it."""
            get = lambda r: ("is", 0) if r == 0 else now.get(r)
            op, x, y, to, value = i.op, get(i.rs), get(i.rt), i.rt, None
            if op == "lui":
                value = ("is", i.uimm << 16)
            elif op in ("addiu", "addi") and x:
                value = ("is", x[1] + i.imm & 0xffffffff) if x[0] == "is" else ("plus", x[1], x[2] + i.imm) if x[0] == "plus" else ("plus", x, i.imm)
            elif op == "ori" and x and x[0] == "is":
                value = ("is", x[1] | i.uimm)
            elif op == "andi" and x and x[0] in ("at", "of", "arg"):
                value = x if i.uimm in (0xff, 0xffff) else ("and", x, i.uimm)
            elif op == "xori" and x:
                note(x, i.uimm)
            elif op in ("addu", "or", "add"):
                to = i.rd
                value = x if y == ("is", 0) else y if x == ("is", 0) else None
                if op == "addu" and x and y and value is None:
                    if x[0] == y[0] == "is":
                        value = ("is", x[1] + y[1] & 0xffffffff)
            elif op == "subu" and x and y:
                to = i.rd
                value = ("plus", x, -y[1]) if y[0] == "is" and x[0] in ("at", "of", "arg") else ("minus", x, y) if x[0] != "is" else None
            elif op == "sll" and y and i.shamt in (16, 24):
                to, value = i.rd, ("high", y)
            elif op in ("sra", "srl") and y and y[0] == "high" and i.shamt in (16, 24):
                to, value = i.rd, y[1]
            elif op in ("slti", "sltiu"):
                note(x, i.imm)
                note(x, i.imm - 1)
                note(x, -1)                                     # with or without a sign
                if most and x and i.imm <= 80:
                    for v in range(i.imm):
                        note(x, v)
            elif op in ("slt", "sltu"):
                both(x, y, (-1, 0, 1))
                if x and y and "is" not in (x[0], y[0]):
                    note(x, -1)
                    note(y, -1)
                if x == ("is", 0) and y:
                    note(y, 0)
                    note(y, 1)
            elif op in size:
                if x and x[0] == "is":
                    value = ("at", x[1] + i.imm & 0xffffffff, size[op])
                elif x and x[0] == "plus" and x[1][0] in ("at", "of", "arg"):
                    value = ("of", x[1], x[2] + i.imm, size[op])
                elif x and x[0] in ("at", "of", "arg"):
                    value = ("of", x, i.imm, size[op])
                if i.rs == 29:
                    value = now.get(("slot", i.imm))
            elif op == "sw" and i.rs == 29:
                now[("slot", i.imm)] = get(i.rt)
            elif op in ("sw", "sh", "sb") and x and x[0] == "is":
                written.add((order.index(module), x[1] + i.imm & 0xffffffff))
            for r in i.writes:
                now.pop(r, None)
            if value is not None and to:
                now[to] = value

        first = {28: ("is", 0x800d75ac), **{r: ("arg", r - 4) for r in range(4, 8)}}
        states, open_ = {entry: first}, [entry]

        def go(a, now):
            if a not in body:
                return
            if a not in states:
                states[a] = dict(now)
                open_.append(a)
            else:
                both_ = {r: v for r, v in states[a].items() if now.get(r) == v}
                if both_ != states[a]:
                    states[a] = both_
                    open_.append(a)

        while open_:
            a = open_.pop()
            now = dict(states[a])
            while a in body:
                i = insn(a)
                if not i.has_delay_slot:
                    step(i, now)
                    a += 4
                else:
                    if i.op in ("beq", "bne") and (i.rs or i.rt):
                        x, y = (("is", 0) if r == 0 else now.get(r) for r in (i.rs, i.rt))
                        both(x, y, (0, 1))
                    elif i.op in ("blez", "bgtz"):
                        for v in (-1, 0, 1):
                            note(now.get(i.rs), v)
                    elif i.op in ("bltz", "bgez", "bltzal", "bgezal"):
                        for v in (-1, 0):
                            note(now.get(i.rs), v)
                    step(insn(a + 4), now)
                    if i.links:
                        if i.target is not None:
                            calls[me].append(((module if i.target >= 0x80130ff8 else "main", i.target), {r - 4: now[r] for r in range(4, 8) if now.get(r)}))
                        now = {r: v for r, v in now.items() if isinstance(r, tuple) or 16 <= r < 24 or r >= 28}
                    elif i.kind == "jr" or i.op == "jr":
                        for t in tables:
                            go(t, now)
                        break
                    else:
                        go(i.target, now)
                        if i.ends_block:
                            break
                    a += 8
                if a in func.labels or a in tables:
                    go(a, now)
                    break

    for module, program in programs(work):
        for entry, func in program.functions.items():
            study(module, program, entry, func)

    def put(o, given):
        """The same place as the caller sees it. None if he does not know."""
        if o is None or o[0] == "at":
            return o
        if o[0] == "arg":
            return given.get(o[1]) if given is not None else o
        base = put(o[1], given)
        if base is None:
            return None
        if base[0] == "is":
            return ("at", base[1] + o[2] & 0xffffffff, o[3])
        if base[0] == "plus":
            return ("of", base[1], base[2] + o[2], o[3]) if base[1][0] in ("at", "of", "arg") else None
        return ("of", base, o[2], o[3]) if base[0] in ("at", "of", "arg") else None

    def way(o):
        """A fixed address or an argument, and the steps from there."""
        steps = []
        size_ = o[-1] if o[0] != "arg" else 4
        while o[0] == "of":
            steps.append(o[2])
            o = o[1]
        return (0 if o[0] == "at" else 1), o[1], size_, steps[::-1]

    def all_of(me, deep):
        found = set(own.get(me, ()))
        if deep:
            for callee, given in calls.get(me, ()):
                for keep, value, x, y in all_of(callee, deep - 1):
                    a, b = put(x, given), put(y, given) if y else None
                    if a and a[0] in ("at", "of", "arg") and (y is None or b and b[0] in ("at", "of", "arg")):
                        found.add((keep, value, a, b))
        return found

    lines = []
    for me in sorted(set(own) | set(calls), key=lambda m: (order.index(m[0]), m[1])):
        mine = own.get(me, set())
        rows = [(0, c) for c in mine] + [(1, c) for c in all_of(me, 2) - mine]
        good = []
        for later, (keep, value, a, b) in rows:
            text = []
            for o in (a, b):
                if o is None:
                    text.append("-")
                    continue
                kind, base, n, steps = way(o)
                if kind == 0 and not 0x80010000 <= base < 0x80200000 or len(steps) > 4 or not all(-0x8000 <= x < 0x10000 for x in steps):
                    break
                if set(steps[:-1]) & {0x3e4, 0x98}:             # in a script or a picture's file: nobody changes those
                    break
                text.append(f"{kind} {base:x} {n} {len(steps)}" + "".join(f" {x}" for x in steps))
            if len(text) == 2:
                good.append(f"W {later} {keep:x} {value:x} {text[0]} {text[1]}")
        if good:
            lines += [f"R {order.index(me[0]):x} {me[1]:x}", *sorted(good)]
    path.write_text("\n".join([*(f"S {m:x} {a:x}" for m, a in sorted(written) if 0x80010000 <= a < 0x80200000), *lines]) + "\n")
    return path


def build(work, jobs=2, quiet=False):
    if quiet and os.getenv("OPENMKZERO_PLAYER"):                # one that was built before, while the sources go on
        return Path(os.environ["OPENMKZERO_PLAYER"])
    table(work)
    made = work / "build/psx/port"
    boot, _ = prepare_psx(work)
    cc = compiler()
    gen = in_step(psx.generate(work, boot, wrapped_config(work)))
    rt = PSY / "runtime"
    bios = psx.bios_source(work)
    out = work / "build/psx/obj"
    out.mkdir(parents=True, exist_ok=True)
    common = ["-fwrapv", "-fno-strict-aliasing", "-I", str(rt), "-I", str(gen), "-I", str(ROOT / "src")]
    if psx.WINDOWS:
        common.append("-D_CRT_SECURE_NO_WARNINGS")
    skip = {"game_none.c", "play.c", "gpu_hw.c", "png_io.c", "bios.c", "cpu.c", "memory.c"}
    # A fault of the guest ends a trial instead of the run: everybody's calls to psx_stop go to mkz_stop in trials.cpp, which
    # passes them on otherwise. Only cpu.c, which has the real one, and trials.cpp keep the name.
    cpu = (rt / "cpu.c").read_text(encoding="utf-8")
    cpu = re.sub(r"(?m)^( +)psx_stop\(PSX_STOP_", r"\1mkz_stop(PSX_STOP_", cpu)
    cpu = cpu.replace('#include "runtime.h"', '#include "runtime.h"\nPSX_NORETURN void mkz_stop(psx_stop_kind kind, uint32_t pc, const char *fmt, ...);', 1)
    # Native code reads and writes the 1 KB scratchpad directly. And a trial wants to know whether the original
    # went astray: read through a null pointer, or from where nothing is.
    memory = (rt / "memory.c").read_text(encoding="utf-8").replace("static uint8_t scratchpad[", "uint8_t scratchpad[", 1)
    memory = re.sub(r"(?m)^((?:uint32_t psx_read|void psx_write)_slow\([^)]*\) \{)$", r"\1\n    mkz_strayed(address);", memory)
    memory = memory.replace('#include "devices.h"', '#include "devices.h"\n#include "hooks.h"', 1)
    for name, text in (("cpu.c", cpu), ("memory.c", memory)):
        if not (made / name).exists() or (made / name).read_text(encoding="utf-8") != text:
            atomic(made / name, text)
    sources = [bios, made / "cpu.c", made / "memory.c", *(s for s in sorted(rt.glob("*.c")) if s.name not in skip), *sorted((ROOT / "src").glob("*.c")),
               *sorted(gen.glob("*.c")), *(s for s in sorted(PORT.glob("*.cpp")) if s.name not in PLAYER)]
    headers = {True: files_id([*PORT.glob("*.h"), *PORT.glob("*.inc"), made / "functions.h", made / "table.inc", *rt.glob("*.h")]), False: files_id([*rt.glob("*.h"), *(ROOT / "src").glob("*.h")])}
    info = subprocess.check_output([cc, "--version"], text=True, timeout=15).splitlines()[0]

    def compile_one(source):
        native = source.suffix == ".cpp"
        args = [*(CXX if native else ["-std=c11"]), *common]
        if source.parent == gen:
            args += ["-O1", "-w", "-include", str(ROOT / "src/hooks.h")]
        else:
            args += ["-O2", "-g1"]
        if native:
            args += ["-Wall", "-Wextra", "-Wno-unused-parameter", "-I", str(PORT), "-I", str(made)]
        if source.name not in ("cpu.c", "trials.cpp"):
            args.append("-Dpsx_stop=mkz_stop")
        seen = headers[native] if not (native and source.name != "routines.cpp") else files_id([*PORT.glob("*.h"), *PORT.glob("*.inc"), made / "functions.h", *rt.glob("*.h")])
        key = digest(json.dumps([info, args, seen, sha(source)]).encode())
        obj = out / f"{source.stem}-{key[:18]}.o"
        if not obj.exists():
            tmp = obj.with_suffix(f".{os.getpid()}.tmp")
            try:
                run([cc, *args, "-c", source, "-o", tmp], out)
                tmp.replace(obj)
            finally:
                tmp.unlink(missing_ok=True)
        return obj

    target = work / "play" / ("OpenMKZero-port" + psx.EXE)
    target.parent.mkdir(exist_ok=True, parents=True)
    if not target.exists():                                     # the first time takes some minutes
        print(f"Building the checker: {len(sources)} units with {info}", flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = list(pool.map(compile_one, sources))
    run([cc, *(o.name for o in objects), *(["-lws2_32"] if psx.WINDOWS else ["-lm", "-pthread", "-rdynamic"]), "-o", target], out)
    if not quiet:
        print(target)
    return target


def player_alone(work):
    if os.getenv("OPENMKZERO_ALONE"):
        return Path(os.environ["OPENMKZERO_ALONE"])
    import native
    check = native.names(work)[0]
    try:
        native.validate(work, [check])
    except (OSError, ValueError, KeyError, TypeError):
        return native.build(work, jobs=2, headless=True)[0]
    return check


def card_for(folder, kind):
    """new: the player makes it, formatted and empty. blank: never formatted. full: another game's files are all over it."""
    if kind not in ("new", "blank", "full"):
        raise ValueError(f"Expected a new, blank or full memory card, got {kind!r}")
    path = folder / "card.mcd"
    path.unlink(missing_ok=True)
    if kind == "blank":
        path.write_bytes(bytes(0x20000))
    elif kind == "full":
        frame = lambda data: data.ljust(127, b"\0") + bytes([functools.reduce(operator.xor, data)])
        head = frame(b"MC")
        used = [frame(struct.pack("<IIH", 0x51, 0x2000, 0xffff) + b"BASLUS-00000NOTHING%02d" % n) for n in range(15)]
        path.write_bytes(b"".join([head, *used, *[frame(b"\xff" * 4)] * 20, b"\xff" * 128 * 27, head]).ljust(0x20000, b"\0"))
    return path


def route_file(work, name):
    script = ROOT / "checks/routes" / (name + ".txt")
    return script if script.is_file() else work / "checks/soak" / (name + ".txt")


def start(work, binary, route, folder, *options, frames=None):
    name, _, count = route.partition(":")
    script = route_file(work, name)
    text = script.read_text(encoding="utf-8")
    header = dict(re.findall(r"^# (\w+): (.+)$", text, re.M))
    header["change"] = " ".join(re.findall(r"^# change: (.+)$", text, re.M))
    boot, disc = prepare_psx(work)
    frames = frames or int(count or header["frames"])
    cmd = [*psx.player_args(work, binary, boot, disc), "--frames", str(frames), "--input", str(script), "--waits", "1000000",
           "--instant-cd", "--disable-device", "sio0,irq,dma,timers,cdrom,gpu,mdec,spu", "--option", "services=native", "--option", "clock=still",
           "--report", str(folder / "report.txt"), "--frame", str(folder / "last.ppm")]
    if "card" in header:                                        # each run has a memory card of its own
        cmd += ["--card", str(card_for(folder, header["card"]))]
    for item in [*options, *(f"{k}={v}" for k, v in header.items() if v and k in ("level", "movies", "health", "change"))]:
        cmd += ["--option", item]
    return subprocess.run(cmd, cwd=folder, capture_output=True, text=True, errors="replace")


class IncompleteReplay(ValueError):
    """The run cannot establish either agreement or divergence."""


def completed(process, report, frames):
    text = report.read_text(errors="replace") if report.is_file() else ""
    end = re.search(r"^virtual time: \d+ cycles, (\d+) frames$", text, re.M)
    # Both players report a frame-budget stop as exit 6, even on success.
    if process.returncode != 6 or not text.startswith("stop: budget used up at ") or not end or int(end[1]) != frames:
        detail = (process.stderr or "").strip()[-300:] or " ".join(text.splitlines()[:2]) or "no report"
        raise IncompleteReplay(f"{report.parent.name} expected {frames} frames, exit {process.returncode}. {detail}")
    return text


def replay(work, binary, route, folder, *options, trace=None):
    """Require a fresh, complete run. Diagnostic dumps from start() may stop early."""
    name, _, count = route.partition(":")
    if not count:
        limit = re.search(r"^# frames: (\d+)$", route_file(work, name).read_text(encoding="utf-8"), re.M)
        count = limit[1] if limit else ""
    if not count.isdecimal() or int(count) <= 0:
        raise ValueError(f"Missing or invalid frame budget for {route}")
    frames = int(count)
    report = folder / "report.txt"
    report.unlink(missing_ok=True)
    if trace is not None:
        trace.unlink(missing_ok=True)
        options = (*options, f"trace={trace}")
    process = start(work, binary, route, folder, *options, frames=frames)
    try:
        text = completed(process, report, frames)
        if trace is not None:
            size = trace.stat().st_size if trace.is_file() else 0
            if not size or size % LINE.size:
                raise IncompleteReplay(f"Missing or truncated {trace.name} ({size} bytes)")
    except IncompleteReplay as exc:
        raise IncompleteReplay(f"{route} incomplete. {exc}") from exc
    return process, text


def check(work, routes, only=None):
    """Every routine the routes reach, its original and its native version on the same memory."""
    binary = build(work, quiet=True)
    together, bad = {}, 0
    summary = work / "checks/port/check.json"
    summary.unlink(missing_ok=True)
    expected = {name for name, _, _ in definitions().values()}
    for route in routes:
        folder = work / "checks/port" / route.replace(":", "-")
        folder.mkdir(parents=True, exist_ok=True)
        table, blocks = folder / "routines.tsv", folder / "routines.tsv.blocks"
        table.unlink(missing_ok=True)
        blocks.unlink(missing_ok=True)
        options = ["port=check", f"port-report={table}"] + ([f"only={only}"] if only else [])
        p, text = replay(work, binary, route, folder, *options)
        (folder / "differences.txt").write_text(p.stderr, encoding="utf-8")
        print(route, text.splitlines()[0])
        if not table.is_file() or not blocks.is_file() or not blocks.stat().st_size:
            raise IncompleteReplay(f"{route} is missing routine results or block coverage")
        with table.open(encoding="utf-8", newline="") as stream:
            rows = list(csv.DictReader(stream, delimiter="\t"))
        if (len(rows) != len(expected) or {r.get("name") for r in rows} != expected
                or any(not r.get("address") or not r.get("module") for r in rows)):
            raise IncompleteReplay(f"{route} has an incomplete routine table")
        for r in rows:
            have = together.setdefault((r["module"], r["address"], r["name"]), collections.Counter())
            for k in ("calls", "checks", "differences", "waits"):
                if not (r.get(k) or "").isdecimal():
                    raise IncompleteReplay(f"{route} has an invalid {k} count for {r['name']}")
                have[k] += int(r[k])
        print(f"  {sum(int(r['calls']) for r in rows)} calls, {sum(int(r['checks']) for r in rows)} compared, "
              f"{sum(1 for r in rows if int(r['differences']))} routines differ")
        if "differs" in p.stderr or any(int(r["differences"]) for r in rows):
            bad += 1
            print("\n".join(p.stderr.splitlines()[:60]))
        else:
            remember(work, [blocks])
    never = [n for (_, _, n), c in together.items() if not c["calls"]]
    print(f"{len(together) - len(never)} of {len(together)} native routines were called, "
          f"{sum(1 for c in together.values() if c['checks'])} compared, {sum(1 for c in together.values() if c['differences'])} differ")
    if not any(c["checks"] for c in together.values()):
        raise IncompleteReplay("No routine was compared")
    save(summary, {n: dict(c) for (_, _, n), c in together.items()})
    return bad


LINE = struct.Struct("<QIIII")
MARK = 5000                                                     # turns


def turn_at(path, index):
    with path.open("rb") as f:
        f.seek(index * LINE.size)
        return LINE.unpack(f.read(LINE.size))


def first_difference(original, native):
    """Compare validated traces in blocks. A full game has millions of turns.
    An unmatched tail with no differing turn is checked by the caller."""
    with original.open("rb") as a, native.open("rb") as b:
        base = 0
        while True:
            left, right = a.read(MARK * LINE.size), b.read(MARK * LINE.size)
            if left != right:
                pairs = zip(LINE.iter_unpack(left), LINE.iter_unpack(right))
                return next((base + n for n, (x, y) in enumerate(pairs) if x != y), None)
            if not left:
                return None
            base += MARK


def names_at():
    return {(level, a): name for (level, a), (name, _, _) in definitions().items()}


def images(work, routes, first, step, count):
    """Copies of the game's memory during a run of the original, for the trials."""
    binary = build(work, quiet=True)
    folder = work / "checks/images"
    folder.mkdir(parents=True, exist_ok=True)
    for route in routes:
        sub = work / "checks/port" / route.replace(":", "-")
        sub.mkdir(parents=True, exist_ok=True)
        name = route.partition(":")[0]
        for old in folder.glob(name + "-*.ram"):
            old.unlink()
        start(work, binary, route, sub, "port=off", f"images={first}/{step}/{count}:{folder / name}")
        print(route, len(list(folder.glob(name + "-*.ram"))), "images")


DIFFICULTY, POINTS, LIVES, LOCKS, THINGS = 0x800d7df6, 0x800d7dc4, 0x800d7d48, 0x800d7ee4, 0x800ace28     # of the game


def wander(name, level, frames, seed, change=None, first=700, roams=False, folder=None):
    """A route through a level: he goes on to the right most of the time, and does everything he can."""
    import random
    chance = random.Random(f"{name} {level} {seed}")
    pick = lambda choices: chance.choices(list(choices), weights=list(choices.values()))[0]
    high, low, kick, high_kick, block, use, run, turn = "square", "cross", "circle", "triangle", "r1", "l1", "r2", "l2"
    lines, at = [f"{t} start 6" for t in range(60, 300, 60)], first
    changes, next_change = change.split() if change else [], first + 200
    dies = roams and chance.random() < 0.4
    if roams:                                                   # how hard it is, what he has learnt, and lives enough to go on
        hard, points = chance.randrange(10), chance.choice([0, 300, 2000, 20000, 20000])
        changes += [f"300:{DIFFICULTY:#x}.2={hard}", f"310:{POINTS:#x}={points}", f"320:{LIVES:#x}=50"]
        changes += [f"{330 + n}:{THINGS + 4 * n:#x}={chance.randrange(1, 12)}" for n in range(3)]

    def press(buttons, length, wait=0):
        nonlocal at
        lines.append(f"{at} {buttons} {length}")
        at += length + wait

    while at < frames:
        if roams and at >= next_change:                         # somewhere else in the level, or his foe is as good as beaten
            changes.append(pick({f"{at}:floor={chance.randrange(1000)}": 16, f"{at}:foe={chance.randint(1, 40)}": 4, f"{at}:{LOCKS:#x}={chance.randrange(8)}": 1}))
            next_change = at + chance.randint(150, 700)
        on, back = ("right", "left") if chance.random() < (0.6 if roams else 0.8) else ("left", "right")
        what = pick({"walk": 30, "run": 10, "leap": 11, "blows": 26, "kicks": 12, "crouch": 9, "block": 7, "special": 30 if roams else 12, "wait": 4,
                     "climb": 3, "turn": 5, "use": 5, "things": 1 if roams else 0, "pause": 1 if roams else 0})
        if what == "walk":
            press(on, chance.randint(20, 150), 2)
        elif what == "run":
            press(f"{on}+{run}", chance.randint(30, 120), 2)
        elif what == "leap":
            press(pick({f"up+{on}": 5, "up": 2, f"up+{back}": 1}), chance.randint(5, 14), chance.randint(4, 24))
            if chance.random() < 0.3:
                press(turn, 4, chance.randint(1, 8))
            if chance.random() < 0.6:
                press(pick({high_kick: 2, kick: 2, low: 2, high: 1}), 5, 30)
        elif what == "blows":
            for _ in range(chance.randint(1, 8)):
                press(pick({high: 6, low: 5, f"down+{high}": 2, f"down+{low}": 1}), 5, chance.randint(3, 9))
        elif what == "kicks":
            for _ in range(chance.randint(1, 3)):
                press(pick({kick: 4, high_kick: 4, f"{back}+{kick}": 2, f"{back}+{high_kick}": 2, f"down+{kick}": 2, f"down+{high_kick}": 2, f"{on}+{kick}": 1}), 6, chance.randint(14, 34))
        elif what == "crouch":
            press("down", chance.randint(10, 50))
            press(pick({f"down+{high}": 3, f"down+{kick}": 2, f"down+{high_kick}": 2, f"down+{block}": 2, f"down+{use}": 2, f"down+{turn}": 1}), 6, 12)
        elif what == "block":
            press(block, chance.randint(10, 70), 2)
            if chance.random() < 0.4:
                press(f"{block}+{turn}", 6, 16)
        elif what == "special":
            # Directions and a button, all within 20 or 60 ticks: ice ahead, a statue, ice up and at the floor, the run, the blast and
            # the last uppercut. Or three buttons at once, away from where he looks: he slides.
            order, button = pick({("down on", low): 5, ("down back", low): 2, ("down on", high_kick): 3, ("down back", kick): 3, ("down on on", high): 2,
                                  ("on back back", high): 2, ("on down on", high): 1, ("", f"{back}+{block}+{low}+{kick}"): 3, ("", f"{back}+{block}+{high}+{low}"): 2})
            for way in order.split():
                press({"on": on, "back": back}.get(way, way), 3, 1)
            press(button, 5, 34)
        elif what == "climb":
            press(pick({"up": 2, "down": 1}), chance.randint(20, 90), 2)
        elif what in ("turn", "use"):
            press(turn if what == "turn" else use, 5, chance.randint(4, 20))
        elif what == "things":                                  # he looks at what he has, and may use one
            press("select", 5, 30)
            for _ in range(chance.randint(1, 6)):
                press(pick({"left": 2, "right": 3, "up": 1, "down": 1, low: 2, kick: 1}), 4, 12)
            press("select", 5, 20)
        elif what == "pause":
            press("start", 5, chance.randint(20, 60))
            press("start", 5, 20)
        else:
            at += chance.randint(10, 60)
    path = (folder or ROOT / "checks/routes") / (name + ".txt")
    header = f"# US PlayStation, a walk at random through level {level} (tools/port.py wander, seed {seed}).\n# frames: {frames}\n# level: {level}\n# movies: off\n"
    if not dies:
        header += "# health: keep\n"
    for n in range(0, len(changes), 8):                         # the player reads lines of up to 255 letters
        header += f"# change: {' '.join(changes[n:n + 8])}\n"
    path.write_text(header + "\n".join(lines) + "\n", encoding="utf-8")
    if not folder:
        print(path.name, len(lines), "lines")


def try_out(work, only=None, trials=20, seed=None, files=None, loud=False, jobs=2, folder=None, hunt=None):
    """Start routines on purpose, original and native, in copies of the game's memory (port/trials.cpp)."""
    binary = build(work, quiet=True)
    folder = Path(folder) if folder else work / "checks/images"
    for known in (choices(work), compares(work)):
        if folder != work / "checks/images":
            (folder / known.name).write_bytes(known.read_bytes())
    limits(folder)
    if files:
        only = ",".join(name for name, _, f in definitions().values() if f.rpartition(".")[0] in files.split(","))
    boot, disc = prepare_psx(work)
    base = [*psx.player_args(work, binary, boot, disc), "--disable-device", "sio0,irq,dma,timers,cdrom,gpu,mdec,spu"]
    options = ["services=native", f"try={folder}", f"trials={trials}"]
    if only:
        options.append(f"only={only}")
    if seed is not None:
        options.append(f"seed={seed}")
    if loud:
        options.append("loud=1")
    if hunt:
        options.append(f"hunt={hunt}")
    results = work / "checks/trials"
    results.mkdir(parents=True, exist_ok=True)
    name = f"{os.getpid()}-"                                    # several can run at a time

    def one(part):
        cmd = [*base]
        for o in [*options, f"part={part}/{jobs}", f"try-report={results / f'{name}{part}.tsv'}"]:
            cmd += ["--option", o]
        with (results / f"{name}{part}.txt").open("w") as out:           # to look at while it runs
            return subprocess.run(cmd, cwd=results, stdout=out, stderr=subprocess.PIPE, text=True, errors="replace")

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        done = list(pool.map(one, range(jobs)))
    for part, p in enumerate(done):
        text = (results / f"{name}{part}.txt").read_text(errors="replace")
        for place in sorted(set(re.findall(r"crashes at ([0-9a-f]+)", text))):
            line = subprocess.run(["addr2line", "-C", "-e", binary, "0x" + place], capture_output=True, text=True).stdout if shutil.which("addr2line") else ""
            text = text.replace(f"crashes at {place}", "crashes at " + (Path(line.partition(" ")[0].strip()).name or place))
        print(text, end="")
        if p.returncode not in (0, 1):
            print("the checker stopped:", p.returncode, p.stderr[-800:])
    rows = []
    for part in range(jobs):
        rows += [line.split("\t") for line in (results / f"{name}{part}.tsv").read_text().splitlines()]
    order = ("main", *LEVELS)
    size = {(m, a): n for m, a, n, _ in routes_known()}
    never = [r for r in rows if r[4] == "0"]
    print(f"{len(rows)} routines tried {sum(int(r[3]) for r in rows)} times, {sum(int(r[4]) for r in rows)} compared; "
          f"{sum(1 for r in rows if r[5] != '0')} differ, {len(never)} never got through")
    if never:
        print("  never:", " ".join(r[2] for r in never[:40]))
    remember(work, [results / f"{name}{part}.tsv.blocks" for part in range(jobs)])
    for path in results.glob(name + "*"):
        path.unlink()
    return any(r[5] != "0" for r in rows)


# Reasons to leave a routine out of the trials that are none for a hunt, which starts it as the process that runs it in play
ENDLESS = "never ends|waits for the hero|waits for the lift|goes on as|goes on in|end of the hero|as long as|can end|takes a while|another process|it is a scene|end of a fight"


def limits(folder):
    """What the sources say about arguments (LIMITS), for the trials."""
    found = definitions()
    level = {address: module for module, address in found}
    size = {(module, address): size for module, address, size, _ in routes_known()}
    lines = []
    for path in sorted(PORT.glob("*.cpp")):
        for m in re.finditer(r"^LIMITS\((?:(\w+), )?([0-9a-f]{8}), (.*)\)$", path.read_text(encoding="utf-8"), re.M):
            for item in m.group(3).split(", "):
                n, _, span = item.partition(": ")
                low, _, high = span.partition("..")
                module = ("main", *LEVELS).index(m.group(1) or level[int(m.group(2), 16)])
                lines.append(f"L {module:x} {int(m.group(2), 16):x} {int(n)} {int(low, 0) & 0xffffffff:x} {int(high, 0) & 0xffffffff:x}")
        for m in re.finditer(r"^NOT_TRIED\((?:(\w+), )?([0-9a-f]{8}), (.*)\)$", path.read_text(encoding="utf-8"), re.M):
            name, address = m.group(1) or level[int(m.group(2), 16)], int(m.group(2), 16)
            module = ("main", *LEVELS).index(name)
            lines.append(f"L {module:x} {address:x} 99 {2 if re.search(ENDLESS, m.group(3)) else 1} {size.get((name, address), 4):x}")
    for path in sorted([*PORT.glob("*.h"), *PORT.glob("*.cpp")]):
        for m in re.finditer(r"(?m)^VALUES\((0x8[0-9a-f]{7}), (-?\w+)\.\.(-?\w+)\)$", path.read_text(encoding="utf-8")):
            lines.append(f"V {m.group(1)} {int(m.group(2), 0) & 0xffffffff:x} {int(m.group(3), 0) & 0xffffffff:x}")
        for m in re.finditer(r"GLOBAL\((ptr<.*?>|\w+), (\w+), (0x8[0-9a-f]{7})\)", path.read_text(encoding="utf-8")):
            if m.group(1).startswith("ptr<") or m.group(1) == "addr":
                lines.append(f"P {m.group(3)}")
            elif m.group(2) in ("mesh_count", "wall_count", "floor_count", "rope_count", "place_count", "marker_count", "path_count", "process_count", "level"):
                lines.append(f"K {m.group(3)}")
    (folder / "limits.txt").write_text("\n".join(lines) + "\n")


def blocks_of(work):
    boot, _ = prepare_psx(work)
    gen = in_step(psx.generate(work, boot, wrapped_config(work)))
    return [line.split("\t") for line in (gen / "blocks.tsv").read_text().splitlines()], gen.name


def remember(work, paths):
    """Adds the blocks that have been compared to the list of all so far."""
    blocks, name = blocks_of(work)
    total = work / "checks/port" / f"compared-{name}.bin"
    have = bytearray(total.read_bytes() if total.exists() else bytes(len(blocks)))
    for path in paths:
        mask = path.read_bytes() if path.is_file() else b""
        if len(mask) < len(blocks):
            raise IncompleteReplay(f"Missing or truncated block coverage in {path.name}")
        for i, b in enumerate(mask[:len(blocks)]):
            have[i] |= b
    total.write_bytes(have)


def code_of_blocks(work, name):
    """What each block does, without where it goes on: a routine that is entered in its middle, too, is generated once more from there."""
    gen, found = work / "build/psx" / name, {}
    kept = gen / "blocks.code"
    if not kept.exists():
        for path in sorted(gen.glob("*.c")):
            n = None
            for line in path.read_text(encoding="utf-8").splitlines():
                m = re.match(r"\s*MKZ_BLOCK\((\d+)\);", line)
                if m:
                    n = int(m.group(1))
                    found[n] = hashlib.sha256()
                elif line.startswith("}"):
                    n = None
                elif n is not None and not re.search(r"\bgoto\b|\breturn;|^\s*L_\w+:;", line):
                    found[n].update(line.strip().encode())
        atomic(kept, "\n".join(found[n].hexdigest()[:16] for n in range(len(found))) + "\n")
    return kept.read_text().split()


def compared(work, listing=False):
    """How much of what is native has been compared with the original: by block, weighted by length."""
    blocks, name = blocks_of(work)
    total = work / "checks/port" / f"compared-{name}.bin"
    have = total.read_bytes() if total.exists() else bytes(len(blocks))
    native = definitions()
    size = {(module, address): length for module, address, length, _ in routes_known()}
    code = code_of_blocks(work, name)
    elsewhere = collections.defaultdict(set)                    # the same code ran in a routine that begins at these addresses
    for (module, address, _), seen, does in zip(blocks, have, code):
        if seen:
            elsewhere[module, does].add(int(address, 16))
    count = collections.defaultdict(lambda: [0, 0])
    for (module, address, length), seen, does in zip(blocks, have, code):
        key = (module, int(address, 16))
        if key in native:
            seen = seen or any(key[1] < a < key[1] + size.get(key, 0) for a in elsewhere[module, does])
            count[key][0] += int(length) * bool(seen)
            count[key][1] += int(length)
    done, size = sum(c[0] for c in count.values()), sum(c[1] for c in count.values())
    print(f"{done} of {size} instructions of the {len(native)} native routines' originals ran in a comparison: {100 * done / max(size, 1):.1f}%")
    if listing:
        for key, (d, n) in sorted(count.items(), key=lambda x: x[1][0] - x[1][1])[:60]:
            if d < n:
                print(f"  {native[key][0]:28} {key[0]:8} {key[1]:08x} {d:5} of {n:5}")


def compare(work, routes, except_for=None, only=None, quiet=False, alone=None, extra=()):
    """The same input to the original and to the port. The game's memory must agree after every turn. The port is the checker
    with its native routines, or the player that has nothing else (alone)."""
    binary = build(work, quiet=True)
    for route in routes:
        folder = work / "checks/port" / route.replace(":", "-")
        folder.mkdir(parents=True, exist_ok=True)
        traces = {label: folder / (label + ".turns") for label in ("original", "native")}
        (folder / "blocks").unlink(missing_ok=True)

        def run(label):
            options = [f"blocks={folder / 'blocks'}", "port=off"] if label == "original" else [*extra] if alone else ["port=on"]
            options += [f"except={except_for}"] if except_for and label == "native" else []
            options += [f"only={only}"] if only and label == "native" else []
            (folder / label).mkdir(exist_ok=True)
            return replay(work, alone if alone and label == "native" else binary, route, folder / label, *options, trace=traces[label])

        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            runs = dict(zip(traces, pool.map(run, traces)))
        counts = {label: path.stat().st_size // LINE.size for label, path in traces.items()}
        for label, (_, report) in runs.items():
            if not quiet:
                first = report.splitlines()[:2]
                print(f"  {label}: {counts[label]} turns; {' '.join(x.strip() for x in first)}")
        a, b = counts["original"], counts["native"]
        same = first_difference(traces["original"], traces["native"])
        if same is None and a != b:
            raise IncompleteReplay(f"{route} has an unmatched tail. {a} original, {b} native turns")
        if same is None:
            if not only and not except_for:
                remember(work, [folder / "blocks"])
            print(route, "in step for", a, "turns")
            continue
        print(route, "first differs at turn", same, "of", a, b)
        show = lambda t: f"frame {t[1]}, process {t[2]:08x} pid {t[4]:x} in {t[3]:08x}, memory {t[0]:016x}"
        for i in range(max(0, same - 1), same + 1):
            print("    original", show(turn_at(traces["original"], i)))
            print("    native  ", show(turn_at(traces["native"], i)))
        if not quiet:
            difference(work, binary, route, folder, same, except_for, only, alone)
        return same
    return None


PINS = ROOT / "checks/native.json"


def marks(trace):
    """Periodic checkpoints locate a divergence. The full digest covers even the last partial interval."""
    whole = hashlib.sha256()
    found = []
    step = MARK * LINE.size
    size = 0
    with trace.open("rb") as f:
        for block in iter(lambda: f.read(step), b""):
            size += len(block)
            whole.update(block)
            if len(block) == step:
                found.append(whole.hexdigest()[:16])
    if not size or size % LINE.size:
        raise IncompleteReplay(f"Empty or truncated trace in {trace.name}")
    return {"turns": size // LINE.size, "sha256": whole.hexdigest(), "marks": found}


def pin(work, routes):
    """Writes down what the original does on these routes, for a check that needs no original: openmkzero.py check-native."""
    pins = json.loads(PINS.read_bytes()) if PINS.exists() else {}
    for route in routes:
        if compare(work, [route]) is not None:
            raise ValueError(f"Cannot pin a divergent route: {route}")
        pins[route] = marks(work / "checks/port" / route.replace(":", "-") / "original.turns")
    atomic(PINS, "{\n" + ",\n".join(f'  "{r}": {json.dumps(m)}' for r, m in sorted(pins.items())) + "\n}\n")


# The stages a walk can begin at. The rest is reached from these.
STAGES = {"temple": "0/1 0/2 0/3 0/4", "wind": "1/1 1/2 1/3 1/4 1/5 1/6 1/7 1/8", "water": "2/1 2/2 2/3 2/4 2/5 2/6", "earth": "3/1 3/2 3/3 3/4 3/5 3/6",
          "prison": "4/1 4/2 4/3 4/4 4/5 4/6 4/7 4/8 4/9", "fire": "5/1 5/2 5/3 5/4 5/5", "arena": "7/0 7/1", "bridge": "8/1 8/2 8/3 8/4 8/5 8/6 8/7 8/8 8/9",
          "fortress": "9/1 9/2 9/3 9/4 9/5 9/6 9/7"}


def soak(work, levels, seeds, frames):
    """Walks that roam all over the levels, one after the other. The ones on which the two versions part are kept."""
    folder = work / "checks/soak"
    folder.mkdir(parents=True, exist_ok=True)
    bad = []
    for seed in seeds:
        for place in [p for level in levels for p in STAGES.get(level, level).split()]:
            name = f"soak_{place.replace('/', '_')}_{seed}"
            wander(name, place, frames, seed, roams=True, folder=folder)
            try:
                matched = compare(work, [name], quiet=True) is None
            except IncompleteReplay as exc:
                print(exc)
                matched = False
            if matched:
                (folder / (name + ".txt")).unlink()
                for made in (work / "checks/port" / name).rglob("*.turns"):
                    made.unlink()
            else:
                bad.append(name)
            sys.stdout.flush()
    print("the two versions part in", len(bad), " ".join(bad))
    return bool(bad)


def difference(work, binary, route, folder, turn, except_for, only, alone=None):
    images = []
    for label, options in (("original", ["port=off"]), ("native", ["port=on", *([f"except={except_for}"] if except_for else []),
                                                                   *([f"only={only}"] if only else [])])):
        path = folder / (label + ".ram")
        path.unlink(missing_ok=True)
        native = alone and label == "native"
        start(work, alone if native else binary, route, folder / label, *([] if native else options), f"dump={turn}:{path}")
        images.append(path.read_bytes())
    left_over = [tuple(int(v, 16) - 0x80000000 for v in found) for path in PORT.glob("*.cpp") for found in LEFT_OVER.findall(path.read_text(encoding="utf-8"))]
    shown = 0
    for a in range(0x10000, 0x1F8000, 4):
        x, y = images[0][a:a + 4], images[1][a:a + 4]
        if x == y or any(low <= a < high for low, high in left_over):
            continue
        p = a - 0xF9428
        if 0 <= p < 60 * 0x420 and 4 <= p % 0x420 < 0x338 or 0x12E660 <= a < 0x12E6A0:
            continue
        where = f" (process {p // 0x420} + {p % 0x420:x})" if 0 <= p < 60 * 0x420 else ""
        print(f"      8{a:07x}: original {struct.unpack('<I', x)[0]:08x}, native {struct.unpack('<I', y)[0]:08x}{where}")
        shown += 1
        if shown == 30:
            break


def find(work, route):
    """Halve the set of native routines until one is left that makes the difference."""
    names = [name for (name, _, _) in definitions().values()]
    whole = compare(work, [route], quiet=True)
    if whole is None:
        return
    trace = work / "checks/port" / route.replace(":", "-") / "original.turns"
    route = route.partition(":")[0] + f":{turn_at(trace, whole)[1] + 3}"
    kernel = {n for n, _, f in definitions().values() if f == "process.cpp"}
    suspects = [n for n in names if n not in kernel]
    while len(suspects) > 1:
        half = suspects[:len(suspects) // 2]
        result = compare(work, [route], only=",".join([*kernel, *half]), quiet=True)
        suspects = half if result is not None and result <= whole else suspects[len(suspects) // 2:]
        print(len(suspects), "left")
    print("suspect:", suspects)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--work", type=Path, default=os.getenv("OPENMKZERO_WORK", Path.home() / "OpenMKZero-work"))
    c = p.add_subparsers(dest="command", required=True)
    c.add_parser("table")
    c.add_parser("map")
    c.add_parser("coverage").add_argument("--list", action="store_true")
    c.add_parser("build")
    q = c.add_parser("images")
    q.add_argument("routes", nargs="+")
    q.add_argument("--first", type=int, default=1000)
    q.add_argument("--step", type=int, default=800)
    q.add_argument("--count", type=int, default=12)
    q = c.add_parser("wander")
    q.add_argument("name")
    q.add_argument("--level", required=True, help="and the stage: 3/2")
    q.add_argument("--frames", type=int, default=9000)
    q.add_argument("--seed", type=int, default=1)
    q.add_argument("--change", help="where the hero stands from some frame on, and other things: see port/way.cpp")
    q.add_argument("--roam", action="store_true", help="he turns up all over the level")
    q = c.add_parser("soak")
    q.add_argument("levels", nargs="*", default=list(STAGES), help="names, or places like 3/2")
    q.add_argument("--seeds", default="1", help="one or a span: 1-20")
    q.add_argument("--frames", type=int, default=6000)
    q = c.add_parser("try")
    q.add_argument("files", nargs="?", help="port/ files without .cpp, comma separated")
    q.add_argument("--only")
    q.add_argument("--trials", type=int, default=20)
    q.add_argument("--seed", type=int)
    q.add_argument("--loud", action="store_true")
    q.add_argument("--folder")
    q.add_argument("--hunt", type=int, metavar="IMAGES", help="in so many images for each routine, go after what no trial has reached")
    c.add_parser("compared").add_argument("--list", action="store_true")
    c.add_parser("pin").add_argument("routes", nargs="+")
    for name in ("check", "compare", "find"):
        q = c.add_parser(name)
        q.add_argument("routes", nargs="+")
        q.add_argument("--only")
        q.add_argument("--except", dest="without")
        if name == "compare":
            q.add_argument("--alone", action="store_true", help="the native player, which has no originals in it")
            q.add_argument("--with", dest="extra", action="append", default=[], help="an option for that player: pictures=60")
    a = p.parse_args()
    if a.command == "coverage":
        coverage(a.list)
        return 0
    if a.command == "wander":
        wander(a.name, a.level, a.frames, a.seed, a.change, roams=a.roam)
        return 0
    work = workspace(a.work)
    if a.command == "table":
        table(work)
    elif a.command == "map":
        map_functions(work)
    elif a.command == "build":
        build(work)
    elif a.command == "images":
        images(work, a.routes, a.first, a.step, a.count)
    elif a.command == "try":
        return try_out(work, a.only, a.trials, a.seed, a.files, a.loud, folder=a.folder, hunt=a.hunt)
    elif a.command == "compared":
        compared(work, a.list)
    elif a.command == "check":
        return check(work, a.routes, a.only)
    elif a.command == "compare":
        return compare(work, a.routes, a.without, a.only, alone=player_alone(work) if a.alone else None, extra=a.extra) is not None
    elif a.command == "soak":
        low, _, high = a.seeds.partition("-")
        return soak(work, a.levels, range(int(low), int(high or low) + 1), a.frames)
    elif a.command == "find":
        find(work, a.routes[0])
    elif a.command == "pin":
        pin(work, a.routes)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(f"port: {exc}")
