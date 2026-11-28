"""An offline dry run of the kit agent's press scheduler: it plays a schedule
through PressSchedule.step (press_schedule.ts) on a list of frames, with no
game, and reports what the scheduler did with each press. Each press sent is
listed with its aim (`at_ms`) beside the clock of the read it went down on
(`judged_ms`), its band and window as the play message carries them, and the
reads either side of that read. Then it names every gem not pressed as the
schedule asks (named_lines says which), and exits 1 when it names one.

It builds the `play` message exactly as a live kit run does, by calling
play_chart.play_in_game with a stand-in player that keeps the message it is
posted and stops the run there. So the presses, their seqs, their later
groups, the start lead, the score delay, the stall, the jump back and the run
cap (game_tools.schedule_run_cap_s, as ch_run_chart takes it) are the live
run's own. It works out no window or band: the scheduler decides every
press, and this lists the events it returns and compares each read with the
band, the payments and the activations the schedule file wrote.

Plain Node runs press_schedule.ts (Node erases its type annotations), as
tools/ch_mcp/tests/test_press_schedule.py does; no frida-compile step and no
package is needed.

The frames:
  --frames CSV      a frame clock log a run wrote (play_chart.FRAME_CLOCK_COLUMNS).
                    Every frame is played at the clock and frame number the run
                    logged, from the run's first frame on, so each press meets
                    the frames the game gave it. When the schedule outlasts the
                    log, its steps are played again from the top. The log's
                    first clock may repeat while the song is held before its
                    release; every later read must move the clock forward.
  --even-step-ms    one clock step on every frame, the first at start_clock_ms.
Both lists run when both are given. Each logged frame is played as one pad
read at the clock the log holds, which is the time a press that goes down on
it is judged at.

--pad-path names the Rewired read slot 53 asks the pads with, as a run's pad
read line says; the picker's pad gap follows it, and there is no default.

Only the schedule the log was recorded with meets the frames it met in the run
(its chord times are that run's song times). For another schedule the log's
frame grid lands on other presses than it did, so the result is one sample.

The wall time moves with the clock, one for one; the scheduler reads the wall
only for its run cap, its stall check and when it reports a press, never to
pick a read. The score it reads is 0 on every frame, since no game is scoring.

Before it runs, it requires settings.ini's framerate and frame multiplier to be
the values given (game_files owns where the file is and how its lines are read).

    py -I tools/ch_mcp/agent/frame_dry_run.py <schedule.json> --frames <frame_clock.csv>
        --even-step-ms <ms> --framerate <n> --multiplier <n> --pad-path <path>
        [--json <out.json>]
"""

from __future__ import annotations

import argparse
import io
import json
import os
import pathlib
import shutil
import subprocess
import sys
from typing import Optional, Sequence

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import game_files, game_tools  # noqa: E402
from tools.ch_mcp import kit_tools as K  # noqa: E402
from tools.ch_probe.experiments import play_chart  # noqa: E402

SCHEDULER = os.path.join(_HERE, "press_schedule.ts")
# The words press_schedule.ts's PAD_PATH_DOWN and PAD_PATH_HELD hold: the
# Rewired read slot 53 asks the pads with (docs/clone-hero/07-internals.md,
# IN-118). A live run's pad_read line says which one the song is on.
PAD_PATHS = ("GetButtonDown", "GetButton")
# The longest one dry run may take before it is called stuck. A full 5000%
# schedule is a few million frames.
NODE_CAP_S = 900

# The driver: reads {"play", "start_clock_ms", "frames"} from stdin, steps one
# PressSchedule frame by frame until it stops, and prints the tally.
DRIVER = r"""
import { readFileSync } from "node:fs";
const { PressSchedule } = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));

// One pass of the frame list: each frame's clock and frame number, relative
// to its first.
let relClock, relFrame, firstClock = c.start_clock_ms, firstFrame = 0;
if (c.frames.kind === "csv") {
    const lines = readFileSync(c.frames.path, "utf8").split(/\r?\n/).filter((l) => l.length !== 0);
    const header = lines[0].split(",");
    const fi = header.indexOf(c.frames.frame_column);
    const ci = header.indexOf(c.frames.clock_column);
    if (fi < 0 || ci < 0) {
        throw new Error(`${c.frames.path} has no ${c.frames.frame_column} or ${c.frames.clock_column} column`);
    }
    relClock = new Float64Array(lines.length - 1);
    relFrame = new Float64Array(lines.length - 1);
    let clock0 = null, frame0 = null;
    for (let k = 1; k < lines.length; k++) {
        const cells = lines[k].split(",");
        const clock = Number(cells[ci]), frame = Number(cells[fi]);
        if (!Number.isFinite(clock) || !Number.isInteger(frame)) {
            throw new Error(`${c.frames.path} line ${k + 1} is not a frame and a clock: ${lines[k]}`);
        }
        if (clock0 === null) {
            clock0 = clock; frame0 = frame;
            // The first frame sits where the run's did.
            firstClock = clock; firstFrame = frame;
        }
        relClock[k - 1] = clock - clock0;
        relFrame[k - 1] = frame - frame0;
        // The wall follows the clock, so a step that does not move it forward
        // would hold the wall still or turn it back. The one still clock let
        // through is the log's first one, held while the song waits for its
        // release, which the picker reads as no stall (clockMoved).
        const held = k > 1 && relClock[k - 2] === 0 && relClock[k - 1] === 0;
        if (k > 1 && !((relClock[k - 1] > relClock[k - 2] || held) && relFrame[k - 1] > relFrame[k - 2])) {
            throw new Error(`${c.frames.path} line ${k + 1} does not move the clock and the frame forward`);
        }
    }
    if (relClock.length < 2) {
        throw new Error(`${c.frames.path} holds fewer than two frames, so no step`);
    }
} else {
    if (!(c.frames.step_ms > 0)) {
        throw new Error(`an even step must be above 0: ${c.frames.step_ms}`);
    }
    relClock = Float64Array.of(0, c.frames.step_ms);
    relFrame = Float64Array.of(0, 1);
}
const period = relClock.length - 1;
const span = relClock[period], frameSpan = relFrame[period];

const sched = new PressSchedule(c.play, () => 0);
const t = {
    entries: sched.slots.size, first_clock_ms: firstClock, frames: 0, loops: 0, sent: 0,
    skipped: 0, skipped_seqs: [], past_band_seqs: [], stop: null, max_examined: 0,
    max_examined_frame: null, max_examined_clock_ms: null, presses: [],
};
// Every read's clock, in the order played, so each press can be shown beside
// the reads around the one it went down on.
const readClocks = [];
const entryOf = new Map(c.play.entries.map((e) => [e.seq, e]));
const tally = (events) => {
    for (const e of events) {
        if (e.kind === "skipped") {
            t.skipped += e.count;
            t.skipped_seqs.push(...e.seqs);
        } else if (e.kind === "past_band") {
            t.past_band_seqs.push(e.seq);
        } else if (e.kind === "stop") {
            t.stop = e.reason;
        } else if (e.kind === "sent") {
            t.sent += 1;
            const entry = entryOf.get(e.seq);
            t.presses.push({
                seq: e.seq, index: e.index, at_ms: entry.at_ms, judged_ms: e.judged_ms,
                down_frame: e.down_frame, band: entry.band ?? null,
                window: entry.window_from_ms === undefined ? null
                    : { from_ms: entry.window_from_ms, to_ms: entry.window_to_ms },
                elements: entry.elements.map((el) => el.id),
            });
        } else {
            throw new Error(`the scheduler sent an event of kind ${JSON.stringify(e.kind)}, `
                            + `which its contract does not name`);
        }
    }
};
for (let k = 0; sched.stopReason === null; k++) {
    const loop = Math.floor(k / period), j = k %% period;
    const rel = loop * span + relClock[j];
    const frame = firstFrame + loop * frameSpan + relFrame[j];
    const clock = firstClock + rel;
    const wall = rel;
    readClocks.push(clock);
    const s = sched.step(frame, clock, wall);
    t.frames += 1;
    t.loops = loop;
    if (sched.examined > t.max_examined) {
        t.max_examined = sched.examined;
        t.max_examined_frame = k;
        t.max_examined_clock_ms = clock;
    }
    tally(s.events);
    // The picker stops itself at its cap (stopFor); a frame past it with no
    // stop is a fault in the picker, not a long run.
    if (sched.stopReason === null && wall >= c.play.cap_ms) {
        throw new Error(`frame ${k} is past the play's cap_ms ${c.play.cap_ms} and the picker did not stop`);
    }
}
if (t.sent + t.skipped !== t.entries) {
    throw new Error(`the scheduler reported ${t.sent + t.skipped} of ${t.entries} entries`);
}
// The read a press went down on is the last read at its clock (only the held
// first clock repeats), with the reads either side.
for (const n of t.presses) {
    let lo = 0, hi = readClocks.length - 1;
    while (lo < hi) {
        const mid = Math.ceil((lo + hi) / 2);
        if (readClocks[mid] <= n.judged_ms) { lo = mid; } else { hi = mid - 1; }
    }
    if (readClocks[lo] !== n.judged_ms) {
        throw new Error(`seq ${n.seq}'s clock ${n.judged_ms} is not a read the dry run played`);
    }
    n.read_before_ms = lo > 0 ? readClocks[lo - 1] : null;
    n.read_after_ms = lo + 1 < readClocks.length ? readClocks[lo + 1] : null;
}
process.stdout.write(JSON.stringify(t));
"""


class SettingsMismatch(RuntimeError):
    """settings.ini does not hold the framerate or multiplier the run needs."""


class _Captured(Exception):
    pass


class _CapturePlayer:
    """Stands in for kit_tools.GamePlayer for one post: it keeps the `play`
    message and stops play_in_game there, before any event is waited for."""

    def __init__(self) -> None:
        self.message: Optional[dict] = None

    def post(self, message: dict) -> None:
        self.message = message
        raise _Captured()


def play_message(schedule_json: str, pad_path: str) -> dict:
    """The `play` message a live kit run of `schedule_json` posts, built by
    play_in_game itself, with ch_run_chart's run cap, and with `pad_path`
    added the way kit.ts adds the one its pad read found (one of
    PAD_PATHS; no default, as the agent assumes none). The clock and score
    addresses are 0: the picker does not read them."""
    if pad_path not in PAD_PATHS:
        raise ValueError(f"the pad path is one of {', '.join(PAD_PATHS)}, not {pad_path!r}")
    chords = play_chart.load_schedule(schedule_json).chords
    cap_s = game_tools.schedule_run_cap_s(schedule_json)[0]
    player = _CapturePlayer()
    try:
        play_chart.play_in_game(chords, player, clock_addr=0, score_addr=0, cap_s=cap_s,
                                out=io.StringIO())
    except _Captured:
        return {**player.message, "pad_path": pad_path}
    raise RuntimeError("play_in_game returned without posting its play message")


def start_clock_ms(play: dict) -> float:
    """The first frame's clock: two start leads before the earliest time any
    entry gives, its aim or its band's front edge. One lead would put that
    entry on the picker's skip edge, where rounding decides; the second keeps
    it clear and gives the picker frames to measure its step on before any
    press comes due."""
    times = [t for e in play["entries"]
             for t in (e["at_ms"], (e.get("band") or {}).get("from_ms")) if t is not None]
    return min(times) - 2 * play["start_lead_ms"]


def run_frames(play: dict, *, csv_path: Optional[str] = None,
               even_step_ms: Optional[float] = None) -> dict:
    """Step the picker over one frame list (exactly one of `csv_path` and
    `even_step_ms`) and return the driver's tally. A CSV is played at the
    clocks and frame numbers it logged; an even step starts at start_clock_ms."""
    if (csv_path is None) == (even_step_ms is None):
        raise ValueError("give one frame list: a frame clock CSV or an even step")
    node = shutil.which("node")
    if node is None:
        raise RuntimeError("node is not on PATH, so press_schedule.ts cannot run")
    if csv_path is not None:
        # The driver finds these two by name, so a log with or without the
        # hook column reads the same.
        frame_col, clock_col = play_chart.FRAME_CLOCK_COLUMNS[:2]
        frames = {"kind": "csv", "path": os.path.abspath(csv_path),
                  "frame_column": frame_col, "clock_column": clock_col}
    else:
        frames = {"kind": "even", "step_ms": even_step_ms}
    driver = DRIVER % {"url": json.dumps(pathlib.Path(SCHEDULER).as_uri())}
    done = subprocess.run(
        [node, "--input-type=module", "-e", driver],
        input=json.dumps({"play": play, "start_clock_ms": start_clock_ms(play), "frames": frames}),
        capture_output=True, text=True, timeout=NODE_CAP_S, check=False)
    if done.returncode != 0:
        raise RuntimeError(f"node exited {done.returncode}: {done.stderr}")
    return json.loads(done.stdout)


def require_settings(framerate: str, multiplier: str,
                     documents_dir: str = game_files.DOCUMENTS_DIR) -> None:
    """Raise SettingsMismatch unless settings.ini holds `framerate` and
    `multiplier`, compared as the file writes them."""
    path = os.path.join(documents_dir, game_files.SETTINGS)
    have = (game_files.get_video_setting(path, game_files.FRAMERATE),
            game_files.get_game_setting(path, game_files.FRAME_MULTIPLIER))
    if have != (framerate, multiplier):
        raise SettingsMismatch(
            f"{path} holds {game_files.FRAMERATE} {have[0]} and {game_files.FRAME_MULTIPLIER} "
            f"{have[1]}; this run needs {framerate} and {multiplier}")


def _ms(v: Optional[float]) -> str:
    return "none" if v is None else f"{v:.3f}"


def _band_text(band: Optional[dict]) -> str:
    if band is None:
        return "none"
    return f"{'(' if band['from_strict'] else '['}{_ms(band['from_ms'])}, {_ms(band['to_ms'])}]"


def _pads(element_ids) -> str:
    pad_of = {e.id: name for name, e in K.KIT_ELEMENTS.items()}
    return "+".join(pad_of.get(i, f"element {i}") for i in element_ids)


def press_lines(t: dict) -> list:
    """One line per press sent, in the order the scheduler reported them: its
    seq, chord, pads (kit_tools.KIT_ELEMENTS names), its aim (at_ms) and the
    clock of the read it went down on (judged_ms), its band and window as
    the play message carries them, and the reads either side of that read."""
    lines = []
    for n in t["presses"]:
        band = n["band"]
        window = n["window"]
        lines.append(
            f"  seq {n['seq']}, chord {n['index']}, {_pads(n['elements'])}: "
            f"aim {_ms(n['at_ms'])} ms, read {_ms(n['judged_ms'])} ms; band "
            + _band_text(band)
            + ", window "
            + ("none" if window is None else f"[{_ms(window['from_ms'])}, {_ms(window['to_ms'])}]")
            + f"; reads {_ms(n['read_before_ms'])}, {_ms(n['judged_ms'])} (down on this one), "
              f"{_ms(n['read_after_ms'])} ms")
    return lines


def _inside(band: dict, clock_ms: float) -> bool:
    """Whether a read at `clock_ms` lies in `band` as the schedule wrote it:
    to_ms is inside, from_ms is inside unless from_strict (the band contract
    in press_schedule.ts's header)."""
    after_front = clock_ms > band["from_ms"] if band["from_strict"] else clock_ms >= band["from_ms"]
    return after_front and clock_ms <= band["to_ms"]


def _activations_paying(schedule_json: str) -> tuple:
    """From the schedule file as written: each activation's chord (its
    `chord`), and each chord's paying activations (its `paid_by` rows'
    `activation`)."""
    with open(schedule_json, encoding="utf-8") as f:
        doc = json.load(f)
    act_chord = {a["index"]: a["chord"] for a in doc["activations"]}
    paid_by = {c["index"]: sorted({p["activation"] for p in c["paid_by"]}) for c in doc["chords"]}
    return act_chord, paid_by


def named_lines(t: dict, play: dict, schedule_json: str) -> list:
    """One line per gem the run did not press as the schedule asks, each with
    its seq, chord, pads, read clock and band: a read outside the band the
    schedule wrote, a gem never pressed, a gem read before or on the read of
    the activating gem of an activation that pays it, and a gem read before
    or on the read of the gem before it on one of its pads, in chart order
    (chord index). The activating gem is the press of the activation's chord
    that follows no other group (press_schedule.ts's order). Empty when the
    run pressed every gem as asked."""
    entries = {e["seq"]: e for e in play["entries"]}
    read = {n["seq"]: n["judged_ms"] for n in t["presses"]}
    act_chord, paid_by = _activations_paying(schedule_json)
    head_of_chord = {e["index"]: e["seq"] for e in play["entries"] if e["after_seq"] is None}
    out = []

    def name(seq: int, why: str) -> None:
        e = entries[seq]
        out.append(f"  NAMED seq {seq}, chord {e['index']}, "
                   f"{_pads(el['id'] for el in e['elements'])}: read "
                   f"{_ms(read.get(seq))} ms, band {_band_text(e.get('band'))}; {why}")

    for seq in sorted(entries):
        e = entries[seq]
        if seq not in read:
            name(seq, "never pressed")
            continue
        if e.get("band") is not None and not _inside(e["band"], read[seq]):
            name(seq, "read outside its band")
        for act in paid_by.get(e["index"], []):
            head = head_of_chord.get(act_chord[act])
            if head is None or head == seq or head not in read:
                continue
            if read[seq] <= read[head]:
                name(seq, f"read before or with the activating gem of activation "
                          f"{play_chart.shown_number(act)} (seq {head}, read "
                          f"{_ms(read[head])} ms)")
    on_element: dict = {}
    for e in play["entries"]:
        for el in e["elements"]:
            on_element.setdefault(el["id"], []).append(e)
    for gems in on_element.values():
        before = None
        for e in sorted(gems, key=lambda g: (g["index"], g["seq"])):
            if e["seq"] not in read:
                continue
            if before is not None and read[e["seq"]] <= read[before["seq"]]:
                name(e["seq"], f"read before or with chord {before['index']} on its pad "
                               f"(seq {before['seq']}, read {_ms(read[before['seq']])} ms)")
            before = e
    return out


def report_line(name: str, t: dict) -> str:
    return (f"{name}: {t['frames']} frames from clock {t['first_clock_ms']} ms, stop {t['stop']}; "
            f"{t['entries']} presses: sent {t['sent']}, skipped {t['skipped']}; largest examined "
            f"in one frame {t['max_examined']} (frame {t['max_examined_frame']}, clock "
            f"{t['max_examined_clock_ms']} ms); each press sent is listed below")


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Play a schedule through the kit agent's press scheduler offline.")
    parser.add_argument("schedule_json", help="a hydra_replay schedule JSON")
    parser.add_argument("--frames", help="a frame clock CSV a run wrote")
    parser.add_argument("--even-step-ms", type=float, help="an even clock step, in ms")
    parser.add_argument("--framerate", required=True,
                        help="the framerate settings.ini must hold")
    parser.add_argument("--multiplier", required=True,
                        help="the frame multiplier settings.ini must hold")
    parser.add_argument("--pad-path", required=True, choices=PAD_PATHS,
                        help="the Rewired read slot 53 asks the pads with, as the "
                             "run's pad read line says")
    parser.add_argument("--json", help="write every tally, with its seq lists, here")
    args = parser.parse_args(argv)
    if args.frames is None and args.even_step_ms is None:
        parser.error("give --frames, --even-step-ms or both")
    try:
        require_settings(args.framerate, args.multiplier)
    except (SettingsMismatch, game_files.SettingNotFound, OSError) as e:
        print(f"Refused: {e}")
        return 1
    return report(args.schedule_json, args.pad_path, frames=args.frames,
                  even_step_ms=args.even_step_ms, json_path=args.json)


def report(schedule_json: str, pad_path: str, *, frames: Optional[str] = None,
           even_step_ms: Optional[float] = None, json_path: Optional[str] = None,
           out=None) -> int:
    """Play `schedule_json` over each frame list given, print each list's
    tally, its presses and its named gems (named_lines) to `out` (stdout
    when None), and return 1 when any list named a gem, else 0."""
    out = sys.stdout if out is None else out
    play = play_message(schedule_json, pad_path)
    print(f"{os.path.basename(schedule_json)}: {len(play['entries'])} presses, cap "
          f"{play['cap_ms']} ms", file=out)
    lists = []
    if frames is not None:
        lists.append(("recorded", run_frames(play, csv_path=frames)))
    if even_step_ms is not None:
        lists.append(("even", run_frames(play, even_step_ms=even_step_ms)))
    tallies = {}
    any_named = False
    for key, t in lists:
        tallies[key] = t
        title = (f"recorded steps of {frames} (played again {t['loops']} times)"
                 if key == "recorded" else f"even {even_step_ms} ms steps")
        print(report_line(title, t), file=out)
        for line in press_lines(t):
            print(line, file=out)
        named = named_lines(t, play, schedule_json)
        print(f"{title}: {len(named)} gems named", file=out)
        for line in named:
            print(line, file=out)
        any_named = any_named or bool(named)
    if json_path is not None:
        with open(json_path, "w", encoding="utf-8") as f:
            json.dump(tallies, f, indent=1)
    return 1 if any_named else 0


if __name__ == "__main__":
    sys.exit(main())
