"""What can be said about the native port without a disc: that it is whole, and that its tools agree with each other."""
from __future__ import annotations

import contextlib
import io
import json
import os
from pathlib import Path
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import native
import package
import port
import portplay
import psx
import work
from work import ROOT


class Port(unittest.TestCase):
    def test_every_routine_is_native(self):
        found, spare = port.definitions(), port.without_need()
        missing = [f"{module} {address:08x}" for module, address, _, kind in port.routes_known()
                   if kind != "library" and (module, address) not in found and (module, address) not in spare]
        self.assertEqual(missing, [])

    def test_table(self):
        with tempfile.TemporaryDirectory() as tmp:
            with contextlib.redirect_stdout(io.StringIO()):
                found = port.table(Path(tmp))
            made = Path(tmp) / "build/psx/port"
            rows = re.findall(r"^ROUTINE\((\w+), (0x[0-9a-f]{8}), (\w+), ", (made / "table.inc").read_text(encoding="utf-8"), re.M)
            self.assertEqual(len(rows), len(found))
            self.assertEqual(len({name for _, _, name in rows}), len(rows))                     # functions of C++ share one name space
            header = (made / "functions.h").read_text(encoding="utf-8")
            self.assertNotIn("inline constexpr todo", header)                                 # nothing is called that is not native
        for path in port.PORT.glob("*.cpp"):
            self.assertNotRegex(path.read_text(encoding="utf-8"), port.PLACEHOLDER, path.name)

    def test_pinned_routes(self):
        pins = json.loads(port.PINS.read_bytes())
        levels = set()
        for route, pin in pins.items():
            marks = pin["marks"]
            self.assertRegex(pin["sha256"], r"^[0-9a-f]{64}$")
            self.assertEqual(len(marks), pin["turns"] // port.MARK)
            text = (ROOT / "checks/routes" / (route + ".txt")).read_text(encoding="utf-8")
            self.assertRegex(text, r"(?m)^# frames: \d+$")
            if route == "fire_platform":
                # The missed landing is at turn index 23,827, beyond all four periodic marks.
                self.assertEqual(pin["turns"], 24334)
            else:
                self.assertGreaterEqual(len(marks), 7)
            self.assertTrue(all(re.fullmatch("[0-9a-f]{16}", m) for m in marks))
            levels.add(route.partition("_")[0])
        self.assertLessEqual(set(port.LEVELS), levels)

    def test_unassisted_route_only_uses_the_pad(self):
        lines = (ROOT / "checks/routes/unassisted.txt").read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines[:2], ["# US PlayStation: played step by step.", "# frames: 216288"])
        self.assertEqual(lines[2:30], [f"{f} start 6" for f in range(1, 1622, 60)])
        end = 0
        for row in lines[2:]:
            first, chord, frames = row.split()
            buttons = chord.split("+")
            self.assertLessEqual(set(buttons), set(portplay.BUTTONS) - {"l3", "r3"})
            self.assertEqual(len(buttons), len(set(buttons)))
            self.assertFalse({"up", "down"} <= set(buttons) or {"left", "right"} <= set(buttons))
            self.assertGreaterEqual(int(first), end)
            self.assertGreater(int(frames), 0)
            end = int(first) + int(frames)
        self.assertEqual(end, 191348)                          # the ending and bonus films play without input

    def test_routes(self):
        for path in sorted((ROOT / "checks/routes").glob("*.txt")):
            with self.subTest(path.name):
                lines = path.read_text(encoding="utf-8").splitlines()
                self.assertTrue(lines[0].startswith("# US PlayStation"))
                self.assertLess(max(map(len, lines)), 256)      # the player's buffer
                header = dict(line[2:].split(": ", 1) for line in lines[1:] if line.startswith("# "))
                self.assertRegex(header["frames"], r"^\d+$")
                self.assertIn(header.get("card", "new"), ("new", "blank", "full"))
                changes = " ".join(line[10:] for line in lines if line.startswith("# change: ")).split()
                self.assertLessEqual(len(changes), 64)          # and its list
                for change in changes:
                    self.assertRegex(change, r"^\d+:(hero=-?\d+/-?\d+|foe=\d+|floor=\d+|0x[0-9a-fA-F]+(\.[124])?=(-?\d+|0x[0-9a-fA-F]+))$")
                for line in lines:
                    if not line.startswith("#"):
                        self.assertRegex(line, r"^\d+ ([a-z0-9+]+ \d+|poke 0x[0-9a-f]{8}=0x[0-9a-f]{8})$")

    def test_cards(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertFalse(port.card_for(Path(tmp), "new").exists())                        # the player makes it
            self.assertEqual(port.card_for(Path(tmp), "blank").read_bytes(), bytes(0x20000))
            full = port.card_for(Path(tmp), "full").read_bytes()
            self.assertEqual((len(full), full[:2]), (0x20000, b"MC"))
            for n in range(64):                                 # each frame of the first block ends with its sum
                frame, total = full[n * 128:n * 128 + 128], 0
                for byte in frame[:127]:
                    total ^= byte
                if not 36 <= n < 63:
                    self.assertEqual(total, frame[127], n)
            self.assertEqual([full[n * 128] for n in range(1, 16)], [0x51] * 15)              # every block belongs to a file
            with self.assertRaisesRegex(ValueError, "memory card"):
                port.card_for(Path(tmp), "lost")
            self.assertEqual((Path(tmp) / "card.mcd").read_bytes(), full)

    def test_walks(self):
        with tempfile.TemporaryDirectory() as tmp:
            port.wander("walk", "4/3", 9000, 1, roams=True, folder=Path(tmp))
            first = (Path(tmp) / "walk.txt").read_text(encoding="utf-8")
            port.wander("walk", "4/3", 9000, 1, roams=True, folder=Path(tmp))
            self.assertEqual(first, (Path(tmp) / "walk.txt").read_text(encoding="utf-8"))     # the same seed, the same walk
            presses = [line.split() for line in first.splitlines() if not line.startswith("#")]
            ice = [(int(a[0]), int(b[0]), int(c[0])) for a, b, c in zip(presses, presses[1:], presses[2:])
                   if a[1] == "down" and b[1] in ("left", "right") and c[1] == "cross"]
            self.assertTrue(ice)
            self.assertLess(max(c - a for a, _, c in ice), 10)                                 # frames, of two ticks each: he has 20

    def test_marks(self):
        with tempfile.TemporaryDirectory() as tmp:
            a, b = Path(tmp) / "a", Path(tmp) / "b"
            turn = port.LINE.size
            whole = bytes(i * 7 & 255 for i in range(2 * port.MARK * turn + 5 * turn))
            other = bytearray(whole)
            other[port.MARK * turn + 3] ^= 1
            a.write_bytes(whole)
            b.write_bytes(other)
            first, second = port.marks(a), port.marks(b)
            self.assertEqual(first["turns"], 2 * port.MARK + 5)
            self.assertEqual(first["sha256"], work.sha(a))
            self.assertEqual(len(first["marks"]), 2)
            self.assertEqual(first["marks"][0], second["marks"][0])
            self.assertNotEqual(first["marks"][1], second["marks"][1])

    def program(self, *how):
        """One that checks a part of the player by itself. It needs no disc."""
        try:
            compiler = work.compiler()
        except ValueError as problem:
            self.skipTest(str(problem))
        with tempfile.TemporaryDirectory() as tmp:
            program = Path(tmp) / ("program" + work.EXE)
            subprocess.run([compiler, *how, "-Wall", "-Wextra", "-Werror", "-O2", "-I", work.PSY / "runtime", "-o", program,
                            *([] if work.WINDOWS else ["-lm"])], cwd=tmp, timeout=100, check=True)
            done = subprocess.run([program], cwd=tmp, timeout=20, capture_output=True, text=True)
            self.assertEqual((done.returncode, done.stdout[:2000]), (0, "fine\n"))

    @unittest.skipUnless(platform.machine().lower() in ("x86_64", "amd64"), "only for x86-64")
    def test_empty_pointers(self):
        """The player answers them the way the console does: nothing.cpp"""
        self.program(*port.CXX, ROOT / "tests/nothing.cpp", ROOT / "port/nothing.cpp")

    def test_pace(self):
        """On a screen with 60, 120 or 240 refreshes a second each picture stays for as long as the others: pace.h"""
        self.program("-std=c11", "-I", ROOT / "src/presentation", ROOT / "tests/pace.c")

    def test_keyboard_events(self):
        """Send key presses and releases through SDL and the N64 input handler."""
        sdk = os.getenv("SDL3_DIR")
        if work.WINDOWS and not sdk:
            self.skipTest("Set SDL3_DIR to the SDL3 VC SDK for keyboard tests")
        if not work.WINDOWS and (not shutil.which("pkg-config") or
                                 subprocess.call(["pkg-config", "--exists", "sdl3"], timeout=15)):
            self.skipTest("SDL3 headers not installed")
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            flags, link, dll, _ = psx.sdl_flags(folder, Path(sdk) if sdk else None)
            if dll:
                shutil.copyfile(dll, folder / dll.name)
            program = folder / ("keyboard" + work.EXE)
            cart = ROOT / "r4300-recomp"
            subprocess.run([work.compiler(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2",
                            "-I", ROOT / "src/presentation", "-I", cart / "frontend", "-I", cart / "runtime",
                            *flags, ROOT / "tests/keyboard.c", cart / "frontend/r43_sdl.c", *link, "-o", program],
                           cwd=folder, timeout=60, check=True)
            subprocess.run([program], cwd=folder, timeout=15, check=True,
                           env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software"))

    def test_settings(self):
        ours, classic = native.settings(), native.settings(pictures="60", turning="helped", classic=True)
        self.assertEqual(ours, ["--option", "pictures=screen", "--option", "turning=button", "--instant-cd", "--option", "extras=on", "--option", "pace=screen"])
        self.assertIn("turning=helped", native.settings(turning="helped"))
        self.assertEqual(classic, ["--option", "pictures=console", "--option", "turning=button"])
        self.assertNotIn("pace=screen", native.settings("console"))                            # at the console's own speed
        self.assertEqual(native.settings("30", "button", "3/2", False)[-4:], ["--option", "level=3/2", "--option", "movies=off"])

    def test_launcher_knows_the_choices(self):
        text = (ROOT / "launcher/Launcher.cs").read_text(encoding="utf-8")
        for name, choices in (("Pictures", native.PICTURES), ("Turning", native.TURNING)):
            listed = re.search(r"string\[\] " + name + r" = \{(.*?)\}", text)[1]
            self.assertEqual(tuple(re.findall(r'"(\w+)"', listed)), choices)

    def test_kit_has_what_the_port_needs(self):
        for name in ("port/game.cpp", "port/mkz.h", "port/arctangent.inc", "symbols/us.tsv", "checks/native.json", "checks/routes/menus.txt", "tools/native.py"):
            self.assertTrue(package.runtime_source(name), name)
        files = set((ROOT / "launcher/llvm-mingw-files.txt").read_text().splitlines())
        self.assertLessEqual({"include/stdarg.h", "include/stddef.h", "lib/clang/23/include/__stddef_nullptr_t.h"}, files)


class Memory:
    """In place of the game: it only holds what a test writes there."""
    frame, state = 500, {"frame": 500, "buttons": 1 << 5}

    def __init__(self):
        self.ram = bytearray(0x200000)

    def write(self, address, kind, *values):
        struct.pack_into("<" + kind, self.ram, address & 0x1fffff, *values)

    def peek(self, address, count=1):
        if address & 3 or not 1 <= count <= 1024:
            raise ValueError("peek needs an aligned address and 1 to 1024 words")
        return list(struct.unpack_from(f"<{count}I", self.ram, address & 0x1fffff))

    def script(self):
        return "60 start 6\n120 up+cross 30\n# up to frame 500\n"


class Stepping(unittest.TestCase):
    def game(self):
        game = portplay.Game.__new__(portplay.Game)
        game.agent, game.place, game.safe, game.films = Memory(), "3/2", True, False
        return game

    def test_addresses(self):
        """The port's headers say where things are. So does portplay.py."""
        text = "".join(path.read_text(encoding="utf-8") for path in sorted(port.PORT.glob("*.h")))
        there = {name: int(address, 16) for name, address in re.findall(r"^GLOBAL\(.+?, (\w+), (0x[0-9a-f]{8})\);", text, re.M)}
        for name, address in (("level", portplay.LEVEL), ("stage", portplay.STAGE), ("game_mode", portplay.MODE), ("hero_waits", portplay.WAITS),
                              ("hero", portplay.HERO), ("first_process", portplay.FIRST_PROCESS), ("lives", portplay.LIVES), ("points", portplay.POINTS),
                              ("difficulty", portplay.DIFFICULTY), ("credits", portplay.CREDITS), ("opened", portplay.OPENED), ("at_lock", portplay.AT_LOCK),
                              ("meshes", portplay.MESHES), ("mesh_count", portplay.MESH_COUNT),
                              ("floors", portplay.FLOORS), ("floor_count", portplay.FLOOR_COUNT), ("ropes", portplay.ROPES),
                              ("rope_count", portplay.ROPE_COUNT), ("places", portplay.SPOTS), ("place_count", portplay.SPOT_COUNT)):
            self.assertEqual(there[name], address, name)
            self.assertTrue(portplay.OWN <= address < portplay.OWN + portplay.OWN_SIZE, name)
        number, numbers = -1, set()
        for name in re.search(r"enum who \{(.*?)\}", text)[1].split(","):
            number = int(name.partition("=")[2] or number + 1)
            numbers.add(number)
        self.assertEqual(numbers, set(portplay.WHO))
        for level, address in portplay.FINDS.items():
            source = (port.PORT / (portplay.LEVELS[level].lower() + ".cpp")).read_text(encoding="utf-8")
            self.assertIn(f"FINDS = {address:#x}", source)

    def test_look(self):
        game = self.game()
        memory = game.agent
        memory.write(portplay.MODE, "H", 1)
        self.assertEqual(game.look(), {"frame": 500, "buttons": ["right"], "at": "menu"})
        memory.write(portplay.MODE, "H", portplay.PLAY)
        memory.write(portplay.LEVEL, "i", 3)
        memory.write(portplay.STAGE, "h", 2)
        process, other, him, foe, floors = 0x80100000, 0x80100420, 0x80110000, 0x80110200, 0x80120000
        memory.write(portplay.HERO, "I", process)
        memory.write(portplay.FIRST_PROCESS, "I", process)
        memory.write(process, "I", other)
        for at, me, pid, x, who in ((process, him, 1, -300, 4), (other, foe, 2, 200, 18)):
            memory.write(at + 0x354, "H", 166)
            memory.write(at + 0x3d8, "H", pid)
            memory.write(at + 0x3e0, "I", me)
            memory.write(me + 0x2c, "2i", x * 256, -50 * 256)
            memory.write(me + 0x78, "H", who)
        memory.write(portplay.FLOORS, "I", floors)
        memory.write(portplay.FLOOR_COUNT, "i", 3)
        memory.write(portplay.FLOOR_THERE, "3B", 1, 0, 1)                                      # the second one is an open trapdoor
        for n, x in enumerate((-400, -400, 9000)):                                              # the third one is far away
            memory.write(floors + n * 0xb8, "4i4h4h", x, 0, 0, 2, -100, 0, 0, 0, 100, 5, 0, 0)
        seen = game.look(around=True)
        self.assertEqual((seen["at"], seen["level"], seen["stage"], seen["can_act"]), ("play", "Earth", 2, True))
        self.assertEqual((seen["hero"]["x"], seen["hero"]["y"], seen["hero"]["health"]), (-300, -50, 166))
        self.assertEqual([(one["who"], one["x"]) for one in seen["opponents"]], [("Scorpion", 200)])
        self.assertEqual(seen["around"], {"floors": [[[-500, 0], [-300, 5]]], "ropes": [], "spots": [], "things": [], "blades": []})

    def test_earth_spirits_and_large_foes(self):
        game = self.game()
        ram = game.agent
        spirit, giant, effect = 0x80100000, 0x80100420, 0x80100840
        face, body = 0x80110000, 0x80110200
        for address, value in ((portplay.MODE, portplay.PLAY), (portplay.LEVEL, 3), (portplay.STAGE, 3),
                               (portplay.HERO, 0x80100c60), (portplay.FIRST_PROCESS, spirit), (spirit, giant), (giant, effect)):
            ram.write(address, "I", value)
        for proc, pid, obj in ((spirit, 0x52, face), (giant, 0xffff, body), (effect, 0xffff, body)):
            ram.write(proc + 0x3d8, "H", pid)
            ram.write(proc + 0x3e0, "I", obj)
        ram.write(face + 0x78, "H", 25)
        ram.write(spirit + 0x354, "H", 166)
        ram.write(face + 0x64, "I", 0x2002)
        ram.write(face + 0x2c, "2i", 5845 << 8, 3844 << 8)
        faces = lambda: game.look()["opponents"]
        self.assertEqual([(o["who"], o["x"], o["y"], o["translucent"]) for o in faces()],
                         [("stone spirit", 5845, 3844, True)])
        ram.write(face + 0x64, "I", 0x2022)                 # underground, cannot be struck
        self.assertEqual(faces(), [])
        ram.write(face + 0x64, "I", 2)
        ram.write(face + 0x78, "H", 0)                      # reused process number
        self.assertEqual(faces(), [])
        ram.write(0x800d8088, "I", body)
        ram.write(giant + 0x354, "H", 80)
        for level, active, pointer, who, name in ((3, 0x800d7670, 0x800d7e1c, 30, "stone giant"),
                                                  (8, 0x800d7674, 0x800d7fbc, 31, "spear guard")):
            ram.write(portplay.LEVEL, "I", level)
            ram.write(body + 0x78, "H", who)
            ram.write(pointer, "I", giant)
            self.assertEqual(faces(), [])
            ram.write(active, "I", 1)
            self.assertEqual([(o["who"], o["health"]) for o in faces()], [(name, 80)])
            ram.write(active, "I", 0)

        # The Bridge machine uses the level's own process pointer and a different
        # object from the three guards. Effects can still refer to its object.
        ram.write(0x800d8088, "I", 0)
        ram.write(0x800d81f4, "I", body)
        ram.write(0x80136a70, "I", giant)
        ram.write(giant + 0x3d8, "H", 0x15)
        ram.write(giant + 0x354, "H", 75)
        ram.write(body + 0x78, "H", 34)
        ram.write(0x800d7eee, "2B", 0, 1)
        self.assertEqual(faces(), [])
        ram.write(0x800d7eee, "B", 1)
        self.assertEqual([(o["who"], o["health"]) for o in faces()], [("machine", 75)])
        ram.write(portplay.LEVEL, "I", 4)
        self.assertEqual(faces(), [])

    def test_unaligned_list_crosses_word_batches(self):
        game = self.game()
        data = bytes(range(256)) * 17
        game.agent.ram[:len(data)] = data
        for offset in range(4):
            self.assertEqual(game.memory(0x80000000 + offset, 4097), data[offset:offset + 4097])

    def test_swinging_blades_follow_the_active_list(self):
        game = self.game()
        ram = game.agent
        hero, body, process, meshes = 0x80100000, 0x80110000, 0x80100420, 0x80120000
        for address, value in ((portplay.MODE, portplay.PLAY), (portplay.HERO, hero), (portplay.FIRST_PROCESS, hero),
                               (hero, process), (hero + 0x3e0, body), (0x800d8070, meshes), (0x800d7620, 5)):
            ram.write(address, "I", value)
        ram.write(hero + 0x3d8, "H", 1)
        ram.write(body + 0x2c, "2i", 14190 << 8, -4032 << 8)
        for n, x, frame in ((1, 14016, 29), (2, 13632, 16), (3, 1728, 9)):
            ram.write(meshes + n * 0x48 + 0x2c, "2i", x, -4428)
            ram.write(meshes + n * 0x48 + 0x44, "i", frame)
        blades = lambda: game.look(around=True)["around"]["blades"]
        for level, table in ((9, 0x80135b74), (3, 0x8013a0bc)):
            ram.write(portplay.LEVEL, "I", level)
            ram.write(table, "6h", 5, 1, 2, 3, -1, 5)
            self.assertEqual(blades(), [])                      # no swing_blades here yet
            ram.write(process + 0x414, "I", table)
            self.assertEqual(blades(), [{"x": 14016, "y": -4428, "frame": 29, "low": True},
                                        {"x": 13632, "y": -4428, "frame": 16, "low": False}])
        ram.write(portplay.LEVEL, "I", 2)
        self.assertEqual(blades(), [])

    def test_temple_scroll_and_rope(self):
        game = self.game()
        memory = game.agent
        at = lambda address, kind="i": struct.unpack_from("<" + kind, memory.ram, address & 0x1fffff)[0]
        rope, spots = 0x80110000, 0x80120000
        memory.write(portplay.ROPES, "I", rope)
        memory.write(portplay.ROPE_COUNT, "i", 1)
        memory.write(rope, "4i2h", -3456, -3991, 0, 2, 0, 1)
        memory.write(rope + 0x38, "8h", 0, 0, 0, 0, 0, 5783, 0, 0)
        memory.write(portplay.SPOTS, "I", spots)
        memory.write(portplay.SPOT_COUNT, "i", 3)
        for n, kind in enumerate((0x180, 0x100, 0x8180)):
            memory.write(spots + 60 * n, "6iI", -7916, 1765, 0, 283, 372, 1, kind)
        see = lambda x, y: game.around(at, {"x": x, "y": y}, None)
        self.assertEqual(see(-7806, 1759)["spots"], [
            {"what": "lever", "x": -7916, "y": 1765, "wide": 283, "high": 372}])
        self.assertEqual(see(-7806, 1759)["ropes"], [])
        for y in (1923, 0, -3162):
            self.assertEqual(see(-3443, y)["ropes"], [[[-3456, -3991], [-3456, 1792]]])
        self.assertEqual(see(-3456, -5200)["ropes"], [])
        memory.write(rope + 0x12, "h", 0)
        self.assertEqual(see(-3456, 0)["ropes"], [])

    def test_fire_levers_do_not_truncate_the_list_of_finds(self):
        game = self.game()
        ram = game.agent
        hero, body, process = 0x80100000, 0x80110000, 0x80100420
        for address, value in ((portplay.MODE, portplay.PLAY), (portplay.LEVEL, 5), (portplay.HERO, hero),
                               (portplay.FIRST_PROCESS, hero), (hero, process), (hero + 0x3e0, body)):
            ram.write(address, "I", value)
        ram.write(hero + 0x3d8, "H", 1)
        ram.write(body + 0x2c, "2i", 9408 << 8, -484 << 8)
        ram.write(process + 0x3d8, "H", 0x19)
        first = portplay.FINDS[5]
        ram.write(first + 2 * 48, "12i", 9394 << 8, -443 << 8, 0, 4, 0, 0, 0, 32, 32, 0, 0, 0)
        for count in (19, 0, 1, 2):  # before reaching for a lever, then each lever's number in a0
            ram.write(process + 0x3f4, "2I", count, first)
            self.assertEqual(game.look(around=True)["around"]["things"], [[9394, -443]])
        ram.write(process + 0x3f8, "I", portplay.FINDS[3])
        self.assertEqual(game.look(around=True)["around"]["things"], [])

    def test_fortress_crystal_stays_where_it_appeared(self):
        game = self.game()
        ram = game.agent
        # At Kia's defeat the visible crystal stays at -21 while the table
        # follows her to -280. A herb on the same floor has different flags.
        first = portplay.FINDS[9]
        herb, crystal, file = 0x800e8640, 0x800e81e0, 0x80179d7c
        ram.write(first, "12i", -280 << 8, -1294 << 8, 0, 6, 0, 1, *([0] * 6))
        ram.write(0x800f9310, "I", herb)
        ram.write(herb, "I", crystal)
        for address, x, flags in ((herb, 120, 0x1040), (crystal, -21, 0x40)):
            ram.write(address + 0x2c, "2i", x << 8, -1277 << 8)
            ram.write(address + 0x5c, "h", 6)
            ram.write(address + 0x64, "I", 0x2002)
            ram.write(address + 0x8c, "H", flags)
            ram.write(address + 0x98, "I", file)
        at = lambda address, *_: {portplay.LEVEL: 9, 0x800d82f4: file}.get(address, 0)
        things = lambda: game.around(at, {"x": -145, "y": -1344}, (first, 1))["things"]
        self.assertEqual(things(), [[-21, -1294]])
        ram.write(crystal + 0x64, "I", 0x2022)
        self.assertEqual(things(), [])
        ram.write(crystal + 0x64, "I", 0x2002)
        ram.write(first + 44, "i", 1)
        self.assertEqual(things(), [])

    def test_spots_are_decoded_by_level(self):
        game = self.game()
        ram = game.agent
        at = lambda address, kind="i": struct.unpack_from("<" + kind, ram.ram, address & 0x1fffff)[0]
        spots = 0x80120000
        ram.write(portplay.SPOTS, "I", spots)
        ram.write(portplay.SPOT_COUNT, "i", 1)
        for level, kind, expected in ((3, 0x80, []), (3, 0x20, ["deadly"]), (3, 0x2000, ["lock"]),
                                      (1, 0x8130, ["lock"]), (2, 0x80a0, ["lock"]), (2, 0xc0a0, []),
                                      (5, 0x8030, []), (5, 0x8040, ["heat"]), (8, 0x8090, ["lock"])):
            ram.write(portplay.LEVEL, "i", level)
            ram.write(spots, "6iI", 200, 0, 0, 50, 80, 1, kind)
            visible = game.around(at, {"x": 0, "y": 0}, None)["spots"]
            self.assertEqual([s["what"] for s in visible], expected, (level, kind))

    def test_bridge_traps_use_their_own_lists_even_without_an_event(self):
        game = self.game()
        ram = game.agent
        at = lambda address, kind="i": struct.unpack_from("<" + kind, ram.ram, address & 0x1fffff)[0]
        spots = 0x80120000
        ram.write(portplay.LEVEL, "i", 8)
        ram.write(portplay.SPOTS, "I", spots)
        ram.write(portplay.SPOT_COUNT, "i", 4)
        ram.write(0x801369b0, "13h", *([1] * 10 + [2] * 3))
        for i, (x, y, w, h) in enumerate(((100, 0, 10, 10), (240, 14, 125, 170), (510, 216, 176, 250), (650, 9, 20, 20))):
            ram.write(spots + i * 0x3c, "6iI", x, y, 0, w, h, 0, 0)
        see = lambda x: game.around(at, {"x": x, "y": 0}, None)["spots"]
        self.assertEqual(see(200), [
            {"what": "spikes", "x": 240, "y": 14, "wide": 125, "high": 170},
            {"what": "crusher", "x": 510, "y": 216, "wide": 176, "high": 250},
        ])
        # The first Bridge spike zone also sets the drawing order (event 1).
        ram.write(portplay.BRIDGE_TRAPS, "h", 0)
        ram.write(spots, "6iI", 6397, -3090, 0, 125, 170, 1, 0x8010)
        self.assertEqual(game.around(at, {"x": 6397, "y": -3090}, None)["spots"], [
            {"what": "spikes", "x": 6397, "y": -3090, "wide": 125, "high": 170},
        ])
        self.assertFalse(see(2500))
        ram.write(portplay.LEVEL, "i", 4)
        self.assertFalse(see(200))

    def test_pickups_use_world_coordinates_and_ignore_hidden_or_taken_items(self):
        game = self.game()
        finds = 0x80110000
        for n, (what, taken) in enumerate(((0, 0), (0x8000, 0), (0, 1))):
            game.agent.write(finds + n * 48, "12i", 1843721, -126720, 362240, 4, 1, what, 0, 0, 0, 0, 0, taken)
        see = lambda x: game.around(lambda *args: 0, {"x": x, "y": -495}, (finds, 3))
        self.assertEqual(see(7200)["things"], [[7202, -495]])
        self.assertEqual(see(5200)["things"], [])

    def test_route(self):
        text = self.game().route()
        self.assertEqual(text.splitlines(), ["# US PlayStation: played step by step.", "# frames: 500", "# level: 3/2", "# movies: off", "# health: keep",
                                             "60 start 6", "120 up+cross 30"])
        for name in ("temple_2", "../elsewhere", "Upper", ""):
            with self.assertRaises(ValueError):
                self.game().save(name)
        game = self.game()
        game.place, game.films, game.safe = None, True, False
        self.assertEqual(game.route().splitlines()[1:], ["# frames: 500", "60 start 6", "120 up+cross 30"])

    def test_new_game_observations(self):
        game = self.game()
        ram, hero, process, obj = game.agent, 0x80100000, 0x80100420, 0x80110000
        for loc, value in ((portplay.MODE, 2), (portplay.LEVEL, 1), (portplay.DIFFICULTY, 2), (portplay.CREDITS, 1),
                           (portplay.AT_LOCK, 2), (portplay.OPENED, 1), (portplay.FIRST_PROCESS, hero), (portplay.HERO, hero),
                           (hero, process), (hero + 0x3e0, obj)):
            ram.write(loc, "I", value)
        ram.write(hero + 0x3d8, "H", 1)
        ram.write(hero + 0x354, "HH", 166, 134)
        ram.write(hero + 0x3b0, "h", 1)
        ram.write(obj + 0x2c, "2i", 7131 << 8, -536 << 8)
        ram.write(portplay.THINGS, "10i", 4, 4, 1, *([-1] * 7))
        ram.write(process + 0x3d8, "H", 0x15)
        ram.write(process + 0x3f0, "III", 0, 6, portplay.FINDS[1])
        ram.write(portplay.FINDS[1], "12i", 1843721, -126720, 362240, 4, 1, *([0] * 7))
        seen = game.look(around=True)
        self.assertEqual((seen["difficulty"], seen["credits"], seen["inventory"]), (2, 1, [4, 4, 1]))
        self.assertEqual((seen["at_lock"], seen["opened"], seen["hero"]["power"], seen["hero"]["on_rope"]), (2, 1, 134, True))
        self.assertEqual(seen["around"]["things"], [[7202, -495]])
        ram.write(process + 0x3f4, "I", 0xffffffff)
        self.assertEqual(game.look(around=True)["around"]["things"], [])
        ram.write(portplay.MODE, "H", 26)
        ram.write(portplay.LEVEL, "i", 11)
        self.assertEqual(game.look()["at"], "ending")
        self.assertFalse(game.look()["bonus"])
        ram.write(0x800d826e, "B", 1)
        self.assertTrue(game.look()["bonus"])
        ram.write(portplay.MODE, "H", 1)                        # the title menu keeps level 11
        self.assertEqual(game.look()["at"], "menu")
        self.assertNotIn("bonus", game.look())

    def test_shinnok_and_his_shield_are_one_opponent(self):
        game = self.game()
        ram = game.agent
        boss, arm, body, shield, giant = 0x80100000, 0x80100420, 0x80110000, 0x80110200, 0x80110400
        for loc, value in ((portplay.MODE, 2), (portplay.LEVEL, 9), (portplay.STAGE, 9), (portplay.HERO, 0x80100840),
                           (portplay.FIRST_PROCESS, boss), (boss, arm), (portplay.GIANT_OBJ, giant)):
            ram.write(loc, "I", value)
        for process, obj, pid, health, tag in ((boss, body, 2, 498, 0), (arm, shield, 3, 166, 0x40)):
            ram.write(process + 0x3d8, "H", pid)
            ram.write(process + 0x3e0, "I", obj)
            ram.write(process + 0x354, "H", health)
            ram.write(obj + 0x78, "H", 29)
            ram.write(obj + 0x72, "H", tag)
        seen = game.look()
        self.assertEqual([(o["who"], o["health"]) for o in seen["opponents"]], [("Shinnok", 498)])
        self.assertFalse(seen["amulet_taken"])
        ram.write(0x800d7ad6, "h", 1)
        ram.write(boss + 0x3d8, "H", 0x57)
        self.assertEqual(game.look()["opponents"][0]["who"], "Shinnok")   # transformation in progress
        ram.write(boss + 0x3e0, "I", giant)
        ram.write(giant + 0x78, "H", 29)
        ram.write(0x80135d98, "h", 2)
        seen = game.look()
        self.assertTrue(seen["amulet_taken"])
        self.assertEqual(seen["escape"], 2)
        self.assertEqual([o["who"] for o in seen["opponents"]], ["giant Shinnok"])


if __name__ == "__main__":
    unittest.main()
