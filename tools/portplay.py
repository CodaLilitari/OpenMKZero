"""The native port, one step at a time: hold buttons, look where everybody is, go on. The MCP server uses it.

    with Game(work, "3/2") as game:
        game.step(60, "right")
        print(game.look()["hero"])
        game.save("a_walk")             # tools/port.py compare a_walk: the same input to the original and to the port

The game waits while its caller thinks, and the same steps always lead to the same place. No memory card is used, and nothing is written into
the game's memory. safe=True keeps Sub-Zero alive, as many of the recorded routes do.
"""
from __future__ import annotations

import collections
import os
import re
import struct
import subprocess
import tempfile
import threading
import time
from pathlib import Path

import gpucheck
import native
import port
import psx
from media import prepare_psx
from psxagent import BUTTONS, Agent, AgentError
from work import ROOT, atomic

PLACES = [place for level, stages in port.STAGES.items() if level != "arena" for place in stages.split()]
LEVELS = {0: "Temple", 1: "Wind", 2: "Water", 3: "Earth", 4: "Prison", 5: "Fire", 7: "Duels", 8: "Bridge", 9: "Fortress"}
PLAY, PAUSED = 2, 27
MODES = {1: "menu", PLAY: "play", 22: "his things", 23: "no credit left", 24: "list of levels", 25: "demo", 26: "between", PAUSED: "paused"}
WHO = {4: "Sub-Zero", 8: "god of wind", 11: "god of water", 12: "god of fire", 13: "Kia", 18: "Scorpion", 19: "Jataaka", 27: "Quan Chi",
       28: "Sareena", 29: "Shinnok"}
# Mesh fighters are controlled by their own processes. See stone_giant.cpp, big_guards.cpp and machine.cpp.
GIANT_FIGHTS, GUARD_FIGHTS, GIANT, GUARD, GIANT_OBJ = 0x800d7670, 0x800d7674, 0x800d7e1c, 0x800d7fbc, 0x800d8088
MACHINE_FIGHTS, MACHINE, MACHINE_OBJ = 0x800d7eee, 0x80136a70, 0x800d81f4
BRIDGE_TRAPS = 0x801369b0                                     # ten spike zones followed by three crusher zones
AMULET_TAKEN, HERO_IS_OUT = 0x800d7ad6, 0x80135d98              # Fortress, final hall
BONUS = 0x800d826e                                            # show_ending plays two extra films
BLADES = {3: 0x8013a0bc, 9: 0x80135b74}
MESHES, MESH_COUNT = 0x800d8070, 0x800d7620
LARGE = {30: "stone giant", 31: "spear guard", 32: "fire guard", 33: "lightning guard", 34: "machine"}
HIDDEN, SEE_THROUGH = 0x20, 0x2000
NAME = r"[a-z][a-z0-9_]{0,31}"                                   # of a route that is kept

# Where the game has things: port/mkz.h, play.h and level.h
OWN, OWN_SIZE = 0x800d7600, 0xe00                               # its variables
LEVEL, STAGE, MODE, WAITS = 0x800d76a8, 0x800d8074, 0x800d7eea, 0x800d8084
HERO, FIRST_PROCESS, LIVES, POINTS = 0x800d7f88, 0x800d7e94, 0x800d7d48, 0x800d7dc4
DIFFICULTY, CREDITS, OPENED, AT_LOCK = 0x800d7df6, 0x800d8184, 0x800d7ee4, 0x800d8280
THINGS = 0x800ace28
SCENE, LEVEL_FILE = 0x800f9310, 0x800d82f4
FLOORS, FLOOR_COUNT, ROPES, ROPE_COUNT, SPOTS, SPOT_COUNT = 0x800d7f18, 0x800d7f78, 0x800d7da4, 0x800d7e28, 0x800d7d7c, 0x800d82e0
FLOOR_THERE = 0x80128be8                                        # a byte for each. A trapdoor's is 0 once it is open
# FINDS in each level. A sleeping show_finds keeps its table in a1.
# proc.func records a change of routine, not the entry point of a spawned process.
FINDS = {0: 0x80135850, 1: 0x8013bf9c, 2: 0x801371c0, 3: 0x80139970,
         4: 0x801365ac, 5: 0x80135bc8, 8: 0x80136780, 9: 0x8013594c}
LOCK_EVENTS = {1: (19, 27, 28), 2: (4, 10, 13), 5: (1,), 8: (9,)}
MIRRORED = 0x10


def spot_kind(level, kind):
    """A zone can also set the camera. Decode it the way the level's own watcher does."""
    if level == 0 and kind < 0x4000:                         # Temple flags, including 0x180 for the scroll
        if kind & 0x80:
            return "lever"
        if kind & 0x30 and not kind & 0x800:
            return "deadly"
    if level == 3 and not kind & 0x8000:                     # call_for_places uses the first set bit from bit four
        flags = kind & 0xfff0
        return {0x20: "deadly", 0x800: "lock", 0x1000: "lock", 0x2000: "lock"}.get(flags & -flags)
    if kind & 0xc000 == 0x8000:                            # level.h: WHAT_HAPPENS, not a camera rule
        event = kind >> 4 & 0xff
        if event in LOCK_EVENTS.get(level, ()):
            return "lock"
        if level == 5 and event == 4:
            return "heat"
    return None


class TimedAgent(Agent):
    """Nothing the game does takes two minutes."""

    def ask(self, command):
        timer = threading.Timer(120, lambda: self.child.poll() is None and self.child.kill())
        timer.daemon = True
        timer.start()
        try:
            return super().ask(command)
        finally:
            timer.cancel()


class Game:
    def __init__(self, work, place=None, safe=False, films=False):
        """place: 3/2 is the second stage of level 3. Without one the game begins as it does for a player."""
        if place not in (None, *PLACES):
            raise ValueError("No game begins at " + str(place))
        player = native.names(work)[0]
        native.validate(work, [player])
        boot, disc = prepare_psx(work)
        self.work, self.place, self.safe, self.films = work, place, safe, films
        options = {"clock": "still", "loading": "short"}
        if not films:
            options["movies"] = "off"
        if place:
            options["level"] = place
        if safe:
            options["health"] = "keep"
        self.agent = TimedAgent(player, boot, disc, stack=psx.SPEC["stack"], options=options)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.agent.close()

    def step(self, frames, *buttons):
        self.agent.step(frames, *buttons)

    def shot(self):
        """The picture as a binary PPM"""
        return self.agent.shot()

    def begin(self):
        """Through the menus with Start, until Sub-Zero does what the player wants."""
        for _ in range(150):
            seen = self.look()
            if seen["at"] == "play" and seen.get("can_act"):
                return seen
            if seen["at"] == "play":
                self.step(30)                                   # the level is shown first
            else:
                self.step(6, "start")
                self.step(54)
        raise AgentError("The level did not begin")

    # ---- what there is to see -------------------------------------------------------------------------------------
    def memory(self, address, size):
        """Read a byte range. The agent accepts only aligned words, even for lists of shorts."""
        offset = address & 3
        address -= offset
        end = size + offset
        data = b""
        while len(data) < end:
            words = min(1024, (end - len(data) + 3) // 4)
            data += struct.pack(f"<{words}I", *self.agent.peek(address + len(data), words))
        return data[offset:end]

    def processes(self, first):
        """Each one's own part of the memory, in the order of turns"""
        while first:
            data = self.memory(first, 0x420)
            yield first, data
            first, = struct.unpack_from("<I", data)

    @staticmethod
    def fighter(process, own):
        """process: his part of the memory. own: his object's"""
        x, y = struct.unpack_from("<2i", own, 0x2c)
        flags, = struct.unpack_from("<H", own, 0x8c)
        who, = struct.unpack_from("<H", own, 0x78)
        health, = struct.unpack_from("<H", process, 0x354)
        action, = struct.unpack_from("<H", process, 0x3aa)
        in_air, = struct.unpack_from("<H", process, 0x3b2)
        return {"who": WHO.get(who, who), "x": x >> 8, "y": y >> 8, "faces": "left" if flags & MIRRORED else "right", "health": health,
                "action": f"{action:#x}", "in_air": bool(in_air)}

    def look(self, around=False):
        """Where the game is, and who is there. x grows to the right and y downwards. Full health is 166.
        around: also what one can stand on, climb, use, take or die from within about three screens."""
        own = self.memory(OWN, OWN_SIZE)
        at = lambda address, kind="i": struct.unpack_from("<" + kind, own, address - OWN)[0]
        mode, held = at(MODE, "H"), self.agent.state["buttons"]
        seen = {"frame": self.agent.frame, "buttons": [name for n, name in enumerate(BUTTONS) if held >> n & 1], "at": MODES.get(mode, mode)}
        if at(LEVEL) == 11 and mode == 26:                     # show_ending leaves the level number set in the title menu
            seen.update(at="ending", level="Ending", bonus=bool(at(BONUS, "B")))
            return seen
        if mode not in (PLAY, PAUSED) or not at(HERO, "I"):
            return seen
        level = at(LEVEL)
        seen.update(level=LEVELS.get(level, level), stage=at(STAGE, "h"), can_act=mode == PLAY and not at(WAITS),
                    lives=at(LIVES), credits=at(CREDITS, "h"), difficulty=at(DIFFICULTY, "h"), experience=at(POINTS))
        foes, finds, blades = [], None, None
        final_hall = level == 9 and seen["stage"] == 9
        if final_hall:
            seen["amulet_taken"] = bool(at(AMULET_TAKEN, "h"))
        large, body = 0, 0
        if level == 3 and at(GIANT_FIGHTS):
            large, body = at(GIANT, "I"), at(GIANT_OBJ, "I")
        elif level in (4, 8) and at(GUARD_FIGHTS):
            large, body = at(GUARD, "I"), at(GIANT_OBJ, "I")
        elif level == 8 and at(MACHINE_FIGHTS, "B"):
            # Only the Bridge overlay contains this variable.
            large, = struct.unpack("<I", self.memory(MACHINE, 4))
            body = at(MACHINE_OBJ, "I")
        for address, data in self.processes(at(FIRST_PROCESS, "I")):
            # The blades' process keeps its list in a8. A level can also load rooms without it.
            if around and level in BLADES and struct.unpack_from("<I", data, 0x414)[0] == BLADES[level]:
                blades = BLADES[level]
            pid, = struct.unpack_from("<H", data, 0x3d8)
            me, = struct.unpack_from("<I", data, 0x3e0)
            count, first = struct.unpack_from("<2I", data, 0x3f4)
            if level == 5:
                # Fire spawns show_finds with 19 entries. begin_find reuses a0 for
                # the lever number, while show_finds retains its count locally.
                count = 19
            if pid == (0x19 if level == 5 else 0x15) and first == FINDS.get(level) and 0 < count <= 24:
                finds = first, count
            # Earth uses separate processes for the two spirits. Other effects can share
            # a fighter's object or reuse its process number during a scene change.
            spirit = level == 3 and pid in (0x50, 0x52)
            big = address == large and me == body
            transforming = final_hall and pid == 0x57
            if me and (1 <= pid <= 5 or spirit or big or transforming):
                obj = self.memory(me, 0x90)
                one = self.fighter(data, obj)
                # be_the_arm uses its own fighter process with the same character.
                if one["who"] == "Shinnok" and struct.unpack_from("<H", obj, 0x72)[0] == 0x40:
                    continue
                if transforming and me == at(GIANT_OBJ, "I") and one["who"] == "Shinnok":
                    one["who"] = "giant Shinnok"
                    seen["escape"], = struct.unpack("<h", self.memory(HERO_IS_OUT, 2))
                if spirit:
                    look, = struct.unpack_from("<I", obj, 0x64)
                    if one["who"] != 25 or look & HIDDEN:
                        continue
                    one.update(who="stone spirit", translucent=bool(look & SEE_THROUGH))
                if big:
                    if one["who"] not in LARGE:
                        continue
                    one["who"] = LARGE[one["who"]]
                if pid == 1:
                    del one["who"]
                    one["on_rope"] = bool(struct.unpack_from("<h", data, 0x3b0)[0])
                    one["power"] = struct.unpack_from("<H", data, 0x356)[0]
                    seen["hero"] = one
                else:
                    foes.append(one)
        seen["opponents"] = foes
        if around and "hero" in seen:
            seen["around"] = self.around(at, seen["hero"], finds, blades)
            seen["inventory"] = [n for n in struct.unpack("<10i", self.memory(THINGS, 40)) if n >= 0]
            seen.update(opened=at(OPENED), at_lock=at(AT_LOCK, "H"))
        return seen

    def crystal_x(self, file, depth, y):
        """fight_guardian keeps moving the find's x with the falling opponent.
        show_finds positions the visible object only once, when it appears.
        Each guardian has her own floor. Keep its base y as the crystal bobs."""
        address, = struct.unpack("<I", self.memory(SCENE, 4))
        for _ in range(70):                                    # port/objects.cpp: OBJECTS
            if not address:
                break
            obj = self.memory(address, 0x9c)
            address, = struct.unpack_from("<I", obj)
            look, = struct.unpack_from("<I", obj, 0x64)
            if look & HIDDEN or not look & SEE_THROUGH:
                continue
            if struct.unpack_from("<I", obj, 0x98)[0] != file or struct.unpack_from("<h", obj, 0x5c)[0] != depth:
                continue
            if struct.unpack_from("<H", obj, 0x8c)[0] & 0x1000:  # ordinary Fortress pickups
                continue
            x, bob = struct.unpack_from("<2i", obj, 0x2c)
            if abs((bob >> 8) - y) < 128:
                return x >> 8
        return None

    def around(self, at, hero, finds, blades=None):
        near = lambda x, y: abs(x - hero["x"]) < 1000 and abs(y - hero["y"]) < 800
        floors, ropes, spots, things = [], [], [], []
        there = self.memory(FLOOR_THERE, 200)
        for n in range(at(FLOOR_COUNT)):
            if not there[n]:
                continue
            data = self.memory(at(FLOORS, "I") + n * 0xb8, 0x98)
            x, y, _, count = struct.unpack_from("<4i", data)
            points = [struct.unpack_from("<2h", data, 16 + 8 * i) for i in range(min(count, 16))]
            if points and (near(x + points[0][0], y) or near(x + points[-1][0], y) or x + points[0][0] < hero["x"] < x + points[-1][0] and near(hero["x"], y)):
                floors.append([[x + a, y + b] for a, b in (points[0], points[-1])])
        for n in range(at(ROPE_COUNT)):
            data = self.memory(at(ROPES, "I") + n * 0xb8, 0x40)
            x, y, _, count, _, hangs = struct.unpack_from("<4i2h", data)
            points = struct.unpack("<" + "4h" * 16, self.memory(at(ROPES, "I") + n * 0xb8 + 0x38, 0x80)) if hangs and 0 < count <= 16 else ()
            if points:
                # The Temple rope spans several screens. Its anchor can be far above the player.
                end = 4 * (count - 1)
                top, foot = [x + points[0], y + points[1]], [x + points[end], y + points[end + 1]]
                if (min(top[0], foot[0]) - 1000 < hero["x"] < max(top[0], foot[0]) + 1000 and
                        min(top[1], foot[1]) - 800 < hero["y"] < max(top[1], foot[1]) + 800):
                    ropes.append([top, foot])
        traps = {}
        if at(LEVEL) == 8:
            # work_spikes and work_crushers use spot indices, independently of watch_bridge's event flag.
            indices = struct.unpack("<13h", self.memory(BRIDGE_TRAPS, 26))
            traps.update(dict.fromkeys(indices[:10], "spikes"))
            traps.update(dict.fromkeys(indices[10:], "crusher"))
        for n in range(at(SPOT_COUNT)):
            x, y, _, w, h, there, kind = struct.unpack("<6iI", self.memory(at(SPOTS, "I") + n * 0x3c, 0x1c))
            if near(x, y):
                # A drawing-order event shares the first spike zone. It doesn't disable the trap.
                what = (spot_kind(at(LEVEL), kind) if there else None) or traps.get(n)
                if what:
                    spots.append({"what": what, "x": x, "y": y, "wide": w, "high": h})
        for n in range(finds[1] if finds else 0):
            data = struct.unpack("<12i", self.memory(finds[0] + n * 0x30, 0x30))
            x, y = data[0] >> 8, data[1] >> 8                  # find positions share the fighter's fixed-point units
            if data[11] or data[5] & 0x8000:
                continue
            if at(LEVEL) == 9 and n < 3:
                x = self.crystal_x(at(LEVEL_FILE, "I"), data[3], y)
            if x is not None and near(x, y):
                things.append([x, y])
        swinging = []
        if blades and at(MESHES, "I"):
            count, = struct.unpack("<h", self.memory(blades, 2))
            if 0 < count <= at(MESH_COUNT):
                for n in struct.unpack(f"<{count}h", self.memory(blades + 2, count * 2)):
                    if not 0 <= n < at(MESH_COUNT):
                        continue
                    # falls.cpp: the mesh's translation is the pivot. Only these four poses can strike.
                    x, y, frame = struct.unpack("<2i16xi", self.memory(at(MESHES, "I") + n * 0x48 + 0x2c, 0x1c))
                    if near(x, y):
                        swinging.append({"x": x, "y": y, "frame": frame, "low": frame in (9, 10, 29, 30)})
        return {"floors": floors, "ropes": ropes, "spots": spots, "things": things, "blades": swinging}

    # ---- the same again, elsewhere ------------------------------------------------------------------------------------
    def route(self):
        """What has been pressed so far, as a file for checks/routes"""
        head = ["# US PlayStation: played step by step.", f"# frames: {self.agent.frame}"]
        head += [f"# level: {self.place}"] if self.place else []
        if not self.films:
            head.append("# movies: off")
        if self.safe:
            head.append("# health: keep")
        return "\n".join([*head, *(line for line in self.agent.script().splitlines() if not line.startswith("#"))]) + "\n"

    def save(self, name):
        if not re.fullmatch(NAME, name) or (ROOT / "checks/routes" / (name + ".txt")).exists():
            raise ValueError("A route needs a name of its own: small letters, digits and _")
        folder = self.work / "checks/soak"
        folder.mkdir(parents=True, exist_ok=True)
        atomic(folder / (name + ".txt"), self.route())


def window(work, route, seconds=20, driver="", scale=3, wide=True, pictures=native.PICTURES[0], env=None, pace=None):
    """Plays a route in the real window, as fast as a player sees it, with sound. Returns how evenly the pictures came, and the last one.
    pace: "screen" or "console". Without it, what the launcher does."""
    script = port.route_file(work, route)
    if not script.is_file():
        raise ValueError("There is no such route")
    header = collections.defaultdict(list)
    for key, value in re.findall(r"(?m)^# (\w+): (.+)$", script.read_text(encoding="utf-8")):
        header[key].append(value)
    player = native.names(work)[1]
    native.validate(work, [player])
    boot, disc = prepare_psx(work)
    frames = min(int(header["frames"][0]), seconds * 60)
    pace = pace or ("console" if pictures == native.PICTURES[-1] else "screen")
    options = {"pictures": pictures, "pace": pace, "clock": "still"} | {key: " ".join(header[key]) for key in ("level", "movies", "health", "change") if key in header}
    with tempfile.TemporaryDirectory(prefix="mkz-window-") as folder:
        report, picture = Path(folder) / "report.txt", Path(folder) / "last.ppm"
        args = [*psx.player_args(work, player, boot, disc), "--instant-cd", "--input", str(script), "--frames", str(frames), "--title", "OpenMKZero",
                "--renderer", "gpu", "--res-scale", str(scale), "--report", str(report), "--frame", str(picture)]
        args += [*(["--gpu-driver", driver] if driver else []), *(["--widescreen"] if wide else [])]
        if "card" in header:
            args += ["--card", str(port.card_for(Path(folder), header["card"][0]))]
        for option in options.items():
            args += ["--option", "=".join(option)]
        began = time.monotonic()
        env = dict(os.environ if env is None else env, OPENMKZERO_MEASURE="1")
        p = subprocess.run(args, cwd=folder, env=env, capture_output=True, text=True, errors="replace", timeout=seconds + 120)
        took = time.monotonic() - began
        if not report.exists() or not picture.exists():
            raise RuntimeError("The window did not open: " + p.stderr[-300:])
        text = port.completed(p, report, frames)
        used = re.search(r"^renderer: (.+)$", text, re.M)
        even = re.search(r"^Pictures: (\d+) shown, ([\d.]+) ms apart, ([\d.]+)% within 3 ms of that, longest ([\d.]+) ms after ([\d.]+) s$", text, re.M)
        result = {"route": route, "frames": frames, "seconds": round(took, 1), "renderer": used[1] if used else "?"}
        if even:
            result["pictures"] = {"shown": int(even[1]), "ms_apart": float(even[2]), "percent_even": float(even[3]), "longest_ms": float(even[4]), "longest_after_s": float(even[5])}
        drawn = re.search(r"^Drawn: ([\d.]+) ms after they were handed over, the longest ([\d.]+) ms$", text, re.M)
        if drawn:
            result["drawn"] = {"ms": float(drawn[1]), "longest_ms": float(drawn[2])}
        corners = re.search(r"^Triangles: (\d+) of (\d+) with their exact corners$", text, re.M)
        if corners:
            result["triangles"] = {"exact": int(corners[1]), "of": int(corners[2])}
        # Where the system says when the screen refreshes: Windows
        stays = re.search(r"^Refreshes: (?:(\d+) of (\d+) pictures at the one they were made for, )?most stayed for (\d+)", text, re.M)
        if stays:
            result["refreshes"] = {"each": int(stays[3])} | ({"in_time": int(stays[1]), "of": int(stays[2])} if stays[1] else {})
        late = re.search(r"^Late: by ([\d.]+) ms on average\. (.+)$", text, re.M)
        if late:
            result["late"] = {"ms": float(late[1])} | dict(zip(("behind", "overslept", "game", "window", "orders", "card"), map(int, re.findall(r"\d+", late[2]))))
            result["first_late"] = re.findall(r"^  late at (.+)$", text, re.M)[:10]
        screen = re.search(r"^Screen: ([\d.]+) .*? the game at ([\d.]+)%(?:.*want of time: (\d+))?", text, re.M)
        if screen:
            result["screen"] = {"rate": float(screen[1]), "percent_speed": float(screen[2])} | ({"left_out": int(screen[3])} if screen[3] else {})
        sound = re.search(r"^Sound: (\d+) gaps", text, re.M)
        if sound:
            result["sound_gaps"] = int(sound[1])
        ppm = picture.read_bytes()
        size = re.match(rb"P6\n(\d+) (\d+)\n255\n", ppm)
        return result, gpucheck.png(ppm[size.end():], int(size[1]), int(size[2]))
