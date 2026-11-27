"""Tests for agent/press_schedule.ts, the frame scheduler. The in-game press
timing plan's task IG1 gave its first tests; the plan is
docs/superpowers/plans/2026-11-12-in-game-press-timing.md (removed; git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md).
The frame pick (the measured step, the two-frame judge time, bands, windows
and the no-frame fallback) has one test per acceptance line of task T2 of the
squeeze timing fix; the scheduler's header is the contract they test.

No game and no Frida. Plain Node runs press_schedule.ts (Node erases its type
annotations), as test_launch_core.py runs launch_core.ts: each case is a
list of steps, retimes and stops sent to a small driver on stdin, and the
driver prints what the scheduler returned for each. The score it reads is
whatever the case's latest step says. The tests skip, naming the reason, when
`node` is not on PATH.

Every clock in these cases is a whole number of steps of 3.0, 0.75, 6.0 or
another value a double holds exactly, so a prediction equal to an edge is
equal, not off by a rounding.
"""

from __future__ import annotations

import csv
import json
import os
import pathlib
import shutil
import subprocess
import sys
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe.constants import ms_to_s, s_to_ms  # noqa: E402
from tools.ch_probe.experiments import live  # noqa: E402

SCHEDULER = os.path.join(_REPO_ROOT, "tools", "ch_mcp", "agent", "press_schedule.ts")
NODE = shutil.which("node")
# One driver run is a fresh Node start; this is its stop.
NODE_CAP_S = 30

# The driver: reads {"play": ..., "ops": [...]} from stdin, runs each op on
# one PressSchedule and prints a list with one result per op.
DRIVER = """
import { readFileSync } from "node:fs";
const { PressSchedule } = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
let score = 0;
const out = [];
try {
    const sched = new PressSchedule(c.play, () => score);
    for (const op of c.ops) {
        if (op.op === "step") {
            if (op.score !== undefined) { score = op.score; }
            out.push(sched.step(op.frame, op.clock_ms, op.wall_ms));
        } else if (op.op === "retime") {
            // A refused retime is the op's result, and play goes on.
            try {
                out.push(sched.retime(op.read_after, op.entries, op.remove));
            } catch (e) {
                out.push({ refused: e.message });
            }
        } else if (op.op === "stop") {
            out.push(sched.stop(op.wall_ms));
        }
    }
} catch (e) {
    out.push({ error: e.message });
}
process.stdout.write(JSON.stringify(out));
"""

# The pad ids the cases press: any distinct whole numbers will do.
SNARE, TOM, KICK, CYMBAL = 1, 2, 3, 4
# The two words press_schedule.ts takes for the pad path (its PAD_PATH_DOWN
# and PAD_PATH_HELD).
PAD_DOWN, PAD_HELD = "GetButtonDown", "GetButton"


def band(from_ms, to_ms, from_strict=False):
    return {"from_ms": from_ms, "to_ms": to_ms, "from_strict": from_strict}


def entry(seq, at_ms, pad=SNARE, *, index=None, band=None, window=None,
          no_frame_aim_ms=None, after_seq=None, end_read_after=None):
    """One schedule entry. Its chord index is its seq unless given. With no
    `window` (a (front, back) pair) it has no window, as a probe entry."""
    e = {
        "seq": seq,
        "index": seq if index is None else index,
        "at_ms": at_ms,
        "elements": [{"id": pad, "value": True}],
        "after_seq": after_seq,
        "end_read_after": end_read_after,
    }
    if band is not None:
        e["band"] = band
    if window is not None:
        e["window_from_ms"], e["window_to_ms"] = window
    if no_frame_aim_ms is not None:
        e["no_frame_aim_ms"] = no_frame_aim_ms
    return e


def play(entries, **numbers):
    """A play message. Its numbers are the cases' own, picked apart from one
    another so a mix-up shows."""
    msg = {"entries": entries, "pad_path": PAD_DOWN, "kick_elements": [KICK],
           "start_lead_ms": 150.0, "score_delay_ms": 5.0, "cap_ms": 600000.0,
           "stall_ms": 5000.0, "jump_back_ms": 1000.0}
    msg.update(numbers)
    return msg


def step(frame, clock_ms, wall_ms, score=None):
    op = {"op": "step", "frame": frame, "clock_ms": clock_ms, "wall_ms": wall_ms}
    if score is not None:
        op["score"] = score
    return op


def ticks(first_clock, step_ms, count, *, first_frame=10, wall0=5000.0, wall_step=3.0):
    """`count` frames, each `step_ms` of clock after the one before."""
    return [step(first_frame + k, first_clock + k * step_ms, wall0 + k * wall_step)
            for k in range(count)]


def run_raw(play_msg, ops):
    driver = DRIVER % {"url": json.dumps(pathlib.Path(SCHEDULER).as_uri())}
    done = subprocess.run(
        [NODE, "--input-type=module", "-e", driver],
        input=json.dumps({"play": play_msg, "ops": ops}), capture_output=True,
        text=True, timeout=NODE_CAP_S, check=False)
    if done.returncode != 0:
        raise AssertionError(f"node exited {done.returncode}: {done.stderr}")
    return json.loads(done.stdout)


def run(play_msg, ops, *, stop_after=False):
    """Each op's result. With `stop_after`, a stop follows the last op, so
    every press written is reported; its result is the last one."""
    if stop_after:
        last_wall = max((op["wall_ms"] for op in ops if "wall_ms" in op), default=0.0)
        ops = ops + [{"op": "stop", "wall_ms": last_wall + 1.0}]
    out = run_raw(play_msg, ops)
    if out and "error" in out[-1]:
        raise AssertionError(f"the scheduler threw: {out[-1]['error']}")
    return out


# Seven readings of the Star Power watch, copied unchanged from lines
# 19125-19131 of hydra-data/ch-mcp-runs/2026-11-13/pitch-dark-ratios-run1/
# sp_watch-1.csv. They span press 144 of that run's press-1.csv, where the
# score went 45965, 46485, 46885.
SCORE_WINDOW_CSV = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "pitch-dark-ratios-run1",
                                "sp_watch-1-chord144.csv")


def score_window():
    """The window's wall times and song clocks in ms, and its scores."""
    with open(SCORE_WINDOW_CSV, newline="", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    return ([s_to_ms(float(r["wall_s"])) for r in rows],
            [s_to_ms(float(r["clock_s"])) for r in rows],
            [int(r["score"]) for r in rows])


def written(result):
    return [w["seq"] for w in result.get("write", [])]


def released(result):
    return [w["seq"] for w in result.get("release", [])]


def kinds(result):
    return [(e["kind"], e.get("seq", e.get("reason"))) for e in result["events"]]


def stop_event(result):
    return [e for e in result["events"] if e["kind"] == "stop"]


def press_events(out):
    """Every sent and dropped event of a run, in order."""
    return [e for r in out for e in r.get("events", []) if e["kind"] in ("sent", "dropped")]


def press_event(out, seq):
    found = [e for e in press_events(out) if e["seq"] == seq]
    if len(found) != 1:
        raise AssertionError(f"seq {seq} has {len(found)} press events: {found}")
    return found[0]


def down_op(out, seq):
    """The index of the op whose step wrote `seq`, or None."""
    for i, r in enumerate(out):
        if seq in written(r):
            return i
    return None


# Run 3's slow stretch: the clocks the play hook logged on game frames 56000
# to 56320, saved by task M1 from hydra-data's
# ch-mcp-runs/2026-11-26/pad-timing/live-3/frame_clock-1.csv.
SLOW_STRETCH_CSV = os.path.join(_HERE, "slow_frames_data", "run3-56000-56320",
                                "frame_clock-1.csv")


def slow_stretch():
    """The stretch's (frame, clock_ms) rows, in order."""
    with open(SLOW_STRETCH_CSV, newline="", encoding="utf-8") as f:
        return [(int(r["frame"]), float(r["clock_ms"])) for r in csv.DictReader(f)]


def reads_at(rows, *, wall0=5000.0):
    """One step op per (frame, clock_ms) row, the wall moving with the clock."""
    first = rows[0][1]
    return [step(frame, clock, wall0 + (clock - first)) for frame, clock in rows]


def down_clock(out, ops, seq):
    """The clock of the read whose step put `seq` down."""
    i = down_op(out, seq)
    if i is None:
        raise AssertionError(f"seq {seq} never went down")
    return ops[i]["clock_ms"]


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class PadReadPickTest(unittest.TestCase):
    """Task FT3's acceptance lines (docs/superpowers/plans/
    2026-11-26-frame-tied-press.md): each press goes down on the first pad
    read at or past its target, inside its band and window, and reports that
    read's clock as its judged time."""

    def assert_first_read_at_or_past(self, out, ops, entries):
        clocks = [op["clock_ms"] for op in ops]
        for e in entries:
            got = down_clock(out, ops, e["seq"])
            k = clocks.index(got)
            self.assertGreaterEqual(got, e["at_ms"], e["seq"])
            self.assertTrue(k == 0 or clocks[k - 1] < e["at_ms"], (e["seq"], clocks[k - 1]))

    def stretch_entries(self, rows, pads=(SNARE, TOM)):
        # A target a tenth of a step after every fifth read, so each lies
        # between two reads, each with a window wide enough to hold reads.
        out = []
        for n, k in enumerate(range(10, len(rows) - 10, 5)):
            at = rows[k][1] + 0.1 * (rows[k + 1][1] - rows[k][1])
            out.append(entry(n + 1, at, pads[n % len(pads)], window=(at - 20.0, at + 20.0)))
        return out

    def test_on_run_threes_slow_stretch_every_press_reports_its_reads_clock(self):
        rows = slow_stretch()
        ops = reads_at(rows)
        entries = self.stretch_entries(rows)
        out = run(play(entries, start_lead_ms=1.0), ops, stop_after=True)
        for e in entries:
            ev = press_event(out, e["seq"])
            self.assertEqual(ev["kind"], "sent", e["seq"])
            self.assertEqual(ev["judged_ms"], down_clock(out, ops, e["seq"]), e["seq"])
            self.assertEqual(ev["judged_ms"], ev["clock_ms_at_press"], e["seq"])
            self.assertIsNone(ev["predicted_judge_ms"])
            self.assertIsNone(ev["step_ms"])
        self.assert_first_read_at_or_past(out, ops, entries)

    def test_doubled_and_halved_steps_keep_each_press_on_the_first_read_past_its_target(self):
        entries = [entry(n + 1, 1000.0 + 7.3 * n, SNARE if n % 2 else TOM,
                         window=(980.0 + 7.3 * n, 1020.0 + 7.3 * n)) for n in range(8)]
        for step_ms in (1.0, 2.0, 0.5):
            with self.subTest(step_ms=step_ms):
                ops = ticks(990.0, step_ms, int(80.0 / step_ms))
                out = run(play(entries, start_lead_ms=1.0), ops, stop_after=True)
                self.assert_first_read_at_or_past(out, ops, entries)

    def test_no_press_is_judged_outside_its_band_unless_it_says_so_nor_outside_its_window(self):
        rows = slow_stretch()
        ops = reads_at(rows)
        entries = []
        for n, k in enumerate(range(10, len(rows) - 10, 7)):
            a, b = rows[k][1], rows[k + 1][1]
            # Every third band lies between two reads, so no read lands in it.
            lo, hi = (a + 0.2 * (b - a), a + 0.4 * (b - a)) if n % 3 == 0 else (a, b + 1.0)
            entries.append(entry(n + 1, lo, SNARE if n % 2 else TOM, band=band(lo, hi),
                                 window=(a - 5.0, b + 5.0)))
        out = run(play(entries, start_lead_ms=1.0), ops, stop_after=True)
        flagged = 0
        for e in entries:
            ev = press_event(out, e["seq"])
            if ev["kind"] != "sent":
                continue
            j = ev["judged_ms"]
            self.assertTrue(e["window_from_ms"] <= j <= e["window_to_ms"], (e["seq"], j))
            if not e["band"]["from_ms"] <= j <= e["band"]["to_ms"]:
                self.assertTrue(ev["no_frame_in_band"], (e["seq"], j))
                flagged += 1
        # The bands between reads did reach the fallback, so the check ran.
        self.assertGreater(flagged, 0)

    def test_a_band_between_two_reads_is_marked_only_on_the_first_read_past_it(self):
        ops = ticks(1000.0, 10.0, 6)
        e = entry(1, 1004.0, band=band(1003.0, 1006.0), window=(980.0, 1040.0))
        out = run(play([e], start_lead_ms=1.0), ops, stop_after=True)
        # The read at 1000 is before the band: nothing goes down and nothing
        # is reported. The old pick saw the next read past the band and sent
        # the press here, the nearer of the two.
        self.assertEqual(written(out[0]), [])
        self.assertEqual(press_events(out[:1]), [])
        self.assertEqual(down_clock(out, ops, 1), 1010.0)
        ev = press_event(out, 1)
        self.assertEqual((ev["kind"], ev["no_frame_in_band"], ev["judged_ms"]),
                         ("sent", True, 1010.0))

    def pad_gap(self, path, pad):
        ops = ticks(999.0, 1.0, 10)
        entries = [entry(1, 1000.0, pad, window=(990.0, 1010.0)),
                   entry(2, 1000.5, pad, window=(990.0, 1010.0))]
        out = run(play(entries, pad_path=path, start_lead_ms=0.5), ops, stop_after=True)
        return down_clock(out, ops, 1), down_clock(out, ops, 2)

    def test_two_presses_on_one_pad_go_down_on_back_to_back_reads_on_the_getbuttondown_path(self):
        self.assertEqual(self.pad_gap(PAD_DOWN, SNARE), (1000.0, 1001.0))

    def test_on_the_getbutton_path_the_second_press_on_one_pad_waits_one_read(self):
        self.assertEqual(self.pad_gap(PAD_HELD, SNARE), (1000.0, 1002.0))

    def test_two_kicks_go_down_on_back_to_back_reads_on_both_paths(self):
        for path in (PAD_DOWN, PAD_HELD):
            with self.subTest(path=path):
                self.assertEqual(self.pad_gap(path, KICK), (1000.0, 1001.0))

    def test_a_play_with_no_pad_path_is_refused(self):
        for msg in ({k: v for k, v in play([entry(1, 1000.0)]).items() if k != "pad_path"},
                    play([entry(1, 1000.0)], pad_path="held"),
                    play([entry(1, 1000.0)], hold_frames=2)):
            with self.subTest(msg={k: msg.get(k) for k in ("pad_path", "hold_frames")}):
                out = run_raw(msg, ticks(990.0, 1.0, 3))
                self.assertEqual(len(out), 1)
                self.assertIn("error", out[0])


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class FramePickTest(unittest.TestCase):
    """Task T2's acceptance lines, one test each, in its order."""

    def fire_clock(self, step_ms, target_ms):
        """The clock a plain entry at `target_ms` fires on when frames come
        `step_ms` apart from 960.0, and its event."""
        ops = ticks(960.0, step_ms, int(60.0 / step_ms))
        out = run(play([entry(1, target_ms, window=(900.0, 1100.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        i = down_op(out, 1)
        self.assertIsNotNone(i)
        return ops[i]["clock_ms"], press_event(out, 1)

    def test_a_plain_entry_fires_on_the_frame_whose_judge_time_is_nearest_its_target(self):
        # At 3.0 ms frames a press written on clock 993.0 is judged at 999.0
        # and one on 996.0 at 1002.0; 999.0 is nearer 1000.0, and 1002.0 is
        # the first judge time to reach it.
        clock, ev = self.fire_clock(3.0, 1000.0)
        self.assertEqual((clock, ev["step_ms"], ev["predicted_judge_ms"]), (993.0, 3.0, 999.0))
        # At 0.75 ms frames clock 998.25 is judged at 999.75 and 999.0 at
        # 1000.5; 999.75 is nearer. A fixed 3 ms frame would fire on 994.0.
        clock, ev = self.fire_clock(0.75, 1000.0)
        self.assertEqual((clock, ev["step_ms"], ev["predicted_judge_ms"]), (998.25, 0.75, 999.75))

    def test_a_plain_entry_never_fires_outside_its_window(self):
        # The target is the window's back edge. Judge times 999.0 (clock
        # 993.0) and 1002.0 (clock 996.0) come; 1002.0 is nearer but outside.
        ops = ticks(960.0, 3.0, 20)
        out = run(play([entry(1, 1001.0, window=(990.0, 1001.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 993.0)
        ev = press_event(out, 1)
        self.assertEqual((ev["predicted_judge_ms"], ev["no_frame_in_band"]), (999.0, False))

    def test_a_plain_entry_with_a_step_wider_than_its_window_is_not_sent(self):
        # 6.0 ms frames from 961.0 judge at 997.0 (clock 985.0) and then
        # 1003.0 (clock 991.0): the window 998.0 to 1002.0 gets no frame.
        ops = ticks(961.0, 6.0, 8)
        out = run(play([entry(1, 1000.0, window=(998.0, 1002.0))], start_lead_ms=1.0), ops)
        self.assertIsNone(down_op(out, 1))
        self.assertEqual(out[5]["events"], [
            {"kind": "dropped", "seq": 1, "index": 1, "clock_ms_at_press": 991.0,
             "down_frame": None, "up_frame": None, "down_ms": None, "up_ms": None,
             "score_before": 0, "score_after": 0, "frame_gap_ms": 3.0, "agent_note": "",
             "step_ms": 6.0, "predicted_judge_ms": 1003.0, "judged_ms": None,
             "judged_in_band": None, "no_frame_in_band": True},
            {"kind": "stop", "reason": "done", "frame": 15, "clock_ms": 991.0,
             "wall_ms": 5015.0},
        ])

    def straddled(self, e, first_clock, step_ms):
        ops = ticks(first_clock, step_ms, 16)
        out = run(play([e], start_lead_ms=1.0), ops, stop_after=True)
        i = down_op(out, 1)
        return (None if i is None else ops[i]["clock_ms"]), press_event(out, 1)

    def test_entries_the_frames_straddle_take_their_kinds_frame_inside_the_window(self):
        window = (900.0, 1100.0)
        # A late gem, band after 1050.0 to the window's back edge, at 60.0 ms
        # frames: clock 925.0 judges at 1045.0, before the band, and the next
        # at 1105.0, past the window. It fires on the frame before the band.
        clock, ev = self.straddled(entry(1, 1075.0, band=band(1050.0, 1100.0, True),
                                         window=window), 805.0, 60.0)
        self.assertEqual((clock, ev["predicted_judge_ms"], ev["no_frame_in_band"]),
                         (925.0, 1045.0, True))
        # An end-band from the window's front edge to an end at 920.0: clock
        # 765.0 judges at 885.0, before the window, and 825.0 at 945.0, past
        # the end. It fires on the first frame after the end.
        clock, ev = self.straddled(entry(1, 910.0, band=band(900.0, 920.0), window=window),
                                   705.0, 60.0)
        self.assertEqual((clock, ev["predicted_judge_ms"], ev["no_frame_in_band"]),
                         (825.0, 945.0, True))
        # A squeeze-in, end-band to 905.0 at 10.0 ms frames, falls back to its
        # chord's time 1000.0: clock 976.0 judges at 996.0, the nearest. The
        # first frame after the end, 906.0, is the end-band's pick, not this.
        clock, ev = self.straddled(entry(1, 902.5, band=band(900.0, 905.0), window=window,
                                         no_frame_aim_ms=1000.0), 856.0, 10.0)
        self.assertEqual((clock, ev["predicted_judge_ms"], ev["no_frame_in_band"]),
                         (976.0, 996.0, True))
        for judged in (1045.0, 945.0, 996.0):
            self.assertTrue(window[0] <= judged <= window[1])

    def test_a_banded_entry_with_no_frame_in_its_window_is_not_sent(self):
        # 30.0 ms frames judge at 985.0 (clock 925.0) and 1015.0 (clock
        # 955.0); the window 990.0 to 1010.0 gets neither.
        clock, ev = self.straddled(entry(1, 995.0, band=band(990.0, 1000.0),
                                         window=(990.0, 1010.0)), 895.0, 30.0)
        self.assertIsNone(clock)
        self.assertEqual((ev["kind"], ev["clock_ms_at_press"], ev["no_frame_in_band"]),
                         ("dropped", 955.0, True))

    def test_one_long_frame_after_a_press_shows_as_the_real_judge_times_excess(self):
        # 3.0 ms frames; the press goes down on clock 993.0, judged at 999.0
        # by prediction. The frame after it runs 13.0 ms, 10.0 ms over.
        ops = ticks(960.0, 3.0, 12) + [step(22, 1006.0, 5036.0), step(23, 1009.0, 5039.0),
                                       step(24, 1012.0, 5042.0), step(25, 1015.0, 5045.0)]
        out = run(play([entry(1, 1000.0, band=band(990.0, 1030.0), window=(900.0, 1100.0))],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 993.0)
        ev = press_event(out, 1)
        self.assertEqual(ev["predicted_judge_ms"], 999.0)
        self.assertEqual(ev["judged_ms"] - ev["predicted_judge_ms"], 10.0)
        self.assertTrue(ev["judged_in_band"])

    def test_frames_that_turn_twice_as_long_show_on_each_later_events_real_judge_time(self):
        # Twenty 3.0 ms frames to clock 1000.0, then 6.0 ms frames. The
        # median stays 3.0, so each press is judged later than predicted.
        ops = ticks(940.0, 3.0, 21) + ticks(1006.0, 6.0, 10, first_frame=31, wall0=5063.0,
                                            wall_step=6.0)
        out = run(play([entry(1, 1018.0, SNARE, band=band(1016.0, 1020.0), window=(900.0, 1100.0)),
                        entry(2, 1036.0, TOM, band=band(1030.0, 1045.0), window=(900.0, 1100.0))],
                       start_lead_ms=1.0), ops, stop_after=True)
        one, two = press_event(out, 1), press_event(out, 2)
        # Entry 1 goes down on clock 1012.0 for 1018.0; the clock two frames
        # on is 1024.0, outside its band.
        self.assertEqual((one["clock_ms_at_press"], one["step_ms"], one["predicted_judge_ms"]),
                         (1012.0, 3.0, 1018.0))
        self.assertEqual((one["judged_ms"], one["judged_in_band"]), (1024.0, False))
        # Entry 2 goes down on clock 1030.0 for 1036.0 and is judged at
        # 1042.0, still inside its band.
        self.assertEqual((two["clock_ms_at_press"], two["predicted_judge_ms"]), (1030.0, 1036.0))
        self.assertEqual((two["judged_ms"], two["judged_in_band"]), (1042.0, True))

    def test_a_probe_entry_with_no_band_fires_on_the_frame_nearest_its_target(self):
        # Judge times 999.0 (clock 993.0) and 1002.0 (clock 996.0): 1002.0 is
        # nearer 1000.6.
        ops = ticks(960.0, 3.0, 20)
        out = run(play([entry(1, 1000.6)], start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 996.0)
        self.assertEqual(press_event(out, 1)["predicted_judge_ms"], 1002.0)

    def test_one_long_frame_among_many_does_not_move_the_next_press(self):
        # Ten 3.0 ms frames, one of 50.0 ms, then 3.0 ms frames again.
        ops = ticks(900.0, 3.0, 11) + ticks(980.0, 3.0, 12, first_frame=21, wall0=5080.0)
        out = run(play([entry(1, 1010.0)], start_lead_ms=1.0), ops, stop_after=True)
        ev = press_event(out, 1)
        self.assertEqual((ev["clock_ms_at_press"], ev["step_ms"], ev["predicted_judge_ms"]),
                         (1004.0, 3.0, 1010.0))

    def test_a_banded_entry_with_several_frames_in_its_band_fires_on_the_one_nearest_at_ms(self):
        # The band 990.0 to 1030.0 holds judge times 990.0 to 1029.0; 1011.0
        # (clock 1005.0) is nearest 1012.0, not 990.0, the first inside.
        ops = ticks(960.0, 3.0, 30)
        out = run(play([entry(1, 1012.0, band=band(990.0, 1030.0), window=(900.0, 1100.0))],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 1005.0)

    def test_a_band_narrower_than_the_step_takes_the_one_frame_inside_it(self):
        # 3.0 ms frames from 961.5 judge at 1000.5 (clock 994.5), the one
        # judge time inside the 2.0 ms band 1000.0 to 1002.0.
        ops = ticks(961.5, 3.0, 20)
        out = run(play([entry(1, 1001.0, band=band(1000.0, 1002.0), window=(900.0, 1100.0))],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 994.5)
        ev = press_event(out, 1)
        self.assertEqual((ev["predicted_judge_ms"], ev["no_frame_in_band"]), (1000.5, False))

    def test_no_entry_fires_past_its_windows_back_edge(self):
        # A head: 3.0 ms frames to clock 984.0 (judged 990.0, but 993.0 is
        # nearer 995.0), then one long frame to clock 1000.0, judged 1006.0,
        # past the window's back edge 1000.0.
        ops = ticks(960.0, 3.0, 9) + [step(19, 1000.0, 5027.0)]
        out = run(play([entry(1, 995.0, window=(990.0, 1000.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        self.assertIsNone(down_op(out, 1))
        self.assertEqual(press_event(out, 1)["kind"], "dropped")
        # A later group: its head goes down on clock 993.0, judged 999.0; on
        # the next frame the group would be judged 1002.0, past 1000.0.
        ops = ticks(960.0, 3.0, 16)
        out = run(play([entry(1, 999.0, SNARE, window=(990.0, 1000.0)),
                        entry(2, 999.0, KICK, index=1, window=(990.0, 1000.0), after_seq=1)],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 993.0)
        self.assertIsNone(down_op(out, 2))
        ev = press_event(out, 2)
        self.assertEqual((ev["kind"], ev["predicted_judge_ms"]), ("dropped", 1002.0))

    def test_a_judge_time_equal_to_a_strict_from_ms_is_not_inside_the_band(self):
        # Judge times 1006.0 (clock 1000.0) and 1009.0 (clock 1003.0); 1006.0
        # is nearer 1007.0. With from_strict it is outside, so the strict
        # entry takes 1009.0; the same band not strict takes 1006.0.
        ops = ticks(961.0, 3.0, 20)
        out = run(play([entry(1, 1007.0, SNARE, band=band(1006.0, 1030.0, True),
                              window=(900.0, 1100.0)),
                        entry(2, 1007.0, TOM, band=band(1006.0, 1030.0, False),
                              window=(900.0, 1100.0))], start_lead_ms=1.0), ops)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 1003.0)
        self.assertEqual(ops[down_op(out, 2)]["clock_ms"], 1000.0)
        self.assertEqual([press_event(out, s)["no_frame_in_band"] for s in (1, 2)],
                         [False, False])

    def later_group_frames(self, step_ms):
        ops = ticks(960.0, step_ms, int(60.0 / step_ms))
        out = run(play([entry(1, 1000.0, SNARE, window=(900.0, 1100.0)),
                        entry(2, 1000.0, KICK, index=1, window=(900.0, 1100.0), after_seq=1)],
                       start_lead_ms=1.0), ops, stop_after=True)
        return down_op(out, 1), down_op(out, 2)

    def test_a_later_group_fires_on_the_frame_right_after_its_heads(self):
        for step_ms in (3.0, 0.75):
            head, later = self.later_group_frames(step_ms)
            self.assertIsNotNone(head)
            self.assertEqual(later, head + 1, step_ms)

    def test_a_later_group_listed_before_its_head_still_waits_for_the_frame_after(self):
        # The group's seq comes first, so it is looked at before its head on
        # the head's own frame.
        ops = ticks(960.0, 3.0, 20)
        out = run(play([entry(2, 1000.0, SNARE, window=(900.0, 1100.0)),
                        entry(1, 1000.0, KICK, index=2, window=(900.0, 1100.0), after_seq=2)],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(down_op(out, 1), down_op(out, 2) + 1)

    def test_a_judge_time_equal_to_a_star_power_end_is_inside_its_end_band(self):
        # Judge times 1009.0, 1012.0 (clock 1006.0) and 1015.0; the end-band
        # stops at the end 1012.0, and 1012.0 is nearest 1011.5.
        ops = ticks(961.0, 3.0, 25)
        out = run(play([entry(1, 1011.5, band=band(900.0, 1012.0), window=(900.0, 1100.0))],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(ops[down_op(out, 1)]["clock_ms"], 1006.0)
        ev = press_event(out, 1)
        self.assertEqual((ev["predicted_judge_ms"], ev["no_frame_in_band"]), (1012.0, False))

    def test_no_entry_fires_before_one_step_is_measured(self):
        # On the first two frames any judge time is past 1000.5, but no step
        # is known yet: the first frame has none before it, so it counts as
        # still, and the move out of it is not a step.
        out = run(play([entry(1, 1000.5)], start_lead_ms=0.0),
                  [step(10, 1000.0, 5000.0), step(11, 1003.0, 5003.0),
                   step(12, 1006.0, 5006.0)], stop_after=True)
        self.assertEqual([written(r) for r in out[:3]], [[], [], [1]])
        self.assertEqual(press_event(out, 1)["step_ms"], 3.0)

    def test_every_press_event_carries_the_step_and_the_predicted_judge_time(self):
        ops = ticks(960.0, 3.0, 30)
        out = run(play([entry(1, 1000.0, SNARE, window=(900.0, 1100.0)),
                        entry(2, 1000.0, KICK, window=(900.0, 1100.0), after_seq=1),
                        entry(3, 1001.0, TOM, window=(990.0, 1001.0))],
                       start_lead_ms=1.0), ops + [step(40, 2000.0, 5090.0)])
        events = press_events(out)
        self.assertEqual(sorted(e["kind"] for e in events), ["sent", "sent", "sent"])
        dropped = run(play([entry(1, 1000.0, window=(998.0, 1002.0))], start_lead_ms=1.0),
                      ticks(961.0, 6.0, 8))
        events.append(press_event(dropped, 1))
        self.assertEqual(events[-1]["kind"], "dropped")
        for e in events:
            for key in ("step_ms", "predicted_judge_ms"):
                self.assertIsInstance(e[key], (int, float), (key, e))
                self.assertNotIsInstance(e[key], bool, (key, e))

    def test_an_entry_with_a_retired_key_is_refused(self):
        for key in ("last_send_ms", "after_ms"):
            e = {**entry(1, 1000.0), key: 1000.0}
            out = run_raw(play([e]), [])
            self.assertIn(f'gives "{key}"', out[-1]["error"])


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class PressScheduleTest(unittest.TestCase):
    """Holds, skips, retimes and stops, from the in-game timing plan."""

    def test_a_press_is_released_exactly_hold_frames_frames_after_its_down(self):
        # Each step is one real reading of the game's wall time, song clock and
        # score, in order, from the Star Power watch of a real run (see
        # SCORE_WINDOW_CSV). The game scored chord 144 there, so the score
        # moves twice inside these seven readings.
        walls, clocks, scores = score_window()
        # The entry is aimed at the judge time of a press on the third
        # reading, the first with a step: the first reading counts as still,
        # so the move from it to the second is not one. The start lead is
        # shorter than the gap from the first reading, so the entry is not
        # skipped at load.
        step1 = clocks[2] - clocks[1]
        out = run(play([entry(1, clocks[2] + 2 * step1)], hold_frames=2, start_lead_ms=1.0), [
            step(10 + k, clocks[k], walls[k], score=scores[k]) for k in range(len(walls))
        ])
        self.assertEqual(written(out[2]), [1])
        self.assertEqual([released(r) for r in out], [[], [], [], [], [1], [], []])
        # The score after is read on the first reading at least the score delay
        # after the release: the sixth reading is too soon, the seventh is not.
        delay = play([])["score_delay_ms"]
        self.assertLess(walls[5], walls[4] + delay)
        self.assertGreaterEqual(walls[6], walls[4] + delay)
        # The real score differs on the down, the sixth and the seventh
        # readings, so a read on the wrong one shows.
        self.assertEqual(len({scores[2], scores[5], scores[6]}), 3)
        self.assertEqual(out[5]["events"], [])
        ev = out[6]["events"][0]
        self.assertEqual({k: ev[k] for k in ("kind", "seq", "index", "clock_ms_at_press",
                                             "down_frame", "up_frame", "down_ms", "up_ms",
                                             "score_before", "score_after", "frame_gap_ms",
                                             "agent_note")}, {
            "kind": "sent", "seq": 1, "index": 1, "clock_ms_at_press": clocks[2],
            "down_frame": 12, "up_frame": 14, "down_ms": walls[2], "up_ms": walls[4],
            "score_before": scores[2], "score_after": scores[6],
            "frame_gap_ms": walls[2] - walls[1], "agent_note": ""})
        # Its judge time is the clock read two frames after its down.
        self.assertEqual(ev["judged_ms"], clocks[4])

    def test_a_held_pad_delays_its_next_press_to_the_frame_after_the_release(self):
        out = run(play([entry(1, 1006.0, SNARE), entry(2, 1009.0, SNARE)], start_lead_ms=1.0), [
            step(9, 994.0, 4997.0),
            step(10, 997.0, 5000.0),
            step(11, 1000.0, 5003.0),
            step(12, 1003.0, 5006.0),
            step(13, 1006.0, 5009.0),
            step(14, 1009.0, 5012.0),
        ])
        self.assertEqual([written(r) for r in out], [[], [], [1], [], [], [2]])
        self.assertEqual([released(r) for r in out], [[], [], [], [], [1], []])

    def test_entries_inside_the_start_lead_are_skipped_and_counted(self):
        # The first clock is 900 and the lead 150, so heads before 1050 are
        # skipped, with the later group of the head at 1040.
        out = run(play([entry(1, 1000.0, SNARE),
                        entry(2, 1040.0, TOM),
                        entry(3, 1060.0, KICK, index=2, after_seq=2),
                        entry(4, 1050.0, CYMBAL)]), [
            step(10, 900.0, 5000.0),
        ])
        self.assertEqual(out[0]["events"], [
            {"kind": "skipped", "seqs": [1, 2, 3], "count": 3, "clock_ms": 900.0}])
        self.assertEqual(written(out[0]), [])

    def test_a_first_frame_that_skips_every_entry_stops_as_past_end(self):
        out = run(play([entry(1, 1000.0), entry(2, 1020.0, KICK, after_seq=1)]),
                  [step(10, 900.0, 5000.0)])
        self.assertEqual(kinds(out[0]), [("skipped", None), ("stop", "past_end")])
        self.assertEqual(out[0]["events"][0]["seqs"], [1, 2])

    def test_a_dropped_head_drops_its_later_group_on_the_same_frame(self):
        out = run(play([entry(1, 1000.0, SNARE, window=(990.0, 1010.0)),
                        entry(2, 1000.0, KICK, index=1, window=(990.0, 1010.0), after_seq=1)]), [
            step(9, 797.0, 4997.0),
            step(10, 800.0, 5000.0),
            step(11, 1500.0, 5900.0),
        ])
        self.assertEqual(written(out[2]), [])
        self.assertEqual(kinds(out[2]), [("dropped", 1), ("dropped", 2), ("stop", "done")])

    def test_a_retime_replaces_only_entries_not_yet_fired(self):
        # Entry 1 goes down on clock 1000.0, judged 1006.0. The retime moves
        # entry 2 to 1156.0, which a press on clock 1150.0 meets, and removes 3.
        ops = [step(9, 994.0, 4997.0), step(10, 997.0, 5000.0), step(11, 1000.0, 5003.0)]
        later = ticks(1003.0, 3.0, 70, first_frame=12, wall0=5006.0)
        out = run(play([entry(1, 1006.0, SNARE), entry(2, 1106.0, TOM),
                        entry(3, 1206.0, KICK)], start_lead_ms=1.0),
                  ops + [{"op": "retime", "read_after": 9,
                          "entries": [entry(1, 2000.0, SNARE), entry(2, 1156.0, TOM)],
                          "remove": [3]}] + later)
        self.assertEqual(out[3], {"removed": [3], "ignored": [1]})
        self.assertEqual(down_op(out, 1), 2)
        self.assertEqual(later[down_op(out, 2) - 4]["clock_ms"], 1150.0)
        self.assertEqual(sorted(e["seq"] for e in press_events(out)), [1, 2])

    def test_a_retime_naming_one_entry_leaves_every_other_where_it_was(self):
        # Four heads, about 50 ms apart from 1057.0. The retime moves entry 3
        # to 1081.0, between entries 1 and 2, and names no other. Every time
        # is a judge time of the frames' clock, so each entry goes down on
        # the frame judged at its own time, in time order. It fails if a
        # retime removes the entries it does not name, or reorders them.
        times = {1: 1057.0, 2: 1105.0, 3: 1156.0, 4: 1207.0}
        pads = {1: SNARE, 2: TOM, 3: KICK, 4: CYMBAL}
        ops = [step(9, 994.0, 4997.0), step(10, 997.0, 5000.0), step(11, 1000.0, 5003.0)]
        later = ticks(1003.0, 3.0, 90, first_frame=12, wall0=5006.0)
        out = run(play([entry(s, times[s], pads[s]) for s in times], start_lead_ms=1.0),
                  ops + [{"op": "retime", "read_after": 9,
                          "entries": [entry(3, 1081.0, KICK)], "remove": []}] + later,
                  stop_after=True)
        self.assertEqual(out[3], {"removed": [], "ignored": []})
        now = {**times, 3: 1081.0}
        self.assertEqual([s for r in out for s in written(r)], sorted(now, key=now.get))
        for seq, at_ms in now.items():
            self.assertEqual(press_event(out, seq)["predicted_judge_ms"], at_ms, seq)

    def test_a_retime_with_no_entries_still_clears_retime_missed_for_its_read(self):
        # Entry 1 waits on the read after chord 5, whose retime never comes;
        # entry 2 waits on the read after chord 6, whose retime arrives naming
        # nothing, as a read that moved nothing posts it. It fails if an
        # empty retime is skipped.
        out = run(play([entry(1, 1006.0, SNARE, end_read_after=5),
                        entry(2, 1006.0, TOM, end_read_after=6)], start_lead_ms=1.0), [
            step(9, 994.0, 4997.0),
            step(10, 997.0, 5000.0),
            {"op": "retime", "read_after": 6, "entries": [], "remove": []},
            step(11, 1000.0, 5003.0),
            step(12, 1003.0, 5006.0),
            step(13, 1006.0, 5009.0),
            step(14, 1009.0, 5014.0),
        ])
        self.assertEqual(out[2], {"removed": [], "ignored": []})
        self.assertEqual(written(out[3]), [1, 2])
        notes = {e["seq"]: e["agent_note"] for e in out[6]["events"] if e["kind"] == "sent"}
        self.assertEqual(notes, {1: "retime_missed", 2: ""})

    def test_a_late_gem_the_read_joins_into_its_group_never_fires_on_its_own(self):
        # Chord 7's snare and tom go down as one press (entry 1, judged
        # 1106.0) and its kick as a press of its own (entry 2, 1126.0), with
        # entries 3 and 4 before and after. The read joins the kick into the
        # snare and tom's press, as play_chart.retime_from_end's join_group
        # does: the retime lists that press with all three pads and removes
        # the kick's own. It fails if the removal is dropped, as the kick
        # would then go down twice.
        group = entry(1, 1106.0, SNARE, index=7)
        group["elements"] = [{"id": SNARE, "value": True}, {"id": TOM, "value": True}]
        joined = dict(group, elements=group["elements"] + [{"id": KICK, "value": True}])
        ops = [step(9, 994.0, 4997.0), step(10, 997.0, 5000.0), step(11, 1000.0, 5003.0)]
        later = ticks(1003.0, 3.0, 90, first_frame=12, wall0=5006.0)
        out = run(play([entry(3, 1056.0, CYMBAL), group, entry(2, 1126.0, KICK, index=7),
                        entry(4, 1206.0, CYMBAL)], start_lead_ms=1.0),
                  ops + [{"op": "retime", "read_after": 6, "entries": [joined],
                          "remove": [2]}] + later,
                  stop_after=True)
        self.assertEqual(out[3], {"removed": [2], "ignored": []})
        writes = [w for r in out for w in r.get("write", [])]
        self.assertEqual([w["seq"] for w in writes], [3, 1, 4])
        (group_write,) = [w for w in writes if w["seq"] == 1]
        self.assertEqual(sorted(e["id"] for e in group_write["elements"]), [SNARE, TOM, KICK])
        self.assertEqual(sorted(e["seq"] for e in press_events(out)), [1, 3, 4])

    def test_a_retime_whose_head_check_fails_changes_nothing(self):
        # Entry 2 is a later group of entry 1. A retime that removes entry 1
        # and moves entry 3 to 1156.0 (each time a judge time of the frames'
        # clock) would leave entry 2 following a head
        # the schedule no longer holds, so it is refused whole: every entry
        # still goes down at its planned time. It fails if a refused retime
        # applies any part of itself.
        ops = [step(9, 994.0, 4997.0), step(10, 997.0, 5000.0), step(11, 1000.0, 5003.0)]
        later = ticks(1003.0, 3.0, 90, first_frame=12, wall0=5006.0)
        out = run(play([entry(1, 1105.0, SNARE), entry(2, 1105.0, KICK, index=1, after_seq=1),
                        entry(3, 1207.0, TOM)], start_lead_ms=1.0),
                  ops + [{"op": "retime", "read_after": 9, "entries": [entry(3, 1156.0, TOM)],
                          "remove": [1]}] + later,
                  stop_after=True)
        self.assertIn("follows seq 1", out[3]["refused"])
        self.assertEqual(sorted(e["seq"] for e in press_events(out)), [1, 2, 3])
        self.assertEqual(press_event(out, 1)["predicted_judge_ms"], 1105.0)
        self.assertEqual(press_event(out, 3)["predicted_judge_ms"], 1207.0)
        self.assertEqual(press_event(out, 2)["down_frame"], press_event(out, 1)["down_frame"] + 1)

    def test_an_end_read_after_entry_with_no_retime_fires_at_its_planned_time_as_retime_missed(self):
        # Entry 1 waits on the read after chord 5, whose retime never comes;
        # entry 2 waits on the read after chord 6, whose retime arrives with
        # it unmoved. What a retime names is kit_tools.retime_message's to
        # say; this one names entry 2.
        one = entry(1, 1006.0, SNARE, end_read_after=5)
        two = entry(2, 1006.0, TOM, end_read_after=6)
        out = run(play([one, two], start_lead_ms=1.0), [
            step(9, 994.0, 4997.0),
            step(10, 997.0, 5000.0),
            {"op": "retime", "read_after": 6, "entries": [two], "remove": []},
            step(11, 1000.0, 5003.0),
            step(12, 1003.0, 5006.0),
            step(13, 1006.0, 5009.0),
            step(14, 1009.0, 5014.0),
        ])
        self.assertEqual(written(out[3]), [1, 2])
        notes = {e["seq"]: e["agent_note"] for e in out[6]["events"] if e["kind"] == "sent"}
        self.assertEqual(notes, {1: "retime_missed", 2: ""})

    # The four stops: each lifts every pad down and reports its reason.

    def held_two(self, hold_frames=5):
        """The first three frames of the stop cases: two pads go down on
        frame 11, judged at 1006.0, and are held past frame 12."""
        return play([entry(1, 1006.0, SNARE), entry(2, 1006.0, TOM),
                     entry(3, 1500.0, KICK)], hold_frames=hold_frames, stall_ms=100.0,
                    cap_ms=1000.0, start_lead_ms=1.0), [
            step(10, 997.0, 5000.0),
            step(11, 1000.0, 5003.0),
            step(12, 1003.0, 5006.0),
        ]

    def check_stop(self, result, reason, frame, clock_ms, wall_ms):
        self.assertEqual(released(result), [1, 2])
        self.assertEqual(written(result), [])
        self.assertEqual(kinds(result), [("sent", 1), ("sent", 2), ("stop", reason)])
        self.assertEqual([e["score_after"] for e in result["events"][:2]], [None, None])
        self.assertEqual([e["up_frame"] for e in result["events"][:2]], [frame, frame])
        self.assertEqual(stop_event(result), [
            {"kind": "stop", "reason": reason, "frame": frame, "clock_ms": clock_ms,
             "wall_ms": wall_ms}])

    def test_a_clock_that_jumps_back_releases_every_pad_and_reports_jumped_back(self):
        msg, ops = self.held_two()
        out = run(msg, ops + [step(13, 2.0, 5009.0), step(14, 5.0, 5012.0)])
        self.check_stop(out[3], "jumped_back", 13, 2.0, 5009.0)
        self.assertEqual(out[4], {"write": [], "release": [], "events": []})

    def test_a_clock_that_stops_releases_every_pad_and_reports_frozen(self):
        # The clock holds at 1003 from wall 5006; the stall is 100 ms, so
        # wall 5106 still plays and 5107 stops.
        msg, ops = self.held_two(hold_frames=50)
        out = run(msg, ops + [step(13, 1003.0, 5106.0), step(14, 1003.0, 5107.0)])
        self.assertEqual(out[3]["events"], [])
        self.check_stop(out[4], "frozen", 14, 1003.0, 5107.0)

    def test_stop_play_releases_every_pad_and_reports_stopped(self):
        msg, ops = self.held_two()
        out = run(msg, ops + [{"op": "stop", "wall_ms": 5007.5}, step(13, 1006.0, 5009.0)])
        self.check_stop(out[3], "stopped", None, 1003.0, 5007.5)
        self.assertEqual(out[4], {"write": [], "release": [], "events": []})

    def test_the_cap_releases_every_pad_and_reports_cap(self):
        # The cap is 1000 ms of wall time from the first frame at 5000.
        msg, ops = self.held_two(hold_frames=500)
        out = run(msg, ops + [step(13, 1006.0, 5999.0), step(14, 1009.0, 6000.0)])
        self.assertEqual(stop_event(out[3]), [])
        self.check_stop(out[4], "cap", 14, 1009.0, 6000.0)

    def test_a_900_ms_frame_gap_drops_exactly_the_entries_whose_window_it_passed(self):
        # Ten 3.0 ms frames to clock 987.0, then one of 900.0 ms to 1887.0,
        # judged 1893.0: the windows of entries 1 and 2 are past, those of 3
        # and 4 are not.
        ops = ticks(960.0, 3.0, 10) + [step(20, 1887.0, 5927.0)]
        out = run(play([entry(1, 1000.0, SNARE, window=(990.0, 1010.0)),
                        entry(2, 1500.0, TOM, window=(1490.0, 1510.0)),
                        entry(3, 1900.0, KICK, window=(1880.0, 1920.0)),
                        entry(4, 1950.0, CYMBAL, window=(1890.0, 2010.0)),
                        entry(5, 2500.0, SNARE)], start_lead_ms=1.0), ops)
        self.assertEqual(kinds(out[10]), [("dropped", 1), ("dropped", 2)])
        self.assertEqual([(e["clock_ms_at_press"], e["frame_gap_ms"]) for e in out[10]["events"]],
                         [(1887.0, 900.0), (1887.0, 900.0)])


# The shape of a play started on a held song, as ch_run_chart starts one: the
# clock stands at HELD_CLOCK_MS on every frame until the release, then leaps
# to RELEASE_CLOCK_MS and runs on in RUN_STEP_MS steps. The live run of
# 2026-11-26 (hydra-data/ch-mcp-runs/2026-11-26/speed-run-plain/live-5,
# frame_clock-1.csv frames 4455 and 4456) went from -2000 to -997.98 there;
# these are rounder numbers a double holds exactly.
HELD_CLOCK_MS = -2000.0
RELEASE_CLOCK_MS = -998.0
RUN_STEP_MS = 1.0


def held_then_running(held_frames, running_frames, *, wall_step=3.0):
    """`held_frames` frames at HELD_CLOCK_MS, then `running_frames` frames
    from RELEASE_CLOCK_MS on, every frame `wall_step` of wall time apart."""
    ops = [step(10 + k, HELD_CLOCK_MS, 5000.0 + k * wall_step) for k in range(held_frames)]
    return ops + [step(10 + held_frames + k, RELEASE_CLOCK_MS + k * RUN_STEP_MS,
                       5000.0 + (held_frames + k) * wall_step)
                  for k in range(running_frames)]


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class HeldStartTest(unittest.TestCase):
    """A play that starts while the song is held still: the leap at the
    release is no frame step, and the hold is no stall."""

    def test_the_leap_out_of_a_held_clock_is_not_a_step(self):
        held = 20
        ops = held_then_running(held, 12)
        out = run(play([entry(1, -994.0, window=(-1010.0, -978.0))]), ops, stop_after=True)
        # Nothing is written or dropped on any held frame or on the release
        # frame itself, whose only move is the leap.
        self.assertEqual([press_events([r]) for r in out[:held + 1]], [[]] * (held + 1))
        self.assertEqual([written(r) for r in out[:held + 1]], [[]] * (held + 1))
        ev = press_event(out, 1)
        self.assertEqual(ev["kind"], "sent")
        # The step it was timed with is the clock's move between two running
        # frames, not the leap.
        leap = ops[held]["clock_ms"] - ops[held - 1]["clock_ms"]
        first_real = ops[held + 1]["clock_ms"] - ops[held]["clock_ms"]
        self.assertEqual(ev["step_ms"], first_real)
        self.assertNotEqual(ev["step_ms"], leap)
        # It goes down on the frame whose predicted judge time is its own.
        i = down_op(out, 1)
        self.assertEqual(ev["predicted_judge_ms"], ops[i]["clock_ms"] + 2 * first_real)
        self.assertEqual(ev["predicted_judge_ms"], -994.0)

    def test_entries_due_right_after_the_release_fire_on_the_first_frame_with_a_step(self):
        held = 20
        ops = held_then_running(held, 12)
        # Entry 1's window ends 3 ms after the release clock: the first frame
        # with a step, one after the release, is judged at -995.0, inside it.
        # Entry 2's window passed during the leap. Entry 3 is due later.
        out = run(play([entry(1, -999.0, SNARE, window=(-1010.0, -995.0)),
                        entry(2, -1500.0, TOM, window=(-1510.0, -1490.0)),
                        entry(3, -990.0, KICK, window=(-1010.0, -970.0))]),
                  ops, stop_after=True)
        first_step = held + 1
        one = press_event(out, 1)
        self.assertEqual((one["kind"], down_op(out, 1)), ("sent", first_step))
        self.assertTrue(one["judged_in_band"])
        # A window the clock leapt past has no frame left: it is dropped on
        # that same first frame with a step, not before it.
        two = press_event(out, 2)
        self.assertEqual((two["kind"], two["clock_ms_at_press"]),
                         ("dropped", ops[first_step]["clock_ms"]))
        three = press_event(out, 3)
        self.assertEqual((three["kind"], three["predicted_judge_ms"]), ("sent", -990.0))

    def test_a_move_out_of_a_repeated_clock_mid_song_is_not_a_step(self):
        # Every move here comes out of a still frame (the clock moves, then
        # holds one frame, then moves again), so none measures a step and the
        # entry has no step to be timed with: nothing is sent or dropped.
        ops = [step(10, 1000.0, 5000.0), step(11, 1003.0, 5003.0), step(12, 1003.0, 5006.0),
               step(13, 1503.0, 5009.0), step(14, 1503.0, 5012.0), step(15, 2003.0, 5015.0),
               step(16, 2003.0, 5018.0)]
        out = run(play([entry(1, 1512.0, window=(1505.0, 1520.0))]), ops)
        self.assertEqual(press_events(out), [])
        self.assertEqual([written(r) for r in out], [[]] * len(ops))

    def test_a_hold_longer_than_the_stall_does_not_stop_the_play(self):
        # The stall is 100 ms; the clock is held for 300 ms of wall time.
        held = 100
        ops = held_then_running(held, 20)
        out = run(play([entry(1, -990.0, window=(-1010.0, -970.0))], stall_ms=100.0), ops)
        self.assertGreater(ops[held - 1]["wall_ms"] - ops[0]["wall_ms"], 100.0)
        self.assertEqual([stop_event(r) for r in out[:held]], [[]] * held)
        self.assertEqual(press_event(out, 1)["kind"], "sent")
        self.assertEqual([e["reason"] for r in out for e in stop_event(r)], ["done"])

    def test_once_the_clock_has_moved_a_stall_still_stops_the_play(self):
        held = 10
        ops = held_then_running(held, 3)
        last = ops[-1]
        # The clock stops again after the release, past the 100 ms stall.
        ops += [step(last["frame"] + 1, last["clock_ms"], last["wall_ms"] + 100.0),
                step(last["frame"] + 2, last["clock_ms"], last["wall_ms"] + 101.0)]
        out = run(play([entry(1, 0.0, window=(-50.0, 50.0))], stall_ms=100.0), ops)
        self.assertEqual(stop_event(out[-2]), [])
        self.assertEqual([e["reason"] for e in stop_event(out[-1])], ["frozen"])

    def test_the_cap_still_counts_the_hold(self):
        # The cap is 200 ms of wall time from the first frame, inside the hold.
        ops = held_then_running(100, 5)
        out = run(play([entry(1, -990.0, window=(-1010.0, -970.0))], cap_ms=200.0), ops)
        stops = [(i, e["reason"]) for i, r in enumerate(out) for e in stop_event(r)]
        self.assertEqual(len(stops), 1)
        i, reason = stops[0]
        self.assertEqual(reason, "cap")
        self.assertEqual(ops[i]["clock_ms"], HELD_CLOCK_MS)
        self.assertGreaterEqual(ops[i]["wall_ms"] - ops[0]["wall_ms"], 200.0)


# The smallest move the twin cases below make, in clock and in wall time. It is
# a power-of-two part of a second, so every read is exact both in ms, as the
# scheduler takes it, and in seconds, as live.StoppedCheck takes it.
READ_STEP_MS = s_to_ms(1.0 / 1024)


def live_play(entries):
    """A play message carrying live's three numbers, as play_in_game sends
    them, in place of play()'s own."""
    return play(entries, start_lead_ms=live.START_LEAD_MS, stall_ms=s_to_ms(live.STALL_S),
                jump_back_ms=s_to_ms(live.JUMP_BACK_S))


def python_stops(reads):
    """live.StoppedCheck's answer for each read after the first, as the
    scheduler's stop reason or None, up to and including the first stop. It
    is built with wait_for_move, the form whose stall counts only once the
    clock has moved, as the scheduler's always does."""
    (clock0, wall0), rest = reads[0], reads[1:]
    check = live.StoppedCheck(ms_to_s(clock0), ms_to_s(wall0), wait_for_move=True)
    out = []
    for clock_ms, wall_ms in rest:
        try:
            check.check(ms_to_s(clock_ms), ms_to_s(wall_ms))
        except live.ClockJumpedBack:
            return out + ["jumped_back"]
        except live.ClockFrozen:
            return out + ["frozen"]
        out.append(None)
    return out


def scheduler_stops(reads):
    """The scheduler's stop reason for each read after the first, or None, up
    to and including the first stop. Its one entry is far past every read, so
    no press and no skip ends the play first."""
    far_ms = max(c for c, _ in reads) + 100 * s_to_ms(live.JUMP_BACK_S)
    out = run(live_play([entry(1, far_ms)]),
              [step(10 + k, c, w) for k, (c, w) in enumerate(reads)])
    reasons = []
    for r in out[1:]:
        stops = stop_event(r)
        reasons.append(stops[0]["reason"] if stops else None)
        if stops:
            break
    return reasons


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class TwinChecksTest(unittest.TestCase):
    """The stop check and the start skip are written once in Python (live.py)
    and once in the scheduler, because one runs outside the game and one
    inside, and neither can call the other. Each case feeds the same reads to
    both, with live's own numbers, and requires the same answer from each."""

    def both(self, reads):
        py, ts = python_stops(reads), scheduler_stops(reads)
        self.assertEqual(py, ts, reads)
        return py

    def test_a_fall_of_exactly_the_jump_back_limit_stops_neither_and_one_step_more_stops_both(self):
        jump = s_to_ms(live.JUMP_BACK_S)
        moved = 3000.0 + READ_STEP_MS
        start = [(3000.0, 5000.0), (moved, 5000.0 + READ_STEP_MS)]
        wall = 5000.0 + 2 * READ_STEP_MS
        self.assertEqual(self.both(start + [(moved - jump, wall)]), [None, None])
        self.assertEqual(self.both(start + [(moved - jump - READ_STEP_MS, wall)]),
                         [None, "jumped_back"])

    def test_a_hold_of_exactly_the_stall_after_a_move_stops_neither_and_one_step_more_stops_both(self):
        stall = s_to_ms(live.STALL_S)
        moved_clock, moved_wall = 1000.0 + READ_STEP_MS, 5000.0 + READ_STEP_MS
        reads = [(1000.0, 5000.0), (moved_clock, moved_wall),
                 (moved_clock, moved_wall + stall),
                 (moved_clock, moved_wall + stall + READ_STEP_MS)]
        self.assertEqual(self.both(reads), [None, None, "frozen"])

    def test_a_clock_that_never_moved_is_not_a_stall_on_either_side(self):
        # Held past the stall from the first read: a song held still before
        # its release. Either side counting from the first read would stop.
        stall = s_to_ms(live.STALL_S)
        reads = [(1000.0, 5000.0), (1000.0, 5000.0 + stall + READ_STEP_MS),
                 (1000.0, 5000.0 + 3 * stall)]
        self.assertEqual(self.both(reads), [None, None])

    def test_the_two_start_skips_agree_at_the_leads_edge(self):
        clock = 1000.0
        for at_ms, skipped in ((clock + live.START_LEAD_MS, False),
                               (clock + live.START_LEAD_MS - READ_STEP_MS, True)):
            py_skipped = live.first_note_index([at_ms], clock) > 0
            out = run(live_play([entry(1, at_ms)]), [step(10, clock, 5000.0)])
            ts_skipped = [1] in [e["seqs"] for e in out[0]["events"] if e["kind"] == "skipped"]
            self.assertEqual((py_skipped, ts_skipped), (skipped, skipped), at_ms)


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class BackEdgeTest(unittest.TestCase):
    """TM-25 (docs/clone-hero/03-timing.md): a press is valid up to and
    including its window's end, so a head predicted to be judged exactly on
    the back edge is sent, and one predicted a step past it is dropped."""

    BACK_EDGE_MS = 1000.0

    def head_after_one_long_frame(self, long_frame_clock_ms):
        # 3.0 ms frames to clock 984.0, each with a nearer frame to come, then
        # one long frame whose clock is the case's.
        ops = ticks(960.0, 3.0, 9) + [step(19, long_frame_clock_ms, 5027.0)]
        out = run(play([entry(1, self.BACK_EDGE_MS, window=(970.0, self.BACK_EDGE_MS))],
                       start_lead_ms=1.0), ops, stop_after=True)
        return press_event(out, 1)

    def test_a_head_judged_exactly_on_its_back_edge_is_sent_and_one_step_later_is_dropped(self):
        on_edge = self.head_after_one_long_frame(994.0)
        self.assertEqual((on_edge["kind"], on_edge["predicted_judge_ms"]),
                         ("sent", self.BACK_EDGE_MS))
        past = self.head_after_one_long_frame(994.0 + on_edge["step_ms"])
        self.assertEqual((past["kind"], past["predicted_judge_ms"]),
                         ("dropped", self.BACK_EDGE_MS + on_edge["step_ms"]))


# The cost driver: as DRIVER, but each step prints only what the cost cases
# read, so a song's worth of frames stays small: the scheduler's examined
# count, the seqs written and the press and stop events, cut to a few keys.
COST_DRIVER = """
import { readFileSync } from "node:fs";
const { PressSchedule } = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
const out = [];
const keys = ["kind", "seq", "down_frame", "clock_ms_at_press", "predicted_judge_ms",
              "judged_in_band", "reason"];
try {
    const sched = new PressSchedule(c.play, () => 0);
    for (const op of c.ops) {
        if (op.op === "step") {
            const r = sched.step(op.frame, op.clock_ms, op.wall_ms);
            out.push({
                examined: sched.examined ?? null,
                write: r.write.map((w) => w.seq),
                events: r.events.filter((e) => e.kind !== "skipped").map(
                    (e) => Object.fromEntries(keys.filter((k) => k in e).map((k) => [k, e[k]]))),
            });
        } else if (op.op === "retime") {
            out.push(sched.retime(op.read_after, op.entries, op.remove));
        }
    }
} catch (e) {
    out.push({ error: e.message });
}
process.stdout.write(JSON.stringify(out));
"""

# LS-P2 try 1's press count (P6 of the squeeze frame cost plan), the schedule
# whose per-frame work slowed the game's frames.
LS_P2_PRESSES = 1107
# The cost cases' fixed-step clock: frames GRID_STEP_MS apart from
# GRID_FIRST_CLOCK_MS. Every chord's at_ms is a judge time of that clock, so
# each head has one frame judged exactly at its planned time.
GRID_FIRST_CLOCK_MS = 1000.0
GRID_STEP_MS = 3.0
# How far a neighbourhood's short schedule starts before its first chord, and
# how many chords at each end of a neighbourhood are left out of the frames
# compared: those frames also see the presses outside it in the long run.
LEAD_IN_MS = 300.0
EDGE_CHORDS = 3


def grid_chords():
    """LS_P2_PRESSES entries as chords, each a list of its entries, head
    first. Chords come 39.0 ms apart; every fourth has a kick as a later
    group; every other head has a strict band 9.0 ms each side of its time.
    Each has a window 60.0 ms each side."""
    pads = (SNARE, TOM, CYMBAL)
    chords = []
    count = 0
    g = 0
    while count < LS_P2_PRESSES:
        at = GRID_FIRST_CLOCK_MS + 2 * GRID_STEP_MS + GRID_STEP_MS * (200 + 13 * g)
        window = (at - 60.0, at + 60.0)
        head = entry(count, at, pads[g % 3], index=g, window=window,
                     band=band(at - 9.0, at + 9.0, True) if g % 2 == 0 else None)
        chord = [head]
        count += 1
        if g % 4 == 3 and count < LS_P2_PRESSES:
            chord.append(entry(count, at, KICK, index=g, window=window, after_seq=head["seq"]))
            count += 1
        chords.append(chord)
        g += 1
    return chords


def flat(chords):
    return [e for c in chords for e in c]


def grid_ops(first_clock, last_clock):
    """One frame per GRID_STEP_MS from first_clock to last_clock, numbered
    and timed by their place on the whole grid, so two runs share frames."""
    first = int((first_clock - GRID_FIRST_CLOCK_MS) / GRID_STEP_MS)
    last = int((last_clock - GRID_FIRST_CLOCK_MS) / GRID_STEP_MS)
    return [step(10 + k, GRID_FIRST_CLOCK_MS + k * GRID_STEP_MS, 5000.0 + k * GRID_STEP_MS)
            for k in range(max(first, 0), last + 1)]


def grid_play(entries):
    return play(entries, start_lead_ms=1.0, cap_ms=1.0e9)


def run_cost(play_msg, ops):
    driver = COST_DRIVER % {"url": json.dumps(pathlib.Path(SCHEDULER).as_uri())}
    done = subprocess.run(
        [NODE, "--input-type=module", "-e", driver],
        input=json.dumps({"play": play_msg, "ops": ops}), capture_output=True,
        text=True, timeout=NODE_CAP_S, check=False)
    if done.returncode != 0:
        raise AssertionError(f"node exited {done.returncode}: {done.stderr}")
    out = json.loads(done.stdout)
    if out and "error" in out[-1]:
        raise AssertionError(f"the scheduler threw: {out[-1]['error']}")
    return out


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class FrameCostTest(unittest.TestCase):
    """Task T2 of the squeeze frame cost plan: a frame's work does not grow
    with the schedule's length, and the presses' frames do not change."""

    @classmethod
    def setUpClass(cls):
        cls.chords = grid_chords()
        cls.end_clock = cls.chords[-1][0]["at_ms"] + LEAD_IN_MS
        cls.long_ops = grid_ops(GRID_FIRST_CLOCK_MS, cls.end_clock)
        cls.long_out = run_cost(grid_play(flat(cls.chords)), cls.long_ops)

    def at(self, chord):
        return self.chords[chord][0]["at_ms"]

    def check_neighbourhood(self, first, last):
        """The chords first to last as a schedule of their own, run on the
        same frames as the long one from LEAD_IN_MS before chord first. On
        every frame where the long run sees only these chords, the two
        examine the same number of slots."""
        start = GRID_FIRST_CLOCK_MS if first == 0 else self.at(first) - LEAD_IN_MS
        lo = GRID_FIRST_CLOCK_MS if first == 0 else self.at(first + EDGE_CHORDS)
        hi = self.end_clock if last == len(self.chords) - 1 else self.at(last - EDGE_CHORDS)
        ops = grid_ops(start, self.end_clock)
        short_out = run_cost(grid_play(flat(self.chords[first:last + 1])), ops)
        long_by_frame = {op["frame"]: r for op, r in zip(self.long_ops, self.long_out)}
        compared = [(op["frame"], long_by_frame[op["frame"]]["examined"], r["examined"])
                    for op, r in zip(ops, short_out) if lo <= op["clock_ms"] <= hi]
        self.assertGreater(len(compared), 0)
        for frame, long_count, short_count in compared:
            self.assertIsInstance(long_count, int, f"frame {frame} has no examined count")
            self.assertEqual(long_count, short_count, f"frame {frame}")
        # The frames compared do work, so equal counts are not two zeros.
        self.assertTrue(any(c > 0 for _, c, _ in compared))

    def test_a_frame_before_the_first_press_costs_what_it_costs_in_a_short_schedule(self):
        self.check_neighbourhood(0, 20)

    def test_a_frame_around_press_550_costs_what_it_costs_in_a_short_schedule(self):
        middle = next(g for g, c in enumerate(self.chords)
                      if any(e["seq"] == LS_P2_PRESSES // 2 for e in c))
        self.check_neighbourhood(middle - 10, middle + 10)

    def test_a_frame_around_the_last_press_costs_what_it_costs_in_a_short_schedule(self):
        last = len(self.chords) - 1
        self.check_neighbourhood(last - 20, last)

    def test_every_press_of_the_long_schedule_goes_down_on_its_planned_frame(self):
        events = [e for r in self.long_out for e in r["events"]]
        sent = {e["seq"]: e for e in events if e["kind"] == "sent"}
        self.assertEqual(sorted(sent), list(range(LS_P2_PRESSES)))
        self.assertEqual([e["reason"] for e in events if e["kind"] == "stop"], ["done"])
        for chord in self.chords:
            head = sent[chord[0]["seq"]]
            # Each chord's time is a judge time of the grid, inside its band.
            self.assertEqual(head["predicted_judge_ms"], chord[0]["at_ms"], chord[0])
            self.assertTrue(head["judged_in_band"], chord[0])
            for later in chord[1:]:
                self.assertEqual(sent[later["seq"]]["down_frame"], head["down_frame"] + 1, later)

    def test_a_retime_on_the_long_schedule_keeps_the_queue_in_plan_order(self):
        # Just after chord c's presses are down, a retime removes chords c+1
        # and c+2 and moves chord c+3 to 51.0 ms after chord c+4 (between c+5
        # and c+6). It names no later chord, so each stays as it was.
        c = next(g for g, ch in enumerate(self.chords)
                 if any(e["seq"] == LS_P2_PRESSES // 2 for e in ch))
        moved = 3
        shift = self.at(c + 4) + 51.0 - self.at(c + moved)

        def shifted(e):
            out = {**e, "at_ms": e["at_ms"] + shift,
                   "window_from_ms": e["window_from_ms"] + shift,
                   "window_to_ms": e["window_to_ms"] + shift}
            if "band" in e:
                out["band"] = band(e["band"]["from_ms"] + shift, e["band"]["to_ms"] + shift, True)
            return out

        listed = [shifted(e) for e in self.chords[c + moved]]
        removed = [e["seq"] for e in flat(self.chords[c + 1:c + 3])]
        # Every entry still pending after the retime: the moved chord and
        # the later chords, as they were.
        pending = listed + flat(self.chords[c + 4:])
        before = grid_ops(GRID_FIRST_CLOCK_MS, self.at(c) + GRID_STEP_MS)
        after = grid_ops(self.at(c) + 2 * GRID_STEP_MS, self.end_clock)
        out = run_cost(grid_play(flat(self.chords)),
                       before + [{"op": "retime", "read_after": c, "entries": listed,
                                  "remove": removed}] + after)
        retimed = out[len(before)]
        self.assertEqual(retimed, {"removed": removed, "ignored": []})
        later_writes = [s for r in out[len(before) + 1:] for s in r["write"]]
        self.assertFalse(set(removed) & set(later_writes))
        heads = {e["seq"] for e in pending if e["after_seq"] is None}
        by_plan = sorted((e for e in pending if e["after_seq"] is None),
                         key=lambda e: (e["at_ms"], e["seq"]))
        # The next press out is the earliest by plan, chord c+4, not the
        # first listed; every head after goes down in plan order.
        self.assertEqual(later_writes[0], self.chords[c + 4][0]["seq"])
        self.assertEqual([s for s in later_writes if s in heads], [e["seq"] for e in by_plan])
        sent = {e["seq"]: e for r in out for e in r.get("events", []) if e["kind"] == "sent"}
        for e in pending:
            if e["after_seq"] is None:
                self.assertEqual(sent[e["seq"]]["predicted_judge_ms"], e["at_ms"], e)


# The play message of run 2 of 2026-11-26's pad timing runs, as
# frame_dry_run.play_message builds it from that run's schedule
# (hydra-data/ch-mcp-runs/2026-11-26/pad-timing/schedule-cut.json), gzipped.
REAL_PLAY_GZ = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "2026-11-26-pad-timing",
                            "play-schedule-cut.json.gz")


def real_play():
    import gzip
    with gzip.open(REAL_PLAY_GZ, "rt", encoding="utf-8") as f:
        return json.load(f)


# The queue driver: as DRIVER, but a step prints only the seqs it wrote, a
# retime prints its reply and how many slots it looked at, and a "check" op
# prints the pending queues twice: as the scheduler holds them, and as
# queue() builds them from scratch from the same slots. Each queue is given
# by seq, the heads as [seq, at_ms] in their order, `followers` says which
# slots name each head (as the scheduler holds it, and as the slots say), and
# `live` says whether every slot the queues hold is the one `slots` holds for
# its seq. A retime's `walks` counts the times it iterates a Map of 100 or
# more entries, which is how a walk of every slot shows, whatever it does with
# each slot and however it copies them.
QUEUE_DRIVER = """
import { readFileSync } from "node:fs";
const { PressSchedule } = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
const out = [];
const seqs = (it) => [...it].map((s) => s.entry.seq).sort((a, b) => a - b);
function followersOf(slots) {
    const by = new Map();
    for (const s of slots.values()) {
        const h = s.entry.after_seq;
        if (h !== null) {
            by.set(h, [...(by.get(h) ?? []), s.entry.seq]);
        }
    }
    return held(by);
}
function held(map) {
    return [...map].sort((a, b) => a[0] - b[0]).map(([h, l]) => [h, [...l].sort((a, b) => a - b)]);
}
let walks = 0;
for (const name of ["values", "entries", "keys", "forEach", Symbol.iterator]) {
    const orig = Map.prototype[name];
    Map.prototype[name] = function (...a) {
        if (this.size >= 100) {
            walks += 1;
        }
        return orig.apply(this, a);
    };
}
function snap(sched, followers) {
    const heads = sched.heads.slice(sched.headsFrom).filter((s) => s.state === "pending");
    const held = [...heads, ...sched.planHeads, ...sched.fallback, ...sched.ready,
                  ...[...sched.waiting.values()].flat()];
    return {
        heads: heads.map((s) => [s.entry.seq, s.entry.at_ms]),
        plan_heads: sched.planHeads.map((s) => s.entry.seq),
        fallback: seqs(sched.fallback),
        waiting: [...sched.waiting].sort((a, b) => a[0] - b[0]).map(([h, l]) => [h, seqs(l)]),
        ready: seqs(sched.ready),
        followers,
        open: sched.open,
        live: held.every((s) => sched.slots.get(s.entry.seq) === s),
    };
}
function rebuilt(sched) {
    const twin = Object.create(Object.getPrototypeOf(sched));
    twin.slots = sched.slots;
    twin.startWall = sched.startWall;
    twin.queue();
    return snap(twin, followersOf(sched.slots));
}
try {
    const sched = new PressSchedule(c.play, () => 0);
    for (const op of c.ops) {
        if (op.op === "step") {
            out.push(sched.step(op.frame, op.clock_ms, op.wall_ms).write.map((w) => w.seq));
        } else if (op.op === "retime") {
            walks = 0;
            try {
                out.push({ reply: sched.retime(op.read_after, op.entries, op.remove),
                           examined: sched.retimeExamined ?? null, walks });
            } catch (e) {
                out.push({ refused: e.message });
            }
        } else if (op.op === "check") {
            out.push({ now: snap(sched, held(sched.followers)), rebuilt: rebuilt(sched),
                       reads: [...sched.retimedReads].sort((a, b) => a - b) });
        }
    }
} catch (e) {
    out.push({ error: e.message });
}
process.stdout.write(JSON.stringify(out));
"""

# The queue cases' frames: an even clock step from two start leads before the
# first entry, as frame_dry_run.start_clock_ms starts, so no entry is skipped.
QUEUE_STEP_MS = 4.0
# A long frame list is one Node run; it gets more time than one short case.
QUEUE_NODE_CAP_S = 120


def run_queue(play_msg, ops):
    driver = QUEUE_DRIVER % {"url": json.dumps(pathlib.Path(SCHEDULER).as_uri())}
    done = subprocess.run(
        [NODE, "--input-type=module", "-e", driver],
        input=json.dumps({"play": play_msg, "ops": ops}), capture_output=True,
        text=True, timeout=QUEUE_NODE_CAP_S, check=False)
    if done.returncode != 0:
        raise AssertionError(f"node exited {done.returncode}: {done.stderr}")
    out = json.loads(done.stdout)
    if out and "error" in out[-1]:
        raise AssertionError(f"the scheduler threw: {out[-1]['error']}")
    return out


def shifted(e, d_ms):
    """Entry `e` with every time it holds moved by d_ms."""
    out = {**e, "at_ms": e["at_ms"] + d_ms}
    for key in ("window_from_ms", "window_to_ms", "no_frame_aim_ms"):
        if out.get(key) is not None:
            out[key] = out[key] + d_ms
    if out.get("band") is not None:
        out["band"] = {**out["band"], "from_ms": out["band"]["from_ms"] + d_ms,
                       "to_ms": out["band"]["to_ms"] + d_ms}
    return out


class QueueFrames:
    """Even frames from the first entry's start clock, numbered on, so a case
    asks for the frames up to a clock."""

    def __init__(self, play_msg):
        self.clock = min(e["at_ms"] for e in play_msg["entries"]) - 2 * play_msg["start_lead_ms"]
        self.frame = 10
        self.wall = 5000.0

    def until(self, clock_ms):
        ops = []
        while self.clock < clock_ms:
            ops.append(step(self.frame, self.clock, self.wall))
            self.frame += 1
            self.clock += QUEUE_STEP_MS
            self.wall += QUEUE_STEP_MS
        return ops


def retime_op(read_after, entries, remove):
    return {"op": "retime", "read_after": read_after, "entries": entries, "remove": remove}


CHECK = {"op": "check"}


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class RetimeCostTest(unittest.TestCase):
    """A retime's work follows what it names, not the schedule's length, and
    leaves the pending queues as a rebuild from the same slots would."""

    @classmethod
    def setUpClass(cls):
        cls.play = real_play()
        cls.entries = cls.play["entries"]
        cls.by_seq = {e["seq"]: e for e in cls.entries}
        cls.later = [e for e in cls.entries if e["after_seq"] is not None]
        cls.followed = {e["after_seq"] for e in cls.later}

    def plain_head(self, after_ms):
        """The first head after `after_ms` that no later group follows."""
        return next(e for e in self.entries if e["at_ms"] > after_ms and e["after_seq"] is None
                    and e["seq"] not in self.followed)

    def later_after(self, after_ms):
        """The first later group after `after_ms`."""
        return next(e for e in self.later if e["at_ms"] > after_ms)

    def check_matches_rebuild(self, result, where):
        self.assertTrue(result["now"]["live"], where)
        self.assertEqual(result["now"], result["rebuilt"], where)

    def test_a_retime_naming_one_entry_looks_at_as_many_slots_on_a_tenth_of_the_schedule(self):
        # The same retime, moving the play's first later group 1 ms, on the
        # whole play and on its first tenth. Later groups follow a head
        # listed before them, so the tenth holds every head it needs. It
        # fails if a retime looks at slots it does not name.
        tenth = dict(self.play, entries=self.entries[:len(self.entries) // 10])
        moved = self.later[0]
        self.assertIn(moved, tenth["entries"])
        counts = []
        for play_msg in (self.play, tenth):
            frames = QueueFrames(play_msg)
            ops = frames.until(frames.clock + 5 * QUEUE_STEP_MS)
            out = run_queue(play_msg, ops + [retime_op(0, [shifted(moved, 1.0)], [])])
            self.assertEqual(out[-1]["reply"], {"removed": [], "ignored": []})
            counts.append(out[-1]["examined"])
            # The scheduler's own count could miss a walk it forgot to count;
            # this one sees every iteration of a big Map.
            self.assertEqual(out[-1]["walks"], 0)
        self.assertIsInstance(counts[0], int)
        self.assertGreater(counts[0], 0)
        self.assertEqual(counts[0], counts[1])

    def test_after_each_retime_the_pending_queues_are_what_a_rebuild_makes(self):
        # Four retimes on the real play, with frames between: one before the
        # first frame, while the heads by plan are kept, then three as play
        # goes on. Between them they move heads past many others both ways,
        # remove heads, later groups and a head with its later group, name
        # entries already fired, and add a head and a later group the play
        # never held. It fails if a replaced head is left at its old place,
        # or any queue is left out of step with the slots.
        frames = QueueFrames(self.play)
        top = max(self.by_seq)
        first = self.later_after(0.0)
        r0 = [shifted(self.plain_head(300.0), 40.0), shifted(self.by_seq[first["after_seq"]], 2.0),
              shifted(first, 2.0)]
        r0_remove = [self.plain_head(400.0)["seq"]]
        ops = [CHECK, retime_op(0, r0, r0_remove), CHECK] + frames.until(1500.0) + [CHECK]
        fired = self.entries[10]["seq"], self.entries[11]["seq"]
        second = self.later_after(1500.0)
        third = self.later_after(second["at_ms"])
        r1 = [shifted(self.plain_head(2200.0), -150.0), shifted(second, 1.0),
              self.by_seq[fired[0]]]
        r1_remove = [third["seq"], fired[1]]
        ops += [retime_op(1, r1, r1_remove), CHECK] + frames.until(2600.0) + [CHECK]
        fourth = self.later_after(third["at_ms"])
        fifth = self.later_after(fourth["at_ms"])
        added_head = shifted(self.plain_head(3000.0), 7.0)
        added_head["seq"] = top + 1
        added_later = dict(shifted(fifth, 1.0), seq=top + 2)
        # A later group moved to follow another head: the head it followed no
        # longer lists it, the new head does.
        sixth = next(e for e in self.later if e["at_ms"] > fifth["at_ms"]
                     and e["after_seq"] not in (fourth["after_seq"], fourth["seq"], fifth["after_seq"]))
        r2 = [added_head, added_later, dict(shifted(sixth, 1.0), after_seq=added_head["seq"])]
        r2_remove = [fourth["after_seq"], fourth["seq"]]
        ops += [retime_op(2, r2, r2_remove), CHECK] + frames.until(fifth["at_ms"] + 300.0) + [CHECK]
        out = run_queue(self.play, ops)
        retimes = [r for r in out if isinstance(r, dict) and ("reply" in r or "refused" in r)]
        self.assertEqual([r.get("reply") for r in retimes], [
            {"removed": r0_remove, "ignored": []},
            {"removed": [third["seq"]], "ignored": [fired[1], fired[0]]},
            {"removed": r2_remove, "ignored": []},
        ])
        checks = [r for r in out if isinstance(r, dict) and "now" in r]
        self.assertEqual(len(checks), 7)
        for k, c in enumerate(checks):
            self.check_matches_rebuild(c, f"check {k}")
        # The moved heads are in the queue at their new time, not their old.
        after_r0 = dict(map(tuple, checks[1]["now"]["heads"]))
        self.assertEqual(after_r0[r0[0]["seq"]], r0[0]["at_ms"])
        self.assertNotIn(r0_remove[0], after_r0)
        after_r1 = dict(map(tuple, checks[3]["now"]["heads"]))
        self.assertEqual(after_r1[r1[0]["seq"]], r1[0]["at_ms"])
        # The cases the checks compare are not empty queues.
        self.assertTrue(all(c["now"]["heads"] for c in checks))
        self.assertTrue(any(c["now"]["waiting"] for c in checks))
        self.assertTrue(all(c["now"]["followers"] for c in checks))
        # The moved later group is listed under its new head only.
        self.assertIn(sixth["seq"], dict(map(tuple, checks[5]["now"]["followers"]))[added_head["seq"]])
        self.assertNotIn(sixth["seq"], dict(map(tuple, checks[5]["now"]["followers"])).get(sixth["after_seq"], []))
        # The added later group waits on its head until that head goes down.
        self.assertIn([fifth["after_seq"], sorted([fifth["seq"], top + 2])], checks[5]["now"]["waiting"])

    def test_a_refused_retime_leaves_every_queue_as_it_was(self):
        # After some frames, a retime that removes a head a pending later
        # group follows, and one that moves a head and lists an entry whose
        # head the schedule does not hold. Each is refused, and every queue,
        # the open count and the reads retimed are as before. It fails if a
        # refused retime applies any part of itself.
        frames = QueueFrames(self.play)
        lone = self.later_after(1500.0)
        missing = max(self.by_seq) + 100
        stray = dict(shifted(lone, 1.0), after_seq=missing)
        ops = frames.until(1500.0) + [
            CHECK,
            retime_op(5, [shifted(self.plain_head(1700.0), 30.0)], [lone["after_seq"]]),
            CHECK,
            retime_op(6, [shifted(self.plain_head(1800.0), -60.0), stray], [self.plain_head(1900.0)["seq"]]),
            CHECK,
        ]
        out = run_queue(self.play, ops)
        before, first, middle, second, after = out[-5:]
        self.assertIn(f"follows seq {lone['after_seq']}", first["refused"])
        self.assertIn(f"follows seq {missing}", second["refused"])
        self.assertEqual(middle, before)
        self.assertEqual(after, before)
        self.check_matches_rebuild(after, "after the refusals")


if __name__ == "__main__":
    unittest.main()
