"""What each press of a ch_run_chart run took, from the run's own files.

Pure logic: it opens no process. It reads, from one run's session folder:

- the hit trace, hits-<n>.csv (game_tools.write_hit_log): one row per call
  of the drum hit, the overhit, the combo break and the activation;
- the miss trace, misses-<n>.csv (kit_tools.write_miss_log);
- the press log, press-<n>.csv (score_compare.load_press_log reads it);
- the schedule the run played (play_chart.load_schedule reads it);
- the Star Power watch, sp_watch-<n>.csv, and the path's hydra_replay score
  JSON, which sp_compare.compare reads to mark each phrase on or OFF.

A row of the hit trace and a press of the press log are joined by frame:
a press's `down_frame` is the frame the game judged it on (IN-114), and a
trace row's `frame` is the frame its call ran in. Both are Unity's frame
count, read by the kit agent.

It prints five lists: every hit whose note is on no chord its frame's
presses were sent for; every hit the miss handler granted (known by the miss
trace's granted row for the same note); every overhit, with its frame's
presses; every combo break, beside the miss or the overhit on its frame, or
named unexplained when its frame has neither; and, for each phrase end
sp_compare marks OFF, every row from the chords after the phrase end before
it up to its own (sp_compare._landed_index gives each row its chord). It
states what the files hold and decides nothing: which phrases are OFF is
sp_compare's answer.

Usage:
    py tools\\ch_mcp\\hit_report.py --hits hits-1.csv --misses misses-1.csv
        --press-log press-1.csv --schedule schedule.json
        --watch sp_watch-1.csv --score score.json --resolution 192 [--width 64]

While it runs it prints one line per finished step to stderr, with the
seconds so far. Exit code 0 once the report printed, whatever it lists; 2
when a file could not be read, with the reason as the last line; 3 when it
is still running after TIME_LIMIT_S.
"""

from __future__ import annotations

import argparse
import bisect
import csv
import os
import sys
import threading
import time
from dataclasses import dataclass
from typing import List, Optional, Sequence

_REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import game_tools as GT  # noqa: E402
from tools.ch_mcp import kit_tools as KT  # noqa: E402
from tools.ch_probe.constants import s_to_ms  # noqa: E402
from tools.ch_probe.experiments import play_chart, sp_compare  # noqa: E402
from tools.ch_probe.experiments.score_compare import load_press_log  # noqa: E402

# The hit trace's row kinds, by their names in kit_tools.HIT_TRACE_FIELDS.
HIT, OVERHIT, BREAK, ACTIVATION = "hit", "overhit", "combo_break", "activation"
# The miss trace's rows join the other kinds in the OFF phrase lists.
MISS = "miss"


@dataclass(frozen=True)
class TraceRow:
    """One row of the hit trace or the miss trace. `values` holds the row's
    cells as the CSV has them; `clock_ms` and `frame` are read from them."""
    kind: str
    clock_ms: float
    frame: int
    values: dict


def _int(text: str) -> int:
    return int(text, 16) if text.startswith("0x") else int(text)


def load_hit_rows(path: str) -> List[TraceRow]:
    """hits-<n>.csv's rows. Raises ValueError when the header is not
    game_tools.hit_csv_columns() or a row's kind is not one of
    kit_tools.HIT_TRACE_FIELDS's."""
    with open(path, encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        want = GT.hit_csv_columns()
        if tuple(reader.fieldnames or ()) != want:
            raise ValueError(f"{path}: header {reader.fieldnames} is not {list(want)}")
        out = []
        for row in reader:
            kind = row[GT.HIT_KIND_COLUMN]
            if kind not in KT.HIT_TRACE_FIELDS:
                raise ValueError(f"{path}: row kind {kind!r} is not one of "
                                 f"{list(KT.HIT_TRACE_FIELDS)}")
            values = {k: row[k] for k in KT.HIT_TRACE_FIELDS[kind]}
            out.append(TraceRow(kind, s_to_ms(float(values["engine_clock_s"])),
                                int(values["frame"]), values))
        return out


def load_miss_rows(path: str) -> List[TraceRow]:
    """misses-<n>.csv's rows. Raises ValueError when the header is not
    kit_tools.MISS_CSV_COLUMNS."""
    with open(path, encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        if tuple(reader.fieldnames or ()) != KT.MISS_CSV_COLUMNS:
            raise ValueError(f"{path}: header {reader.fieldnames} is not "
                             f"{list(KT.MISS_CSV_COLUMNS)}")
        return [TraceRow(MISS, float(row["engine_clock_ms"]), int(row["frame"]), dict(row))
                for row in reader]


def presses_by_frame(press_log_path: str) -> dict:
    """{down frame: [chord index, ...]} over the press log's rows that carry a
    down_frame, in the log's order."""
    out: dict = {}
    for press in load_press_log(press_log_path):
        if press.down_frame:
            out.setdefault(int(press.down_frame), []).append(press.index)
    return out


def _hit_note_ms(row: TraceRow) -> float:
    return s_to_ms(float(row.values["note_time_s"]))


def chord_times(chords: Sequence[play_chart.Chord]) -> List[float]:
    """The ms of each chord, in order. A report that asks note_chord once per
    hit row lists them once and passes them in."""
    return [c.ms for c in chords]


def note_chord(chords: Sequence[play_chart.Chord], note_ms: float,
               times: Optional[Sequence[float]] = None) -> play_chart.Chord:
    """The schedule chord whose ms is nearest a note's time; the earlier of
    two as near. The game's note time and Hydra's chord ms come from two
    computations of one chart time, so they are compared by nearness, not
    equality. `times` is chord_times(chords) when the caller has it."""
    if times is None:
        times = chord_times(chords)
    i = bisect.bisect_left(times, note_ms)
    near = [k for k in (i - 1, i) if 0 <= k < len(chords)]
    return chords[min(near, key=lambda k: (abs(times[k] - note_ms), k))]


def _granted(misses: Sequence[TraceRow]) -> set:
    """(note ms, pad word) of every miss trace row the handler granted."""
    return {(float(m.values["note_time_ms"]), _int(m.values["pad_word"]))
            for m in misses if m.values["outcome"] == KT.MISS_OUTCOME_GRANTED}


def _is_grant(row: TraceRow, granted: set) -> bool:
    return (_hit_note_ms(row), _int(row.values["pad"])) in granted


def _presses_text(frame_presses: Optional[list]) -> str:
    if not frame_presses:
        return "no press went down on its frame"
    return "its frame's press" + ("es were" if len(frame_presses) > 1 else " was") + \
        " for chord " + ", ".join(str(i) for i in frame_presses)


def _at(row: TraceRow) -> str:
    return f"frame {row.frame}, clock {sp_compare.format_ms(row.clock_ms)}"


def row_text(row: TraceRow, chords: Sequence[play_chart.Chord],
             times: Optional[Sequence[float]] = None) -> str:
    """One trace row as the report prints it, with the cells it carries."""
    v = row.values
    if row.kind == HIT:
        chord = note_chord(chords, _hit_note_ms(row), times)
        return (f"hit: chord {chord.index}'s note at {sp_compare.format_ms(_hit_note_ms(row))}, "
                f"pad 0x{_int(v['pad']):X}, flags 0x{_int(v['flags']):X}, pads pressed "
                f"0x{_int(v['engine_pads']):X}; {_at(row)}")
    if row.kind == OVERHIT:
        return f"overhit: pads 0x{_int(v['pads']):X}; {_at(row)}"
    if row.kind == BREAK:
        return f"combo break: streak {v['streak_before']} before it; {_at(row)}"
    if row.kind == ACTIVATION:
        return f"activation: meter {v['meter']}; {_at(row)}"
    return (f"miss trace: {v['outcome']}, note at {sp_compare.format_ms(float(v['note_time_ms']))}, "
            f"pad {v['pad']} ({v['pad_word']}); {_at(row)}")


def steal_lines(hits: Sequence[TraceRow], granted: set, by_frame: dict,
                chords: Sequence[play_chart.Chord]) -> List[str]:
    """Each hit, not a grant, whose note's chord is not one its frame's
    presses were sent for."""
    out = []
    times = chord_times(chords)
    for row in hits:
        if _is_grant(row, granted):
            continue
        chord = note_chord(chords, _hit_note_ms(row), times)
        presses = by_frame.get(row.frame)
        if presses and chord.index in presses:
            continue
        out.append(f"chord {chord.index}'s note at {sp_compare.format_ms(_hit_note_ms(row))} "
                   f"took a press on pad 0x{_int(row.values['pad']):X} at "
                   f"{sp_compare.format_ms(row.clock_ms)} (frame {row.frame}); "
                   f"{_presses_text(presses)}")
    return out


def grant_lines(hits: Sequence[TraceRow], granted: set,
                chords: Sequence[play_chart.Chord]) -> List[str]:
    """Each hit the miss handler granted, as a grant, not a press."""
    times = chord_times(chords)
    return ["granted, not pressed: " + row_text(row, chords, times)
            for row in hits if _is_grant(row, granted)]


def overhit_lines(overhits: Sequence[TraceRow], by_frame: dict) -> List[str]:
    return [f"pads 0x{_int(row.values['pads']):X} at {sp_compare.format_ms(row.clock_ms)} "
            f"(frame {row.frame}); {_presses_text(by_frame.get(row.frame))}"
            for row in overhits]


def break_lines(breaks: Sequence[TraceRow], misses: Sequence[TraceRow],
                overhits: Sequence[TraceRow]) -> List[str]:
    """Each combo break beside the misses and overhits on its frame, or
    named unexplained when its frame has neither."""
    on_frame: dict = {}
    for m in misses:
        if m.values["outcome"] == KT.MISS_OUTCOME_MISSED:
            on_frame.setdefault(m.frame, []).append(
                f"the miss of the note at {sp_compare.format_ms(float(m.values['note_time_ms']))} "
                f"on pad {m.values['pad']}")
    for o in overhits:
        on_frame.setdefault(o.frame, []).append(f"the overhit of pads 0x{_int(o.values['pads']):X}")
    out = []
    for row in breaks:
        beside = on_frame.get(row.frame, [])
        head = (f"streak {row.values['streak_before']} broken at "
                f"{sp_compare.format_ms(row.clock_ms)} (frame {row.frame})")
        out.append(f"{head}: beside {'; '.join(beside)}" if beside
                   else f"{head}: unexplained, no miss or overhit on its frame")
    return out


def off_phrase_ends(report: sp_compare.Report, score_chords: Sequence[dict]) -> List[int]:
    """The positions in `score_chords` of the phrase ends sp_compare's report
    records as OFF (Report.off_phrase_ends, by chord index)."""
    off = set(report.off_phrase_ends)
    return [k for k, c in enumerate(score_chords) if c["index"] in off]


def off_phrase_lines(report: sp_compare.Report, score_chords: Sequence[dict], reach: dict,
                     rows: Sequence[TraceRow], chords: Sequence[play_chart.Chord]) -> List[str]:
    """For each OFF phrase end, every trace row whose chord
    (sp_compare._landed_index) lies after the phrase end before it, up to its
    own, in clock order."""
    if not off_phrase_ends(report, score_chords):
        return []
    derived = sp_compare._Derived(score_chords, reach)
    times = chord_times(chords)
    ordered = sorted(rows, key=lambda r: (r.clock_ms, r.frame))
    # The rows of each chord position, each with its place in clock order.
    at_chord: dict = {}
    for n, r in enumerate(ordered):
        at = sp_compare._landed_index(score_chords, derived.ms, r.clock_ms, reach, derived)
        at_chord.setdefault(at, []).append((n, r))
    ends = [k for k, c in enumerate(score_chords) if c["is_sp_phrase_end"]]
    out = []
    for k in off_phrase_ends(report, score_chords):
        e = bisect.bisect_left(ends, k) - 1
        before = ends[e] if e >= 0 else -1
        found = [nr for at in range(before + 1, k + 1) for nr in at_chord.get(at, ())]
        inside = [r for _, r in sorted(found, key=lambda nr: nr[0])]
        start = ("the song's start" if before < 0
                 else f"phrase end chord {score_chords[before]['index']}")
        out.append(f"phrase end chord {score_chords[k]['index']} (OFF in sp_compare): "
                   f"{len(inside)} rows after {start}")
        out.extend("  " + row_text(r, chords, times) for r in inside)
    return out


def _section(title: str, lines: List[str]) -> List[str]:
    return [f"{title}: {len(lines) if lines else 'none'}"] + ["  " + line for line in lines]


class Stages:
    """Prints one line per finished step, with the seconds since the report
    started, so a long report shows where it is while it runs."""

    def __init__(self, out=None):
        self.out = out
        self.start = time.monotonic()

    def done(self, what: str) -> None:
        if self.out is not None:
            print(f"[{time.monotonic() - self.start:6.1f} s] {what}", file=self.out, flush=True)


def report(*, hits_csv: str, misses_csv: str, press_log: str, schedule_json: str,
           watch_csv: str, score_json: str, resolution: int,
           width: int = sp_compare.DEFAULT_WIDTH, stages: Optional[Stages] = None) -> str:
    """The whole report as text. Raises what the readers raise for a file
    they cannot read. `stages`, when given, gets a line after each step."""
    st = stages or Stages()
    trace = load_hit_rows(hits_csv)
    st.done(f"read {len(trace)} hit trace rows")
    misses = load_miss_rows(misses_csv)
    st.done(f"read {len(misses)} miss trace rows")
    by_frame = presses_by_frame(press_log)
    st.done(f"read the press log ({len(by_frame)} frames with a press)")
    chords = play_chart.load_schedule(schedule_json).chords
    st.done(f"read the schedule ({len(chords)} chords)")
    of = {kind: [r for r in trace if r.kind == kind] for kind in KT.HIT_TRACE_FIELDS}
    granted = _granted(misses)
    reach, _source = sp_compare.run_reach(schedule_json, press_log)
    st.done("worked out each chord's press reach")
    score = sp_compare.load_score(score_json)
    st.done("read the score")
    sp = sp_compare.compare(sp_compare.load_watch_rows(watch_csv), score,
                            resolution=resolution, width=width, reach=reach)
    st.done("ran sp_compare")
    lines = [f"Hit report: {len(of[HIT])} hits, {len(of[OVERHIT])} overhits, "
             f"{len(of[BREAK])} combo breaks, {len(of[ACTIVATION])} activations, "
             f"{len(misses)} miss trace rows"]
    lines += _section("Hits on a chord no press of their frame was sent for",
                      steal_lines(of[HIT], granted, by_frame, chords))
    st.done("listed the hits on another chord")
    lines += _section("Hits the miss handler granted", grant_lines(of[HIT], granted, chords))
    lines += _section("Overhits", overhit_lines(of[OVERHIT], by_frame))
    lines += _section("Combo breaks", break_lines(of[BREAK], misses, of[OVERHIT]))
    st.done("listed the grants, overhits and combo breaks")
    off = off_phrase_lines(sp, score["chords"], reach, trace + misses, chords)
    lines += [f"Phrases sp_compare marks OFF: "
              f"{len(off_phrase_ends(sp, score['chords'])) or 'none'}"] + off
    st.done("listed the OFF phrases")
    return "\n".join(lines)


# The user's limit for one report: a report still running after it has
# failed and needs a new design, not more time.
TIME_LIMIT_S = 60.0


def _stop_at_limit(limit_s: float) -> threading.Timer:
    """A timer that ends the process with exit code 3 once `limit_s` has
    passed, saying so, whatever step the report is in."""
    def over() -> None:
        print(f"hit report not made: still running after the {limit_s:g} s limit",
              file=sys.stderr, flush=True)
        os._exit(3)
    timer = threading.Timer(limit_s, over)
    timer.daemon = True
    timer.start()
    return timer


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--hits", required=True, help="the run's hits-<n>.csv")
    ap.add_argument("--misses", required=True, help="the run's misses-<n>.csv")
    ap.add_argument("--press-log", required=True, help="the run's press-<n>.csv")
    ap.add_argument("--schedule", required=True, help="the hydra_replay schedule JSON it played")
    ap.add_argument("--watch", required=True, help="the run's sp_watch CSV")
    ap.add_argument("--score", required=True, help="the path's hydra_replay score JSON")
    ap.add_argument("--resolution", type=int, required=True,
                    help="the chart's Resolution, which sp_compare needs")
    ap.add_argument("--width", type=int, choices=(32, 64), default=sp_compare.DEFAULT_WIDTH,
                    help="which sp_amount and sp_max columns sp_compare reads")
    args = ap.parse_args(argv)
    timer = _stop_at_limit(TIME_LIMIT_S)
    try:
        text = report(hits_csv=args.hits, misses_csv=args.misses, press_log=args.press_log,
                      schedule_json=args.schedule, watch_csv=args.watch,
                      score_json=args.score, resolution=args.resolution, width=args.width,
                      stages=Stages(sys.stderr))
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        timer.cancel()
        print(f"hit report not made: {type(e).__name__}: {e}")
        return 2
    timer.cancel()
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
