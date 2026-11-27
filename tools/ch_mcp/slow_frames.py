"""Were a run's slow frames its busy ones? This reads a kit run's frame clock
log (frame_clock-<n>.csv) and press log (press-<n>.csv), sorts the frames by
clock step into ten groups of equal size, and prints for each group the
median step and how many presses went down and came up per frame. When the
frame clock log holds the play hook's own time (HOOK_COLUMN), it prints that
group's median hook time too.

It measures and names no cause: a group with more presses and longer steps
does not show that the presses made the steps longer. It uses no threshold.

A frame's step is how far the song clock moved from the frame before it. A
frame with no frame before it in the log (the log's first, or one after a
frame the log lacks) has no step and is counted on its own line, so every
frame and every press is counted exactly once.

    py -I tools/ch_mcp/slow_frames.py <frame_clock.csv> <press.csv>

docs/superpowers/plans/2026-11-26-frame-tied-press.md, task M1, asks for it.
"""

from __future__ import annotations

import argparse
import csv
import math
import os
import statistics
import sys
from dataclasses import dataclass, field
from typing import List, Optional, Sequence

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe.experiments import play_chart  # noqa: E402

# The frame clock log's frame, clock and hook time columns. A log without
# the hook column was written before the hook was timed.
FRAME_COLUMN, CLOCK_COLUMN, HOOK_COLUMN = play_chart.FRAME_CLOCK_COLUMNS
# The press log's columns for the frame a press went down on and came up on
# (overlay_logs.PRESS_LOG_COLUMNS, which play_chart writes).
DOWN_COLUMN = "down_frame"
UP_COLUMN = "up_frame"
# The plan asks for ten groups.
GROUPS = 10
NO_HOOK_TIME = "no hook time in this log"


class LogBroken(ValueError):
    """A frame clock or press log this script cannot read, said with where."""


@dataclass
class Frame:
    frame: int
    clock_ms: float
    hook_us: Optional[float]
    step_ms: Optional[float] = None


@dataclass
class Group:
    frames: List[Frame] = field(default_factory=list)
    downs: int = 0
    ups: int = 0


@dataclass
class Report:
    frame_rows: int
    press_rows: int
    has_hook: bool
    groups: List[Group]
    no_step: Group
    downs_not_in_log: int
    ups_not_in_log: int


def read_frames(path: str) -> tuple:
    """The frames of a frame clock log, in its order, and whether it holds
    HOOK_COLUMN. Columns are found by name. A log with HOOK_COLUMN must hold
    a number in it on every row: an empty cell is refused, never read as
    zero."""
    frame_col, clock_col = FRAME_COLUMN, CLOCK_COLUMN
    with open(path, encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        names = reader.fieldnames or []
        for want in (frame_col, clock_col):
            if want not in names:
                raise LogBroken(f"{path} has no {want} column")
        has_hook = HOOK_COLUMN in names
        frames: List[Frame] = []
        for line, row in enumerate(reader, start=2):
            try:
                frame = int(row[frame_col])
                clock = float(row[clock_col])
                hook = float(row[HOOK_COLUMN]) if has_hook else None
                if hook is not None and not math.isfinite(hook):
                    raise ValueError(hook)
            except (TypeError, ValueError):
                raise LogBroken(f"{path} line {line} is not a frame, a clock"
                                f"{' and a hook time' if has_hook else ''}: {row}") from None
            frames.append(Frame(frame, clock, hook))
    for before, this in zip(frames, frames[1:]):
        if this.frame == before.frame + 1:
            this.step_ms = this.clock_ms - before.clock_ms
    return frames, has_hook


def read_presses(path: str) -> tuple:
    """The down frames and up frames of a press log's rows, and its row
    count. A row with an empty down or up cell has no such frame."""
    downs: List[int] = []
    ups: List[int] = []
    rows = 0
    with open(path, encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        for want in (DOWN_COLUMN, UP_COLUMN):
            if want not in (reader.fieldnames or []):
                raise LogBroken(f"{path} has no {want} column")
        for line, row in enumerate(reader, start=2):
            rows += 1
            for col, out in ((DOWN_COLUMN, downs), (UP_COLUMN, ups)):
                cell = row[col]
                if cell is None or cell == "":
                    continue
                try:
                    out.append(int(cell))
                except ValueError:
                    raise LogBroken(f"{path} line {line}'s {col} is not a frame: {cell!r}") from None
    return downs, ups, rows


def group_frames(frames: Sequence[Frame], downs: Sequence[int], ups: Sequence[int],
                 *, frame_rows: int, press_rows: int, has_hook: bool) -> Report:
    """Sort the frames with a step by it (ties by frame number), cut them into
    GROUPS groups whose sizes differ by at most one, and count each press's
    down and up on the group its frame is in."""
    stepped = sorted((f for f in frames if f.step_ms is not None),
                     key=lambda f: (f.step_ms, f.frame))
    n = len(stepped)
    groups = [Group(frames=stepped[k * n // GROUPS:(k + 1) * n // GROUPS]) for k in range(GROUPS)]
    no_step = Group(frames=[f for f in frames if f.step_ms is None])
    where = {}
    for g in groups + [no_step]:
        for f in g.frames:
            if f.frame in where:
                raise LogBroken(f"frame {f.frame} is in the frame clock log twice")
            where[f.frame] = g
    downs_out = ups_out = 0
    for frame in downs:
        if frame in where:
            where[frame].downs += 1
        else:
            downs_out += 1
    for frame in ups:
        if frame in where:
            where[frame].ups += 1
        else:
            ups_out += 1
    return Report(frame_rows, press_rows, has_hook, groups, no_step, downs_out, ups_out)


def measure(frame_clock_path: str, press_path: str) -> Report:
    frames, has_hook = read_frames(frame_clock_path)
    downs, ups, press_rows = read_presses(press_path)
    return group_frames(frames, downs, ups, frame_rows=len(frames), press_rows=press_rows,
                        has_hook=has_hook)


def _per_frame(count: int, g: Group) -> str:
    return f"{count / len(g.frames):.3f}"


def format_report(r: Report, frame_clock_path: str, press_path: str) -> List[str]:
    lines = [f"frame clock log: {frame_clock_path} ({r.frame_rows} frames)",
             f"press log: {press_path} ({r.press_rows} rows)",
             f"frames with a step, sorted by it (ms the song clock moved since the frame "
             f"before), smallest first, in {GROUPS} groups of equal size:"]
    head = ["group", "frames", "median_step_ms", "downs", "ups", "downs_per_frame",
            "ups_per_frame"]
    if r.has_hook:
        head.append("median_hook_us")
    lines.append("  ".join(head))
    for k, g in enumerate(r.groups, start=1):
        if not g.frames:
            lines.append(f"{k}  0  no frames")
            continue
        cells = [str(k), str(len(g.frames)),
                 f"{statistics.median(f.step_ms for f in g.frames):.4f}",
                 str(g.downs), str(g.ups), _per_frame(g.downs, g), _per_frame(g.ups, g)]
        if r.has_hook:
            cells.append(f"{statistics.median(f.hook_us for f in g.frames):.1f}")
        lines.append("  ".join(cells))
    lines.append(f"no step (the log's first frame, or one after a frame the log lacks): "
                 f"{len(r.no_step.frames)} frames, {r.no_step.downs} downs, {r.no_step.ups} ups")
    lines.append(f"presses on a frame the log lacks: {r.downs_not_in_log} downs, "
                 f"{r.ups_not_in_log} ups")
    if not r.has_hook:
        lines.append(NO_HOOK_TIME)
    return lines


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("frame_clock", help="a run's frame_clock-<n>.csv")
    ap.add_argument("press", help="the same run's press-<n>.csv")
    a = ap.parse_args(argv)
    try:
        r = measure(a.frame_clock, a.press)
    except LogBroken as e:
        print(f"slow_frames: {e}", file=sys.stderr)
        return 1
    print("\n".join(format_report(r, a.frame_clock, a.press)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
