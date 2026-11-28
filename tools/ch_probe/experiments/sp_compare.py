"""Compare the game's live Star Power fields with Hydra's score for one path.

Pure logic: it opens no process. It reads three files from an overlay-spike run:

- the Star Power watcher's CSV (sp_watch.py), whose columns are
  overlay_logs.WATCH_COLUMNS, one row each time a field changed;
- the `hydra_replay score --path <dump.json> --index N` JSON of the path the
  run was meant to play;
- the `hydra_replay schedule` JSON of the same path, which says when the
  auto-player planned to press each chord (press_reach);
- optionally the run's press log, whose judged_ms says when the game judged
  each press; run_reach prefers it, and the report's third line names which
  times it used.

Each chord's `ms` in the JSON is taken as the chord's time on the game's song
clock (`clock_s` in the CSV), so the comparison is the same for an
auto-player run and a run the game's bot played.

Every line is a clue to where a run went off the path, and none decides
whether the run passed: that is compare_scorestats.compare, which ch_compare
prints (D354 item 6 in docs/audit/2026-10-03-fix-decisions.md). The report
prints a "Clues" count first, then one line per check, marked on or OFF
(Report.check), with the numbers:

- the run's end: whether the run reached the song's end
  (score_compare.stop_check);
- phrase rises: each phrase-end chord's own rise in the SP amount, or, when
  the meter was already full, a note that no rise could show;
- sp_max on every row against the game's full meter for the chart's
  resolution (game_full_meter);
- each activation the game made: the multiplier doubles and an end time ahead
  of the clock is set, the flag clears (beside the path activation's
  `deact_ms`, with no mark), and the multiplier halves at the end; whether it
  landed on the chord the path activates on; and, when it did, whether the
  last chord the game paid inside it is Hydra's deactivation chord
  (_check_end_chord);
- the game's multiplier at each chord against Hydra's, up to the first
  activation that parts from the path.

Which chord a game event belongs to has one answer, _landed_index, and every
search for a chord's event reads the stretch _stretch_end gives it.

The plan behind every check is "Task S" of
docs/superpowers/plans/2026-10-28-overlay-spike.md (removed; git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md).

It also owns the row questions the `ch` MCP server asks of a watch in
progress: find_activations, phrase_rises, flips_between and gap_summary.
The server prints their answers and asks nothing itself.

Usage:
    py tools\\ch_probe\\experiments\\sp_compare.py <watch.csv> <score.json>
        --resolution 192 --schedule <schedule.json> [--press-log <press.csv>]
        [--stop done]
        [--stop-message TEXT] [--sp-bar-ticks 14400] [--width 64|32]

Exit code 0 once the report printed, whatever its lines say; 2 when the files
could not be compared, with compare_scorestats.not_compared_line as the last
line.
"""

from __future__ import annotations

import argparse
import bisect
import csv
import functools
import json
import math
import os
import re
import sys
from dataclasses import dataclass, field
from typing import NamedTuple

_REPO_ROOT = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "..")
)
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe import constants as C
from tools.ch_probe.engine import pressed_input_hit
from tools.ch_probe.experiments.overlay_logs import (
    WATCH_COLUMNS, WATCH_COLUMNS_WITHOUT_LATE_GROUPS, watch_header)
from tools.ch_probe.experiments import play_chart
from tools.ch_probe.experiments.score_compare import load_press_log, stop_check
from tools.ch_mcp.compare_scorestats import not_compared_line

# The game credits a chord when the auto-player presses it, which is not at
# the chord's own ms: the path's schedule (tools/replay_schedule.cpp) says when
# each gem is pressed, early or late, and a chord can have two presses. So a
# game event is given to a chord by its presses (_landed_index), not by its ms,
# and no typed window says how far an event may sit from its chord (D354
# item 4). The game judges a press on a frame, which can fall a little either
# side of its plan, so run_reach takes the judged times when the run recorded
# them.
class PressReach(NamedTuple):
    """The song clock of a chord's first and last press (run_reach); a
    planned press with no aim counts from its band's front edge to its back
    edge (_planned_span)."""
    earliest_ms: float
    latest_ms: float


def _widen(reach: dict, index: int, from_ms: float, to_ms: float) -> None:
    lo, hi = reach.get(index, (from_ms, to_ms))
    reach[index] = PressReach(min(lo, from_ms), max(hi, to_ms))


def _planned_span(press: play_chart.Press) -> tuple:
    """(from, to) of the song times the schedule lets `press` be judged at:
    its judge target (Press.at_ms) at both ends, or, for a press with no aim,
    which goes on the first read inside its band, the band's two edges. The
    front edge is Press.plan_ms either way."""
    if press.at_ms is not None:
        return press.at_ms, press.at_ms
    return press.plan_ms, press.band["to_ms"]


def press_reach(schedule_path: str) -> dict:
    """Each chord's PressReach by its `index`, from press_plan over
    play_chart.load_schedule of the path's `hydra_replay schedule` file: the
    times the presses were planned for, a press with no aim reaching across
    its whole band (_planned_span). load_schedule's ValueError, for a
    schedule that refuses the path, is passed on."""
    chords = play_chart.load_schedule(schedule_path).chords
    reach = {}
    for press in play_chart.press_plan(chords):
        _widen(reach, press.index, *_planned_span(press))
    return reach


# The report's header line when the reach is press_reach alone.
PLANNED_REACH_SOURCE = ("press times: planned, from the schedule (press_reach); "
                        "no press log given, so a press the game judged a little "
                        "before its plan can read as missed")


def run_reach(schedule_path: str, press_log_path: str | None) -> tuple:
    """(reach, source line) for a run. With a press log, each chord whose rows
    there carry a `judged_ms` (score_compare.load_press_log reads it; the kit
    agent records it as the song time the game judged the press at) gets its
    PressReach from those judged times; every other chord keeps press_reach's
    planned times. Without a press log the reach is press_reach and the line
    is PLANNED_REACH_SOURCE. The line says which source each chord got, for
    the report's header."""
    planned = press_reach(schedule_path)
    if press_log_path is None:
        return planned, PLANNED_REACH_SOURCE
    judged = {}
    for press in load_press_log(press_log_path):
        if press.judged_ms:
            _widen(judged, press.index, float(press.judged_ms), float(press.judged_ms))
    if not judged:
        return planned, (f"press times: planned, from the schedule (press_reach); "
                         f"the press log {press_log_path} has no judged_ms on any "
                         f"row (a keys-route log, or one from before the frame pick)")
    reach = dict(planned)
    reach.update(judged)
    kept = sorted(set(planned) - set(judged))
    kept_text = (f"; planned times from the schedule for the {len(kept)} chords "
                 f"with no judged time (first: chord {kept[0]})" if kept else "")
    return reach, (f"press times: the game's judged times (judged_ms) from "
                   f"{press_log_path} for {len(judged)} chords{kept_text}")

def header_int(path: str, name: str) -> int:
    """The value a C++ header gives `name` in an `inline constexpr int`
    line. Raises ValueError when the header holds no such line, so a renamed
    or moved constant stops the script instead of leaving it a guess."""
    with open(path, encoding="utf-8") as f:
        text = f.read()
    found = re.findall(
        rf"^\s*inline\s+constexpr\s+int\s+{re.escape(name)}\s*=\s*(\d+)\s*;", text, re.M)
    if len(found) != 1:
        raise ValueError(f"{path} gives {name} as an inline constexpr int "
                         f"{len(found)} times, not once")
    return int(found[0])


TIMING_H = os.path.join(_REPO_ROOT, "src", "core", "timing.h")


@functools.cache
def sp_multiplier() -> int:
    """Hydra's Star Power multiplier, read from its owner,
    kStarPowerMultiplier in src/core/timing.h. It is read on first use, not
    at import, so code that imports this module from a copy of tools/ with no
    src/ beside it (the ch_mcp worker test's copy) still imports."""
    return header_int(TIMING_H, "kStarPowerMultiplier")

# The game's full meter in units per tick of the chart's resolution: SP-11 in
# docs/clone-hero/05-star-power.md. D319 item 2 checks sp_max against it, and
# D324 item 4 has the report show it beside sp_max.
GAME_FULL_METER_PER_RESOLUTION = 30

# Which sp_amount and sp_max columns to read by default. The amount and the
# maximum are 64-bit by item 5 of "Things that surprised me" in
# `git show 5fbe71ae:docs/audit/ch-evidence.md`, and by the Il2Cpp dump
# (results/overlay-spike/il2cpp-fields.md); --width 32 stays for a run that
# says otherwise.
# The flag is read from sp_active_byte because +0x42 is a one-byte bool (the
# bytes after it are other flags), so sp_active_u32 would mix them in.
DEFAULT_WIDTH = 64


def column_names(width: int = DEFAULT_WIDTH) -> tuple:
    """The (amount, maximum) watch-row column names for a width in bits."""
    return f"sp_amount_u{width}", f"sp_max_u{width}"

# The plan names four phrases as the expected fill of the meter, so a full
# rise is printed beside sp_max divided by this.
PHRASES_PER_FULL_METER = 4


# --------------------------------------------------------------------------
# Inputs


def _number(text: str):
    """A CSV cell as an int when it is a whole number, else a float."""
    try:
        return int(text)
    except ValueError:
        return float(text)


def load_watch_rows(path: str) -> list:
    """The watcher CSV's rows as dicts of numbers, keyed by WATCH_COLUMNS. A
    log written before the clock columns existed loads with them NaN, and a
    saved log's older column names are read through overlay_logs.watch_header."""
    with open(path, newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        have = watch_header(reader.fieldnames or ())
        reader.fieldnames = list(have)
        missing = [c for c in WATCH_COLUMNS_WITHOUT_LATE_GROUPS if c not in have]
        if missing:
            raise ValueError(f"{path} lacks the watcher columns {missing}")
        return [{c: _number(r[c]) if c in have else math.nan
                 for c in WATCH_COLUMNS} for r in reader]


def load_score(path: str) -> dict:
    """The `hydra_replay score` JSON as written."""
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def game_full_meter(resolution: int) -> int:
    """The game's full Star Power meter for a chart of this resolution (SP-11)."""
    return GAME_FULL_METER_PER_RESOLUTION * resolution


# --------------------------------------------------------------------------
# The comparison


ON_MARK = "on   "
OFF_MARK = "OFF  "


@dataclass
class Report:
    """The report's lines. A check's line is marked on or OFF the path; the
    marks are clues and decide nothing (D354 item 6). `off_phrase_ends` holds
    the score `index` of each phrase-end chord whose rise line is marked OFF,
    in the order the lines were made, so a reader never parses the text."""
    lines: list = field(default_factory=list)
    on_path: int = 0
    off_path: int = 0
    off_phrase_ends: list = field(default_factory=list)

    def check(self, on: bool, text: str, phrase_end: int | None = None) -> None:
        """Add a marked line; `phrase_end` is the chord index of the phrase
        end the line is about, recorded when the line is OFF."""
        self.lines.append((ON_MARK if on else OFF_MARK) + text)
        if not on and phrase_end is not None:
            self.off_phrase_ends.append(phrase_end)
        if on:
            self.on_path += 1
        else:
            self.off_path += 1

    def note(self, text: str) -> None:
        self.lines.append(text)

    def text(self) -> str:
        return "\n".join(self.lines)


@dataclass
class _Activation:
    number: int          # 1-based, in the order the game made them
    flip_row: int        # first row with the flag set
    drop_row: int | None  # first row after it with the flag clear, if any


def _ms(row: dict) -> float:
    return C.s_to_ms(row["clock_s"])


def format_ms(ms: float) -> str:
    """A time in ms as the report prints it."""
    return f"{ms:.1f} ms"


def _chord_label(chord: dict) -> str:
    return f"chord {chord['index']} (tick {chord['tick']}, {format_ms(chord['ms'])})"


def is_active(row: dict) -> bool:
    """Whether a watch row has the Star Power flag set."""
    return row["sp_active_byte"] != 0


def find_activations(rows: list) -> list:
    """Each run of rows with the flag set, entered from a row with it clear,
    and a run already set at the first row (flip_row 0: the watch started
    after that activation began)."""
    found = []
    i = 0
    while i < len(rows):
        if is_active(rows[i]) and (i == 0 or not is_active(rows[i - 1])):
            drop = None
            for k in range(i + 1, len(rows)):
                if not is_active(rows[k]):
                    drop = k
                    break
            found.append(_Activation(len(found) + 1, i, drop))
            i = drop if drop is not None else len(rows)
        else:
            i += 1
    return found


class Rise(NamedTuple):
    """One rise of the Star Power amount between two consecutive rows."""
    ms: float      # the clock of the row the new amount shows on
    before: int
    after: int

    @property
    def size(self) -> int:
        return self.after - self.before


def _rise_rows(rows: list, amount_col: str) -> list:
    """The index of every row whose amount is above the row before it. This is
    the one place that says what a rise is."""
    return [i for i in range(1, len(rows))
            if rows[i][amount_col] > rows[i - 1][amount_col]]


def phrase_rises(rows: list, amount_col: str) -> list:
    """Every step up of the amount from one row to the next, as Rise tuples."""
    return [Rise(_ms(rows[i]), rows[i - 1][amount_col], rows[i][amount_col])
            for i in _rise_rows(rows, amount_col)]


def _inside(row: dict, start_ms: float, end_ms: float) -> bool:
    """Whether a row's clock lies in the window, both ends included."""
    return start_ms <= _ms(row) <= end_ms


def flips_between(rows: list, start_ms: float, end_ms: float) -> list:
    """The activations (find_activations) whose flip row's clock lies in the
    window."""
    return [a for a in find_activations(rows)
            if _inside(rows[a.flip_row], start_ms, end_ms)]


class GapSummary(NamedTuple):
    """What gap_summary found. With no gap every field but `count` is None."""
    count: int
    longest_ms: float | None
    from_ms: float | None  # the clock of the row before the first gap
    to_ms: float | None    # the clock of the row after the last gap


def gap_summary(rows: list, gap_ms: float,
                song_end_ms: float | None = None) -> GapSummary:
    """The gaps in wall time between consecutive rows that are longer than
    gap_ms. A gap of exactly gap_ms does not count. The watch writes a row
    only on a change, so a gap is a stretch with no new row, which a stalled
    watch and a stalled game both make.

    A gap counts only when both its rows have a clock at or below song_end_ms,
    the song's end (D255). That leaves out the wait after the song, which ends
    on the watch's final row for a stopped clock (sp_watch.watch). With no
    song_end_ms every row counts."""
    gaps = {i: C.s_to_ms(rows[i]["wall_s"] - rows[i - 1]["wall_s"])
            for i in range(1, len(rows))
            if song_end_ms is None
            or max(_ms(rows[i - 1]), _ms(rows[i])) <= song_end_ms}
    over = [i for i, gap in gaps.items() if gap > gap_ms]
    if not over:
        return GapSummary(0, None, None, None)
    return GapSummary(len(over), max(gaps[i] for i in over),
                      _ms(rows[over[0] - 1]), _ms(rows[over[-1]]))


def _check_phrase_rises(report: Report, rows: list, chords: list,
                        amount_col: str, max_col: str, reach: dict,
                        derived: _Derived | None = None) -> None:
    """A phrase-end chord's rise is the first rise that belongs to it: one
    inside its stretch, from its first press (`reach`, from run_reach) to
    where _stretch_end says the next chord's stretch starts. Each rise
    belongs to one chord, so two close phrase ends cannot take each other's.
    A phrase end with no rise whose meter was already full at its first press
    gets _full_meter_note instead of an OFF line."""
    derived = derived or _Derived(chords, reach, rows)
    used_steps = set()
    full_sizes = []
    rise_rows = _rise_rows(rows, amount_col)
    clocks = [_ms(r) for r in rows]
    for k, chord in enumerate(chords):
        if not chord["is_sp_phrase_end"]:
            continue
        lo = _first_press_ms(reach, chord)
        if lo is None:
            report.check(False, f"phrase rise after {_chord_label(chord)}: the schedule "
                         f"gives this phrase end no press, so no rise can be its own",
                         phrase_end=chord["index"])
            continue
        hi, _ = _stretch_end(chords, k, reach, derived)
        step = next((i for i in rise_rows if lo <= _ms(rows[i]) < hi), None)
        if step is None:
            full = _full_meter_note(rows, clocks, chord, lo, amount_col, max_col,
                                    used_steps)
            if full is not None:
                report.note(full)
                continue
            prev_press = _first_press_ms(reach, chords[k - 1]) if k > 0 else None
            hint = _early_rise_hint(rows, rise_rows, used_steps, prev_press, lo, amount_col)
            report.check(False, f"phrase rise after {_chord_label(chord)}: "
                         f"missing (no rise from {format_ms(lo)} up to "
                         f"{_stretch_end_text(chords, k, reach, derived)}){hint}",
                         phrase_end=chord["index"])
            continue
        used_steps.add(step)
        before = rows[step - 1][amount_col]
        after = rows[step][amount_col]
        size = after - before
        kind = "clamped" if after == rows[step][max_col] else "full"
        if kind == "full":
            full_sizes.append(size)
        during = ", during Star Power" if is_active(rows[step - 1]) else ""
        report.check(True, f"phrase rise after {_chord_label(chord)}: "
                     f"+{size} ({before} -> {after}) at {format_ms(_ms(rows[step]))}, "
                     f"{kind}{during}")
    sp_max = rows[0][max_col]
    quarter = sp_max / PHRASES_PER_FULL_METER
    if not full_sizes:
        report.note(f"Full rises: none; sp_max / {PHRASES_PER_FULL_METER} = {quarter:g}")
    elif len(set(full_sizes)) == 1:
        report.note(f"Full rises: all {full_sizes[0]} ticks; "
                    f"sp_max / {PHRASES_PER_FULL_METER} = {quarter:g}")
    else:
        sizes = ", ".join(str(s) for s in sorted(set(full_sizes)))
        report.note(f"Full rises: not all the same, sizes {sizes}; "
                    f"sp_max / {PHRASES_PER_FULL_METER} = {quarter:g}")


def _early_rise_hint(rows: list, rise_rows: list, used_steps: set,
                     before: float | None, lo: float, amount_col: str) -> str:
    """For a missing rise: the latest rise no phrase end took that shows in
    the chord before, from that chord's first press `before` up to this
    chord's first press `lo`, as text to append, or "" (also when there is no
    chord before, or the chord before has no press). Such a rise is often the chord's own, credited before the
    reach the report used (a press judged before its planned time)."""
    if before is None:
        return ""
    early = [i for i in rise_rows if i not in used_steps
             and before <= _ms(rows[i]) < lo]
    if not early:
        return ""
    i = early[-1]
    return (f"; a rise no phrase end took, +{rows[i][amount_col] - rows[i - 1][amount_col]} "
            f"at {format_ms(_ms(rows[i]))}, shows {lo - _ms(rows[i]):.2f} ms before "
            f"the search starts")


def _full_meter_note(rows: list, clocks: list, chord: dict, lo: float,
                     amount_col: str, max_col: str, used_steps: set) -> str | None:
    """The note for a phrase end with no rise when the last row at or before
    its first press `lo` shows the amount already at sp_max, so the phrase
    had no room to add any; None otherwise. The meter must have been full
    from the watch's first row or from a rise an earlier phrase end took
    (`used_steps`): a rise no phrase end took may be this chord's own, shown
    before the reach starts, so that stays a missing rise. It is a note with
    no on or OFF mark, because the score JSON carries no per-chord meter to
    say whether Hydra's path also expects no gain there."""
    k = bisect.bisect_right(clocks, lo) - 1
    if k < 0 or rows[k][amount_col] < rows[k][max_col]:
        return None
    since = k
    while since > 0 and rows[since - 1][amount_col] >= rows[since - 1][max_col]:
        since -= 1
    if since > 0 and since not in used_steps:
        return None
    return (f"Note: phrase rise after {_chord_label(chord)}: no room for a rise; the "
            f"meter was already full ({rows[k][amount_col]} of {rows[k][max_col]}) "
            f"before its first press at {format_ms(lo)}, full since "
            f"{format_ms(clocks[since])}. No mark: the score JSON has no "
            f"per-chord meter, so this report cannot say whether Hydra's path also "
            f"expects no gain here")


def _check_sp_max(report: Report, rows: list, max_col: str,
                  resolution: int, sp_bar_ticks) -> None:
    """Every row's sp_max against game_full_meter for the chart's resolution."""
    values = []
    for r in rows:
        if r[max_col] not in values:
            values.append(r[max_col])
    want = game_full_meter(resolution)
    beside = (f"the game's full meter {want} (resolution {resolution} x "
              f"{GAME_FULL_METER_PER_RESOLUTION})")
    if sp_bar_ticks is not None:
        beside += f"; sp_bar_ticks {sp_bar_ticks}"
    shown = ", ".join(str(v) for v in values)
    report.check(values == [want], f"sp_max {shown}; {beside}")


def _widest_lead(chords: list, reach: dict) -> float:
    """How far before its chord the earliest press in `reach` lands, over
    every chord. It reads every chord."""
    return max([0.0] + [c["ms"] - reach[c["index"]].earliest_ms
                        for c in chords if c["index"] in reach])


class _Derived:
    """What compare reads from the chords, the reach and the rows on every
    event, worked out once for one call of compare: each chord's ms, the
    widest early press, for each position the chord with the earliest first
    press among the chords from there on (_stretch_end), and the rows' clocks
    when they never go back. A full run asks for these once per game event,
    so a function that wants them takes this as `derived`; without it, it
    works them out itself, from the chords it was given."""

    def __init__(self, chords: list, reach: dict, rows: list | None = None):
        self.ms = [c["ms"] for c in chords]
        self.lead = _widest_lead(chords, reach)
        # after[j]: the chord with the earliest first press among chords[j:]
        # (the first of equals), None when none has a press.
        self.after: list = [None] * (len(chords) + 1)
        best = None
        for j in range(len(chords) - 1, -1, -1):
            c = chords[j]
            if c["index"] in reach and (best is None or reach[c["index"]].earliest_ms
                                        <= reach[best["index"]].earliest_ms):
                best = c
            self.after[j] = best
        self.clocks = None
        if rows is not None:
            clocks = [_ms(r) for r in rows]
            if all(clocks[i] <= clocks[i + 1] for i in range(len(clocks) - 1)):
                self.clocks = clocks


def _landed_index(chords: list, chord_ms: list, at_ms: float, reach: dict,
                  derived: _Derived | None = None) -> int:
    """The position in `chords` of the chord a game event at `at_ms` belongs
    to, or -1 when it belongs to none: the latest chord whose first press
    (press_reach) is at or before the event (D354 item 4). A chord with no
    press has no first press, so no event belongs to it. This is the one
    place that says which chord an event belongs to. `derived` carries the
    widest early press when the caller asks about many events."""
    def too_late(chord: dict) -> bool:
        first = _first_press_ms(reach, chord)
        return first is None or first > at_ms
    # No chord after the one the widest early press reaches can qualify.
    lead = derived.lead if derived is not None else _widest_lead(chords, reach)
    i = bisect.bisect_right(chord_ms, at_ms + lead) - 1
    while i >= 0 and too_late(chords[i]):
        i -= 1
    return i


def _first_press_ms(reach: dict, chord: dict) -> float | None:
    """The song time of `chord`'s first press in `reach`, or None for a chord
    the reach holds no press of (schedule_json in tools/replay_schedule.cpp
    says which chords get none)."""
    found = reach.get(chord["index"])
    return None if found is None else found.earliest_ms


def _landed_chord(chords: list, chord_ms: list, at_ms: float, reach: dict,
                  derived: _Derived | None = None):
    """The chord _landed_index gives for an event at `at_ms`, or None."""
    i = _landed_index(chords, chord_ms, at_ms, reach, derived)
    return chords[i] if i >= 0 else None


def _stretch_end(chords: list, k: int, reach: dict,
                 derived: _Derived | None = None) -> tuple:
    """Where the stretch of events that belong to the chord at position `k`
    (-1: to no chord) ends, as (ms, chord): the earliest first press among
    the chords after it, since from that press on _landed_index gives a later
    chord. (math.inf, None) for the song's last chord, or when no chord after
    it has a press, whose stretch runs to the last row."""
    if derived is None:
        derived = _Derived(chords, reach)
    nxt = derived.after[k + 1]
    if nxt is None:
        return math.inf, None
    return reach[nxt["index"]].earliest_ms, nxt


def _stretch_end_text(chords: list, k: int, reach: dict,
                      derived: _Derived | None = None) -> str:
    """_stretch_end as the report prints it."""
    end_ms, nxt = _stretch_end(chords, k, reach, derived)
    if nxt is None:
        return "the last row"
    return f"chord {nxt['index']}'s first press at {format_ms(end_ms)}"


def _rows_until(rows: list, start_row: int, end_ms: float,
                clocks: list | None = None) -> list:
    """The rows from `start_row` on whose clock is before `end_ms`. `clocks`,
    the rows' clocks when they never go back, finds the end by bisection."""
    if clocks is not None:
        return rows[start_row:max(start_row, bisect.bisect_left(clocks, end_ms, start_row))]
    return [r for r in rows[start_row:] if _ms(r) < end_ms]


def _check_activation(report: Report, rows: list, act: _Activation,
                      deact_ms: float | None, chords: list, reach: dict,
                      derived: _Derived | None = None) -> None:
    """One activation's checks. `deact_ms` is the path activation's
    `deact_ms` (its deactivation node), None when the path has no activation
    to match it. The doubling and the end time are looked for from the flip
    up to the next chord's first press, and the halving from the last active
    row up to the next chord's first press after the game's end time
    (_stretch_end)."""
    n = act.number
    flip = rows[act.flip_row]
    flip_ms = _ms(flip)
    derived = derived or _Derived(chords, reach, rows)
    chord_ms = derived.ms

    if act.flip_row == 0:
        report.check(False, f"  activation {n} was already on at the watch's first row "
                     f"({format_ms(flip_ms)}); its start was not seen")
        return
    flip_chord = _landed_index(chords, chord_ms, flip_ms, reach, derived)
    flip_end_ms, _ = _stretch_end(chords, flip_chord, reach, derived)
    window = _rows_until(rows, act.flip_row, flip_end_ms, derived.clocks)
    base = rows[act.flip_row - 1]["sp_mult_u32"]
    doubled = next((r for r in window if r["sp_mult_u32"] == base * sp_multiplier()), None)
    if doubled is not None:
        report.check(True, f"  activation {n} multiplier doubles: {base} -> "
                     f"{doubled['sp_mult_u32']} at {format_ms(_ms(doubled))}")
    else:
        seen = sorted({r["sp_mult_u32"] for r in window})
        report.check(False, f"  activation {n} multiplier doubles: {base} before, "
                     f"{seen} up to {_stretch_end_text(chords, flip_chord, reach)}, "
                     f"expected {base * sp_multiplier()}")

    ahead = next((r for r in window if is_active(r) and r["sp_end_s"] > r["clock_s"]), None)
    if ahead is not None:
        report.check(True, f"  activation {n} end time ahead of the clock: end "
                     f"{format_ms(ahead['sp_end_s'] * 1000)}, clock {format_ms(_ms(ahead))}")
    else:
        report.check(False, f"  activation {n} end time ahead of the clock: end "
                     f"{format_ms(flip['sp_end_s'] * 1000)}, clock {format_ms(flip_ms)}")

    if act.drop_row is None:
        last = rows[-1]
        report.check(False, f"  activation {n} flag clears at the end: still set at "
                     f"the last row ({format_ms(_ms(last))}), end time "
                     f"{format_ms(last['sp_end_s'] * 1000)}")
        return
    last_active = rows[act.drop_row - 1]
    end_ms = last_active["sp_end_s"] * 1000
    if last_active["sp_end_s"] != flip["sp_end_s"]:
        report.note(f"  activation {n} end time moved while active: "
                    f"{format_ms(flip['sp_end_s'] * 1000)} at the start, {format_ms(end_ms)} at the end")
    drop_ms = _ms(rows[act.drop_row])
    # `deact_ms` is the deactivation node, not where Star Power ends as
    # played, so this line names it so and carries no mark (open list S1 of
    # docs/superpowers/plans/2026-11-26-run-tool-compare-fixes.md).
    clears = f"  activation {n} flag clears, against Hydra's deactivation node: "
    if deact_ms is None:
        report.note(clears + f"no path activation to compare with; flag 0 at "
                    f"{format_ms(drop_ms)}")
    else:
        report.note(clears + f"Hydra {format_ms(deact_ms)}, flag 0 at "
                    f"{format_ms(drop_ms)}, difference {drop_ms - deact_ms:+.1f} ms")

    held = last_active["sp_mult_u32"]
    end_chord = _landed_index(chords, chord_ms, end_ms, reach, derived)
    end_stretch_ms, _ = _stretch_end(chords, end_chord, reach, derived)
    near_end = _rows_until(rows, act.drop_row - 1, end_stretch_ms, derived.clocks)
    halved = next((r for r in near_end if r["sp_mult_u32"] * sp_multiplier() == held), None)
    if halved is not None:
        report.check(True, f"  activation {n} multiplier halves at the end: {held} -> "
                     f"{halved['sp_mult_u32']} at {format_ms(_ms(halved))}")
    else:
        seen = sorted({r["sp_mult_u32"] for r in near_end})
        report.check(False, f"  activation {n} multiplier halves at the end: {held} "
                     f"before, {seen} up to "
                     f"{_stretch_end_text(chords, end_chord, reach, derived)}")


def _check_end_chord(report: Report, rows: list, act: _Activation, want: dict,
                     chords: list, reach: dict,
                     derived: _Derived | None = None) -> None:
    """The last chord the game paid inside this Star Power against Hydra's
    deactivation chord (D319 item 2). The game's is the chord the game's end
    time belongs to (_landed_chord); Hydra's is the last chord its score JSON
    marks `in_sp` from act_tick to deact_tick."""
    n = act.number
    hydra = [c for c in chords
             if c["in_sp"] and want["act_tick"] <= c["tick"] <= want["deact_tick"]]
    if not hydra:
        report.check(False, f"  activation {n} end chord: Hydra pays no chord inside "
                     f"Star Power from tick {want['act_tick']} to {want['deact_tick']}")
        return
    deact = hydra[-1]
    if act.drop_row is None:
        report.check(False, f"  activation {n} end chord: the flag never cleared; "
                     f"Hydra's deactivation: {_chord_label(deact)}")
        return
    end_ms = C.s_to_ms(rows[act.drop_row - 1]["sp_end_s"])
    derived = derived or _Derived(chords, reach)
    game = _landed_chord(chords, derived.ms, end_ms, reach, derived)
    game_text = _chord_label(game) if game is not None else "none"
    report.check(game is not None and game["index"] == deact["index"],
                 f"  activation {n} end chord: game end {format_ms(end_ms)}, the game's "
                 f"last chord inside: {game_text}; Hydra's deactivation: "
                 f"{_chord_label(deact)}, difference {end_ms - deact['ms']:+.1f} ms")


def _check_activations(report: Report, rows: list, score: dict,
                       reach: dict, derived: _Derived | None = None) -> float | None:
    """The per-activation checks. Returns the clock ms at which the game's
    activations first part from the path's, or None when they never do."""
    chords = score["chords"]
    derived = derived or _Derived(chords, reach, rows)
    chord_ms = derived.ms
    by_tick = {c["tick"]: c for c in chords}
    path = score["activations"]
    game = find_activations(rows)

    parted_ms = None
    for k in range(max(len(game), len(path))):
        want = path[k] if k < len(path) else None
        want_chord = by_tick.get(want["act_tick"]) if want else None
        want_tick = want["act_tick"] if want else "none"

        if k >= len(game):
            report.check(False, f"path activation {k + 1} (act_tick {want_tick}): "
                         f"the game made no activation")
            if parted_ms is None and want_chord is not None:
                parted_ms = want_chord["ms"]
            continue

        act = game[k]
        flip_ms = _ms(rows[act.flip_row])
        report.note(f"Activation {act.number} at clock {format_ms(flip_ms)}:")
        _check_activation(report, rows, act, want["deact_ms"] if want else None,
                          chords, reach, derived)

        landed = _landed_chord(chords, chord_ms, flip_ms, reach, derived)
        landed_tick = landed["tick"] if landed else None
        if want is not None and landed_tick == want["act_tick"]:
            report.check(True, f"  activation {act.number} on the path's chord: "
                         f"{_chord_label(landed)}")
            _check_end_chord(report, rows, act, want, chords, reach, derived)
            continue

        landed_text = (f"tick {landed_tick}" if landed is not None
                       else "no chord pressed at or before the flag turned on")
        report.check(False, f"  activation {act.number} not on the path's chord: "
                     f"game {landed_text}, path act_tick {want_tick}")
        if parted_ms is None:
            candidates = [flip_ms]
            if want_chord is not None:
                candidates.append(want_chord["ms"])
            parted_ms = min(candidates)
    return parted_ms


def _expected_multipliers(chord: dict) -> set:
    factor = sp_multiplier() if chord["in_sp"] else 1
    return {chord["multiplier"] * factor, chord["multiplier_after"] * factor}


def _points_landed_row(rows: list, clocks: list, chord: dict) -> int | None:
    """The first row at or after `chord`'s ms whose score rose
    (engine.pressed_input_hit) from the last row before that ms, or None when
    there is no row before it or the score never rises after it."""
    start = bisect.bisect_left(clocks, chord["ms"])
    if start == 0:
        return None
    before = rows[start - 1]["score"]
    return next((k for k in range(start, len(rows))
                 if pressed_input_hit(before, rows[k]["score"])), None)


def _check_multipliers(report: Report, rows: list, chords: list,
                       parted_ms, reach: dict) -> None:
    """The game's multiplier after each chord is credited, read on the last
    row before the next chord, against Hydra's for that chord. The song's last
    chord has no next chord, so it is read on the row _points_landed_row
    finds, or, when that finds none, on the last row before the watcher's
    final row. One chord of
    lag either way is allowed, because a 4 ms poll can land on either side of
    a credit. A chord with no row from its first press (press_reach) on is
    not compared, and nor is a chord with no press."""
    clocks = [_ms(r) for r in rows]
    compared = matched = 0
    first_fail = None
    fails = 0
    skipped_before = 0
    unpressed = 0
    stopped_at = None
    for i, chord in enumerate(chords):
        landed = _points_landed_row(rows, clocks, chord) if i + 1 == len(chords) else None
        if i + 1 < len(chords):
            sample_ms = chords[i + 1]["ms"]
        elif landed is not None:
            sample_ms = clocks[landed]
        else:
            sample_ms = clocks[-1]
        if parted_ms is not None and sample_ms >= parted_ms:
            stopped_at = chord
            break
        j = landed if landed is not None else bisect.bisect_left(clocks, sample_ms) - 1
        first = _first_press_ms(reach, chord)
        if first is None:
            unpressed += 1
            continue
        if j < 0 or clocks[j] < first:
            skipped_before += 1
            continue
        game = rows[j]["sp_mult_u32"]
        accepted = set()
        for n in (i - 1, i, i + 1):
            if 0 <= n < len(chords):
                accepted |= _expected_multipliers(chords[n])
        compared += 1
        if game in accepted:
            matched += 1
            continue
        fails += 1
        if first_fail is None:
            state = "in Star Power" if chord["in_sp"] else "not in Star Power"
            want = chord["multiplier"] * (sp_multiplier() if chord["in_sp"] else 1)
            first_fail = (f"{_chord_label(chord)}: game {game}, expected {want} "
                          f"(multiplier {chord['multiplier']}, {state})")
    if fails:
        report.check(False, f"multiplier at each chord: first mismatch at {first_fail}; "
                     f"{matched} of {compared} chords match")
    else:
        report.check(compared > 0, f"multiplier at each chord: {matched} of {compared} "
                     f"chords match (one chord of lag allowed)")
    if skipped_before:
        report.note(f"Multiplier not compared on {skipped_before} chords with no "
                    f"watcher row between them and the next chord")
    if unpressed:
        report.note(f"Multiplier not compared on {unpressed} chords the schedule gives "
                    f"no press, since no press credits them")
    if stopped_at is not None:
        parted = _landed_chord(chords, [c["ms"] for c in chords], parted_ms, reach)
        where = (f"chord {parted['index']}" if parted is not None
                 else "a point no chord reaches")
        report.note(f"Multiplier not compared from chord {stopped_at['index']} on: "
                    f"each chord's multiplier is read at the next chord's time, and "
                    f"from chord {stopped_at['index']}'s reading on, the game is off "
                    f"the path. It parts at {where}: "
                    f"the game's activations part from the path at {format_ms(parted_ms)}")


def _slip_note(report: Report, chords: list, parted_ms, reach: dict) -> None:
    """A note at the point _check_activations says the game's activations
    part from the path, saying what that does to the missed notes after it.
    It is a note only, with no on or OFF mark. The chord named is the one
    _landed_chord gives for parted_ms."""
    if parted_ms is None:
        return
    chord_ms = [c["ms"] for c in chords]
    chord = _landed_chord(chords, chord_ms, parted_ms, reach)
    where = (_chord_label(chord) if chord is not None
             else f"the chord at {format_ms(parted_ms)}")
    report.note(f"Missed notes from {where} on may all come from this one slip. "
                f"From here the game's Star Power is not the path's, so the fills "
                f"the path skips are not fills in the game, and a gem the player "
                f"leaves unhit on one counts as a missed note. "
                f"Count them as one cause, not one each.")


def compare(rows: list, score: dict, *, resolution: int | None = None,
            sp_bar_ticks: int | None = None, width: int = DEFAULT_WIDTH,
            reach: dict, reach_source: str = PLANNED_REACH_SOURCE,
            stop: str | None = None, stop_message: str = "") -> Report:
    """Every check over the watcher rows and the score JSON, as a Report whose
    first line is clues_line. `reach` and `reach_source` are run_reach's
    pair for the same path's schedule file and the run's press log; a bare
    press_reach goes with the default source line. `stop` and `stop_message`
    are the run's RunResult.stop and .message, read by
    score_compare.stop_check. Raises ValueError with no resolution, because
    sp_max is checked against it, and (_check_presses) when a chord of the
    score JSON has no press in `reach`."""
    if resolution is None:
        raise ValueError("no chart resolution given; sp_max is checked against "
                         "the game's full meter for it (SP-11)")
    _check_presses(score["chords"], reach)
    report = Report()
    _compare_into(report, rows, score, resolution, sp_bar_ticks, width, reach,
                  stop, stop_message)
    report.lines.insert(1, reach_source)
    report.lines.insert(0, clues_line(report))
    return report


def clues_line(report: Report) -> str:
    """The report's first line: how many lines are on and OFF the path, and
    that they decide nothing."""
    return (f"Clues: {report.on_path} on the path, {report.off_path} off it; these "
            f"lines decide nothing (ch_compare gives the pass)")


def _check_presses(chords: list, reach: dict) -> None:
    """Raises ValueError naming the first chord with no press in `reach`, and
    how many more there are, since every search starts at a chord's press."""
    missing = [c["index"] for c in chords if c["index"] not in reach]
    if missing:
        more = f" (and {len(missing) - 1} more)" if len(missing) > 1 else ""
        raise ValueError(f"the schedule has no press for chord {missing[0]}{more}")


def _compare_into(report: Report, rows: list, score: dict, resolution: int,
                  sp_bar_ticks, width: int, reach: dict, stop, stop_message: str) -> None:
    amount_col, max_col = column_names(width)
    chords = score["chords"]
    report.note(f"Star Power comparison: {len(rows)} watcher rows, {len(chords)} "
                f"chords, {len(score['activations'])} path activations, width {width}")
    stop_ok, stop_line = stop_check(stop, stop_message)
    report.check(stop_ok, stop_line)
    if not rows:
        report.check(False, "watcher rows: the CSV has none")
        return
    for i in range(1, len(rows)):
        if rows[i]["clock_s"] < rows[i - 1]["clock_s"]:
            report.note(f"Note: the clock went back at row {i + 1} "
                        f"({format_ms(_ms(rows[i - 1]))} -> {format_ms(_ms(rows[i]))}); "
                        f"the checks assume one pass through the song")
            break

    derived = _Derived(chords, reach, rows)
    _check_phrase_rises(report, rows, chords, amount_col, max_col, reach, derived)
    _check_sp_max(report, rows, max_col, resolution, sp_bar_ticks)
    parted_ms = _check_activations(report, rows, score, reach, derived)
    _check_multipliers(report, rows, chords, parted_ms, reach)
    _slip_note(report, chords, parted_ms, reach)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("watch_csv", help="the sp_watch.py CSV")
    ap.add_argument("score_json", help="hydra_replay score --path JSON of the reference path")
    ap.add_argument("--resolution", type=int, required=True,
                    help="the chart's Resolution from its [Song] section; sp_max "
                         "is checked against the game's full meter for it")
    ap.add_argument("--stop", default=None,
                    help="the run's stop reason (play_chart's RunResult.stop); "
                         "without it the run-end line is OFF")
    ap.add_argument("--stop-message", default="",
                    help="the run's RunResult.message")
    ap.add_argument("--sp-bar-ticks", type=int, default=None,
                    help="sp_bar_ticks from the game's scorestats.json")
    ap.add_argument("--width", type=int, choices=(32, 64), default=DEFAULT_WIDTH,
                    help="which sp_amount and sp_max columns to read")
    ap.add_argument("--schedule", required=True,
                    help="the same path's hydra_replay schedule JSON, which gives "
                         "each chord's planned press times")
    ap.add_argument("--press-log", default=None,
                    help="the run's press log (press-<n>.csv); its judged_ms "
                         "times replace the planned ones (run_reach)")
    args = ap.parse_args(argv)
    try:
        reach, source = run_reach(args.schedule, args.press_log)
        report = compare(load_watch_rows(args.watch_csv), load_score(args.score_json),
                         resolution=args.resolution, sp_bar_ticks=args.sp_bar_ticks,
                         width=args.width, reach=reach, reach_source=source,
                         stop=args.stop, stop_message=args.stop_message)
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        print(not_compared_line(e))
        return 2
    print(report.text())
    return 0


if __name__ == "__main__":
    sys.exit(main())
