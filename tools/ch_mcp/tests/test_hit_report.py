"""Tests for tools/ch_mcp/hit_report.py.

Every input is a file the test writes for the real readers: the hit trace
through game_tools.write_hit_log, the miss trace through
kit_tools.write_miss_log over miss_trace.json's own block, the press log
with its owner's columns, the schedule and the Star Power watch from
test_sp_compare's fake run (SCORE, build_rows), which sp_compare reads.
"""

from __future__ import annotations

import contextlib
import csv
import io
import json
import os
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import game_tools as GT  # noqa: E402
from tools.ch_mcp import hit_report as HR  # noqa: E402
from tools.ch_mcp import kit_tools as KT  # noqa: E402
from tools.ch_probe.constants import ms_to_s  # noqa: E402
from tools.ch_probe.experiments import play_chart, sp_compare  # noqa: E402
from tools.ch_probe.experiments.overlay_logs import PRESS_LOG_COLUMNS, WATCH_COLUMNS  # noqa: E402
from tools.ch_probe.tests.test_play_chart import _schedule_of  # noqa: E402
from tools.ch_probe.tests.test_sp_compare import RESOLUTION, SCORE, _chord, build_rows  # noqa: E402

MISS_BLOCK = KT.load_miss_trace()
# Two pad words from miss_trace.json, by their names there.
PAD = {name: int(bit, 16) for bit, name in MISS_BLOCK["pads"].items()}
RED, YELLOW = PAD["red"], PAD["yellow"]
STATE_HIT = int(MISS_BLOCK["state_hit"], 16)
STATE_MISSED = int(MISS_BLOCK["state_missed"], 16)
CHORD_MS = {c["index"]: c["ms"] for c in SCORE["chords"]}
# Each chord's press goes down on frame FRAME0 + its index, judged 1 ms after
# the chord: test inputs, not a rule of the game's.
FRAME0 = 100


def frame_of(index):
    return FRAME0 + index


def hit(index, *, pad=RED, frame=None, clock_ms=None):
    """A drum hit row, as the agent sends it, for chord `index`'s note."""
    return {"note_time_s": ms_to_s(CHORD_MS[index]), "pad": pad, "flags": 0,
            "state_at_entry": 0, "engine_pads": pad,
            "engine_clock_s": ms_to_s(CHORD_MS[index] + 1 if clock_ms is None else clock_ms),
            "frame": frame_of(index) if frame is None else frame}


def overhit(pads, frame, clock_ms):
    return {"pads": pads, "engine_clock_s": ms_to_s(clock_ms), "frame": frame}


def combo_break(streak, frame, clock_ms):
    return {"streak_before": streak, "engine_clock_s": ms_to_s(clock_ms), "frame": frame}


def miss(index, state_after, frame, *, pad=RED):
    """A miss trace row, as the agent sends it, in MISS_ROW_FIELDS' order."""
    return [ms_to_s(CHORD_MS[index]), pad, 0, 0, state_after,
            ms_to_s(CHORD_MS[index] + 90), frame]


class Run:
    """One run's files in a temporary folder."""

    def __init__(self, folder, *, hits=(), overhits=(), breaks=(), activations=(),
                 misses=(), rise_skip=(), score=SCORE):
        self.hits = os.path.join(folder, "hits-1.csv")
        GT.write_hit_log(self.hits, GT.hit_csv_rows(
            {HR.HIT: list(hits), HR.OVERHIT: list(overhits), HR.BREAK: list(breaks),
             HR.ACTIVATION: list(activations)}))
        self.misses = os.path.join(folder, "misses-1.csv")
        KT.write_miss_log(self.misses, KT.miss_csv_rows(
            {"columns": list(KT.MISS_ROW_FIELDS), "rows": list(misses)}, MISS_BLOCK))
        self.press_log = os.path.join(folder, "press-1.csv")
        with open(self.press_log, "w", encoding="utf-8", newline="") as f:
            w = csv.DictWriter(f, fieldnames=PRESS_LOG_COLUMNS, extrasaction="ignore")
            w.writeheader()
            for c in score["chords"]:
                w.writerow({"index": c["index"], "chart_ms": c["ms"],
                            "clock_ms_at_press": c["ms"], "score_before": 0,
                            "score_after": 0, "send": "sent",
                            "down_frame": frame_of(c["index"]),
                            "judged_ms": repr(c["ms"] + 1)})
        self.schedule = os.path.join(folder, "schedule.json")
        with open(self.schedule, "w", encoding="utf-8") as f:
            json.dump(_schedule_of(score), f)
        self.score = os.path.join(folder, "score.json")
        with open(self.score, "w", encoding="utf-8") as f:
            json.dump(score, f)
        self.watch = os.path.join(folder, "sp_watch-1.csv")
        with open(self.watch, "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f)
            w.writerow(WATCH_COLUMNS)
            for r in build_rows(rise_skip=rise_skip):
                w.writerow([r[c] for c in WATCH_COLUMNS])

    def args(self):
        return ["--hits", self.hits, "--misses", self.misses, "--press-log", self.press_log,
                "--schedule", self.schedule, "--watch", self.watch, "--score", self.score,
                "--resolution", str(RESOLUTION)]

    def parts(self):
        """What report() reads, through the module's own readers."""
        trace = HR.load_hit_rows(self.hits)
        misses = HR.load_miss_rows(self.misses)
        of = {k: [r for r in trace if r.kind == k] for k in KT.HIT_TRACE_FIELDS}
        return (trace, misses, of, HR._granted(misses), HR.presses_by_frame(self.press_log),
                play_chart.load_schedule(self.schedule).chords)


def run_main(run):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = HR.main(run.args())
    return code, out.getvalue()


class HitReportTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.folder = self._tmp.name

    def tearDown(self):
        self._tmp.cleanup()

    def test_a_hit_on_another_chord_than_its_frames_press_is_listed_with_both_chords(self):
        # Chord 3's note is hit on chord 2's press frame; chord 1's hit is on
        # its own frame and is not listed.
        run = Run(self.folder, hits=[hit(1), hit(3, pad=YELLOW, frame=frame_of(2),
                                                 clock_ms=CHORD_MS[2] + 1)])
        _, _, of, granted, by_frame, chords = run.parts()
        lines = HR.steal_lines(of[HR.HIT], granted, by_frame, chords)
        self.assertEqual(len(lines), 1, lines)
        self.assertIn("chord 3's note", lines[0])
        self.assertIn("for chord 2", lines[0])
        self.assertIn(f"pad 0x{YELLOW:X}", lines[0])
        self.assertIn(sp_compare.format_ms(CHORD_MS[2] + 1), lines[0])
        self.assertIn(f"frame {frame_of(2)}", lines[0])

    def test_a_granted_hit_is_listed_as_a_grant_and_not_as_a_press(self):
        # Chord 4's note is hit on a frame with no press; the miss trace's
        # granted row for the same note and pad makes it a grant.
        lone = FRAME0 + 50
        run = Run(self.folder, hits=[hit(4, frame=lone)],
                  misses=[miss(4, STATE_HIT, lone)])
        _, _, of, granted, by_frame, chords = run.parts()
        self.assertEqual(HR.steal_lines(of[HR.HIT], granted, by_frame, chords), [])
        grants = HR.grant_lines(of[HR.HIT], granted, chords)
        self.assertEqual(len(grants), 1, grants)
        self.assertIn("chord 4's note", grants[0])

    def test_a_missed_row_for_the_same_note_does_not_make_a_hit_a_grant(self):
        lone = FRAME0 + 50
        run = Run(self.folder, hits=[hit(4, frame=lone)],
                  misses=[miss(4, STATE_MISSED, lone)])
        _, _, of, granted, by_frame, chords = run.parts()
        self.assertEqual(HR.grant_lines(of[HR.HIT], granted, chords), [])
        self.assertEqual(len(HR.steal_lines(of[HR.HIT], granted, by_frame, chords)), 1)

    def test_every_overhit_is_listed_with_its_pads_and_its_frames_press(self):
        run = Run(self.folder, overhits=[overhit(YELLOW, frame_of(5), CHORD_MS[5] + 1),
                                         overhit(RED, FRAME0 + 60, CHORD_MS[6] + 30)])
        _, _, of, _, by_frame, _ = run.parts()
        lines = HR.overhit_lines(of[HR.OVERHIT], by_frame)
        self.assertEqual(len(lines), 2, lines)
        self.assertIn(f"pads 0x{YELLOW:X}", lines[0])
        self.assertIn("for chord 5", lines[0])
        self.assertIn(f"pads 0x{RED:X}", lines[1])
        self.assertIn("no press went down", lines[1])

    def test_each_combo_break_is_beside_the_miss_the_overhit_or_named_unexplained(self):
        miss_frame, over_frame, bare_frame = FRAME0 + 70, FRAME0 + 71, FRAME0 + 72
        run = Run(self.folder,
                  overhits=[overhit(YELLOW, over_frame, 3300.0)],
                  breaks=[combo_break(12, miss_frame, 3200.0),
                          combo_break(3, over_frame, 3300.0),
                          combo_break(7, bare_frame, 3400.0)],
                  misses=[miss(6, STATE_MISSED, miss_frame)])
        _, misses, of, _, _, _ = run.parts()
        lines = HR.break_lines(of[HR.BREAK], misses, of[HR.OVERHIT])
        self.assertEqual(len(lines), 3, lines)
        self.assertIn("the miss of the note at " + sp_compare.format_ms(CHORD_MS[6]), lines[0])
        self.assertIn(f"the overhit of pads 0x{YELLOW:X}", lines[1])
        self.assertIn("unexplained", lines[2])
        self.assertNotIn("unexplained", lines[0] + lines[1])

    def test_an_off_phrase_lists_the_rows_after_the_phrase_end_before_it(self):
        # Chord 2's rise is left out of the watch, so sp_compare marks it OFF.
        # The phrase end before it is chord 0: rows landing on chords 1 and 2
        # are listed, rows on chords 0 and 4 are not.
        run = Run(self.folder, rise_skip=(2,),
                  hits=[hit(0), hit(1), hit(2), hit(4)],
                  breaks=[combo_break(9, frame_of(1), CHORD_MS[1] + 1)])
        trace, misses, _, _, _, chords = run.parts()
        reach, _ = sp_compare.run_reach(run.schedule, run.press_log)
        sp = sp_compare.compare(sp_compare.load_watch_rows(run.watch), SCORE,
                                resolution=RESOLUTION, reach=reach)
        self.assertEqual([SCORE["chords"][k]["index"]
                          for k in HR.off_phrase_ends(sp, SCORE["chords"])], [2])
        lines = HR.off_phrase_lines(sp, SCORE["chords"], reach, trace + misses, chords)
        self.assertIn("phrase end chord 2", lines[0])
        self.assertIn("phrase end chord 0", lines[0])
        body = lines[1:]
        self.assertEqual(len(body), 3, lines)
        self.assertTrue(any("chord 1's note" in line for line in body))
        self.assertTrue(any("chord 2's note" in line for line in body))
        self.assertTrue(any("combo break" in line for line in body))
        self.assertFalse(any("chord 0's note" in line or "chord 4's note" in line
                             for line in body))

    def test_a_clean_run_prints_none_in_every_list_and_exits_zero(self):
        run = Run(self.folder, hits=[hit(c["index"]) for c in SCORE["chords"]])
        code, text = run_main(run)
        self.assertEqual(code, 0, text)
        for title in ("Hits on a chord no press of their frame was sent for",
                      "Hits the miss handler granted", "Overhits", "Combo breaks",
                      "Phrases sp_compare marks OFF"):
            self.assertIn(f"{title}: none", text)

    def test_a_long_run_is_reported_well_inside_the_time_budget(self):
        # 20000 chords and a hit for each, with every third chord a phrase end
        # the fake watch never raises the meter for, so sp_compare marks them
        # OFF. A step that reads every chord or row once per hit row, once per
        # phrase end or once per OFF phrase takes minutes here.
        count = 20000
        big = {"chords": [_chord(i, i * 10, 1000.0 + i * 10, 1, phrase_end=i % 3 == 2)
                          for i in range(count)],
               "activations": []}
        hits = [{"note_time_s": ms_to_s(c["ms"]), "pad": RED, "flags": 0,
                 "state_at_entry": 0, "engine_pads": RED,
                 "engine_clock_s": ms_to_s(c["ms"] + 1), "frame": frame_of(c["index"])}
                for c in big["chords"]]
        run = Run(self.folder, hits=hits, score=big)
        began = time.monotonic()
        code, text = run_main(run)
        took = time.monotonic() - began
        self.assertEqual(code, 0, text)
        self.assertIn(f"Hit report: {count} hits", text)
        self.assertNotIn("Phrases sp_compare marks OFF: none", text)
        self.assertLess(took, 10.0)

    def test_a_report_still_running_at_the_time_limit_ends_the_process_with_exit_three(self):
        run = Run(self.folder)
        ended = threading.Event()
        codes = []

        def end_process(code):
            codes.append(code)
            ended.set()

        def slow_report(**_):
            self.assertTrue(ended.wait(10.0), "the limit never ended the process")
            return "late"

        err = io.StringIO()
        with mock.patch.object(HR, "TIME_LIMIT_S", 0.2), \
                mock.patch.object(HR.os, "_exit", end_process), \
                mock.patch.object(HR, "report", slow_report), \
                contextlib.redirect_stderr(err):
            run_main(run)
        self.assertEqual(codes, [3])
        self.assertIn("still running after the 0.2 s limit", err.getvalue())

    def test_a_report_that_finishes_in_time_leaves_no_exit_behind(self):
        run = Run(self.folder, hits=[hit(c["index"]) for c in SCORE["chords"]])
        codes = []
        with mock.patch.object(HR, "TIME_LIMIT_S", 0.5), \
                mock.patch.object(HR.os, "_exit", codes.append):
            code, _ = run_main(run)
            time.sleep(0.8)
        self.assertEqual((code, codes), (0, []))

    def test_a_hit_trace_with_another_header_is_refused_with_exit_two(self):
        run = Run(self.folder)
        with open(run.hits, "w", encoding="utf-8", newline="") as f:
            f.write("kind,frame\n")
        code, text = run_main(run)
        self.assertEqual(code, 2)
        self.assertIn("hit report not made", text)


if __name__ == "__main__":
    unittest.main()
