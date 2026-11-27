"""Tests for slow_frames.py, which groups a run's frames by clock step and
counts the presses in each group (task M1 of
docs/superpowers/plans/2026-11-26-frame-tied-press.md).

The data is a piece of run 3's own logs, saved from the run: game frames
56000 to 56320 of its frame clock log, and the press rows whose down and up
frames both fall in them (slow_frames_data/run3-56000-56320). The hook-time
cases write a copy of that log with a hook column, as input.
"""

from __future__ import annotations

import csv
import os
import shutil
import sys
import tempfile
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import slow_frames as S  # noqa: E402
from tools.ch_probe.experiments import play_chart  # noqa: E402

DATA = os.path.join(_HERE, "slow_frames_data", "run3-56000-56320")
FRAMES = os.path.join(DATA, "frame_clock-1.csv")
PRESSES = os.path.join(DATA, "press-1.csv")


def read_rows(path):
    with open(path, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


class GroupsTest(unittest.TestCase):
    def setUp(self):
        self.report = S.measure(FRAMES, PRESSES)
        self.frame_rows = read_rows(FRAMES)
        self.press_rows = read_rows(PRESSES)

    def test_every_frame_lands_in_exactly_one_group(self):
        r = self.report
        self.assertEqual(len(r.groups), S.GROUPS)
        placed = [f.frame for g in r.groups + [r.no_step] for f in g.frames]
        fed = [int(row["frame"]) for row in self.frame_rows]
        # Sorted lists, not sets: a frame counted twice would make the
        # placed list longer, and a dropped one shorter.
        self.assertEqual(sorted(placed), sorted(fed))
        self.assertEqual(r.frame_rows, len(fed))

    def test_the_groups_are_equal_and_in_step_order(self):
        sizes = [len(g.frames) for g in self.report.groups]
        self.assertLessEqual(max(sizes) - min(sizes), 1)
        for lower, upper in zip(self.report.groups, self.report.groups[1:]):
            self.assertLessEqual(max(f.step_ms for f in lower.frames),
                                 min(f.step_ms for f in upper.frames))

    def test_the_press_counts_add_up_to_the_rows_fed(self):
        r = self.report
        self.assertEqual(r.press_rows, len(self.press_rows))
        everywhere = r.groups + [r.no_step]
        self.assertEqual(sum(g.downs for g in everywhere) + r.downs_not_in_log,
                         sum(1 for row in self.press_rows if row["down_frame"]))
        self.assertEqual(sum(g.ups for g in everywhere) + r.ups_not_in_log,
                         sum(1 for row in self.press_rows if row["up_frame"]))
        # Every row fed has its down and up inside the saved frames.
        self.assertEqual((r.downs_not_in_log, r.ups_not_in_log), (0, 0))

    def test_a_frame_logged_twice_is_refused(self):
        scratch = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, scratch)
        path = os.path.join(scratch, "frame_clock.csv")
        rows = self.frame_rows + [self.frame_rows[5]]
        with open(path, "w", encoding="utf-8", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(self.frame_rows[0].keys()))
            w.writeheader()
            w.writerows(rows)
        with self.assertRaises(S.LogBroken):
            S.measure(path, PRESSES)


class HookTimeTest(unittest.TestCase):
    def _hook_log(self, cell):
        """Run 3's piece with a hook column, each cell from `cell(row)`."""
        scratch = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, scratch)
        path = os.path.join(scratch, "frame_clock.csv")
        rows = read_rows(FRAMES)
        with open(path, "w", encoding="utf-8", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0].keys()) + [S.HOOK_COLUMN])
            w.writeheader()
            for row in rows:
                w.writerow({**row, S.HOOK_COLUMN: cell(row)})
        return path

    def test_a_two_column_log_reads_and_says_it_has_no_hook_time(self):
        r = S.measure(FRAMES, PRESSES)
        self.assertFalse(r.has_hook)
        self.assertTrue(all(f.hook_us is None for g in r.groups for f in g.frames))
        lines = S.format_report(r, FRAMES, PRESSES)
        self.assertIn(S.NO_HOOK_TIME, lines)
        self.assertFalse(any(S.HOOK_COLUMN in line for line in lines))
        # Every group line holds the same number of cells as the header,
        # so no hook figure was added after them.
        head = next(line for line in lines if line.startswith("group"))
        for line in lines[lines.index(head) + 1:][:S.GROUPS]:
            self.assertEqual(len(line.split()), len(head.split()), line)

    def test_a_log_with_hook_time_prints_each_groups_median(self):
        path = self._hook_log(lambda row: row["frame"])
        r = S.measure(path, PRESSES)
        self.assertTrue(r.has_hook)
        lines = S.format_report(r, path, PRESSES)
        self.assertNotIn(S.NO_HOOK_TIME, lines)
        head = next(line for line in lines if line.startswith("group"))
        self.assertEqual(head.split()[-1], "median_hook_us")
        rows = lines[lines.index(head) + 1:][:S.GROUPS]
        for g, line in zip(r.groups, rows):
            hooks = [f.hook_us for f in g.frames]
            printed = float(line.split()[-1])
            self.assertTrue(min(hooks) <= printed <= max(hooks), line)

    def test_an_empty_hook_cell_is_refused_not_read_as_zero(self):
        path = self._hook_log(lambda row: "" if row["frame"] == "56100" else "5")
        with self.assertRaises(S.LogBroken) as caught:
            S.measure(path, PRESSES)
        self.assertIn("hook time", str(caught.exception))

    def test_a_hook_cell_that_is_no_finite_number_is_refused(self):
        for bad in ("nan", "inf"):
            path = self._hook_log(lambda row, bad=bad: bad if row["frame"] == "56100" else "5")
            with self.assertRaises(S.LogBroken, msg=bad):
                S.measure(path, PRESSES)

    def test_a_log_the_run_writes_now_reads_its_hook_column(self):
        # The log as play_chart writes it today, from run 3's frames with a
        # hook time each: the script finds the hook column by the writer's
        # own column names and reads every row's time back.
        scratch = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, scratch)
        path = os.path.join(scratch, "frame_clock.csv")
        rows = [(int(row["frame"]), float(row["clock_ms"]), 10 + k)
                for k, row in enumerate(read_rows(FRAMES))]
        play_chart.write_frame_clock_log(path, rows)
        frames, has_hook = S.read_frames(path)
        self.assertTrue(has_hook)
        self.assertEqual([(f.frame, f.hook_us) for f in frames],
                         [(frame, hook) for frame, _clock, hook in rows])


if __name__ == "__main__":
    unittest.main()
