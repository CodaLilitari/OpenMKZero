"""Build independent presentation packs from verified local media. No network or Python wheels."""
from __future__ import annotations

from array import array
from collections import Counter
import ctypes as ct
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
import uuid
import wave
import zlib

from work import ROOT, MEDIA, WINDOWS, atomic, compiler, digest, files_id, image, run, save, sha, verified
import pixels
import soundbank

RECIPE = ROOT / "recipes/us-v1.json"
FILTERS = ROOT / "recipes/filters.c"
SPEC = json.loads(RECIPE.read_bytes())
KINDS = ("textures", "movies", "sounds")
PROFILE = "cinema.mkz"
ATLAS = "openmkzero.txp"


def key(kind, paired):
    sources = [RECIPE, FILTERS, Path(__file__), ROOT / "tools/pixels.py"]
    if kind == "sounds" and paired:
        sources.append(ROOT / "tools/soundbank.py")
    return digest((kind + files_id(sources) +
                   MEDIA["psx"]["sha256"] + (MEDIA["n64"]["sha256"] if paired else "")).encode())


class Filters:
    def __init__(self, work):
        folder = work / "build/filters"
        folder.mkdir(exist_ok=True, parents=True)
        suffix = ".dll" if WINDOWS else ".so"
        path = folder / ("filters-" + sha(FILTERS)[:16] + suffix)
        if not path.exists():
            args = ["-std=c11", "-O3", "-Wall", "-Wextra", "-Werror", "-shared", "-ffp-contract=off"]
            if not WINDOWS:
                args += ["-fPIC", "-lm"]
            with tempfile.TemporaryDirectory(dir=folder) as tmp:
                binary = Path(tmp)/path.name
                run([compiler(), FILTERS, *args, "-o", binary], folder)
                binary.replace(path)
        lib = ct.CDLL(str(path))
        lib.mkz_key.argtypes = [ct.c_char_p, ct.c_size_t]
        lib.mkz_key.restype = ct.c_uint64
        lib.mkz_scale.argtypes = [ct.c_char_p, ct.c_char_p, ct.c_int, ct.c_int, ct.c_int, ct.c_void_p]
        lib.mkz_sound.argtypes = [ct.c_char_p, ct.c_int, ct.c_void_p, ct.POINTER(ct.c_double)]
        lib.mkz_dense.argtypes = [ct.c_char_p, ct.c_int, ct.c_int, ct.c_int,
                                  ct.c_void_p, ct.c_void_p, ct.c_int]
        self.lib = lib

    def hash(self, raw):
        return self.lib.mkz_key(raw, len(raw))

    def texture(self, indices, palette, w, h, scale):
        if len(indices) != w*h or not 1 <= w <= 256 or not 1 <= h <= 256 or scale not in (2, 4):
            raise ValueError("Invalid tile dimensions")
        if max(indices) >= len(palette)//2:
            raise ValueError("Missing palette entry")
        rgba = ct.create_string_buffer(w*h*scale*scale*4)
        if not self.lib.mkz_scale(indices, palette, w, h, scale, rgba):
            raise ValueError("Failed to enlarge tile")
        return rgba.raw

    def sound(self, data):
        gain = ct.c_double()
        frames = len(data)//16 * 28 * 4
        buf = ct.create_string_buffer(frames*2)
        n = self.lib.mkz_sound(data, len(data), buf, ct.byref(gain))
        if n != frames or not n:
            raise ValueError("Invalid ADPCM recording")
        return buf.raw, gain.value

    def resample(self, wave, num, den, capacity):
        if wave.typecode != "h" or not 0 < capacity <= 524288:
            raise ValueError("Invalid sample buffer")
        aligned = array("f", [0])*capacity
        high = array("f", [0])*capacity
        n = self.lib.mkz_dense(wave.tobytes(), len(wave), num, den,
                               aligned.buffer_info()[0], high.buffer_info()[0], capacity)
        if not 0 < n <= capacity:
            raise ValueError("Cannot align dense waveform")
        return aligned[:n], high[:n]


class Atlas:
    """Contiguous deflate streams followed by a small fixed-size index for lazy GPU uploads."""
    def __init__(self, stream, filters):
        self.stream, self.filters = stream, filters
        self.stream.write(bytes(16))
        self.index = {}
        self.counts = Counter()

    def add(self, w, h, depth, pixels_ps, chosen, palette, scale, origin):
        if w > 256 or h > 256 or max(pixels_ps) >= len(palette)//2:
            return
        # Match psyq-recomp's full VRAM hash, including transparent and semi-transparent words.
        words = bytearray(w*h*2)
        for lane in (0, 1):
            words[lane::2] = pixels_ps.translate(palette[lane::2].ljust(256, b"\0"))
        full = struct.pack("<HHB", w, h, depth) + words
        address = self.filters.hash(full)
        if address in self.index:
            return
        tile = self.filters.texture(chosen, palette, w, h, scale)
        payload = zlib.compress(tile, 2)
        self.index[address] = (w*scale, h*scale, self.stream.tell(), len(payload), zlib.crc32(tile))
        self.counts[origin] += 1
        self.stream.write(payload)

    def close(self):
        offset = self.stream.tell()
        if not self.index or offset > 2_000_000_000 or len(self.index) > 65536:
            raise ValueError("Unexpected atlas size")
        for address, values in sorted(self.index.items()):
            self.stream.write(struct.pack("<QHHIII", address, *values))
        self.stream.seek(0)
        self.stream.write(struct.pack("<8sII", b"MKZTEX01", offset, len(self.index)))


def character(atlas, data, hero, alt, decisions):
    recs = list(pixels.poses(data, "<"))
    if not recs:
        return 0
    recipe = SPEC["textures"]
    colors = dict(pixels.palettes(data, "<", recs[-1].address))
    if hero:
        # The two fighters in the Temple use the same poses with distinct CLUTs.
        # These two byte offsets are verified against both live VRAM uploads.
        colors = {i: colors[i] for i in (0x39500, 0x39584)}
    other = []
    if hero and alt:
        other = list(pixels.poses(alt, ">"))
        if len(recs) != len(other):
            raise ValueError("Cartridge pose inventory changed")
        palettes = dict(pixels.palettes(alt, ">", other[-1].address))
        if any(colors[a] != palettes[b] for a, b in ((0x39500, 0x4584c), (0x39584, 0x458d0))):
            raise ValueError("Cartridge CLUT mismatch")
    for i, pose in enumerate(recs):
        original = pixels.decode(data, "<", pose)
        chosen, source = original, "psx_poses"
        if other:
            metrics = {}
            if pose.placement != other[i].placement:
                choice = "layout"
            else:
                candidate = pixels.decode(alt, ">", other[i])
                choice, metrics = pixels.prefer(original, candidate, pose.width, colors[0x39500], recipe)
                if choice == "cartridge":
                    chosen, source = candidate, "n64_poses"
            decisions.append(dict(index=i, choice=choice, geometry=pose.placement, **metrics))
        scale = recipe["hero_scale" if hero else "scale"]
        for palette in colors.values():
            atlas.add(pose.width, pose.height, 1, original, chosen, palette, scale, source)
    return len(recs)


def textures(folder, disc, entries, cart, filters):
    alt = None
    if cart:
        from cartridge import directory
        rom = cart.read_bytes()
        _, start, end, packed = list(directory(rom))[107]
        if packed:
            raise ValueError("Expected uncompressed cartridge character bank")
        alt = rom[start:end]
    decisions, stages, banks = [], {}, {}
    with (folder/ATLAS).open("wb") as stream:
        atlas = Atlas(stream, filters)
        for path, e in entries.items():
            if not path.startswith(("/CHARS/", "/CHARS2/")):
                continue
            print("Decoding poses", path.rsplit("/", 1)[-1], flush=True)
            banks[path] = character(atlas, disc.read_file(e), path == "/CHARS2/MKSZ.BIN", alt, decisions)
        for path, e in entries.items():
            partner = path.removesuffix(".TXD")+".LVL"
            if not path.endswith(".TXD") or partner not in entries:
                continue
            print("Preparing scenery", path.rsplit("/", 1)[-1], flush=True)
            before = len(atlas.index)
            for _, _, w, h, bits, pix, clut in pixels.level_tiles(disc.read_file(e), disc.read_file(entries[partner])):
                atlas.add(w, h, bits, pix, pix, clut, SPEC["textures"]["level_scale"], "psx_scenery")
            stages[path] = len(atlas.index) - before
        atlas.close()
    save(folder/"sources.json", dict(poses=banks, stages=stages, hero=decisions))
    return dict(count=len(atlas.index), textures=atlas.counts, hero=Counter(t["choice"] for t in decisions),
                pose_records=sum(banks.values()), stages=len(stages))


def recordings(wmd, bank):
    """Use the per-sample WMD lengths, stripping only blocks beyond the first END flag."""
    if wmd[:4] != b"SPSX":
        raise ValueError("Unknown WMD")
    a, b, c, d, n, step = struct.unpack_from("<6H", wmd, 36)
    start = 56 + a*b + c*d
    if step != 12 or start + n*step != len(wmd):
        raise ValueError("Invalid WMD sample table")
    count, = struct.unpack_from("<H", bank)
    if count > 1023:
        raise ValueError("Invalid LCD sample count")
    offset = 2048
    for index in struct.unpack_from(f"<{count}H", bank, 2):
        if index >= n:
            raise ValueError("Unknown sample ID")
        size, = struct.unpack_from("<I", wmd, start+step*index+4)
        if not size or size % 16 or offset + size > len(bank):
            raise ValueError("Invalid ADPCM length")
        raw = bank[offset:offset+size]
        end = next((i+16 for i in range(0, size, 16) if raw[i+1] & 1), None)
        if not end:
            raise ValueError("Missing sample end flag")
        yield index, raw[:end], bool(raw[end-15] & 2)
        offset += size
    if offset != len(bank):
        raise ValueError("Unaccounted bytes in sound bank")


def sounds(folder, disc, entries, cart, filters):
    meta = disc.read_file(entries["/LSDS/SUBZERO.WMD"])
    recipe = SPEC["sounds"]
    rate = recipe["reference_hz"]
    alternate = soundbank.Bank(cart.read_bytes(), recipe["cartridge"]) if cart else None
    banks = loops = frames = 0
    cues, seen = {}, set()
    for path, e in entries.items():
        if not path.endswith(".LCD") or "TUNZ" in path:
            continue
        print("Reconstructing", path.rsplit("/", 1)[-1], flush=True)
        banks += 1
        for index, data, loop in recordings(meta, disc.read_file(e)):
            name = f"vag_{filters.hash(data):016x}_r{rate}.wav"
            if name in seen:
                continue
            seen.add(name)
            if loop:
                loops += 1
                continue
            pcm, gain = filters.sound(data)
            choice = dict(source="disc")
            if alternate and index in alternate.candidates:
                pcm, choice = alternate.compare(index, pcm, gain, filters)
            with wave.open(str(folder/name), "wb") as target:
                target.setparams((1, 2, rate*recipe["oversample"], 0, "NONE", "uncompressed"))
                target.writeframes(pcm)
            cues[name] = dict(bank=path, id=index, frames=len(pcm)//2, gain=round(gain, 6), **choice)
            frames += len(pcm)//2
    if not cues or banks != recipe["banks"]:
        raise ValueError("Incomplete effects inventory")
    save(folder/"sources.json", cues)
    return dict(count=len(cues), banks=banks, preserved_loops=loops, pcm_frames=frames,
                compared=sum("wave" in c for c in cues.values()),
                cartridge=sum(c["source"]=="cartridge" for c in cues.values()))


def profile(reader, entry):
    """Read only video headers. Keep XA interleaving and the original playback cadence."""
    sectors = entry.size // 2048
    reader.seek(entry.lba * 2352)
    frames, width, height = [], 0, 0
    for sector in range(0, sectors, 256):
        group = min(sectors-sector, 256)
        data = reader.read(group*2352)
        if len(data) != group*2352:
            raise ValueError("Incomplete movie")
        for i in range(0, len(data), 2352):
            if data[i+24:i+30] != b"\x60\x01\x01\x80\0\0":
                continue
            number, size, w, h, q = struct.unpack_from("<IIHH4xH", data, i+32)
            if (number != len(frames)+1 or not 1 <= q <= 63 or not size or
                    w not in (256, 320) or h != 240 or (width and width != w)):
                raise ValueError(f"Unexpected STR frame in {entry.path}")
            width, height = w, h
            frames.append((sector + i//2352, q, size))
    if not frames:
        raise ValueError("Empty STR video")
    # Use a per-clip percentile rather than treating a buffered CD sector as the visible frame.
    quant = sorted(q for _, q, _ in frames)
    q75 = quant[(len(quant)-1)*3//4]
    return dict(name=entry.path, start=entry.lba, stop=entry.lba+sectors, frames=len(frames),
                width=width, height=height, q75=q75, gate=min(24, 6+q75*2))


def movies(folder, _disc, entries, path, _filters):
    clips = []
    with path.open("rb") as f:
        for name, entry in entries.items():
            if name.endswith(".STR"):
                print("Analyzing", name.rsplit("/", 1)[-1], flush=True)
                clips.append(profile(f, entry))
    if len(clips) != SPEC["movies"]["clips"]:
        raise ValueError("Movie inventory changed")
    data = bytearray(struct.pack("<8sI", b"MKZFMV01", len(clips)))
    for c in sorted(clips, key=lambda c: c["start"]):
        data.extend(struct.pack("<IIHHI", c["start"], c["stop"], c["width"], c["height"], c["gate"]))
    atomic(folder/PROFILE, data)
    save(folder/"sources.json", clips)
    return dict(count=len(clips), frames=sum(c["frames"] for c in clips))


def manifest(folder):
    files = {}
    for p in sorted(folder.iterdir()):
        if not p.is_file() or p.resolve() != p:
            raise ValueError(f"Unexpected item in pack {p.name}")
        if p.name != "pack.json":
            files[p.name] = [p.stat().st_size, sha(p)]
    return files


def cached(folder, token):
    try:
        if (folder/"pack.json").resolve() != folder/"pack.json":
            return None
        old = json.loads((folder/"pack.json").read_bytes())
        if old.get("key") == token and old.get("files") == manifest(folder):
            return old["summary"]
    except (ValueError, OSError, KeyError, AttributeError):
        pass
    return None


def available(work, kind, verify=False):
    if kind not in KINDS:
        raise ValueError("Unknown presentation pack")
    base = work/"assets/packs"
    pointer = base/(kind+".json")
    if not pointer.is_file():
        return None
    meta = json.loads(pointer.read_bytes())
    expected = key(kind, meta.get("paired", False))
    if meta["key"] != expected:
        return None
    folder = base/(kind+"-"+expected[:16])
    if folder.resolve() != folder or not folder.is_dir():
        raise ValueError("Pack folder is missing or redirected")
    info = json.loads(verified(folder/"pack.json", meta["digest"]).read_bytes())
    if info["key"] != expected or (verify and info["files"] != manifest(folder)):
        raise ValueError(f"Damaged {kind} pack. Rebuild it in the launcher.")
    return folder, info["summary"]


def build(work, which="all", source="auto", force=False):
    from psxdisc import Disc
    if which not in (*KINDS, "all") or source not in ("auto", "psx"):
        raise ValueError("Unknown recipe or source selection")
    path = image(work, "psx")
    base = work/"assets/packs"
    if base.resolve() != base:
        raise ValueError("Refusing redirected pack folder")
    base.mkdir(exist_ok=True, parents=True)
    kinds = KINDS if which == "all" else (which,)
    cart = None
    if which != "movies" and source != "psx" and (work/"inputs"/MEDIA["n64"]["filename"]).exists():
        cart = image(work, "n64")
    with Disc(str(path)) as disc:
        entries = {e.path: e for e in disc.entries() if not e.is_dir}
        for kind in kinds:
            paired = kind in ("textures", "sounds") and cart is not None
            token = key(kind, paired)
            destination = base/(kind+"-"+token[:16])
            pointer = base/(kind+".json")
            if destination.resolve() != destination:
                raise ValueError("Refusing redirected destination")
            previous = cached(destination, token)
            if not force and previous:
                save(pointer, dict(key=token, paired=paired, digest=sha(destination/"pack.json")))
                print("Verified cached", kind, previous, flush=True)
                continue
            reserve = {"textures": 800 << 20, "sounds": 64 << 20, "movies": 1 << 20}
            if shutil.disk_usage(base).free < reserve[kind]:
                raise ValueError(f"Allow {reserve[kind] >> 20} MiB free to prepare {kind}")
            with tempfile.TemporaryDirectory(dir=base, prefix="build-") as d:
                folder = Path(d)/"ready"
                folder.mkdir()
                generate = dict(textures=textures, sounds=sounds, movies=movies)[kind]
                summary = generate(folder, disc, entries, path if kind == "movies" else cart,
                                   None if kind == "movies" else Filters(work))
                files = manifest(folder)
                summary["bytes"] = sum(size for size, _ in files.values())
                save(folder/"pack.json", dict(key=token, version=SPEC["version"], kind=kind, files=files,
                                              paired=paired, disc=MEDIA["psx"]["sha256"],
                                              n64=MEDIA["n64"]["sha256"] if paired else None, summary=summary))
                # Move an older generation aside until installation and the pointer update both succeed.
                # Never remove a directory we cannot authenticate as our own generated cache.
                prior = Path(d)/"previous" if previous else base/(kind+"-preserved-"+uuid.uuid4().hex)
                if destination.exists():
                    if not previous:
                        print("Preserving unrecognized pack as", prior.name, flush=True)
                    destination.rename(prior)
                try:
                    folder.rename(destination)
                    save(pointer, dict(key=token, paired=paired, digest=sha(destination/"pack.json")))
                except Exception:
                    if destination.exists():
                        destination.rename(folder)
                    if prior.exists():
                        prior.rename(destination)
                    raise
            print("Ready", kind, summary, flush=True)
