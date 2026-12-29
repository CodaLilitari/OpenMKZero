"""Read only the requested, verified US images. Never unpack archive paths."""
from __future__ import annotations

from contextlib import ExitStack
from pathlib import Path
import re
import tempfile
import zipfile

from work import MEDIA, atomic, digest, image, save, verified


def normalise_cart(data):
    magic = bytes(data[:4])
    if magic == b"\x80\x37\x12\x40":
        return data
    out = bytearray(len(data))
    step = {b"\x37\x80\x40\x12": 2, b"\x40\x12\x37\x80": 4}.get(magic)
    if not step or len(data) % 4:
        raise ValueError("Unrecognized N64 byte order")
    for i in range(step):
        out[i::step] = data[step - i - 1::step]
    return bytes(out)


def cue_bin(path):
    if path.stat().st_size > 16384:
        raise ValueError("Expected a small, single-track CUE")
    text = path.read_text(encoding="utf-8-sig")
    names = re.findall(r'^\s*FILE\s+"([^"]+)"\s+BINARY\s*$', text, re.M | re.I)
    if len(names) != 1 or any(s in names[0] for s in ("/", "\\", ":")) or not re.search(
            r'^\s*TRACK\s+01\s+MODE2/2352\s*$', text, re.M | re.I):
        raise ValueError("Supply the original raw BIN or a single-track MODE2/2352 CUE beside it")
    return path.with_name(names[0])


def install(work, platform, path):
    spec = MEDIA[platform]
    target = work / "inputs" / spec["filename"]
    path = Path(path).expanduser().resolve(strict=True)
    if path.suffix.lower() == ".cue" and platform == "psx":
        path = cue_bin(path)
    if target.exists():
        verified(target, spec["sha256"])
    if target.resolve() == path:
        return image(work, platform)
    target.parent.mkdir(parents=True, exist_ok=True)
    with ExitStack() as ctx:
        if path.suffix.lower() == ".zip":
            archive = ctx.enter_context(zipfile.ZipFile(path))
            files = [m for m in archive.infolist() if m.file_size == spec["size"] and not m.is_dir()]
            if len(files) != 1:
                raise ValueError(f"Expected one {spec['size']}-byte {platform} image in {path.name}")
            src = ctx.enter_context(archive.open(files[0]))
        else:
            if path.stat().st_size != spec["size"]:
                raise ValueError(f"Unexpected file size for {spec['serial']}")
            src = ctx.enter_context(path.open("rb"))
        f = tempfile.NamedTemporaryFile(dir=target.parent, delete=False)
        tmp = Path(f.name)
        try:
            with f:
                if platform == "n64":
                    f.write(normalise_cart(src.read(spec["size"] + 1)))
                else:
                    remaining = spec["size"]
                    while remaining:
                        part = src.read(min(remaining, 1 << 20))
                        if not part:
                            raise ValueError("Truncated disc")
                        f.write(part)
                        remaining -= len(part)
            verified(tmp, spec["sha256"])
            if not target.exists():
                tmp.replace(target)
        finally:
            tmp.unlink(missing_ok=True)
    return target


def prepare_psx(work):
    from psxdisc import Disc
    spec = MEDIA["psx"]
    disc_path = image(work, "psx")
    folder = disc_path.parent
    boot = folder / "psx" / spec["boot"]
    paths = {"/" + spec["boot"]: (boot, spec["boot_sha256"])}
    for name, expected in spec["overlays"].items():
        paths["/OVERLAYS/" + name.upper() + ".OVR"] = (folder / "ovr" / (name + ".ovr"), expected)
    with Disc(str(disc_path)) as disc:
        entries = {e.path: e for e in disc.entries() if not e.is_dir}
        for name, (path, expected) in paths.items():
            data = disc.read_file(entries[name])
            if digest(data) != expected:
                raise ValueError("Disc contents mismatch at " + name)
            if path.exists():
                verified(path, expected)
            else:
                atomic(path, data)
        index = work / "checks" / "disc-index.json"
        if not index.exists():                                  # it can only be this disc's: several checks come through here at once
            save(index, [dict(path=e.path, lba=e.lba, size=e.size, date=e.date) for e in entries.values()])
    return boot, disc_path
