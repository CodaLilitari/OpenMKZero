"""Exercise reserve slots with a real native checker and the owner's PS1 disc.

    python -B tests/reserve_buttons.py --work PATH

The water_4 route sets up the wave. Only the extra button press is new.
"""
import argparse
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import native
import portplay
import psx
import psxagent
from work import ROOT, workspace


def check(work):
    player = native.names(work)[0]
    native.validate(work, [player])
    boot, disc = psx.prepare_psx(work)
    inputs = (ROOT / "checks/routes/water_4.txt").read_text(encoding="utf-8")
    header = dict(re.findall(r"^# (\w+): (.+)$", inputs, re.M))
    options = {key: header[key] for key in ("level", "movies", "health", "change")}
    options.update(clock="still", loading="short", extras="on", turning="helped")

    # The wave uses the last ordinary slots. The L2 press must take effect on
    # the first game tick after it arrives, even with two directions held.
    inputs += "\n778 down+right+l2 5\n"
    with portplay.TimedAgent(player, boot, disc, stack=psx.SPEC["stack"], options=options) as game:
        for op, frames, buttons in psxagent.schedule(inputs, game.frame):
            if op != "step":
                raise ValueError("Expected only button presses")
            game.step(min(frames, 780 - game.frame), bits=buttons)
            if game.frame == 780:
                break
        pending = (game.peek(0x800d80b8)[0] - 0x80108c28) // 2
        turns = game.peek(0x800d7684)[0]
        print(f"Water wave at frame {game.frame}: {pending} pending, {turns} turn(s)")
        if (game.frame, pending, turns) != (780, 0, 1):
            raise SystemExit("Turn button did not get through during the wave")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", type=Path, required=True)
    check(workspace(parser.parse_args().work))
