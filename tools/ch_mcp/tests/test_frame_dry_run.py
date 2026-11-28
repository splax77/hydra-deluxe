"""Tests for agent/frame_dry_run.py, the offline dry run of the kit agent's
press scheduler (task T5 of the 5000% speed-run plan, acceptance line 1).
Each press the dry run lists carries its aim (at_ms) beside the clock of the
read it went down on (judged_ms).

Each case cuts the checked-in schedule testdata/ch_runs/efl-prep/schedule.json
down to its first three chords, which the test writes as input, and runs the
script's own message builder and picker driver on it. The tests skip, naming
the reason, when `node` is not on PATH.
"""

from __future__ import annotations

import collections
import csv
import io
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
from tools.ch_probe.input_driver import Lane  # noqa: E402

SOURCE = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "efl-prep", "schedule.json")
# A checked-in schedule with lone presses on one pad; SOURCE presses only the
# kick.
PAD_SOURCE = os.path.join(_REPO_ROOT, "testdata", "replay", "test_pitch_dark_ratio-schedule.json")
NODE = shutil.which("node")
# The cases' frame step: any step far smaller than a press's window will do.
STEP_MS = 3.0


def press_of(t: dict, seq: int) -> dict:
    """The one listed press with `seq`."""
    found = [n for n in t["presses"] if n["seq"] == seq]
    if len(found) != 1:
        raise AssertionError(f"seq {seq} is listed {len(found)} times: {found}")
    return found[0]


def first_read_at_or_past(clocks, at_ms: float) -> float:
    return min(c for c in clocks if c >= at_ms)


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

    def test_three_presses_on_an_even_list_are_all_sent_and_listed_with_their_reads(self):
        t = D.run_frames(self.play, even_step_ms=STEP_MS)
        self.assertEqual((t["sent"], t["skipped"], t["stop"]), (3, 0, "done"))
        start = D.start_clock_ms(self.play)
        clocks = [start + k * STEP_MS for k in range(t["frames"])]
        self.assertEqual(sorted(n["seq"] for n in t["presses"]),
                         sorted(e["seq"] for e in self.play["entries"]))
        for e in self.play["entries"]:
            n = press_of(t, e["seq"])
            self.assertEqual(n["at_ms"], e["at_ms"])
            if e["after_seq"] is None:
                self.assertEqual(n["judged_ms"], first_read_at_or_past(clocks, e["at_ms"]))
        for name in ("dropped", "no_frame_in_band_seqs", "judged_outside_band_seqs",
                     "retime_missed", "named"):
            self.assertNotIn(name, t)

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
        self.assertEqual((t["sent"], t["stop"]), (3, "done"))
        stalled = os.path.join(self.dir, "held_later.csv")
        play_chart.write_frame_clock_log(
            stalled, [(100 + n, c, 0) for n, c in enumerate(clocks[:5] + [clocks[4]] + clocks[5:])])
        with self.assertRaises(RuntimeError):
            D.run_frames(self.play, csv_path=stalled)

    def test_one_frame_longer_than_a_window_across_it_sends_that_press_on_the_read_after(self):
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
                # No read lands in the middle press's window, and it is still
                # sent, on the first read at or past its aim, with the read
                # before the gap beside it.
                self.assertEqual(t["sent"], 3)
                n = press_of(t, middle["seq"])
                read = first_read_at_or_past(clocks, middle["at_ms"])
                self.assertGreater(read, back)
                self.assertEqual(n["judged_ms"], read)
                self.assertEqual(n["read_before_ms"], max(c for c in clocks if c < read))


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class SamePadReadsTest(unittest.TestCase):
    """Two presses on one pad of PAD_SOURCE, played over three reads around
    them: the first press goes down on read 0, the second's band holds read 1
    only, and read 2 is past that band. A pad lifted on read 1 may go down on
    read 1 on the GetButtonDown path and only on read 2 on the GetButton path
    (press_schedule.ts's header), so the report lists the second press on
    read 1 on GetButtonDown and on read 2 on GetButton."""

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
        # A press alone on its chord, on one of PADS, with an aim, a band and
        # a window. The reads below are placed from the aim.
        alone = collections.Counter(e["index"] for e in play["entries"])
        single = sorted((e for e in play["entries"]
                         if alone[e["index"]] == 1 and len(e["elements"]) == 1
                         and e["at_ms"] is not None
                         and e["elements"][0]["id"] in pads and "band" in e
                         and "window_to_ms" in e),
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

    def second_press(self, t: dict) -> dict:
        """The second press as listed: the cut schedule numbers its own seqs,
        so it is found by its chord, which it is alone on."""
        (n,) = [n for n in t["presses"] if n["index"] == self.chord]
        return n

    def test_the_getbutton_path_lists_the_second_press_on_read_two_past_its_band(self):
        t = self.run_path("GetButton")
        self.assertEqual(t["sent"], 2)
        n = self.second_press(t)
        self.assertEqual(n["band"], self.band)
        r0, r1, r2 = self.reads
        # The pad lifts on read 1, so the press goes down on read 2, past its
        # band, and is sent there whether or not read 2 is in its window.
        self.assertEqual((n["read_before_ms"], n["judged_ms"]), (r1, r2))
        # The printed report carries the same press: its aim, its read and
        # its band.
        (line,) = [ln for ln in D.press_lines(t) if f"chord {self.chord}," in ln]
        self.assertIn(f"aim {n['at_ms']:.3f} ms, read {r2:.3f} ms", line)
        self.assertIn(f"{self.band['to_ms']:.3f}]", line)
        self.assertIn(f"reads {r1:.3f}, {r2:.3f}", line)

    def test_the_getbuttondown_path_lists_the_second_press_on_read_one(self):
        t = self.run_path("GetButtonDown")
        self.assertEqual(t["sent"], 2)
        r0, r1, r2 = self.reads
        self.assertEqual(self.second_press(t)["judged_ms"], r1)
        self.assertEqual(len(D.press_lines(t)), 2)


def _cut(src: str, keep, folder: str, edit=None) -> str:
    """`src` cut down to the chords in `keep` and their presses, written as
    input in `folder`; `edit(doc)` changes the cut file before it is written."""
    with open(src, encoding="utf-8") as f:
        doc = json.load(f)
    doc["chords"] = [c for c in doc["chords"] if c["index"] in keep]
    doc["presses"] = [p for p in doc["presses"] if p["chord"] in keep]
    if edit is not None:
        edit(doc)
    path = os.path.join(folder, "schedule.json")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(doc, f)
    return path


def _even_clocks(play: dict, start: float) -> list:
    end = max(e["window_to_ms"] for e in play["entries"]) + 2000.0
    return [start + k * STEP_MS for k in range(int((end - start) / STEP_MS))]


def _write_log(folder: str, clocks) -> str:
    path = os.path.join(folder, "frame_clock.csv")
    play_chart.write_frame_clock_log(path, [(100 + n, c, 0) for n, c in enumerate(clocks)])
    return path


def _pad_name(element_id: int) -> str:
    (name,) = [n for n, e in K.KIT_ELEMENTS.items() if e.id == element_id]
    return name


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class NamedGemsTest(unittest.TestCase):
    """Task T4 of docs/plans/2026-11-27-press-schedule-bands.md: the dry run
    names every gem read outside the band the schedule wrote, never pressed,
    read before the activating gem of an activation that pays it, or read out
    of chart order on its pad, and exits 1 when it names one."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)

    def efl_cut(self) -> str:
        with open(SOURCE, encoding="utf-8") as f:
            keep = {c["index"] for c in json.load(f)["chords"][:3]}
        return _cut(SOURCE, keep, self.dir)

    def report(self, schedule: str, csv_path: str):
        buf = io.StringIO()
        code = D.report(schedule, "GetButtonDown", frames=csv_path, out=buf)
        return code, buf.getvalue()

    def named(self, text: str, chord: int) -> list:
        return [ln for ln in text.splitlines() if "NAMED" in ln and f"chord {chord}," in ln]

    def test_a_read_past_its_band_is_named_with_chord_pad_read_and_band(self):
        schedule = self.efl_cut()
        play = D.play_message(schedule, "GetButtonDown")
        middle = sorted(play["entries"], key=lambda e: e["at_ms"])[1]
        band = middle["band"]
        # Even reads with none from ten steps before the band to ten after.
        clocks = [c for c in _even_clocks(play, D.start_clock_ms(play))
                  if not band["from_ms"] - 10 * STEP_MS < c < band["to_ms"] + 10 * STEP_MS]
        read = first_read_at_or_past(clocks, middle["at_ms"])
        self.assertGreater(read, band["to_ms"])
        code, text = self.report(schedule, _write_log(self.dir, clocks))
        self.assertEqual(code, 1)
        (line,) = self.named(text, middle["index"])
        self.assertIn(f"seq {middle['seq']},", line)
        self.assertIn(_pad_name(middle["elements"][0]["id"]), line)
        self.assertIn(f"read {read:.3f} ms", line)
        self.assertIn(f"{band['from_ms']:.3f}, {band['to_ms']:.3f}]", line)
        self.assertIn("read outside its band", line)

    def test_a_gem_left_unpressed_is_named(self):
        # The log starts on the first press's aim, inside the start lead, so
        # the scheduler skips that press.
        schedule = self.efl_cut()
        play = D.play_message(schedule, "GetButtonDown")
        first = min(play["entries"], key=lambda e: e["at_ms"])
        code, text = self.report(schedule, _write_log(self.dir,
                                                      _even_clocks(play, first["at_ms"])))
        self.assertEqual(code, 1)
        (line,) = self.named(text, first["index"])
        self.assertIn(f"seq {first['seq']},", line)
        self.assertIn("read none ms", line)
        self.assertIn("never pressed", line)

    def test_a_gem_read_one_read_before_its_activating_gem_is_named(self):
        # Activation 1 of PAD_SOURCE starts on chord 437 and pays chord 438,
        # on another pad. The cut file aims 437's activating gem one read
        # step after 438's time, so on even reads 438 goes down one read
        # before it.
        with open(PAD_SOURCE, encoding="utf-8") as f:
            doc = json.load(f)
        act = doc["activations"][1]
        start_chord = act["chord"]
        ms = {c["index"]: c["ms"] for c in doc["chords"]}
        paid = start_chord + 1
        self.assertIn(act["index"], [p["activation"] for c in doc["chords"]
                                     if c["index"] == paid for p in c["paid_by"]])

        def aim_late(d):
            for p in d["presses"]:
                if p["chord"] == start_chord and p["follows"] is None:
                    p["aim_ms"] = ms[paid] - ms[start_chord] + STEP_MS

        schedule = _cut(PAD_SOURCE, {start_chord, paid}, self.dir, aim_late)
        play = D.play_message(schedule, "GetButtonDown")
        code, text = self.report(schedule, _write_log(
            self.dir, _even_clocks(play, D.start_clock_ms(play))))
        self.assertEqual(code, 1)
        t = D.run_frames(play, csv_path=os.path.join(self.dir, "frame_clock.csv"))
        head = next(e for e in play["entries"]
                    if e["index"] == start_chord and e["after_seq"] is None)
        gem = next(e for e in play["entries"] if e["index"] == paid)
        read = {n["seq"]: n["judged_ms"] for n in t["presses"]}
        self.assertEqual(read[head["seq"]] - read[gem["seq"]], STEP_MS)
        lines = [ln for ln in self.named(text, paid) if "activating gem" in ln]
        self.assertEqual(len(lines), 1)
        self.assertIn(f"activation {play_chart.shown_number(act['index'])} "
                      f"(seq {head['seq']}", lines[0])
        self.assertIn(f"read {read[gem['seq']]:.3f} ms", lines[0])

    def test_a_pad_whose_gems_go_down_out_of_chart_order_is_named(self):
        # The scheduler keeps chart order on a pad, so no frame list breaks
        # it: the case runs the real scheduler on two lone yellow cymbals of
        # PAD_SOURCE and then swaps the two reads in its tally, the input
        # named_lines checks.
        schedule = _cut(PAD_SOURCE, {145, 146}, self.dir)
        play = D.play_message(schedule, "GetButtonDown")
        (a,) = [e for e in play["entries"] if e["index"] == 145]
        (b,) = [e for e in play["entries"] if e["index"] == 146]
        self.assertEqual(a["elements"][0]["id"], b["elements"][0]["id"])
        t = D.run_frames(play, even_step_ms=STEP_MS)
        self.assertEqual(D.named_lines(t, play, schedule), [])
        pa, pb = (next(n for n in t["presses"] if n["seq"] == e["seq"]) for e in (a, b))
        pa["judged_ms"], pb["judged_ms"] = pb["judged_ms"], pa["judged_ms"]
        lines = [ln for ln in D.named_lines(t, play, schedule) if "on its pad" in ln]
        self.assertEqual(len(lines), 1)
        self.assertIn("chord 146,", lines[0])
        self.assertIn(f"read {pb['judged_ms']:.3f} ms", lines[0])
        self.assertIn(f"chord 145 on its pad (seq {a['seq']}", lines[0])

    def test_a_run_inside_every_band_and_in_order_names_nothing_and_exits_zero(self):
        schedule = self.efl_cut()
        play = D.play_message(schedule, "GetButtonDown")
        code, text = self.report(schedule, _write_log(
            self.dir, _even_clocks(play, D.start_clock_ms(play))))
        self.assertEqual(code, 0)
        self.assertNotIn("NAMED", text)
        self.assertIn("0 gems named", text)


def _add_skip_fill(chord: int):
    """An edit for _cut: chord `chord` of SOURCE (a lone kick) made a skipped
    fill, with a `skip_fill` press in the shape tools/replay_schedule.cpp
    writes one: no gems, its pad as a gem's three keys, the chord's time as
    its judge target and the chord's window as its band. The red tom (lane
    bit 0x2 by lane_bit in src/core/model.cpp) is a hand-picked test input."""
    def edit(doc):
        for row in doc["chords"]:
            if row["index"] == chord:
                row["declined"] = True
        (kept,) = [p for p in doc["presses"] if p["chord"] == chord]
        skip = dict(kept, gems=[], group=1, follows=None, aim_ms=0.0,
                    band={"from_ms": kept["window_from_ms"], "to_ms": kept["window_to_ms"],
                          "from_strict": False},
                    rule=play_chart.SKIP_FILL, pad=0x2, color="Red", cymbal=False)
        doc["presses"].insert(doc["presses"].index(kept) + 1, skip)
    return edit


@unittest.skipIf(NODE is None, "node is not on PATH, so press_schedule.ts cannot run")
class SkipFillNamedTest(unittest.TestCase):
    """The dry run names a skipped fill's wrong-pad press (task A3 of
    docs/plans/2026-11-28-press-schedule-skip-and-margin.md) read outside its
    band or never pressed, the way it names any other press."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        with open(SOURCE, encoding="utf-8") as f:
            self.first = [c["index"] for c in json.load(f)["chords"][:3]]

    def cut(self, chord: int):
        schedule = _cut(SOURCE, set(self.first), self.dir, _add_skip_fill(chord))
        play = D.play_message(schedule, "GetButtonDown")
        red = K.lane_element(Lane.RED).id
        (skip,) = [e for e in play["entries"] if e["index"] == chord
                   and [el["id"] for el in e["elements"]] == [red]]
        return schedule, play, skip

    def report(self, schedule: str, clocks) -> tuple:
        buf = io.StringIO()
        code = D.report(schedule, "GetButtonDown", frames=_write_log(self.dir, clocks), out=buf)
        return code, [ln for ln in buf.getvalue().splitlines() if "NAMED" in ln]

    def test_a_skip_fill_press_read_past_its_band_is_named(self):
        schedule, play, skip = self.cut(self.first[1])
        band = skip["band"]
        clocks = [c for c in _even_clocks(play, D.start_clock_ms(play))
                  if not band["from_ms"] - 10 * STEP_MS < c < band["to_ms"] + 10 * STEP_MS]
        read = first_read_at_or_past(clocks, skip["at_ms"])
        self.assertGreater(read, band["to_ms"])
        code, named = self.report(schedule, clocks)
        self.assertEqual(code, 1)
        (line,) = [ln for ln in named if f"seq {skip['seq']}," in ln]
        self.assertIn(_pad_name(skip["elements"][0]["id"]), line)
        self.assertIn(f"read {read:.3f} ms", line)
        self.assertIn("read outside its band", line)

    def test_a_skip_fill_press_never_pressed_is_named(self):
        # The log starts on the press's aim, inside the start lead, so the
        # scheduler skips it.
        schedule, play, skip = self.cut(self.first[0])
        code, named = self.report(schedule, _even_clocks(play, skip["at_ms"]))
        self.assertEqual(code, 1)
        (line,) = [ln for ln in named if f"seq {skip['seq']}," in ln]
        self.assertIn("never pressed", line)

    def test_a_run_that_presses_it_inside_its_band_names_nothing(self):
        schedule, play, _skip = self.cut(self.first[1])
        code, named = self.report(schedule, _even_clocks(play, D.start_clock_ms(play)))
        self.assertEqual((code, named), (0, []))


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
    """The scheduler, fed the frames LS-M16 run 2 logged, each one played as a
    pad read at its logged clock, reports every press of the run's schedule
    once, and lists each head sent on a read at or past its aim."""

    def test_run_two_frames_report_every_press(self):
        # schedule.json there is the run's own record, in the older format;
        # schedule-bands.json is the band schedule of the same dump.
        schedule = os.path.join(RUNS, "ls-m16-prep", "schedule-bands.json")
        run = os.path.join(RUNS, "ls-m16-run2")
        play = D.play_message(schedule, "GetButtonDown")
        t = D.run_frames(play, csv_path=os.path.join(run, "frame_clock-1.csv"))
        self.assertEqual(t["sent"] + t["skipped"], len(play["entries"]))
        self.assertEqual(len(t["presses"]), t["sent"])
        heads = {e["seq"] for e in play["entries"] if e["after_seq"] is None}
        # A head with an aim goes on a read at or past it; a head with no aim
        # goes on a read past its band's front edge.
        def early(n):
            if n["at_ms"] is not None:
                return n["judged_ms"] < n["at_ms"]
            band = n["band"]
            return (n["judged_ms"] <= band["from_ms"] if band["from_strict"]
                    else n["judged_ms"] < band["from_ms"])
        self.assertTrue([n for n in t["presses"] if n["seq"] in heads and n["at_ms"] is None])
        self.assertEqual([n for n in t["presses"] if n["seq"] in heads and early(n)], [])


if __name__ == "__main__":
    unittest.main()
