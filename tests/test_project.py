"""Fast unit tests. No private media, SDL, Git checkout state or full game build needed."""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zipfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import assets
import cartcheck
import cartridge
import media
import replay
import work


class MediaTests(unittest.TestCase):
    def test_external_workspace(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            self.assertEqual(work.workspace(base / "private"), (base / "private").resolve())
            (base / ".git").mkdir()
            with self.assertRaises(ValueError):
                work.workspace(base / "one" / "two")
        with self.assertRaises(ValueError):
            work.workspace(work.ROOT / "private")

    def test_files_saved_at_the_same_time(self):
        """Windows refuses to replace a file for a moment while another thread or a virus scanner is at it."""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "index.json"
            with ThreadPoolExecutor(8) as pool:
                list(pool.map(lambda n: work.save(path, [n] * 500), range(200)))
            self.assertEqual(len(set(json.loads(path.read_text()))), 1)
            self.assertEqual(list(Path(tmp).iterdir()), [path])

    def test_byte_orders(self):
        z64 = bytes.fromhex("80371240 11223344")
        for raw in (z64, bytes.fromhex("37804012 22114433"), bytes.fromhex("40123780 44332211")):
            self.assertEqual(media.normalise_cart(raw), z64)
        for raw in (b"", b"invalid!", b"\x37\x80\x40\x12x"):
            with self.assertRaises(ValueError):
                media.normalise_cart(raw)

    def test_cue_needs_a_sibling_raw_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            cue = Path(tmp) / "disc.cue"
            for name in ("../other.bin", "dir\\image.bin", "X:bad.bin"):
                cue.write_text(f'FILE "{name}" BINARY\n  TRACK 01 MODE2/2352\n')
                with self.assertRaises(ValueError):
                    media.cue_bin(cue)
            cue.write_text('FILE "sample disc.bin" BINARY\n TRACK 01 MODE2/2352\n')
            self.assertEqual(media.cue_bin(cue), Path(tmp) / "sample disc.bin")

    def test_untrusted_zip_names_and_wrong_hash(self):
        z64 = bytes.fromhex("80371240 11223344")
        spec = dict(filename="expected.z64", size=8, serial="TEST", sha256=work.digest(z64))
        with tempfile.TemporaryDirectory() as tmp, patch.dict(media.MEDIA, n64=spec):
            root = Path(tmp)
            archive = root / "input.zip"
            with zipfile.ZipFile(archive, "w") as z:
                z.writestr("../escape.bin", z64)
                z.writestr("unrelated", b"123")
            self.assertEqual(media.install(root, "n64", archive).read_bytes(), z64)
            self.assertFalse((root / "escape.bin").exists())
            with zipfile.ZipFile(archive, "a") as z:
                z.writestr("same-length.bin", z64)
            with self.assertRaises(ValueError):
                media.install(root, "n64", archive)
            bad = root / "wrong.z64"
            bad.write_bytes(z64[:-1] + b"x")
            with self.assertRaises(ValueError):
                media.install(root, "n64", bad)
            self.assertEqual((root / "inputs/expected.z64").read_bytes(), z64)

    def test_cartridge_directory(self):
        cfg = {"assets": dict(count=1, table=0)}
        self.assertEqual(list(cartridge.directory(struct.pack(">III", 16, 32, 1) + bytes(20), cfg)),
                         [(0, 16, 32, 1)])
        for bad in (b"", *(struct.pack(">III", *row) + bytes(20) for row in
                           [(16, 15, 0), (16, 64, 0), (16, 32, 2), (0, 16, 0), (17, 32, 0)])):
            with self.assertRaises(ValueError):
                list(cartridge.directory(bad, cfg))

    def test_launcher_version(self):
        release = json.loads((work.ROOT / "config/release.json").read_bytes())
        base, _, preview = release["version"].partition("-preview.")
        version = base + "." + (preview or "0")
        launcher = work.ROOT / "launcher"
        identity = ET.parse(launcher / "Launcher.manifest").find("{urn:schemas-microsoft-com:asm.v1}assemblyIdentity")
        self.assertEqual(identity.get("version"), version)
        self.assertIn(f'AssemblyVersion("{version}")', (launcher / "Launcher.cs").read_text(encoding="utf-8"))
        if preview:
            self.assertTrue((launcher / "Readme.txt").read_text(encoding="utf-8").splitlines()[0]
                            .endswith("Preview " + preview))

    def test_tracker(self):
        record = json.loads((work.ROOT / ".recomp.json").read_bytes())
        self.assertEqual(record["$schema"], "https://recomp.fyi/schema/v1.json")
        self.assertEqual(record["type"], ["port", "recomp"])
        self.assertEqual(record["project"], "OpenMKZero")
        self.assertEqual(record["system"], ["PS1", "N64"])
        for src, item in zip(work.MEDIA.values(), record["original"], strict=True):
            self.assertEqual([src[k] for k in ("size", "serial", "sha1")],
                             [item[k] for k in ("size", "serial", "sha1")])
        self.assertEqual(cartridge.SPEC["sha256"], work.MEDIA["n64"]["sha256"])

    def test_frontend_install_and_start_commands(self):
        manifest = json.loads((work.ROOT / ".recomp.json").read_bytes())
        entry, = manifest["launchers"]
        self.assertEqual(entry["in"], "repo")
        profile = json.loads((work.ROOT / entry["path"]).read_bytes())
        self.assertEqual(profile["format"], entry["format"])
        release = json.loads((work.ROOT / "config/release.json").read_bytes())
        self.assertEqual(profile["package"], "OpenMKZero-" + profile["release"] + "-windows-x64.zip")
        self.assertEqual(profile["download"], "https://github.com/" + release["repository"] +
                         "/releases/download/" + profile["release"] + "/" + profile["package"])
        self.assertRegex(profile["sha256"], r"^[0-9a-f]{64}$")
        self.assertEqual(profile["command"][-3:], ["app/tools/openmkzero.py", "--work", "{work}"])
        self.assertEqual(profile["status"], ["status"])
        self.assertEqual(profile["directory"], "OpenMKZero-" + profile["release"])
        editions = profile["editions"]
        self.assertEqual(list(dict.fromkeys(item["system"] for item in editions)), manifest["system"])
        expected = [
            ("native", "psx", ["play"], ["check-native"]),
            ("psx", "psx", ["play", "--recomp"], ["check", "--pad", "reference"]),
            ("n64", "n64", ["play-n64"], ["check-n64"]),
        ]
        for (key, media, launch, verify), item in zip(expected, editions, strict=True):
            self.assertEqual(item["readyKey"], key)
            self.assertEqual(item["system"], "PS1" if media == "psx" else "N64")
            for field in ("serial", "sha1", "size"):
                self.assertEqual(item[field], work.MEDIA[media][field])
            setup = ["setup", "--" + media, "{image}", "--build"]
            if key == "psx":
                setup.append("--recomp")
            self.assertEqual(item["setup"], setup)
            self.assertEqual(item["launch"], launch)
            self.assertEqual(item["verify"], verify)
            self.assertIs(item["audio"], True)
            if media == "psx":
                self.assertEqual(item["save"], "play/OpenMKZero.mcd")


class Comparisons(unittest.TestCase):
    @staticmethod
    def sprite(order, width=12):
        # A small synthetic animation table followed by a single-part descriptor.
        blob = bytearray(288)
        for i in range(24):
            struct.pack_into(order + "I", blob, i*4, 96 + 4*i)
            struct.pack_into(order + "I", blob, 96 + 4*i, 200)
        struct.pack_into(order + "IIIHHhhIiI", blob, 200,
                         208, 0, 220, width, 42, 5, -8, 0x05000000, -28, 42 << 16 | width)
        struct.pack_into(order + "8I", blob, 232, *range(1, 9))
        return bytes(blob)

    def test_geometry_and_endianness(self):
        left = self.sprite("<")
        right = self.sprite(">")
        outcome = assets.matching(left, right, True)
        self.assertEqual(outcome["first_pose"]["y"], -8)
        self.assertEqual(outcome["pose_evidence"]["equal"], 24)
        self.assertEqual(outcome["single_part_format_5"]["same_32_byte_prefix_by_ordinal"], 1)
        self.assertEqual(outcome["evidence"], "header")
        outcome = assets.matching(left, self.sprite(">", 24), True)
        self.assertEqual(outcome["pose_evidence"]["equal"], 0)
        self.assertNotIn("first_pose", outcome)
        self.assertEqual(assets.sequences(left[:224], "<"), {})

    def test_raw_and_padded(self):
        self.assertEqual(assets.matching(b"echo", b"echo", False)["evidence"], "raw")
        self.assertEqual(assets.matching(b"echo", b"echo\0\0", False)["evidence"], "zero-padded")
        self.assertIsNone(assets.matching(b"echo", b"echo\0\1", False))
        self.assertIsNone(assets.matching(b"echo", b"echo" + bytes(16), False))
        self.assertIsNone(assets.matching(bytes(112), bytes(108), True))

    def test_weak_header_requires_pose_evidence(self):
        cart = bytearray(self.sprite(">"))
        struct.pack_into(">I", cart, 32, 0)
        match = assets.matching(self.sprite("<"), bytes(cart), True)
        self.assertEqual(match["common_u32_of_24"], 8)
        cart[96:192] = bytes(96)
        self.assertIsNone(assets.matching(self.sprite("<"), bytes(cart), True))


class Reports(unittest.TestCase):
    def test_cartridge_uses_audio_by_default(self):
        player, cart = Path("play/N64.exe"), Path("inputs/test.z64")
        with patch.object(cartridge, "ready", return_value=(player, cart)), \
             patch.object(cartridge.subprocess, "call", return_value=0) as launch:
            self.assertEqual(cartridge.play(Path("work")), 0)
            launch.assert_called_once_with([player, cart], cwd=player.parent)
            launch.reset_mock()
            self.assertEqual(cartridge.play(Path("work"), silent=True), 0)
            launch.assert_called_once_with([player, cart, "--silent"], cwd=player.parent)

    def test_psx_budget_needs_all_evidence(self):
        pin = {"cycles": 4, "frames": 2, "sha256_ppm": "ok"}
        msg = "stop: budget used up at 00001234\nvirtual time: 4 cycles, 2 frames\n"
        self.assertEqual(replay.validate_report(6, msg, "ok", pin), pin)
        for args in [(0, msg, "ok"), (6, msg, "no"), (6, msg.replace("4 cycles", "5 cycles"), "ok")]:
            with self.assertRaises(ValueError):
                replay.validate_report(*args, pin)

    def test_cartridge_requires_completed_tasks_and_readback(self):
        mix = dict(tasks=3, buffers=2, pending=1, hz=22048, frames=704,
                   active=444, first_field=12, peak=1000, fnv1a64="0123456789abcdef")
        pin = dict(frames=2, steps=5, slot=0, audio_skipped=0, audio=mix, sha256_ppm="ok")
        report = dict(pin, stop="frame", task=1, readback=True, bootstrap=True, rsp=5, audio_submitted=2)
        cartcheck.validate(report, pin, "ok", True)
        for diff in ({"readback": False}, {"steps": 4}, {"stop": "budget"}, {"rsp": 6},
                     {"audio_skipped": 3}, {"bootstrap": False}, {"slot": 1}, {"audio_submitted": 1},
                     {"audio": dict(mix, active=0)}, {"audio": dict(mix, hz=44100)},
                     {"audio": dict(mix, fnv1a64="wrong")}, {"audio": dict(mix, peak=0)}):
            with self.assertRaises(ValueError):
                cartcheck.validate(dict(report, **diff), pin, "ok", True)
        with self.assertRaises(ValueError):
            cartcheck.validate(report, pin, "wrong", True)
        with self.assertRaises(ValueError):
            wrong = dict(mix, pending=0)
            cartcheck.validate(dict(report, audio=wrong), dict(pin, audio=wrong), "ok", True)
        cartcheck.validate(dict(report, readback=False, audio_submitted=0), pin, "ok", False)


if __name__ == "__main__":
    unittest.main()
