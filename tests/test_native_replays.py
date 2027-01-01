"""Exercise the replay tools without a disc. Only the child players and the build are stand-ins."""
from __future__ import annotations

from contextlib import ExitStack, redirect_stdout
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import native
import port
import portplay
import work


TURN = port.LINE.pack(42, 1, 2, 3, 4)


class Replays(unittest.TestCase):
    def setUp(self):
        stack = ExitStack()
        self.addCleanup(stack.close)
        self.work = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        self.output = stack.enter_context(redirect_stdout(io.StringIO()))
        self.route = self.work / "checks/soak/sample.txt"
        self.route.parent.mkdir(parents=True)
        self.route.write_text("# frames: 40\n")
        self.pins = self.work / "pins.json"
        stack.enter_context(patch.object(port, "PINS", self.pins))
        stack.enter_context(patch.object(port, "build", return_value=Path("checker")))
        stack.enter_context(patch.object(port, "definitions", return_value={("main", 1): ("probe", "", "")}))
        for module in (port, portplay):
            stack.enter_context(patch.object(module, "prepare_psx", return_value=(None, None)))
        stack.enter_context(patch.object(port.psx, "player_args", return_value=["player"]))
        stack.enter_context(patch.object(native, "validate"))
        self.child = stack.enter_context(patch.object(subprocess, "run", side_effect=self.play))
        self.save_blocks = port.remember
        self.remember = stack.enter_context(patch.object(port, "remember"))
        self.reference = {}
        self.result = {}

    def play(self, args, *, cwd, **kwargs):
        folder = Path(cwd)
        change = self.result if folder.name != "original" else self.reference
        frames = change.get("frames", int(args[args.index("--frames") + 1]))
        stop = change.get("stop", "budget used up")
        if not change.get("skip_report"):
            (folder / "report.txt").write_text(f"stop: {stop} at 800945e4\nvirtual time: 123 cycles, {frames} frames\n")
        for opt in args:
            key, _, value = opt.partition("=")
            if key == "trace" and not change.get("skip_trace"):
                Path(value).write_bytes(change.get("trace", TURN * 2))
            if key == "blocks" and not change.get("skip_blocks"):
                Path(value).write_bytes(change.get("blocks", bytes(65536)))
            if key == "port-report" and not change.get("skip_table"):
                row = f"00000001\t0\tprobe\t2\t2\t{change.get('differences', 0)}\t0\n"
                Path(value).write_text(change.get("header", "address\tmodule\tname\tcalls\tchecks\tdifferences\twaits\n") +
                                       ("" if change.get("empty") else row))
                if not change.get("skip_blocks"):
                    Path(value + ".blocks").write_bytes(bytes(65536))
        return subprocess.CompletedProcess(args, change.get("code", 6), "", "")

    def test_failed_retry_cannot_reuse_a_match(self):
        for change in ({"skip_trace": True}, {"skip_report": True}, {"frames": 39}, {"code": 70},
                       {"stop": "error"}, {"trace": b""}, {"trace": TURN * 2 + b"x"},
                       {"trace": TURN}, {"trace": TURN * 3}):
            for original in (True, False):
                with self.subTest(change=change, original=original):
                    self.reference = self.result = {}
                    self.assertIsNone(port.compare(self.work, ["sample:41"]))
                    self.remember.reset_mock()
                    self.reference, self.result = (change, {}) if original else ({}, change)
                    with self.assertRaises(ValueError):
                        port.compare(self.work, ["sample:41"])
                    self.remember.assert_not_called()

    def test_missing_coverage_cannot_report_a_match(self):
        with patch.object(port, "blocks_of", return_value=([1, 2], "sample")):
            self.remember.side_effect = self.save_blocks
            self.reference = {"blocks": b"\x01\x00"}
            port.compare(self.work, ["sample"])
            totals = self.work / "checks/port/compared-sample.bin"
            for change in ({"skip_blocks": True}, {"blocks": b"\x00"}):
                self.reference = change
                self.output.seek(0)
                self.output.truncate()
                with self.assertRaisesRegex(port.IncompleteReplay, "coverage"):
                    port.compare(self.work, ["sample"])
                self.assertNotIn("in step", self.output.getvalue())
                self.assertEqual(totals.read_bytes(), b"\x01\x00")

    def test_routine_check_needs_fresh_results(self):
        for change in ({"skip_table": True}, {"skip_blocks": True}, {"empty": True},
                       {"header": "address\tunknown\tname\tcalls\tchecks\tdifferences\twaits\n"},
                       {"skip_report": True}, {"frames": 39}, {"code": 70}):
            with self.subTest(change=change):
                self.result = {}
                self.assertEqual(port.check(self.work, ["sample"]), 0)
                self.remember.reset_mock()
                self.result = change
                with self.assertRaises(ValueError):
                    port.check(self.work, ["sample"])
                self.remember.assert_not_called()

    def test_compare_on_either_side_of_a_trace_block(self):
        trace = TURN * (port.MARK+3)
        self.reference = {"trace": trace}
        for at in (0, port.MARK-1, port.MARK, port.MARK+2):
            with self.subTest(at=at):
                offset = at*port.LINE.size
                self.result = {"trace": trace[:offset]+b"x"+trace[offset+1:]}
                self.assertEqual(port.compare(self.work, ["sample"], quiet=True), at)
                self.remember.assert_not_called()
        self.result = {"trace": trace[:-port.LINE.size]}
        with self.assertRaisesRegex(port.IncompleteReplay, "unmatched tail"):
            port.compare(self.work, ["sample"], quiet=True)

    def test_table_difference_without_stderr(self):
        self.result = {"differences": 1}
        self.assertNotEqual(port.check(self.work, ["sample"]), 0)
        self.remember.assert_not_called()

    def test_pin_checks_the_last_turn_even_on_a_short_route(self):
        for turns in (2, port.MARK, port.MARK + 1):
            with self.subTest(turns=turns):
                data = TURN * turns
                self.reference = self.result = {"trace": data}
                port.pin(self.work, ["sample"])
                native.check(self.work)
                self.assertIn(str(turns), self.output.getvalue())
                for trace in (data[:-1] + b"x", data[:-len(TURN)], data + TURN):
                    self.result = {"trace": trace}
                    with self.assertRaises(ValueError):
                        native.check(self.work)
                self.result = {"trace": data, "code": 70}
                with self.assertRaises(ValueError):
                    native.check(self.work)

    def test_no_reference_is_not_a_success(self):
        self.pins.write_text("{}")
        with self.assertRaises(ValueError):
            native.check(self.work)

    def test_playthrough_is_an_explicit_long_check(self):
        port.pin(self.work, ["sample", "unassisted"])
        self.child.reset_mock()
        native.check(self.work)
        self.assertEqual(self.child.call_count, 1)
        self.assertIn(str(self.route), self.child.call_args.args[0])
        native.check(self.work, ["unassisted"])
        args = self.child.call_args.args[0]
        self.assertIn(str(work.ROOT / "checks/routes/unassisted.txt"), args)
        self.assertNotIn("--card", args)
        self.assertFalse(any(item.startswith(("health=", "level=", "movies=", "change=")) for item in args))

    def test_console_uses_console_view(self):
        port.pin(self.work, ["sample"])
        native.check(self.work, pictures="console")
        self.assertNotIn("view=wide", self.child.call_args.args[0])
        native.check(self.work)
        self.assertIn("view=wide", self.child.call_args.args[0])

    def test_window_uses_a_disposable_card(self):
        for kind in ("blank", "full", "new", None):
            with self.subTest(kind=kind):
                self.route.write_text("# frames: 40\n" + (f"# card: {kind}\n" if kind else ""))
                def window(args, **kwargs):
                    folder = Path(kwargs["cwd"])
                    if kind:
                        self.assertIn("--card", args)
                        path = Path(args[args.index("--card") + 1])
                        self.assertEqual(path.parent, folder)
                        if kind == "new":
                            self.assertFalse(path.exists())
                        else:
                            self.assertEqual(path.read_bytes(), port.card_for(self.work, kind).read_bytes())
                    else:
                        self.assertNotIn("--card", args)
                    (folder / "last.ppm").write_bytes(b"P6\n1 1\n255\n\x01\x02\x03")
                    return self.play(args, **kwargs)
                self.child.side_effect = window
                portplay.window(self.work, "sample")
                self.assertFalse(Path(self.child.call_args.kwargs["cwd"]).exists())

    def test_invalid_card_does_not_exit_the_server(self):
        self.route.write_text("# frames: 40\n# card: invalid\n")
        with self.assertRaisesRegex(ValueError, "memory card"):
            portplay.window(self.work, "sample")
        self.child.assert_not_called()

    def test_standalone_reuses_a_validated_checker(self):
        check, _ = native.names(self.work)
        with patch.dict(os.environ, OPENMKZERO_ALONE=""), patch.object(native, "build") as build:
            self.assertEqual(port.player_alone(self.work), check)
            native.validate.assert_called_once_with(self.work, [check])
            build.assert_not_called()


class BuildRecord(unittest.TestCase):
    def test_rebuilding_only_the_checker_preserves_only_the_verified_window(self):
        with tempfile.TemporaryDirectory() as tmp, ExitStack() as stack:
            root = Path(tmp)
            check, player = native.names(root)
            player.parent.mkdir()
            dll = player.parent / "SDL3.dll"
            record = player.parent / "native.json"

            def link(args, cwd):
                Path(args[args.index("-o") + 1]).write_bytes(b"new checker")

            stack.enter_context(patch.object(port, "table"))
            stack.enter_context(patch.object(native, "compiler", return_value="cc"))
            stack.enter_context(patch.object(subprocess, "check_output", return_value="version 2"))
            stack.enter_context(patch.object(native, "sources", return_value=([], [], [])))
            stack.enter_context(patch.object(native, "files_id", return_value=""))
            stack.enter_context(patch.object(native, "identity", return_value="current"))
            stack.enter_context(patch.object(native, "run", link))
            for windows, changed in ((True, None), (False, None), (True, "sources"),
                                     (True, "player"), (True, "dll"), (True, "missing")):
                with self.subTest(windows=windows, changed=changed), patch.object(native, "WINDOWS", windows):
                    player.write_bytes(b"player")
                    dll.write_bytes(b"dll")
                    files = [player, dll] if windows else [player]
                    old = {path.name: work.sha(path) for path in files}
                    work.save(record, {"compiler": "version 1", "binaries": old,
                                       "sources": "previous" if changed == "sources" else "current"})
                    if changed == "player":
                        player.write_bytes(b"other")
                    if changed == "dll":
                        dll.write_bytes(b"other")
                    if changed == "missing":
                        dll.unlink()
                    native.build(root, headless=True)
                    native.validate(root, [check])
                    saved = json.loads(record.read_bytes())
                    self.assertEqual(saved["binaries"], {check.name: work.sha(check), **({} if changed else old)})
                    if not changed:
                        native.validate(root, [player])
                        self.assertEqual(saved["window_compiler"], "version 1")


if __name__ == "__main__":
    unittest.main()
