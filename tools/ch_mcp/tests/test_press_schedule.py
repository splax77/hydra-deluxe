"""Tests for agent/press_schedule.ts, the press scheduler. The in-game press
timing plan's task IG1 gave its first tests; the plan is
docs/superpowers/plans/2026-11-12-in-game-press-timing.md (removed; git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md).
Each step op is one pad read, and its clock is the time a press sent on it
is judged at. The pick (the first read at or past the target) is tested in
PadReadPickTest and FramePickTest; the scheduler's header is the contract
they test.

No game and no Frida. Plain Node runs press_schedule.ts (Node erases its type
annotations), as test_launch_core.py runs launch_core.ts: each case is a
list of steps and stops sent to a small driver on stdin, and the
driver prints what the scheduler returned for each. The score it reads is
whatever the case's latest step says. The tests skip, naming the reason, when
`node` is not on PATH.

Every clock in these cases is a whole number of steps of 3.0, 0.75, 6.0 or
another value a double holds exactly, so a read equal to an edge is equal,
not off by a rounding.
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
        } else if (op.op === "stop") {
            out.push(sched.stop(op.wall_ms));
        } else {
            out.push({ unknown: op.op, has_method: typeof sched[op.op] === "function" });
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


def entry(seq, at_ms, pad=SNARE, *, index=None, band=None, window=None, after_seq=None):
    """One schedule entry. Its chord index is its seq unless given; `at_ms`
    None is an entry with no aim. A `band` or `window` (a (front, back) pair)
    is carried as kit_tools.play_entry carries them; the scheduler reads the
    band and not the window."""
    e = {
        "seq": seq,
        "index": seq if index is None else index,
        "at_ms": at_ms,
        "elements": [{"id": pad, "value": True}],
        "after_seq": after_seq,
    }
    if band is not None:
        e["band"] = band
    if window is not None:
        e["window_from_ms"], e["window_to_ms"] = window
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
    """Every press event of a run, in order: every event but the skip, the
    stop and the past-band reports."""
    return [e for r in out for e in r.get("events", [])
            if e["kind"] not in ("skipped", "stop", "past_band")]


def past_band_events(out):
    return [e for r in out for e in r.get("events", []) if e["kind"] == "past_band"]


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
SLOW_STRETCH_CSV = os.path.join(_HERE, "..", "..", "..", "testdata", "ch_runs",
                                "2026-11-26-pad-timing-run3-56000-56320", "frame_clock-1.csv")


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
    read at or past its target, and reports that read's clock as its judged
    time. Here every band starts at or before its aim, so the aim decides;
    BandRuleTest has the cases where the band does."""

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

    def test_a_press_whose_band_and_window_no_read_lands_in_goes_late_and_is_named(self):
        # 10.0 ms reads from 1000.0: the band 1003.0 to 1006.0 and the window
        # 1002.0 to 1008.0 lie between the reads 1000.0 and 1010.0, so no read
        # lands in either. The press still goes down on 1010.0, the first read
        # at or past its aim 1004.0 (answer 2 of the band plan: press late),
        # and a past_band event on that read names it, its band and the clock.
        ops = ticks(1000.0, 10.0, 6)
        e = entry(1, 1004.0, band=band(1003.0, 1006.0), window=(1002.0, 1008.0))
        out = run(play([e], start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(written(out[0]), [])
        self.assertEqual(down_clock(out, ops, 1), 1010.0)
        events = [ev for r in out for ev in r["events"]]
        self.assertEqual([ev["kind"] for ev in events], ["skipped", "past_band", "sent", "stop"])
        self.assertEqual(past_band_events(out), [
            {"kind": "past_band", "seq": 1, "index": 1, "band": e["band"], "clock_ms": 1010.0}])
        self.assertEqual(past_band_events([out[down_op(out, 1)]]), past_band_events(out))
        self.assertEqual(press_event(out, 1)["judged_ms"], 1010.0)
        for ev in events:
            for gone in ("no_frame_in_band", "judged_in_band", "agent_note"):
                self.assertNotIn(gone, ev)

    def test_on_run_threes_slow_stretch_a_press_between_two_reads_goes_on_the_later_one(self):
        # Each press's band and window lie strictly between two logged reads,
        # so no read lands in them; each is still sent, on the first read at
        # or past its aim, and named past its band.
        rows = slow_stretch()
        ops = reads_at(rows)
        entries = []
        for n, k in enumerate(range(10, len(rows) - 10, 7)):
            a, b = rows[k][1], rows[k + 1][1]
            lo, hi = a + 0.2 * (b - a), a + 0.4 * (b - a)
            entries.append(entry(n + 1, lo, SNARE if n % 2 else TOM, band=band(lo, hi),
                                 window=(lo, hi)))
        out = run(play(entries, start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(sorted(e["kind"] for e in press_events(out)), ["sent"] * len(entries))
        self.assert_first_read_at_or_past(out, ops, entries)
        self.assertEqual(sorted(e["seq"] for e in past_band_events(out)),
                         [e["seq"] for e in entries])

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
    """The pick's edges: each press goes down on the first pad read at or past
    its at_ms, whatever its band and window say (the contract in
    press_schedule.ts's header, "Which pad read a press goes down on")."""

    def fire_clock(self, step_ms, target_ms):
        """The clock a plain entry at `target_ms` goes down on when reads come
        `step_ms` apart from 960.0, and its event."""
        ops = ticks(960.0, step_ms, int(60.0 / step_ms))
        out = run(play([entry(1, target_ms, window=(900.0, 1100.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        i = down_op(out, 1)
        self.assertIsNotNone(i)
        return ops[i]["clock_ms"], press_event(out, 1)

    def test_a_plain_entry_fires_on_the_first_read_at_or_past_its_target(self):
        # At 3.0 ms reads, 999.0 is before 1000.0 and 1002.0 is the first
        # read past it.
        clock, ev = self.fire_clock(3.0, 1000.0)
        self.assertEqual((clock, ev["judged_ms"]), (1002.0, 1002.0))
        # At 0.75 ms reads, 999.75 is before it and 1000.5 the first past.
        clock, ev = self.fire_clock(0.75, 1000.0)
        self.assertEqual((clock, ev["judged_ms"]), (1000.5, 1000.5))
        # A read exactly on the target takes it.
        clock, ev = self.fire_clock(3.0, 999.0)
        self.assertEqual((clock, ev["judged_ms"]), (999.0, 999.0))

    def test_a_plain_entry_with_a_step_wider_than_its_window_is_still_sent(self):
        # 6.0 ms reads from 961.0 come at 997.0 and then 1003.0: the window
        # 998.0 to 1002.0 gets no read, and the entry goes down on 1003.0,
        # the first read at or past its aim 1000.0.
        ops = ticks(961.0, 6.0, 8)
        out = run(play([entry(1, 1000.0, window=(998.0, 1002.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 1003.0)
        ev = press_event(out, 1)
        self.assertEqual((ev["kind"], ev["judged_ms"]), ("sent", 1003.0))

    def test_a_probe_entry_with_no_band_fires_on_the_first_read_at_or_past_its_target(self):
        # Reads 999.0 and 1002.0: 1002.0 is the first past 1000.6.
        ops = ticks(960.0, 3.0, 20)
        out = run(play([entry(1, 1000.6)], start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 1002.0)
        self.assertEqual(press_event(out, 1)["judged_ms"], 1002.0)
        # With no window there is no edge to drop it at: a read long past
        # the target still takes it.
        ops = ticks(960.0, 3.0, 10) + [step(20, 1500.0, 5030.0), step(21, 1503.0, 5033.0)]
        out = run(play([entry(1, 1000.6)], start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 1500.0)

    def test_a_head_and_its_later_group_go_past_their_windows_back_edge(self):
        # A head: 3.0 ms reads to 984.0, before its target 995.0, then one
        # long frame to 1003.0, past the window's back edge 1000.0. It goes
        # down on 1003.0.
        ops = ticks(960.0, 3.0, 9) + [step(19, 1003.0, 5027.0), step(20, 1006.0, 5030.0)]
        out = run(play([entry(1, 995.0, window=(990.0, 1000.0))], start_lead_ms=1.0), ops,
                  stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 1003.0)
        # A later group: its head goes down on 999.0; the next read, 1002.0,
        # is past 1000.0, and the group goes down there.
        ops = ticks(960.0, 3.0, 16)
        out = run(play([entry(1, 999.0, SNARE, window=(990.0, 1000.0)),
                        entry(2, 999.0, KICK, index=1, window=(990.0, 1000.0), after_seq=1)],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 999.0)
        self.assertEqual(down_clock(out, ops, 2), 1002.0)

    def test_two_presses_due_on_one_read_go_in_chart_order_and_a_later_group_one_read_after(self):
        # Both heads are due on the read at 1002.0 (aims 1000.5 and 1000.0),
        # on one pad, GetButtonDown path: chord 1, the earlier in the chart,
        # takes the read though its aim is later, and chord 2 waits for the
        # pad. The kick group after chord 2's head goes on the read after
        # that head's down read, with its pad free.
        ops = ticks(996.0, 3.0, 10)
        out = run(play([entry(1, 1000.5, SNARE), entry(2, 1000.0, SNARE),
                        entry(3, 1000.0, KICK, index=2, after_seq=2)],
                       start_lead_ms=1.0), ops, stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), 1002.0)
        self.assertEqual(down_clock(out, ops, 2), 1005.0)
        self.assertEqual(down_op(out, 3), down_op(out, 2) + 1)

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

    def test_the_first_read_past_the_target_takes_it_with_no_reads_to_warm_up(self):
        # Nothing is measured before a press may go: the second read of the
        # play, the first at or past 1000.5, takes it.
        out = run(play([entry(1, 1000.5)], start_lead_ms=0.0),
                  [step(10, 1000.0, 5000.0), step(11, 1003.0, 5003.0),
                   step(12, 1006.0, 5006.0)], stop_after=True)
        self.assertEqual([written(r) for r in out[:3]], [[], [1], []])

    def test_every_press_event_has_no_step_or_prediction_and_a_sent_one_its_reads_clock(self):
        ops = ticks(960.0, 3.0, 30)
        out = run(play([entry(1, 1000.0, SNARE, window=(900.0, 1100.0)),
                        entry(2, 1000.0, KICK, window=(900.0, 1100.0), after_seq=1),
                        entry(3, 1001.0, TOM, window=(990.0, 1001.0))],
                       start_lead_ms=1.0), ops + [step(40, 2000.0, 5090.0)])
        events = press_events(out)
        self.assertEqual(sorted(e["kind"] for e in events), ["sent", "sent", "sent"])
        for e in events:
            with self.subTest(seq=e["seq"]):
                self.assertIsNone(e["step_ms"])
                self.assertIsNone(e["predicted_judge_ms"])
                self.assertEqual(e["judged_ms"], down_clock(out, ops, e["seq"]))

    def test_an_entry_with_a_retired_key_is_refused(self):
        for key in ("last_send_ms", "after_ms", "no_frame_aim_ms", "end_read_after"):
            e = {**entry(1, 1000.0), key: 1000.0}
            out = run_raw(play([e]), [])
            self.assertIn(f'gives "{key}"', out[-1]["error"])


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class BandRuleTest(unittest.TestCase):
    """Task T3 of docs/plans/2026-11-27-press-schedule-bands.md: an entry goes
    down on the first pad read inside its band, at or past its aim when it
    has one, and after its order allows."""

    def down_at(self, entries, ops, **numbers):
        out = run(play(entries, start_lead_ms=1.0, **numbers), ops, stop_after=True)
        return out, {e["seq"]: down_clock(out, ops, e["seq"]) for e in entries}

    def test_an_aimed_gem_goes_on_the_first_read_at_or_past_its_aim_inside_its_band(self):
        # 1.0 ms reads from 990.0; the band opens at 995.0, the aim is 1000.5.
        # The reads 995.0 to 1000.0 are inside the band and before the aim,
        # and send nothing; 1001.0 sends it.
        ops = ticks(990.0, 1.0, 30)
        out, got = self.down_at([entry(1, 1000.5, band=band(995.0, 1010.0))], ops)
        self.assertEqual(got[1], 1001.0)
        self.assertEqual(down_op(out, 1), [op["clock_ms"] for op in ops].index(1001.0))
        self.assertEqual(past_band_events(out), [])

    def test_a_gem_with_no_aim_goes_on_the_first_read_inside_its_band(self):
        ops = ticks(990.0, 1.0, 30)
        # A front between two reads: the read after it.
        self.assertEqual(self.down_at([entry(1, None, band=band(1000.5, 1010.0))], ops)[1][1],
                         1001.0)
        # A front on a read is inside the band.
        self.assertEqual(self.down_at([entry(1, None, band=band(1001.0, 1010.0))], ops)[1][1],
                         1001.0)
        # A strict front on a read is not: the read after it.
        self.assertEqual(
            self.down_at([entry(1, None, band=band(1001.0, 1010.0, True))], ops)[1][1], 1002.0)

    def test_an_aim_before_a_strict_front_waits_for_the_first_read_past_the_front(self):
        # A squeeze-out's late gem: its aim is its band's strict front.
        ops = ticks(990.0, 1.0, 30)
        got = self.down_at([entry(1, 1001.0, band=band(1001.0, 1010.0, True))], ops)[1]
        self.assertEqual(got[1], 1002.0)

    def test_an_entry_with_no_aim_and_no_band_is_refused(self):
        out = run_raw(play([entry(1, None)]), ticks(990.0, 1.0, 3))
        self.assertIn('no "at_ms" and no "band"', out[-1]["error"])

    def pad_wait(self, path, pad):
        # Chord 1 on `pad` aims at 1005.0. Chord 2 on the same pad has no aim
        # and a band open from 997.0, past the start lead after the first
        # read, so only its pad order holds it back.
        ops = ticks(995.0, 1.0, 30)
        entries = [entry(1, 1005.0, pad, band=band(997.0,1020.0)),
                   entry(2, None, pad, band=band(997.0,1020.0))]
        return self.down_at(entries, ops, pad_path=path)[1]

    def test_a_gem_waits_for_the_earlier_gem_on_its_pad_by_the_pad_paths_rule(self):
        self.assertEqual(self.pad_wait(PAD_DOWN, SNARE), {1: 1005.0, 2: 1006.0})
        self.assertEqual(self.pad_wait(PAD_HELD, SNARE), {1: 1005.0, 2: 1007.0})
        for path in (PAD_DOWN, PAD_HELD):
            with self.subTest(path=path):
                self.assertEqual(self.pad_wait(path, KICK), {1: 1005.0, 2: 1006.0})

    def test_a_gem_on_another_pad_does_not_wait(self):
        ops = ticks(995.0, 1.0, 30)
        got = self.down_at([entry(1, 1005.0, SNARE, band=band(997.0,1020.0)),
                            entry(2, None, TOM, band=band(997.0,1020.0))], ops)[1]
        self.assertEqual(got, {1: 1005.0, 2: 997.0})

    def test_the_activating_gem_goes_before_the_chords_other_gems(self):
        # The chord's other gems have no aim and a band open long before the
        # activating gem's aim; they still go on the read after it.
        ops = ticks(995.0, 1.0, 30)
        got = self.down_at([entry(1, 1005.0, SNARE, index=7, band=band(997.0,1020.0)),
                            entry(2, None, TOM, index=7, band=band(997.0,1020.0),
                                  after_seq=1)], ops)[1]
        self.assertEqual(got, {1: 1005.0, 2: 1006.0})

    def test_a_long_frame_that_skips_a_whole_band_presses_late_and_names_it(self):
        # The longest step of run 3's slow stretch; the band lies strictly
        # inside it, so the first read inside or past it is the read after.
        rows = slow_stretch()
        k = max(range(len(rows) - 1), key=lambda i: rows[i + 1][1] - rows[i][1])
        a, b = rows[k][1], rows[k + 1][1]
        self.assertGreater(k, 0)
        gem = entry(1, None, band=band(a + 0.25 * (b - a), a + 0.5 * (b - a)))
        ops = reads_at(rows)
        out = run(play([gem], start_lead_ms=0.0), ops, stop_after=True)
        self.assertEqual(down_clock(out, ops, 1), b)
        self.assertEqual(press_event(out, 1)["kind"], "sent")
        self.assertEqual(past_band_events(out), [
            {"kind": "past_band", "seq": 1, "index": 1, "band": gem["band"], "clock_ms": b}])

    def test_each_read_decides_from_its_own_clock_and_no_later_one(self):
        # The same first reads, followed by two different futures: every
        # step up to the fork returns the same thing in both runs, so no step
        # depended on a clock it was not handed.
        entries = [entry(1, 1003.0, SNARE, band=band(997.0,1010.0)),
                   entry(2, None, SNARE, band=band(997.0,1010.0)),
                   entry(3, None, TOM, index=1, band=band(1000.5, 1004.0), after_seq=1)]
        shared = ticks(995.0, 1.0, 10)
        futures = (ticks(1005.0, 1.0, 10, first_frame=20, wall0=5030.0),
                   [step(20, 1400.0, 5030.0), step(21, 1401.0, 5033.0)])
        outs = [run(play(entries, start_lead_ms=1.0), shared + f) for f in futures]
        self.assertEqual(outs[0][:len(shared)], outs[1][:len(shared)])
        self.assertTrue(any(written(r) for r in outs[0][:len(shared)]))


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class PressScheduleTest(unittest.TestCase):
    """Holds, skips and stops, from the in-game timing plan."""

    def test_a_press_goes_up_on_the_read_after_its_down(self):
        # Each step is one real reading of the game's wall time, song clock and
        # score, in order, from the Star Power watch of a real run (see
        # SCORE_WINDOW_CSV). The game scored chord 144 there, so the score
        # moves twice inside these seven readings. The entry aims at the
        # third reading's clock; the start lead is shorter than the gap from
        # the first reading, so the entry is not skipped at load.
        walls, clocks, scores = score_window()
        out = run(play([entry(1, clocks[2])], start_lead_ms=1.0), [
            step(10 + k, clocks[k], walls[k], score=scores[k]) for k in range(len(walls))
        ])
        self.assertEqual(written(out[2]), [1])
        self.assertEqual([released(r) for r in out], [[], [], [], [1], [], [], []])
        # The score after is read on the first reading at least the score
        # delay after the press went up.
        delay = play([])["score_delay_ms"]
        k = next(k for k in range(len(walls)) if walls[k] >= walls[3] + delay)
        self.assertTrue(all(out[j]["events"] == [] for j in range(3, k)))
        ev = out[k]["events"][0]
        self.assertEqual({key: ev[key] for key in ("kind", "seq", "index", "clock_ms_at_press",
                                                   "down_frame", "up_frame", "down_ms", "up_ms",
                                                   "score_before", "score_after",
                                                   "frame_gap_ms")}, {
            "kind": "sent", "seq": 1, "index": 1, "clock_ms_at_press": clocks[2],
            "down_frame": 12, "up_frame": 13, "down_ms": walls[2], "up_ms": walls[3],
            "score_before": scores[2], "score_after": scores[k],
            "frame_gap_ms": walls[2] - walls[1]})
        # Its judge time is the clock of the read it went down on (IN-114).
        self.assertEqual(ev["judged_ms"], clocks[2])

    def test_each_press_goes_up_on_the_read_after_its_down_and_the_pad_goes_again(self):
        out = run(play([entry(1, 1006.0, SNARE), entry(2, 1009.0, SNARE)], start_lead_ms=1.0), [
            step(9, 994.0, 4997.0),
            step(10, 997.0, 5000.0),
            step(11, 1000.0, 5003.0),
            step(12, 1003.0, 5006.0),
            step(13, 1006.0, 5009.0),
            step(14, 1009.0, 5012.0),
        ])
        self.assertEqual([written(r) for r in out], [[], [], [], [], [1], [2]])
        self.assertEqual([released(r) for r in out], [[], [], [], [], [], [1]])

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

    def test_a_head_past_its_window_sends_its_later_group_on_the_read_after(self):
        # One long frame takes the clock from 800.0 to 1500.0, past both
        # windows. The head goes down there, and its later group on the read
        # after.
        out = run(play([entry(1, 1000.0, SNARE, window=(990.0, 1010.0)),
                        entry(2, 1000.0, KICK, index=1, window=(990.0, 1010.0), after_seq=1)]), [
            step(9, 797.0, 4997.0),
            step(10, 800.0, 5000.0),
            step(11, 1500.0, 5900.0),
            step(12, 1503.0, 5903.0),
        ], stop_after=True)
        self.assertEqual(written(out[2]), [1])
        self.assertEqual(written(out[3]), [2])

    def test_the_old_retime_message_is_refused_as_unknown_and_changes_no_press(self):
        # The scheduler has no retime: the driver finds no such method and
        # answers the op as unknown, as kit.ts's dispatch answers a message
        # type it lacks. Entry 2 still goes down on 1105.0, its planned aim,
        # not the 1156.0 the old message names.
        ops = [step(9, 994.0, 4997.0), step(10, 997.0, 5000.0), step(11, 1000.0, 5003.0)]
        later = ticks(1003.0, 3.0, 70, first_frame=12, wall0=5006.0)
        out = run(play([entry(1, 1000.0, SNARE), entry(2, 1105.0, TOM)], start_lead_ms=1.0),
                  ops + [{"op": "retime", "read_after": 9,
                          "entries": [entry(2, 1156.0, TOM)], "remove": []}] + later,
                  stop_after=True)
        self.assertEqual(out[3], {"unknown": "retime", "has_method": False})
        self.assertEqual(press_event(out, 1)["judged_ms"], 1000.0)
        self.assertEqual(press_event(out, 2)["judged_ms"], 1105.0)

    # The four stops: each lifts every pad down and reports its reason.

    def held_two(self):
        """The first three reads of the stop cases: two pads go down on the
        read of frame 12, judged at 1003.0, and are down until the next read."""
        return play([entry(1, 1003.0, SNARE), entry(2, 1003.0, TOM),
                     entry(3, 1500.0, KICK)], stall_ms=100.0,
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
        # the next read, at wall 5107, stops.
        msg, ops = self.held_two()
        out = run(msg, ops + [step(13, 1003.0, 5107.0)])
        self.check_stop(out[3], "frozen", 13, 1003.0, 5107.0)

    def test_stop_play_releases_every_pad_and_reports_stopped(self):
        msg, ops = self.held_two()
        out = run(msg, ops + [{"op": "stop", "wall_ms": 5007.5}, step(13, 1006.0, 5009.0)])
        self.check_stop(out[3], "stopped", None, 1003.0, 5007.5)
        self.assertEqual(out[4], {"write": [], "release": [], "events": []})

    def test_the_cap_releases_every_pad_and_reports_cap(self):
        # The cap is 1000 ms of wall time from the first frame at 5000.
        msg, ops = self.held_two()
        out = run(msg, ops + [step(13, 1006.0, 6000.0)])
        self.check_stop(out[3], "cap", 13, 1006.0, 6000.0)

    def test_a_900_ms_frame_gap_sends_exactly_the_entries_whose_aim_it_passed(self):
        # Ten 3.0 ms frames to clock 987.0, then one of 900.0 ms to 1887.0:
        # the aims of entries 1 and 2 are past, those of 3 to 5 are not.
        ops = ticks(960.0, 3.0, 10) + [step(20, 1887.0, 5927.0)]
        out = run(play([entry(1, 1000.0, SNARE, window=(990.0, 1010.0)),
                        entry(2, 1500.0, TOM, window=(1490.0, 1510.0)),
                        entry(3, 1900.0, KICK, window=(1880.0, 1920.0)),
                        entry(4, 1950.0, CYMBAL, window=(1890.0, 2010.0)),
                        entry(5, 2500.0, SNARE)], start_lead_ms=1.0), ops)
        self.assertEqual(written(out[10]), [1, 2])
        self.assertEqual(press_events(out), [])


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
    """A play that starts while the song is held still: nothing goes down on
    a held read, and the hold is no stall."""

    def test_a_held_song_sends_nothing_until_a_read_reaches_the_target(self):
        held = 20
        ops = held_then_running(held, 12)
        out = run(play([entry(1, -994.0, window=(-1010.0, -978.0))]), ops, stop_after=True)
        # Nothing is written or reported on any held read, nor on the reads
        # after the release that are before the target.
        before = held + 4
        self.assertEqual(ops[before]["clock_ms"], -994.0)
        self.assertEqual([press_events([r]) for r in out[:before]], [[]] * before)
        self.assertEqual([written(r) for r in out[:before]], [[]] * before)
        ev = press_event(out, 1)
        self.assertEqual((ev["kind"], down_op(out, 1), ev["judged_ms"]), ("sent", before, -994.0))

    def test_entries_due_at_the_release_go_on_the_release_read_itself(self):
        held = 20
        ops = held_then_running(held, 12)
        # Entries 1 and 2 aim before the release clock, so the release read,
        # the first at or past each aim, takes both; entry 2's window passed
        # during the leap, and it is still sent. Entry 3 is due later.
        out = run(play([entry(1, -999.0, SNARE, window=(-1010.0, -995.0)),
                        entry(2, -1500.0, TOM, window=(-1510.0, -1490.0)),
                        entry(3, -990.0, KICK, window=(-1010.0, -970.0))]),
                  ops, stop_after=True)
        release = held
        for seq in (1, 2):
            ev = press_event(out, seq)
            self.assertEqual((ev["kind"], down_op(out, seq), ev["judged_ms"]),
                             ("sent", release, RELEASE_CLOCK_MS), seq)
        self.assertEqual([written(r) for r in out[:release]], [[]] * release)
        three = press_event(out, 3)
        self.assertEqual((three["kind"], three["judged_ms"]), ("sent", -990.0))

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
    """A head whose first read at or past its aim lands on its window's back
    edge, or a step past it, is sent on that read: the scheduler tests no
    window edge."""

    BACK_EDGE_MS = 1000.0
    STEP_MS = 3.0

    def head_after_one_long_frame(self, long_frame_clock_ms):
        # 3.0 ms reads to clock 984.0, all before the target, then one long
        # frame whose clock is the case's.
        ops = ticks(960.0, self.STEP_MS, 9) + [step(19, long_frame_clock_ms, 5027.0)]
        out = run(play([entry(1, self.BACK_EDGE_MS, window=(970.0, self.BACK_EDGE_MS))],
                       start_lead_ms=1.0), ops, stop_after=True)
        return press_event(out, 1)

    def test_a_head_read_on_its_back_edge_or_one_step_past_it_is_sent(self):
        on_edge = self.head_after_one_long_frame(self.BACK_EDGE_MS)
        self.assertEqual((on_edge["kind"], on_edge["judged_ms"]), ("sent", self.BACK_EDGE_MS))
        past = self.head_after_one_long_frame(self.BACK_EDGE_MS + self.STEP_MS)
        self.assertEqual((past["kind"], past["judged_ms"]),
                         ("sent", self.BACK_EDGE_MS + self.STEP_MS))


# The cost driver: as DRIVER, but each step prints only what the cost cases
# read, so a song's worth of frames stays small: the scheduler's examined
# count, the seqs written and the press and stop events, cut to a few keys.
COST_DRIVER = """
import { readFileSync } from "node:fs";
const { PressSchedule } = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
const out = [];
const keys = ["kind", "seq", "down_frame", "clock_ms_at_press", "judged_ms", "reason"];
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
# GRID_FIRST_CLOCK_MS. Every chord's at_ms is a read of that clock, so each
# head has one read exactly at its planned time.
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
            # Each chord's time is a read of the grid.
            self.assertEqual(head["judged_ms"], chord[0]["at_ms"], chord[0])
            for later in chord[1:]:
                self.assertEqual(sent[later["seq"]]["down_frame"], head["down_frame"] + 1, later)


if __name__ == "__main__":
    unittest.main()
