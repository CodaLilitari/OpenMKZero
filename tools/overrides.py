"""Apply pinned, exact-context build overlays to external copies. No Git needed in the player ZIP."""
from __future__ import annotations

import re
from work import ROOT, PSY, atomic, digest, sha, verified

PATCH = ROOT / "patches/psyq-video.patch"
INPUTS = {
    "gpu_hw.c": "8817551afbdbd9b196ccae4cc3b59850ededa915322c2e7b7d5ece1874a74d87",
    "cdrom.c": "0b3dc542d091eeff1d8a675eec269a4bc2a576389f9e97df5a965d0985cba914",
    "png_io.c": "7a0fb826f3a54f888a00364136d8270fa844660dd5bcff09476680b77e6c4035",
    "play.c": "cada940c515a8a0df4712e0e515a43cc48b41767ba4088f3fee641334570de21",
}
HEADERS = ROOT / "src/presentation"


def overlay(path, patch):
    """Only accept the named file and exact hunk positions. Never open a path from a diff."""
    lines = path.read_text(encoding="utf8").splitlines(keepends=True)
    content = patch.read_text(encoding="utf8").splitlines(keepends=True)
    output, start, active, changes = [], 0, False, 0
    for line in content:
        if line.startswith("diff --git "):
            active = False
        elif line.startswith("--- "):
            active = line.rstrip() == "--- a/runtime/" + path.name
        elif not active or line.startswith("+++ "):
            continue
        elif line.startswith("@@ "):
            n = int(re.match(r"@@ -(\d+)", line)[1])-1
            if not start <= n <= len(lines):
                raise ValueError("Invalid patch position")
            output.extend(lines[start:n])
            start = n
            changes += 1
        elif line[0] in " +-":
            if line[0] != "+":
                if start >= len(lines) or lines[start] != line[1:]:
                    raise ValueError(f"{path.name} patch mismatch on line {start+1}")
                start += 1
            if line[0] != "-":
                output.append(line[1:])
        else:
            raise ValueError("Unexpected patch line")
    if not changes:
        raise ValueError(f"No patch for {path.name}")
    return "".join(output + lines[start:]).encode("utf8")


def presentation(work):
    replacements = {}
    for name, expected in INPUTS.items():
        source = verified(PSY/"runtime"/name, expected)
        data = overlay(source, PATCH)
        target = work/"build/psx"/("video-"+sha(PATCH)[:16])/name
        if not target.exists() or sha(target) != digest(data):
            atomic(target, data)
        replacements[source] = target
    return replacements
