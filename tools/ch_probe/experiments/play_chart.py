"""Play the presses Hydra planned, by reading the song clock and sending inputs.

The presses come from a `hydra_replay schedule` JSON, which says, for every
chord of one path, which gems go down, when, and by when a press must be sent.
Make one with
    hydra_replay schedule --chart <notes.chart or notes.mid> --path <dump.json> --index N --out <schedule.json>
tools/replay_schedule.cpp (schedule_json) owns every field of that file and
every timing number in it. load_schedule reads the file as written and
press_plan returns its presses in firing order; this script works out no
window, lead, end or split of its own.

The auto-player presses each chord's own pads and nothing else. It has no
Star Power key: on drums the game activates from a press on a fill's last
note (docs/clone-hero/05-star-power.md, SP-17). So a fill the path passes over
is declined; the schedule marks its chord `declined`, and its press, like
every press, sends the gems the press entry's own `gems` names.

The kit press gives each pad gem the strength its `dynamic` asks for; a key
has no strength. kit_tools.pad_axis owns the strengths, and with_axes reads the
game's dynamics threshold for them when a press holds a ghost gem.

While the song plays, live.wait_until polls the game's song clock and fires
each press at its time; it also notices the song stopping (clock frozen or
jumped back). live.first_note_index picks where a run that joins mid-song
starts. A jump back (a restart or seek) re-syncs to the new clock position and
starts the counts and the press log over. A run also stops at its cap of wall
time: RUN_CAP_S, unless the caller passes a longer one.

The game is opened read-only and the engine is found with
engine_finder.find_live_engine_capped; when no song starts inside its cap the
script prints the finder's message and exits 2. main's docstring says what
every other stop exits with.

With --log, the script writes one CSV row per press, with the columns
overlay_logs.PRESS_LOG_COLUMNS names. score_compare.py reads that file.

Usage:
    python tools\\ch_probe\\experiments\\play_chart.py <schedule.json> [--log <press.csv>]

Run this, then start the song (or start it mid-song).
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import queue
import sys
import threading
import time
from dataclasses import dataclass, field, replace
from typing import Any, Callable, List, Mapping, Optional, Sequence, TextIO, Tuple

_REPO_ROOT = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "..")
)
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe import constants as C, engine_finder
from tools.ch_probe.engine import EngineModel
from tools.ch_probe.process import open_process
from tools.ch_probe.input_driver import (
    LANE_NAMES, InputDriver, Lane, find_game_window, focus_window)
from tools.ch_probe.experiments import live
from tools.ch_probe.experiments.overlay_logs import PRESS_LOG_COLUMNS, SEND_COLUMN
from tools.ch_probe.experiments.live import SongClock

# What the press row and printed line of a press play_chords sent as its plan
# gave it say in the send column (overlay_logs.SEND_COLUMN).
SENT = "sent"

# What a declined chord's press row and printed line say in the send column.
DECLINED = "declined"

# The `rule` hydra_replay schedule writes on the wrong-pad press of a skipped
# fill (schedule_json in tools/replay_schedule.cpp says when and on which pad),
# and what that press's row and printed line say in the send column. Such a
# press has no gems: its row carries its one pad as a gem's keys.
SKIP_FILL = "skip_fill"

# What the press row and printed line of a press play_chords did not send,
# because the game would judge it past its chord's window, say in the send
# column: question 4 of docs/superpowers/plans/2026-11-08-player-freak-fixes.md.
DROPPED = "dropped"

# The words for the two routes a chart is played by: the virtual kit inside
# the game (live_in_game) or keys sent to the focused game window
# (live_play). ch_play_chart's `route` and score_compare's `--route` take them.
ROUTE_KIT = "kit"
ROUTE_KEYS = "keys"

# The words an older press log's `retimed` column holds, from when the
# player moved timed presses by the game's stored end (overlay_logs and
# score_compare still read such logs). No press is moved now, so no new row
# writes the column.
RETIMED_LATE = "late"
RETIMED_INSIDE = "inside"
RETIMED_PLAIN = "plain"
RETIMED_RANGE = "range"

# The score is read this long after a press: a dense chart's next chord comes
# sooner than constants.INPUT_SETTLE_MS. The 5 ms is an engineering choice;
# no rule or ruling names it.
SCORE_READ_DELAY_S = 0.005

# A run stops after this much wall time, counted from the first clock read
# (the overlay spike plan, Task B step 1), when its caller gives no cap. The
# user chose this number: decision D272 item 3 in
# docs/audit/2026-10-03-fix-decisions.md, which bot_run.run_cap_s carries out.
RUN_CAP_S = 240.0

# The key for each gem in a chord's "gems" list, by the gem's color (Kick,
# Red, Yellow, Blue, Green) and whether it is a cymbal, as hydra_replay writes
# them. A 2x kick is the kick pad, and a ghost or accent hits the same pad as
# a plain gem.
_KEY_FOR_PAD = {
    ("Kick", False): Lane.KICK,
    ("Red", False): Lane.RED,
    ("Yellow", False): Lane.YELLOW,
    ("Yellow", True): Lane.YELLOW_CYMBAL,
    ("Blue", False): Lane.BLUE,
    ("Blue", True): Lane.BLUE_CYMBAL,
    ("Green", False): Lane.GREEN,
    ("Green", True): Lane.GREEN_CYMBAL,
}


@dataclass(frozen=True)
class Press:
    """One entry of the schedule's `presses` list, as hydra_replay schedule
    wrote it (schedule_json in tools/replay_schedule.cpp says what each field
    means). `index` is the entry's `chord` and `chart_ms` that chord's `ms`.
    `lanes` and `dynamics` are the keys and dynamics of the entry's `gems`,
    in the same order, and `axes` their strengths once with_axes has worked
    them out. A SKIP_FILL press has no gems: its `lanes` is the one pad its
    entry names and its `dynamics` is empty. `declined` is the chord's. `seq` is the number play_in_game
    gives the press in the kit agent's schedule, None elsewhere. `band` is
    the entry's `{from_ms, to_ms, from_strict}` as a dict. A press built
    outside load_schedule (edge_probe's) may have no band or window. `group`
    and `follows` are the entry's order group and the group it follows (None
    for a head). The other fields are the entry's own, under the same names:
    `room_ms` is None exactly when `aim_ms` is."""
    index: int
    chart_ms: float
    # None for a press the schedule gives no aim (kit_tools' contract block
    # says how the kit agent presses one).
    aim_ms: Optional[float]
    lanes: List[int]
    dynamics: List[str]
    axes: Optional[List[float]]
    declined: bool
    rule: str
    band: Optional[Mapping] = None
    window_from_ms: Optional[float] = None
    window_to_ms: Optional[float] = None
    group: int = 0
    follows: Optional[int] = None
    timed_from_end: Optional[int] = None
    room_ms: Optional[float] = None
    seq: Optional[int] = None

    @property
    def lead_ms(self) -> Optional[float]:
        """How far before its chord's time the press fires: the schedule's
        `aim_ms` (negative for an early press) with its sign turned, as
        live.wait_until takes it. None for a press with no aim."""
        return None if self.aim_ms is None else -self.aim_ms

    @property
    def at_ms(self) -> Optional[float]:
        """The song time the press should be judged at: the schedule's
        judge target, not a send time. None for a press with no aim."""
        return None if self.aim_ms is None else self.chart_ms + self.aim_ms

    @property
    def plan_ms(self) -> float:
        """The song time press_plan orders the press by: its judge target,
        or for a press with no aim its band's front edge, the first time the
        schedule lets it be judged. Raises ValueError for a press with
        neither, which no read could place."""
        if self.aim_ms is not None:
            return self.at_ms
        if self.band is None:
            raise ValueError(f"chord {self.index}'s {self.rule} press has no aim and no band, "
                             f"so no read can place it")
        return self.band["from_ms"]


@dataclass(frozen=True)
class Chord:
    """One entry of the schedule's `chords` list: its `index`, `tick` and
    `ms`, the keys (`lanes`) and `dynamics` of all its gems in order, whether
    it is `declined` and `ends_sp`, and `presses`, the schedule's presses of
    it in the file's order."""
    index: int
    tick: int
    ms: float
    lanes: List[int]
    dynamics: List[str]
    declined: bool = False
    ends_sp: bool = False
    presses: Tuple[Press, ...] = ()


@dataclass(frozen=True)
class Activation:
    """One entry of the schedule's `activations` list: its `index`, the
    `chord` it starts on, `sp_ready_ms`, when Hydra has the meter ready for
    it, and `clamp_tick`, the engine's Activation::clamp_tick() (None when
    the engine gives none)."""
    index: int
    chord: Optional[int]
    sp_ready_ms: Optional[float]
    clamp_tick: Optional[int]


@dataclass(frozen=True)
class Schedule:
    """What load_schedule reads from a schedule file: its chords in order,
    its activations, and `song_length_ms`, Hydra's song end
    (app::song_length_ms, D255)."""
    chords: List[Chord]
    activations: List[Activation]
    song_length_ms: float


class _Fields:
    """One object of a schedule file, read by key. A missing key raises
    ValueError naming the file, the object and the key, so a file without a
    value the play depends on is refused and never read with a default
    (D318 item 2). `get` is for the keys the file writes only sometimes."""

    def __init__(self, raw, path: str, where: str) -> None:
        if not isinstance(raw, dict):
            raise ValueError(f"{path}: {where} is not an object; make the file again "
                             f"with hydra_replay schedule")
        self._raw, self._path, self._where = raw, path, where

    def __getitem__(self, key: str):
        if key not in self._raw:
            raise ValueError(f"{self._path}: {self._where} has no `{key}`; make the file "
                             f"again with hydra_replay schedule")
        return self._raw[key]

    def get(self, key: str):
        return self._raw.get(key)


def shown_number(place: int) -> int:
    """The number text a person reads gives the activation or path at
    `place`, which files and arguments count from 0. D354 item 5 says run-tool
    text numbers activations and paths the way the screens do; the screens
    count theirs in C++ (path_view.cpp, preview_view.cpp, pb_text.cpp), which
    Python cannot call, so this is the Python tools' one home for it."""
    return place + 1


def no_chords_refusal(path: str) -> str:
    """load_schedule's refusal of the schedule file at `path` when its chord
    list is empty."""
    return f"{path} has no chords to play"


def load_schedule(path: str) -> Schedule:
    """The schedule file at `path`, read as written (schedule_json in
    tools/replay_schedule.cpp owns every key). Raises ValueError, quoting
    the file, when a squeeze in it is not `feasible` (question 5 of
    docs/superpowers/plans/2026-11-08-replay-press-schedule.md).

    It also raises ValueError, naming the key, for a file without a key it
    reads (D318 item 2), for a null `song_length_ms` (the run's end, D321
    item 2), for an empty chord list (D323 item 2), for a chord with no gems
    (D321 item 3), and for a press that names a chord or gem the file does
    not hold, or for a SKIP_FILL press that names a gem."""
    with open(path, encoding="utf-8") as f:
        doc = _Fields(json.load(f), path, "the file")
    rows = [_Fields(row, path, f"entry {k} of `chords`")
            for k, row in enumerate(doc["chords"])]
    if not rows:
        # The one refusal of a schedule with no chords; every reader of a
        # schedule meets it here, through load_schedule.
        raise ValueError(no_chords_refusal(path))
    song_length_ms = doc["song_length_ms"]
    if song_length_ms is None:
        raise ValueError(f"{path}: song_length_ms is null, so the file names no song end; "
                         f"make the file again with a hydra_replay that writes one")
    acts = [_Fields(act, path, f"entry {k} of `activations`")
            for k, act in enumerate(doc["activations"])]
    infeasible = []
    for act in acts:
        shown = shown_number(act["index"])
        for k, raw in enumerate(act["squeezes"]):
            q = _Fields(raw, path, f"squeeze {k} of activation {shown}")
            if not q["feasible"]:
                # `safe_ms` is null when the engine gives the squeeze no row.
                safe = q["safe_ms"]
                infeasible.append(f"chord {q['chord']} (activation {shown}, {q['kind']}, safe sum "
                                  + ("not known" if safe is None else f"{safe:g} ms") + ")")
    if infeasible:
        # The speed the file was made at, as hydra_replay schedule records it.
        speed = doc["speed_percent"]
        raise ValueError(f"{path} holds a squeeze the game cannot make at {speed}% speed: "
                         + "; ".join(infeasible))
    gems_of: dict = {}
    for row in rows:
        gems = row["gems"]
        if not gems:
            raise ValueError(f"{path}: chord {row['index']} has no gems, so no press can "
                             f"play it; make the file again with hydra_replay schedule")
        gems_of[row["index"]] = [_Fields(gem, path, f"gem {g} of chord {row['index']}")
                                 for g, gem in enumerate(gems)]
    by_index = {row["index"]: row for row in rows}
    presses_of: dict = {row["index"]: [] for row in rows}
    for k, raw in enumerate(doc["presses"]):
        entry = _Fields(raw, path, f"entry {k} of `presses`")
        if entry["chord"] not in by_index:
            raise ValueError(f"{path}: entry {k} of `presses` names chord {entry['chord']}, "
                             f"which `chords` does not hold")
        row = by_index[entry["chord"]]
        row_gems = gems_of[row["index"]]
        if any(not isinstance(g, int) or not 0 <= g < len(row_gems) for g in entry["gems"]):
            raise ValueError(f"{path}: entry {k} of `presses` names gems {entry['gems']} of "
                             f"chord {row['index']}, which holds {len(row_gems)}")
        gems = [row_gems[g] for g in entry["gems"]]
        if entry["rule"] == SKIP_FILL:
            if gems:
                raise ValueError(f"{path}: entry {k} of `presses` is a {SKIP_FILL} press of "
                                 f"chord {row['index']} that names gems {entry['gems']}; it "
                                 f"presses its own pad and no gem")
            # Its one pad, read through the table the gems use. It has no gem,
            # so no dynamic: with_axes leaves it to press as a plain gem.
            lanes = [_KEY_FOR_PAD[(entry["color"], entry["cymbal"])]]
        else:
            lanes = [_KEY_FOR_PAD[(gem["color"], gem["cymbal"])] for gem in gems]
        presses_of[row["index"]].append(Press(
            index=row["index"], chart_ms=row["ms"], aim_ms=entry["aim_ms"],
            lanes=lanes,
            dynamics=[gem["dynamic"] for gem in gems], axes=None,
            declined=row["declined"], rule=entry["rule"],
            band=_band(entry["band"], path, f"entry {k} of `presses`"),
            window_from_ms=entry["window_from_ms"], window_to_ms=entry["window_to_ms"],
            group=entry["group"], follows=entry["follows"],
            timed_from_end=entry["timed_from_end"], room_ms=entry["room_ms"]))
    chords = []
    for row in rows:
        presses = presses_of[row["index"]]
        gems = gems_of[row["index"]]
        chords.append(Chord(
            index=row["index"], tick=row["tick"], ms=row["ms"],
            lanes=[_KEY_FOR_PAD[(gem["color"], gem["cymbal"])] for gem in gems],
            dynamics=[gem["dynamic"] for gem in gems],
            declined=row["declined"], ends_sp=row["ends_sp"], presses=tuple(presses)))
    activations = [Activation(act["index"], act["chord"], act["sp_ready_ms"],
                              act["clamp_tick"]) for act in acts]
    return Schedule(chords, activations, song_length_ms)


def _band(raw, path: str, where: str) -> dict:
    """A schedule band, `{from_ms, to_ms, from_strict}`, read as written.
    Raises ValueError naming the key for a band without one."""
    band = _Fields(raw, path, f"the `band` of {where}")
    return {"from_ms": band["from_ms"], "to_ms": band["to_ms"],
            "from_strict": band["from_strict"]}


def press_plan(chords: Sequence[Chord]) -> List[Press]:
    """Every press of `chords`, in the order they fire. The schedule worked
    each one out; this only sorts them by Press.plan_ms."""
    return sorted((p for chord in chords for p in chord.presses), key=lambda p: p.plan_ms)


def press_messages(presses: Sequence[Press]) -> List[Tuple[Press, List[Press]]]:
    """`presses` in firing order as the messages play_chords sends: each a
    head press (Press.follows None) and the later order groups of its chord
    that follow it, in group order, in the order the heads fire. A later
    group goes with the message that holds the group its `follows` names.
    Raises ValueError for a later group whose group no press holds, which
    would be a bug in the schedule."""
    messages: List[Tuple[Press, List[Press]]] = []
    later = []
    for press in sorted(presses, key=lambda p: p.plan_ms):
        if press.follows is None:
            messages.append((press, []))
        else:
            later.append(press)
    for press in sorted(later, key=lambda p: (p.index, p.group)):
        message = next((m for m in messages if m[0].index == press.index and any(
            q.group == press.follows for q in [m[0], *m[1]])), None)
        if message is None:
            raise ValueError(f"chord {press.index}'s order group {press.group} follows group "
                             f"{press.follows}, which no press of it holds")
        message[1].append(press)
    return messages


def load_score_times(path: str) -> List[Tuple[int, float]]:
    """The score file's chords as (`index`, ms), in order. It reads nothing a
    squeeze-out's dump would add, so a caller that needs only the times (the
    trace's note list) gets them for any score file."""
    with open(path, encoding="utf-8") as f:
        return [(chord["index"], chord["ms"]) for chord in json.load(f)["chords"]]


def with_axes(chords: Sequence[Chord], engine) -> Tuple[List[Chord], Optional[int]]:
    """`chords` with each press's gem strengths from kit_tools.pad_axis, and
    the dynamics threshold read for them. The field is read once, and only
    when a pressed gem is a ghost; otherwise the threshold is None. Every
    strength is worked out here, so a threshold no ghost can use raises
    pad_axis's ValueError before the first press. A SKIP_FILL press has no
    gem and so no dynamic; its axes stay None, which kit_tools.press_message
    presses as a plain gem."""
    # Imported here because kit_tools imports game_tools, which imports this
    # module.
    from tools.ch_mcp.kit_tools import DYNAMIC_GHOST, pad_axis
    threshold = None
    if any(DYNAMIC_GHOST in p.dynamics for chord in chords for p in chord.presses):
        threshold = engine.dyn_threshold()
    return [replace(chord, presses=tuple(
                p if p.rule == SKIP_FILL else
                replace(p, axes=[pad_axis(dynamic, threshold) for dynamic in p.dynamics])
                for p in chord.presses))
            for chord in chords], threshold


# --- one run ------------------------------------------------------------------

class RunCapReached(Exception):
    """The run has used its cap of wall time."""


class StopAsked(Exception):
    """The caller's `should_stop` said to end the run."""


class ReplyMissing(Exception):
    """A kit press replied without what the press asked for
    (kit_tools.reply_gap says what); the text names the chord."""


# The `stop` of a run that sent every press: the only stop that reached the
# song's end.
STOP_DONE = "done"

# The `stop` of a live run that never found a playing song's engine.
STOP_NO_ENGINE = "no engine"


@dataclass
class RunResult:
    """What one run did. `rows` are the press-log rows, keyed by the names in
    PRESS_LOG_COLUMNS, plus `lead_ms`, the lead the press used, which no log
    column holds. A split chord (press_plan) has a row per press, all with
    its `index`. Each row's send column (overlay_logs.SEND_COLUMN) holds
    send_word's word for its press. `sent` counts the messages play_chords
    sends (press_messages: a chord's order groups are one) and leaves
    declined chords, SKIP_FILL presses and dropped messages out;
    `declined`, `skip_fill` and `dropped` count those.
    No count here says whether the game took a press: score_compare judges
    a chord by the game's score step (D319 item 1). `skipped` counts the chords the run passed over where it
    started (start_line says which). `stop` says why the run ended:
    STOP_DONE (every chord pressed), "past_end" (the clock was past the last
    chord), "frozen", "cap", "interrupted", "lost" (the process went away),
    "stopped" (the caller's `should_stop` said so), "reply" (a kit reply
    lacked what its press asked for) or STOP_NO_ENGINE (the run found no
    playing song). For every stop but STOP_DONE, `message` says why in
    words: the finder's for STOP_NO_ENGINE. `dyn_threshold` is the dynamics
    threshold live_in_game read, None when it read none (the keys route reads none).

    `frame_plays` counts the agent's plays that ended in a stop event the
    run read, the jumped-back ones included, when the run ended on a stop
    event; it is 0 when the run ended on none (a lost session, a run
    play_in_game ended itself). The agent sends one frame clock log after
    each such stop, off the game's frame, so play_in_game never waits for
    them; collect_frame_clock does.

    `frame_clock` is the kit route's frame clock log: the (frame, clock_ms)
    of every frame the agent's hook ran, from each play's frame_clock
    message in order (kit_tools.frame_clock_rows), so a play the song
    clock's jump back restarted keeps both parts. collect_frame_clock fills
    it; it is None when the run ended on no stop event, or any log did not
    come or could not be read, and `frame_clock_error` then says why a log
    is missing (None when the run ended on no stop). Neither changes a
    press or the stop.

    `jumped_back` counts the times the song clock jumped back during the
    run, on either route. Each jump throws the result away and starts a new
    one; the new one carries the count on, so the result a run returns holds
    every jump. 0 when the clock never jumped back."""
    sent: int = 0
    declined: int = 0
    skip_fill: int = 0
    dropped: int = 0
    skipped: int = 0
    rows: list = field(default_factory=list)
    stop: str = ""
    message: str = ""
    dyn_threshold: Optional[int] = None
    frame_plays: int = 0
    frame_clock: Optional[list] = None
    frame_clock_error: Optional[str] = None
    jumped_back: int = 0


def send_word(press: Press, dropped: bool = False) -> str:
    """What the send column (overlay_logs.SEND_COLUMN) and the printed line
    say for `press`: DROPPED when its message was not sent, SKIP_FILL for a
    skipped fill's wrong-pad press, DECLINED for another press of a declined
    chord, else SENT. A SKIP_FILL press's chord is declined too, so it is
    asked first."""
    if dropped:
        return DROPPED
    if press.rule == SKIP_FILL:
        return SKIP_FILL
    return DECLINED if press.declined else SENT


def _count_message(result: RunResult, word: str) -> None:
    """Add one message to the RunResult count send_word's `word` names."""
    if word == DROPPED:
        result.dropped += 1
    elif word == SKIP_FILL:
        result.skip_fill += 1
    elif word == DECLINED:
        result.declined += 1
    else:
        result.sent += 1


def start_line(raw_s: float, messages: Sequence[Tuple[Press, List[Press]]],
               cursor: int) -> Tuple[str, int]:
    """The line a run prints where it starts, and how many chords it skips:
    the chords with a press among `messages[:cursor]`, the messages
    live.first_note_index passed over for the clock read `raw_s`. A chord
    counts once however many of its presses were passed over."""
    skipped = len({p.index for head, later in messages[:cursor] for p in [head, *later]})
    chords = f"{skipped} chord{'' if skipped == 1 else 's'}"
    if cursor >= len(messages):
        return (f"  Song clock at {raw_s:.2f}s is past the last note; nothing to play "
                f"(skipped {chords}).", skipped)
    return (f"  Song clock at {raw_s:.2f}s; starting at press {cursor + 1}/{len(messages)} "
            f"(t={C.ms_to_s(messages[cursor][0].chart_ms):.2f}s); skipped {chords} "
            f"less than {live.START_LEAD_MS:g} ms ahead of the clock.", skipped)


class _TimedWait:
    """The clock and the sleep play_chords gives live.wait_until, each timed
    with `now`, so a row can say how long the wait's slowest clock read took
    and how far its worst sleep ran past what it asked. reset starts the
    two over for the next message."""

    def __init__(self, clock, now: Callable[[], float],
                 sleep: Callable[[float], None]) -> None:
        self._clock, self._now, self._sleep = clock, now, sleep
        self.reset()

    def reset(self) -> None:
        self.read_max_ms = 0.0
        self.oversleep_max_ms = 0.0

    def read(self):
        began = self._now()
        value = self._clock.read()
        self.read_max_ms = max(self.read_max_ms, C.s_to_ms(self._now() - began))
        return value

    def sleep(self, seconds: float) -> None:
        began = self._now()
        self._sleep(seconds)
        self.oversleep_max_ms = max(self.oversleep_max_ms,
                                    C.s_to_ms(self._now() - began - seconds))


def play_chords(chords: Sequence[Chord], clock, read_score: Callable[[], int],
                press: Callable[..., object], *,
                now: Callable[[], float] = time.perf_counter,
                sleep: Callable[[float], None] = time.sleep,
                wall: Callable[[], float] = time.time,
                on_press: Optional[Callable[[dict], object]] = None,
                should_stop: Optional[Callable[[], bool]] = None,
                out: Optional[TextIO] = None,
                cap_s: float = RUN_CAP_S,
                kit: bool = False) -> RunResult:
    """Fire press_plan's presses of `chords` from where the song clock is
    now, in the order they fire, as press_messages groups them, and log a
    row per press. No press moves once the run starts.

    `clock` reads the song clock (live.ReadsSongClock), `read_score` reads the
    engine's score and `press` sends one chord's keys and their `axes`. Each
    press is sent on the first clock read at or past its judge target
    (Press.at_ms); the keys route adds no judge delay of its own, because
    nobody has measured when the game judges a key press. On the keys route
    a chord split in order groups is one call per group, each later group
    on the first clock read after the group before it was sent. With `kit`
    True a split chord is one call, with `then=` a list of (lanes, axes)
    for its later groups, which the kit puts down a frame apart. With `kit` True, `press` is the kit
    press of tools/ch_mcp/kit_tools.py, which only the loop case of
    stall_harness.py hands in, as its control (a kit run uses live_in_game
    instead): each reply must hold what
    kit_tools.reply_gap asks of it, else the run stops at that chord as
    "reply" (D318 item 2), and each row keeps the reply's values that
    PRESS_LOG_COLUMNS names, from the reply's `groups` entry for its group
    when the press sent later groups. A keys press's reply is not read.

    Design point 9 of docs/superpowers/plans/2026-11-07-player-limits.md
    says how a row's score is read: the score is read fresh just before each
    message, its rise since the last row's `score_after` goes in the first
    row's `scored_between`, and that fresh read is every row's
    `score_before`. The score is read once after the reply, so every row of
    a split chord holds the same `score_after`.

    A message read past the back edge of its first press's chord window
    (Press.window_to_ms) is not sent (design point 5 of
    docs/superpowers/plans/2026-11-08-player-freak-fixes.md): it reads no
    score after, and its rows say DROPPED in the send column with the
    clock it was dropped at.

    The first row of each message carries overlay_logs.TIMING_PRESS_COLUMNS,
    each in ms on the `now` timer, so a stall names the step it happened in
    (PS3 of docs/superpowers/plans/2026-11-12-player-stall-fixes.md).
    `wait_read_max_ms` is the slowest single clock read of the wait for the
    message, and `wait_oversleep_max_ms` the most a sleep of that wait ran
    past what it asked. `press_took_ms` is the press call and
    `reply_check_took_ms` the kit reply's check; each is left out when its
    step did not run. `score_read_took_ms`
    adds up the score read before the press and the one after it, without the
    SCORE_READ_DELAY_S sleep between them. `prev_handoff_took_ms` is how long
    `on_press` took for the message before, since a row is handed over before
    its own hand-off ends; it is left out on the first message and when there
    is no `on_press`.

    The live script passes the game's; the tests pass fakes. `now` and
    `sleep` are the timer the stop checks and the waits use. `wall` stamps
    each row's wall columns: it is the watch's clock, because `now` shares no
    zero with the watch or a trace. `on_press`, when given, gets each
    press-log row as it is added; `should_stop`, when given, is asked with
    the run cap and ends the run as "stopped" when it returns True. `cap_s`
    is the run cap in wall seconds."""
    out = sys.stdout if out is None else out
    reply_gap = None
    if kit:
        # Imported here because kit_tools imports game_tools, which imports
        # this module.
        from tools.ch_mcp.kit_tools import reply_gap
    aimless = sorted({p.index for c in chords for p in c.presses if p.aim_ms is None})
    if aimless:
        # This route waits for each press's judge target, and these have
        # none; only the kit agent presses them (live_in_game).
        raise ValueError(f"chords {aimless} have a press with no aim, which play_chords "
                         f"cannot time; play the schedule in game")
    plan = press_messages(press_plan(chords))
    presses = list(plan)
    notes_ms = [head.at_ms for head, _later in presses]
    result = RunResult()
    start_s = now()

    def over_cap() -> bool:
        # live.wait_until asks this before every clock read.
        if now() - start_s >= cap_s:
            raise RunCapReached(f"run cap of {cap_s:g} s reached")
        if should_stop is not None and should_stop():
            raise StopAsked("asked to stop")
        return False

    raw_s, _est = clock.read()
    stopped = live.StoppedCheck(raw_s, now())
    cursor = live.first_note_index(notes_ms, C.s_to_ms(raw_s))
    line, result.skipped = start_line(raw_s, presses, cursor)
    print(line, file=out)
    if cursor >= len(presses):
        result.stop = "past_end"
        result.message = f"the song clock at {raw_s:.2f}s is past the last note"
        return result

    # The score the last row ended on: what scored_between is counted from.
    last_score = read_score()

    print(f"\n  {'#':>4}  {'chart_t':>7}  {'clock':>7}  {'diff_ms':>7}  {'lanes':10}  "
          f"{'send':8}", file=out)

    def took_ms(began: float) -> float:
        return C.s_to_ms(now() - began)

    timed_wait = _TimedWait(clock, now, sleep)
    # How long on_press took for the message before (prev_handoff_took_ms).
    prev_handoff_ms: Optional[float] = None

    try:
        while cursor < len(presses):
            # One message: a chord, with any later order groups of it, or one
            # part of a squeezed-out chord.
            chord, later = presses[cursor]
            lead_ms = chord.lead_ms
            timed_wait.reset()
            try:
                raw_ms, _est_ms = live.wait_until(
                    timed_wait, chord.chart_ms, lead_ms=lead_ms, stopped=stopped,
                    should_stop=over_cap, now=now, sleep=timed_wait.sleep)
            except live.ClockJumpedBack as e:
                # A restart or seek: rebuild the cursor from the new clock
                # position rather than assuming the song went back to note 0.
                print(f"\n  Song {e}. Re-syncing.", file=out)
                raw_s, _est = clock.read()
                stopped = live.StoppedCheck(raw_s, now())
                presses = list(plan)
                notes_ms = [head.at_ms for head, _later in presses]
                cursor = live.first_note_index(notes_ms, C.s_to_ms(raw_s))
                last_score = read_score()
                result = RunResult(jumped_back=result.jumped_back + 1)
                line, result.skipped = start_line(raw_s, presses, cursor)
                print(line, file=out)
                if cursor >= len(presses):
                    result.stop = "past_end"
                    result.message = (f"song {e}, and the clock at {raw_s:.2f}s is past "
                                      f"the last note")
                    print("\n  Stopped.", file=out)
                    return result
                continue
            wall_s_at_read = wall()
            began = now()
            score_before = read_score()
            score_read_ms = took_ms(began)

            # A message whose first press the game would judge past its
            # chord's window is not sent, later groups and all: design point 5
            # of docs/superpowers/plans/2026-11-08-player-freak-fixes.md says
            # why raw_ms is the read it is judged from.
            sends = not (chord.declined and not chord.lanes)
            # A probe press (edge_probe.py) has no window, so it is never dropped.
            dropped = (sends and chord.window_to_ms is not None
                       and raw_ms > chord.window_to_ms)

            # Each step's time, None while the step has not run.
            steps_ms: dict = {}
            # The clock read each later group went out on (keys route only).
            later_reads_ms: List[float] = []
            # A declined chord in a mode that keeps no gem sends no press.
            if not sends or dropped:
                pressed = None
            else:
                began = now()
                if later and kit:
                    pressed = press(chord.lanes, chord.axes,
                                    then=[(p.lanes, p.axes) for p in later])
                else:
                    pressed = press(chord.lanes, chord.axes)
                    # A key press has no frame to wait for, so each later
                    # group goes out on the first clock read after the
                    # group before it was sent, never in the same read.
                    for part in later:
                        read_s, _est_s = timed_wait.read()
                        later_reads_ms.append(C.s_to_ms(read_s))
                        press(part.lanes, part.axes)
                steps_ms["press_took_ms"] = took_ms(began)
            wall_s_at_reply = wall()
            if reply_gap is not None and sends and not dropped:
                began = now()
                gap = reply_gap(pressed, 1 + len(later))
                steps_ms["reply_check_took_ms"] = took_ms(began)
                if gap is not None:
                    raise ReplyMissing(f"the kit's reply to chord {chord.index}'s press {gap}")

            # Nothing was sent for a dropped message, so the fresh read stands.
            if dropped:
                score_after = score_before
            else:
                sleep(SCORE_READ_DELAY_S)
                began = now()
                score_after = read_score()
                score_read_ms += took_ms(began)

            tag = send_word(chord, dropped)
            _count_message(result, tag)
            # A kit press replies with what the game's frames did, per group
            # for a message with later groups; reply_gap checked it holds them.
            replies = ([] if reply_gap is None or pressed is None
                       else pressed["groups"] if later else [pressed])
            handoff_ms = 0.0
            for k, part in enumerate([chord, *later]):
                row = {
                    "index": part.index,
                    "chart_ms": part.chart_ms,
                    # The clock read that sent the message, or on the keys
                    # route the read that sent this later group; a kit later
                    # group's own moment is its reply's down_ms.
                    "clock_ms_at_press": (later_reads_ms[k - 1] if 0 < k <= len(later_reads_ms)
                                          else raw_ms),
                    "lead_ms": part.lead_ms,
                    "score_before": score_before,
                    "score_after": score_after,
                    SEND_COLUMN: send_word(part, dropped),
                    "wall_s_at_read": wall_s_at_read,
                    "wall_s_at_reply": wall_s_at_reply,
                }
                if k == 0:
                    row["scored_between"] = score_before - last_score
                    row["wait_read_max_ms"] = timed_wait.read_max_ms
                    row["wait_oversleep_max_ms"] = timed_wait.oversleep_max_ms
                    row.update(steps_ms)
                    row["score_read_took_ms"] = score_read_ms
                    if prev_handoff_ms is not None:
                        row["prev_handoff_took_ms"] = prev_handoff_ms
                if k < len(replies):
                    # The row keeps the parts the press log has columns for.
                    row.update((key, replies[k][key]) for key in PRESS_LOG_COLUMNS
                               if key in replies[k] and key not in row)
                result.rows.append(row)
                if on_press is not None:
                    began = now()
                    on_press(row)
                    handoff_ms += took_ms(began)
            if on_press is not None:
                prev_handoff_ms = handoff_ms

            diff_ms = raw_ms - chord.chart_ms
            lane_str = " then ".join("+".join(LANE_NAMES.get(l, "?") for l in part.lanes)
                                     for part in [chord, *later])
            if result.sent <= 30 or result.sent % 20 == 0 or tag != SENT:
                print(f"  {result.sent:4d}  {C.ms_to_s(chord.chart_ms):7.2f}  "
                      f"{C.ms_to_s(raw_ms):7.2f}  {diff_ms:+7.1f}  {lane_str:10}  "
                      f"{tag:8}", file=out)

            last_score = score_after
            cursor += 1
        result.stop = STOP_DONE

    except live.ClockFrozen as e:
        print(f"  {e}. Song ended or paused?", file=out)
        print("\n  Stopped.", file=out)
        result.stop, result.message = "frozen", str(e)
    except RunCapReached as e:
        print(f"\n  Stopped: {e}.", file=out)
        result.stop, result.message = "cap", str(e)
    except StopAsked as e:
        print(f"\n  Stopped: {e}.", file=out)
        result.stop, result.message = "stopped", str(e)
    except ReplyMissing as e:
        print(f"\n  Stopped: {e}.", file=out)
        result.stop, result.message = "reply", str(e)
    except KeyboardInterrupt:
        print("\n  Stopped.", file=out)
        result.stop, result.message = "interrupted", "interrupted from the keyboard"
    except OSError as e:
        print(f"\n  Lost process: {e}", file=out)
        result.stop, result.message = "lost", f"lost the game process: {e}"
    return result


# --- in-game timing -------------------------------------------------------------


def engine_addresses(engine) -> Tuple[int, int]:
    """The song clock's and the score's addresses on `engine`, which the
    `play` message hands the kit agent (D339 item 4)."""
    return engine._addr(C.OFF_SONG_CLOCK), engine._addr(C.OFF_SCORE)


def past_band_note(event: Mapping) -> str:
    """The `agent_note` of a press the kit agent sent a past_band `event`
    for: the event's kind, then the band it gave and the read's clock, in
    song ms. A strict front edge is shown with "(", an inside one with
    "["; the back edge is always inside."""
    band = event["band"]
    front = "(" if band["from_strict"] else "["
    return (f"{event['kind']} band {front}{band['from_ms']}, {band['to_ms']}] "
            f"read {event['clock_ms']}")


def play_in_game(chords: Sequence[Chord], player, *, clock_addr: int, score_addr: int,
                 now: Callable[[], float] = time.perf_counter,
                 on_press: Optional[Callable[[dict], object]] = None,
                 should_stop: Optional[Callable[[], bool]] = None,
                 out: Optional[TextIO] = None,
                 cap_s: float = RUN_CAP_S) -> RunResult:
    """Hand press_plan's presses of `chords` to the kit agent in one `play`
    message and make a press-log row of each event it reports, as
    play_chords would for the same press (design points 1 to 5 of
    docs/superpowers/plans/2026-11-12-in-game-press-timing.md (removed; git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md)).
    The agent
    decides every press inside the drums player's pad reads, and refuses the
    play until a pad read has given it the pad path; nothing here waits for
    a press time. kit_tools' contract block names every message and event
    field.

    `player` is a kit_tools.GamePlayer (post, events, alive). A row's
    `clock_ms_at_press` and `judged_ms` are the clock of the pad read the
    press went down on; `score_before` is the score at that read and
    `score_after` the agent's read after the release. `wall_s_at_read` and
    `wall_s_at_reply` are the down and up times the agent stamped, in
    seconds. The timing columns stay empty; `frame_gap_ms` holds the event's
    frame gap. `scored_between` is counted as play_chords counts it, on the
    first row of each message.

    A press the agent sent a past_band event for (its down read was past its
    band's back edge) carries that event's `band` and `clock_ms` in the
    row's `past_band`, and its `agent_note` names them (past_band_note); the
    run's message names every chord that had one. Every other row's
    `agent_note` is empty. Nothing here moves a press once the play is sent.

    The agent's stop reasons map onto play_chords' stop words: done is
    STOP_DONE, and past_end, stopped, cap and frozen keep their own word;
    jumped_back sends the original plan again and starts the counts over. An
    event this run cannot place (an unknown seq, kind or reason, a sent or
    past_band event missing a field, or an error the agent reports) ends the
    run as "reply" after a `stop_play`; a lost session ends it as "lost". A
    stop event's `cause` and `lift_error` go in the run's message, and a
    "done" that carries either ends as "reply". `should_stop` is asked while
    no event comes, and a True sends `stop_play`.

    It reads no frame clock log: RunResult.frame_plays says how many the
    agent owes, and collect_frame_clock waits for them."""
    from tools.ch_mcp import kit_tools as K
    out = sys.stdout if out is None else out
    plan = [replace(p, seq=k) for k, p in enumerate(press_plan(chords))]

    def entries_for(presses: Sequence[Press]) -> List[dict]:
        # A later group's after_seq is its head's seq, which press_messages
        # finds among `presses`.
        head_of = {id(q): head for head, later in press_messages(presses) for q in later}
        return [K.play_entry(p.seq, p, head_of[id(p)].seq if id(p) in head_of else None)
                for p in presses]

    def start() -> dict:
        player.post(K.play_message(
            entries_for(plan), clock_addr=clock_addr, score_addr=score_addr,
            score_delay_ms=C.s_to_ms(SCORE_READ_DELAY_S), start_lead_ms=live.START_LEAD_MS,
            cap_ms=C.s_to_ms(cap_s), stall_ms=C.s_to_ms(live.STALL_S),
            jump_back_ms=C.s_to_ms(live.JUMP_BACK_S)))
        return {p.seq: p for p in plan}

    by_seq = start()
    # A frame clock log still queued now is an earlier run's, late past its
    # cap; the agent sends this run's after this run's stop.
    player.drop_frame_clocks()
    result = RunResult()
    reported: set = set()
    # Each past_band event by its seq, kept for the sent event of that press,
    # which the agent sends after it.
    past_band: dict = {}
    # The chords whose press went down past its band, in report order.
    past_chords: List[int] = []
    last_score: Optional[int] = None
    stopping_since: Optional[float] = None
    # How many of the agent's plays have ended in a stop event so far
    # (RunResult.frame_plays).
    plays_ended = 0

    def fail(stop: str, message: str) -> RunResult:
        try:
            player.post(K.stop_play_message())
        except Exception:  # the stop is said in `message` already
            pass
        result.stop, result.message = stop, message
        print(f"\n  Stopped: {message}.", file=out)
        return result

    while True:
        try:
            event = player.events.get(timeout=K.KIT_EVENT_WAIT_S)
        except queue.Empty:
            if not player.alive():
                result.stop, result.message = "lost", "lost the kit agent's session"
                return result
            if stopping_since is None and should_stop is not None and should_stop():
                stopping_since = now()
                player.post(K.stop_play_message())
            elif stopping_since is not None and now() - stopping_since > K.KIT_PRESS_CAP_S:
                result.stop = "stopped"
                result.message = (f"asked to stop; the agent sent no stop within "
                                  f"{K.KIT_PRESS_CAP_S:g} s (KIT_PRESS_CAP_S)")
                return result
            continue
        kind = event.get("kind") if isinstance(event, dict) else None
        if kind == K.EVENT_SKIPPED:
            seqs = list(event.get("seqs") or [])
            unknown = [s for s in seqs if s not in by_seq]
            if unknown:
                return fail("reply", f"the kit agent skipped seqs {unknown}, which no entry "
                                     f"holds")
            result.skipped = len({by_seq[s].index for s in seqs})
            reported.update(seqs)
            print(f"  Song clock at {C.ms_to_s(event.get('clock_ms') or 0):.2f}s; "
                  f"skipped {result.skipped} chords less than {live.START_LEAD_MS:g} ms "
                  f"ahead of the clock.", file=out)
            continue
        if kind == K.EVENT_STOP:
            reason = event.get("reason")
            plays_ended += 1
            if reason == K.STOP_REASON_JUMPED_BACK:
                print("\n  Song clock jumped back. Re-syncing.", file=out)
                by_seq = start()
                result, reported, last_score = (
                    RunResult(jumped_back=result.jumped_back + 1), set(), None)
                past_band, past_chords = {}, []
                continue
            words = {K.STOP_REASON_DONE: STOP_DONE, K.STOP_REASON_PAST_END: "past_end",
                     K.STOP_REASON_STOPPED: "stopped", K.STOP_REASON_CAP: "cap",
                     K.STOP_REASON_FROZEN: "frozen"}
            # A stop event ends the agent's play whatever its reason, so the
            # logs owed are one per play that ended.
            result.frame_plays = plays_ended
            if reason not in words:
                return fail("reply", f"the kit agent stopped for a reason this run does "
                                     f"not know: {reason!r}")
            result.stop = words[reason]
            notes = []
            if result.stop == STOP_DONE:
                lost = [s for s in by_seq if s not in reported]
                if lost:
                    return fail("reply", f"the kit agent ended with no report for seqs "
                                         f"{lost}")
            else:
                notes.append(f"the kit agent stopped: {reason}")
            # What stopped the play from outside the scheduler, and a lift
            # that failed (so a pad may still be down), are never left out.
            cause, lift_error = event.get("cause"), event.get("lift_error")
            if cause:
                notes.append(f"cause: {cause}")
            if lift_error:
                notes.append(f"the agent could not lift its pads, so one may still be down: "
                             f"{lift_error}")
            if (cause or lift_error) and result.stop == STOP_DONE:
                result.stop = "reply"
            if past_chords:
                notes.append(f"{K.EVENT_PAST_BAND} on chords "
                             f"{', '.join(str(i) for i in past_chords)}: each went down on a "
                             f"read past its band's back edge")
            result.message = "; ".join(notes)
            return result
        if kind == K.EVENT_ERROR:
            return fail("reply", f"the kit agent reported an error: {event.get('error')}")
        if kind not in (K.EVENT_SENT, K.EVENT_PAST_BAND):
            return fail("reply", f"the kit agent sent an event this run does not know: "
                                 f"{event!r}")
        fields = K.PRESS_EVENT_FIELDS if kind == K.EVENT_SENT else K.PAST_BAND_EVENT_FIELDS
        lacking = [f for f in fields if f not in event]
        if lacking:
            return fail("reply", f"the kit agent's {kind} event lacks {', '.join(lacking)}: "
                                 f"{event!r}")
        seq = event["seq"]
        if seq not in by_seq:
            return fail("reply", f"the kit agent reported seq {seq!r}, which no entry holds")
        part = by_seq[seq]
        if kind == K.EVENT_PAST_BAND:
            if seq in reported or seq in past_band:
                return fail("reply", f"the kit agent sent a {kind} event for seq {seq}, "
                                     f"which it already reported: {event!r}")
            past_band[seq] = event
            continue
        reported.add(seq)
        send = send_word(part)
        late = past_band.pop(seq, None)
        note = "" if late is None else past_band_note(late)
        row = {
            "index": part.index, "chart_ms": part.chart_ms,
            "clock_ms_at_press": event["clock_ms_at_press"], "lead_ms": part.lead_ms,
            "score_before": event["score_before"],
            # A press the agent's stop lifted before its score read has none.
            "score_after": (event["score_before"] if event["score_after"] is None
                            else event["score_after"]),
            SEND_COLUMN: send, "agent_note": note,
        }
        if event["frame_gap_ms"] is not None:
            row["frame_gap_ms"] = event["frame_gap_ms"]
        row.update({key: event[key] for key in ("step_ms", "predicted_judge_ms", "judged_ms",
                                                "down_frame", "up_frame", "down_ms", "up_ms")
                    if event[key] is not None})
        row["wall_s_at_read"] = C.ms_to_s(event["down_ms"])
        if event["up_ms"] is not None:
            row["wall_s_at_reply"] = C.ms_to_s(event["up_ms"])
        if late is not None:
            row["past_band"] = {"band": late["band"], "clock_ms": late["clock_ms"]}
            if part.index not in past_chords:
                past_chords.append(part.index)
        if part.follows is None:
            # The first row of a message, as play_chords counts it.
            row["scored_between"] = (0 if last_score is None
                                     else event["score_before"] - last_score)
            _count_message(result, send)
        last_score = row["score_after"]
        result.rows.append(row)
        if on_press is not None:
            on_press(row)
        if send != SENT or result.sent <= 30 or result.sent % 20 == 0 or row["agent_note"]:
            print(f"  {result.sent:4d}  {C.ms_to_s(part.chart_ms):7.2f}  "
                  f"{C.ms_to_s(row['clock_ms_at_press']):7.2f}  {send:8} {note}",
                  file=out)


def collect_frame_clock(result: RunResult, player, *,
                        cap_s: Optional[float] = None,
                        now: Callable[[], float] = time.monotonic) -> RunResult:
    """Fill `result`'s frame_clock from the frame clock logs the kit agent
    sends after its stop events: one log per play that ended
    (RunResult.frame_plays), taken in order from `player.frame_clocks` (a
    kit_tools.GamePlayer's queue) and joined, so a jumped-back play keeps
    both parts. It waits at most `cap_s` (kit_tools.FRAME_CLOCK_WAIT_S when
    None) for all of them together. A log that did not come within the cap,
    or that frame_clock_rows refuses, leaves frame_clock None, with
    frame_clock_error saying which play's log and why, so a missing log is
    never read as an empty one. A run that ended on no stop event waits for
    nothing and keeps both None."""
    from tools.ch_mcp import kit_tools as K
    cap_s = K.FRAME_CLOCK_WAIT_S if cap_s is None else cap_s
    plays = result.frame_plays
    if plays == 0:
        return result
    deadline = now() + cap_s
    rows: list = []
    for k in range(1, plays + 1):
        which = f"play {k} of {plays}"
        try:
            message = player.frame_clocks.get(timeout=max(0.0, deadline - now()))
        except queue.Empty:
            result.frame_clock_error = (f"the frame clock log of {which} did not come "
                                        f"within the cap of {cap_s:g} s "
                                        f"(kit_tools.FRAME_CLOCK_WAIT_S)")
            return result
        try:
            rows.extend(K.frame_clock_rows(message))
        except K.FrameClockBroken as e:
            result.frame_clock_error = f"the frame clock log of {which}: {e}"
            return result
    result.frame_clock = rows
    return result


def write_press_log(path: str, rows: Sequence[dict]) -> None:
    """Write the press log: the PRESS_LOG_COLUMNS header, then one row per
    press. A row's other values stay out of the file."""
    with open(path, "w", encoding="utf-8", newline="") as f:
        writer = _press_log_writer(f)
        writer.writeheader()
        writer.writerows(rows)


# The frame clock log's columns: a frame the kit agent's play hook ran on and
# the song clock it read there (RunResult.frame_clock). A log an earlier run
# wrote may hold a third column after these two; a reader finds these two by
# name, so it reads that log the same.
FRAME_CLOCK_COLUMNS = ("frame", "clock_ms")


def write_frame_clock_log(path: str, rows: Sequence[Tuple[Any, Any]]) -> None:
    """Write the frame clock log: the FRAME_CLOCK_COLUMNS header, then one
    row per frame of `rows`, in their order."""
    with open(path, "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(FRAME_CLOCK_COLUMNS)
        writer.writerows(rows)


class PressLogWriter:
    """The press log of a run as it is made, written on a thread of its own,
    so a write that Windows holds up costs the player's thread nothing (PS2
    of docs/superpowers/plans/2026-11-12-player-stall-fixes.md).

    start opens the file, which starts it over, and writes the header; add
    queues a row and makes no file call. Each row is flushed before the next
    is taken, so a worker that dies keeps every row so far. A write that
    fails is kept in `error` and ends the writing; the rows added after it
    are not written, and the caller writes the whole log at the end."""

    _STOP = object()

    def __init__(self, path: str) -> None:
        self.path = path
        self.error: Optional[Exception] = None
        self._rows: "queue.Queue" = queue.Queue()
        self._thread = threading.Thread(target=self._body, name="press log writer",
                                        daemon=True)

    def start(self) -> None:
        self._thread.start()

    def add(self, row: dict) -> None:
        # A copy, so the row the file gets is the row as it was added.
        self._rows.put(dict(row))

    def stop(self, cap_s: float) -> bool:
        """Ask the writer to finish the rows it holds and close the file,
        and wait up to `cap_s` for it. False when it was still writing."""
        self._rows.put(self._STOP)
        self._thread.join(cap_s)
        return not self._thread.is_alive()

    def _body(self) -> None:
        try:
            with open(self.path, "w", encoding="utf-8", newline="") as f:
                writer = _press_log_writer(f)
                writer.writeheader()
                f.flush()
                while True:
                    row = self._rows.get()
                    if row is self._STOP:
                        return
                    writer.writerow(row)
                    f.flush()
        except Exception as e:  # said by the caller, which writes the log whole
            self.error = e


def _press_log_writer(f: TextIO) -> csv.DictWriter:
    # lead_ms stays off the log: a row's clock_ms_at_press already shows it.
    return csv.DictWriter(f, fieldnames=PRESS_LOG_COLUMNS, extrasaction="ignore")


# --- the live script ------------------------------------------------------------

def find_normal_engine(proc, out: Optional[TextIO] = None) -> int:
    """The playing song's engine object, through the capped finder, over the
    normal-mode pattern only: the auto-player does not play a precision-mode
    engine. The finder's progress dots go to `out` (stdout when None).
    LIVE-ONLY: scans the game's memory."""
    return engine_finder.find_live_engine_capped(
        proc, [engine_finder.normal_pattern(proc)], out=out)


def live_press(driver: InputDriver, hwnd: int) -> Callable[..., object]:
    """A press that focuses the game window, then sends the chord's keys. A
    key has no strength, so `axes` goes unused. This key route needs the game
    window in focus and the user's typed `allow key run`; the kit press does
    not. play_chords sends each order group of a chord in its own call.
    LIVE-ONLY: sends input to the game."""
    def press(lanes: List[int], axes: Optional[List[float]] = None) -> object:
        # Keep Clone Hero focused so SendInput reaches it.
        focus_window(hwnd)
        return driver.press_chord(lanes)
    return press


def live_play(chords: Sequence[Chord], *,
              open_proc: Callable = open_process,
              find_engine: Optional[Callable[[object], int]] = None,
              driver: Optional[InputDriver] = None,
              on_press: Optional[Callable[[dict], object]] = None,
              should_stop: Optional[Callable[[], bool]] = None,
              out: Optional[TextIO] = None,
              cap_s: float = RUN_CAP_S) -> RunResult:
    """The keys route: play `chords` against the running game and return
    what the run did. The kit route is live_in_game.

    LIVE-ONLY: opens the game read-only, finds its engine, and sends each
    chord's keys through `driver` (a new InputDriver when None) to the game
    window. When no song starts inside the finder's cap, the result's
    `stop` is STOP_NO_ENGINE and its `message` is the finder's. A key has no
    strength, so no dynamics threshold is read. `on_press`, `should_stop`
    and `cap_s` go to play_chords. `open_proc` and `find_engine` stand in
    for open_process and the capped finder in tests. With no `find_engine` the real search runs
    and its progress dots go to `out`, so a caller that gives `out` a buffer
    (the `ch` MCP server, whose stdout is its protocol channel) gets no
    stdout from the search."""
    out = sys.stdout if out is None else out
    if find_engine is None:
        def find_engine(proc) -> int:
            return find_normal_engine(proc, out=out)
    print("\nConnecting to Clone Hero...", file=out)
    proc = open_proc(read_only=True)
    try:
        proc.verify_targets()

        print("  Waiting for active engine (start/unpause the song)...", file=out)
        try:
            engine_ptr = find_engine(proc)
        except engine_finder.EngineSearchTimeout as e:
            return RunResult(stop=STOP_NO_ENGINE, message=str(e))
        engine = EngineModel(proc)
        engine.use_object(engine_ptr)
        print(f"  Engine at {engine_ptr:#x}, song clock = {engine.song_clock():.2f}s",
              file=out)
        ch_hwnd = find_game_window()
        if ch_hwnd:
            print(f"  Clone Hero window handle: {ch_hwnd:#x}", file=out)
        else:
            print("  WARNING: could not find Clone Hero window", file=out)
        driver = InputDriver() if driver is None else driver
        press = live_press(driver, ch_hwnd)

        # No fill-in between frames: the estimate is the raw clock, and the
        # presses fire on that.
        clock = SongClock(engine.song_clock, max_fill_s=0.0)
        return play_chords(chords, clock, engine.score, press,
                           on_press=on_press, should_stop=should_stop, out=out,
                           cap_s=cap_s)
    finally:
        proc.close()


def live_in_game(chords: Sequence[Chord], *, player,
                 open_proc: Callable = open_process,
                 find_engine: Optional[Callable[[object], int]] = None,
                 on_press: Optional[Callable[[dict], object]] = None,
                 should_stop: Optional[Callable[[], bool]] = None,
                 out: Optional[TextIO] = None,
                 cap_s: float = RUN_CAP_S) -> RunResult:
    """The kit route: open the game read-only, find the engine, work out the
    strengths (with_axes), and hand the run to play_in_game on `player` (a
    kit_tools.GamePlayer), with the engine's clock and score addresses, so
    each press is decided inside the game's own
    pad reads. `find_engine` is where a caller runs anything the play needs
    once the song is found, such as ch_play_chart's pad read. After the
    play, live_in_game waits for the play's frame clock logs
    (collect_frame_clock), so they are in before the caller closes
    `player`. The keys route is live_play.
    LIVE-ONLY."""
    out = sys.stdout if out is None else out
    if find_engine is None:
        def find_engine(proc) -> int:
            return find_normal_engine(proc, out=out)
    proc = open_proc(read_only=True)
    try:
        proc.verify_targets()
        try:
            engine_ptr = find_engine(proc)
        except engine_finder.EngineSearchTimeout as e:
            return RunResult(stop=STOP_NO_ENGINE, message=str(e))
        engine = EngineModel(proc)
        engine.use_object(engine_ptr)
        chords, threshold = with_axes(chords, engine)
        clock_addr, score_addr = engine_addresses(engine)
        result = play_in_game(chords, player, clock_addr=clock_addr, score_addr=score_addr,
                              on_press=on_press, should_stop=should_stop, out=out,
                              cap_s=cap_s)
        result.dyn_threshold = threshold
        return collect_frame_clock(result, player)
    finally:
        proc.close()


def main(argv: Optional[Sequence[str]] = None, *,
         open_proc: Callable = open_process,
         find_engine: Optional[Callable[[object], int]] = None,
         out: Optional[TextIO] = None) -> int:
    """Play a schedule JSON against the running game. Returns the exit code:
    0 and "Done." only when the run sent every press (STOP_DONE), 2 when no
    playing song was found, and 1 for every other stop and for a schedule
    load_schedule refuses, each printed with its reason.

    LIVE-ONLY: the run itself is live_play's. `open_proc` and `find_engine`
    stand in for open_process and the capped finder in tests."""
    out = sys.stdout if out is None else out
    parser = argparse.ArgumentParser(
        description="Play a hydra_replay schedule JSON in Clone Hero.")
    parser.add_argument("schedule_json", help="a hydra_replay schedule JSON")
    parser.add_argument("--log", help="write one CSV row per press here")
    args = parser.parse_args(argv)

    try:
        chords = load_schedule(args.schedule_json).chords
    except ValueError as e:
        print(f"  Refused: {e}", file=out)
        return 1
    print(f"Read {os.path.basename(args.schedule_json)}: {len(chords)} chords", file=out)
    print(f"  First note at {C.ms_to_s(chords[0].ms):.2f}s, "
          f"last at {C.ms_to_s(chords[-1].ms):.2f}s", file=out)

    result = live_play(chords, open_proc=open_proc, find_engine=find_engine,
                       out=out)
    if result.stop == STOP_NO_ENGINE:
        print(f"\n  {result.message}", file=out)
        return 2

    if args.log:
        write_press_log(args.log, result.rows)
        print(f"\n  Press log: {args.log} ({len(result.rows)} rows)", file=out)
    print(f"\n  Sent: {result.sent}, Declined: {result.declined}, "
          f"Wrong-pad presses for skipped fills: {result.skip_fill}, "
          f"Dropped: {result.dropped}, Skipped at the start: {result.skipped}", file=out)
    if result.stop != STOP_DONE:
        print(f"Stopped before the song's end ({result.stop}): {result.message}", file=out)
        return 1
    if result.message:
        # A run can end "done" and still carry notes.
        print(f"  Notes: {result.message}", file=out)
    print("Done.", file=out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
