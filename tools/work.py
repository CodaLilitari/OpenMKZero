"""Shared paths, checks and small safe file operations. Standard library only."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
PSY = ROOT / "psyq-recomp"
N64 = ROOT / "r4300-recomp"
MEDIA = json.loads((ROOT / "config/media.json").read_bytes())
WINDOWS = os.name == "nt"
EXE = ".exe" if WINDOWS else ""
PORTABLE = ROOT / "runtime"
if WINDOWS and (ROOT / "portable.json").is_file():
    # Use only this distribution's compiler. Launchers can inherit another project's CC.
    os.environ["CC"] = str(PORTABLE / "cc/bin/clang.exe")
    os.environ["PATH"] = str(PORTABLE / "cc/bin") + os.pathsep + os.environ.get("PATH", "")
sys.path.insert(0, str(PSY / "tools"))
PLACING = threading.Lock()


def workspace(path):
    work = Path(path).expanduser().resolve()
    for parent in (work, *work.parents):
        if parent == ROOT or (parent / ".git").exists():
            raise ValueError("Choose --work outside all Git checkouts")
    if work == work.parent:
        raise ValueError("Use a dedicated work folder")
    for name in ("inputs", "build", "deps", "checks", "assets", "play", "launcher"):
        sub = work / name
        if sub.resolve() != sub:
            raise ValueError(f"Refusing redirected work folder {sub}")
    return work


def sha(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for b in iter(lambda: f.read(1024 * 1024), b""):
            h.update(b)
    return h.hexdigest()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def atomic(path, data):
    if isinstance(data, str):
        data = data.encode("utf-8")
    path.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        f.write(data)
    try:
        for wait in (.01, .05, .2, .5, 1.5, None):
            try:
                with PLACING:                                   # Windows refuses one of two threads that replace a file
                    tmp.replace(path)
                break
            except PermissionError:                             # and everyone while another program has the old one open
                if wait is None or not WINDOWS:
                    raise
                time.sleep(wait)
    finally:
        tmp.unlink(missing_ok=True)


def save(path, obj):
    atomic(path, json.dumps(obj, indent=2) + "\n")


def verified(path, expected):
    if not path.is_file():
        raise ValueError(f"Missing {path}. Run setup with the corresponding media first.")
    actual = sha(path)
    if actual != expected:
        raise ValueError(f"Unexpected SHA-256 for {path.name}. Got {actual}, expected {expected}")
    return path


def image(work, platform):
    spec = MEDIA[platform]
    return verified(work / "inputs" / spec["filename"], spec["sha256"])


def compiler():
    prefer = [os.environ["CC"]] if os.getenv("CC") else [
        "clang", r"C:\Program Files\LLVM\bin\clang.exe", "gcc", "cc"]
    for cc in prefer:
        path = shutil.which(cc)
        if not path:
            continue
        # A freshly unpacked compiler starts only once the virus scanner has read all of it. On a fast
        # Windows PC that took more than 20 seconds the first time, and 0.04 from then on.
        p = subprocess.run([path, "-std=c11", "-x", "c", "-fsyntax-only", "-"],
                           input=b"#include <stdint.h>\nint main(void){return sizeof(uint64_t)!=8;}\n",
                           capture_output=True, timeout=180)
        if not p.returncode:
            return path
    raise ValueError("Install a C11 compiler (Clang recommended) or set CC to its executable")


def files_id(paths):
    h = hashlib.sha256()
    for p in sorted(paths):
        h.update(p.name.encode("utf-8") + b"\0" + bytes.fromhex(sha(p)))
    return h.hexdigest()


def run(argv, cwd, timeout=240, **kw):
    return subprocess.run(list(map(str, argv)), cwd=cwd, check=True, timeout=timeout, **kw)
