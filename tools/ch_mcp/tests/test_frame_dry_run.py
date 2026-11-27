"""Tests for agent/frame_dry_run.py, the offline dry run of the kit agent's
frame picker (task T5 of the 5000% speed-run plan, acceptance line 1).

Each case cuts the checked-in schedule testdata/ch_runs/efl-prep/schedule.json
down to its first three chords, which the test writes as input, and runs the
script's own message builder and picker driver on it. The tests skip, naming
the reason, when `node` is not on PATH.
"""

from __future__ import annotations

import collections
import csv
import json
import os
import shutil
import sys
import tempfile
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import kit_tools as K  # noqa: E402
from tools.ch_mcp.agent import frame_dry_run as D  # noqa: E402
from tools.ch_probe.experiments import play_chart  # noqa: E402

SOURCE = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "efl-prep", "schedule.json")
# A checked-in schedule with lone presses on one pad; SOURCE presses only the
# kick.
PAD_SOURCE = os.path.join(_REPO_ROOT, "testdata", "replay", "test_pitch_dark_ratio-schedule.json")
NODE = shutil.which("node")
# The cases' frame step: any step far smaller than a press's window will do.
STEP_MS = 3.0


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class FrameDryRunTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        with open(SOURCE, encoding="utf-8") as f:
            doc = json.load(f)
        keep = {c["index"] for c in doc["chords"][:3]}
        doc["chords"] = [c for c in doc["chords"] if c["index"] in keep]
        doc["presses"] = [p for p in doc["presses"] if p["chord"] in keep]
        self.schedule = os.path.join(self.dir, "schedule.json")
        with open(self.schedule, "w", encoding="utf-8") as f:
            json.dump(doc, f)
        self.play = D.play_message(self.schedule, "GetButtonDown")
        self.assertEqual(len(self.play["entries"]), 3)

    def test_a_pad_path_is_required(self):
        with self.assertRaises(ValueError):
            D.play_message(self.schedule, "held")

    def test_three_presses_on_an_even_list_are_all_sent(self):
        t = D.run_frames(self.play, even_step_ms=STEP_MS)
        self.assertEqual((t["sent"], t["dropped"], t["skipped"]), (3, 0, 0))
        self.assertEqual(t["no_frame_in_band_seqs"], [])
        self.assertEqual(t["stop"], "done")

    def test_only_the_first_clock_may_repeat(self):
        # A run's log holds its first clock while the song waits for its
        # release; a clock that stops later is refused.
        start = D.start_clock_ms(self.play)
        end = max(e["window_to_ms"] for e in self.play["entries"]) + 2000.0
        clocks = [start + k * STEP_MS for k in range(int((end - start) / STEP_MS))]
        held = os.path.join(self.dir, "held_first.csv")
        play_chart.write_frame_clock_log(
            held, [(100 + n, c, 0) for n, c in enumerate([start, start, start] + clocks[1:])])
        t = D.run_frames(self.play, csv_path=held)
        self.assertEqual((t["sent"], t["dropped"], t["stop"]), (3, 0, "done"))
        stalled = os.path.join(self.dir, "held_later.csv")
        play_chart.write_frame_clock_log(
            stalled, [(100 + n, c, 0) for n, c in enumerate(clocks[:5] + [clocks[4]] + clocks[5:])])
        with self.assertRaises(RuntimeError):
            D.run_frames(self.play, csv_path=stalled)

    def test_one_frame_longer_than_a_window_across_it_drops_exactly_that_press(self):
        middle = sorted(self.play["entries"], key=lambda e: e["at_ms"])[1]
        front, back = middle["window_from_ms"], middle["window_to_ms"]
        # Even frames from the start clock to well past the last press, with
        # the frames from ten steps before the middle press's window to ten
        # steps after it left out: one frame step spans the whole window.
        start = D.start_clock_ms(self.play)
        end = max(e["window_to_ms"] for e in self.play["entries"]) + 2000.0
        clocks, k = [], 0
        while start + k * STEP_MS < end:
            clock = start + k * STEP_MS
            if not front - 10 * STEP_MS < clock < back + 10 * STEP_MS:
                clocks.append(clock)
            k += 1
        self.assertGreater(min(c for c in clocks if c > front) - max(c for c in clocks if c < front),
                           back - front)
        # The same frames as the run writes its log today, with the frame and
        # the clock, and as an old run wrote it, with a third column under the
        # header frame,clock_ms,hook_us: both read the same.
        rows = [(100 + n, clock) for n, clock in enumerate(clocks)]
        today = os.path.join(self.dir, "frame_clock.csv")
        play_chart.write_frame_clock_log(today, rows)
        earlier = os.path.join(self.dir, "frame_clock_old_hook_us.csv")
        with open(earlier, "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(("frame", "clock_ms", "hook_us"))
            w.writerows((frame, clock, 7 + n % 3) for n, (frame, clock) in enumerate(rows))
        for path in (today, earlier):
            with self.subTest(path=os.path.basename(path)):
                t = D.run_frames(self.play, csv_path=path)
                self.assertEqual([d["seq"] for d in t["dropped_seqs"]], [middle["seq"]])
                self.assertEqual((t["sent"], t["dropped"]), (2, 1))


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class SamePadReadsTest(unittest.TestCase):
    """Two presses on one pad of PAD_SOURCE, played over three reads around
    them: the first press goes down on read 0, the second's band holds read 1
    only, and read 2 is past that band. A
    pad lifted on read 1 may go down on read 1 on the GetButtonDown path and
    only on read 2 on the GetButton path (press_schedule.ts's header), so the
    report names the second press on GetButton alone."""

    # The tom and snare pads: neither the kick, which follows the
    # GetButtonDown rule on both paths, nor a cymbal, which a GetButton play
    # refuses.
    PADS = ("red", "yellow", "blue", "green")

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        with open(PAD_SOURCE, encoding="utf-8") as f:
            doc = json.load(f)
        pads = {K.KIT_ELEMENTS[p].id for p in self.PADS}
        play = D.play_message(PAD_SOURCE, "GetButtonDown")
        # A press alone on its chord, on one of PADS, with a band and window
        # and no fallback aim.
        alone = collections.Counter(e["index"] for e in play["entries"])
        single = sorted((e for e in play["entries"]
                         if alone[e["index"]] == 1 and len(e["elements"]) == 1
                         and e["elements"][0]["id"] in pads and "band" in e
                         and "window_to_ms" in e and "no_frame_aim_ms" not in e),
                        key=lambda e: e["at_ms"])
        pair = next(((a, b) for a, b in zip(single, single[1:])
                     if a["elements"][0]["id"] == b["elements"][0]["id"]
                     and max(a["at_ms"], a["band"]["from_ms"]) < max(b["at_ms"], b["band"]["from_ms"])),
                    None)
        self.assertIsNotNone(pair, "the schedule holds no two lone presses on one pad")
        first, second = pair
        keep = {first["index"], second["index"]}
        doc["chords"] = [c for c in doc["chords"] if c["index"] in keep]
        doc["presses"] = [p for p in doc["presses"] if p["chord"] in keep]
        self.schedule = os.path.join(self.dir, "schedule.json")
        with open(self.schedule, "w", encoding="utf-8") as f:
            json.dump(doc, f)
        self.chord = second["index"]
        self.band = second["band"]
        # Read 1: inside the second press's band, at or past its target.
        lo = max(second["at_ms"], second["band"]["from_ms"])
        r1 = (lo + second["band"]["to_ms"]) / 2
        # Read 0: inside the first press's band, at or past its target, and
        # before read 1.
        r0 = (max(first["at_ms"], first["band"]["from_ms"]) + min(first["band"]["to_ms"], r1)) / 2
        # Read 2: past the second press's band, inside its window when the
        # window reaches past the band, else just past both.
        self.window_past_band = second["window_to_ms"] > second["band"]["to_ms"]
        r2 = ((second["band"]["to_ms"] + second["window_to_ms"]) / 2 if self.window_past_band
              else second["band"]["to_ms"] + STEP_MS / 2)
        self.reads = (r0, r1, r2)
        cut = D.play_message(self.schedule, "GetButtonDown")
        self.assertEqual(len(cut["entries"]), 2)
        # Even reads before and after, none between the first press's target
        # and one step past read 2 but the three.
        start = D.start_clock_ms(cut)
        end = second["window_to_ms"] + 2000.0
        clocks = [start + k * STEP_MS for k in range(int((end - start) / STEP_MS))]
        clocks = sorted([c for c in clocks if not first["at_ms"] - STEP_MS < c < r2 + STEP_MS]
                        + [r0, r1, r2])
        self.csv = os.path.join(self.dir, "frame_clock.csv")
        play_chart.write_frame_clock_log(self.csv, [(100 + n, c, 0) for n, c in enumerate(clocks)])

    def run_path(self, pad_path: str) -> dict:
        return D.run_frames(D.play_message(self.schedule, pad_path), csv_path=self.csv)

    def test_the_getbutton_path_names_the_second_press_its_band_and_its_reads(self):
        t = self.run_path("GetButton")
        self.assertEqual(len(t["named"]), 1, t["named"])
        n = t["named"][0]
        self.assertEqual(n["index"], self.chord)
        self.assertEqual(n["band"], self.band)
        r0, r1, r2 = self.reads
        self.assertEqual((n["read_before_ms"], n["clock_ms"]), (r1, r2))
        if self.window_past_band:
            # Read 2 is still inside its window, so it goes down there.
            self.assertEqual((n["kind"], n["judged_ms"]), ("sent", r2))
            self.assertTrue(n["no_frame_in_band"])
            self.assertIs(n["judged_in_band"], False)
        else:
            # No read is left inside its window, so it is dropped on read 2.
            self.assertEqual(n["kind"], "dropped")
        # The printed report carries the same press, not only a count.
        line = D.named_lines(t)[0]
        self.assertIn(f"chord {self.chord},", line)
        self.assertIn(f"{self.band['to_ms']:.3f}]", line)
        self.assertIn(f"reads {r1:.3f}, {r2:.3f}", line)

    def test_the_getbuttondown_path_names_nothing(self):
        t = self.run_path("GetButtonDown")
        self.assertEqual(t["named"], [])
        self.assertEqual((t["sent"], t["dropped"]), (2, 0))
        self.assertEqual(D.named_lines(t), [])


def _run_folder() -> str:
    """hydra-data's 2026-11-22 run folder, found beside this checkout or one
    of its parents; "" when there is none."""
    here = _REPO_ROOT
    while True:
        folder = os.path.join(here, "hydra-data", "ch-mcp-runs", "2026-11-22")
        if os.path.isdir(folder):
            return folder
        up = os.path.dirname(here)
        if up == here:
            return ""
        here = up


RUNS = _run_folder()


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
@unittest.skipIf(RUNS == "", "hydra-data's 2026-11-22 run folder is not beside this checkout")
class RealRunTest(unittest.TestCase):
    """The picker, fed the frames LS-M16 run 2 logged, each one played as a
    pad read at its logged clock, reports every press of the run's schedule
    once and judges none outside its band without saying so."""

    def test_run_two_frames_report_every_press(self):
        schedule = os.path.join(RUNS, "ls-m16-prep", "schedule.json")
        run = os.path.join(RUNS, "ls-m16-run2")
        play = D.play_message(schedule, "GetButtonDown")
        t = D.run_frames(play, csv_path=os.path.join(run, "frame_clock-1.csv"))
        self.assertEqual(t["sent"] + t["dropped"] + t["skipped"], len(play["entries"]))
        flagged = {d["seq"] for d in t["no_frame_in_band_seqs"]}
        self.assertTrue(all(d["seq"] in flagged for d in t["judged_outside_band_seqs"]),
                        t["judged_outside_band_seqs"])


if __name__ == "__main__":
    unittest.main()
