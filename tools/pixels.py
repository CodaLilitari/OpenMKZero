"""Decode US character bitstreams and PS1 level sheets in their source coordinates."""
from __future__ import annotations

from collections import Counter
from dataclasses import dataclass
import struct


@dataclass(frozen=True)
class Pose:
    address: int
    book: int
    width: int
    height: int
    x: int
    y: int

    @property
    def placement(self):
        return self.width, self.height, self.x, self.y


def poses(data, order):
    """Only complete, contiguous, single-part records. Pointers are relative to the file."""
    signature = struct.pack(order+"I", 5 << 24)
    pos = 20
    while True:
        i = data.find(signature, pos)
        if i < 0 or i + 16 > len(data):
            return
        pos = i + 1
        if i % 4:
            continue
        f, end, ref, w, h, x, y, _, delta, dim = struct.unpack_from(order+"IIIHHhhIiI", data, i-20)
        if (f == i-12 and not end and ref == i and dim == (h << 16 | w) and
                0 < i + delta < i-20 and not delta % 4 and 0 < w <= 640 and 0 < h <= 480):
            yield Pose(i, i+delta, w, h, x, y)


def decode(data, order, r):
    """Type 5 vector dictionary. Codes are MSB first inside *native-order* words.
    The dictionary data itself has the same byte order on both consoles.
    """
    rows, count = struct.unpack_from(order+"HH", data, r.book)
    w, h, pos = r.width, r.height, r.address + 12
    if rows != 2 or w % 4 or h % 2 or not 1 <= count <= 64:
        raise ValueError("Unsupported type 5 layout")
    bits = remaining = 0

    def take(n):
        nonlocal pos, bits, remaining
        if not 0 <= n <= 24:
            raise ValueError("Invalid type 5 code length")
        if remaining < n:
            if pos + 4 > len(data):
                raise ValueError("Truncated pose bitstream")
            bits = bits << 32 | struct.unpack_from(order+"I", data, pos)[0]
            remaining += 32
            pos += 4
        remaining -= n
        result = bits >> remaining
        bits &= (1 << remaining)-1
        return result

    table = take(6)
    if table >= count:
        raise ValueError("Invalid type 5 table")
    entry = r.book + 4 + table*104
    offset, depth = struct.unpack_from(order+"IH", data, entry)
    sizes = struct.unpack_from(order+"16H", data, entry+6)
    starts = struct.unpack_from(order+"16I", data, entry+40)
    base = r.book + 4 + count*104 + offset
    if not 1 <= depth <= 8 or base >= r.address:
        raise ValueError("Invalid dictionary offset or bit depth")
    image = bytearray(w*h)
    cursor = 0
    while cursor < w*h//8:
        code = take(4)
        symbol = starts[code] + take(sizes[code])
        if code >= 13:
            cursor += 1 + symbol
            continue
        j = base + symbol*depth
        if j + depth > r.address:
            raise ValueError("Dictionary entry out of range")
        word = int.from_bytes(data[j:j+depth], "big")
        row, col = divmod(cursor, w//4)
        start = 2*row*w + 4*col
        for k in range(8):
            image[start + (w if k >= 4 else 0) + (k & 3)] = (word >> (depth*(7-k))) & ((1 << depth)-1)
        cursor += 1
    if cursor != w*h//8:
        raise ValueError("Transparent run exceeds pose")
    return bytes(image)


def palettes(blob, order, last):
    """Recognize the color tables following a character bank. Normalize to BGR555 LE."""
    for i in range(last+12, len(blob)-34, 4):
        n = struct.unpack_from(order+"I", blob, i)[0]
        if not 32 <= n <= 64 or i+4+2*n > len(blob) or blob[i+4:i+6] != b"\0\0":
            continue
        colors = struct.unpack_from(order+str(n)+"H", blob, i+4)
        if len(set(colors)) >= 12:
            yield (i+4, struct.pack("<"+str(n)+"H", *colors))


def artifacts(indices, w, palette):
    """Compare mean luma steps across the 4x2 block grid to those inside blocks.
    Ignore transparency edges. Distinct block count helps reject mere smoothing.
    """
    gray = [(77*(p & 31)+150*((p >> 5) & 31)+29*((p >> 10) & 31))/32
            for p, in struct.iter_unpack("<H", palette)]
    total, n = [0.0]*4, [0]*4
    blocks = set()
    for i, v in enumerate(indices):
        row, col = divmod(i, w)
        if not row % 2 and not col % 4:
            blocks.add(indices[i:i+4] + indices[i+w:i+w+4])
        if not v:
            continue
        if col and indices[i-1]:
            j = int(col % 4 == 0)
            total[j] += abs(gray[v]-gray[indices[i-1]])
            n[j] += 1
        if row and indices[i-w]:
            j = 2 + int(row % 2 == 0)
            total[j] += abs(gray[v]-gray[indices[i-w]])
            n[j] += 1
    means = [t/max(1, qty) for t, qty in zip(total, n)]
    score = sum(means[j+1] / max(1.0, means[j]) for j in (0, 2)) / 2
    return score, len(blocks)


def prefer(ps, other, w, palette, recipe):
    """Only called on equal placement, dimensions and palette. No resizing to force a match."""
    if ps == other:
        return "identical", {}
    if len(ps) != len(other) or any(bool(p) != bool(q) for p, q in zip(ps, other)):
        return "silhouette", {}
    if max(ps + other) >= len(palette)//2:
        return "palette", {}
    colors = [tuple(((v >> k) & 31)*8 for k in (0, 5, 10)) for v, in struct.iter_unpack("<H", palette)]
    delta = sum(sum(abs(a-b) for a, b in zip(colors[x], colors[y])) for x, y in zip(ps, other) if x)
    error = delta / max(1, 3*(len(ps)-ps.count(0)))
    left, count = artifacts(ps, w, palette)
    right, alt = artifacts(other, w, palette)
    metrics = dict(mean_change=round(error, 3), grid=[round(left, 3), round(right, 3)], blocks=[count, alt])
    if error > recipe["max_mean_error"] or alt <= count or right >= left*(1-recipe["min_gain_percent"]/100):
        return "disc", metrics
    return "cartridge", metrics


def level_tiles(sheet, level):
    """Read TXD uploads. Candidate CLUTs come from the first two vertices of level faces.
    A candidate is never applied unless its *entire* decoded VRAM key matches at runtime.
    """
    num, colors = struct.unpack_from("<II", sheet)
    tiles, palettes_by_id = {}, {}
    pos = 8
    for _ in range(num):
        hdr, width, height, ident, _ = struct.unpack_from("<I4H", sheet, pos)
        pos += 12
        width, height = width & 255 or 256, height & 255 or 256
        depth = 0 if hdr >> 31 else 1
        size = width*height // (1 if depth else 2)
        if pos + size > len(sheet):
            raise ValueError("Truncated level texture")
        if 128 <= ident < 500:
            tiles[ident] = (pos, size, depth, width, height)
        pos += (size+3) & ~3
    for _ in range(colors):
        n, tag = struct.unpack_from("<HH", sheet, pos)
        pos += 4
        if n > 256 or pos + n*2 > len(sheet):
            raise ValueError("Invalid level CLUT")
        palettes_by_id[tag] = sheet[pos:pos+n*2]
        pos += n*2
    refs = [x for x, in struct.iter_unpack("<H", level[:len(level) & ~1])]
    used = Counter((a, b+128) for a, b in zip(refs, refs[4:]) if a in tiles and b+128 in palettes_by_id)
    for tile, tag in sorted(used):
        pos, size, depth, w, h = tiles[tile]
        clut = palettes_by_id[tag]
        if bool(depth) != (len(clut) > 32):
            continue
        data = sheet[pos:pos+size]
        pix = data if depth else bytes(n for b in data for n in (b & 15, b >> 4))
        if max(pix) < len(clut)//2:
            yield tile, tag, w, h, depth, pix, clut
