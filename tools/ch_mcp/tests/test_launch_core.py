"""Tests for agent/launch_core.ts, the launch agent's decision: both byte
checks pass before anything is written, the write is read back, the loader's
entry is hooked only after the write, and a difference writes nothing and
hooks nothing. The hold's cases (HoldTest) drive GameManager.Update's hook
and the release message on a made-up GameManager, since no real launch has
held a song yet.

No game and no Frida. Plain Node runs launch_core.ts (Node erases its type
annotations). Each case goes to a small driver on stdin, and the driver prints
what applyPatch returned and every call it made on the memory. The patch is
the real launch_patch.json, and the memory holds the bytes one real launch
read from the game, with the replies that launch sent as the expected
statuses. The tests skip, naming the reason, when `node` is not on PATH.
"""

from __future__ import annotations

import json
import os
import pathlib
import shutil
import subprocess
import sys
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import bot_run as B  # noqa: E402
from tools.ch_mcp import frida_attach as FA  # noqa: E402
from tools.ch_mcp.tests.test_bot_run import recorded_launch_replies  # noqa: E402

CORE = os.path.join(_REPO_ROOT, "tools", "ch_mcp", "agent", "launch_core.ts")
PATCH_FILE = B.LAUNCH_PATCH_FILE
NODE = shutil.which("node")
# One driver run is a fresh Node start; this is its stop.
NODE_CAP_S = 30

# The driver: reads one case from stdin, runs it against launch_core.ts and
# prints the result as JSON. Its memory maps an RVA's text to the bytes found
# there, and every case fills it with bytes a real run read from the game; a
# write replaces them.
DRIVER = """
import { readFileSync } from "node:fs";
const core = await import(%(core_url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
const out = {};
if (c.op === "apply") {
    const memory = new Map(Object.entries(c.memory));
    const calls = [];
    let hook = null;
    const io = {
        readBytes(rva, n) {
            calls.push(["read", rva, n]);
            return (memory.get(rva) ?? []).slice(0, n);
        },
        writeBytes(rva, bytes) {
            calls.push(["write", rva, bytes]);
            memory.set(rva, bytes);
        },
        hookEntry(rva, onEnter) {
            calls.push(["hook", rva]);
            hook = onEnter;
        },
        // The speed's memory: `slots` maps an RVA to the pointer stored
        // there, `words` maps "pointer+offset" to what is stored there, and
        // the setter stores into `set_result ?? value` at the object's value.
        readSlot(rva) {
            calls.push(["slot", rva]);
            return c.slots[rva] ?? "0";
        },
        readPointer(at, offset) {
            calls.push(["pointer", at, offset]);
            return c.words[`${at}+${offset}`] ?? "0";
        },
        readInt(at, offset) {
            calls.push(["int", at, offset]);
            return c.words[`${at}+${offset}`];
        },
        // The hold's memory: the byte or the double stored at
        // "pointer+offset" in `words`.
        readByte(at, offset) {
            calls.push(["byte", at, offset]);
            return c.words[`${at}+${offset}`] ?? 0;
        },
        readDouble(at, offset) {
            calls.push(["double", at, offset]);
            return c.words[`${at}+${offset}`] ?? 0;
        },
        hookSelfEntry(rva, onEnter) {
            calls.push(["hook self", rva]);
            selfHooks[rva] = onEnter;
        },
        // The pause toggle flips the GameManager's isPaused byte, as the
        // game's own does, unless the case says it does not take. It enters
        // no hook: the agent calls it from inside the Update hook's
        // callback, and Frida runs no listener for a call made there. The
        // menu's Resume clears isPaused on the GameManager the menu holds,
        // again unless the toggle does not take.
        // The setter stores into `set_result ?? value` at the object's value.
        call(fn, args) {
            calls.push(["call", fn.name, fn.rva, args]);
            const hold = c.patch.hold;
            if (fn.name === "pause_toggle") {
                const key = `${args[0]}+${hold.paused_offset}`;
                if (c.toggle_takes !== false) {
                    c.words[key] = c.words[key] ? 0 : 1;
                }
                return;
            }
            if (fn.name === "pause_menu_resume") {
                const gm = c.words[`${args[0]}+${hold.menu_game_manager_offset}`];
                if (c.toggle_takes !== false) {
                    c.words[`${gm}+${hold.paused_offset}`] = 0;
                }
                return;
            }
            c.words[`${args[0]}+${c.value_at}`] = c.set_result ?? args[1];
        },
    };
    const selfHooks = {};
    const update = (self) => selfHooks[c.patch.hold.update_rva](self);
    const speed = core.readSpeed(c.patch, c.song_speed);
    const hold = core.readHold(c.patch, c.hold);
    const status = core.applyPatch(core.readPatch(c.patch), io, c.module,
                                   () => c.now, speed, hold);
    for (let i = 0; i < (c.loader_runs ?? 0); i++) { hook(); }
    // Each step: ["loader"] runs the loader's hook, ["update"] enters
    // GameManager.Update with the case's GameManager, ["menu_update"]
    // enters PauseMenu.Update with the case's PauseMenu (["menu_update", p]
    // with the PauseMenu p), as Unity's frame loop does, ["release"] sends
    // the release message, and ["set", key, value] changes the game's
    // memory. After each, the calls made so far and the hold part are kept.
    out.steps = [];
    for (const step of (c.steps ?? [])) {
        let reply = null;
        if (step[0] === "loader") { hook(); }
        else if (step[0] === "update") { update(c.self); }
        else if (step[0] === "menu_update") {
            selfHooks[c.patch.hold.menu_update_rva](step[1] ?? c.menu);
        }
        else if (step[0] === "release") { reply = core.requestRelease(status); }
        else if (step[0] === "set") { c.words[step[1]] = step[2]; }
        out.steps.push({ reply, calls: calls.length,
                         hold: status.hold === undefined ? null : { ...status.hold } });
    }
    out.status = status;
    out.calls = calls;
} else if (c.op === "read_hold") {
    try { out.hold = core.readHold(c.patch, c.hold); }
    catch (e) { out.error = e.message; }
} else if (c.op === "release_unarmed") {
    out.reply = core.requestRelease(c.status ?? null);
} else if (c.op === "read_speed") {
    try { out.speed = core.readSpeed(c.patch, c.song_speed); }
    catch (e) { out.error = e.message; }
} else if (c.op === "read_patch") {
    try { out.patch = core.readPatch(c.patch); }
    catch (e) { out.error = e.message; }
} else if (c.op === "waiting") {
    out.status = core.waitingStatus();
}
process.stdout.write(JSON.stringify(out));
"""

# The real launch_patch.json, read by bot_run's own reader: the patch the
# launch agent gets in its arm message.
PATCH = B._read_patch(PATCH_FILE)
LOADER = PATCH["loader_rva"]
SITE = PATCH["patch_rva"]

# The replies of one real human launch: testdata/ch_runs/ls-d0-run1, copied
# from hydra-data\ch-mcp-runs\2026-10-31\ls-d0-run1 (test_bot_run reads it).
REPLIES = recorded_launch_replies()
RECORDED_WAITING = next(r for r in REPLIES
                        if r["state"] == "waiting" and "modules" not in r)
RECORDED_PATCHED = next(r for r in REPLIES
                        if r["state"] == "patched" and r["loader_runs"] == 0)
RECORDED_AFTER_LOADER = next(r for r in REPLIES
                             if r["state"] == "patched" and r["loader_runs"] == 1)


def hex_bytes(text: str) -> list[int]:
    """A byte string as the patch and the replies write it, read by
    bot_run's own reader."""
    return list(B._byte_values(text))


def recorded_memory(site: str | None = None) -> dict:
    """The game's memory as the real launch read it: the loader's entry and
    the patch site as the patched reply names them. `site` replaces the patch
    site's bytes with others the same run recorded."""
    return {LOADER: hex_bytes(RECORDED_PATCHED["entry_before"]),
            SITE: hex_bytes(site or RECORDED_PATCHED["before"])}


def run(case: dict) -> dict:
    driver = DRIVER % {"core_url": json.dumps(pathlib.Path(CORE).as_uri())}
    done = subprocess.run(
        [NODE, "--input-type=module", "-e", driver],
        input=json.dumps(case), capture_output=True, text=True,
        timeout=NODE_CAP_S, check=False)
    if done.returncode != 0:
        raise AssertionError(f"node exited {done.returncode}: {done.stderr}")
    return json.loads(done.stdout)


def apply(memory=None, **extra) -> dict:
    """applyPatch on the real patch, with the module and the clock the real
    launch's patched reply names."""
    case = {"op": "apply", "patch": PATCH, "module": RECORDED_PATCHED["module"],
            "now": RECORDED_PATCHED["patched_at_ms"],
            "memory": memory if memory is not None else recorded_memory()}
    case.update(extra)
    return run(case)


def kinds(calls: list) -> list[str]:
    return [c[0] for c in calls]


@unittest.skipIf(NODE is None, "node is not on PATH, so launch_core.ts cannot run")
class ApplyPatchTest(unittest.TestCase):
    def test_matching_bytes_write_once_then_hook(self):
        out = apply()
        # The status is the reply the real launch sent once it had patched.
        self.assertEqual(out["status"], RECORDED_PATCHED)
        site_len = len(hex_bytes(PATCH["expect"]))
        self.assertEqual(out["calls"], [
            ["read", LOADER, len(hex_bytes(PATCH["entry_expect"]))],
            ["read", SITE, site_len],
            ["write", SITE, hex_bytes(PATCH["write"])],
            ["read", SITE, site_len],
            ["hook", LOADER],
        ])

    def test_a_patch_site_already_written_writes_nothing_and_hooks_nothing(self):
        # The patch site as the same run's loader found it after the write: a
        # second arm on that game reads these bytes, not the expected ones.
        written = RECORDED_AFTER_LOADER["bytes_at_first_run"]
        out = apply(recorded_memory(site=written))
        status = out["status"]
        self.assertEqual(status["state"], "refused")
        self.assertEqual(kinds(out["calls"]), ["read", "read"])
        self.assertEqual(status["entry_before"], RECORDED_PATCHED["entry_before"])
        self.assertEqual(status["before"], written)
        self.assertIsNone(status["after"])
        self.assertIsNone(status["patched_at_ms"])
        for named in (SITE, written, PATCH["expect"]):
            self.assertIn(named, status["reason"])

    def test_no_status_carries_an_error_key(self):
        # frida_attach ends a run on a reply that its ends_run says ends it,
        # so no status (launch.ts replies with a copy of it) may be one, in
        # any state. Each also has the keys of the real launch's replies.
        cases = {
            "patched": apply()["status"],
            "refused site": apply(recorded_memory(
                site=RECORDED_AFTER_LOADER["bytes_at_first_run"]))["status"],
            "waiting": run({"op": "waiting"})["status"],
        }
        for what, status in cases.items():
            with self.subTest(case=what):
                self.assertIsNone(FA.ends_run(status))
                self.assertEqual(set(status), set(RECORDED_PATCHED))

    def test_the_loader_run_is_counted_and_reads_the_site(self):
        out = apply(loader_runs=1)
        # The status is the reply the real launch sent after the loader ran.
        self.assertEqual(out["status"], RECORDED_AFTER_LOADER)
        # The hook reads the patch site at the loader's run.
        self.assertEqual(out["calls"][-1],
                         ["read", SITE, len(hex_bytes(PATCH["expect"]))])
        self.assertEqual(kinds(out["calls"]),
                         ["read", "read", "write", "read", "hook", "read"])


SPEED = PATCH["song_speed"]
SETTER = next(c for c in PATCH["calls"] if c["name"] == "int_setting_set")
# Made-up pointers for the class, its statics and the song_speed object.
KLASS, STATICS, OBJECT = "0x1000", "0x2000", "0x3000"
# The speed the plan arms, inside the patch's own limits.
ARMED = SPEED["max"]


def speed_memory(min_=None, max_=None, before=None, null=None) -> dict:
    """The speed's part of an apply case: the setting found by the patch's
    own RVA and offsets, holding the patch's own limits unless told
    otherwise. `null` names the one pointer that reads as null: "slot",
    "statics" or "object"."""
    slots = {SPEED["typeinfo_rva"]: "0" if null == "slot" else KLASS}
    words = {
        f"{KLASS}+{SPEED['statics_offset']}": "0" if null == "statics" else STATICS,
        f"{STATICS}+{SPEED['object_offset']}": "0" if null == "object" else OBJECT,
        f"{OBJECT}+{SPEED['min_offset']}": SPEED["min"] if min_ is None else min_,
        f"{OBJECT}+{SPEED['max_offset']}": SPEED["max"] if max_ is None else max_,
        f"{OBJECT}+{SPEED['value_offset']}": SPEED["min"] if before is None else before,
    }
    return {"slots": slots, "words": words, "value_at": SPEED["value_offset"]}


def speed_calls(calls: list) -> list:
    """The calls after the patch site's read at the loader's first run."""
    first_run = [i for i, c in enumerate(calls) if c[0] == "hook"][0] + 2
    return calls[first_run:]


@unittest.skipIf(NODE is None, "node is not on PATH, so launch_core.ts cannot run")
class SpeedTest(unittest.TestCase):
    def test_the_speed_is_found_checked_set_once_and_read_back(self):
        out = apply(song_speed=ARMED, loader_runs=1, **speed_memory())
        self.assertEqual(speed_calls(out["calls"]), [
            ["slot", SPEED["typeinfo_rva"]],
            ["pointer", KLASS, SPEED["statics_offset"]],
            ["pointer", STATICS, SPEED["object_offset"]],
            ["int", OBJECT, SPEED["min_offset"]],
            ["int", OBJECT, SPEED["max_offset"]],
            ["int", OBJECT, SPEED["value_offset"]],
            ["call", SETTER["name"], SETTER["rva"], [OBJECT, ARMED, "0"]],
            ["int", OBJECT, SPEED["value_offset"]],
        ])
        status = out["status"]
        self.assertEqual(status["state"], "patched")
        self.assertEqual(status["speed"], {
            "value": ARMED, "state": "set", "object": OBJECT,
            "min": SPEED["min"], "max": SPEED["max"],
            "before": SPEED["min"], "after": ARMED})

    def test_no_speed_armed_reads_and_calls_nothing(self):
        out = apply(loader_runs=1, **speed_memory())
        self.assertEqual(kinds(out["calls"]),
                         ["read", "read", "write", "read", "hook", "read"])
        self.assertNotIn("speed", out["status"])

    def test_before_the_loader_runs_nothing_is_called(self):
        out = apply(song_speed=ARMED, **speed_memory())
        self.assertEqual(kinds(out["calls"]), ["read", "read", "write", "read", "hook"])
        self.assertEqual(out["status"]["speed"]["state"], "armed")

    def test_each_failure_point_refuses_with_no_call(self):
        cases = {
            "a null slot": (speed_memory(null="slot"), SPEED["typeinfo_rva"]),
            "null statics": (speed_memory(null="statics"), SPEED["statics_offset"]),
            "a null object": (speed_memory(null="object"), SPEED["object_offset"]),
            "another minimum": (speed_memory(min_=SPEED["min"] + 1), str(SPEED["min"] + 1)),
            "another maximum": (speed_memory(max_=SPEED["max"] - 1), str(SPEED["max"] - 1)),
        }
        for what, (memory, named) in cases.items():
            with self.subTest(case=what):
                out = apply(song_speed=ARMED, loader_runs=1, **memory)
                status = out["status"]
                self.assertEqual(status["state"], "refused")
                self.assertEqual(status["speed"]["state"], "refused")
                self.assertNotIn("call", kinds(out["calls"]))
                self.assertIn(named, status["reason"])

    def test_a_read_back_that_differs_refuses(self):
        out = apply(song_speed=ARMED, loader_runs=1, set_result=SPEED["min"],
                    **speed_memory())
        status = out["status"]
        self.assertEqual(kinds(out["calls"]).count("call"), 1)
        self.assertEqual(status["state"], "refused")
        self.assertEqual(status["speed"]["after"], SPEED["min"])
        self.assertIn(str(ARMED), status["reason"])

    def test_the_setter_is_called_on_the_first_run_only(self):
        out = apply(song_speed=ARMED, loader_runs=2, **speed_memory())
        self.assertEqual(kinds(out["calls"]).count("call"), 1)
        self.assertEqual(out["status"]["loader_runs"], 2)
        self.assertEqual(out["status"]["speed"]["state"], "set")

    def test_a_speed_outside_the_patch_limits_is_refused_at_the_arm(self):
        for value in (SPEED["min"] - 1, SPEED["max"] + 1, 1.5, "5000", True):
            with self.subTest(value=value):
                out = run({"op": "read_speed", "patch": PATCH, "song_speed": value})
                self.assertIn("song speed", out["error"])
        self.assertIsNone(run({"op": "read_speed", "patch": PATCH,
                               "song_speed": None})["speed"])

    def test_a_missing_speed_field_is_named(self):
        for key in ("typeinfo_rva", "statics_offset", "object_offset", "value_offset",
                    "min_offset", "max_offset", "min", "max"):
            with self.subTest(field=key):
                block = {k: v for k, v in SPEED.items() if k != key}
                out = run({"op": "read_speed", "patch": {**PATCH, "song_speed": block},
                           "song_speed": ARMED})
                self.assertIn(f'"{key}"', out["error"])
        out = run({"op": "read_speed", "patch": {**PATCH, "calls": []}, "song_speed": ARMED})
        self.assertIn(SETTER["name"], out["error"])


HOLD = PATCH["hold"]
TOGGLE = next(c for c in PATCH["calls"] if c["name"] == "pause_toggle")
RESUME = next(c for c in PATCH["calls"] if c["name"] == "pause_menu_resume")
# Made-up pointers for the GameManager, its clock object and its PauseMenu.
GM, CLOCK, MENU = "0x5000", "0x6000", "0x7000"
# The songTime the hold reads; any value, carried into the status.
SONG_TIME_S = 0.125
# The PauseMenu's fields the release reads.
MENU_FIELDS = ("menu_game_manager_offset", "settings_changed_offset", "resume_restarts_offset",
               "menu_fader_offset", "menu_persistent_fader_offset", "menu_song_details_offset")


def gm_key(offset_name: str) -> str:
    """The memory key of one of the hold block's GameManager fields, or of a
    PauseMenu field for a name in MENU_FIELDS."""
    owner = MENU if offset_name in MENU_FIELDS else GM
    return f"{owner}+{HOLD[offset_name]}"


def ready_words(**override) -> dict:
    """A GameManager ready to play its song: the ready flag set, a clock
    object, isPaused, isSongOver and RestartAfterPause clear, and a PauseMenu
    that holds it with both its flags clear. `override` maps an offset's name
    in the hold block to another value."""
    words = {gm_key("ready_offset"): 1, gm_key("clock_offset"): CLOCK,
             gm_key("paused_offset"): 0, gm_key("song_over_offset"): 0,
             gm_key("song_time_offset"): SONG_TIME_S,
             gm_key("restart_after_pause_offset"): 0,
             gm_key("menu_game_manager_offset"): GM,
             gm_key("settings_changed_offset"): 0, gm_key("resume_restarts_offset"): 0,
             gm_key("menu_fader_offset"): "0x7100",
             gm_key("menu_persistent_fader_offset"): "0x7200",
             gm_key("menu_song_details_offset"): "0x7300"}
    words.update({gm_key(k): v for k, v in override.items()})
    return words


def hold_apply(steps, words=None, loader_runs=1, **extra) -> dict:
    return apply(hold=True, self=GM, menu=MENU,
                 words=words if words is not None else ready_words(),
                 slots={}, loader_runs=loader_runs, steps=steps, **extra)


def toggle_calls(calls: list) -> list:
    return [c for c in calls if c[0] == "call" and c[1] == TOGGLE["name"]]


def resume_calls(calls: list) -> list:
    return [c for c in calls if c[0] == "call" and c[1] == RESUME["name"]]


@unittest.skipIf(NODE is None, "node is not on PATH, so launch_core.ts cannot run")
class HoldTest(unittest.TestCase):
    def test_the_update_hook_is_placed_only_when_a_hold_is_armed(self):
        held = hold_apply([])
        # Update's hook and the pause menu's go in after the loader's hook,
        # which comes after the write.
        hooks = [c for c in held["calls"] if c[0] in ("write", "hook", "hook self")]
        self.assertEqual([c[0] for c in hooks], ["write", "hook", "hook self", "hook self"])
        self.assertEqual(hooks[2:], [["hook self", HOLD["update_rva"]],
                                     ["hook self", HOLD["menu_update_rva"]]])
        self.assertEqual(held["status"]["hold"]["state"], "armed")
        plain = apply(loader_runs=1)
        self.assertNotIn("hook self", kinds(plain["calls"]))
        self.assertNotIn("hold", plain["status"])

    def test_the_first_ready_update_after_the_loader_holds_once(self):
        out = hold_apply([["update"], ["update"], ["update"]])
        first, second, third = out["steps"]
        self.assertEqual(first["hold"]["state"], "held")
        self.assertEqual(first["hold"]["held_at_update"], 1)
        self.assertEqual(first["hold"]["song_time_s"], SONG_TIME_S)
        # The toggle is called once, with the GameManager and two nulls,
        # and the later updates do not call it again.
        self.assertEqual(toggle_calls(out["calls"]),
                         [["call", TOGGLE["name"], TOGGLE["rva"], [GM, "0", "0"]]])
        self.assertEqual(second["hold"]["state"], "held")
        self.assertEqual(third["hold"]["state"], "held")
        self.assertEqual(third["hold"]["update_calls"], 3)
        # A hold is not the launch's state.
        self.assertEqual(out["status"]["state"], "patched")

    def test_no_hold_until_every_check_passes(self):
        cases = {
            "before the loader's first run": (ready_words(), 0, ["loader"]),
            "the ready flag clear": (ready_words(ready_offset=0),
                                     1, ["set", gm_key("ready_offset"), 1]),
            "a null clock object": (ready_words(clock_offset="0"),
                                    1, ["set", gm_key("clock_offset"), CLOCK]),
            "isPaused already set": (ready_words(paused_offset=1),
                                     1, ["set", gm_key("paused_offset"), 0]),
            "isSongOver set": (ready_words(song_over_offset=1),
                               1, ["set", gm_key("song_over_offset"), 0]),
        }
        for name, (words, loader_runs, fix) in cases.items():
            with self.subTest(case=name):
                out = hold_apply([["update"], ["update"], fix, ["update"]], words=words,
                                 loader_runs=loader_runs)
                waited = out["steps"][1]["hold"]
                self.assertEqual(waited["state"], "armed")
                self.assertEqual(waited["update_calls"], 2)
                held = out["steps"][3]["hold"]
                self.assertEqual(held["state"], "held")
                self.assertEqual(held["held_at_update"], 3)
                self.assertEqual(len(toggle_calls(out["calls"])), 1)

    def test_a_toggle_that_leaves_ispaused_clear_refuses_the_hold_not_the_launch(self):
        out = hold_apply([["update"], ["update"], ["release"]], toggle_takes=False)
        hold = out["status"]["hold"]
        self.assertEqual(hold["state"], "refused")
        self.assertIn(HOLD["paused_offset"], hold["reason"])
        self.assertIsNone(hold["held_at_update"])
        self.assertEqual(out["status"]["state"], "patched")
        self.assertIsNone(out["status"]["reason"])
        # No call after the refusal, and the release is refused.
        self.assertEqual(len(toggle_calls(out["calls"])), 1)
        reply = out["steps"][2]["reply"]
        self.assertFalse(reply["released"])
        self.assertIn("refused", reply["reason"])

    def test_a_hold_whose_memory_cannot_be_read_is_refused_without_refusing_the_launch(self):
        # A game memory with nothing readable in it: each read throws, as a
        # read of a bad address does.
        broken = apply(hold=True, self=GM, words=None, slots={}, loader_runs=1,
                       steps=[["update"]])
        self.assertEqual(broken["status"]["hold"]["state"], "refused")
        self.assertTrue(broken["status"]["hold"]["reason"])
        self.assertEqual(broken["status"]["state"], "patched")
        self.assertEqual(toggle_calls(broken["calls"]), [])

    def test_the_release_is_acted_on_by_the_next_update_and_never_by_the_message(self):
        out = hold_apply([["update"], ["menu_update"], ["release"], ["update"], ["update"],
                          ["update"]])
        held, caught, asked, releasing, released, after = out["steps"]
        self.assertEqual(held["hold"]["state"], "held")
        # The message only records the request: no call, no read.
        self.assertEqual(asked["calls"], caught["calls"])
        self.assertEqual(asked["reply"]["released"], True)
        self.assertTrue(asked["reply"]["hold"]["release_asked"])
        self.assertEqual(asked["hold"]["state"], "held")
        # The next update calls the pause menu's Resume once, on the menu
        # caught from its Update while held and a null, and never the toggle
        # again.
        self.assertEqual(releasing["hold"]["state"], "releasing")
        self.assertEqual(resume_calls(out["calls"]),
                         [["call", RESUME["name"], RESUME["rva"], [MENU, "0"]]])
        self.assertEqual(len(toggle_calls(out["calls"])), 1)
        # The update after reads isPaused clear: released, on that update.
        self.assertEqual(released["hold"]["state"], "released")
        self.assertEqual(released["hold"]["released_at_update"], 3)
        self.assertEqual(after["calls"], released["calls"])
        self.assertEqual(out["status"]["hold"]["update_calls"], 4)

    def test_a_release_on_a_song_already_unpaused_calls_nothing(self):
        out = hold_apply([["update"], ["release"], ["set", gm_key("paused_offset"), 0],
                          ["update"]])
        hold = out["status"]["hold"]
        self.assertEqual(hold["state"], "refused")
        self.assertIn("already reads clear", hold["reason"])
        self.assertEqual(len(toggle_calls(out["calls"])), 1)
        self.assertEqual(resume_calls(out["calls"]), [])

    def test_the_menu_is_caught_from_its_update_only_while_held_and_for_this_gamemanager(self):
        # A PauseMenu of another GameManager, and a second PauseMenu of this
        # one that comes after the first was caught.
        other_menu, later_menu = "0x7400", "0x7500"
        words = ready_words()
        words[f"{other_menu}+{HOLD['menu_game_manager_offset']}"] = "0x8000"
        words[f"{later_menu}+{HOLD['menu_game_manager_offset']}"] = GM
        out = hold_apply([["menu_update", later_menu], ["update"], ["menu_update", other_menu],
                          ["menu_update"], ["menu_update", later_menu], ["release"],
                          ["update"], ["update"]], words=words)
        self.assertEqual(out["steps"][1]["hold"]["state"], "held")
        # The Resume runs on the first menu of this GameManager seen while
        # held: not the one seen before the hold, not the other
        # GameManager's, not the one after it.
        self.assertEqual(resume_calls(out["calls"]),
                         [["call", RESUME["name"], RESUME["rva"], [MENU, "0"]]])
        self.assertEqual(out["status"]["hold"]["state"], "released")

    def test_a_menu_update_before_the_hold_is_not_caught(self):
        out = hold_apply([["menu_update"], ["menu_update"], ["update"], ["release"],
                          ["update"]])
        self.assertEqual(out["steps"][1]["hold"]["state"], "armed")
        self.assertEqual(out["steps"][2]["hold"]["state"], "held")
        hold = out["status"]["hold"]
        self.assertEqual(hold["state"], "refused")
        self.assertIn("no PauseMenu was caught", hold["reason"])
        self.assertIn(HOLD["menu_update_rva"], hold["reason"])
        self.assertEqual(resume_calls(out["calls"]), [])
        self.assertEqual(len(toggle_calls(out["calls"])), 1)

    def test_the_release_is_refused_when_no_menu_update_came(self):
        # The toggle enters no hook, as in the game, so with no
        # PauseMenu.Update after the hold there is no menu to resume.
        out = hold_apply([["update"], ["update"], ["release"], ["update"]])
        hold = out["status"]["hold"]
        self.assertEqual(hold["state"], "refused")
        self.assertIn("no PauseMenu was caught", hold["reason"])
        self.assertIn(HOLD["menu_update_rva"], hold["reason"])
        self.assertIn("nothing was called", hold["reason"])
        self.assertEqual(resume_calls(out["calls"]), [])
        self.assertEqual(len(toggle_calls(out["calls"])), 1)

    def test_each_reason_the_resume_would_not_resume_refuses_with_no_call(self):
        # Each read the release makes before the menu's Resume, set so that
        # Resume would open a confirmation, restart the song or run on
        # another GameManager's menu.
        cases = {
            "settings were changed": "settings_changed_offset",
            "the GameManager restarts after the pause": "restart_after_pause_offset",
            "the menu's restart flag": "resume_restarts_offset",
            "the menu holds another GameManager": "menu_game_manager_offset",
            "the menu's fader is null": "menu_fader_offset",
            "the menu's persistent fader is null": "menu_persistent_fader_offset",
            "the menu's song details are null": "menu_song_details_offset",
        }
        nulls = ("menu_fader_offset", "menu_persistent_fader_offset", "menu_song_details_offset")
        other_gm = "0x8000"
        for what, name in cases.items():
            with self.subTest(case=what):
                value = (other_gm if name == "menu_game_manager_offset"
                         else "0" if name in nulls else 1)
                out = hold_apply([["update"], ["menu_update"], ["set", gm_key(name), value],
                                  ["release"], ["update"], ["update"]])
                hold = out["status"]["hold"]
                self.assertEqual(hold["state"], "refused")
                self.assertIn(HOLD[name], hold["reason"])
                self.assertIn("nothing was called", hold["reason"])
                self.assertIsNone(hold["released_at_update"])
                self.assertEqual(resume_calls(out["calls"]), [])
                self.assertEqual(len(toggle_calls(out["calls"])), 1)

    def test_a_release_on_an_armed_hold_cancels_it_and_a_later_ready_song_is_not_held(self):
        # The song is not ready at the first Update; the release comes; the
        # song then becomes ready, and no toggle is ever called.
        ready = hold_apply([["update"], ["release"], ["set", gm_key("ready_offset"), 1],
                            ["update"], ["update"]], words=ready_words(ready_offset=0))
        asked = ready["steps"][1]
        self.assertTrue(asked["reply"]["released"])
        self.assertTrue(asked["reply"]["cancelled"])
        self.assertEqual(asked["hold"]["state"], "cancelled")
        self.assertEqual(asked["calls"], ready["steps"][0]["calls"])
        self.assertEqual(ready["status"]["hold"]["state"], "cancelled")
        self.assertEqual(toggle_calls(ready["calls"]), [])
        self.assertEqual(ready["status"]["hold"]["update_calls"], 3)
        self.assertIsNone(ready["status"]["hold"]["held_at_update"])

    def test_a_release_with_no_hold_held_or_armed_is_refused(self):
        refused = hold_apply([["update"], ["update"], ["release"]], toggle_takes=False)
        reply = refused["steps"][2]["reply"]
        self.assertFalse(reply["released"])
        self.assertIn("refused", reply["reason"])
        self.assertFalse(refused["status"]["hold"]["release_asked"])
        for status in (None, run({"op": "waiting"})["status"]):
            with self.subTest(status=status):
                reply = run({"op": "release_unarmed", "status": status})["reply"]
                self.assertEqual(reply, {"released": False, "reason": "no hold was armed"})

    def test_read_hold_takes_true_or_nothing_and_names_a_missing_field(self):
        for armed in (False, None):
            with self.subTest(armed=armed):
                self.assertIsNone(run({"op": "read_hold", "patch": PATCH, "hold": armed})["hold"])
        self.assertIsNone(run({"op": "read_hold", "patch": PATCH})["hold"])
        plan = run({"op": "read_hold", "patch": PATCH, "hold": True})["hold"]
        self.assertEqual(plan["toggle"]["name"], TOGGLE["name"])
        self.assertEqual(plan["update_rva"], HOLD["update_rva"])
        for armed in ("yes", 1):
            with self.subTest(armed=armed):
                out = run({"op": "read_hold", "patch": PATCH, "hold": armed})
                self.assertIn('"hold"', out["error"])
        no_block = {k: v for k, v in PATCH.items() if k != "hold"}
        self.assertIn('"hold" object',
                      run({"op": "read_hold", "patch": no_block, "hold": True})["error"])
        for key in ("update_rva", "ready_offset", "clock_offset", "paused_offset",
                    "song_over_offset", "song_time_offset", "menu_update_rva",
                    "menu_game_manager_offset", "settings_changed_offset",
                    "restart_after_pause_offset", "resume_restarts_offset", "menu_fader_offset",
                    "menu_persistent_fader_offset", "menu_song_details_offset"):
            with self.subTest(field=key):
                block = {k: v for k, v in HOLD.items() if k != key}
                out = run({"op": "read_hold", "patch": {**PATCH, "hold": block}, "hold": True})
                self.assertIn(f'"{key}"', out["error"])

    def test_read_hold_refuses_a_toggle_that_is_missing_or_takes_other_args(self):
        others = [c for c in PATCH["calls"] if c["name"] != TOGGLE["name"]]
        out = run({"op": "read_hold", "patch": {**PATCH, "calls": others}, "hold": True})
        self.assertIn(TOGGLE["name"], out["error"])
        wrong = {**TOGGLE, "args": ["pointer", "int", "pointer"]}
        out = run({"op": "read_hold", "patch": {**PATCH, "calls": [*others, wrong]},
                   "hold": True})
        self.assertIn("three", out["error"])

    def test_read_hold_refuses_a_resume_that_is_missing_or_takes_other_args(self):
        others = [c for c in PATCH["calls"] if c["name"] != RESUME["name"]]
        out = run({"op": "read_hold", "patch": {**PATCH, "calls": others}, "hold": True})
        self.assertIn(RESUME["name"], out["error"])
        wrong = {**RESUME, "args": ["pointer"]}
        out = run({"op": "read_hold", "patch": {**PATCH, "calls": [*others, wrong]},
                   "hold": True})
        self.assertIn("two", out["error"])
        self.assertIn(RESUME["name"], out["error"])


@unittest.skipIf(NODE is None, "node is not on PATH, so launch_core.ts cannot run")
class StatusAndPatchTest(unittest.TestCase):
    def test_the_status_before_the_module_appears_is_waiting(self):
        # The waiting status the real launch replied with before the module
        # appeared.
        self.assertEqual(run({"op": "waiting"})["status"], RECORDED_WAITING)

    def test_a_missing_field_is_named(self):
        # The fields are the ones readPatch itself returns from the real file.
        fields = list(run({"op": "read_patch", "patch": PATCH})["patch"])
        self.assertTrue(fields)
        for key in fields:
            with self.subTest(field=key):
                patch = {k: v for k, v in PATCH.items() if k != key}
                out = run({"op": "read_patch", "patch": patch})
                self.assertIn(f'"{key}"', out["error"])

    def test_malformed_values_are_refused(self):
        for key, value in (("loader_rva", "3968D0"), ("patch_rva", "0xZZ"),
                           ("expect", "BA 1 00"), ("write", "BA,00")):
            with self.subTest(field=key):
                out = run({"op": "read_patch", "patch": {**PATCH, key: value}})
                self.assertIn(f'"{key}"', out["error"])

    def test_a_write_of_another_length_is_refused(self):
        out = run({"op": "read_patch",
                   "patch": {**PATCH, "write": "BA 00 00 00"}})
        self.assertIn('"write"', out["error"])
        self.assertIn('"expect"', out["error"])

    def test_no_patch_object_is_refused(self):
        out = run({"op": "read_patch", "patch": None})
        self.assertIn('"patch"', out["error"])

    def test_the_data_file_reads_as_a_patch(self):
        with open(PATCH_FILE, encoding="utf-8") as fh:
            data = json.load(fh)
        out = run({"op": "read_patch", "patch": data})
        self.assertNotIn("error", out)
        self.assertIn(data["launch"], B.LAUNCH_FORMS)


if __name__ == "__main__":
    unittest.main()
