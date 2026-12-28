"""Controlled dry SPU comparisons. No music, sequences, memory card or live audio device."""
from array import array
import base64
import io
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

import packs
from work import PSY, ROOT, EXE, compiler


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def build_probe(folder):
    exe = folder/("probe"+EXE)
    runtime = PSY/"runtime"
    cmd = [compiler(), "-std=c11", "-O2", "-fwrapv", "-fno-strict-aliasing",
           "-D_CRT_SECURE_NO_WARNINGS", "-I", runtime, ROOT/"tools/sound_probe.c",
           runtime/"audio_pack.c", "-o", exe]
    subprocess.run(cmd, check=True, cwd=folder, timeout=60)
    return exe


def render(exe, folder, cases):
    """Return each hardware voice and its dry output, with no CD or sequence source."""
    # Match the player's little-endian PCM format on the supported hosts.
    payload = b"".join(struct.pack("<II", len(raw), pitch)+raw for i, pitch, raw in cases)
    args = [exe, folder] if folder else [exe]
    result = subprocess.run(args, input=payload, stdout=subprocess.PIPE, cwd=exe.parent,
                            timeout=90, check=True, env=dict(os.environ, PSX_DUMP_VAG_HASHES="0"))
    cursor = 0
    output = {}
    for i, pitch, raw in cases:
        n = (len(raw)//16*28*4096+pitch-1)//pitch
        pair = array("h", result.stdout[cursor:cursor+4*n])
        check(len(pair) == 2*n, f"Short SPU read for {i} at pitch {pitch}")
        output[i, pitch] = pair[::2], pair[1::2]
        cursor += 4*n
    check(cursor == len(result.stdout), "Unexpected SPU output length")
    return output


def pair(a, b):
    """Match levels without boosting either side. The intermediate always stays local."""
    def level(samples):
        return math.sqrt(sum(v*v for v in samples)/len(samples))

    check(len(a) == len(b) and a != b, "Listening pair must be aligned and different")
    la, lb = level(a), level(b)
    target = min(3276.8,la,lb)
    check(target > 0 and max(max(map(abs,a)),max(map(abs,b))) < 32767, "Missing or clipped dry voice")
    first = array("h",(round(v*(target/la)) for v in a))
    second = array("h",(round(v*(target/lb)) for v in b))
    check(abs(20*math.log10(level(first)/level(second))) < .01, "Listening levels diverged")
    pad = array("h",[0])*4410
    samples = pad+first+array("h",[0])*19845+second+pad
    buf = io.BytesIO()
    with wave.open(buf,"wb") as f:
        f.setparams((1,2,44100,len(samples),"NONE","uncompressed"))
        f.writeframes(samples.tobytes())
    return base64.b64encode(buf.getvalue()).decode("ascii")


def examples(work, disc, filters):
    """Six Temple one-shots at observed pitches. Three later cues at the same fixed pitch."""
    current, summary = packs.available(work,"sounds",verify=True)
    catalog = json.loads((current/"sources.json").read_bytes())
    check(len(catalog) == summary["count"] == 428, "Expected complete sound pack")
    # Source IDs and pitch register values observed in the 5,020-frame replay.
    temple = {49:1024,123:512,125:512,113:1024,39:512,26:949}
    alternate = {53:1024,294:1024,250:1024} if summary["cartridge"] else {}
    names = {v["id"]:name for name,v in catalog.items() if v["id"] in temple or v["id"] in alternate}
    meta = disc.read_file(disc.find("/LSDS/SUBZERO.WMD"))
    wanted = {"/LCDS/FIGHTSFX.LCD","/LCDS/SZL1SFX.LCD"}
    if alternate:
        wanted.update(("/LCDS/SZL2SFX2.LCD","/LCDS2/SZL7SFX2.LCD","/LCDS2/SZL9FXSH.LCD"))
    source = {}
    for bank in sorted(wanted):
        for i,raw,loop in packs.recordings(meta,disc.read_file(disc.find(bank))):
            if i in names and not loop and catalog[names[i]]["bank"] == bank:
                check(names[i] == f"vag_{filters.hash(raw):016x}_r44100.wav", "Wrong voice key")
                source[i] = raw
    check(set(source) == set(temple)|set(alternate), "Missing comparison sample")
    with tempfile.TemporaryDirectory(dir=work/"checks") as folder:
        base = Path(folder)
        exe = build_probe(base)
        cases = [(i,p,source[i]) for i,p in (temple|alternate).items()]
        active = render(exe,current,cases)
        reference = render(exe,None,cases[:len(temple)])
        if alternate:
            # Build just three reference sounds, without swapping the installed pointer.
            temp = base/"disc"
            temp.mkdir()
            for i in alternate:
                check(catalog[names[i]]["source"]=="cartridge", "Expected a paired sound")
                data,_ = filters.sound(source[i])
                with wave.open(str(temp/names[i]),"wb") as f:
                    f.setparams((1,2,176400,0,"NONE","uncompressed"))
                    f.writeframes(data)
            reference.update(render(exe,temp,cases[len(temple):]))
        result = []
        for i,p,_ in cases:
            a, b = reference[i,p], active[i,p]
            check(a[0] == b[0], "Presentation changed the hardware voice")
            result.append(dict(cue=i, pitch=p, bank=Path(catalog[names[i]]["bank"]).stem,
                               frames=len(a[1]), paired=i in alternate, wav=pair(a[1],b[1])))
        return result
