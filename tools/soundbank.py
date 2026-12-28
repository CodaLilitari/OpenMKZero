"""Optional SN64 effect comparison for the two verified US images.

Only the explicitly mapped one-shots are decoded. No sequences or game
audio tasks are executed here. See docs/sound-sources.md for the evidence.
"""
from __future__ import annotations

from array import array
import math
import struct


def decode(book, data):
    """Second-order VADPCM, eight predictors, two groups of eight per frame."""
    if len(book) != 264 or struct.unpack_from(">II", book) != (2, 8):
        raise ValueError("Unexpected SN64 predictor table")
    if not data or len(data) % 9 or len(data) > 73728:
        raise ValueError("Invalid VADPCM data length")
    coefs = [struct.unpack_from(">16h", book, 8+32*n) for n in range(8)]
    pcm = array("h")
    older = last = 0
    for pos in range(0, len(data), 9):
        scale, predictor = divmod(data[pos], 16)
        if scale > 12 or predictor >= 8:
            raise ValueError("Invalid VADPCM header")
        weights = coefs[predictor]
        for start in (pos+1, pos+5):
            errors = []
            for i in range(8):
                byte = data[start+i//2]
                nibble = byte & 15 if i % 2 else byte >> 4
                residual = (nibble if nibble < 8 else nibble-16) << scale
                v = weights[i]*older + weights[i+8]*last
                for j, prev in enumerate(errors):
                    v += weights[7+i-j]*prev
                pcm.append(max(-32768, min(32767, (v >> 11) + residual)))
                errors.append(residual)
            older, last = pcm[-2:]
    return pcm


class Bank:
    def __init__(self, rom, rules):
        self.rom = rom
        self.rules = rules
        self.candidates = {}
        for group in rules["candidates"]:
            for cue in group["samples"]:
                if cue in self.candidates:
                    raise ValueError("Duplicate sound candidate")
                self.candidates[cue] = (cue+group["offset"], *group["ratio"])
        bank, data, end = (int(rules[k], 0) for k in ("bank", "data", "end"))
        if not 0 < bank < bank+56 < data < end <= len(rom):
            raise ValueError("Truncated SN64 bank")
        if rom[bank:bank+8] != b"SN64\x00\x00\x00\x02":
            raise ValueError("Expected a revision 2 control bank")
        count, stride, layers, width, waves, step = struct.unpack_from(">6H", rom, bank+36)
        if (count, stride, layers, width, waves, step) != (683, 4, 740, 20, 598, 24):
            raise ValueError("Control bank layout changed")
        start = bank+56
        records = start + (count+(count & 1))*stride + layers*width
        stop = start + struct.unpack_from(">I", rom, bank+24)[0]
        books = stop - waves*264
        if records+waves*step > books or stop+4 > data or rom[stop:stop+4] != b"SSEQ":
            raise ValueError("Inconsistent control bank extent")
        self.slots = []
        pos = data
        for i in range(waves):
            offset, size, kind, _, loop, extra = struct.unpack_from(">6I", rom, records+i*step)
            if (data+offset != pos or size < 9 or size % 9 > 1 or pos+size > end
                    or kind or extra or (size % 9 and rom[pos+size-1])):
                raise ValueError("Invalid waveform bounds")
            self.slots.append((pos, size-size%9, books+264*i, loop))
            pos += size
        if pos != end or any(not 0 <= row[0] < waves for row in self.candidates.values()):
            raise ValueError("Invalid waveform map")

    def compare(self, cue, baseline, gain, filters):
        index, num, den = self.candidates[cue]
        pos, size, book, loop = self.slots[index]
        if loop != 0xffffffff:
            return baseline, dict(source="disc", wave=index, reason="loop")
        wave = decode(self.rom[book:book+264], self.rom[pos:pos+size])
        result, info = select(baseline, gain, wave, num, den, filters, self.rules)
        info.update(wave=index, ratio=[num, den], decoded=len(wave))
        return result, info


def energy(x):
    return sum(v*v for v in x)


def alignment(x, y):
    n = len(x)
    a, b = sum(x), sum(y)
    xx, yy = energy(x)-a*a/n, energy(y)-b*b/n
    if min(xx, yy) <= 0:
        return 0.0
    return (sum(u*v for u, v in zip(x, y, strict=True))-a*b/n)/math.sqrt(xx*yy)


def decibels(ratio):
    return 10*math.log10(max(1e-15, ratio))


def select(baseline, gain, wave, num, den, filters, rules):
    """Qualify against a decoded disc cue. Any failed comparison keeps it intact."""
    info = dict(source="disc")

    def keep(reason):
        info["reason"] = reason
        return baseline, info

    original = array("h", baseline)
    offset = 4*rules["lead"]
    length = len(original)-offset
    if (length < 2048 or length % 4 or not 0 < gain <= 1 or not 0 < den < num <= 3*den
            or abs(len(wave)*den/num-length/4) > rules["max_length_error"]):
        return keep("timing")
    if any(original[:offset:4]) or max(map(abs, wave)) >= 32767:
        return keep("headroom or onset")

    dense, high = filters.resample(wave, num, den, length)
    n = len(dense)
    # Compare the actual stored sample phases, including the start of the cue.
    x, y = original[offset:offset+n:4], dense[::4]
    ex, ey = energy(x), energy(y)
    if not ex or not ey:
        return keep("silent")
    corr = alignment(x, y)
    pieces = []
    for i in range(4):
        section = slice(i*len(x)//4, (i+1)*len(x)//4)
        if max(energy(x[section])/ex, energy(y[section])/ey) > .01:
            pieces.append(alignment(x[section], y[section]))
    level = decibels(ey*gain*gain/ex)
    info.update(correlation=round(corr, 6), quarter=round(min(pieces), 6),
                level_db=round(level, 3))
    if corr < rules["min_correlation"] or min(pieces) < rules["min_quarter"]:
        return keep("waveform")
    if abs(level) > rules["max_level_db"]:
        return keep("level")

    # Exclude filter edges and compare power in strong and quiet windows.
    blocks = sorted((energy(dense[i:i+256]), energy(high[i:i+256]))
                    for i in range(80, n-80-255, 256))
    if len(blocks) < 4:
        return keep("short")
    k = len(blocks)//4
    extra = decibels(sum(b for a,b in blocks)/max(1, sum(a for a,b in blocks)))
    contrast = decibels(sum(b for a,b in blocks[-k:])/max(1, sum(b for a,b in blocks[:k])))
    info.update(extra_db=round(extra, 3), contrast_db=round(contrast, 3))
    if extra < rules["min_extra_db"] or contrast < rules["min_contrast_db"]:
        return keep("band")

    # Keep the disc onset, tail, sample count and playback pitch. Match RMS
    # before a short crossfade into the original tail. Reject any overflow.
    scale = math.sqrt(energy(original[offset:offset+n])/energy(dense))
    if max(map(abs, dense))*scale > 32767:
        return keep("interpolated peak")
    for i, sample in enumerate(dense):
        weight = min(1.0, i/16, (n-1-i)/96)
        original[offset+i] = round((1-weight)*original[offset+i] + weight*sample*scale)
    info.update(source="cartridge", matched_gain=round(scale, 6))
    return original.tobytes(), info
