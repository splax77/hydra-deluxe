"""Compare one bot run's scorestats.json with Hydra's score of the same chart.

    py -I tools/ch_mcp/compare_scorestats.py <scorestats copy> <hydra_replay score JSON>
        [--player-index 0] --checksum <md5> --speed 100 --no-fail on
        [--modifier DoubleKick]

The Hydra side is the JSON `hydra_replay score --chart <chart> --out <json>`
writes. The run side is what the run asked the game for (RunSettings).

What makes a run pass is the user's rule, D354 item 6 in
docs/audit/2026-10-03-fix-decisions.md; `compare` is its one home, and only
the lines it marks pass or FAIL feed it. Every other line is a clue, marked
(clue) or (reported), to where a run went off, and decides nothing.

Every number names the file it came from. The exit code is 0 for a pass,
1 for a fail, and 2 when the run's settings were refused or the files could
not be compared.
"""

from __future__ import annotations

import argparse
import json
import sys
from collections import Counter
from dataclasses import dataclass
from typing import Callable, Optional, Sequence

# The words hydra_replay writes in a gem's "dynamic"; dynamic_str in
# src/core/model.cpp owns them. They are written out here because this file
# runs on its own under py -I, and kit_tools imports game_tools, which imports
# this file.
DYNAMIC_ACCENT = "accent"
DYNAMIC_GHOST = "ghost"


@dataclass(frozen=True)
class HydraCounts:
    gems: int
    chords: int
    sp_phrase_ends: int
    notes: int
    notes_accent_ghost: int
    total: int
    accent_gems: int
    ghost_gems: int
    activations: int


def _load(path: str) -> dict:
    with open(path, encoding="utf-8-sig") as f:
        return json.load(f)


def hydra_counts(score: dict) -> HydraCounts:
    chords = score["chords"]
    final = score["final"]
    dynamics = Counter(n["dynamic"] for c in chords for n in c["notes"])
    return HydraCounts(
        gems=sum(len(c["notes"]) for c in chords),
        chords=len(chords),
        sp_phrase_ends=sum(1 for c in chords if c["is_sp_phrase_end"]),
        notes=int(final["notes"]),
        notes_accent_ghost=int(final["notes"]) + int(final["accent"]) + int(final["ghost"]),
        total=int(final["total"]),
        accent_gems=dynamics[DYNAMIC_ACCENT],
        ghost_gems=dynamics[DYNAMIC_GHOST],
        activations=len(score["activations"]),
    )


def _verdict(ok: bool) -> str:
    return "pass" if ok else "FAIL"


def _clue(same: bool) -> str:
    """A clue line's word. It is never pass or FAIL, because a clue decides
    nothing."""
    return "same" if same else "differs"


# The errors after which the two files could not be compared; every caller
# of compare catches these and ends with not_compared_line.
NOT_COMPARED_ERRORS = (OSError, ValueError, KeyError, TypeError)


def not_compared_line(error: BaseException) -> str:
    """The one line a compare tool ends with when it could not compare."""
    return f"not compared: {type(error).__name__}: {error}"


@dataclass(frozen=True)
class RunSettings:
    """What the run asked the game for: the song's checksum (CR-10, the song
    id the stats file names), the playback speed in percent, whether no-fail
    was on, and the modifier names as the stats file writes them."""
    checksum: str
    playback_speed: int
    no_fail: bool
    modifiers: tuple


class SettingsRefused(ValueError):
    """Some of the run's settings were given and some were not. Its text is
    the whole refusal line; `missing` names the settings left out."""

    def __init__(self, missing: list):
        self.missing = list(missing)
        super().__init__("refused: give all of the run's settings, or none; missing: "
                         + ", ".join(self.missing))


def run_settings(checksum: Optional[str] = None, playback_speed: Optional[int] = None,
                 no_fail: Optional[bool] = None,
                 modifiers: Optional[Sequence[str]] = None) -> Optional[RunSettings]:
    """The run's settings from its four values. None for a value means it was
    not given; an empty modifier list is given. All four given: the settings.
    None given: None, and compare's settings line then fails the run. Some
    given: SettingsRefused, naming the missing ones, before anything is read."""
    given = {"checksum": checksum, "playback_speed": playback_speed,
             "no_fail": no_fail, "modifiers": modifiers}
    missing = [name for name, value in given.items() if value is None]
    if len(missing) == len(given):
        return None
    if missing:
        raise SettingsRefused(missing)
    return RunSettings(str(checksum), int(playback_speed), bool(no_fail), tuple(modifiers))


def _check_settings(stats: dict, p: dict, run: Optional[RunSettings], game_src: str,
                    out: Callable[[str], None]) -> bool:
    """The four settings lines, each the game's value against the run's. With
    no RunSettings one FAIL line says so, because nothing shows the game
    played what the run asked for."""
    if run is None:
        out("checksum, playback_speed, no_fail, modifiers: FAIL; the run's settings "
            "were not given, so the game's cannot be checked against them")
        return False
    pairs = (("checksum", str(stats["checksum"]), run.checksum),
             ("playback_speed", int(stats["playback_speed"]), run.playback_speed),
             ("no_fail", bool(p["no_fail"]), run.no_fail),
             ("modifiers", tuple(p["modifiers"]), tuple(run.modifiers)))
    ok = True
    for name, game, want in pairs:
        same = game == want
        ok = ok and same
        out(f"{name}: {_verdict(same)}; game {game} {game_src}; run {want}")
    return ok


def compare(stats_path: str, hydra_path: str, *, player_index: int = 0,
            run: Optional[RunSettings] = None,
            out: Callable[[str], None] = print) -> bool:
    """Print every line. Returns True only when the score line and the
    settings lines pass (D354 item 6); the clue lines feed nothing into the
    return. `run` is what the run asked for; without it the settings line
    fails."""
    stats = _load(stats_path)
    players = stats.get("players") or []
    if not 0 <= player_index < len(players):
        raise ValueError(f"{stats_path} has {len(players)} players; "
                         f"player index {player_index} is not one of them")
    p = players[player_index]
    score_json = _load(hydra_path)
    h = hydra_counts(score_json)
    game_src = f"({stats_path}, players[{player_index}])"
    hydra_src = f"({hydra_path})"

    total = int(p["total_notes"])
    out(f"total_notes (clue): {_clue(total == h.gems)}; game {total} {game_src}; "
        f"Hydra gems {h.gems} {hydra_src}")

    hit = int(p["notes_hit"])
    out(f"notes_hit (clue): {_clue(hit == h.gems)}; game {hit} {game_src}; "
        f"Hydra gems {h.gems} {hydra_src}")

    phrases = int(p["sp_phrases_total"])
    out(f"sp_phrases_total (clue): {_clue(phrases == h.sp_phrase_ends)}; "
        f"game {phrases} {game_src}; "
        f"Hydra chords with is_sp_phrase_end {h.sp_phrase_ends} {hydra_src}")

    earned = int(p["sp_phrases_earned"])
    out(f"sp_phrases_earned (clue): {_clue(earned == h.sp_phrase_ends)}; "
        f"game {earned} {game_src}; "
        f"Hydra chords with is_sp_phrase_end {h.sp_phrase_ends} {hydra_src}")

    settings_ok = _check_settings(stats, p, run, game_src, out)

    # Which speed and chart mode Hydra's score was worked out for. A clue
    # only: the run's speed is checked on the playback_speed line above.
    played = int(stats["playback_speed"])
    hydra_speed = score_json.get("speed_percent")
    chartmode = score_json.get("chartmode")
    mode_text = f'chart mode "{chartmode}"' if chartmode is not None else "no chart mode"
    if hydra_speed is None:
        out(f"speed (clue): unknown; game playback_speed {played} {game_src}; "
            f"Hydra's score JSON names no speed_percent, {mode_text} {hydra_src}")
    else:
        out(f"speed (clue): {_clue(played == int(hydra_speed))}; "
            f"game playback_speed {played} {game_src}; "
            f"Hydra's score is for speed_percent {hydra_speed}, {mode_text} {hydra_src}")

    game_score = int(p["score"])
    score_ok = game_score == h.total
    out(f"score: {_verdict(score_ok)}; game {game_score} {game_src}; "
        f"Hydra final.total {h.total} {hydra_src}")

    accents, ghosts = int(p["accent_notes_hit"]), int(p["ghost_notes_hit"])
    out(f"accent_notes_hit, ghost_notes_hit (clue): "
        f"{_clue(accents == h.accent_gems and ghosts == h.ghost_gems)}; "
        f"game {accents} accents, {ghosts} ghosts {game_src}; "
        f"Hydra gems with dynamic accent {h.accent_gems}, ghost {h.ghost_gems} {hydra_src}")

    activations = int(p["sp_activations"])
    out(f"sp_activations (clue): {_clue(activations == h.activations)}; "
        f"game {activations} {game_src}; Hydra activations {h.activations} {hydra_src}")

    hydra_values = (("final.notes", h.notes),
                    ("final.notes + accent + ghost", h.notes_accent_ghost),
                    ("final.total", h.total))

    def equal_to(value: int) -> str:
        names = [name for name, v in hydra_values if v == value]
        return ", ".join(names) if names else "none"

    base, note = int(p["base_score"]), int(p["note_score"])
    out(f"base_score (reported): game base_score {base}, note_score {note} {game_src}; "
        + ", ".join(f"Hydra {name} {v}" for name, v in hydra_values) + f" {hydra_src}; "
        f"base_score equals {equal_to(base)}; note_score equals {equal_to(note)}")
    return score_ok and settings_ok


def main(argv: Optional[list[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("scorestats", help="a copied scorestats.json")
    ap.add_argument("hydra", help="the hydra_replay score JSON for the same chart")
    ap.add_argument("--player-index", type=int, default=0,
                    help="which entry of the stats file's players list (default 0)")
    ap.add_argument("--checksum", help="the run's song checksum")
    ap.add_argument("--speed", type=int, help="the run's playback speed in percent")
    ap.add_argument("--no-fail", choices=("on", "off"), help="the run's no-fail setting")
    ap.add_argument("--modifier", action="append", default=[],
                    help="one of the run's modifiers (repeatable)")
    args = ap.parse_args(argv)
    no_fail = None if args.no_fail is None else args.no_fail == "on"
    try:
        # No settings flag at all is "none given"; an absent --modifier
        # beside other flags is an empty list, which counts as given.
        none_given = (args.checksum is None and args.speed is None
                      and no_fail is None and not args.modifier)
        run = run_settings(args.checksum, args.speed, no_fail,
                           None if none_given else args.modifier)
    except SettingsRefused as e:
        print(e)
        return 2
    try:
        ok = compare(args.scorestats, args.hydra, player_index=args.player_index, run=run)
    except NOT_COMPARED_ERRORS as e:
        print(not_compared_line(e))
        return 2
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
