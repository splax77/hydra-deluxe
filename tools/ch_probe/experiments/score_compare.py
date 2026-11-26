"""Compare the game's score in a press log with Hydra's points for each chord.

Inputs: the press log play_chart.py writes with --log (its columns are
overlay_logs.PRESS_LOG_COLUMNS; load_press_log also reads the older logs
overlay_logs names), the `hydra_replay score --path` JSON the run played, the
route the run pressed through and the run's stop reason. Pure logic: no
process, no game.

Nothing here decides whether a run passed: compare_scorestats.compare is
the one place that does (D354 item 6). Every line this tool prints is a
clue to where a run went off.

compare_scores sets the game's score step at each chord beside Hydra's
points for it (chord_points). A keyboard press carries no strike velocity,
so on the keys route a ghost or accent chord whose step differs is marked
apart from the other differences. The report also names the chords the log
has no row for and how the run ended (stop_check). The log's send column,
and an older log's `hit` column, are not read here.

The report prints the first difference with the two numbers, the counts,
the final totals side by side and the spread of the press times against the
chart (the clock at the read before the send minus the chord's ms).

Usage:
    python tools\\ch_probe\\experiments\\score_compare.py <press.csv> <score.json>
        --route kit|keys --stop <RunResult.stop> [--stop-message <text>]

Exits 0 once the report has printed.
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import statistics
import sys
from dataclasses import dataclass
from typing import List, Optional, Sequence, TextIO

_REPO_ROOT = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "..")
)
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe.experiments.overlay_logs import (
    FRAME_PICK_PRESS_COLUMNS, IN_GAME_PRESS_COLUMNS, KEYS_PRESS_COLUMNS, KIT_PRESS_COLUMNS,
    PLAYER_PRESS_COLUMNS, PRESS_COLUMNS_BEFORE_FRAME_PICK, PRESS_COLUMNS_BEFORE_IN_GAME, PRESS_COLUMNS_BEFORE_TIMING, PRESS_COLUMNS_WITH_HIT,
    PRESS_COLUMNS_WITHOUT_PLAYER, PRESS_COLUMNS_WITHOUT_RETIME, PRESS_COLUMNS_WITHOUT_WALL,
    PRESS_LOG_COLUMNS, RETIME_PRESS_COLUMNS, TIMING_PRESS_COLUMNS, WALL_PRESS_COLUMNS)
from tools.ch_probe.experiments.play_chart import ROUTE_KEYS, ROUTE_KIT, STOP_DONE

# The words hydra_replay writes in a note's "dynamic" for a ghost and an
# accent; dynamic_str in src/core/model.cpp owns them.
_DYNAMIC_WORDS = ("ghost", "accent")

# The older press logs overlay_logs names (KEYS_PRESS_COLUMNS,
# PRESS_COLUMNS_WITHOUT_WALL, PRESS_COLUMNS_WITHOUT_PLAYER,
# PRESS_COLUMNS_WITHOUT_RETIME, PRESS_COLUMNS_WITH_HIT,
# PRESS_COLUMNS_BEFORE_TIMING, PRESS_COLUMNS_BEFORE_IN_GAME,
# PRESS_COLUMNS_BEFORE_FRAME_PICK) load too, with the missing columns blank.


@dataclass(frozen=True)
class Press:
    """One press-log row. The kit, wall, player, retime, timing, in-game and
    frame-pick fields keep the log's text as written; they are blank for a
    keys-route run (kit fields), for a row they do not apply to (player,
    retime, timing, in-game and frame-pick fields) and for a log from before
    the column existed. The score check reads none of the player, retime,
    timing, in-game or frame-pick fields.
    The log's send column, and an older log's `hit`, are left out."""
    index: int
    chart_ms: float
    clock_ms_at_press: float
    score_before: int
    score_after: int
    down_frame: str = ""
    up_frame: str = ""
    down_ms: str = ""
    up_ms: str = ""
    wall_s_at_read: str = ""
    wall_s_at_reply: str = ""
    scored_between: str = ""
    end_read_ms: str = ""
    probe: str = ""
    retimed: str = ""
    wait_read_max_ms: str = ""
    wait_oversleep_max_ms: str = ""
    press_took_ms: str = ""
    reply_check_took_ms: str = ""
    end_read_took_ms: str = ""
    score_read_took_ms: str = ""
    prev_handoff_took_ms: str = ""
    frame_gap_ms: str = ""
    agent_note: str = ""
    step_ms: str = ""
    predicted_judge_ms: str = ""
    judged_ms: str = ""


@dataclass(frozen=True)
class HydraChord:
    """One chord of the score JSON: its `index`, Hydra's running total after
    it as the game's counter shows it (`cum_onscreen_total`;
    ReplayChord::cum_onscreen_total in src/core/replay.h says how a solo's
    bonus lands in it), and whether any of its notes is a ghost or an
    accent."""
    index: int
    total: int
    ghost_or_accent: bool


def load_press_log(path: str) -> List[Press]:
    """The press log's rows. Raises ValueError when the header is not
    PRESS_LOG_COLUMNS or one of the older headers this module names."""
    accepted = (PRESS_LOG_COLUMNS, PRESS_COLUMNS_BEFORE_FRAME_PICK,
                PRESS_COLUMNS_BEFORE_IN_GAME, PRESS_COLUMNS_BEFORE_TIMING,
                PRESS_COLUMNS_WITH_HIT, PRESS_COLUMNS_WITHOUT_RETIME,
                PRESS_COLUMNS_WITHOUT_PLAYER, PRESS_COLUMNS_WITHOUT_WALL, KEYS_PRESS_COLUMNS)
    with open(path, encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        if tuple(reader.fieldnames or ()) not in accepted:
            raise ValueError(
                f"{path}: header {reader.fieldnames} is not "
                + " or ".join(str(list(a)) for a in accepted))
        return [Press(int(row["index"]), float(row["chart_ms"]),
                      float(row["clock_ms_at_press"]), int(row["score_before"]),
                      int(row["score_after"]),
                      **{c: row.get(c) or ""
                         for c in KIT_PRESS_COLUMNS + WALL_PRESS_COLUMNS
                         + PLAYER_PRESS_COLUMNS + RETIME_PRESS_COLUMNS
                         + TIMING_PRESS_COLUMNS + IN_GAME_PRESS_COLUMNS
                         + FRAME_PICK_PRESS_COLUMNS})
                for row in reader]


def chords_from_score(score: dict) -> List[HydraChord]:
    """The chords of a parsed score JSON, in its order."""
    return [HydraChord(c["index"], c["cum_onscreen_total"],
                       any(n["dynamic"] in _DYNAMIC_WORDS for n in c["notes"]))
            for c in score["chords"]]


def chord_points(chords: Sequence[HydraChord]) -> dict:
    """{chord index: Hydra's points for it}: the chord's `total` minus the
    chord's before it in the score JSON (0 before the first)."""
    return {c.index: c.total - (chords[i - 1].total if i > 0 else 0)
            for i, c in enumerate(chords)}


# --- the score step -------------------------------------------------------------

@dataclass(frozen=True)
class ChordStep:
    """The score step at one chord. `status` is "equal" (the step equals
    Hydra's points), "ghost_accent" (it does not, on a keys-route chord with a
    ghost or accent note) or "differs". `game` is the game's step and `hydra`
    Hydra's points; `score_after` is the game's score after the chord."""
    index: int
    game: int
    hydra: int
    score_after: int
    status: str
    ghost_or_accent: bool


def compare_scores(presses: Sequence[Press], chords: Sequence[HydraChord],
                   route: str) -> List[ChordStep]:
    """One step per chord the log has rows for, in log order. Consecutive
    rows with one index are one chord (a split chord has a row per press):
    the game's step is the score after its last row minus the score before
    its first, and Hydra's points are chord_points'. Raises ValueError for a
    press whose index is not in the score JSON and for a route that is
    neither ROUTE_KEYS nor ROUTE_KIT."""
    if route not in (ROUTE_KEYS, ROUTE_KIT):
        raise ValueError(f"route {route!r} is neither {ROUTE_KEYS!r} nor {ROUTE_KIT!r}")
    by_index = {c.index: c for c in chords}
    hydra = chord_points(chords)
    steps: List[ChordStep] = []
    k = 0
    while k < len(presses):
        first = presses[k]
        if first.index not in by_index:
            raise ValueError(f"press for chord index {first.index} is not in the score JSON")
        last = k
        while last + 1 < len(presses) and presses[last + 1].index == first.index:
            last += 1
        chord = by_index[first.index]
        points = hydra[first.index]
        step = presses[last].score_after - first.score_before
        if step == points:
            status = "equal"
        elif route == ROUTE_KEYS and chord.ghost_or_accent:
            status = "ghost_accent"
        else:
            status = "differs"
        steps.append(ChordStep(first.index, step, points, presses[last].score_after,
                               status, chord.ghost_or_accent))
        k = last + 1
    return steps


def stop_check(stop: Optional[str], message: str = "") -> tuple:
    """(whether the run reached the song's end, the line saying how it
    ended). Only STOP_DONE, play_chart's stop for a run that reached the
    song's end, gives true; a stop that was not given gives false. The line
    carries no verdict word: sp_compare counts the true or false as a clue.
    `message` is the run's RunResult.message, printed beside a stop that is
    not STOP_DONE."""
    if stop is None:
        return False, "run end: the run's stop reason was not given"
    if stop == STOP_DONE:
        return True, "run end: the run reached the song's end"
    why = f": {message}" if message else ""
    return False, f"run end: the run stopped before the song's end ({stop}){why}"


# --- the press-time spread ----------------------------------------------------------

def press_offsets_ms(presses: Sequence[Press]) -> List[float]:
    """The clock at the read before each send minus the chord's chart ms."""
    return [p.clock_ms_at_press - p.chart_ms for p in presses]


def spread(values: Sequence[float]) -> tuple:
    """(median, 5th percentile, 95th percentile). The percentiles are
    statistics.quantiles' "inclusive" cut points."""
    if len(values) == 1:
        return values[0], values[0], values[0]
    cuts = statistics.quantiles(values, n=20, method="inclusive")
    return statistics.median(values), cuts[0], cuts[-1]


# --- the report ---------------------------------------------------------------------

# The report's first line.
DECIDES_NOTHING = ("Clues: these lines decide nothing "
                   "(ch_compare gives the pass)")

def report(presses: Sequence[Press], score: dict, out: Optional[TextIO] = None, *,
           route: str, stop: Optional[str], stop_message: str = "") -> None:
    """Print every clue, under a first line saying they decide nothing, the
    run's end next."""
    out = sys.stdout if out is None else out
    print(DECIDES_NOTHING, file=out)
    print(stop_check(stop, stop_message)[1], file=out)
    if not presses:
        print("the press log has no rows", file=out)
        return
    chords = chords_from_score(score)
    steps = compare_scores(presses, chords, route)

    if route == ROUTE_KEYS:
        print("Step at each ghost or accent chord (keys route: these may differ):",
              file=out)
        for s in steps:
            if s.ghost_or_accent:
                print(f"  chord index {s.index}: game {s.game:+d}, Hydra {s.hydra:+d}",
                      file=out)

    differs = [s for s in steps if s.status == "differs"]
    counts = {status: sum(1 for s in steps if s.status == status)
              for status in ("equal", "ghost_accent", "differs")}
    print(f"\nScore step at {len(steps)} chords: {counts['equal']} equal to Hydra's "
          f"points, {counts['ghost_accent']} different at a ghost or accent chord on "
          f"the keys route, {counts['differs']} different elsewhere", file=out)
    if differs:
        d = differs[0]
        print(f"first difference: score step at chord index {d.index}: game {d.game:+d}, "
              f"Hydra {d.hydra:+d}", file=out)
    else:
        print("score step: every chord's step equals Hydra's points", file=out)

    pressed = {s.index for s in steps}
    unplayed = [c.index for c in chords if c.index not in pressed]
    if unplayed:
        shown = ", ".join(str(i) for i in unplayed[:10])
        more = f" and {len(unplayed) - 10} more" if len(unplayed) > 10 else ""
        print(f"chords with no press-log row: {len(unplayed)} of {len(chords)} "
              f"(chord index {shown}{more})", file=out)
    else:
        print(f"every chord has a press-log row ({len(chords)} chords)", file=out)

    last = steps[-1]
    print(f"Final: game {last.score_after} after chord index {last.index}; "
          f"Hydra's whole-chart total {score['final']['total']}", file=out)

    median, p5, p95 = spread(press_offsets_ms(presses))
    print(f"\nClock at the read before the send minus chart ms: median {median:+.2f}, "
          f"5th percentile {p5:+.2f}, 95th percentile {p95:+.2f} "
          f"({len(presses)} presses)", file=out)


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Compare a press log's scores with a hydra_replay score JSON.")
    parser.add_argument("press_log", help="the CSV play_chart.py --log wrote")
    parser.add_argument("score_json", help="the hydra_replay score JSON it played")
    parser.add_argument("--route", required=True, choices=(ROUTE_KIT, ROUTE_KEYS),
                        help="the route the run pressed through")
    parser.add_argument("--stop", default=None,
                        help="the run's stop reason (play_chart's RunResult.stop); "
                             "without it the run-end line says it was not given")
    parser.add_argument("--stop-message", default="",
                        help="the run's RunResult.message, printed beside the stop")
    args = parser.parse_args(argv)
    presses = load_press_log(args.press_log)
    with open(args.score_json, encoding="utf-8") as f:
        score = json.load(f)
    report(presses, score, route=args.route, stop=args.stop,
           stop_message=args.stop_message)
    return 0


if __name__ == "__main__":
    sys.exit(main())
