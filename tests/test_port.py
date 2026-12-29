"""What can be said about the native port without a disc: that it is whole, and that its tools agree with each other."""
from __future__ import annotations

import contextlib
import io
import json
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import native
import package
import port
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
        for route, marks in pins.items():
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
                        self.assertRegex(line, r"^\d+ [a-z0-9+]+ \d+$")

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
            with self.assertRaises(SystemExit):
                port.card_for(Path(tmp), "lost")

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
            self.assertEqual(len(first), 2)                     # what is left at the end depends on where the run stopped
            self.assertEqual(first[0], second[0])
            self.assertNotEqual(first[1], second[1])

    def test_empty_pointers(self):
        """The player answers them the way the console does: nothing.cpp. The program needs no disc."""
        if platform.machine().lower() not in ("x86_64", "amd64"):
            self.skipTest("only for x86-64")
        try:
            compiler = work.compiler()
        except ValueError as problem:
            self.skipTest(str(problem))
        with tempfile.TemporaryDirectory() as tmp:
            program = Path(tmp) / ("nothing" + work.EXE)
            subprocess.run([compiler, *port.CXX, "-Wall", "-Wextra", "-Werror", "-O2", "-I", work.PSY / "runtime",
                            ROOT / "tests/nothing.cpp", ROOT / "port/nothing.cpp", "-o", program], cwd=tmp, timeout=100, check=True)
            done = subprocess.run([program], cwd=tmp, timeout=20, capture_output=True, text=True)
            self.assertEqual((done.returncode, done.stdout), (0, "11 times\n"))

    def test_settings(self):
        ours, classic = native.settings(), native.settings(pictures="60", turning="helped", classic=True)
        self.assertEqual(ours, ["--option", "pictures=60", "--option", "turning=helped", "--instant-cd", "--option", "extras=on"])
        self.assertEqual(classic, ["--option", "pictures=console", "--option", "turning=button"])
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


if __name__ == "__main__":
    unittest.main()
