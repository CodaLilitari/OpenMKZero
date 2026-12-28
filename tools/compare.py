"""Offline visual and sound report from a successful enhancement replay."""
from __future__ import annotations

import base64
import json
import struct
import zlib

import audition
from gpucheck import png
import library
import packs
import pixels
from work import ROOT, atomic, digest, image, sha


def tile(file, key, width, height):
    """Read the exact entry consumed by a live GPU upload."""
    header = struct.Struct("<8sII")
    item = struct.Struct("<QHHIII")
    with file.open("rb") as stream:
        tag, start, count = header.unpack(stream.read(header.size))
        if tag != b"MKZTEX01" or count > 65536 or start+count*item.size != file.stat().st_size:
            raise ValueError("Bad texture index")
        stream.seek(start)
        for address,w,h,offset,length,crc in item.iter_unpack(stream.read(count*item.size)):
            if address != int(key,16):
                continue
            if (w,h) != (width,height) or offset < header.size or offset+length > start or length > 2**21:
                raise ValueError("Bad live tile bounds")
            stream.seek(offset)
            decoder = zlib.decompressobj()
            data = decoder.decompress(stream.read(length), w*h*4+1)
            if not decoder.eof or decoder.unused_data or len(data)!=w*h*4 or zlib.crc32(data)!=crc:
                raise ValueError("Live tile checksum mismatch")
            return data
    raise ValueError("Missing live texture")


def fighters(disc, folder, poses, filters):
    """Assemble two 4x tiles on a common matte for a clean source comparison."""
    data = disc.read_file(disc.find("/CHARS2/MKSZ.BIN"))
    records = list(pixels.poses(data,"<"))
    palettes = dict(pixels.palettes(data,"<",records[-1].address))
    if [p["index"] for p in poses] != [221,225] or len({p["source"] for p in poses})!=1:
        raise ValueError("Unexpected Temple pose pair")
    paired = poses[0]["source"] == "NMYE"
    w,h = 512,496
    before, after = (bytearray(b"\x0e\x20\x32")*(w*h) for _ in range(2))
    for pos, (p,clut) in enumerate(zip(poses,(0x39500,0x39584))):
        pose, palette = records[p["index"]], palettes[clut]
        indices = pixels.decode(data,"<",pose)
        tw, th = pose.width*4, pose.height*4
        if tw > w//2 or th > h:
            raise ValueError("Invalid pose extent")
        active = tile(folder/packs.ATLAS,p["key"],tw,th)
        reference = filters.texture(indices,palette,pose.width,pose.height,4)
        if (active!=reference) != paired:
            raise ValueError("Unexpected pose source")
        dx = pos*(w//2)+(w//2-tw)//2
        dy = (h-th)//2
        for y in range(th):
            for x in range(tw):
                a = (y*tw+x)*4
                b = ((y+dy)*w+x+dx)*3
                if active[a+3]:
                    after[b:b+3] = active[a:a+3]
                if paired:
                    if reference[a+3]:
                        before[b:b+3] = reference[a:a+3]
                else:
                    idx = indices[y//4*pose.width+x//4]
                    word = struct.unpack_from("<H",palette,idx*2)[0]
                    if word:
                        channels = [(word>>shift)&31 for shift in (0,5,10)]
                        before[b:b+3] = bytes((v<<3)|(v>>2) for v in channels)
    return paired,png(before,w,h),png(after,w,h)


def encode(data):
    return base64.b64encode(data).decode("ascii")


def document(payload):
    # Only generated numbers, fixed labels, MIME data and digest-checked inputs.
    # Never substitute asset strings into markup or executable JavaScript.
    template = (ROOT/"tools/compare.html").read_text(encoding="utf-8")
    if template.count("@REPORT@") != 1:
        raise ValueError("Invalid comparison template")
    raw = json.dumps(payload,ensure_ascii=True,separators=(",",":")).replace("<",r"\u003c")
    return template.replace("@REPORT@",raw)


def write(work, driver, scale, images, audio):
    from psxdisc import Disc
    out = work/"checks/enhanced"
    prefix = f"{driver}-{scale}x-"
    frame = images[prefix+"temple-enhanced"]
    pictures = {}
    for name in ("temple-original","temple-enhanced","temple-edges","cinema-original","cinema-enhanced"):
        content = (out/(prefix+name+".png")).read_bytes()
        if digest(content) != images[prefix+name]["sha256_png"]:
            raise ValueError("Capture changed during comparison")
        pictures[name] = encode(content)
    folder,_ = packs.available(work,"textures",verify=True)
    filters = packs.Filters(work)
    with Disc(str(image(work,"psx"))) as disc:
        paired, original, current = fighters(disc,folder,frame["live_poses"],filters)
        clips = audition.examples(work,disc,filters)
    pictures["pose-original"] = encode(original)
    pictures["pose-active"] = encode(current)
    data = dict(version=library.VERSION, driver=driver, width=frame["width"], height=frame["height"],
                paired=paired, pictures=pictures, samples=clips, audio=audio)
    file = out/"compare.html"
    atomic(file,document(data))
    return dict(sha256=sha(file), driver=driver, examples=len(clips), paired_poses=paired)
