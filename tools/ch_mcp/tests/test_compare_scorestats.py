"""Tests for compare_scorestats. The pass and fail cases read a real run: the
game's scorestats.json of a full combo on a corpus chart, against
hydra_replay's score JSON of the same chart. The refusal cases use a small
hand-written pair.
"""

from __future__ import annotations

import contextlib
import copy
import io
import json
import os
import sys
import tempfile
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import compare_scorestats as S  # noqa: E402
from tools.ch_mcp.dump_facts import file_md5  # noqa: E402

_TESTDATA = os.path.join(_REPO_ROOT, "testdata")

# The chart LS-O3 run 1 played: the corpus copy of Ladies Talk.
LADIES_TALK_CHART = os.path.join(
    _TESTDATA, "input", "common", "IB24", "T6",
    "Senri Kawaguchi - Ladies Talk [Kiyo Sen] (Drumeo Performance)", "notes.mid")
# The game's stats file from that run, a full combo on the virtual kit,
# copied whole from ch-mcp-runs 2026-11-07/ls-o3-run1.
LADIES_TALK_STATS = os.path.join(
    _TESTDATA, "ch_runs", "ls-o3-run1", "scorestats-Ladies_Talk_fill_check-20261107-155904.json")
# Hydra's score of the same chart, path 0 of its dump, made with
#   hydra_replay dump --chart <LADIES_TALK_CHART> --out testdata/replay/ladies_talk-dump.json
#   hydra_replay score --chart <LADIES_TALK_CHART> --path testdata/replay/ladies_talk-dump.json
#       --index 0 --out testdata/replay/ladies_talk-score.json
LADIES_TALK_SCORE = os.path.join(_TESTDATA, "replay", "ladies_talk-score.json")


def _load(path):
    with open(path, encoding="utf-8-sig") as f:
        return json.load(f)


def _real_run():
    """The run's settings. The checksum is the song id, the MD5 of the chart
    file (CR-10 in docs/clone-hero/01-reading-a-chart.md). No file records
    the other three for the run, so they are the ones its stats file names."""
    stats = _load(LADIES_TALK_STATS)
    player = stats["players"][0]
    return S.RunSettings(file_md5(LADIES_TALK_CHART).upper(), int(stats["playback_speed"]),
                         bool(player["no_fail"]), tuple(player["modifiers"]))


REAL_RUN = _real_run()


def _run_args(run):
    args = ["--checksum", run.checksum, "--speed", str(run.playback_speed),
            "--no-fail", "on" if run.no_fail else "off"]
    for name in run.modifiers:
        args += ["--modifier", name]
    return args


# The top-level keys of a stats file; every other key changed is the player's.
_TOP_LEVEL = ("checksum", "playback_speed")


def _real_stats(**changes):
    """The real run's stats file with `changes` made to it."""
    stats = copy.deepcopy(_load(LADIES_TALK_STATS))
    for key, value in changes.items():
        if key in _TOP_LEVEL:
            stats[key] = value
        else:
            stats["players"][0][key] = value
    return stats


def _real_player():
    return _load(LADIES_TALK_STATS)["players"][0]


def _chord(gems, phrase_end=False):
    """`gems` is a list of (color, dynamic) pairs."""
    return {"notes": [{"color": c, "cymbal": False, "sp_points": 0, "dynamic": d}
                      for c, d in gems],
            "is_sp_phrase_end": phrase_end}


# Three chords holding four gems, one ghost and one accent among them; the
# second chord ends an SP phrase. One activation.
HYDRA = {
    "chords": [_chord([("Kick", "none"), ("Red", "ghost")]),
               _chord([("Yellow", "accent")], phrase_end=True),
               _chord([("Kick", "none")])],
    "final": {"notes": 200, "combo": 400, "sp": 0, "solo": 0, "accent": 10, "ghost": 5,
              "total": 615},
    "activations": [{"act_tick": 100, "deact_tick": 200}],
}


def _stats(score=615, checksum=REAL_RUN.checksum):
    return {"checksum": checksum, "playback_speed": REAL_RUN.playback_speed,
            "players": [{"is_bot": True, "total_notes": 4, "notes_hit": 4,
                         "sp_phrases_total": 1, "sp_phrases_earned": 1,
                         "base_score": 215, "note_score": 200,
                         "score": score, "accent_notes_hit": 1,
                         "ghost_notes_hit": 1, "sp_activations": 1,
                         "no_fail": REAL_RUN.no_fail,
                         "modifiers": list(REAL_RUN.modifiers)}]}


# The lines that decide, by name: the four settings and the score.
DECIDING = ("checksum", "playback_speed", "no_fail", "modifiers", "score")
# The count lines, each with the stats keys it reads. The accent and ghost
# counts share one line.
COUNT_LINES = {"total_notes": ("total_notes",),
               "notes_hit": ("notes_hit",),
               "sp_phrases_total": ("sp_phrases_total",),
               "sp_phrases_earned": ("sp_phrases_earned",),
               "accent_notes_hit, ghost_notes_hit": ("accent_notes_hit", "ghost_notes_hit"),
               "sp_activations": ("sp_activations",)}
SETTINGS = ("checksum", "playback_speed", "no_fail", "modifiers")


def _named(lines):
    """Each line by its name: the text before the first colon."""
    return {line.split(":", 1)[0]: line for line in lines}


def _word(line):
    """A line's word: the text between its first colon and its first ';'."""
    return line.split(":", 1)[1].split(";", 1)[0].strip()


class CompareTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.hydra = self._json("hydra.json", HYDRA)

    def tearDown(self):
        self._tmp.cleanup()

    def _json(self, name, data):
        path = os.path.join(self._tmp.name, name)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(data, f)
        return path

    def _real_score(self):
        """Hydra's score JSON of the real run's chart. Missing, the test
        fails: nothing else can stand in for it."""
        if not os.path.isfile(LADIES_TALK_SCORE):
            self.fail(f"{LADIES_TALK_SCORE} is missing; make it with the hydra_replay "
                      "commands above LADIES_TALK_SCORE")
        return LADIES_TALK_SCORE

    def _real(self, stats, run=REAL_RUN, score=None):
        """compare's return and lines for `stats` against Hydra's score of
        the real run's chart."""
        path = self._json("stats.json", stats)
        lines = []
        ok = S.compare(path, score or self._real_score(), run=run, out=lines.append)
        return ok, lines

    def _main(self, stats, extra=None):
        """The script's exit code and its printed lines, against Hydra's
        score of the real run's chart."""
        if extra is None:
            extra = _run_args(REAL_RUN)
        score = self._real_score()
        path = self._json("stats.json", stats)
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = S.main([path, score] + list(extra))
        return code, printed.getvalue().splitlines()

    # -- what decides --------------------------------------------------------

    def test_main_with_no_settings_flags_prints_the_fail_line_and_exits_1(self):
        code, lines = self._main(_load(LADIES_TALK_STATS), extra=[])
        self.assertEqual(code, 1)
        self.assertTrue(any("settings were not given" in l for l in lines))

    def test_the_full_combo_run_passes_with_every_line_printed(self):
        score = self._real_score()
        h = S.hydra_counts(_load(score))
        stats = _load(LADIES_TALK_STATS)
        p = stats["players"][0]
        lines = []
        self.assertTrue(S.compare(LADIES_TALK_STATS, score, run=REAL_RUN, out=lines.append))
        g, hs = f"({LADIES_TALK_STATS}, players[0])", f"({score})"
        named = _named(lines)
        # Each line's game number and Hydra (or run) number, each beside the
        # file it came from.
        sides = {
            "total_notes (clue)": (f"game {p['total_notes']} {g}", f" {h.gems} {hs}"),
            "notes_hit (clue)": (f"game {p['notes_hit']} {g}", f" {h.gems} {hs}"),
            "sp_phrases_total (clue)": (f"game {p['sp_phrases_total']} {g}",
                                        f" {h.sp_phrase_ends} {hs}"),
            "sp_phrases_earned (clue)": (f"game {p['sp_phrases_earned']} {g}",
                                         f" {h.sp_phrase_ends} {hs}"),
            "checksum": (f"game {stats['checksum']} {g}", f"run {REAL_RUN.checksum}"),
            "playback_speed": (f"game {stats['playback_speed']} {g}",
                               f"run {REAL_RUN.playback_speed}"),
            "no_fail": (f"game {p['no_fail']} {g}", f"run {REAL_RUN.no_fail}"),
            "modifiers": (f"game {tuple(p['modifiers'])} {g}", f"run {REAL_RUN.modifiers}"),
            "score": (f"game {p['score']} {g}", f" {h.total} {hs}"),
            "accent_notes_hit, ghost_notes_hit (clue)": (
                f"game {p['accent_notes_hit']} accents, {p['ghost_notes_hit']} ghosts {g}",
                f"accent {h.accent_gems}, ghost {h.ghost_gems} {hs}"),
            "sp_activations (clue)": (f"game {p['sp_activations']} {g}",
                                      f" {h.activations} {hs}"),
        }
        for name, (game, other) in sides.items():
            with self.subTest(name=name):
                self.assertIn(name, named)
                want = "same" if name.endswith("(clue)") else "pass"
                self.assertEqual(_word(named[name]), want, named[name])
                self.assertIn(game, named[name])
                self.assertIn(other, named[name])
        reported = lines[-1]
        self.assertTrue(reported.startswith("base_score (reported): "), reported)
        self.assertIn(f"base_score {p['base_score']}, note_score {p['note_score']} {g}", reported)
        self.assertIn(hs, reported)
        # The settings, the score, six count lines, the speed line and the
        # reported line, and nothing else.
        self.assertEqual(len(lines), len(sides) + 2)
        code, _ = self._main(_real_stats())
        self.assertEqual(code, 0)

    def test_a_count_that_differs_still_passes_and_says_differs(self):
        p = _real_player()
        for line_name, keys in COUNT_LINES.items():
            for key in keys:
                with self.subTest(key=key):
                    ok, lines = self._real(_real_stats(**{key: p[key] - 1}))
                    self.assertTrue(ok)
                    named = _named(lines)
                    self.assertEqual(_word(named[f"{line_name} (clue)"]), "differs")
                    for other in COUNT_LINES:
                        if other != line_name:
                            self.assertEqual(_word(named[f"{other} (clue)"]), "same", other)
                    code, _ = self._main(_real_stats(**{key: p[key] - 1}))
                    self.assertEqual(code, 0)

    def test_a_score_that_differs_fails(self):
        ok, lines = self._real(_real_stats(score=_real_player()["score"] - 1))
        self.assertFalse(ok)
        self.assertEqual(_word(_named(lines)["score"]), "FAIL")
        code, _ = self._main(_real_stats(score=_real_player()["score"] - 1))
        self.assertEqual(code, 1)

    def test_each_setting_that_differs_fails(self):
        # Each case is the real run's file with one setting moved off what
        # the game and the run recorded.
        cases = {"checksum": dict(checksum="0" * len(REAL_RUN.checksum)),
                 "playback_speed": dict(playback_speed=REAL_RUN.playback_speed - 10),
                 "no_fail": dict(no_fail=not REAL_RUN.no_fail),
                 "modifiers": dict(modifiers=[])}
        self.assertTrue(REAL_RUN.modifiers)
        for name, change in cases.items():
            with self.subTest(name=name):
                ok, lines = self._real(_real_stats(**change))
                self.assertFalse(ok)
                named = _named(lines)
                self.assertEqual([n for n in DECIDING if _word(named[n]) == "FAIL"], [name])

    def test_no_run_settings_fails_on_one_line(self):
        ok, lines = self._real(_real_stats(), run=None)
        self.assertFalse(ok)
        self.assertIn("checksum, playback_speed, no_fail, modifiers: FAIL; the run's "
                      "settings were not given, so the game's cannot be checked "
                      "against them", lines)

    def test_no_count_line_says_pass_or_fail(self):
        p = _real_player()
        for change in ({}, {"notes_hit": p["notes_hit"] - 1}):
            _, lines = self._real(_real_stats(**change))
            for line in lines:
                name = line.split(":", 1)[0]
                if name in DECIDING:
                    continue
                with self.subTest(line=line):
                    words = line.replace(";", " ").replace(",", " ").split()
                    self.assertNotIn("pass", words)
                    self.assertNotIn("FAIL", words)

    # -- the speed clue ------------------------------------------------------

    def _score_with_speed(self, speed_percent):
        """The real score JSON with the speed_percent hydra_replay's score
        writes beside chartmode (tools/replay.cpp); the checked-in copy was
        made before that key was written."""
        score = _load(self._real_score())
        self.assertNotIn("speed_percent", score)
        score["speed_percent"] = speed_percent
        return self._json("score.json", score), score

    def test_the_speed_line_prints_the_score_jsons_speed_and_chart_mode(self):
        path, score = self._score_with_speed(REAL_RUN.playback_speed)
        ok, lines = self._real(_real_stats(), score=path)
        self.assertTrue(ok)
        line = _named(lines)["speed (clue)"]
        self.assertEqual(_word(line), "same")
        self.assertIn(f"game playback_speed {REAL_RUN.playback_speed} ", line)
        self.assertIn(f"speed_percent {score['speed_percent']}, "
                      f"chart mode \"{score['chartmode']}\" ({path})", line)

    def test_a_run_at_another_speed_returns_what_the_score_and_settings_give(self):
        other = REAL_RUN.playback_speed + 10
        path, _ = self._score_with_speed(REAL_RUN.playback_speed)
        stats = _real_stats(playback_speed=other)
        run = S.RunSettings(REAL_RUN.checksum, other, REAL_RUN.no_fail, REAL_RUN.modifiers)
        ok, lines = self._real(stats, run=run, score=path)
        self.assertTrue(ok)
        self.assertEqual(_word(_named(lines)["speed (clue)"]), "differs")
        ok, lines = self._real(_real_stats(playback_speed=other,
                                           score=_real_player()["score"] - 1),
                               run=run, score=path)
        self.assertFalse(ok)
        self.assertEqual(_word(_named(lines)["speed (clue)"]), "differs")

    def test_a_score_json_with_no_speed_says_so(self):
        _, lines = self._real(_real_stats())
        line = _named(lines)["speed (clue)"]
        self.assertEqual(_word(line), "unknown")
        self.assertIn("names no speed_percent", line)

    # -- the settings builder -------------------------------------------------

    def test_the_settings_builder_takes_all_or_none(self):
        values = {"checksum": REAL_RUN.checksum, "playback_speed": REAL_RUN.playback_speed,
                  "no_fail": REAL_RUN.no_fail, "modifiers": list(REAL_RUN.modifiers)}
        self.assertEqual(S.run_settings(**values), REAL_RUN)
        self.assertIsNone(S.run_settings())
        # An empty modifier list is given, not missing.
        self.assertEqual(S.run_settings(**dict(values, modifiers=[])).modifiers, ())

    def test_the_settings_builder_refuses_some_and_names_the_missing(self):
        values = {"checksum": REAL_RUN.checksum, "playback_speed": REAL_RUN.playback_speed,
                  "no_fail": REAL_RUN.no_fail, "modifiers": list(REAL_RUN.modifiers)}
        names = list(values)
        # Every way to give one, two or three of the four.
        for mask in range(1, 2 ** len(names) - 1):
            given = [n for i, n in enumerate(names) if mask >> i & 1]
            missing = [n for n in names if n not in given]
            with self.subTest(given=given):
                with self.assertRaises(S.SettingsRefused) as refused:
                    S.run_settings(**{n: values[n] for n in given})
                self.assertEqual(refused.exception.missing, missing)
                self.assertTrue(str(refused.exception).startswith("refused: "))
                self.assertEqual(str(refused.exception).partition("missing: ")[2].split(", "),
                                 missing)

    # -- the command line -----------------------------------------------------

    def test_main_with_some_settings_is_refused_before_anything_is_read(self):
        missing_path = os.path.join(self._tmp.name, "no stats.json")
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = S.main([missing_path, self._real_score(), "--checksum", REAL_RUN.checksum,
                           "--no-fail", "on" if REAL_RUN.no_fail else "off"])
        self.assertEqual(code, 2)
        lines = printed.getvalue().splitlines()
        self.assertEqual(len(lines), 1, lines)
        self.assertTrue(lines[0].startswith("refused: "), lines[0])
        self.assertEqual(lines[0].partition("missing: ")[2], "playback_speed")

    def test_main_with_a_bad_player_index_ends_not_compared(self):
        players = len(_load(LADIES_TALK_STATS)["players"])
        code, lines = self._main(_real_stats(),
                                 extra=_run_args(REAL_RUN) + ["--player-index", str(players)])
        self.assertEqual(code, 2)
        self.assertTrue(lines[-1].startswith("not compared: ValueError: "), lines)

    def test_not_compared_line_names_the_error(self):
        path = self._json("stats.json", {"players": []})
        with self.assertRaises(ValueError) as raised:
            S.compare(path, self.hydra, run=REAL_RUN, out=lambda _l: None)
        self.assertEqual(S.not_compared_line(raised.exception),
                         f"not compared: ValueError: {raised.exception}")

    def test_a_stats_file_with_no_score_is_not_compared(self):
        stats = _stats()
        del stats["players"][0]["score"]
        path = self._json("stats.json", stats)
        with self.assertRaises(S.NOT_COMPARED_ERRORS):
            S.compare(path, self.hydra, run=REAL_RUN, out=lambda _l: None)
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = S.main([path, self.hydra] + _run_args(REAL_RUN))
        self.assertEqual(code, 2)
        self.assertTrue(printed.getvalue().splitlines()[-1].startswith("not compared: KeyError: "))


if __name__ == "__main__":
    unittest.main()
