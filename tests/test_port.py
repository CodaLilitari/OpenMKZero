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
            self.assertGreaterEqual(len(marks), 7)
            self.assertTrue(all(re.fullmatch("[0-9a-f]{16}", m) for m in marks))
            levels.add(route.partition("_")[0])
        self.assertLessEqual(set(port.LEVELS), levels)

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
        return list(struct.unpack_from(f"<{count}I", self.ram, address & 0x1fffff))

    def script(self):
        return "60 start 6\n120 up+cross 30\n# up to frame 500\n"


class Stepping(unittest.TestCase):
    def game(self):
        game = portplay.Game.__new__(portplay.Game)
        game.agent, game.place, game.safe = Memory(), "3/2", True
        return game

    def test_addresses(self):
        """The port's headers say where things are. So does portplay.py."""
        text = "".join(path.read_text(encoding="utf-8") for path in sorted(port.PORT.glob("*.h")))
        there = {name: int(address, 16) for name, address in re.findall(r"^GLOBAL\(.+?, (\w+), (0x[0-9a-f]{8})\);", text, re.M)}
        for name, address in (("level", portplay.LEVEL), ("stage", portplay.STAGE), ("game_mode", portplay.MODE), ("hero_waits", portplay.WAITS),
                              ("hero", portplay.HERO), ("first_process", portplay.FIRST_PROCESS), ("lives", portplay.LIVES), ("points", portplay.POINTS),
                              ("floors", portplay.FLOORS), ("floor_count", portplay.FLOOR_COUNT), ("ropes", portplay.ROPES),
                              ("rope_count", portplay.ROPE_COUNT), ("places", portplay.SPOTS), ("place_count", portplay.SPOT_COUNT)):
            self.assertEqual(there[name], address, name)
            self.assertTrue(portplay.OWN <= address < portplay.OWN + portplay.OWN_SIZE, name)
        number, numbers = -1, set()
        for name in re.search(r"enum who \{(.*?)\}", text)[1].split(","):
            number = int(name.partition("=")[2] or number + 1)
            numbers.add(number)
        self.assertEqual(numbers, set(portplay.WHO))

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
        self.assertEqual(seen["around"], {"floors": [[[-500, 0], [-300, 5]]], "ropes": [], "spots": [], "things": []})

    def test_route(self):
        text = self.game().route()
        self.assertEqual(text.splitlines(), ["# US PlayStation: played step by step.", "# frames: 500", "# level: 3/2", "# movies: off", "# health: keep",
                                             "60 start 6", "120 up+cross 30"])
        for name in ("temple_2", "../elsewhere", "Upper", ""):
            with self.assertRaises(ValueError):
                self.game().save(name)


if __name__ == "__main__":
    unittest.main()
