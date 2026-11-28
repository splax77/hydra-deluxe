"""The Clone Hero MCP server's game-side tools: start and stop the game, read
its stats files, press drum lanes and menu keys, and run the auto-player.

Each tool is a thin call into the module that owns the work (the server
plan's "The tools" and "Who owns which question"; the plan is removed, read it
with git show 444631e6:docs/superpowers/plans/2026-10-28-ch-mcp-server.md).
This module adds only the session state the server keeps
between tool calls: the open bot_run.Run, the backup folder, the play thread
and its press rows, and one scratch folder per session.

Every tool returns plain text and never prints: an MCP server's stdout is its
protocol channel. The server (server.py) builds the one RLock and hands it in;
every tool holds it, so the tools never run at the same time.

The Frida tools (frida_tools.py) build on five methods here: ensure_backup,
launched_at, session_dir, add_stop_hook and play_snapshot.
"""

from __future__ import annotations

import ctypes
import dataclasses
import io
import json
import os
import tempfile
import threading
import time
from typing import Any, Callable, List, Optional, Sequence, Tuple, Union

from tools.ch_mcp import (
    bot_run, build_stamp, compare_scorestats, foreground, game_files, hydra_end, install_chart,
    quiet, recorder_link)
from tools.ch_mcp import frida_attach as FA
from tools.ch_mcp.frida_tools import AGENT_DIR, READ_CAP_S, STATE_AGENT_FILE, StateUnread
from tools.ch_probe.experiments import live
from tools.ch_probe import constants as C
from tools.ch_probe import engine_finder
from tools.ch_probe.experiments import edge_probe, play_chart
from tools.ch_probe.experiments.overlay_logs import PRESS_LOG_COLUMNS, SEND_COLUMN
from tools.ch_probe.input_driver import (
    MENU_KEY_GAP_S, MENU_KEYS, InputDriver, Lane, find_game_window)

# How long ch_install_chart waits for install_chart.install, whose silent
# audio comes from an ffmpeg call with no timeout of its own (the plan's
# question 5d).
INSTALL_CAP_S = 60.0

SCRATCH_PREFIX = "ch_live_"
# ch_run_chart's press logs, numbered in the session folder.
PRESS_LOG_PREFIX = "press-"
# ch_run_chart's record of the agent builds and the hydra_replay build a run
# used (build_stamp.builds_record), with the number of the run's press log.
BUILDS_PREFIX = "builds-"
# The kit route's frame clock log (play_chart.write_frame_clock_log), with the
# number of the run's press log.
FRAME_CLOCK_PREFIX = "frame_clock-"
# ch_run_chart's miss trace (kit_tools.write_miss_log), with the number of the
# run's press log.
MISS_LOG_PREFIX = "misses-"
# ch_run_chart's hit trace (write_hit_log), with the number of the run's press
# log.
HIT_LOG_PREFIX = "hits-"
# ch_start's record of the frame settings its run started with, in the session
# folder (_record_frame_settings writes it).
FRAME_SETTINGS_FILE = "frame-settings.json"
# The file under the temp root that names an open backup and the worker holding
# it, so a worker killed before its restore leaves the next worker a way to put
# the backup back (docs/superpowers/plans/2026-11-06-ch-server-reload.md (removed; git show 6804353f:docs/superpowers/plans/2026-11-06-ch-server-reload.md), design
# point 3). read_marker reads it, _write_marker writes it.
OPEN_RUN_MARKER = "ch_open_run.json"

# What OpenProcess and GetExitCodeProcess answer for pid_running. Both are
# Windows API values, not project thresholds: ERROR_INVALID_PARAMETER is 87 in
# winerror.h (OpenProcess sets it for a pid no process has) and STILL_ACTIVE is
# 259 in Microsoft's GetExitCodeProcess page (the exit code of a process that
# has not ended).
_ERROR_INVALID_PARAMETER = 87
_STILL_ACTIVE = 259

# ch_play_chart's two routes (the plan docs/superpowers/plans/2026-10-30-ch-mcp-in-game-input.md (removed; git show 6804353f:docs/superpowers/plans/2026-10-30-ch-mcp-in-game-input.md), "The
# tools"); play_chart owns their words.
ROUTE_KIT = play_chart.ROUTE_KIT
ROUTE_KEYS = play_chart.ROUTE_KEYS
ROUTES = (ROUTE_KIT, ROUTE_KEYS)
# ch_play_chart's reply when no route is given and the kit is not set up. It
# names the kit setup and not the keys route, so no run takes the keyboard
# unasked (the user's answer to the plan's question 6, 2026-10-30, "Lock it
# too").
NO_ROUTE_NO_KIT = ("refused: no route given and the kit is not set up; "
                   "call ch_kit_setup first")
PLAY_ALREADY_RUNNING = "a play session is already running; call ch_play_stop first"

_NOT_RUNNING = f"{C.PROCESS_NAME} is not running"


def pid_running(pid: int) -> bool:
    """LIVE-ONLY: whether process `pid` still runs. os.kill cannot ask this,
    because on Windows it ends the process. Only a plain no is False: a wrong
    yes costs a by-hand restore, and a wrong no restores under a live run."""
    from ctypes import wintypes  # noqa: PLC0415  (Windows only)
    k32 = bot_run._kernel32()
    k32.GetExitCodeProcess.argtypes = (wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD))
    handle = k32.OpenProcess(bot_run._PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not handle:
        return ctypes.get_last_error() != _ERROR_INVALID_PARAMETER
    try:
        code = wintypes.DWORD()
        if not k32.GetExitCodeProcess(handle, ctypes.byref(code)):
            return True
        return code.value == _STILL_ACTIVE
    finally:
        k32.CloseHandle(handle)


def age_text(seconds: float) -> str:
    """How old something is, as the largest whole unit: minutes, hours or days."""
    minutes = max(0, int(seconds // 60))
    if minutes < 60:
        return f"{minutes} minute{'' if minutes == 1 else 's'}"
    hours = minutes // 60
    if hours < 48:
        return f"{hours} hour{'' if hours == 1 else 's'}"
    return f"{hours // 24} days"


def read_marker(path: str) -> Tuple[int, str]:
    """The pid and the backup folder a marker file holds. Raises OSError when
    the file cannot be read and ValueError when it holds anything else."""
    with open(path, encoding="utf-8") as f:
        marker = json.load(f)
    pid = marker.get("pid") if isinstance(marker, dict) else None
    folder = marker.get("folder") if isinstance(marker, dict) else None
    if type(pid) is not int or pid <= 0 or not isinstance(folder, str) or not folder:
        raise ValueError("it holds no pid and backup folder")
    return pid, folder


def _key_name(vk: int) -> str:
    """A virtual-key code as the letter on the key when it is one."""
    return chr(vk) if ord("A") <= vk <= ord("Z") else f"0x{vk:02X}"


def _lane_list() -> str:
    return ", ".join(lane.name.lower() for lane in Lane)


def _value_text(value) -> str:
    return value if isinstance(value, str) else json.dumps(value, ensure_ascii=False)


# The prefix that marks a key item as text to type rather than a MENU_KEYS name.
TEXT_PREFIX = "text:"


def _menu_key_list() -> str:
    return ", ".join(MENU_KEYS) + f", and {TEXT_PREFIX}<string>"


def split_keys(keys: str) -> List[str]:
    """ch_key's comma list as press_keys items. A text item runs to the end of
    the string, so a comma inside it is typed, not split."""
    items: List[str] = []
    rest = keys
    while rest:
        if rest.lstrip().startswith(TEXT_PREFIX):
            items.append(rest.lstrip())
            break
        head, _sep, rest = rest.partition(",")
        if head.strip():
            items.append(head.strip())
    return items


def cap_for_end(length_ms: Optional[float]) -> float:
    """The wall-time cap for a run of a song whose Hydra song end is
    `length_ms`: bot_run.run_cap_s of it, or play_chart.RUN_CAP_S when no end
    is known. Every run cap the server picks comes through here."""
    return play_chart.RUN_CAP_S if length_ms is None else bot_run.run_cap_s(length_ms)


HELD_GAME_REFUSED = ("refused: this game was launched with its song held at the first frame "
                     "(ch_start's hold), which only ch_run_chart releases; use ch_run_chart, "
                     "or ch_start with hold=False; nothing started")


def hold_for_launch(hold: bool, human: bool, song_folder: Optional[str]) -> bool:
    """Whether ch_start arms the launch agent's hold at the song's first
    frame: only a human launch with a song folder loads that agent."""
    return hold and human and song_folder is not None


def schedule_run_cap_s(schedule_json: str) -> Tuple[float, float]:
    """cap_for_end of the song end the run's schedule holds, read through
    hydra_end.song_length_ms with no new dump, and that end. Raises
    hydra_end.SongEndMissing (a ValueError) when the schedule names none."""
    end_ms = hydra_end.song_length_ms(schedule_json)
    return cap_for_end(end_ms), end_ms


def find_run_engine(proc) -> int:
    """LIVE-ONLY: ch_run_chart's one engine search, with its progress dots
    dropped, because the server's stdout is its protocol channel. It is the
    auto-player's search, not the watch's: sp_watch.find_engine_live scans the
    game's memory once for each window pattern, which the first press cannot
    wait for, and the patterns only it scans for are ones the auto-player
    never plays on. A run with no normal-mode engine (no song playing, or a
    precision-mode one) ends here as the search's timeout, so the reply says
    which engines were searched."""
    try:
        return play_chart.find_normal_engine(proc, out=io.StringIO())
    except engine_finder.EngineSearchTimeout as e:
        raise engine_finder.EngineSearchTimeout(
            f"{e} (ch_run_chart searched normal-mode engines only, as ch_play_chart does; "
            "a precision-mode engine is not found here)") from e


def check_held_engine(address: int) -> Optional[str]:
    """LIVE-ONLY: why the engine address a held run read by the pointer path
    may not be played on, or None. It must be one of the objects the
    finder's own scan (engine_finder.scan_for_engine) finds holding the
    normal-mode window pattern (engine_finder.normal_pattern), on the game
    opened read-only, and it must hold a hit window
    (engine_finder.holds_a_window), as the finder's live engine must."""
    from tools.ch_probe.process import open_process
    proc = open_process(read_only=True)
    try:
        proc.verify_targets()
        hits, _regions, _bytes = engine_finder.scan_for_engine(
            proc, *engine_finder.normal_pattern(proc))
        if address not in hits:
            return (f"the engine by path, {address:#x}, is not among the {len(hits)} objects "
                    "holding the normal-mode window pattern (engine_finder.scan_for_engine)")
        if not engine_finder.holds_a_window(proc, address):
            return (f"the engine by path, {address:#x}, holds no hit window, so it is an empty "
                    "or freed object (engine_finder.holds_a_window)")
    finally:
        proc.close()
    return None


def first_press_line(rows: Sequence[dict]) -> str:
    """Which chord a run's press rows start at; `rows` holds at least one."""
    return f"first press chord index {rows[0]['index']} at {rows[0]['chart_ms']} ms"


# The words a reply names each pad by.
_LANE_WORDS = {
    Lane.KICK: "kick", Lane.RED: "red",
    Lane.YELLOW: "yellow tom", Lane.BLUE: "blue tom", Lane.GREEN: "green tom",
    Lane.YELLOW_CYMBAL: "yellow cymbal", Lane.BLUE_CYMBAL: "blue cymbal",
    Lane.GREEN_CYMBAL: "green cymbal",
}


def _gem_words(lanes: Sequence[int]) -> str:
    return ", ".join(_LANE_WORDS[Lane(lane)] for lane in lanes)


def _ms_text(ms: float) -> str:
    """A time in ms to two places, with trailing zeros dropped."""
    return f"{ms:.2f}".rstrip("0").rstrip(".")


def declined_line(chords: Sequence[play_chart.Chord], doc: dict) -> str:
    """Which chords the schedule `doc` declines (its rows marked `declined`),
    each with the gems its `kept_gems` still sends. `chords` are the same
    file's, as play_chart.load_schedule read them."""
    kept = {row["index"]: row["kept_gems"] for row in doc["chords"] if row["declined"]}
    items = [f"{chord.index} "
             f"({_gem_words([chord.lanes[k] for k in kept[chord.index]]) or 'nothing sent'})"
             for chord in chords if chord.declined]
    return f"declined: chords {', '.join(items) or 'none'}"


# What dropped_line adds after a chord whose first row went out and a later
# order group of which was dropped: the sent line counts that chord as sent.
LATER_GROUP_ONLY = "(later group only)"


def dropped_line(rows: Sequence[dict]) -> str:
    """Which chords play_chart dropped (a row saying DROPPED in the send
    column), each once, in the order the rows hold them. A chord whose first
    row is not DROPPED is marked LATER_GROUP_ONLY. Only the send column is
    read."""
    first_send: dict = {}
    dropped: List[int] = []
    for r in rows:
        first_send.setdefault(r["index"], r.get(SEND_COLUMN))
        if r.get(SEND_COLUMN) == play_chart.DROPPED and r["index"] not in dropped:
            dropped.append(r["index"])
    items = [f"{index}" if first_send[index] == play_chart.DROPPED
             else f"{index} {LATER_GROUP_ONLY}" for index in dropped]
    return f"dropped: chords {', '.join(items)}" if items else "dropped: none"


# The schedule's names for the two squeeze kinds (`kind` of a squeeze in
# schedule_json, tools/replay_schedule.cpp), and the words a reply says for
# each.
_SQUEEZE_WORDS = {"SqIn": ("in", "squeeze-in"), "SqOut": ("out", "squeeze-out")}


def _squeezes(doc: dict) -> List[dict]:
    """Every squeeze of the schedule `doc`, in activation order."""
    return [q for act in doc["activations"] for q in act["squeezes"]]


def _ratio_text(ratio: dict) -> str:
    """A squeeze's `ratio` (end shift per ms of lead, early and late) as the
    reply prints it: one number when the two are the same, else both."""
    if ratio["early"] == ratio["late"]:
        return f"ratio {ratio['early']:.4f}"
    return f"ratio {ratio['early']:.4f} early, {ratio['late']:.4f} late"


def _room_text(anchor_room_ms: float, squeeze_room_ms: float) -> str:
    """A squeeze's two rooms as the reply prints them, to one place: once
    when they print the same, else each."""
    anchor, squeeze = f"{anchor_room_ms:.1f}", f"{squeeze_room_ms:.1f}"
    if anchor == squeeze:
        return f"room {anchor} ms both presses"
    return f"anchor room {anchor} ms, squeeze room {squeeze} ms"


def anchor_lines(doc: dict) -> List[str]:
    """One line per timed squeeze of the schedule `doc`: which chord leads
    it (`anchor_chord`), by how much and which way (`anchor_aim_ms`), the end
    that plans (`planned_end_ms`), the squeeze's `ratio` and both presses'
    rooms. Every number is the file's."""
    lines = []
    for q in _squeezes(doc):
        if q["needs_no_timing"]:
            continue
        aim = q["anchor_aim_ms"]
        lines.append(f"chord {q['anchor_chord']} pressed {abs(aim):.1f} ms "
                     f"{'early' if aim < 0 else 'late'} for the "
                     f"{_SQUEEZE_WORDS[q['kind']][1]} at chord {q['chord']} "
                     f"(end planned {q['planned_end_ms']:,.1f} ms, {_ratio_text(q['ratio'])}, "
                     f"{_room_text(q['anchor_room_ms'], q['squeeze_room_ms'])})")
    return lines


def _number(value) -> Optional[float]:
    """A row value as a number, or None when it is empty or not one."""
    if value is None or value == "":
        return None
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def scored_between_lines(rows: Sequence[dict]) -> List[str]:
    """Who the points scored between presses go to (`scored_between`, which
    play_chart writes on the row after them): each amount to the latest
    declined chord before it not yet credited, as "chord 854 granted 200
    before chord 855", or "unexplained" when no declined chord waits. One
    line, empty when no row carries a non-zero amount."""
    pending: List[int] = []
    # A split declined chord has a row per group; it waits once.
    declined = set()
    items = []
    for row in rows:
        amount = _number(row.get("scored_between"))
        if amount:
            amount_text = f"{amount:g}"
            if pending:
                items.append(f"chord {pending.pop()} granted {amount_text} before chord "
                             f"{row['index']}")
            else:
                items.append(f"{amount_text} unexplained before chord {row['index']}")
        if row.get(SEND_COLUMN) == play_chart.DECLINED and row["index"] not in declined:
            declined.add(row["index"])
            pending.append(row["index"])
    return ["scored between presses: " + ", ".join(items)] if items else []


def squeeze_lines(chords: Sequence[play_chart.Chord], doc: dict) -> List[str]:
    """What the reply says about the squeezes of the schedule `doc`: one line
    naming each squeeze chord and, for each of its presses, the judge time
    the file aims it at (or that it has no aim, and goes on the first read
    inside its band) and the band it must land in, or that it needs no
    timing, then anchor_lines. `chords` are the same file's, as
    play_chart.load_schedule read them. Every number is the file's. Empty
    when the file has no squeeze."""
    squeezes = _squeezes(doc)
    if not squeezes:
        return []
    by_index = _presses_by_index(play_chart.press_plan(chords))

    items = []
    for q in squeezes:
        short, _word = _SQUEEZE_WORDS[q["kind"]]
        if q["needs_no_timing"]:
            items.append(f"chord {q['chord']} {short} (needs no timing)")
            continue
        clauses = []
        for press in by_index[q["chord"]]:
            band = press.band
            front = "(" if band["from_strict"] else "["
            when = ("no aim" if press.at_ms is None
                    else f"aimed at {_ms_text(press.at_ms)} ms")
            gems = "" if q["kind"] == "SqIn" else _gem_words(press.lanes) + " "
            clauses.append(gems + when + f", band {front}{_ms_text(band['from_ms'])}, "
                                         f"{_ms_text(band['to_ms'])}] ms")
        items.append(f"chord {q['chord']} {short} ({'; '.join(clauses)})")
    return ["squeezes: " + ", ".join(items)] + anchor_lines(doc)


# When each route puts a later order group down, in its own words: the kit
# agent's scheduler (press_schedule.ts) and the keys route's play_chords.
_LATER_GROUP_WHEN = {ROUTE_KIT: "the frame after", ROUTE_KEYS: "on the next clock read"}


def order_lines(chords: Sequence[play_chart.Chord], doc: dict, route: str) -> List[str]:
    """What the reply says about the chords the schedule `doc` presses in
    order groups (presses that follow another group): one line naming each
    such chord, its first press's gems, then each later press's gems, each
    with when `route` (ROUTE_KIT or ROUTE_KEYS) puts it down after the group
    before it. A timed squeeze-out's presses are the squeeze line's, not this
    one's. Empty when no chord is split."""
    when = _LATER_GROUP_WHEN[route]
    by_index = _presses_by_index(play_chart.press_plan(chords))
    squeeze_outs = {q["chord"] for q in _squeezes(doc)
                    if q["kind"] == "SqOut" and not q["needs_no_timing"]}
    items = []
    for chord in chords:
        presses = by_index.get(chord.index, [])
        if len(presses) < 2 or chord.index in squeeze_outs:
            continue
        first = presses[0]
        later = [f"then {_gem_words(p.lanes)} {when}" for p in presses[1:]]
        items.append(f"{chord.index} ({', '.join([_gem_words(first.lanes)] + later)})")
    if not items:
        return []
    return ["order: chords " + ", ".join(items)]


def _presses_by_index(presses: Sequence[play_chart.Press]) -> dict:
    """press_plan's presses grouped by chord `index`, each group in firing
    order."""
    grouped: dict = {}
    for press in presses:
        grouped.setdefault(press.index, []).append(press)
    return grouped


class ChordsRefused(Exception):
    """A schedule file no run can start from; the text says why."""


def chords_to_play(schedule_json: str,
                   route: str = ROUTE_KIT) -> Tuple[List[play_chart.Chord], List[str]]:
    """The chords of the hydra_replay schedule `schedule_json`, as
    play_chart.load_schedule reads them, and the reply's lines about them:
    declined_line, then squeeze_lines, then order_lines for `route`.
    ch_play_chart, ch_run_chart, ch_edge_probe and
    tools/ch_probe/prep_inputs.py all load through here; prep_inputs plays
    nothing and passes no route, so its order line is the kit's. Raises
    ChordsRefused saying why no run can start from the file: load_schedule's
    refusal in its own words, or a file that cannot be read."""
    doc = schedule_doc(schedule_json)
    try:
        chords = play_chart.load_schedule(schedule_json).chords
    except ValueError as e:
        raise ChordsRefused(str(e)) from e
    except (OSError, KeyError, IndexError, TypeError) as e:
        raise ChordsRefused(f"could not read {schedule_json}: {type(e).__name__}: {e}") from e
    try:
        lines = [declined_line(chords, doc)]
        lines.extend(squeeze_lines(chords, doc))
        lines.extend(order_lines(chords, doc, route))
    except (KeyError, IndexError, TypeError) as e:
        raise ChordsRefused(f"could not read {schedule_json}: {type(e).__name__}: {e}") from e
    return chords, lines


def schedule_doc(schedule_json: str) -> dict:
    """The schedule file `schedule_json` as JSON, read as written. Raises
    ChordsRefused when it cannot be read or is not a JSON object."""
    try:
        with open(schedule_json, encoding="utf-8") as f:
            doc = json.load(f)
    except (OSError, ValueError) as e:
        raise ChordsRefused(f"could not read {schedule_json}: {type(e).__name__}: {e}") from e
    if not isinstance(doc, dict):
        raise ChordsRefused(f"could not read {schedule_json}: it is not a JSON object")
    return doc


def path_index_refusal(doc: dict, schedule_json: str, path_index: object) -> Optional[str]:
    """Why a run asked for path `path_index` may not play the schedule `doc`
    (read from `schedule_json`), or None when the schedule says it was made
    from that path. The schedule's `path_source` is the one record of its
    path (tools/replay.cpp, cmd_schedule writes it); a schedule without one
    is refused, because its path is unknown (D318 item 4). The text names
    each path by play_chart.shown_number (D354 item 5), and beside it the
    `path_index` that path has, which counts from 0 as the argument and the
    file do."""
    if not isinstance(path_index, int) or isinstance(path_index, bool):
        return f"refused: path_index is {path_index!r}, not a whole number; nothing started"
    source = doc.get("path_source")
    index = source.get("index") if isinstance(source, dict) else None
    if not isinstance(index, int) or isinstance(index, bool):
        return (f"refused: {schedule_json} has no path_source index, so the path it plays "
                "is unknown; make it again with hydra_replay schedule; nothing started")
    if index != path_index:
        return (f"refused: {schedule_json} was made from path "
                f"{play_chart.shown_number(index)} of {source.get('file')} "
                f"(path_index {index}), but this run asked for path "
                f"{play_chart.shown_number(path_index)} (path_index {path_index}); "
                "nothing started")
    return None


# The schedule file's key for the song speed, in percent, that hydra_replay
# schedule made it at (tools/replay_schedule.cpp writes it; it names the speed the way
# app::Settings and core::Song do).
SCHEDULE_SPEED_KEY = "speed_percent"

# The speed of a schedule that has no SCHEDULE_SPEED_KEY: hydra_replay wrote
# such files before it took a speed, so it made them at the default speed,
# kNormalSpeedPercent in src/core/model.h.
UNRECORDED_SCHEDULE_SPEED = 100

# The song speed of a game whose start set none: the game's own default, which
# no file loads (TM-58 on docs/clone-hero/03-timing.md).
GAME_DEFAULT_SONG_SPEED = 100


def song_speed_refusal(doc: dict, schedule_json: str, game_speed: Optional[int]) -> Optional[str]:
    """Why a run may not play the schedule `doc` (read from `schedule_json`)
    in a game at `game_speed`, or None when the schedule was made at that
    speed. `game_speed` is the speed this session's ch_start set in the game
    (GameTools.started_song_speed); None means it set none, so the game is at
    GAME_DEFAULT_SONG_SPEED. A schedule's press times hold only at the speed
    it was made at, and nothing rescales them, so another speed is refused."""
    game = GAME_DEFAULT_SONG_SPEED if game_speed is None else game_speed
    made = doc.get(SCHEDULE_SPEED_KEY, UNRECORDED_SCHEDULE_SPEED)
    if not isinstance(made, int) or isinstance(made, bool):
        return (f"refused: {schedule_json} records its song speed as {made!r}, not a whole "
                "percent, so the speed it was made at is unknown; make it again with "
                "hydra_replay schedule; nothing started")
    if made != game:
        how = ("this session's ch_start set it" if game_speed is not None
               else "this session's ch_start set no speed, so the game is at its default")
        return (f"refused: {schedule_json} was made at song speed {made}%, but the game is "
                f"at {game}% ({how}); make the schedule at {game}% or start the game at "
                f"{made}%; nothing started")
    return None


def schedule_chart_folder(doc: dict, schedule_json: str) -> str:
    """The song folder of the chart the schedule `doc` was made from: the
    folder of its `chart`, the --chart file hydra_replay schedule read.
    Raises ChordsRefused when the schedule names no chart, or names it by a
    relative path, which says nothing about where the chart is."""
    chart = doc.get("chart")
    if not isinstance(chart, str) or not chart:
        raise ChordsRefused(f"refused: {schedule_json} names no chart, so the song it is for "
                            "is unknown; make it again with hydra_replay schedule; "
                            "nothing started")
    if not os.path.isabs(chart):
        raise ChordsRefused(f"refused: {schedule_json} names its chart by the relative path "
                            f"{chart}, so the song folder it is for is unknown; make it again "
                            "with an absolute --chart; nothing started")
    return os.path.dirname(chart)


def run_agent_paths(launch_agent: Optional[str]) -> List[str]:
    """The built agents a ch_run_chart run loads, for its builds record:
    `launch_agent` (the launch agent of a game the server launched for a
    human player; None for any other game), then the state agent ch_attach
    loads and the kit agent ch_kit_setup loads. Each file name is its
    loader's own constant."""
    # kit_tools imports this module, so it is imported here, not at the top.
    from tools.ch_mcp.kit_tools import KIT_AGENT_FILE
    paths = [os.path.join(AGENT_DIR, STATE_AGENT_FILE), os.path.join(AGENT_DIR, KIT_AGENT_FILE)]
    if launch_agent is not None:
        paths.insert(0, launch_agent)
    return paths


def write_builds_record(path: str, agent_paths: Sequence[str], doc: dict) -> None:
    """Write build_stamp.builds_record of `agent_paths` and the schedule
    `doc` to `path` as JSON."""
    record = build_stamp.builds_record(agent_paths, doc)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(record, f, indent=2, sort_keys=True)
        f.write("\n")


# The hit trace CSV's first column: which of the agent's row kinds the row is.
HIT_KIND_COLUMN = "kind"


def hit_csv_columns() -> Tuple[str, ...]:
    """The hit trace CSV's columns: HIT_KIND_COLUMN, then every field of
    kit_tools.HIT_TRACE_FIELDS once, in the order the kinds first name them.
    A kind's row leaves the fields it lacks empty."""
    # kit_tools imports this module.
    from tools.ch_mcp import kit_tools as KT
    columns = [HIT_KIND_COLUMN]
    for fields in KT.HIT_TRACE_FIELDS.values():
        columns.extend(f for f in fields if f not in columns)
    return tuple(columns)


def hit_csv_rows(rows_by_kind: dict) -> List[dict]:
    """One CSV row per row of kit_tools.hit_trace_rows' result, all kinds in
    one list: each kind's rows in the order the agent saw them, the kinds in
    HIT_TRACE_FIELDS's order. The values are the agent's, unchanged."""
    from tools.ch_mcp import kit_tools as KT
    return [{HIT_KIND_COLUMN: kind, **row}
            for kind in KT.HIT_TRACE_FIELDS for row in rows_by_kind.get(kind, [])]


def write_hit_log(path: str, rows: Sequence[dict]) -> None:
    """Write hit_csv_rows' rows to `path` with hit_csv_columns."""
    import csv
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=hit_csv_columns())
        w.writeheader()
        w.writerows(rows)


@dataclasses.dataclass(frozen=True)
class RunParts:
    """The tools ch_run_chart chains, which each import this module:
    frida_tools.FridaTools, kit_tools.KitTools and sp_tools.SpTools."""
    frida: Any
    kit: Any
    sp: Any


@dataclasses.dataclass(frozen=True)
class PressResult:
    """What one press call did. `sent` is True only when the keys went out;
    a refusal (an unknown key or lane, no game window) leaves it False.
    `text` is the reply the tool prints either way."""
    sent: bool
    text: str


@dataclasses.dataclass
class _PlaySession:
    """One ch_play_chart run. The thread appends to `rows` through on_press;
    `result` is set when live_in_game or live_play returns."""
    score_json: str
    chord_count: int
    log_path: Optional[str]
    # The run cap handed to the player; None leaves the player's own.
    cap_s: Optional[float] = None
    # The engine search handed to the player; None leaves the player's own.
    find_engine: Optional[Callable[[object], int]] = None
    thread: Optional[threading.Thread] = None
    stop: threading.Event = dataclasses.field(default_factory=threading.Event)
    # Set at the first press row, or when the run ends with none.
    pressed: threading.Event = dataclasses.field(default_factory=threading.Event)
    rows: list = dataclasses.field(default_factory=list)
    result: Optional[play_chart.RunResult] = None
    error: Optional[str] = None
    # What became of the press log, set when the run ends.
    log_note: Optional[str] = None
    # The press log's writer while the run makes rows; None with no log.
    writer: Optional[play_chart.PressLogWriter] = None
    # Called on each press row before it is kept: ch_edge_probe's
    # edge_probe.ProbeRun.mark_row. None keeps the rows as they come.
    mark_row: Optional[Callable[[dict], None]] = None
    # The kit agent (kit_tools.GamePlayer) on the kit route, which times the
    # presses on the game's frames; None presses keys through the driver on
    # live_play's Python loop.
    player: Any = None
    # Where the kit route's frame clock log goes (RunResult.frame_clock), and
    # what became of it once the run ends; None writes none.
    frame_clock_path: Optional[str] = None
    frame_clock_note: Optional[str] = None
    # Where ch_run_chart's miss trace goes, the miss_trace.json it was
    # started with, and what became of it once the run ends; None writes none.
    miss_path: Optional[str] = None
    miss_block: Optional[dict] = None
    miss_note: Optional[str] = None
    # Where ch_run_chart's hit trace goes, and what became of it once the run
    # ends; None when the run started no hit trace.
    hit_path: Optional[str] = None
    hit_note: Optional[str] = None
    # ch_play_chart's kit route: what its pad read found, once the engine
    # search has run it (GameTools._engine_then_pad_read); None before.
    pad_line: Optional[str] = None

    def running(self) -> bool:
        return self.thread is not None and self.thread.is_alive()


class GameTools:
    """The fourteen game-side tools and the session state between them.

    Every outside seam is an argument, so the tests swap each for a fake:
    `env` (bot_run.Env: the exe, the user folders, the launch, the clock and
    the stamp), `driver` (the input driver), `live_play`, `live_in_game` and
    `live_press` (play_chart's), `install` (install_chart's), `find_window` (input_driver's),
    `compare` (compare_scorestats'), `wait_thread` (how ch_install_chart waits
    on its worker), `set_setting` (game_files.set_game_setting),
    `make_watch` (builds the foreground.ForegroundWatch ch_start starts; None
    builds the real one on `find_window`), `make_recorder` (builds the
    recorder_link.RecorderLink ch_start starts), `is_pid_running` (pid_running)
    and `scratch_root` (the temp root the session folders and OPEN_RUN_MARKER go
    under). `lock` is the server's one RLock; this class never makes its own.

    Building one reads a marker a previous worker left (_read_marker_at_start)
    and restores nothing: the user's answer to the reload plan's question 9."""

    def __init__(self, env: bot_run.Env, lock, scratch_root: Optional[str] = None, *,
                 driver: Optional[InputDriver] = None,
                 live_play: Callable = play_chart.live_play,
                 live_in_game: Callable = play_chart.live_in_game,
                 live_press: Callable = play_chart.live_press,
                 install: Callable = install_chart.install,
                 find_window: Callable[[], int] = find_game_window,
                 compare: Callable = compare_scorestats.compare,
                 wait_thread: Callable[[threading.Thread, float], None] = bot_run.join_thread,
                 set_setting: Callable[[str, str, str], None] = game_files.set_game_setting,
                 make_watch: Optional[Callable[[], foreground.ForegroundWatch]] = None,
                 make_recorder: Callable[[], recorder_link.RecorderLink] = recorder_link.RecorderLink,
                 is_pid_running: Callable[[int], bool] = pid_running):
        self._env = env
        self._lock = lock
        self._scratch_root = scratch_root or tempfile.gettempdir()
        self._driver = driver if driver is not None else InputDriver()
        self._live_play = live_play
        self._live_in_game = live_in_game
        # The held run's engine check; tests put a stand-in here, since the
        # real one scans the game's memory.
        self._check_held_engine: Callable[[int], Optional[str]] = check_held_engine
        # ch_play_chart's kit route engine search (_engine_then_pad_read);
        # tests put a stand-in here, since the real one scans the game's
        # memory.
        self._find_play_engine: Callable[..., int] = play_chart.find_normal_engine
        self._live_press = live_press
        self._install = install
        self._find_window = find_window
        self._compare = compare
        self._wait_thread = wait_thread
        self._set_setting = set_setting
        self._make_watch = make_watch or (lambda: foreground.ForegroundWatch(
            self._find_window, foreground.foreground_window, time.monotonic, time.sleep))
        self._is_pid_running = is_pid_running

        self._run: Optional[bot_run.Run] = None
        # The foreground watch of the run the server started; None otherwise.
        self._watch: Optional[foreground.ForegroundWatch] = None
        self._recorder = make_recorder()
        # The backup taken for a game the server did not start (question 2).
        self._adopted_backup: Optional[str] = None
        self._scratch: Optional[str] = None
        self._count = 0
        self._last_stats: Optional[str] = None
        self._play: Optional[_PlaySession] = None
        self._press_log_count = 0
        self._stop_hooks: List[Callable[[], object]] = []
        # What ch_run_chart chains, handed in by use_run_parts. None until then.
        self._run_parts: Optional[RunParts] = None
        # The backup folder of the marker this worker wrote or adopted, the only
        # marker it may delete. A marker it did not take stays another's.
        self._marked: Optional[str] = None
        # True while `_adopted_backup` came from a marker. Nothing restores it
        # without a ch_stop: the user's answer to the reload plan's question 9.
        self._from_marker = False
        # What ch_status says about the marker found at start. The adoption
        # line goes once its backup is restored; the other outcomes stay.
        self._adoption_line: Optional[str] = None
        self._marker_line: Optional[str] = None
        self._read_marker_at_start()

    # -- the interface frida_tools builds on ------------------------------------

    def ensure_backup(self) -> str:
        """Take the backup for a game the server did not start, once. Returns
        nothing when a run or an earlier call already holds one; otherwise
        the line naming the new backup folder."""
        with self._lock:
            if self._run is not None or self._adopted_backup is not None:
                return ""
            scratch = self._new_scratch()
            self._adopted_backup = game_files.backup(
                scratch, stamp=self._env.stamp, run_reg=self._env.run_reg)
            lines = [f"backup folder: {self._adopted_backup} (taken now, because the server "
                     "did not start this game; ch_stop restores it)"]
            self._write_marker(self._adopted_backup, lines)
            return "\n".join(lines)

    def launched_at(self) -> Optional[float]:
        """When the server launched the open run's game, on env.now; None when
        the server did not start the game."""
        with self._lock:
            return self._run.launched_at if self._run is not None else None

    def song_length_ms(self) -> Optional[int]:
        """The length ch_start printed for the open run's song, in ms; None
        with no run or no song on its command line."""
        with self._lock:
            return self._run.length_ms if self._run is not None else None

    def session_dir(self) -> str:
        """The session's scratch folder, made on the first call. It holds the
        backups, the stats copies, the play logs and the Frida logs."""
        with self._lock:
            return self._scratch if self._scratch is not None else self._new_scratch()

    def cap_for_end(self, length_ms: Optional[float]) -> float:
        """The module's cap_for_end, for callers that hold only this object."""
        return cap_for_end(length_ms)

    def open_lines(self) -> List[str]:
        """What the game side holds open, one line each: the run with its
        backup folder, an adopted backup, a running play session, a running
        machine recorder. The server's Helper.open_items adds the other tools'
        lines."""
        with self._lock:
            lines: List[str] = []
            if self._run is not None:
                lines.append(f"run: game pid {self._run.game.pid}, "
                             f"backup folder {self._run.backup_dir}")
            elif self._adopted_backup is not None:
                lines.append(f"adopted backup: {self._adopted_backup}")
            if self._play is not None and self._play.running():
                lines.append(f"play session: running, {len(self._play.rows)} presses so far")
            if self._recorder.running():
                lines.append(self._recorder.line())
            return lines

    def add_stop_hook(self, hook: Callable[[], object]) -> None:
        """Run `hook` at the start of ch_stop and shutdown, before the game is
        stopped, in the order the hooks were added. A hook may return a line
        for the reply."""
        with self._lock:
            self._stop_hooks.append(hook)

    def play_snapshot(self) -> Optional[dict]:
        """While a play session exists: {"last_row": the last press row or
        None, "press_count": the rows delivered so far, "stop": the run's stop
        reason, or None while it runs, "message": the run's RunResult.message,
        empty while it runs or when it left no result, "press_log": the press
        log's path, or None when the session writes none}. None when no play
        session ever ran."""
        with self._lock:
            play = self._play
            if play is None:
                return None
            rows = list(play.rows)
            ended = not play.running()
            return {"last_row": rows[-1] if rows else None,
                    "press_count": len(rows),
                    "press_log": play.log_path,
                    "stop": self._stop_reason(play) if ended else None,
                    "message": play.result.message if ended and play.result is not None
                    else ""}

    # -- starting, stopping and status --------------------------------------------

    def ch_start(self, song_folder: Optional[str] = None, player: str = bot_run.DEFAULT_PLAYER,
                 profile: Optional[str] = None, human: bool = False,
                 frame_multiplier: Optional[int] = None,
                 song_speed: Optional[int] = None, hold: bool = True) -> str:
        """Check the machine is quiet (quiet.quiet_report), back up the
        Rewired registry key (game_files.backup; no file is backed up), set
        settings.ini's pause_on_focus_lost line for the run (nothing puts it
        back: it stays at the run's value after the run), then start
        the game minimized and start the foreground watch: with a song folder
        the bot plays it from the command line; with none the game opens at
        its menu. With `human` and a song folder a human player plays it
        instead (bot_run.launch_human), and `human` with no song folder is
        refused before anything runs. With `frame_multiplier`, the
        multiplier's line is set too, beside the pause line and left the
        same way; _frame_multiplier_refusal says when it is refused, before
        anything runs. Every start records the frame settings in its session
        folder (_record_frame_settings). An open run is stopped and restored
        first, so its game is not read as load. A machine that is not quiet
        refuses the launch before any backup or folder, and a quiet one puts
        the report's lines first in the reply. The machine recorder starts
        after the check and before the launch, with no wait, and hears the
        game's pid once the launch is back; a launch that fails stops it."""
        with self._lock:
            refusal = (bot_run.human_refusal(human, song_folder)
                       or bot_run.song_speed_refusal(song_speed, human, song_folder,
                                                     self._env.launch_patch_path))
            if refusal is not None:
                return refusal
            if frame_multiplier is not None:
                refusal = self._frame_multiplier_refusal(frame_multiplier)
                if refusal is not None:
                    return refusal
            lines: List[str] = []
            if self._from_marker:
                return (f"refused: {self._pending_text()}; call ch_stop to restore it, then "
                        "ch_start")
            if self._run is not None or self._adopted_backup is not None:
                lines.append("a run was open; stopping it first:")
                if not self._stop_all(lines):
                    lines.append("the new run was not started")
                    return "\n".join(lines)
            report = quiet.quiet_report(quiet.LIVE_ENV)
            if not report.quiet:
                lines.append(quiet.refusal_text(report))
                return "\n".join(lines)
            lines.extend(report.lines)
            scratch = self._new_scratch()
            in_scratch = set(os.listdir(scratch))
            env = self._env_into(lines)
            # One dump of the song's chart serves the recorder's cap and the
            # run's; a song with no end is refused by start_run below, in its
            # own place, so the reply keeps its order.
            song_end: Union[None, Tuple[float, str], bot_run.SongLengthMissing] = None
            if song_folder is not None:
                try:
                    song_end = bot_run.song_length_ms(os.path.abspath(song_folder))
                except bot_run.SongLengthMissing as e:
                    song_end = e
            self._start_recorder(scratch, cap_for_end(
                song_end[0] if isinstance(song_end, tuple) else None), lines)

            def before_launch() -> None:
                # start_run takes the backup and launches in one call, so this
                # is the one moment between them: the backup is whole, and
                # the game has not started yet.
                self._mark_new_backup(scratch, in_scratch, lines)
                lines.append(self._pause_setting())
                before = self._frame_settings()
                if frame_multiplier is not None:
                    lines.append(self._frame_multiplier_setting(
                        frame_multiplier, before[game_files.FRAME_MULTIPLIER]))
                self._record_frame_settings(scratch, before, lines)

            try:
                try:
                    if isinstance(song_end, bot_run.SongLengthMissing):
                        raise song_end
                    run = bot_run.start_run(song_folder, player=player, profile=profile,
                                            backup_root=scratch, env=env,
                                            before_launch=before_launch, human=human,
                                            song_end=song_end, song_speed=song_speed,
                                            hold=hold_for_launch(hold, human, song_folder))
                except BaseException:
                    self._stop_recorder(lines)
                    self._settle_failed_start(lines)
                    raise
            except bot_run.SongLengthMissing as e:
                lines.append(str(e))
                return "\n".join(lines)
            except bot_run.LaunchFailed as e:
                lines.append(f"the human launch failed: {e}")
                return "\n".join(lines)
            except OSError as e:
                lines.append(f"could not start the game: {e}")
                return "\n".join(lines)
            self._run = run
            self._tell_recorder(f"pid {run.game.pid}", lines)
            self._watch = self._make_watch()
            self._watch.start()
            if run.length_ms is None:
                lines.append("song length: none (no song on the command line; pick one in "
                             "the game's menu)")
            else:
                lines.append(f"song length: {run.length_ms} ms, from {run.length_source}")
            return "\n".join(lines)

    def ch_stop(self) -> str:
        """Stop the machine recorder, run the stop hooks, stop the play
        session, then stop the game the server started (bot_run.finish_run)
        and put the Rewired registry key back from the backup. No file in the
        game's folders is touched: settings.ini keeps the run's
        pause_on_focus_lost value, and the files the game saves itself stay
        as the game left them. A game the server did not start is left
        running and only the key is restored."""
        with self._lock:
            lines: List[str] = []
            self._stop_all(lines)
            return "\n".join(lines)

    def shutdown(self) -> str:
        """The server's exit (question 3): the same steps as ch_stop. A game
        the server started is terminated, then the key is restored; for a
        game it did not start, the key is restored and the game stays. A
        backup adopted from a marker is left, with its marker, for a ch_stop."""
        with self._lock:
            lines: List[str] = []
            self._stop_all(lines, at_exit=True)
            return "\n".join(lines)

    def _pause_setting(self) -> str:
        """Set settings.ini's pause_on_focus_lost line to its run value and
        say so. A file without the line is left as it is, and the line says
        the game may pause while it is not in front."""
        path = os.path.join(self._env.documents_dir, game_files.SETTINGS)
        key, value = game_files.PAUSE_ON_FOCUS_LOST, game_files.PAUSE_ON_FOCUS_LOST_RUN_VALUE
        try:
            self._set_setting(path, key, value)
        except (game_files.SettingNotFound, OSError) as e:
            return (f"{game_files.SETTINGS}: {key} not set to {value} ({e}); the game may "
                    "pause while it is not in front")
        return (f"{game_files.SETTINGS}: {key} set to {value} for this run (not put back "
                "after the run)")

    def _frame_multiplier_refusal(self, value: int) -> Optional[str]:
        """Why ch_start refuses to set the multiplier to `value`, or None. A
        value outside the game's range, a settings.ini without the
        multiplier's line, and one whose vsync line does not read off are
        refused, because the multiplier does nothing with vsync on (TM-54 on
        docs/clone-hero/03-timing.md). The file is only read."""
        path = os.path.join(self._env.documents_dir, game_files.SETTINGS)
        key, low, high = (game_files.FRAME_MULTIPLIER, game_files.FRAME_MULTIPLIER_MIN,
                          game_files.FRAME_MULTIPLIER_MAX)
        kept = f"nothing was started and {game_files.SETTINGS} was not changed"
        if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
            return (f"refused: frame_multiplier {value!r} is outside the game's range of "
                    f"{low} to {high} (TM-54); {kept}")
        try:
            game_files.get_game_setting(path, key)
            vsync = game_files.get_video_setting(path, game_files.VSYNC)
        except (game_files.SettingNotFound, OSError) as e:
            return f"refused: {game_files.SETTINGS} at {path}: {e}; {kept}"
        if vsync is None:
            return (f"refused: {game_files.SETTINGS} at {path} has no {game_files.VSYNC} line "
                    f"in the [{game_files.VIDEO_SECTION}] section, so {key} may do nothing "
                    f"(TM-54); {kept}")
        if vsync.strip() != game_files.VSYNC_OFF:
            return (f"refused: {game_files.SETTINGS} reads {game_files.VSYNC} = {vsync}, and "
                    f"{key} does nothing unless it reads {game_files.VSYNC_OFF} (TM-54); {kept}")
        return None

    def _frame_multiplier_setting(self, value: int, old: Optional[str]) -> str:
        """Set settings.ini's multiplier line to `value` for the run and say
        so, with the `old` value it held. Nothing puts it back, the same as
        the pause line. A line that cannot be set raises OSError, so the
        launch stops rather than run at a multiplier nobody asked for."""
        path = os.path.join(self._env.documents_dir, game_files.SETTINGS)
        key = game_files.FRAME_MULTIPLIER
        try:
            self._set_setting(path, key, str(value))
        except game_files.SettingNotFound as e:
            raise OSError(f"{game_files.SETTINGS}: {key} not set to {value} ({e})") from e
        return (f"{game_files.SETTINGS}: {key} set from {old} to {value} for this run (not "
                "put back after the run)")

    def _frame_settings(self) -> dict:
        """framerate and vsync from settings.ini's [video] section and the
        multiplier from its [game] section, as the file holds them now. A
        value that cannot be read is None."""
        path = os.path.join(self._env.documents_dir, game_files.SETTINGS)
        read: dict = {}
        for key, reader in ((game_files.FRAMERATE, game_files.get_video_setting),
                            (game_files.VSYNC, game_files.get_video_setting),
                            (game_files.FRAME_MULTIPLIER, game_files.get_game_setting)):
            try:
                read[key] = reader(path, key)
            except (game_files.SettingNotFound, OSError):
                read[key] = None
        return read

    def _record_frame_settings(self, scratch: str, before: dict, lines: List[str]) -> None:
        """Write FRAME_SETTINGS_FILE into the session folder `scratch`: the
        `before` values (_frame_settings, read before the multiplier was set)
        and the multiplier read again now, and add one line saying what it
        holds. The frame step a run really gets is measured on the frames,
        not taken from here. A record that cannot be written is one line, and
        the run goes on."""
        after = self._frame_settings()
        key = game_files.FRAME_MULTIPLIER
        record = {game_files.FRAMERATE: after[game_files.FRAMERATE],
                  game_files.VSYNC: after[game_files.VSYNC],
                  f"{key}_before": before[key], f"{key}_after": after[key]}
        path = os.path.join(scratch, FRAME_SETTINGS_FILE)
        try:
            with open(path, "w", encoding="utf-8") as f:
                json.dump(record, f, indent=1)
        except OSError as e:
            lines.append(f"frame settings not recorded ({e})")
            return
        lines.append(f"frame settings: {game_files.FRAMERATE} {record[game_files.FRAMERATE]}, "
                     f"{game_files.VSYNC} {record[game_files.VSYNC]}, {key} {before[key]} "
                     f"before and {after[key]} after; recorded in {path}")

    def ch_status(self) -> str:
        """The game side of the session: the run, the backup folder, a
        human launch's patch status (bot_run.request_launch_status), the
        scratch folder, the machine recorder, the play session and the last
        stats copy. The Frida and trace lines are frida_tools'."""
        with self._lock:
            lines: List[str] = []
            run = self._run
            if run is not None:
                game = run.game
                lines.append(f"game: started by the server, pid {game.pid}, "
                             f"{'running' if game.is_running() else 'not running'}")
                lines.append("song: " + (run.song_dir if run.song_dir is not None
                                         else "none (started at the menu)"))
                lines.append(f"backup folder: {run.backup_dir}")
                if run.launch is not None:
                    lines.append(f"player: human ({run.launch.form} launch)")
                    lines.extend(bot_run.request_launch_status(run.launch, READ_CAP_S))
            elif self._adopted_backup is not None:
                lines.append("game: not started by the server")
                lines.append(f"backup folder: {self._adopted_backup}")
                if self._adoption_line is not None:
                    lines.append(self._adoption_line)
            else:
                lines.append("game: no run open, and no backup taken")
            if self._marker_line is not None:
                lines.append(self._marker_line)
            watch_line = self.foreground_line()
            if watch_line is not None:
                lines.append(watch_line)
            if self._scratch is not None:
                lines.append(f"scratch folder: {self._scratch}")
            lines.append(self._recorder.line())
            play = self._play
            if play is None:
                lines.append("play session: none")
            elif play.running():
                lines.append(f"play session: running, {len(play.rows)} presses so far")
            else:
                lines.append(f"play session: ended ({self._stop_reason(play)})")
            lines.append(f"last stats copy: {self._last_stats or 'none'}")
            return "\n".join(lines)

    # -- the stats files ----------------------------------------------------------

    def ch_install_chart(self, chart_folder: str, name: Optional[str] = None) -> str:
        """Copy one chart folder's song.ini and chart into the probe song
        folder with a silent song.ogg and a marked title (install_chart.install),
        waiting at most INSTALL_CAP_S."""
        with self._lock:
            box: dict = {}

            def work() -> None:
                try:
                    box["chart"] = self._install(chart_folder, name=name)
                except BaseException as e:  # reported below
                    box["error"] = e

            worker = threading.Thread(target=work, name="ch_install_chart", daemon=True)
            worker.start()
            self._wait_thread(worker, INSTALL_CAP_S)
            if worker.is_alive():
                return (f"not finished after {INSTALL_CAP_S:.0f} s (INSTALL_CAP_S); the copy "
                        "goes on in the background and may still finish")
            error = box.get("error")
            if isinstance(error, install_chart.InstallRefused):
                return f"refused: {error}"
            if error is not None:
                return f"install failed: {type(error).__name__}: {error}"
            return f"installed; its chart file is {box['chart']}"

    def ch_wait_stats(self) -> str:
        """Wait, up to the run's cap, for the game to write new stats, and copy
        them into the session folder (bot_run.wait_stats)."""
        with self._lock:
            if self._run is None:
                return "no run is open; start one with ch_start(song_folder)"
            lines: List[str] = []
            copy = bot_run.wait_stats(self._run, self._scratch, self._env_into(lines))
            if copy is not None:
                self._last_stats = copy
            return "\n".join(lines)

    def ch_stats(self, path: Optional[str] = None) -> str:
        """Every field of a stats copy as `name: value` lines, in the file's
        order, each player's record under its own heading. No path means the
        last copy ch_wait_stats made."""
        with self._lock:
            path = path or self._last_stats
            if path is None:
                return "no stats copy yet; call ch_wait_stats, or pass a path"
            try:
                with open(path, encoding="utf-8-sig") as f:
                    stats = json.load(f)
            except (OSError, ValueError) as e:
                return f"could not read {path}: {e}"
            lines = [f"stats: {path}"]
            for key, value in stats.items():
                if key != "players":
                    lines.append(f"{key}: {_value_text(value)}")
            for i, player in enumerate(stats.get("players") or []):
                lines.append(f"players[{i}]:")
                lines.extend(f"  {key}: {_value_text(value)}" for key, value in player.items())
            return "\n".join(lines)

    def ch_compare(self, stats_path: str, score_json: str, checksum: Optional[str] = None,
                   playback_speed: Optional[int] = None, no_fail: Optional[bool] = None,
                   modifiers: Optional[Sequence[str]] = None) -> str:
        """compare_scorestats.compare's lines for a stats copy against a
        hydra_replay score JSON, then pass or fail. The last four arguments
        are the run's settings (compare_scorestats.RunSettings), given by the
        caller because no file the tools hold records them for the run. With
        none of them the settings line fails, as compare says; some but not
        all of them is refused before anything is read."""
        with self._lock:
            given = {"checksum": checksum, "playback_speed": playback_speed,
                     "no_fail": no_fail, "modifiers": modifiers}
            missing = [name for name, value in given.items() if value is None]
            if 0 < len(missing) < len(given):
                return ("refused: give all four of the run's settings, or none; missing: "
                        + ", ".join(missing))
            run = None
            if not missing:
                run = compare_scorestats.RunSettings(
                    str(checksum), int(playback_speed), bool(no_fail), tuple(modifiers))
            lines: List[str] = []
            try:
                ok = self._compare(stats_path, score_json, run=run, out=lines.append)
            except (OSError, ValueError, KeyError, TypeError) as e:
                lines.append(f"compare failed: {type(e).__name__}: {e}")
                return "\n".join(lines)
            lines.append("pass" if ok else "fail")
            return "\n".join(lines)

    # -- keys and the auto-player ---------------------------------------------------

    def ch_press(self, lanes: Union[str, Sequence[str]]) -> str:
        """Press one chord: lane names such as "red,kick". press_lanes does
        the work and this prints its text."""
        return self.press_lanes(lanes).text

    def press_lanes(self, lanes: Union[str, Sequence[str]]) -> PressResult:
        """Press one chord of lane names, parsed through input_driver.Lane and
        pressed through play_chart.live_press, which focuses the game window
        first. The result says whether anything was sent, for menu_tools."""
        with self._lock:
            names = lanes.split(",") if isinstance(lanes, str) else list(lanes)
            names = [n.strip() for n in names if n.strip()]
            if not names:
                return PressResult(False, f"no lanes given; valid lanes: {_lane_list()}")
            chord: List[Lane] = []
            for name in names:
                try:
                    chord.append(Lane[name.upper()])
                except KeyError:
                    return PressResult(False, f'unknown lane "{name}"; valid lanes: {_lane_list()}')
            hwnd = self._find_window()
            if not hwnd:
                return PressResult(False, f"no game window found ({_NOT_RUNNING}, or its window is closed)")
            lines = [line for line in (self.ensure_backup(),) if line]
            keys = self._live_press(self._driver, hwnd)(chord)
            lines.append("pressed " + ", ".join(lane.name.lower() for lane in chord)
                         + "; keys sent: " + (", ".join(_key_name(vk) for vk in keys) or "none"))
            return PressResult(True, "\n".join(lines))

    def ch_key(self, keys: str) -> str:
        """Press menu keys in order: a comma list of input_driver.MENU_KEYS
        names, with an optional last item text:<string> that types the string
        (split_keys says how the list is read). press_keys does the work."""
        return self.press_keys(split_keys(keys)).text

    def press_keys(self, items: Sequence[str]) -> PressResult:
        """Press `items` in order, each a MENU_KEYS name or text:<string>,
        with input_driver.MENU_KEY_GAP_S between two keys and between two
        typed characters. Every item is checked before anything is sent; then
        the backup is taken, the game window is focused once (the focus
        play_chart.live_press uses) and the keys go out. The result says
        whether anything was sent, for menu_tools."""
        with self._lock:
            steps: List[Union[int, str]] = []
            for item in items:
                if item.startswith(TEXT_PREFIX):
                    text = item[len(TEXT_PREFIX):]
                    if not text:
                        return PressResult(False, f'"{item}" has no text to type; '
                                                  f"valid keys: {_menu_key_list()}")
                    steps.append(text)
                    continue
                vk = MENU_KEYS.get(item.strip().lower())
                if vk is None:
                    return PressResult(False, f'unknown key "{item}"; valid keys: {_menu_key_list()}')
                steps.append(vk)
            if not steps:
                return PressResult(False, f"no keys given; valid keys: {_menu_key_list()}")
            hwnd = self._find_window()
            if not hwnd:
                return PressResult(False, f"no game window found ({_NOT_RUNNING}, or its window is closed)")
            lines = [line for line in (self.ensure_backup(),) if line]
            play_chart.focus_window(hwnd)
            sent: List[str] = []
            for i, step in enumerate(steps):
                if i:
                    self._env.sleep(MENU_KEY_GAP_S)
                if isinstance(step, str):
                    count = self._driver.type_text(step, gap_s=MENU_KEY_GAP_S,
                                                   sleep=self._env.sleep)
                    sent.append(f'text "{step}" ({count} characters)')
                else:
                    self._driver.press_key(step, sleep=self._env.sleep)
                    sent.append(next(name for name, vk in MENU_KEYS.items() if vk == step))
            lines.append("keys sent: " + ", ".join(sent))
            return PressResult(True, "\n".join(lines))

    def use_run_parts(self, parts: RunParts) -> None:
        """Hand in the tools ch_run_chart chains."""
        with self._lock:
            self._run_parts = parts

    def foreground_line(self) -> Optional[str]:
        """The foreground watch's count line, or None when no watch runs
        (the server did not start the game)."""
        with self._lock:
            return self._watch.line() if self._watch is not None else None

    def started_song_speed(self) -> Optional[int]:
        """The song speed, in percent, that this session's ch_start set in
        the open run's game, or None when it set none. Only a human launch
        can set one, so it is the launch's record (bot_run.HumanLaunch's
        song_speed); a bot or menu launch, and a game the server did not
        start, set none. song_speed_refusal reads it."""
        launch = self._run.launch if self._run is not None else None
        return launch.song_speed if launch is not None else None

    def ch_play_chart(self, score_json: str, schedule_json: str, log: Optional[str] = None,
                      song_folder: Optional[str] = None, route: Optional[str] = None,
                      path_index: int = 0) -> str:
        """Start the auto-player in a background thread on `schedule_json`, the hydra_replay schedule of one path of the chart
        whose score JSON is `score_json`; ch_compare checks a run against that
        score. `log`, when given, is where the press log
        is written, row by row as the run goes; a relative path goes in the
        session folder. `song_folder`, when given, sets the run cap from the
        schedule's song end (schedule_run_cap_s); with none the run keeps
        live_play's own cap. `route` is ROUTE_KIT
        (presses through the virtual kit inside the game) or ROUTE_KEYS (keys
        to the focused window); None means the kit, and is refused until the
        kit is set up, so no run takes the keyboard unless asked to.
        `path_index` is the path of the dump the caller means to play; a
        schedule made from another path is refused (path_index_refusal), and
        so is one made at another song speed than the game's
        (song_speed_refusal).
        The schedule says which gems each press sends and when, a declined
        fill's kept gems among them; a schedule load_schedule refuses is
        refused here in its words (chords_to_play). The reply's declined_line,
        squeeze_lines and order_lines say what the path declines, how its
        squeezes are pressed and which chords are pressed in groups."""
        with self._lock:
            if self._play is not None and self._play.running():
                return PLAY_ALREADY_RUNNING
            # The kit agent's player, which a refusal below closes again so
            # that no unused player keeps listening to the agent.
            kit_player = self._game_player() if route in (None, ROUTE_KIT) else None
            player = None
            try:
                if route is None:
                    if kit_player is None:
                        return NO_ROUTE_NO_KIT
                    route = ROUTE_KIT
                if route not in ROUTES:
                    return f'unknown route "{route}"; routes: {", ".join(ROUTES)}'
                if route == ROUTE_KIT and kit_player is None:
                    return (f"route {ROUTE_KIT}: the kit is not set up; call ch_kit_setup first, "
                            f'or pass route="{ROUTE_KEYS}"')
                if self._run is not None and self._run.launch is not None \
                        and self._run.launch.hold:
                    return HELD_GAME_REFUSED
                try:
                    doc = schedule_doc(schedule_json)
                    refusal = (path_index_refusal(doc, schedule_json, path_index)
                               or song_speed_refusal(doc, schedule_json,
                                                     self.started_song_speed()))
                    if refusal is not None:
                        return refusal
                    chords, plan_lines = chords_to_play(schedule_json, route)
                    cap_s = None if song_folder is None else schedule_run_cap_s(schedule_json)[0]
                except (ChordsRefused, hydra_end.SongEndMissing) as e:
                    return str(e)
                lines = [line for line in (self.ensure_backup(),) if line]
                log_path = None
                if log:
                    log_path = log if os.path.isabs(log) else os.path.join(self.session_dir(), log)
                player = kit_player if route == ROUTE_KIT else None
                play = _PlaySession(score_json=score_json, chord_count=len(chords),
                                    log_path=log_path, cap_s=cap_s, player=player)
                if player is not None:
                    play.find_engine = self._engine_then_pad_read(play)
                self._start_play(play, chords)
            finally:
                if kit_player is not None and player is None:
                    kit_player.close()
            lines.append(f"play session started: {len(chords)} chords from {score_json}")
            lines.append(f"route: {route} ("
                         + ("presses through the virtual kit inside the game; the pad read "
                            "runs once the song's engine is found, before the first press"
                            if route == ROUTE_KIT else "keys to the focused game window, each "
                            "sent at its judge target: no judge delay is applied") + ")")
            lines.append(f"run cap: {play_chart.RUN_CAP_S if cap_s is None else cap_s:g} s")
            lines.extend(plan_lines)
            lines.append(f"waiting for a moving clock (cap {engine_finder.ENGINE_SEARCH_CAP_S:.0f} s): "
                         "start the song from the game's menu; a song launched with a bot "
                         "is played by the bot, not by keys")
            return "\n".join(lines)

    def ch_run_chart(self, song_folder: str, score_json: str, schedule_json: str,
                     kit_player: Optional[str] = None, path_index: int = 0,
                     probes_json: Optional[str] = None, hit_trace: bool = False) -> str:
        """Start a run in one call: attach, the song check, kit setup on
        `kit_player` (ch_kit_setup's `player`), the Star Power watch and the
        auto-player on the kit, with one engine search that the watch and the
        player share. `score_json`, `schedule_json` and `path_index` are
        ch_play_chart's. Each part keeps its owner, and this adds no wait of
        its own before the first press: the arguments are read before the
        attach, and the player starts the moment the search ends. The call
        returns at the first press. The press rows go to a press-<n>.csv in
        the session folder as they happen, and builds-<n>.json beside it is
        written before the attach (write_builds_record).

        The run is for the song the schedule's chart is in
        (schedule_chart_folder): `song_folder` must name that folder, or
        nothing starts, and the song check after the attach stops the run
        before any press unless the game's loaded song (menu_tools.
        loaded_folder) is that folder too (D318 item 4).

        The machine recorder hears the engine's address right after the watch
        step. Then the "pad read" part asks the kit agent which pad path the
        song's drums player is on (_pad_read), on the next GameManager.Update,
        and stops the run before the play when the reply lacks either value.
        The reply has one line per part with the time it took, the
        recorder's samples line after the watch's, ch_play_chart's declined
        and squeeze lines after the play's, the builds record's line, the
        press log's line, then first_press_line. A part that fails stops the
        call there: the reply names it and gives its own reply, and a kit that
        part left standing is torn down. A failed attach or song check built
        no kit, and a failed setup tears down its own.

        The play goes through play_chart.live_in_game on the kit agent the
        setup built (kit_tools.KitTools.setup_for_run), as ch_play_chart's
        kit route does.

        `probes_json`, when given, is ch_edge_probe's probes file, and the
        run presses each chord it names at the lead it gives: the chords are
        moved by edge_probe.probe_chords and the press rows marked by its
        ProbeRun.mark_row, as ch_edge_probe does, and the reply carries
        edge_probe.probe_lines after the play's line. A probes file
        edge_probe refuses is refused before the builds record and the
        attach, in edge_probe's words. With none, the chords play as the
        schedule gives them.

        With `hit_trace` on, the "hit trace" part starts kit_tools' hit trace
        (the drum hit, the overhit, the combo break and the activation) right
        after the miss trace and before the play; a start the agent refuses
        stops the run there, in the agent's words. Its rows go to
        hits-<n>.csv in the session folder when the play ends (write_hit_log).
        With it off, no hit trace message is sent."""
        # menu_tools imports kit_tools, which imports this module.
        from tools.ch_mcp.menu_tools import loaded_folder, same_folder
        with self._lock:
            parts = self._run_parts
            if parts is None:
                return "refused: the server did not hand in the run's parts (use_run_parts)"
            if self._play is not None and self._play.running():
                return PLAY_ALREADY_RUNNING
            try:
                doc = schedule_doc(schedule_json)
                refusal = (path_index_refusal(doc, schedule_json, path_index)
                           or song_speed_refusal(doc, schedule_json, self.started_song_speed()))
                if refusal is not None:
                    return refusal
                chart_folder = schedule_chart_folder(doc, schedule_json)
                if not same_folder(song_folder, chart_folder):
                    return (f"refused: song_folder {song_folder} is not the folder of the "
                            f"schedule's chart, {chart_folder}; nothing started")
                chords, plan_lines = chords_to_play(schedule_json, ROUTE_KIT)
                cap_s, song_end_ms = schedule_run_cap_s(schedule_json)
            except ChordsRefused as e:
                return str(e)
            except (OSError, ValueError) as e:
                return f"could not pick the run cap for {song_folder}: {type(e).__name__}: {e}"
            probes: List[edge_probe.Probe] = []
            played_chords, mark_row = chords, None
            if probes_json is not None:
                try:
                    probes = edge_probe.load_probes(probes_json)
                    played_chords, probe_run = edge_probe.probe_chords(chords, probes)
                except (OSError, ValueError) as e:
                    return f"refused: {type(e).__name__}: {e}; nothing started"
                mark_row = probe_run.mark_row
            self._press_log_count += 1
            builds_path = self._run_file(BUILDS_PREFIX, ".json")
            launch = self._run.launch if self._run is not None else None
            try:
                write_builds_record(builds_path, run_agent_paths(
                    self._env.launch_agent_path if launch is not None else None), doc)
            except OSError as e:
                return (f"refused: could not write the run's builds record {builds_path}: "
                        f"{type(e).__name__}: {e}; nothing started")
            lines: List[str] = []

            began = self._env.now()
            text = parts.frida.ch_attach()
            if not parts.frida.is_attached():
                return self._run_stopped(lines, "attach", began, text)
            lines.append(f"attach: ok, {self._seconds_since(began)}")

            began = self._env.now()
            try:
                loaded = loaded_folder(parts.frida.read_state())
            except StateUnread as e:
                return self._run_stopped(lines, "song check", began,
                                         f"no read came back: {e}; nothing pressed")
            if not same_folder(loaded, chart_folder):
                return self._run_stopped(
                    lines, "song check", began,
                    f"the game has the song folder {json.dumps(loaded)} loaded, not the "
                    f"schedule's chart folder {chart_folder}; nothing pressed")
            lines.append(f"song check: ok, {self._seconds_since(began)}, {loaded} is loaded")

            began = self._env.now()
            player, text = parts.kit.setup_for_run(kit_player, play_cap_s=cap_s)
            if player is None:
                return self._run_stopped(lines, "kit setup", began, text)
            lines.append(f"kit setup: ok, {self._seconds_since(began)}")

            # A held song's clock stands still, so the moving-clock search
            # cannot find its engine: the kit agent reads it by the pointer
            # path instead, and the play below releases the hold.
            held = launch is not None and launch.hold
            search = find_run_engine
            # From here to the release, an error that ends the call still
            # asks for the release, so no exit leaves the song held.
            try:
                if held:
                    began = self._env.now()
                    found, text = self._held_engine(launch, player)
                    if found is None:
                        player.close()
                        text += "\n" + self._let_go(launch)[1]
                        return self._run_stopped(lines, "engine by path", began, text,
                                                 parts.kit.ch_kit_teardown())
                    lines.append(f"engine by path: ok, {self._seconds_since(began)}, {text}")
                    search = lambda _proc: found  # noqa: E731

                began = self._env.now()
                engine, text = parts.sp.watch_for_run(cap_s, search, song_end_ms)
                if engine is None:
                    if held:
                        text += "\n" + self._let_go(launch)[1]
                    return self._run_stopped(lines, "watch", began, text,
                                             parts.kit.ch_kit_teardown())
                lines.append(f"watch: ok, {self._seconds_since(began)}, engine {engine:#x}, "
                             f"{text}")
                self._tell_recorder(f"engine {engine:#x}", lines)
                lines.append(self._recorder.samples_line())

                began = self._env.now()
                pad_line, text = self._pad_read(player)
                if pad_line is None:
                    player.close()
                    if held:
                        text += "\n" + self._let_go(launch)[1]
                    return self._run_stopped(lines, "pad read", began, text,
                                             parts.kit.ch_kit_teardown() + "\n"
                                             + parts.sp.ch_sp_watch_stop())
                lines.append(f"pad read: ok, {self._seconds_since(began)}, {pad_line}")

                began = self._env.now()
                miss_block, text = self._start_miss_trace(player, engine)
                if miss_block is None:
                    player.close()
                    if held:
                        text += "\n" + self._let_go(launch)[1]
                    return self._run_stopped(lines, "miss trace", began, text,
                                             parts.kit.ch_kit_teardown() + "\n"
                                             + parts.sp.ch_sp_watch_stop())
                lines.append(f"miss trace: ok, {self._seconds_since(began)}, {text}")

                if hit_trace:
                    began = self._env.now()
                    hooked, text = self._start_hit_trace(player, engine, miss_block)
                    if not hooked:
                        player.close()
                        if held:
                            text += "\n" + self._let_go(launch)[1]
                        # The kit's teardown takes the miss trace out with it.
                        return self._run_stopped(lines, "hit trace", began, text,
                                                 parts.kit.ch_kit_teardown() + "\n"
                                                 + parts.sp.ch_sp_watch_stop())
                    lines.append(f"hit trace: ok, {self._seconds_since(began)}, {text}")

                began = self._env.now()
                play = _PlaySession(score_json=score_json, chord_count=len(chords),
                                    log_path=self._run_file(PRESS_LOG_PREFIX, ".csv"),
                                    cap_s=cap_s, find_engine=lambda _proc: engine,
                                    player=player, mark_row=mark_row,
                                    frame_clock_path=self._run_file(FRAME_CLOCK_PREFIX, ".csv"),
                                    miss_path=self._run_file(MISS_LOG_PREFIX, ".csv"),
                                    miss_block=miss_block,
                                    hit_path=(self._run_file(HIT_LOG_PREFIX, ".csv")
                                              if hit_trace else None))
                self._start_play(play, played_chords)
                if held:
                    released = self._release_after_play(launch, player, play, cap_s)
                    if released is not None:
                        play.stop.set()
                        self._wait_thread(play.thread, READ_CAP_S)
                        return self._run_stopped(lines, "release", began, released,
                                                 parts.kit.ch_kit_teardown() + "\n"
                                                 + parts.sp.ch_sp_watch_stop())
                    lines.append(f"release: ok, {self._seconds_since(began)} after the play "
                                 "started")
            except BaseException:
                if held:
                    self._let_go(launch)
                raise
            first_press_in_time = play.pressed.wait(cap_s)
            rows = list(play.rows)
            if not rows:
                play.stop.set()
                self._wait_thread(play.thread, READ_CAP_S)
                said = self._play_lines(play)
                if not first_press_in_time:
                    said.insert(0, f"no press inside the run cap of {cap_s:g} s; the call "
                                   "stopped the run")
                # The watch goes with the kit, so a second ch_run_chart is not
                # refused for a watch still running.
                return self._run_stopped(lines, "play", began, "\n".join(said),
                                         parts.kit.ch_kit_teardown() + "\n"
                                         + parts.sp.ch_sp_watch_stop())
            lines.append(f"play: ok, {self._seconds_since(began)} to the first press, "
                         f"{len(chords)} chords from {score_json}, run cap {cap_s:g} s")
            if probes:
                lines.extend(edge_probe.probe_lines(probes))
            lines.extend(plan_lines)
            lines.append(f"builds record: {builds_path}")
            lines.append(self._press_log_line(play))
            lines.append(self._miss_line(play))
            if play.hit_path is not None:
                lines.append(self._hit_line(play))
            lines.append(first_press_line(rows))
            return "\n".join(lines)

    def ch_edge_probe(self, song_folder: str, score_json: str, schedule_json: str,
                      probes_json: str) -> str:
        """Start the window-edge probe (tools/ch_probe/experiments/edge_probe.py)
        in the background: the auto-player on the kit, as ch_play_chart plays
        `schedule_json`, except that each chord
        `probes_json` names is pressed at the lead it gives (positive early,
        negative late), with no window check, and its press row is marked in
        edge_probe.PROBE_COLUMN. A probe chord edge_probe.probe_chords
        refuses is refused before anything runs. The run cap comes from
        the schedule's song end (schedule_run_cap_s). The press rows go to a
        press-<n>.csv in the session folder as they happen. Needs
        ch_kit_setup, as ch_play_chart's kit route does, and plays through
        play_chart.live_in_game as that route does. A schedule made at
        another song speed than the game's is refused (song_speed_refusal)."""
        with self._lock:
            if self._play is not None and self._play.running():
                return PLAY_ALREADY_RUNNING
            player = self._game_player()
            if player is None:
                return "refused: the kit is not set up; call ch_kit_setup first"
            # A refusal closes the player again, so no unused player keeps
            # listening to the agent.
            try:
                refusal = song_speed_refusal(schedule_doc(schedule_json), schedule_json,
                                             self.started_song_speed())
                if refusal is not None:
                    player.close()
                    return refusal
                chords, plan_lines = chords_to_play(schedule_json, ROUTE_KIT)
                cap_s = schedule_run_cap_s(schedule_json)[0]
            except ChordsRefused as e:
                player.close()
                return str(e)
            except (OSError, ValueError) as e:
                player.close()
                return f"could not pick the run cap for {song_folder}: {type(e).__name__}: {e}"
            try:
                probes = edge_probe.load_probes(probes_json)
                moved, probe_run = edge_probe.probe_chords(chords, probes)
            except (OSError, ValueError) as e:
                player.close()
                return f"refused: {type(e).__name__}: {e}"
            lines = [line for line in (self.ensure_backup(),) if line]
            self._press_log_count += 1
            play = _PlaySession(score_json=score_json, chord_count=len(chords),
                                log_path=self._run_file(PRESS_LOG_PREFIX, ".csv"),
                                cap_s=cap_s, player=player, mark_row=probe_run.mark_row,
                                frame_clock_path=self._run_file(FRAME_CLOCK_PREFIX, ".csv"))
            play.find_engine = self._engine_then_pad_read(play)
            self._start_play(play, moved)
            lines.append(f"probe session started: {len(chords)} chords from {score_json}")
            lines.extend(edge_probe.probe_lines(probes))
            lines.append(f"run cap: {cap_s:g} s")
            lines.extend(plan_lines)
            lines.append(self._press_log_line(play))
            lines.append(f"waiting for a moving clock (cap {engine_finder.ENGINE_SEARCH_CAP_S:.0f} s)")
            return "\n".join(lines)

    def ch_play_status(self) -> str:
        """The press log's path when the session has one, the play session's
        counts, its stop reason when it ended, activation_end_lines,
        scored_between_lines and edge_probe.probe_row_lines for the rows that
        carry their columns, and every press row, newest first. The server
        cuts a long reply from its end, so the file is what holds every row."""
        with self._lock:
            play = self._play
            if play is None:
                return "no play session has run"
            return "\n".join(self._play_lines(play))

    def ch_play_stop(self) -> str:
        """Tell the play session to stop at its next clock read, then show the
        result so far."""
        with self._lock:
            play = self._play
            if play is None or not play.running():
                return "no play session is running" + (
                    "\n" + "\n".join(self._play_lines(play)) if play is not None else "")
            play.stop.set()
            return "\n".join(self._play_lines(play) + ["stopped"])

    # -- inside ---------------------------------------------------------------------

    def _game_player(self) -> Any:
        """The kit agent's player (kit_tools.KitTools.game_player),
        or None while the kit is not set up or no run parts were handed in."""
        parts = self._run_parts
        return parts.kit.game_player() if parts is not None else None

    def _start_play(self, play: _PlaySession, chords: Sequence[play_chart.Chord]) -> None:
        """Make `play` the session and start its thread."""
        play.thread = threading.Thread(target=self._play_body, args=(play, chords),
                                       name="ch_play_chart", daemon=True)
        self._play = play
        play.thread.start()

    def _seconds_since(self, began: float) -> str:
        """How long a part of ch_run_chart took, on env.now."""
        return f"{self._env.now() - began:.2f} s"

    def _run_stopped(self, lines: List[str], part: str, began: float, text: str,
                     teardown: Optional[str] = None) -> str:
        """ch_run_chart's reply when `part` failed: the parts that passed,
        the line naming it, its own reply, then the teardown's lines."""
        lines = lines + [f"{part}: FAILED after {self._seconds_since(began)}; "
                         f"the run stopped at {part}", text]
        if teardown is not None:
            lines.append(teardown)
        return "\n".join(lines)

    def _held_engine(self, launch: bot_run.HumanLaunch,
                     player: Any) -> Tuple[Optional[int], str]:
        """A held run's engine: wait for the launch agent's hold to say held
        (asked every bot_run.LAUNCH_POLL_S, within
        engine_finder.ENGINE_SEARCH_CAP_S, the wait a song gets to start),
        then the kit agent's engine_by_path, then check_held_engine on it.
        Returns the address and its line, or None and why."""
        began = self._env.now()
        while True:
            try:
                hold = bot_run.hold_state(launch, bot_run.LAUNCH_POLL_S + READ_CAP_S)
            except (FA.ReadFailed, bot_run.LaunchFailed) as e:
                return None, f"the launch agent's status failed: {e}"
            state = hold.get("state") if hold is not None else None
            if state == bot_run.HOLD_HELD:
                break
            if state != bot_run.HOLD_ARMED:
                return None, bot_run.hold_line(hold) if hold is not None else "no hold"
            if self._env.now() - began >= engine_finder.ENGINE_SEARCH_CAP_S:
                return None, (f"the song was not held within {engine_finder.ENGINE_SEARCH_CAP_S:g} "
                              "s (engine_finder.ENGINE_SEARCH_CAP_S); " + bot_run.hold_line(hold))
            self._env.sleep(bot_run.LAUNCH_POLL_S)
        try:
            address = player.engine_by_path()
        except (FA.ReadFailed, ValueError) as e:
            return None, f"the kit agent's engine_by_path failed: {e}"
        from tools.ch_probe.process import BuildMismatchError, ProcessNotFoundError
        try:
            refusal = self._check_held_engine(address)
        except (OSError, BuildMismatchError, ProcessNotFoundError) as e:
            return None, f"checking the engine by path failed: {type(e).__name__}: {e}"
        if refusal is not None:
            return None, refusal
        return address, f"engine {address:#x}; {bot_run.hold_line(hold)}"

    def _let_go(self, launch: bot_run.HumanLaunch) -> Tuple[bool, str]:
        """Release a held song and wait for the launch agent to say released,
        within live.STALL_S: the play's frozen stop ends a play whose clock
        stands still longer than that, so a later release would come too
        late. Returns whether it was released and the line saying what
        became of it; a release that was refused or missed says so."""
        try:
            reply = bot_run.request_release(launch, READ_CAP_S)
        except FA.ReadFailed as e:
            return False, f"release: FAILED, the request failed: {e}"
        if not reply.get("released"):
            return False, f"release: REFUSED, the launch agent says: {reply.get('reason')}"
        if reply.get("cancelled"):
            # The song never reached its first frame, so nothing was held and
            # nothing needs releasing; the agent will not hold it later.
            return True, ("release: done, the hold was cancelled before the song was ready; "
                          f"{bot_run.hold_line(reply.get('hold') or {})}")
        began = self._env.now()
        while True:
            try:
                hold = bot_run.hold_state(launch, READ_CAP_S)
            except (FA.ReadFailed, bot_run.LaunchFailed) as e:
                return False, f"release: FAILED, the status failed: {e}"
            state = hold.get("state") if hold is not None else None
            if state == bot_run.HOLD_RELEASED:
                return True, f"release: done; {bot_run.hold_line(hold)}"
            if state not in (bot_run.HOLD_HELD, bot_run.HOLD_RELEASING):
                return False, f"release: FAILED; {bot_run.hold_line(hold) if hold else 'no hold'}"
            if self._env.now() - began >= live.STALL_S:
                return False, (f"release: MISSED, not released within {live.STALL_S:g} s "
                               f"(live.STALL_S); {bot_run.hold_line(hold)}")
            self._env.sleep(bot_run.LAUNCH_POLL_S)

    def _release_after_play(self, launch: bot_run.HumanLaunch, player: Any,
                            play: _PlaySession, cap_s: float) -> Optional[str]:
        """Wait for the kit agent's reply to the play message, which comes
        once it holds the whole schedule (GamePlayer.play_replied), then
        release the hold at once (_let_go). Returns None when released, or
        the text that stops the run: a play that ended before its reply, or a
        release that was refused or missed. `play.pressed` is set when the
        play thread ends, so the wait ends then too; cap_s, the play reply's
        own cap, bounds it."""
        began = self._env.now()
        while not player.play_replied.is_set():
            if play.pressed.is_set() or self._env.now() - began >= cap_s:
                said = self._play_lines(play)
                return "\n".join(["the play ended before the kit agent replied to it; the "
                                  "song was not released by the play", *said,
                                  self._let_go(launch)[1]])
            player.play_replied.wait(bot_run.LAUNCH_POLL_S)
        released, line = self._let_go(launch)
        return None if released else line

    def _new_scratch(self) -> str:
        """A new session folder under the temp root. It is never deleted: it
        holds the backups."""
        self._count += 1
        self._scratch = os.path.join(self._scratch_root,
                                     f"{SCRATCH_PREFIX}{os.getpid()}_{self._count}")
        os.makedirs(self._scratch, exist_ok=True)
        return self._scratch

    def _env_into(self, lines: List[str]) -> bot_run.Env:
        """The server's Env with its printed lines going into `lines`."""
        return dataclasses.replace(self._env, out=lines.append)

    # -- the machine recorder ---------------------------------------------------------

    def _start_recorder(self, scratch: str, cap_s: float, lines: List[str]) -> None:
        """Start the recorder, with no wait, on the run's cap `cap_s`, and name
        the pids the report needs to find the worker and the py launcher
        behind it. A recorder that does not start is one line, and the run
        goes on."""
        try:
            lines.extend(self._recorder.start(scratch, os.getpid(), cap_s))
        except Exception as e:  # a run never fails for its recording
            lines.append(recorder_link.start_failed_line(e))
        lines.append(f"worker pid {os.getpid()}, its parent pid {os.getppid()}")

    def _tell_recorder(self, line: str, lines: List[str]) -> None:
        """Send `line` to the recorder; a failed write adds one line to the reply."""
        said = self._recorder.send(line)
        if said is not None:
            lines.append(said)

    def _stop_recorder(self, lines: List[str]) -> None:
        """Stop the recorder, adding its line when there was one to stop."""
        try:
            said = self._recorder.stop()
        except Exception as e:  # the restore after this matters more
            said = f"stopping the machine recorder failed: {type(e).__name__}: {e}"
        if said is not None:
            lines.append(said)

    # -- the open-run marker ----------------------------------------------------------

    def _marker_path(self) -> str:
        return os.path.join(self._scratch_root, OPEN_RUN_MARKER)

    def _read_marker_at_start(self) -> None:
        """Act on a marker a previous worker left, saying what happened on
        env.out and in ch_status. Nothing in the file may stop this worker
        starting, so anything that goes wrong here leaves it in place."""
        path = self._marker_path()
        try:
            pid, folder = read_marker(path)
            self._settle_found_marker(path, pid, folder)
        except FileNotFoundError:
            return
        except Exception as e:  # the worker must start whatever the file holds
            self._marker_line = (f"open-run marker {path} was left in place and nothing was "
                                 f"adopted: {type(e).__name__}: {e}")
        said = self._adoption_line or self._marker_line
        if said is not None:
            self._env.out(said)

    def _settle_found_marker(self, path: str, pid: int, folder: str) -> None:
        """Design point 3's three outcomes for a marker holding `pid` and
        `folder`, and the one it leaves out: a folder restore_only cannot read
        would make every ch_stop fail, so it is not adopted."""
        if not os.path.isdir(folder):
            os.remove(path)
            self._marker_line = (f"a previous worker (pid {pid}) left a marker for a backup "
                                 f"that is gone: {folder}; the marker was deleted")
        elif self._is_pid_running(pid):
            self._marker_line = (f"process {pid} was running when this worker started, and its "
                                 f"marker holds a backup open: {folder}; it was not adopted, "
                                 "because that may be a second session's worker with a live "
                                 "run; if it is not, restore by hand with "
                                 f"{bot_run._restore_hint(folder)} and delete {path}")
        elif not os.path.isfile(os.path.join(folder, game_files.BACKUP_MANIFEST)):
            self._marker_line = (f"a previous worker (pid {pid}) left a marker, but {folder} "
                                 f"holds no {game_files.BACKUP_MANIFEST}; it was not adopted "
                                 f"and {path} was left in place")
        else:
            age = age_text(time.time() - os.path.getmtime(folder))
            self._adoption_line = (
                f"a previous worker (pid {pid}) left a backup open: {folder}, {age} old; "
                "ch_stop restores the Rewired key from it")
            self._adopted_backup = self._marked = folder
            self._from_marker = True

    def _pending_text(self) -> str:
        """What ch_start says about the backup adopted from a marker: its
        folder and its age from the folder's own time."""
        folder = self._adopted_backup
        try:
            age = f"{age_text(time.time() - os.path.getmtime(folder))} old"
        except OSError:
            age = "age unknown"
        return f"a previous worker left a backup open: {folder}, {age}"

    def _write_marker(self, folder: str, lines: List[str]) -> None:
        """Name `folder` in the marker, or add a line saying this backup has
        none. A marker already there is never replaced: it is another worker's
        open backup, or a file left for the user to read."""
        path = self._marker_path()
        temp = f"{path}.{os.getpid()}.tmp"
        try:
            with open(temp, "w", encoding="utf-8") as f:
                json.dump({"pid": os.getpid(), "folder": folder}, f)
            # On Windows os.rename refuses an existing target, so the check and
            # the write are one step, and no reader sees half a file.
            os.rename(temp, path)
        except OSError as e:
            try:
                os.remove(temp)
            except OSError:
                pass  # a stray temp file holds nothing a worker reads
            lines.append(f"open-run marker not written ({type(e).__name__}: {e}); if this worker "
                         f"is killed, restore by hand with {bot_run._restore_hint(folder)}")
            return
        self._marked = folder

    def _mark_new_backup(self, scratch: str, in_scratch: set, lines: List[str]) -> None:
        """Write the marker for the backup start_run just took in `scratch`,
        the one folder of its kind that `in_scratch` did not list."""
        name = next(n for n in os.listdir(scratch)
                    if n not in in_scratch and n.startswith(game_files.BACKUP_PREFIX))
        self._write_marker(os.path.join(scratch, name), lines)

    def _delete_marker(self, lines: List[str]) -> None:
        """Delete the marker this worker holds, after its backup was restored.
        A file that stays is no longer this worker's to touch, and the line
        says so, because the next worker would restore that old backup."""
        if self._marked is None:
            return
        folder, self._marked = self._marked, None
        path = self._marker_path()
        try:
            os.remove(path)
        except FileNotFoundError:
            pass
        except OSError as e:
            lines.append(f"open-run marker {path} was not deleted ({e}); delete it by hand, or "
                         f"the next worker adopts {folder}, which is already restored")

    def _settle_failed_start(self, lines: List[str]) -> None:
        """After start_run raised. It restores on the way out but does not say
        how that went, and the marker may go only after a restore that worked,
        so restore_only asks: restoring files already back changes nothing. A
        restore that fails keeps the marker and holds the backup as adopted,
        so ch_stop tries again and no new run takes a backup of the run's
        files."""
        folder = self._marked
        if folder is None:
            return
        said: List[str] = []
        try:
            restored = bot_run.restore_only(folder, self._env_into(said)) == 0
        except Exception as e:  # the failed start's own error goes on after this
            restored = False
            said.append(f"restoring failed: {type(e).__name__}: {e}")
        if restored:
            self._delete_marker(lines)
            return
        self._adopted_backup = folder
        lines.extend(said)
        lines.append(f"the backup may not be back; ch_stop tries again from {folder}")

    def _stop_all(self, lines: List[str], at_exit: bool = False) -> bool:
        """The recorder's stop, the stop hooks, the play stop, the foreground
        watch's stop and its count, then the game and the restore. Returns
        False when the restore failed or the stop raised; the run stays open
        then, so a later ch_stop tries the restore again. At the worker's exit
        a backup adopted from a marker is left alone, with its marker."""
        self._stop_recorder(lines)
        for hook in list(self._stop_hooks):
            try:
                said = hook()
            except Exception as e:  # the restore below matters more
                lines.append(f"a stop hook failed: {type(e).__name__}: {e}")
            else:
                if said:
                    lines.append(str(said))
        play = self._play
        if play is not None and play.running():
            play.stop.set()
            lines.append("play session told to stop")
        if self._watch is not None:
            self._watch.stop()
            lines.append(self._watch.line())
        env = self._env_into(lines)
        if self._run is not None and self._run.launch is not None:
            # The launch agent goes before the game does (the direct-start
            # plan's "The launch").
            try:
                lines.append("launch agent: " + self._run.launch.agent.detach())
            except Exception as e:  # the restore below matters more
                lines.append(f"detaching the launch agent failed: {type(e).__name__}: {e}")
        if self._run is not None:
            try:
                ok = bot_run.finish_run(self._run, stop=True, env=env,
                                        stop_line=bot_run.STOPPED_LINE)
            except Exception as e:
                lines.append(f"stopping the game failed: {type(e).__name__}: {e}; "
                             f"the backup is still in {self._run.backup_dir}")
                return False
            if not ok:
                return False
            self._run = None
            self._watch = None
            self._delete_marker(lines)
            return True
        if self._adopted_backup is not None:
            if self._from_marker and at_exit:
                lines.append(f"{self._pending_text()}; it and its marker {self._marker_path()} "
                             "stay, and ch_stop in the next session restores it")
                return True
            lines.append("the server did not start the game, so it does not close it")
            try:
                if bot_run.restore_only(self._adopted_backup, env) != 0:
                    return False
            except Exception as e:
                lines.append(f"restoring failed: {type(e).__name__}: {e}; "
                             f"the backup is still in {self._adopted_backup}")
                return False
            lines.append("if the game is still running it "
                         + bot_run.late_write_hint(self._adopted_backup))
            self._adopted_backup = None
            self._adoption_line = None
            self._from_marker = False
            self._delete_marker(lines)
            return True
        lines.append("no run is open and no backup was taken; nothing to restore")
        return True

    def _play_body(self, play: _PlaySession, chords) -> None:
        """The play thread: live_in_game on the kit agent's player when the
        session holds one (the kit route), otherwise live_play with the key
        driver (the keys route), with each press row handed to the press
        log's writer (play_chart.PressLogWriter) as it is made, so no file
        call runs on this thread while the song plays. It never takes the
        lock, so a tool holding it never waits on the thread. A log that fails
        stops being written and the run goes on; the end writes it whole."""
        cap = {} if play.cap_s is None else {"cap_s": play.cap_s}
        search = {} if play.find_engine is None else {"find_engine": play.find_engine}
        def on_press(row: dict) -> None:
            if play.mark_row is not None:
                play.mark_row(row)
            play.rows.append(row)
            if play.writer is not None:
                play.writer.add(row)
            play.pressed.set()

        if play.log_path:
            play.writer = play_chart.PressLogWriter(play.log_path)
            play.writer.start()
        try:
            if play.player is not None:
                try:
                    play.result = self._live_in_game(chords, player=play.player,
                                                     on_press=on_press,
                                                     should_stop=play.stop.is_set,
                                                     out=io.StringIO(), **cap, **search)
                finally:
                    if play.miss_path is not None:
                        play.miss_note = self._end_miss_trace(play)
                    if play.hit_path is not None:
                        play.hit_note = self._end_hit_trace(play)
                    play.player.close()
            else:
                play.result = self._live_play(chords, driver=self._driver,
                                              on_press=on_press,
                                              should_stop=play.stop.is_set,
                                              out=io.StringIO(), **cap, **search)
        except Exception as e:  # reported by ch_play_status
            play.error = f"{type(e).__name__}: {e}"
        if play.writer is not None:
            play.log_note = self._end_press_log(play)
        if play.frame_clock_path is not None:
            play.frame_clock_note = self._end_frame_clock_log(play)
        play.pressed.set()

    def _run_file(self, prefix: str, ext: str) -> str:
        """The session folder's file with `prefix` for the run the press log
        count numbers: a run's press log, builds record and frame clock log
        share the one number."""
        return os.path.join(self.session_dir(), f"{prefix}{self._press_log_count}{ext}")

    @staticmethod
    def _end_frame_clock_log(play: _PlaySession) -> str:
        """Write the run's frame clock log (RunResult.frame_clock) when the
        agent sent one, and say what became of it. A run with none writes no
        file, so a missing log is never mistaken for an empty one; the line
        says why, from frame_clock_error (a log that did not come within its
        cap, or came unreadable) or because the play sent no stop event."""
        result = play.result
        frames = result.frame_clock if result is not None else None
        if frames is None:
            why = (result.frame_clock_error if result is not None
                   and result.frame_clock_error is not None
                   else "the kit agent's play sent no stop event, so no log followed it")
            return f"frame clock log missing, not written to {play.frame_clock_path}: {why}"
        try:
            play_chart.write_frame_clock_log(play.frame_clock_path, frames)
        except OSError as e:
            return f"frame clock log not written to {play.frame_clock_path}: {e}"
        return (f"frame clock log: {play.frame_clock_path} "
                f"({len(frames)} frame{'' if len(frames) == 1 else 's'})")

    @staticmethod
    def _pad_read(player: Any) -> Tuple[Optional[str], str]:
        """Read which pad path the song's drums player is on, on the kit
        agent, with pad_read.json whole (kit_tools' pad read contract).
        Returns kit_tools.pad_read_line of the reply and "", or None and
        why: a reply that lacks either value is a failure, never a line."""
        from tools.ch_mcp import kit_tools as KT
        try:
            block = KT.load_pad_read()
        except (OSError, ValueError) as e:
            return None, f"could not read {KT.PAD_READ_FILE}: {type(e).__name__}: {e}"
        try:
            reply = player.pad_read(block)
        except FA.ReadFailed as e:
            return None, f"the kit agent did not read the pad path: {e}"
        try:
            return KT.pad_read_line(reply, block), ""
        except (KeyError, TypeError, ValueError) as e:
            return None, f"{type(e).__name__}: {e}"

    def _engine_then_pad_read(self, play: _PlaySession) -> Callable[[object], int]:
        """ch_play_chart's kit route engine search: the auto-player's own
        search (_find_play_engine), then the pad read (_pad_read) on the song
        it found, the order ch_run_chart reads them in, so the kit agent has
        the pad path before the play message comes. It runs on the play
        thread once the clock moves. The read's line goes to play.pad_line;
        a failed read raises RuntimeError with its reason, which ends the
        play before any press."""
        def search(proc) -> int:
            engine = self._find_play_engine(proc, out=io.StringIO())
            line, why = self._pad_read(play.player)
            if line is None:
                raise RuntimeError(f"pad read failed, so no play was sent: {why}")
            play.pad_line = f"pad read: ok, {line}"
            return engine
        return search

    @staticmethod
    def _start_miss_trace(player: Any, engine: int) -> Tuple[Optional[dict], str]:
        """Hook the drum engine's miss handler on the kit agent for the run
        on `engine` (kit_tools' miss trace contract), with miss_trace.json
        whole. Returns the file's block and the agent's line, or None and
        why it was not hooked."""
        from tools.ch_mcp import kit_tools as KT
        try:
            block = KT.load_miss_trace()
        except (OSError, ValueError) as e:
            return None, f"could not read {KT.MISS_TRACE_FILE}: {type(e).__name__}: {e}"
        try:
            reply = player.miss_trace(KT.miss_trace_start_message(
                block, engine, engine + C.OFF_SONG_CLOCK))
        except FA.ReadFailed as e:
            return None, f"the kit agent did not hook the miss handler: {e}"
        if tuple(reply.get("columns") or ()) != KT.MISS_ROW_FIELDS:
            # The hook is in, and the run will not use it: take it out now,
            # not at the kit's teardown.
            taken = "its hook is out"
            try:
                player.miss_trace({"type": KT.MISS_TRACE_STOP_TYPE})
            except FA.ReadFailed as e:
                taken = f"its hook may still be in until the kit's teardown: {e}"
            return None, (f"the kit agent's miss trace columns are {reply.get('columns')}, "
                          f"not {list(KT.MISS_ROW_FIELDS)}; {taken}")
        return block, f"handler hooked at {reply.get('hooked')}"

    @staticmethod
    def _end_miss_trace(play: _PlaySession) -> str:
        """Take the miss trace's hook out, write its rows to the run's
        misses-<n>.csv, and say what became of it. A trace the agent could
        not hand back writes no file, so a missing log is never read as a
        run with no misses."""
        from tools.ch_mcp import kit_tools as KT
        try:
            reply = play.player.miss_trace({"type": KT.MISS_TRACE_STOP_TYPE})
        except FA.ReadFailed as e:
            return f"miss trace missing, not written to {play.miss_path}: {e}"
        if not reply.get("stopped"):
            return (f"miss trace missing, not written to {play.miss_path}: the kit agent "
                    "had no trace in (a kit teardown takes it out with the kit)")
        try:
            rows = KT.miss_csv_rows(reply, play.miss_block)
        except (ValueError, KeyError, TypeError) as e:
            return f"miss trace not written to {play.miss_path}: {type(e).__name__}: {e}"
        try:
            KT.write_miss_log(play.miss_path, rows)
        except OSError as e:
            return f"miss trace not written to {play.miss_path}: {e}"
        extra = ""
        if reply.get("other_engine"):
            extra += f"; {reply['other_engine']} calls on another engine left out"
        if reply.get("errors"):
            extra += f"; {reply['errors']} reads failed, the first: {reply.get('first_error')}"
        return (f"miss trace: {play.miss_path} ({len(rows)} call{'' if len(rows) == 1 else 's'}: "
                f"{KT.miss_counts_text(rows)}{extra})")

    @staticmethod
    def _miss_line(play: _PlaySession) -> str:
        """The miss trace's line: what became of it once the run ended, else
        how many calls the agent has seen so far and where they will go."""
        if play.miss_note is not None:
            return play.miss_note
        from tools.ch_mcp import kit_tools as KT
        try:
            reply = play.player.miss_trace({"type": KT.MISS_TRACE_COUNT_TYPE})
        except FA.ReadFailed as e:
            return f"miss trace: count unread ({e}); rows go to {play.miss_path} when the play ends"
        if not reply.get("hooked"):
            return f"miss trace: no hook in; nothing will be written to {play.miss_path}"
        return (f"miss trace: {reply.get('count')} calls so far; rows go to {play.miss_path} "
                "when the play ends")

    @staticmethod
    def _start_hit_trace(player: Any, engine: int, miss_block: dict) -> Tuple[bool, str]:
        """Hook the drum engine's hit, overhit, combo break and activation on
        the kit agent for the run on `engine` (kit_tools' hit trace contract),
        with hit_trace.json whole and `miss_block`'s note block. Returns True
        and where each hooked, or False and why it was not hooked, in the
        agent's words when the agent refused."""
        from tools.ch_mcp import kit_tools as KT
        try:
            block = KT.load_hit_trace()
        except (OSError, ValueError) as e:
            return False, f"could not read {KT.HIT_TRACE_FILE}: {type(e).__name__}: {e}"
        try:
            reply = player.hit_trace(KT.hit_trace_start_message(
                block, miss_block, engine, engine + C.OFF_SONG_CLOCK))
        except FA.ReadFailed as e:
            return False, f"the kit agent did not start the hit trace: {e}"
        columns = reply.get("columns") or {}
        sent = ({kind: tuple(columns.get(kind) or ()) for kind in columns}
                if isinstance(columns, dict) else None)
        if sent != KT.HIT_TRACE_FIELDS:
            # The hooks are in, and the run will not use them: take them out
            # now, not at the kit's teardown.
            taken = "its hooks are out"
            try:
                player.hit_trace({"type": KT.HIT_TRACE_STOP_TYPE})
            except FA.ReadFailed as e:
                taken = f"its hooks may still be in until the kit's teardown: {e}"
            want = {kind: list(fields) for kind, fields in KT.HIT_TRACE_FIELDS.items()}
            return False, (f"the kit agent's hit trace columns are {columns}, not {want}; "
                           f"{taken}")
        hooked = reply.get("hooked") or {}
        return True, "hooked " + ", ".join(f"{kind} at {hooked.get(kind)}"
                                           for kind in KT.HIT_TRACE_FIELDS)

    @staticmethod
    def _end_hit_trace(play: _PlaySession) -> str:
        """Take the hit trace's hooks out, write its rows of every kind to the
        run's hits-<n>.csv, and say what became of it. A trace the agent
        could not hand back writes no file, so a missing log is never read as
        a run with nothing hit."""
        from tools.ch_mcp import kit_tools as KT
        try:
            reply = play.player.hit_trace({"type": KT.HIT_TRACE_STOP_TYPE})
        except FA.ReadFailed as e:
            return f"hit trace missing, not written to {play.hit_path}: {e}"
        if not reply.get("stopped"):
            return (f"hit trace missing, not written to {play.hit_path}: the kit agent "
                    "had no trace in (a kit teardown takes it out with the kit)")
        try:
            by_kind = KT.hit_trace_rows(reply)
        except (ValueError, KeyError, TypeError, AttributeError) as e:
            return f"hit trace not written to {play.hit_path}: {type(e).__name__}: {e}"
        rows = hit_csv_rows(by_kind)
        try:
            write_hit_log(play.hit_path, rows)
        except OSError as e:
            return f"hit trace not written to {play.hit_path}: {e}"
        counts = ", ".join(f"{len(by_kind[kind])} {kind}" for kind in KT.HIT_TRACE_FIELDS)
        extra = ""
        if reply.get("other_engine"):
            extra += f"; {reply['other_engine']} calls on another engine left out"
        if reply.get("null_note"):
            extra += f"; {reply['null_note']} hits with no note left out"
        if reply.get("errors"):
            extra += f"; {reply['errors']} reads failed, the first: {reply.get('first_error')}"
        return (f"hit trace: {play.hit_path} ({len(rows)} row{'' if len(rows) == 1 else 's'}: "
                f"{counts}{extra})")

    @staticmethod
    def _hit_line(play: _PlaySession) -> str:
        """The hit trace's line: what became of it once the run ended, else
        how many calls of each kind the agent has seen so far and where they
        will go."""
        if play.hit_note is not None:
            return play.hit_note
        from tools.ch_mcp import kit_tools as KT
        try:
            reply = play.player.hit_trace({"type": KT.HIT_TRACE_COUNT_TYPE})
        except FA.ReadFailed as e:
            return f"hit trace: count unread ({e}); rows go to {play.hit_path} when the play ends"
        if not reply.get("hooked"):
            return f"hit trace: no hooks in; nothing will be written to {play.hit_path}"
        counts = reply.get("counts") or {}
        said = ", ".join(f"{counts.get(kind)} {kind}" for kind in KT.HIT_TRACE_FIELDS)
        return f"hit trace: {said} so far; rows go to {play.hit_path} when the play ends"

    @staticmethod
    def _end_press_log(play: _PlaySession) -> str:
        """Stop the run's press-log writer, waiting up to
        C.LOG_WRITER_CAP_S, and say what became of the log. A
        writer that failed leaves the log to one whole write of the rows."""
        cap_s = C.LOG_WRITER_CAP_S
        rows = list(play.rows)
        counted = f"{len(rows)} row{'' if len(rows) == 1 else 's'}"
        if not play.writer.stop(cap_s):
            return (f"press log: {play.log_path} may lack its last rows: its writer "
                    f"did not finish within {cap_s:g} s; this status holds all "
                    f"{counted}")
        if play.writer.error is not None:
            try:
                play_chart.write_press_log(play.log_path, rows)
            except OSError as e:
                return f"press log not written to {play.log_path}: {e}"
        return f"press log: {play.log_path} ({counted})"

    @staticmethod
    def _stop_reason(play: _PlaySession) -> str:
        if play.error is not None:
            return f"failed: {play.error}"
        return play.result.stop if play.result is not None else "no result"

    @staticmethod
    def _press_log_line(play: _PlaySession) -> str:
        """The press log's line: what became of it, else a failure its
        writer has met, else its path."""
        if play.log_note is not None:
            return play.log_note
        error = play.writer.error if play.writer is not None else None
        if error is not None:
            return f"press log not written to {play.log_path}: {error}"
        return f"press log: {play.log_path}"

    def _play_lines(self, play: _PlaySession) -> List[str]:
        rows = list(play.rows)
        lines = [self._press_log_line(play)] if play.log_path else []
        if play.pad_line is not None:
            lines.append(play.pad_line)
        if play.frame_clock_note is not None:
            lines.append(play.frame_clock_note)
        if play.miss_path is not None:
            lines.append(self._miss_line(play))
        if play.hit_path is not None:
            lines.append(self._hit_line(play))
        lines.append(f"play session: {play.chord_count} chords from {play.score_json}")
        if play.running():
            lines.append(f"running: {len(rows)} presses so far")
        else:
            lines.append(f"ended: {self._stop_reason(play)}")
            result = play.result
            if result is not None:
                if result.dyn_threshold is not None:
                    lines.append(f"dynamics threshold: {result.dyn_threshold}")
                if result.message:
                    lines.append(result.message)
                # The play records each jump back (RunResult.jumped_back); after
                # one, the counts are the new result's and the rows keep all.
                jumped = result.jumped_back > 0
                sent_rows = [r for r in rows if r[SEND_COLUMN] == play_chart.SENT]
                presses_sent = len(sent_rows)
                chords_sent = len({r["index"] for r in sent_rows})
                chords = f"{chords_sent} chord{'' if chords_sent == 1 else 's'}"
                if jumped or chords_sent == result.sent == presses_sent:
                    sent = f"sent {result.sent}"
                elif presses_sent == result.sent:
                    sent = f"sent {result.sent} presses for {chords}"
                else:
                    messages = f"{result.sent} message{'' if result.sent == 1 else 's'}"
                    presses = f"{presses_sent} press{'' if presses_sent == 1 else 'es'}"
                    sent = f"sent {messages} ({presses}) for {chords}"
                lines.append(sent + (f", declined {result.declined}" if result.declined else "")
                             + (f", wrong-pad presses for skipped fills {result.skip_fill}"
                                if result.skip_fill else ""))
                lines.append(dropped_line(rows))
                if jumped:
                    lines.append(f"the song clock jumped back during the run: the counts above "
                                 f"cover the part after the jump; the rows below keep all "
                                 f"{len(rows)} presses")
        lines.extend(scored_between_lines(rows))
        lines.extend(edge_probe.probe_row_lines(rows))
        if not rows:
            lines.append("first press: none, no chord was pressed")
        else:
            lines.append(first_press_line(rows))
            # The kit press's columns show only when the rows carry them.
            columns = [c for c in PRESS_LOG_COLUMNS if any(c in r for r in rows)]
            lines.append(f"rows, newest first ({', '.join(columns)}):")
            lines.extend("  " + ", ".join(str(r.get(c, "")) for c in columns)
                         for r in reversed(rows))
        return lines
