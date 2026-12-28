"""Map comparable files across two verified US editions without writing asset data."""
from __future__ import annotations

from collections import Counter
import struct

from work import MEDIA, atomic, digest, image, save
from cartridge import directory


def word(blob, endian, offset):
    if offset < 0 or offset & 3 or offset + 4 > len(blob):
        raise ValueError("Invalid offset")
    return struct.unpack_from(endian + "I", blob, offset)[0]


def pose(blob, endian, seq):
    """Read one pose via an in-file sequence, frame, part and image pointer."""
    def at(offset):
        result = word(blob, endian, offset)
        if not result or result & 3 or result + 4 > len(blob):
            raise ValueError("Invalid pointer")
        return result
    try:
        frame = at(seq)
        part = at(frame)
        data = at(part)
        if part + 12 > len(blob) or data < part + 12:
            return None
        w, h, x, y = struct.unpack_from(endian + "HHhh", blob, part + 4)
        if not (0 < w <= 640 and 0 < h <= 480 and abs(x) <= 640 and abs(y) <= 480):
            return None
        if word(blob, endian, data) == 0x05000000:
            if word(blob, endian, data + 8) != (h << 16) | w:
                return None
            encoding = 5
        elif blob[data+3] == 4:
            encoding = 4
        else:
            return None
        return (w, h, x, y, encoding)
    except ValueError:
        return None


def sequences(blob, endian):
    """Only first poses with a verified link chain. Script commands are not frames."""
    if len(blob) < 4:
        return {}
    size = word(blob, endian, 0)
    if not (0 < size <= min(4096, len(blob) - 4)) or size & 3:
        return {}
    result = {}
    for i in range(size // 4):
        offset = word(blob, endian, i * 4)
        if offset < size:
            continue
        info = pose(blob, endian, offset)
        if info is not None:
            result[i] = info
    return result


def common_header(ps, cart):
    if min(len(ps), len(cart)) < 96:
        return 0
    a = struct.unpack_from("<24I", ps)
    b = struct.unpack_from(">24I", cart)
    if len(set(a[:8])) < 2:
        return 0
    return next((i for i, pair in enumerate(zip(a, b)) if pair[0] != pair[1]), 24)


def sprite_records(blob, endian):
    """Recognize contiguous single-part type 5 records without decoding their pixels."""
    signature = struct.pack(endian + "I", 0x05000000)
    records = []
    off = 16
    while True:
        data = blob.find(signature, off + 4)
        if data < 0:
            return records
        # Search aligned offsets including a tag adjacent to an unaligned match.
        off = data & ~3
        if data & 3 or data + 44 > len(blob):
            continue
        part, stop, pointer, w, h, x, y = struct.unpack_from(endian + "IIIHHhh", blob, data - 20)
        if part != data - 12 or stop or pointer != data or not (0 < w <= 640 and 0 < h <= 480):
            continue
        base = data + struct.unpack_from(endian + "i", blob, data + 4)[0]
        if not 0 < base < data - 20 or base & 3 or word(blob, endian, data + 8) != (h << 16 | w):
            continue
        prefix = struct.unpack_from(endian + "8I", blob, data + 12)
        records.append((w, h, x, y, prefix))


def record_comparison(ps, cart):
    a, b = sprite_records(ps, "<"), sprite_records(cart, ">")
    summary = {"psx_records": len(a), "n64_records": len(b)}
    if a and len(a) == len(b):
        # Storage order is a hypothesis. Report it separately from the sequence-index comparison.
        summary["same_geometry_by_ordinal"] = sum(p[:4] == q[:4] for p, q in zip(a, b))
        summary["same_32_byte_prefix_by_ordinal"] = sum(p[4] == q[4] for p, q in zip(a, b))
    return summary


def matching(ps, cart, character):
    pad = len(cart) - len(ps)
    if ps and 0 <= pad <= 15 and cart.startswith(ps) and not any(cart[len(ps):]):
        return {"evidence": "raw" if not pad else "zero-padded", "padding": pad}
    prefix = common_header(ps, cart)
    if prefix < 8:
        return None
    first = pose(ps, "<", word(ps, "<", 0))
    other = pose(cart, ">", word(cart, ">", 0))
    record = {"evidence": "header", "common_u32_of_24": prefix}
    if first and first == other:
        record["first_pose"] = dict(zip(("width", "height", "x", "y", "format"), first))
    if character:
        a, b = sequences(ps, "<"), sequences(cart, ">")
        shared = sorted(a.keys() & b.keys())
        changed = [i for i in shared if a[i] != b[i]]
        agreed = len(shared) - len(changed)
        record["pose_evidence"] = {
            "psx": len(a), "n64": len(b), "equal": agreed,
            "different": [{"index": i, "psx": a[i], "n64": b[i]} for i in changed],
            "only_psx": sorted(a.keys() - b.keys()), "only_n64": sorted(b.keys() - a.keys())
        }
        if prefix < 24:
            if first is None or first != other or agreed < 8 or agreed * 2 < len(shared):
                return None
            record["evidence"] = "partial header and poses"
        record["single_part_format_5"] = record_comparison(ps, cart)
    elif prefix < 24:
        return None
    return record


def compare(work):
    from psxdisc import Disc
    output = work / "assets"
    output.mkdir(exist_ok=True, parents=True)
    result = output / "comparison.json"
    result.unlink(missing_ok=True)
    rom = image(work, "n64").read_bytes()
    psx = image(work, "psx")
    index, available, files, pairs, unmatched = [], {}, [], [], []
    for slot, start, end, flag in directory(rom):
        data = rom[start:end]
        index.append(dict(slot=slot, start=start, size=len(data), flag=flag, sha256=digest(data)))
        if not flag and data:
            available[slot] = data
    sizes = {len(blob) - pad for blob in available.values() for pad in range(16)}
    with Disc(str(psx)) as disc:
        for entry in disc.entries():
            if entry.is_dir:
                continue
            path = entry.path
            files.append(dict(path=path, size=entry.size))
            character = path.startswith(("/CHARS/", "/CHARS2/"))
            if not (entry.size in sizes or character or path.endswith("FLUF.BIN")):
                continue
            ps = disc.read_file(entry)
            candidates = []
            for slot, data in available.items():
                evidence = matching(ps, data, character)
                if not evidence:
                    continue
                kind = evidence["evidence"]
                # Header equality alone only has meaning for known table families.
                if kind == "header" and not (character or path.endswith("FLUF.BIN")):
                    continue
                match = dict(psx=path, slot=slot, psx_bytes=len(ps), n64_bytes=len(data),
                             psx_sha256=digest(ps), n64_sha256=index[slot]["sha256"], **evidence)
                candidates.append(match)
            if character and not candidates:
                unmatched.append(path)
            pairs.extend(candidates)
    slots = Counter(m["slot"] for m in pairs)
    paths = Counter(m["psx"] for m in pairs)
    for item in pairs:
        ambiguous = slots[item["slot"]] > 1 or paths[item["psx"]] > 1
        item["ambiguous"] = ambiguous
        item["selection"] = ("equivalent" if item["evidence"] == "raw" and not ambiguous
                             else "review")
    counts = dict(disc_files=len(files), cartridge_slots=len(index),
                  empty_slots=[s["slot"] for s in index if not s["size"]],
                  flagged=sum(s["flag"] for s in index),
                  characters=sum(m["psx"].startswith("/CHARS") for m in pairs),
                  by_evidence=dict(Counter(m["evidence"] for m in pairs)))
    manifest = dict(schema=1, images={k: v["sha256"] for k, v in MEDIA.items()},
                    counts=counts, pairs=pairs, unpaired_characters=unmatched,
                    disc=files, cartridge=index)
    fields = ("psx", "slot", "psx_bytes", "n64_bytes", "evidence", "selection", "ambiguous")
    rows = ["\t".join(fields)] + ["\t".join(str(p[f]) for f in fields) for p in pairs]
    atomic(output / "review.tsv", "\n".join(rows) + "\n")
    save(result, manifest)
    print(counts)
    print(result)
    return manifest
