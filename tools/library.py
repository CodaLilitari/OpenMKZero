"""Shared controls for the graphical launcher, standard CLI and testing tools."""
from __future__ import annotations

import json
import os

import packs
import psx
from work import MEDIA, ROOT, image

VERSION = json.loads((ROOT / "config/release.json").read_bytes())["version"]


def selected(names):
    if names == "all":
        return packs.KINDS
    if not names:
        return ()
    parts = names.split(",")
    if len(set(parts)) != len(parts) or any(name not in packs.KINDS for name in parts):
        raise ValueError("Select all or a comma-separated subset of textures,movies,sounds")
    return tuple(parts)


def presentation(work, names="", fullscreen=False, edges=False):
    """Validate the complete chosen packs. Ignore inherited settings from earlier sessions."""
    args, env = [], dict(os.environ)
    env.pop("OPENMKZERO_CINEMA", None)
    env.pop("OPENMKZERO_FULLSCREEN", None)
    env.pop("OPENMKZERO_EDGES", None)
    if edges:
        env["OPENMKZERO_EDGES"] = "1"
    if fullscreen:
        env["OPENMKZERO_FULLSCREEN"] = "1"
    for kind in selected(names):
        available = packs.available(work, kind, verify=True)
        if not available:
            raise ValueError(f"Build {kind} before enabling it")
        folder, _ = available
        if kind == "movies":
            env["OPENMKZERO_CINEMA"] = str(folder / packs.PROFILE)
        else:
            args.extend(["--texture-pack" if kind == "textures" else "--audio-pack", str(folder)])
    return args, env


def status(work):
    import cartridge
    info = dict(version=VERSION, work=str(work), paired=False)
    for key, spec in MEDIA.items():
        valid = False
        state = "missing"
        if (work / "inputs" / spec["filename"]).is_file():
            try:
                image(work, key)
                valid = True
                state = "installed"
                if key == "psx":
                    psx.validate_build(work, psx.names(work), True)
                else:
                    cartridge.ready(work, True)
                    cartridge.ready(work, False)
                state = "ready"
            except (ValueError, OSError, KeyError, TypeError):
                if not valid:
                    state = "invalid"
        info[key] = state
    for key in packs.KINDS:
        try:
            result = packs.available(work, key)
            info[key] = result[1]["count"] if result else 0
            if result and key == "textures":
                meta = json.loads((result[0] / "pack.json").read_bytes())
                info["paired"] = bool(meta["paired"])
        except (ValueError, OSError, KeyError, TypeError):
            info[key] = -1
    return info
