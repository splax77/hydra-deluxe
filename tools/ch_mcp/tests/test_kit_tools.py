"""Tests for kit_tools, the virtual drum kit's tools.

No game and no Frida: the fake frida module and its scripted replies come
from test_frida_attach, the game side and the Frida tools are fakes with the
methods KitTools calls, and the clock is a fake that sleeping moves.
"""

from __future__ import annotations

import csv
import functools
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_mcp import build_stamp as BS  # noqa: E402
from tools.ch_mcp import frida_attach as FA  # noqa: E402
from tools.ch_mcp import frida_tools as FT  # noqa: E402
from tools.ch_mcp import game_files as G  # noqa: E402
from tools.ch_mcp import kit_tools as K  # noqa: E402
from tools.ch_probe.constants import ms_to_s, s_to_ms  # noqa: E402
from tools.ch_mcp.tests.test_frida_attach import (  # noqa: E402
    FakeFrida, ReplySession, instant_wait, recorded)
from tools.ch_mcp import menu_tools as MT  # noqa: E402
from tools.ch_mcp.tests.test_build_stamp import make_built_agent  # noqa: E402
from tools.ch_probe.experiments import overlay_logs, play_chart  # noqa: E402
from tools.ch_probe.input_driver import Lane  # noqa: E402
from tools.ch_probe.tests import fakes  # noqa: E402
from tools.ch_probe.tests.test_play_chart import _FakeSongClock, _FakeTime  # noqa: E402

BACKUP_LINE = "backup folder: X (taken now)"

# What kit.ts's status sends, by the field names it reads.
STATUS = {"frame": 1000, "focused": False, "switch_now": True, "keyboard_now": True,
          "mouse_now": True, "setup_recorded": False,
          "kit_tag": "hydra-kit", "kit_exists": False, "kit_id": None,
          "players": [{"id": 0, "name": "Player1", "has_keyboard": True, "has_mouse": False}]}

# The kit is built from the game's MIDI Drums definition (definition 1), so
# its kick is element 7, Start and Select are elements 18 and 19, and every
# element is an axis pressed with a number, never True; the tests that once
# named the kick as button element 22 use these numbers now
# (docs/superpowers/plans/2026-11-08-kick-axis-bind.md, task T1).
#
# The ten bindings of the game's map 2 for definition 1, as level1 ships
# them (row P9 of that plan), every one an axis binding.
BINDINGS = [
    {"element_id": 0, "element_name": "Snare", "action_id": 1, "action_name": "Red"},
    {"element_id": 1, "element_name": "Tom1", "action_id": 2, "action_name": "Yellow"},
    {"element_id": 2, "element_name": "Tom2", "action_id": 3, "action_name": "Blue"},
    {"element_id": 3, "element_name": "Tom3", "action_id": 0, "action_name": "Green"},
    {"element_id": 4, "element_name": "Cymbal1", "action_id": 37, "action_name": "YellowCymbal"},
    {"element_id": 5, "element_name": "Cymbal2", "action_id": 38, "action_name": "BlueCymbal"},
    {"element_id": 6, "element_name": "Cymbal3", "action_id": 39, "action_name": "GreenCymbal"},
    {"element_id": 7, "element_name": "Kick", "action_id": 4, "action_name": "Orange"},
    {"element_id": 18, "element_name": "StartPad", "action_id": 16, "action_name": "Start"},
    {"element_id": 19, "element_name": "SelectPad", "action_id": 6, "action_name": "Select"},
]
BINDINGS = [{**b, "element_type": 0} for b in BINDINGS]

# The six placeholder tags, as the setup and teardown messages carry them.
PLACEHOLDER_TAGS = [f"hydra-placeholder-{i}" for i in range(6)]
TEARDOWN_MESSAGE = {"type": "teardown", "tag": "hydra-kit",
                    "placeholder_tags": PLACEHOLDER_TAGS}


def setup_reply(bindings=BINDINGS, kit_id=6):
    return {
        "first_setup": True, "switch_was": True, "switch_now": False,
        "keyboard_was": True, "keyboard_now": False, "mouse_was": True, "mouse_now": False,
        "players_was": [
            {"id": 9999999, "name": "System", "has_keyboard": True, "has_mouse": True},
            {"id": 0, "name": "Player1", "has_keyboard": True, "has_mouse": False}],
        "players_now": [
            {"id": 9999999, "name": "System", "has_keyboard": False, "has_mouse": False},
            {"id": 0, "name": "Player1", "has_keyboard": False, "has_mouse": False}],
        "placeholders": [{"id": i, "tag": tag} for i, tag in enumerate(PLACEHOLDER_TAGS)],
        "placeholders_created": 6,
        "kit": {"id": kit_id, "tag": "hydra-kit", "created": True, "player": "Player1"},
        "maps": [{"category_id": 1, "layout_id": 2, "enabled": True, "bindings": list(bindings)}],
    }


# A setup error reply carrying a native fault, in the shape kit.ts's faultOf
# sends: hex as bare digits, registers in no particular order.
SETUP_FAULT = {
    "error": "setup failed: Error: access violation accessing 0x58",
    "fault": {
        "type": "access-violation", "address": "7ffb21f557f2",
        "module": "GameAssembly.dll", "offset": "1f557f2",
        "operation": "read", "memory_address": "58",
        "registers": {"pc": "7ffb21f557f2", "sp": "aff0", "rip": "7ffb21f557f2",
                      "rsp": "aff0", "rax": "0", "rcx": "18", "rdx": "2", "rbx": "1c2a0",
                      "rbp": "0", "rsi": "0", "rdi": "0", "r8": "0", "r9": "0", "r10": "0",
                      "r11": "0", "r12": "0", "r13": "0", "r14": "0", "r15": "0"},
        "stack": ["Error: access violation accessing 0x58", "    at invokeRaw (method.ts:234)",
                  "    at setup (kit.ts:308)"],
    },
}

# Press replies in kit.ts's shape (tools.ch_probe.tests.fakes.kit_reply):
# one group, and a split press's two.
PRESS_REPLY = fakes.kit_reply([(1200, 1202, fakes.KIT_EPOCH_MS + 5000,
                                fakes.KIT_EPOCH_MS + 5013)])
SPLIT_PRESS_REPLY = fakes.kit_reply([(1200, 1202, fakes.KIT_EPOCH_MS + 5000,
                                      fakes.KIT_EPOCH_MS + 5013),
                                     (1203, 1205, fakes.KIT_EPOCH_MS + 5008,
                                      fakes.KIT_EPOCH_MS + 5021)])

TEARDOWN_OK = {"checks": [
    {"what": "elements cleared", "ok": True, "detail": "2 cleared"},
    {"what": "kit gone", "ok": True, "detail": "no controller tagged hydra-kit"},
    {"what": "keyboard", "ok": True, "detail": "Keyboard.enabled true (was true)"},
    {"what": "mouse", "ok": True, "detail": "Mouse.enabled true (was true)"},
    {"what": "switch", "ok": True, "detail": "ignoreInputWhenAppNotInFocus true (was true)"},
], "all_ok": True}

TEARDOWN_MISMATCH = {"checks": [
    {"what": "kit gone", "ok": True, "detail": "no controller tagged hydra-kit"},
    {"what": "player 0 flags", "ok": False,
     "detail": "Player1: keyboard false (was true), mouse false (was false)"},
    {"what": "keyboard", "ok": False, "detail": "Keyboard.enabled false (was true)"},
    {"what": "mouse", "ok": True, "detail": "Mouse.enabled true (was true)"},
], "all_ok": False}

# Only the mouse check fails: each device is its own step.
TEARDOWN_MOUSE_MISMATCH = {"checks": [
    {"what": "keyboard", "ok": True, "detail": "Keyboard.enabled true (was true)"},
    {"what": "mouse", "ok": False, "detail": "Mouse.enabled false (was true)"},
    {"what": "switch", "ok": True, "detail": "ignoreInputWhenAppNotInFocus true (was true)"},
], "all_ok": False}


def recorded_replies(run, name):
    """The replies kit.ts sent in a real run, as ReplySession hands them
    back: each message's payload, in the log's order."""
    return [m["payload"] for m in recorded(run, name)]


# kit.ts's status, setup and teardown replies from a real run on the MIDI
# Drums definition, the kit handed to System (lines 1, 2 and 4 of
# hydra-data/ch-mcp-runs/2026-11-12/ls-g1-run1/kit-1.jsonl).
LS_G1_STATUS, LS_G1_SETUP, LS_G1_TEARDOWN = recorded_replies(
    "ls-g1-run1", "kit-1-setup-teardown.jsonl")
# kit.ts's status and setup replies from a real run whose kit got id 6 and
# the drum map, but from the SLInputDrums definition, so Start, Select and
# the kick are other elements, bound as buttons (lines 1 and 2 of
# hydra-data/ch-mcp-runs/2026-11-07/ls-e-run1/kit-1.jsonl).
LS_E_STATUS, LS_E_SETUP = recorded_replies("ls-e-run1", "kit-1-setup.jsonl")
# kit.ts's setup reply from a real run whose kit came from the SLInputDrums
# definition, so the kick, Start and Select are elements 22, 20 and 21, bound
# as buttons (line 2 of hydra-data/ch-mcp-runs/2026-11-06/ls-d2b-run1/kit-2.jsonl).
_, LS_D2B_SETUP = recorded_replies("2026-11-06-ls-d2b-run1", "kit-2.jsonl")
# kit.ts's status and setup replies from a real run that gave the kit to
# System and read back no map at all, "maps": [] (lines 1 and 2 of
# hydra-data/ch-mcp-runs/2026-10-31/ls-d1-run1/kit-1.jsonl).
LS_D1_STATUS, LS_D1_SETUP = recorded_replies("ls-d1-run1", "kit-1-setup.jsonl")


def bindings_by_element(reply):
    """A setup reply's bindings in its enabled maps, by element id."""
    return {b["element_id"]: b for m in reply["maps"] if m["enabled"] for b in m["bindings"]}


# The game's velocity gate, disassembled (the listing kit_tools.KIT_REQUIRED_ID
# is read from).
VELOCITY_GATE_ASM = os.path.join(_REPO_ROOT, "docs", "clone-hero", "code", "6142",
                                 "lane_velocity_337E10.asm")


class FakeGame:
    """The game_tools.GameTools methods KitTools calls."""

    def __init__(self, events, folder):
        self.events = events
        self.folder = folder
        self.hooks = []
        self.kit_source = None
        self.play = None
        self.fg = "foreground went to the game 0 times so far"

    def add_stop_hook(self, hook):
        self.hooks.append(hook)

    def ensure_backup(self):
        self.events.append("backup")
        return BACKUP_LINE

    def session_dir(self):
        return self.folder

    def play_snapshot(self):
        return self.play

    def foreground_line(self):
        return self.fg


class FakeFridaTools:
    def __init__(self, attached=True):
        self.attached = attached

    def is_attached(self):
        return self.attached


class RecordingFrida(FakeFrida):
    def __init__(self, session, events):
        super().__init__(session)
        self.events = events

    def attach(self, name):
        self.events.append("attach")
        return super().attach(name)


class FakeClock:
    def __init__(self):
        self.t = 0.0

    def now(self):
        return self.t

    def sleep(self, s):
        self.t += s


def kit_press_of(tools):
    """The module's kit_press on `tools`' kit agent, or None while the kit
    is not set up: what the stall harness presses through, built the way it
    builds it, on the tools' request lock."""
    with tools._lock:
        agent = tools._ready_agent()
        return None if agent is None else K.kit_press(agent, request_lock=tools._request_lock)


class Rig(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = tmp.name
        self.agent_dir = os.path.join(self.tmp, "agent")
        make_built_agent(self.agent_dir, K.KIT_AGENT_NAME)
        self.events = []
        self.clock = FakeClock()

    # The engine clock address the frame probe tests' finder hands back.
    CLOCK_ADDR = 0x2_0000_1100

    def find_clock(self):
        self.events.append("find clock")
        return self.CLOCK_ADDR

    # The engine score address the read probe tests' finder hands back.
    SCORE_ADDR = 0x2_0000_1094

    def find_addresses(self):
        self.events.append("find addresses")
        return self.CLOCK_ADDR, self.SCORE_ADDR

    def tools(self, replies=(), attached=True, setting="0", documents_dir=None,
              real_frida_tools=False):
        """KitTools on the rig. `documents_dir` reads pause_on_focus_lost from
        the settings.ini in that folder through the real reader; without it
        `setting` is the value read. `real_frida_tools` hands it the
        server's real FridaTools, which nothing has attached."""
        self.game = FakeGame(self.events, self.tmp)
        self.session = ReplySession(list(replies))
        self.frida = RecordingFrida(self.session, self.events)

        def read_settings():
            if isinstance(setting, Exception):
                raise setting
            return setting

        if documents_dir is not None:
            read_settings = functools.partial(K.read_pause_setting, documents_dir)
        lock = threading.RLock()
        frida_tools = (FT.FridaTools(self.game, lock) if real_frida_tools
                       else FakeFridaTools(attached))
        tools = K.KitTools(self.game, frida_tools, lock,
                           agent_dir=self.agent_dir, frida_mod=self.frida,
                           wait=instant_wait, now=self.clock.now, sleep=self.clock.sleep,
                           read_settings=read_settings, find_clock=self.find_clock,
                           find_addresses=self.find_addresses)
        # Detach before the temp folder goes, so Windows can delete the log.
        self.addCleanup(lambda: tools._agent is not None and tools._agent.detach())
        self.game.kit_source = lambda: kit_press_of(tools)
        return tools

    def posted(self):
        return [{k: v for k, v in m.items() if k != "id"} for m in self.session.script.posted]

    def set_up(self, more=()):
        tools = self.tools([STATUS, setup_reply(), *more])
        reply = tools.ch_kit_setup()
        self.assertIn("bindings: all 10 match KIT_BINDINGS", reply)
        return tools


class ConstantsTest(unittest.TestCase):
    def test_the_drum_maps_ids_are_the_ones_the_game_loaded_in_every_real_run(self):
        # Each recorded setup reply that holds a map, from runs on two kit
        # definitions, has its one enabled map at the ids the kit asks for,
        # and map_problems passes it.
        for reply in (LS_G1_SETUP, LS_E_SETUP, LS_D2B_SETUP):
            enabled = [(m["category_id"], m["layout_id"]) for m in reply["maps"]
                       if m["enabled"]]
            self.assertEqual(enabled, [(K.KIT_MAP_CATEGORY_ID, K.KIT_MAP_LAYOUT_ID)])
            self.assertEqual(K.map_problems(reply["maps"]), [])

    def test_the_games_reply_to_the_setup_message_holds_what_it_names(self):
        # The real run's setup reply is the game's answer to the message
        # setup_message builds for the player that run named: the agent
        # loaded the map, made the placeholders and tagged the kit from it.
        reply = LS_G1_SETUP
        message = K.setup_message(reply["kit"]["player"])
        self.assertEqual(K.map_problems(reply["maps"]), [])
        self.assertEqual([(m["category_id"], m["layout_id"]) for m in reply["maps"]
                          if m["enabled"]],
                         [(message["category_id"], message["layout_id"])])
        self.assertEqual([p["tag"] for p in reply["placeholders"]],
                         message["placeholder_tags"])
        self.assertEqual((reply["kit"]["tag"], reply["kit"]["player"]),
                         (message["tag"], message["player"]))

    def test_every_element_is_bound_as_an_axis_by_the_games_drum_map(self):
        # The map the game gave a kit built from KIT_DEFINITION_ID in a real
        # run binds every element in KIT_ELEMENTS, by the same name, as an
        # axis, to the action KIT_BINDINGS names, and binds nothing else.
        real = bindings_by_element(LS_G1_SETUP)
        self.assertEqual(set(real), {e.id for e in K.KIT_ELEMENTS.values()})
        self.assertEqual(set(real), set(K.KIT_BINDINGS))
        for name, element in K.KIT_ELEMENTS.items():
            binding = real[element.id]
            self.assertEqual(binding["element_name"], element.name, name)
            self.assertEqual(binding["element_type"], K.ELEMENT_TYPE_AXIS, name)
            self.assertEqual(binding["action_id"], K.KIT_BINDINGS[element.id][0], name)
        self.assertEqual(K.binding_problems(LS_G1_SETUP["maps"]), [])
        # A real map from another definition binds Start, Select and the kick
        # as buttons on other elements; the check names each of them.
        buttons = {i for i, b in bindings_by_element(LS_E_SETUP).items()
                   if b["element_type"] == K.ELEMENT_TYPE_BUTTON}
        self.assertTrue(buttons)
        problems = K.binding_problems(LS_E_SETUP["maps"])
        for element_id in buttons:
            self.assertTrue(any(p.startswith(f"element {element_id}:") for p in problems),
                            (element_id, problems))

    def test_the_kit_holds_the_id_the_games_velocity_gate_passes(self):
        # The id is the immediate the gate moves into r8d, the id argument,
        # just before its call to ContainsController.
        with open(VELOCITY_GATE_ASM, encoding="utf-8") as f:
            listing = f.read().splitlines()
        call = next(i for i, line in enumerate(listing) if "$$ContainsController" in line)
        literal = re.search(r"mov\s+r8d, (\w+)\s*$", listing[call - 1])
        self.assertIsNotNone(literal, listing[call - 1])
        self.assertEqual(int(literal.group(1), 0), K.KIT_REQUIRED_ID)
        # In a real run the placeholders used up every id below it, so the
        # kit got it.
        reply = LS_G1_SETUP
        self.assertEqual([p["id"] for p in reply["placeholders"]],
                         list(range(K.KIT_PLACEHOLDERS)))
        self.assertEqual(reply["placeholders_created"], len(K.placeholder_tags()))
        self.assertEqual(reply["kit"]["id"], K.KIT_REQUIRED_ID)
        self.assertIsNone(K.kit_id_problem(reply))

    def test_no_placeholder_tag_equals_or_starts_with_the_kits_tag(self):
        tags = K.placeholder_tags()
        self.assertEqual(len(set(tags)), K.KIT_PLACEHOLDERS)
        for tag in tags:
            self.assertFalse(tag.startswith(K.KIT_TAG), tag)

    def test_every_auto_player_lane_presses_the_element_the_game_binds_to_it(self):
        # Each lane gets its own element, and in the game's real drum map
        # that element fires the lane's action (the pads and cymbals) or is
        # the game's own Kick element.
        real = bindings_by_element(LS_G1_SETUP)
        self.assertEqual(len({K.lane_element(lane).id for lane in Lane}), len(Lane))
        for lane in Lane:
            binding = real[K.lane_element(lane).id]
            word = lane.name.lower().replace("_", "")
            if lane is Lane.KICK:
                self.assertEqual(binding["element_name"].lower(), word, binding)
            else:
                self.assertTrue(binding["action_name"].lower().endswith(word), (lane, binding))

    def test_items_take_the_kit_prefix_and_refuse_unknown_names(self):
        # The real step file's kit items each parse to their own element.
        items = [i for s in MT.load_steps()["steps"] for i in s["items"]
                 if i.startswith(K.KIT_PREFIX)]
        self.assertTrue(items)
        for item in items:
            self.assertEqual(K.parse_items(item), [item[len(K.KIT_PREFIX):]])
        self.assertEqual(K.parse_items("kit:start, Green,kick,green"), ["start", "green", "kick"])
        with self.assertRaises(K.KitRefused) as cm:
            K.parse_items("purple")
        refusal = str(cm.exception)
        self.assertIn('"purple"', refusal)
        self.assertTrue(refusal.endswith(K.item_names()), refusal)
        with self.assertRaises(K.KitRefused):
            K.parse_items(" , ")


class SetupTest(Rig):
    def test_refused_without_ch_attach(self):
        # The server's real FridaTools, with nothing attached.
        tools = self.tools(real_frida_tools=True)
        self.assertEqual(tools.ch_kit_setup(), FT.NOT_ATTACHED)
        self.assertEqual(self.events, [])

    # The settings.ini a real run backed up before its launch, which reads
    # pause_on_focus_lost = 1 (copied from
    # hydra-data/ch-mcp-runs/2026-11-12/ls-g1-run1/backup-20261112-182956).
    REAL_SETTINGS = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "ls-g1-run1",
                                 "backup-20261112-182956", G.SETTINGS)

    def documents_with(self, drop_setting_line=False):
        """A documents folder holding the real settings.ini, read through the
        real reader; with `drop_setting_line`, the same file less its
        pause_on_focus_lost line."""
        folder = os.path.join(self.tmp, "documents")
        os.makedirs(folder)
        with open(self.REAL_SETTINGS, "rb") as f:
            lines = f.read().splitlines(keepends=True)
        if drop_setting_line:
            kept = [line for line in lines
                    if line.split(b"=")[0].strip() != G.PAUSE_ON_FOCUS_LOST.encode()]
            self.assertEqual(len(kept), len(lines) - 1)
            lines = kept
        with open(os.path.join(folder, G.SETTINGS), "wb") as f:
            f.write(b"".join(lines))
        return folder

    def test_refused_when_the_settings_line_is_1(self):
        value = G.get_game_setting(self.REAL_SETTINGS, G.PAUSE_ON_FOCUS_LOST)
        self.assertNotEqual(value, G.PAUSE_ON_FOCUS_LOST_RUN_VALUE)
        reply = self.tools(documents_dir=self.documents_with()).ch_kit_setup()
        self.assertTrue(reply.startswith("refused: "), reply)
        self.assertIn(f"{G.SETTINGS} reads {G.PAUSE_ON_FOCUS_LOST} = {value}, "
                      f"not {G.PAUSE_ON_FOCUS_LOST_RUN_VALUE}", reply)
        self.assertIn("ch_start", reply)
        self.assertEqual(self.events, [])

    def test_refused_when_the_settings_line_is_missing(self):
        folder = self.documents_with(drop_setting_line=True)
        with self.assertRaises(G.SettingNotFound) as cm:
            K.read_pause_setting(folder)
        reply = self.tools(documents_dir=folder).ch_kit_setup()
        self.assertTrue(reply.startswith("refused: "), reply)
        self.assertIn(f"could not read {G.PAUSE_ON_FOCUS_LOST} in {G.SETTINGS} "
                      f"({cm.exception})", reply)
        self.assertIn("ch_start", reply)
        self.assertEqual(self.events, [])

    def test_an_unbuilt_kit_agent_is_refused_before_any_attach(self):
        # The real agent folder's checked-in files, as a checkout holds them
        # before npm run build:kit has made kit.js.
        folder = os.path.join(self.tmp, "real-agent")
        os.makedirs(folder)
        for name in (K.KIT_AGENT_NAME + ".ts", *BS.BUILD_INPUTS):
            shutil.copyfile(os.path.join(FT.AGENT_DIR, name), os.path.join(folder, name))
        self.agent_dir = folder
        path = os.path.join(folder, K.KIT_AGENT_FILE)
        refusal = BS.check(path)
        self.assertIsNotNone(refusal)
        self.assertIn(BS.build_command(path), refusal)
        reply = self.tools([LS_G1_STATUS, LS_G1_SETUP]).ch_kit_setup()
        self.assertEqual(reply.splitlines()[-1], refusal)
        self.assertNotIn("attach", self.events)
        self.assertIsNone(self.session.script)

    def test_backup_then_attach_then_setup_and_the_flags_are_printed(self):
        # The replies of a real run, which handed the kit to System.
        player = LS_G1_SETUP["kit"]["player"]
        tools = self.tools([LS_G1_STATUS, LS_G1_SETUP])
        lines = tools.ch_kit_setup(player).splitlines()
        self.assertEqual(self.events, ["backup", "attach"])
        self.assertEqual(self.posted(), [{"type": "read"}, K.setup_message(player)])
        self.assertEqual(lines[:2], [K.given_player_line(player), BACKUP_LINE])
        printed = K.setup_lines(LS_G1_SETUP)
        start = lines.index(printed[0])
        self.assertEqual(lines[start:start + len(printed)], printed)
        # Every device and every player the game read back gets its line.
        for device in K.KIT_DEVICES:
            self.assertTrue(any(line.startswith(f"{K.device_label(device)}: ")
                                for line in printed), device)
        for p in LS_G1_SETUP["players_was"]:
            self.assertTrue(any(line.startswith(f"player {p['id']} {p['name']}: ")
                                for line in printed), p)
        self.assertTrue(any(line.startswith(f"kit: controller {LS_G1_SETUP['kit']['id']}, ")
                            for line in printed))
        self.assertEqual(lines[-1], f"bindings: all {len(K.KIT_BINDINGS)} match KIT_BINDINGS")
        self.assertIsNotNone(self.game.kit_source())

    def test_a_map_that_differs_is_refused_naming_the_element_and_torn_down(self):
        # A real run's kit got id 6 and the drum map but from another
        # definition (LS_E_SETUP); the teardown reply is a real one too.
        player = LS_E_SETUP["kit"]["player"]
        self.assertIsNone(K.kit_id_problem(LS_E_SETUP))
        self.assertEqual(K.map_problems(LS_E_SETUP["maps"]), [])
        real = bindings_by_element(LS_E_SETUP)
        unbound = [i for i in K.KIT_BINDINGS if i not in real]
        extra = [i for i in real if i not in K.KIT_BINDINGS]
        self.assertTrue(unbound and extra)
        tools = self.tools([LS_E_STATUS, LS_E_SETUP, LS_G1_TEARDOWN])
        lines = tools.ch_kit_setup(player).splitlines()
        refusal = next(i for i, line in enumerate(lines) if line.startswith("refused: "))
        self.assertIn("KIT_BINDINGS", lines[refusal])
        named = lines[refusal + 1:]
        names = {e.id: e.name for e in K.KIT_ELEMENTS.values()}
        for element_id in unbound:
            self.assertTrue(any(line.startswith(f"  {names[element_id]} (element {element_id}):")
                                for line in named), element_id)
        for element_id in extra:
            self.assertTrue(any(line.startswith(f"  element {element_id}:") for line in named),
                            element_id)
        self.assertNotIn(f"bindings: all {len(K.KIT_BINDINGS)} match KIT_BINDINGS", lines)
        self.assertEqual(self.posted()[-1], K.teardown_message())
        printed = K.teardown_lines(LS_G1_TEARDOWN)
        start = lines.index(printed[0])
        self.assertEqual(lines[start:start + len(printed)], printed)
        self.assertTrue(lines[-1].startswith("kit agent: "), lines[-1])
        self.assertIsNone(tools._agent)
        self.assertIsNone(self.game.kit_source())

    def test_a_read_back_with_the_keyboard_and_mouse_on_is_one_refusal_naming_both(self):
        # A real run's status reply, read before setup, holds the game's
        # keyboard and mouse both on; the same run's setup reply holds both off.
        for device in K.KIT_DEVICES:
            self.assertIs(LS_G1_STATUS[f"{device}_now"], True, device)
            self.assertIs(LS_G1_SETUP[f"{device}_now"], False, device)
        problem = K.devices_problem(LS_G1_STATUS)
        self.assertTrue(problem.startswith("refused: "), problem)
        self.assertNotIn("\n", problem)
        self.assertEqual(problem.count("refused: "), 1)
        for device in K.KIT_DEVICES:
            self.assertIn(f"{device} ({K.device_label(device)}) reads on", problem)
        self.assertIsNone(K.devices_problem(LS_G1_SETUP))

    def test_a_setup_reply_with_no_map_is_one_difference_that_names_no_element(self):
        maps = LS_D1_SETUP["maps"]
        self.assertEqual(maps, [])
        problems = K.binding_problems(maps)
        self.assertEqual(len(problems), 1)
        # The same reason map_problems gives after naming the ids it wants.
        self.assertTrue(K.map_problems(maps)[0].endswith(f"; {problems[0]}"), problems)
        for element_id in K.KIT_BINDINGS:
            self.assertNotIn(f"element {element_id}", problems[0])

    def test_a_real_definition_1_map_passes_both_checks(self):
        real = bindings_by_element(LS_G1_SETUP)
        self.assertEqual(sorted(real), sorted(K.KIT_BINDINGS))
        self.assertEqual({b["element_type"] for b in real.values()}, {K.ELEMENT_TYPE_AXIS})
        self.assertEqual(K.map_problems(LS_G1_SETUP["maps"]), [])
        self.assertEqual(K.binding_problems(LS_G1_SETUP["maps"]), [])

    def test_the_ls_d2b_run1_map_is_refused_naming_each_element_and_its_action(self):
        maps = LS_D2B_SETUP["maps"]
        real = bindings_by_element(LS_D2B_SETUP)
        names = {e.id: e.name for e in K.KIT_ELEMENTS.values()}
        unbound = [i for i in K.KIT_BINDINGS if i not in real]
        extra = [i for i in real if i not in K.KIT_BINDINGS]
        # The kit's kick element is unbound and the run's kick is another element.
        kick = K.KIT_ELEMENTS["kick"].id
        self.assertIn(kick, unbound)
        self.assertTrue(any(real[i]["element_name"] == names[kick] for i in extra))
        problems = K.binding_problems(maps)
        self.assertEqual(len(problems), len(unbound) + len(extra), problems)
        for element_id in unbound:
            action_id, action_name = K.KIT_BINDINGS[element_id]
            line, = [p for p in problems
                     if p.startswith(f"{names[element_id]} (element {element_id}): ")]
            self.assertIn(f"action {action_id} ({action_name})", line)
        for element_id in extra:
            line, = [p for p in problems if p.startswith(f"element {element_id}: ")]
            self.assertIn("KIT_BINDINGS", line)
            self.assertTrue(line.endswith(f" {real[element_id]['action_id']}"), line)


# kit.ts's teardown reply from the real run whose setup gave the kit id 0
# (line 3 of hydra-data/ch-mcp-runs/2026-10-31/ls-d1-run1/kit-1.jsonl, the run
# LS_D1_SETUP comes from).
LS_D1_TEARDOWN, = recorded_replies("ls-d1-run1", "kit-1-teardown.jsonl")


class SetupForRunTest(Rig):
    def test_a_setup_that_passes_gives_the_game_player_and_the_reply(self):
        # The replies of a real run, which handed the kit to System.
        player_name = LS_G1_SETUP["kit"]["player"]
        tools = self.tools([LS_G1_STATUS, LS_G1_SETUP])
        player, text = tools.setup_for_run(player_name)
        self.addCleanup(lambda: player is not None and player.close())
        self.assertIsInstance(player, K.GamePlayer)
        self.assertIsNotNone(tools._agent._listener)
        self.assertEqual(self.posted(), [{"type": "read"}, K.setup_message(player_name)])
        lines = text.splitlines()
        self.assertEqual(lines[0], K.given_player_line(player_name))
        self.assertEqual(lines[-1], f"bindings: all {len(K.KIT_BINDINGS)} match KIT_BINDINGS")
        self.assertFalse(any(line.startswith("refused: ") for line in lines), lines)
        self.assertIsNotNone(tools._ready_agent())

    def test_a_setup_that_is_refused_gives_no_player(self):
        # The server's real FridaTools, with nothing attached.
        player, text = self.tools(real_frida_tools=True).setup_for_run("System")
        self.assertIsNone(player)
        self.assertEqual(text, f'{K.given_player_line("System")}\n{FT.NOT_ATTACHED}')
        self.assertEqual(self.events, [])

    def test_a_setup_on_the_wrong_id_is_torn_down_and_gives_no_player(self):
        # A real run's setup gave the kit an id other than KIT_REQUIRED_ID;
        # its status and teardown replies are that run's own.
        player_name = LS_D1_SETUP["kit"]["player"]
        self.assertNotEqual(LS_D1_SETUP["kit"]["id"], K.KIT_REQUIRED_ID)
        wrong_id = K.kit_id_problem(LS_D1_SETUP)
        self.assertIn(f"controller {LS_D1_SETUP['kit']['id']},", wrong_id)
        tools = self.tools([LS_D1_STATUS, LS_D1_SETUP, LS_D1_TEARDOWN])
        player, text = tools.setup_for_run(player_name)
        self.assertIsNone(player)
        self.assertIn(wrong_id, text)
        self.assertNotIn(f"bindings: all {len(K.KIT_BINDINGS)} match KIT_BINDINGS", text)
        self.assertEqual(self.posted()[-1], K.teardown_message())
        lines = text.splitlines()
        printed = K.teardown_lines(LS_D1_TEARDOWN)
        start = lines.index(printed[0])
        self.assertEqual(lines[start:start + len(printed)], printed)
        self.assertIsNone(tools._agent)
        self.assertIsNone(self.game.kit_source())

    def test_a_kit_already_set_up_gives_no_player_and_stays(self):
        # Set up on a real run's replies, then ask again: nothing is sent.
        player_name = LS_G1_SETUP["kit"]["player"]
        tools = self.tools([LS_G1_STATUS, LS_G1_SETUP])
        first, _ = tools.setup_for_run(player_name)
        self.addCleanup(lambda: first is not None and first.close())
        self.assertIsNotNone(first)
        agent, sent = tools._ready_agent(), len(self.posted())
        player, text = tools.setup_for_run(player_name)
        self.assertIsNone(player)
        self.assertEqual(text, f"{K.given_player_line(player_name)}\n{K.KIT_ALREADY_SET_UP}")
        self.assertEqual(len(self.posted()), sent)
        self.assertIs(tools._ready_agent(), agent)


class MapProblemsTest(Rig):
    def drum_map(self, **changes):
        return {**setup_reply()["maps"][0], **changes}

    def test_no_map_names_the_ids(self):
        # LS-D1 run 1's reply on System: "maps": [].
        self.assertEqual(K.map_problems([]), [
            "expected one enabled map at category 1, layout 2; "
            "the setup reply holds no map for the kit"])

    def test_a_map_at_layout_0_is_refused_naming_both(self):
        self.assertEqual(K.map_problems([self.drum_map(layout_id=0)]), [
            "expected one enabled map at category 1, layout 2; "
            "the setup reply holds 0 such maps among 1:",
            "  map: category 1, layout 0, enabled"])

    def test_the_right_map_disabled_is_refused(self):
        self.assertEqual(K.map_problems([self.drum_map(enabled=False)]), [
            "expected one enabled map at category 1, layout 2; "
            "the setup reply holds 0 such maps among 1:",
            "  map: category 1, layout 2, disabled"])

    def test_two_enabled_maps_at_the_ids_are_refused(self):
        self.assertEqual(K.map_problems([self.drum_map(), self.drum_map()]), [
            "expected one enabled map at category 1, layout 2; "
            "the setup reply holds 2 such maps among 2:",
            "  map: category 1, layout 2, enabled",
            "  map: category 1, layout 2, enabled"])

    def test_setup_on_system_with_no_map_is_refused_and_torn_down(self):
        reply = setup_reply()
        reply["kit"] = {**reply["kit"], "player": "System"}
        reply["maps"] = []
        tools = self.tools([STATUS, reply, TEARDOWN_OK])
        lines = tools.ch_kit_setup(player="System").splitlines()
        at = lines.index("refused: the kit's map is not the one at category 1, layout 2:")
        self.assertEqual(lines[at + 1], "  expected one enabled map at category 1, layout 2; "
                                        "the setup reply holds no map for the kit")
        self.assertNotIn("refused: the kit's bindings differ from KIT_BINDINGS:", lines)
        self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)
        self.assertIn("kit teardown: all checks ok", lines)
        self.assertEqual(lines[-1], "kit agent: detached")
        self.assertIsNone(self.game.kit_source())


class SetupPlayerTest(Rig):
    def setup_posted(self):
        return [m for m in self.posted() if m["type"] == "setup"]

    def test_no_player_sends_player1(self):
        tools = self.tools([STATUS, setup_reply()])
        lines = tools.ch_kit_setup().splitlines()
        self.assertEqual(self.setup_posted(), [
            {"type": "setup", "tag": "hydra-kit", "definition_id": 1, "player": "Player1",
             "category_id": 1, "layout_id": 2, "placeholder_tags": PLACEHOLDER_TAGS}])
        self.assertEqual(lines[0], BACKUP_LINE)

    def test_a_given_player_is_sent_as_is_and_named_first(self):
        reply = setup_reply()
        reply["kit"] = {**reply["kit"], "player": "System"}
        tools = self.tools([STATUS, reply])
        lines = tools.ch_kit_setup(player="System").splitlines()
        self.assertEqual(self.setup_posted(), [
            {"type": "setup", "tag": "hydra-kit", "definition_id": 1, "player": "System",
             "category_id": 1, "layout_id": 2, "placeholder_tags": PLACEHOLDER_TAGS}])
        self.assertEqual(lines[0], 'kit player: "System" as given (KIT_PLAYER is Player1)')
        self.assertEqual(lines[1], BACKUP_LINE)
        self.assertIn("kit: controller 6, definition 1 (MIDI Drums), tag hydra-kit, created, "
                      "on System", lines)
        self.assertEqual(lines[-1], "bindings: all 10 match KIT_BINDINGS")

    def test_a_name_no_player_has_is_printed_as_the_agents_refusal(self):
        error = {"error": "setup failed: Error: no player named Player9; players: System, Player1"}
        tools = self.tools([STATUS, error, TEARDOWN_OK])
        lines = tools.ch_kit_setup(player="Player9").splitlines()
        self.assertEqual(self.setup_posted()[0]["player"], "Player9")
        self.assertEqual(lines[0], 'kit player: "Player9" as given (KIT_PLAYER is Player1)')
        self.assertIn("setup failed: the agent sent an error: setup failed: Error: no player "
                      "named Player9; players: System, Player1", lines)
        self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)
        self.assertEqual(lines[-1], "kit agent: detached")
        self.assertIsNone(self.game.kit_source())

    def test_a_faulted_setup_prints_the_fault_then_tears_down(self):
        tools = self.tools([STATUS, SETUP_FAULT, TEARDOWN_OK])
        lines = tools.ch_kit_setup(player="System").splitlines()
        at = lines.index("setup failed: the agent sent an error: setup failed: "
                         "Error: access violation accessing 0x58")
        self.assertEqual(lines[at + 1:at + 8], [
            "fault: access-violation at GameAssembly.dll+0x1f557f2 (0x7ffb21f557f2), "
            "read of 0x58",
            "registers: rax=0x0 rbx=0x1c2a0 rcx=0x18 rdx=0x2 rsi=0x0 rdi=0x0 rbp=0x0 "
            "rsp=0xaff0 r8=0x0 r9=0x0 r10=0x0 r11=0x0 r12=0x0 r13=0x0 r14=0x0 r15=0x0 "
            "rip=0x7ffb21f557f2 pc=0x7ffb21f557f2 sp=0xaff0",
            "stack:",
            "  Error: access violation accessing 0x58",
            "  at invokeRaw (method.ts:234)",
            "  at setup (kit.ts:308)",
            "kit teardown: elements cleared: ok (2 cleared)",
        ])
        self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)
        self.assertIn("kit teardown: all checks ok", lines)
        self.assertEqual(lines[-1], "kit agent: detached")

    def test_a_fault_outside_every_module_prints_a_readable_line(self):
        fault = {**SETUP_FAULT["fault"], "module": None, "offset": None,
                 "address": "58", "operation": None, "memory_address": None,
                 "registers": {}, "stack": []}
        tools = self.tools([STATUS, {**SETUP_FAULT, "fault": fault}, TEARDOWN_OK])
        lines = tools.ch_kit_setup().splitlines()
        self.assertIn("fault: access-violation at 0x58 (in no module), "
                      "no memory access recorded", lines)
        self.assertIn("registers: none sent", lines)
        self.assertNotIn("stack:", lines)
        self.assertIn("kit teardown: all checks ok", lines)

    def test_an_error_with_no_fault_prints_no_fault_lines(self):
        error = {"error": "setup failed: Error: no player named Player9; players: System, Player1"}
        tools = self.tools([STATUS, error, TEARDOWN_OK])
        lines = tools.ch_kit_setup(player="Player9").splitlines()
        at = lines.index("setup failed: the agent sent an error: setup failed: Error: no player "
                         "named Player9; players: System, Player1")
        self.assertEqual(lines[at + 1], "kit teardown: elements cleared: ok (2 cleared)")
        self.assertFalse([line for line in lines if line.startswith(("fault:", "registers:"))])

    def test_a_refusal_before_the_attach_still_names_the_given_player(self):
        tools = self.tools(attached=False)
        self.assertEqual(tools.ch_kit_setup(player="System"),
                         f'kit player: "System" as given (KIT_PLAYER is Player1)\n{FT.NOT_ATTACHED}')
        self.assertEqual(self.events, [])


class PressTest(Rig):
    def test_green_and_kick_send_elements_3_and_7_with_the_hold(self):
        tools = self.set_up([PRESS_REPLY])
        reply = tools.ch_kit_press("green,kick")
        self.assertEqual(self.posted()[-1], {
            "type": "press", "elements": [{"id": 3, "value": 1.0}, {"id": 7, "value": 1.0}],
            "hold_frames": 2, "cap_s": 1, "rewrite": False, "on_main": False})
        # True equals 1.0 in Python, so the kick's type is read on its own:
        # kit.ts writes a number with its axis write and true with its button
        # write.
        self.assertIs(type(self.posted()[-1]["elements"][1]["value"]), float)
        self.assertEqual(reply, "pressed green, kick (elements 3, 7) for 2 frames: down at frame "
                                "1200, up at frame 1202 (2 frames apart, 13 ms by the agent's clock)")

    def test_a_given_hold_is_sent(self):
        tools = self.set_up([PRESS_REPLY])
        self.assertTrue(tools.press_items(["kit:start"], hold_frames=5).sent)
        self.assertEqual(self.posted()[-1]["hold_frames"], 5)
        self.assertEqual(self.posted()[-1]["elements"], [{"id": 18, "value": 1.0}])
        self.assertIs(type(self.posted()[-1]["elements"][0]["value"]), float)

    def test_a_reply_that_never_comes_ends_at_the_press_cap(self):
        tools = self.set_up([None])
        result = tools.press_items("red")
        self.assertFalse(result.sent)
        self.assertEqual(result.text, "press failed: no reply to the press request within the "
                                      "cap of 1 s (KIT_PRESS_CAP_S)")

    def test_refused_before_setup_and_while_a_play_session_runs(self):
        tools = self.tools()
        self.assertEqual(tools.ch_kit_press("red"), K.NOT_SET_UP)
        tools = self.set_up()
        self.game.play = {"last_row": None, "press_count": 0, "stop": None}
        self.assertEqual(tools.ch_kit_press("red"), K.PLAY_RUNNING)
        self.assertEqual(tools.ch_kit_press("red", hold_frames=0),
                         "hold_frames is a whole number of 1 or more, not 0")


class PressOptionsTest(Rig):
    def test_a_press_with_read_sends_the_names_and_prints_seen(self):
        reply = {**PRESS_REPLY, "read": ["Green"], "seen": [
            {"frame": 1200, "action": "Green", "value": False},
            {"frame": 1201, "action": "Green", "value": True},
            {"frame": 1202, "action": "Green", "value": False}]}
        tools = self.set_up([reply])
        lines = tools.ch_kit_press("green", read="Green").splitlines()
        self.assertEqual(self.posted()[-1], {
            "type": "press", "elements": [{"id": 3, "value": 1.0}], "hold_frames": 2,
            "cap_s": 1, "rewrite": False, "on_main": False, "read": ["Green"]})
        self.assertEqual(lines[1:], [
            "read back on the kit's player: Green",
            "  frame 1200: Green off",
            "  frame 1201: Green on",
            "  frame 1202: Green off"])

    def test_read_takes_a_list_each_name_once_and_refuses_a_name_that_is_not_text(self):
        tools = self.set_up([{**PRESS_REPLY, "read": ["Green", "Orange"], "seen": []}])
        lines = tools.ch_kit_press("green", read=["Green", " Orange", "Green"]).splitlines()
        self.assertEqual(self.posted()[-1]["read"], ["Green", "Orange"])
        self.assertEqual(lines[-2:], ["read back on the kit's player: Green, Orange",
                                      "  no reads came back"])
        self.assertEqual(tools.ch_kit_press("green", read=[3]),
                         "read takes game action names, not 3")

    def test_none_sends_the_constants_and_a_given_value_overrides_them(self):
        tools = self.set_up([PRESS_REPLY, {**PRESS_REPLY, "rewrite": True, "on_main": True}])
        reply = tools.ch_kit_press("green")
        self.assertEqual((self.posted()[-1]["rewrite"], self.posted()[-1]["on_main"]),
                         (K.KIT_REWRITE, K.KIT_PRESS_ON_MAIN))
        self.assertNotIn("read", self.posted()[-1])
        self.assertEqual(len(reply.splitlines()), 1)
        lines = tools.ch_kit_press("green", hold_frames=1, rewrite=True,
                                   on_main=True).splitlines()
        self.assertEqual((self.posted()[-1]["rewrite"], self.posted()[-1]["on_main"],
                          self.posted()[-1]["hold_frames"]), (True, True, 1))
        self.assertEqual(lines[1], "rewrite on, main thread on (as the agent ran it)")

    def test_rewrite_and_on_main_take_only_true_or_false(self):
        tools = self.set_up()
        self.assertEqual(tools.ch_kit_press("green", rewrite="no"),
                         "rewrite is true, false or left out, not 'no'")
        self.assertEqual(tools.ch_kit_press("green", on_main=1),
                         "on_main is true, false or left out, not 1")


class PadAxisTest(unittest.TestCase):
    """pad_axis against the byte the game makes of an axis, in
    code/6142/lane_velocity_337E10.asm."""

    @staticmethod
    def byte(axis):
        return round((axis - 0.5) * 254)

    def test_an_accent_and_a_plain_gem_press_at_full_strength_for_any_threshold(self):
        # None is the threshold left out.
        for threshold in (None, 1, 64, 127):
            self.assertEqual(K.pad_axis("accent", threshold), 1.0)
            self.assertEqual(K.pad_axis("none", threshold), 1.0)

    def test_a_ghost_makes_a_byte_of_the_threshold_minus_one(self):
        self.assertEqual(self.byte(K.pad_axis("ghost", 1)), 0)
        self.assertEqual(self.byte(K.pad_axis("ghost", 64)), 63)
        self.assertEqual(self.byte(K.pad_axis("ghost", 127)), 126)

    def test_a_threshold_with_no_ghost_strength_is_refused_naming_the_field(self):
        for threshold in (0, 128, None):
            with self.assertRaises(ValueError) as caught:
                K.pad_axis("ghost", threshold)
            self.assertIn("OFF_DYN_THRESHOLD", str(caught.exception))
            self.assertIn(str(threshold), str(caught.exception))

    def test_a_word_hydra_replay_never_writes_is_refused(self):
        with self.assertRaises(ValueError) as caught:
            K.pad_axis("loud", 64)
        self.assertIn('"loud"', str(caught.exception))


class StrengthTest(Rig):
    def test_a_mixed_chord_carries_one_strength_per_lane_the_kick_included(self):
        ghost, accent = K.pad_axis("ghost", 64), K.pad_axis("accent", 64)
        message = K.press_message(
            [K.lane_element(Lane.RED), K.lane_element(Lane.YELLOW_CYMBAL),
             K.lane_element(Lane.KICK)],
            values=[accent, accent, ghost])
        self.assertEqual(message["elements"], [{"id": 0, "value": accent},
                                               {"id": 4, "value": accent},
                                               {"id": 7, "value": ghost}])
        self.assertNotEqual(ghost, accent)

    def test_a_kick_with_no_value_gives_element_7_at_the_plain_value(self):
        message = K.press_message([K.lane_element(Lane.KICK)])
        self.assertEqual(message["elements"], [{"id": 7, "value": K.pad_axis("none")}])
        self.assertEqual(K.pad_axis("none"), 1.0)

    def test_start_and_select_press_at_full_whatever_value_is_given(self):
        message = K.press_message([K.KIT_ELEMENTS["start"], K.KIT_ELEMENTS["select"]],
                                  values=[0.6, 0.6])
        self.assertEqual(message["elements"], [{"id": 18, "value": 1.0},
                                               {"id": 19, "value": 1.0}])

    def test_no_press_message_writes_true(self):
        # Every element alone and all of them together, with no values, a
        # given value and each end, in the first group and in a later one.
        groups = [[e] for e in K.KIT_ELEMENTS.values()] + [list(K.KIT_ELEMENTS.values())]
        for group in groups:
            for values in (None, [0.6] * len(group), [0] * len(group), [1] * len(group)):
                for message in (K.press_message(group, values=values),
                                K.press_message([], then=[(group, values)])):
                    written = message["elements"] + [
                        e for g in message.get("then", []) for e in g["elements"]]
                    self.assertTrue(written)
                    for element in written:
                        self.assertNotIsInstance(element["value"], bool, (group, values))

    def test_a_list_of_values_of_another_length_is_an_error(self):
        with self.assertRaises(ValueError):
            K.press_message([K.KIT_ELEMENTS["red"]], values=[0.6, 0.7])

    def test_two_groups_carry_then_with_elements_only(self):
        # A later group carries its elements and no gap in milliseconds: the
        # agent puts it down the frame after the group before it.
        message = K.press_message(
            [K.lane_element(Lane.KICK)], 2,
            then=[([K.lane_element(Lane.GREEN_CYMBAL)], [0.6])])
        self.assertEqual(message["elements"], [{"id": 7, "value": K.pad_axis("none")}])
        self.assertEqual(message["then"], [{"elements": [{"id": K.lane_element(
            Lane.GREEN_CYMBAL).id, "value": 0.6}]}])
        self.assertNotIn("then", K.press_message([K.lane_element(Lane.KICK)]))

    def test_a_later_group_given_a_gap_is_refused(self):
        # The old (elements, values, gap) shape no longer fits.
        with self.assertRaises(ValueError):
            K.press_message([K.lane_element(Lane.RED)],
                            then=[([K.lane_element(Lane.KICK)], None, 8.0)])

    def test_a_bad_later_group_is_refused_before_anything_is_sent(self):
        red = K.lane_element(Lane.RED)
        with self.assertRaisesRegex(ValueError, "are in two groups of one press"):
            K.press_message([red], then=[([red], None)])

    def test_the_kit_refuses_a_repeated_element(self):
        red = K.lane_element(Lane.RED)
        for message in (lambda: K.press_message([red, K.lane_element(Lane.KICK), red]),
                        lambda: K.press_message([K.lane_element(Lane.KICK)],
                                                then=[([red, red], None)])):
            with self.assertRaises(ValueError) as caught:
                message()
            self.assertIn("kit element Snare is twice in one group", str(caught.exception))
        tools = self.set_up([PRESS_REPLY])
        press = self.game.kit_source()
        sent = len(self.posted())
        with self.assertRaises(ValueError):
            press([Lane.RED, Lane.RED])
        self.assertEqual(len(self.posted()), sent)
        self.assertIsNotNone(tools)

    def test_the_fakes_send_the_real_reply_shape(self):
        # test_play_chart's FakeReplyShapeTest checks kit_reply against kit.ts.
        self.assertIsNone(K.reply_gap(PRESS_REPLY, 1))
        self.assertIsNone(K.reply_gap(SPLIT_PRESS_REPLY, 2))
        self.assertEqual(K.reply_gap(PRESS_REPLY, 2),
                         "has no `groups` list, though the press sent 2 groups")

    def test_ch_kit_press_fails_on_a_reply_without_its_frames(self):
        tools = self.set_up([{k: v for k, v in PRESS_REPLY.items() if k != "up_frame"}])
        self.assertIn("press failed: the kit's reply to the press has no up_frame",
                      tools.ch_kit_press("red"))

    def test_the_kit_press_sends_a_split_chord_in_one_message(self):
        self.set_up([SPLIT_PRESS_REPLY])
        press = self.game.kit_source()
        sent = len(self.posted())
        press([Lane.KICK], None, then=[([Lane.GREEN_CYMBAL], None)])
        self.assertEqual(len(self.posted()), sent + 1)
        self.assertEqual(self.posted()[-1]["then"], [{"elements": [
            {"id": K.lane_element(Lane.GREEN_CYMBAL).id, "value": K.pad_axis("none")}]}])

    def test_the_kit_press_sends_the_chords_axes(self):
        self.set_up([PRESS_REPLY])
        press = self.game.kit_source()
        ghost = K.pad_axis("ghost", 64)
        press([Lane.RED, Lane.KICK], [K.pad_axis("none", 64), ghost])
        self.assertEqual(self.posted()[-1]["elements"],
                         [{"id": 0, "value": K.pad_axis("none", 64)}, {"id": 7, "value": ghost}])

    def test_ch_kit_press_sends_a_given_value_to_the_pads_and_kick_and_full_to_start(self):
        tools = self.set_up([PRESS_REPLY])
        lines = tools.ch_kit_press("red,kick,start", value=0.6).splitlines()
        self.assertEqual(self.posted()[-1]["elements"],
                         [{"id": 0, "value": 0.6}, {"id": 7, "value": 0.6},
                          {"id": 18, "value": 1.0}])
        self.assertEqual(lines[1], "pads and kick pressed at value 0.6")

    def test_a_value_at_either_end_is_sent(self):
        tools = self.set_up([PRESS_REPLY, PRESS_REPLY])
        for value in (0, 1):
            self.assertTrue(tools.press_items("red", value=value).sent)
            self.assertEqual(self.posted()[-1]["elements"], [{"id": 0, "value": value}])

    def test_a_value_outside_0_to_1_is_refused_and_nothing_is_sent(self):
        tools = self.set_up()
        sent = len(self.posted())
        for bad in (1.5, -0.1, float("nan"), True, "0.6"):
            self.assertEqual(tools.ch_kit_press("red", value=bad),
                             f"value is a number from 0 to 1 or left out, not {bad!r}")
        self.assertEqual(len(self.posted()), sent)


WATCH_QUIET = {"seconds": 20, "ticks": 3100, "first_frame": 5000, "last_frame": 8200,
               "readers": ["System", "Player1", "controllers"], "true_count": 0, "reads": []}


class WatchTest(Rig):
    def test_a_watch_with_no_true_read_says_no_key_reached_a_player(self):
        tools = self.set_up([WATCH_QUIET])
        lines = tools.ch_kit_watch(20).splitlines()
        self.assertEqual(self.posted()[-1], {"type": "watch", "seconds": 20, "cap_s": 21})
        self.assertEqual(lines, [
            "watched 20 s: 3100 ticks, frames 5000 to 8200, readers: System, Player1, controllers",
            "no key reached a player"])

    def test_a_true_read_is_a_failure_naming_the_frame_and_the_reader(self):
        loud = {**WATCH_QUIET, "true_count": 7,
                "reads": [{"ms": 4210, "frame": 5672, "who": "System"},
                          {"ms": 9000, "frame": 6440, "who": "controllers"}]}
        tools = self.set_up([loud])
        lines = tools.ch_kit_watch(20).splitlines()
        self.assertEqual(lines[1:], [
            "FAILED: a key reached a player: 7 true reads; the first 2 that turned true:",
            "  at 4210 ms, frame 5672: System GetAnyButton true",
            "  at 9000 ms, frame 6440: controllers GetAnyButton true"])

    def test_refused_while_a_play_session_runs_before_setup_and_on_a_bad_length(self):
        tools = self.tools()
        self.assertEqual(tools.ch_kit_watch(20), K.NOT_SET_UP)
        tools = self.set_up()
        sent = len(self.posted())
        self.game.play = {"last_row": None, "press_count": 0, "stop": None}
        self.assertEqual(tools.ch_kit_watch(20), K.PLAY_RUNNING)
        self.game.play = None
        for bad in (0, -1, True, "20", float("inf")):
            self.assertEqual(tools.ch_kit_watch(bad), f"seconds is a number above 0, not {bad!r}")
        self.assertEqual(len(self.posted()), sent)

    def test_a_watch_that_sampled_nothing_is_a_failure_not_a_pass(self):
        for empty in ({**WATCH_QUIET, "ticks": 0}, {**WATCH_QUIET, "readers": []},
                      {k: v for k, v in WATCH_QUIET.items() if k != "ticks"}):
            tools = self.set_up([empty])
            lines = tools.ch_kit_watch(20).splitlines()
            self.assertEqual(lines[-1], "FAILED: the watch sampled nothing, so it proves nothing")

    def test_a_reply_with_listed_reads_fails_even_if_its_count_says_zero(self):
        odd = {**WATCH_QUIET, "reads": [{"ms": 5, "frame": 5001, "who": "Player1"}]}
        tools = self.set_up([odd])
        lines = tools.ch_kit_watch(20).splitlines()
        self.assertTrue(lines[1].startswith("FAILED: a key reached a player"))

    def test_a_watch_is_allowed_at_the_cap_and_refused_just_above_it(self):
        tools = self.set_up([{**WATCH_QUIET, "seconds": 60}])
        sent = len(self.posted())
        lines = tools.ch_kit_watch(60).splitlines()
        self.assertEqual(self.posted()[-1], {"type": "watch", "seconds": 60, "cap_s": 61})
        self.assertEqual(lines[-1], "no key reached a player")
        self.assertEqual(len(self.posted()), sent + 1)
        self.assertEqual(tools.ch_kit_watch(60.001),
                         "seconds is at most 60 (KIT_WATCH_MAX_S), not 60.001")
        self.assertEqual(tools.ch_kit_watch(3600),
                         "seconds is at most 60 (KIT_WATCH_MAX_S), not 3600")
        self.assertEqual(len(self.posted()), sent + 1)

    def test_a_watch_with_no_reply_ends_at_its_cap(self):
        tools = self.set_up([None])
        self.assertEqual(tools.ch_kit_watch(2.5),
                         "watch failed: no reply to the watch request within the cap of 3.5 s "
                         "(seconds plus KIT_PRESS_CAP_S)")


class FrameProbeTest(Rig):
    """ch_kit_frame_probe, the probe of live step LS-G1 in
    docs/superpowers/plans/2026-11-12-in-game-press-timing.md (removed; git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md),
    with the marks of task T1 in
    docs/superpowers/plans/2026-11-22-squeeze-frame-cost.md."""

    UPDATE = K.FRAME_PROBE_WRITE_AT_UPDATE
    EVENT = K.FRAME_PROBE_WRITE_AT_INPUT_EVENT
    ENGINE = K.FRAME_PROBE_MARK_ENGINE
    # One order a frame's marks could run in; the order tests try others.
    ORDER = (EVENT, ENGINE, UPDATE)

    @staticmethod
    def probe_reply(frames=11, ms_per_frame=3, skip_at=None, green=True, any_button=True,
                    hook_out=True, failure=None, write_at=K.FRAME_PROBE_WRITE_AT_UPDATE,
                    order=ORDER, orders=None, wrote_at=None, clock_known=False,
                    hooks_out=None, engine_green=None):
        """A fake frame_probe reply in kit.ts's shape: `frames` frames from
        frame 1000, `ms_per_frame` apart on the wall clock and the song
        clock. Each frame holds one mark of each kind in `order` (or, for
        the frame index a key of `orders` names, that order instead), with
        running numbers counting up across the reply in that order. The
        Green pad is written down on the first frame and up two frames
        later, at the marks of the kind `wrote_at` names (write_at when not
        given). Green's read-back and any_button read pressed at the Update
        mark from the second frame on (when `green` and `any_button` say
        so), and Green reads pressed at the engine mark on the same frames
        (when `engine_green`, `green` when not given, says so). The engine
        clock runs 1, 2 then 3 ms ahead of songTime in turn. The engine
        mark is handed the frame's songTime; the input event reads the
        frame before's songTime, or the frame's own when `clock_known`.
        `skip_at` makes that frame's number jump by 2."""
        wrote_at = write_at if wrote_at is None else wrote_at
        engine_green = green if engine_green is None else engine_green
        lists = {K.FRAME_PROBE_WRITE_AT_UPDATE: [], K.FRAME_PROBE_WRITE_AT_INPUT_EVENT: [],
                 K.FRAME_PROBE_MARK_ENGINE: []}
        frame = 1000
        seq = 0
        for i in range(frames):
            if i and i == skip_at:
                frame += 1
            song = 10.0 + ms_to_s(i * ms_per_frame)
            wall = 50_000 + i * ms_per_frame
            pressed = 1 <= i <= 3
            for kind in (orders or {}).get(i, order):
                seq += 1
                wrote = ("down" if i == 0 else ("up" if i == 2 else None)) \
                    if kind == wrote_at else None
                if kind == K.FRAME_PROBE_WRITE_AT_UPDATE:
                    row = {"seq": seq, "frame": frame,
                           "engine_clock_s": song + ms_to_s(1 + i % 3),
                           "song_time_s": song, "wall_ms": wall, "thread": 7,
                           "wrote": wrote, "any_button": any_button and pressed,
                           "read": [green and pressed]}
                elif kind == K.FRAME_PROBE_WRITE_AT_INPUT_EVENT:
                    seen = song if clock_known else song - ms_to_s(ms_per_frame)
                    row = {"seq": seq, "frame": frame, "engine_clock_s": seen,
                           "song_time_s": seen, "wall_ms": wall, "thread": 7, "wrote": wrote}
                else:
                    row = {"seq": seq, "frame": frame, "engine": "1d2e3f40", "time_s": song,
                           "wall_ms": wall, "thread": 7, "read": [engine_green and pressed]}
                lists[kind].append(row)
            frame += 1
        if hooks_out is None:
            hooks_out = {"update": hook_out, "engine": hook_out, "input_event": hook_out}
        return {"seconds": 5, "wall_ms": 5003, "write_at": write_at, "hold_frames": 2,
                "down_frame": 1000, "up_frame": 1002, "read": ["Green"], "failure": failure,
                "unhook_error": None, "hook_out": hook_out, "hooks_out": hooks_out,
                "install_frame": 999, "end_frame": frame, "managers": 1,
                "frames": lists[K.FRAME_PROBE_WRITE_AT_UPDATE],
                "events": lists[K.FRAME_PROBE_WRITE_AT_INPUT_EVENT],
                "engine": lists[K.FRAME_PROBE_MARK_ENGINE]}

    def probe(self, reply, write_at=K.FRAME_PROBE_WRITE_AT_UPDATE):
        tools = self.set_up([reply])
        return tools.ch_kit_frame_probe(5, write_at).splitlines()

    @staticmethod
    def line(lines, start):
        """The one line that starts with `start`."""
        found = [line for line in lines if line.startswith(start)]
        assert len(found) == 1, (start, lines)
        return found[0]

    def test_the_probe_cap_is_the_users_five_seconds(self):
        # D339 item 3: the frame probe of LS-G1 runs 5 s.
        self.assertEqual(K.FRAME_PROBE_SECONDS, 5.0)

    def test_the_probe_sends_frame_probe_with_the_engines_clock_address(self):
        for write_at in K.FRAME_PROBE_WRITE_ATS:
            with self.subTest(write_at=write_at):
                tools = self.set_up([self.probe_reply(write_at=write_at)])
                self.events.clear()
                tools.ch_kit_frame_probe(5, write_at)
                self.assertEqual(self.posted()[-1], {
                    "type": "frame_probe", "seconds": 5, "clock_addr": self.CLOCK_ADDR,
                    "elements": [{"id": 3, "value": 1.0}], "read": ["Green"],
                    "write_at": write_at, "hold_frames": 2, "cap_s": 6})
                self.assertEqual(self.events.count("find clock"), 1)

    def test_the_place_to_write_is_required_and_has_no_default(self):
        tools = self.set_up()
        sent = len(self.posted())
        for bad in (None, "", "Update", "engine", 1):
            with self.subTest(write_at=bad):
                reply = (tools.ch_kit_frame_probe(5) if bad is None
                         else tools.ch_kit_frame_probe(5, bad))
                self.assertEqual(reply, "write_at is required, 'update' or 'input_event' "
                                        f"(where the probe writes its press), not {bad!r}")
        self.assertEqual(len(self.posted()), sent)
        self.assertNotIn("find clock", self.events)

    # ---- the marks of task T1 ------------------------------------------------

    def test_a_clean_probe_from_each_place_passes(self):
        for write_at in K.FRAME_PROBE_WRITE_ATS:
            with self.subTest(write_at=write_at):
                lines = self.probe(self.probe_reply(write_at=write_at), write_at)
                self.assertTrue(lines[-1].startswith("PASS "), lines)
                label = dict((k, lab) for k, _key, lab in K.FRAME_PROBE_MARKS)[write_at]
                self.assertEqual(self.line(lines, "press written at:"),
                                 f"press written at: asked for {label}; made at {label}")

    def test_a_write_from_the_update_when_the_event_was_asked_fails(self):
        reply = self.probe_reply(write_at=self.EVENT, wrote_at=self.UPDATE)
        lines = self.probe(reply, self.EVENT)
        self.assertEqual(self.line(lines, "press written at:"),
                         "press written at: asked for the input event; "
                         "made at GameManager.Update")
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: write place "
                                    "(made at GameManager.Update, not only at the input event)")

    def test_a_write_at_both_marks_fails(self):
        reply = self.probe_reply(write_at=self.EVENT)
        for row in reply["frames"]:
            if row["frame"] == 1000:
                row["wrote"] = "down"
        lines = self.probe(reply, self.EVENT)
        self.assertTrue(lines[-1].startswith("FAIL "), lines)
        self.assertIn("write place (made at GameManager.Update, the input event, "
                      "not only at the input event)", lines[-1])

    def test_a_reply_that_names_another_place_fails(self):
        reply = self.probe_reply(write_at=self.UPDATE)
        lines = self.probe(reply, self.EVENT)
        self.assertIn("write place (the reply says write_at 'update', the probe asked for "
                      "'input_event')", lines[-1])

    def test_each_order_is_stated_from_the_running_numbers(self):
        # Three replies, one per order. Each list is in the same row order
        # in all three; only the running numbers differ.
        stated = set()
        for order in ((self.EVENT, self.ENGINE, self.UPDATE),
                      (self.ENGINE, self.UPDATE, self.EVENT),
                      (self.UPDATE, self.EVENT, self.ENGINE)):
            with self.subTest(order=order):
                lines = self.probe(self.probe_reply(order=order))
                line = self.line(lines, "mark order")
                labels = dict((k, lab) for k, _key, lab in K.FRAME_PROBE_MARKS)
                self.assertEqual(line, "mark order on all 11 frames: "
                                       + ", then ".join(labels[k] for k in order))
                self.assertTrue(lines[-1].startswith("PASS "), lines)
                stated.add(line)
        self.assertEqual(len(stated), 3)

    def test_the_order_comes_from_the_running_numbers_not_the_list_order(self):
        # The same marks with each list shuffled give the same order.
        reply = self.probe_reply(order=(self.ENGINE, self.UPDATE, self.EVENT))
        for key in ("frames", "events", "engine"):
            reply[key] = list(reversed(reply[key]))
        lines = self.probe(reply)
        self.assertEqual(self.line(lines, "mark order"),
                         "mark order on all 11 frames: the engine update, then "
                         "GameManager.Update, then the input event")

    def test_a_missing_mark_in_any_frame_gives_a_failure_not_an_order(self):
        for kind in (self.EVENT, self.ENGINE, self.UPDATE):
            with self.subTest(missing=kind):
                order = tuple(k for k in self.ORDER if k != kind)
                lines = self.probe(self.probe_reply(orders={6: order}))
                label = dict((k, lab) for k, _key, lab in K.FRAME_PROBE_MARKS)[kind]
                self.assertEqual(self.line(lines, "mark order"),
                                 "mark order: not stated, 1 of 11 frames lack a mark "
                                 f"(first: frame 1006 has no mark at {label})")
                self.assertTrue(lines[-1].startswith("FAIL "), lines)
                self.assertIn("mark order (1 of 11 frames lack a mark)", lines[-1])

    def test_a_reply_with_no_marks_fails(self):
        reply = {**self.probe_reply(), "events": [], "engine": []}
        for row in reply["frames"]:
            del row["seq"]
        lines = self.probe(reply)
        self.assertEqual(self.line(lines, "mark order"),
                         "mark order: not stated, the reply holds no marks")
        self.assertIn("mark order (no marks)", lines[-1])

    def test_a_running_number_held_twice_gives_no_order(self):
        reply = self.probe_reply()
        reply["events"][3]["seq"] = reply["engine"][3]["seq"]
        lines = self.probe(reply)
        self.assertTrue(self.line(lines, "mark order").startswith("mark order: not stated, 1 "))
        self.assertIn("mark order (1 running numbers held twice)", lines[-1])

    def test_a_mark_on_an_earlier_frame_than_the_mark_before_it_gives_no_order(self):
        reply = self.probe_reply()
        reply["engine"][5]["frame"] = reply["engine"][2]["frame"]
        lines = self.probe(reply)
        self.assertTrue(self.line(lines, "mark order").startswith(
            "mark order: not stated, 1 marks sit on an earlier frame"))
        self.assertIn("mark order (1 marks out of frame order)", lines[-1])

    def test_a_frame_with_two_engine_marks_is_said_and_is_not_one_order(self):
        two = (self.EVENT, self.ENGINE, self.ENGINE, self.UPDATE)
        lines = self.probe(self.probe_reply(orders={4: two}))
        self.assertEqual(self.line(lines, "engine marks per frame:"),
                         "engine marks per frame: 1 on 10 frames (first: frame 1000), "
                         "2 on 1 frames (first: frame 1004); from 1 engines")
        order = self.line(lines, "mark order")
        self.assertTrue(order.startswith("mark order: 2 different orders over 11 frames: "),
                        order)
        self.assertIn("the input event, then the engine update, then the engine update, "
                      "then GameManager.Update on 1 frames (first: frame 1004)", order)
        self.assertIn("mark order (2 different orders, not one on every frame)", lines[-1])

    def test_one_engine_mark_a_frame_is_said(self):
        lines = self.probe(self.probe_reply())
        self.assertEqual(self.line(lines, "engine marks per frame:"),
                         "engine marks per frame: 1 on 11 frames; from 1 engines")

    def test_the_frame_the_pad_first_read_pressed_at_the_engine_mark(self):
        lines = self.probe(self.probe_reply())
        self.assertEqual(self.line(lines, "Green at the engine mark:"),
                         "Green at the engine mark: first read pressed on frame 1001 "
                         "(frames after the down frame: 1)")
        lines = self.probe(self.probe_reply(engine_green=False))
        self.assertEqual(self.line(lines, "Green at the engine mark:"),
                         "Green at the engine mark: never read pressed")
        self.assertIn("engine read-back (Green never read pressed at the engine mark)",
                      lines[-1])

    def test_whether_the_engine_time_was_known_at_the_input_event(self):
        lines = self.probe(self.probe_reply(clock_known=True))
        self.assertEqual(self.line(lines, "engine time equal"),
                         "engine time equal to the songTime read at the input event: on "
                         "11 of 11 frames; on frame 1001, where Green first read pressed: yes")
        lines = self.probe(self.probe_reply(clock_known=False))
        self.assertEqual(self.line(lines, "engine time equal"),
                         "engine time equal to the songTime read at the input event: on "
                         "0 of 11 frames; on frame 1001, where Green first read pressed: no")
        # Neither answer decides the pass line: it is the probe's finding.
        self.assertTrue(lines[-1].startswith("PASS "), lines)

    def test_the_threads_are_said(self):
        lines = self.probe(self.probe_reply())
        self.assertEqual(self.line(lines, "threads:"), "threads: every mark ran on thread 7")
        reply = self.probe_reply()
        for row in reply["events"]:
            row["thread"] = 9
        lines = self.probe(reply)
        self.assertEqual(self.line(lines, "threads:"),
                         "threads: GameManager.Update on 7; the input event on 9; "
                         "the engine update on 7")

    def test_hook_out_covers_all_three(self):
        lines = self.probe(self.probe_reply())
        self.assertEqual(self.line(lines, "hook_out:"),
                         "hook_out: True (GameManager.Update out, the input event out, "
                         "the engine update out)")
        for kind in (self.UPDATE, self.EVENT, self.ENGINE):
            with self.subTest(left_in=kind):
                hooks = {"update": True, "engine": True, "input_event": True, kind: False}
                lines = self.probe(self.probe_reply(hooks_out=hooks))
                label = dict((k, lab) for k, _key, lab in K.FRAME_PROBE_MARKS)[kind]
                self.assertIn(f"{label} still in", self.line(lines, "hook_out:"))
                self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                            f"hook (not out after the probe: {label} still in)")

    def test_a_failed_unhook_fails(self):
        reply = {**self.probe_reply(), "unhook_error": "Error: remove failed"}
        lines = self.probe(reply)
        self.assertIn("taking the hooks out failed: Error: remove failed", lines)
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "unhook (Error: remove failed)")

    # The frame probe's reply from the real LS-G1 run, its first 12 of 1649
    # rows (hydra-data/ch-mcp-runs/2026-11-12/ls-g1-run1/frame_probe-1.json).
    REAL_PROBE = os.path.join(_REPO_ROOT, "testdata", "ch_runs", "ls-g1-run1",
                              "frame_probe-1-first-12-rows.json")

    @staticmethod
    def numbers(text):
        return [float(n) for n in re.findall(r"-?\d+(?:\.\d+)?", text)]

    def test_an_ls_g1_reply_prints_each_number_and_fails_for_lacking_the_marks(self):
        # LS-G1's probe ran before the marks of task T1: it logged the Update
        # mark alone, with no running number, no write_at and no hooks_out.
        with open(self.REAL_PROBE, encoding="utf-8") as f:
            reply = json.load(f)
        self.assertNotIn("write_at", reply)
        self.assertNotIn("seq", reply["frames"][0])
        rows = reply["frames"]
        frames = [r["frame"] for r in rows]
        down = reply["down_frame"]
        # The real run is clean: every frame steps by 1, the press is read
        # back, the hook came out and nothing faulted.
        self.assertEqual(frames, list(range(frames[0], frames[0] + len(frames))))
        self.assertIsNone(reply["failure"])
        self.assertIs(reply["hook_out"], True)
        green = next(r["frame"] for r in rows if r["frame"] >= down and r["read"][0] is True)
        anyb = next(r["frame"] for r in rows if r["frame"] >= down and r["any_button"] is True)
        span_ms = rows[-1]["wall_ms"] - rows[0]["wall_ms"]
        rate = (frames[-1] - frames[0]) / ms_to_s(span_ms)
        gaps = sorted(s_to_ms(r["engine_clock_s"] - r["song_time_s"]) for r in rows)
        median = (gaps[(len(gaps) - 1) // 2] + gaps[len(gaps) // 2]) / 2

        lines = self.probe(reply)
        self.assertIn(f"{self.CLOCK_ADDR:#x}", lines[0])
        counts, saved = lines[1].split("; ")
        self.assertEqual(self.numbers(counts), [len(rows), frames[0], frames[-1]])
        self.assertEqual(saved, f"rows saved to {os.path.join(self.tmp, 'frame_probe-1.json')}")
        self.assertEqual(self.numbers(lines[2])[0], len(rows) - 1)
        self.assertEqual(self.numbers(lines[3]),
                         [float(f"{rate:.1f}"), frames[-1] - frames[0], span_ms])
        self.assertEqual(self.numbers(lines[4]), [down, reply["up_frame"]])
        self.assertEqual(self.numbers(lines[5]), [green, green - down])
        self.assertEqual(self.numbers(lines[6]), [anyb, anyb - down])
        self.assertEqual(self.numbers(lines[7]), [len(rows)] + [
            float(f"{g:.3f}") for g in (gaps[0], median, gaps[-1])])
        self.assertEqual(self.numbers(lines[10]), [reply["managers"], reply["wall_ms"]])
        # Every part LS-G1 judged passes; only the parts its reply lacks fail.
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "hook (not out after the probe: GameManager.Update not "
                                    "reported, the input event not reported, the engine "
                                    "update not reported); "
                                    "write place (the reply says write_at None, the probe "
                                    "asked for 'update'); "
                                    "mark order (no marks); "
                                    "engine read-back (Green never read pressed at the "
                                    "engine mark)")

    def test_the_whole_reply_is_saved_to_a_new_file_each_probe(self):
        reply = self.probe_reply()
        tools = self.set_up([reply, reply])
        tools.ch_kit_frame_probe(5, self.UPDATE)
        lines = tools.ch_kit_frame_probe(5, self.UPDATE).splitlines()
        second = os.path.join(self.tmp, "frame_probe-2.json")
        self.assertIn(f"rows saved to {second}", lines[1])
        with open(os.path.join(self.tmp, "frame_probe-1.json"), encoding="utf-8") as f:
            self.assertEqual(json.load(f), reply)

    def test_a_skipped_frame_fails_and_says_where(self):
        lines = self.probe(self.probe_reply(skip_at=5))
        self.assertEqual(lines[2], "frame steps: 1 of 10 did not rise by exactly 1 "
                                   "(frame 1004 to 1006)")
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "frame steps (1 of 10 did not rise by exactly 1)")

    def test_any_frame_rate_passes(self):
        # D341: the frame rate is printed and never decides the pass line.
        # 10 frames in 170 ms is 58.8 frames a second, the rate of a build.
        lines = self.probe(self.probe_reply(ms_per_frame=17))
        self.assertEqual(lines[3], "frame rate: 58.8 frames a second (10 frames in "
                                   "170 ms of wall time); not part of the pass line")
        self.assertTrue(lines[-1].startswith("PASS"))

    def test_a_read_back_that_never_reads_pressed_fails(self):
        lines = self.probe(self.probe_reply(green=False, engine_green=True))
        self.assertIn("Green read-back: never read pressed", lines)
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "read-back (Green never read pressed)")

    def test_any_button_alone_does_not_pass_the_read_back(self):
        lines = self.probe(self.probe_reply(green=False, any_button=True))
        self.assertIn("any_button: first read pressed on frame 1001 "
                      "(frames after the down frame: 1)", lines)
        self.assertTrue(lines[-1].startswith("FAIL"))

    def test_a_hook_left_in_fails(self):
        lines = self.probe(self.probe_reply(hook_out=False))
        self.assertIn("hook_out: False (GameManager.Update still in, the input event still "
                      "in, the engine update still in)", lines)
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "hook (not out after the probe: GameManager.Update still "
                                    "in, the input event still in, the engine update still in)")

    def test_a_hook_out_that_is_not_true_fails_even_with_each_out(self):
        hooks = {"update": True, "engine": True, "input_event": True}
        lines = self.probe(self.probe_reply(hook_out=False, hooks_out=hooks))
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "hook (not out after the probe: hook_out is not true)")

    def test_a_failure_fails_and_is_printed(self):
        lines = self.probe(self.probe_reply(failure="after 7 frames: Error: access violation"))
        self.assertIn("failure: after 7 frames: Error: access violation", lines)
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "fault (after 7 frames: Error: access violation)")

    def test_every_failed_part_is_named(self):
        lines = self.probe(self.probe_reply(skip_at=5, green=False, hook_out=False,
                                            failure="boom"))
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "frame steps (1 of 10 did not rise by exactly 1); "
                                    "read-back (Green never read pressed); "
                                    "hook (not out after the probe: GameManager.Update still "
                                    "in, the input event still in, the engine update still "
                                    "in); fault (boom); "
                                    "engine read-back (Green never read pressed at the "
                                    "engine mark)")

    def test_a_reply_with_no_rows_fails(self):
        reply = {**self.probe_reply(), "frames": [], "events": [], "engine": [],
                 "down_frame": None, "up_frame": None}
        lines = self.probe(reply)
        self.assertEqual(lines[-1], "FAIL against the frame probe's pass line: "
                                    "too few rows to check the frame steps; "
                                    "read-back (the press was never written); "
                                    "write place (made at no mark, not only at "
                                    "GameManager.Update); "
                                    "mark order (no marks)")

    def test_more_than_five_seconds_is_refused_before_anything_is_sent(self):
        tools = self.set_up()
        sent = len(self.posted())
        self.assertEqual(tools.ch_kit_frame_probe(5.001),
                         "seconds is at most 5 (FRAME_PROBE_SECONDS), not 5.001")
        self.assertEqual(tools.ch_kit_frame_probe(60),
                         "seconds is at most 5 (FRAME_PROBE_SECONDS), not 60")
        for bad in (0, -1, True, "5", float("nan")):
            self.assertEqual(tools.ch_kit_frame_probe(bad),
                             f"seconds is a number above 0, not {bad!r}")
        self.assertEqual(len(self.posted()), sent)
        self.assertNotIn("find clock", self.events)

    def test_refused_before_setup_and_while_a_play_session_runs(self):
        tools = self.tools()
        self.assertEqual(tools.ch_kit_frame_probe(5, self.UPDATE), K.NOT_SET_UP)
        tools = self.set_up()
        sent = len(self.posted())
        self.game.play = {"last_row": None, "press_count": 0, "stop": None}
        self.assertEqual(tools.ch_kit_frame_probe(5, self.UPDATE), K.PLAY_RUNNING)
        self.assertEqual(len(self.posted()), sent)
        self.assertNotIn("find clock", self.events)

    def test_no_engine_found_is_said_and_nothing_is_sent(self):
        tools = self.set_up()
        sent = len(self.posted())

        def no_engine():
            raise RuntimeError("no song is playing")

        tools._find_clock = no_engine
        self.assertEqual(tools.ch_kit_frame_probe(5, self.UPDATE),
                         "frame probe: no engine found: RuntimeError: no song is playing")
        self.assertEqual(len(self.posted()), sent)

    def test_a_probe_with_no_reply_ends_at_its_cap(self):
        tools = self.set_up([None])
        self.assertEqual(tools.ch_kit_frame_probe(2.5, self.UPDATE),
                         "frame probe failed: no reply to the frame_probe request within the "
                         "cap of 3.5 s (seconds plus KIT_PRESS_CAP_S)")


class FakeListenAgent:
    """The frida_attach.LiveAgent parts GamePlayer uses: listen, alive and
    request."""

    def __init__(self, reply=None):
        self.listener = None
        self.listened = []
        self.alive = True
        self.requests = []
        # What request answers: a reply, or an exception it raises.
        self.reply = {"ok": True} if reply is None else reply

    def listen(self, listener):
        self.listened.append(listener)
        self.listener = listener

    def request(self, message, cap_s):
        self.requests.append((message, cap_s))
        if isinstance(self.reply, BaseException):
            raise self.reply
        return self.reply


class GamePlayerTest(unittest.TestCase):
    def test_events_queue_in_the_order_the_agent_sent_them(self):
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        first = {"kind": K.EVENT_SKIPPED, "seqs": [], "count": 0, "clock_ms": 0.0}
        batch = [{"kind": K.EVENT_SENT, "seq": 0}, {"kind": K.EVENT_DROPPED, "seq": 1}]
        last = {"kind": K.EVENT_STOP, "reason": K.STOP_REASON_DONE}
        agent.listener(first)
        agent.listener({"type": K.PLAY_EVENTS_TYPE, "events": batch})
        agent.listener({"type": "log", "line": "not an event"})
        agent.listener(last)
        got = []
        while not player.events.empty():
            got.append(player.events.get_nowait())
        self.assertEqual(got, [first, *batch, last])

    def test_a_batch_with_an_error_queues_the_error_after_its_events(self):
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        agent.listener({"type": K.PLAY_EVENTS_TYPE, "events": [],
                        "error": "the stall check failed: boom"})
        self.assertEqual(player.events.get_nowait(),
                         {"kind": K.EVENT_ERROR, "error": "the stall check failed: boom"})
        self.assertTrue(player.events.empty())

    def test_frame_clock_logs_queue_apart_from_the_events_in_their_order(self):
        # A log with its binary data, as LiveAgent hands it on, and an
        # agent's error log: both go to frame_clocks, none to events.
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        log = {"type": K.FRAME_CLOCK_TYPE, K.FRAME_CLOCK_COUNT: 0,
               K.FRAME_CLOCK_LAYOUT_KEY: K.FRAME_CLOCK_LAYOUT, K.FA.PAYLOAD_DATA: b""}
        failed = {"type": K.FRAME_CLOCK_TYPE, K.FRAME_CLOCK_ERROR: "boom"}
        stop = {"kind": K.EVENT_STOP, "reason": K.STOP_REASON_DONE}
        agent.listener({"type": K.PLAY_EVENTS_TYPE, "events": [stop]})
        agent.listener(log)
        agent.listener(failed)
        self.assertEqual(player.events.get_nowait(), stop)
        self.assertTrue(player.events.empty())
        self.assertEqual([player.frame_clocks.get_nowait(), player.frame_clocks.get_nowait()],
                         [log, failed])

    def test_drop_frame_clocks_forgets_the_queued_logs_and_keeps_the_events(self):
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        agent.listener({"type": K.FRAME_CLOCK_TYPE, K.FRAME_CLOCK_ERROR: "late"})
        agent.listener({"kind": K.EVENT_SKIPPED, "seqs": [], "count": 0, "clock_ms": 0.0})
        player.drop_frame_clocks()
        self.assertTrue(player.frame_clocks.empty())
        self.assertFalse(player.events.empty())
        player.drop_frame_clocks()

    def test_post_waits_the_press_cap_and_close_stops_the_listener(self):
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        message = K.stop_play_message()
        self.assertEqual(player.post(message), {"ok": True})
        self.assertEqual(agent.requests, [(message, K.KIT_PRESS_CAP_S)])
        self.assertTrue(player.alive())
        agent.alive = False
        self.assertFalse(player.alive())
        player.close()
        self.assertIsNone(agent.listened[-1])

    def test_a_play_message_waits_the_run_cap_and_a_stop_still_the_press_cap(self):
        # The run's cap is a number the run hands in; the kit agent takes the
        # whole schedule before it answers the play, so that reply waits it.
        run_cap_s = K.KIT_PRESS_CAP_S * 40
        agent = FakeListenAgent()
        player = K.GamePlayer(agent, play_cap_s=run_cap_s)
        play = K.play_message([], clock_addr=1, score_addr=2, score_delay_ms=0.0,
                              start_lead_ms=0.0, cap_ms=0.0, stall_ms=0.0, jump_back_ms=0.0)
        stop = K.stop_play_message()
        player.post(play)
        player.post(stop)
        self.assertEqual(agent.requests, [(play, run_cap_s), (stop, K.KIT_PRESS_CAP_S)])

    def test_a_player_built_with_no_run_cap_waits_the_press_cap_for_a_play(self):
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        play = K.play_message([], clock_addr=1, score_addr=2, score_delay_ms=0.0,
                              start_lead_ms=0.0, cap_ms=0.0, stall_ms=0.0, jump_back_ms=0.0)
        player.post(play)
        self.assertEqual(agent.requests, [(play, K.KIT_PRESS_CAP_S)])

    @staticmethod
    def _play():
        return K.play_message([], clock_addr=1, score_addr=2, score_delay_ms=0.0,
                              start_lead_ms=0.0, cap_ms=0.0, stall_ms=0.0, jump_back_ms=0.0)

    def test_play_replied_is_set_by_the_play_reply_and_by_no_other(self):
        # A held run releases the song on this event, so only the kit
        # agent's answer to the play message may set it.
        agent = FakeListenAgent()
        player = K.GamePlayer(agent)
        player.post(K.stop_play_message())
        self.assertFalse(player.play_replied.is_set())
        player.post(self._play())
        self.assertTrue(player.play_replied.is_set())

    def test_a_play_that_gets_no_reply_does_not_set_play_replied(self):
        agent = FakeListenAgent(reply=FA.ReadFailed(FA.END_CAP, "no reply"))
        player = K.GamePlayer(agent)
        with self.assertRaises(FA.ReadFailed):
            player.post(self._play())
        self.assertFalse(player.play_replied.is_set())

    def test_engine_by_path_asks_the_agent_and_reads_its_address(self):
        engine = 0x1F2E3D4C5B0
        agent = FakeListenAgent(reply={"engine": f"{engine:#x}", "game_manager": "0x10",
                                       "player": "0x20", "frame": 7})
        player = K.GamePlayer(agent)
        self.assertEqual(player.engine_by_path(), engine)
        # The message carries the agent's own wait for the next Update, and
        # the request waits that plus the press cap for the reply.
        self.assertEqual(agent.requests, [(K.engine_by_path_message(),
                                           K.watch_cap_s(K.KIT_PRESS_CAP_S))])
        message = K.engine_by_path_message()
        self.assertEqual(message["type"], K.ENGINE_BY_PATH_TYPE)
        self.assertGreater(K.watch_cap_s(K.KIT_PRESS_CAP_S), message["cap_s"])

    def test_engine_by_path_with_no_address_in_the_reply_raises_valueerror(self):
        for reply in ({"ok": True}, {"engine": "not hex"}):
            with self.subTest(reply=reply):
                player = K.GamePlayer(FakeListenAgent(reply=reply))
                with self.assertRaises(ValueError) as caught:
                    player.engine_by_path()
                self.assertIn("engine_by_path", str(caught.exception))

    def test_engine_by_path_passes_a_failed_request_on(self):
        player = K.GamePlayer(FakeListenAgent(reply=FA.ReadFailed(FA.END_CAP, "no reply")))
        with self.assertRaises(FA.ReadFailed):
            player.engine_by_path()

    def test_pad_read_posts_the_file_whole_and_hands_the_reply_back(self):
        block = K.load_pad_read()
        reply = {"pad_path_byte": 0, "timed_list": "0", "player_class": "DrumsPlayer",
                 "game_manager": "10", "player": "20", "frame": 7}
        agent = FakeListenAgent(reply=reply)
        self.assertEqual(K.GamePlayer(agent).pad_read(block), reply)
        # The same waits as engine_by_path: the agent's own for the next
        # Update, and that plus the press cap for the reply.
        self.assertEqual(agent.requests, [(K.pad_read_message(block),
                                           K.watch_cap_s(K.KIT_PRESS_CAP_S))])
        message = K.pad_read_message(block)
        self.assertEqual(message["type"], K.PAD_READ_TYPE)
        self.assertIs(message["block"], block)


class PadReadLineTest(unittest.TestCase):
    """kit_tools.pad_read_line: what the kit agent's pad_read reply says,
    in words (IN-118 for the byte, IN-115 for the list)."""

    @staticmethod
    def _reply(byte, timed):
        return {"pad_path_byte": byte, "timed_list": timed, "player_class": "DrumsPlayer",
                "game_manager": "10", "player": "2a0", "frame": 7}

    def test_each_of_the_four_combinations_names_its_path_and_its_list(self):
        block = K.load_pad_read()
        byte_at = block["pad_path_byte"]["offset"]
        list_at = block["timed_list"]["offset"]
        for byte, timed in ((0, "0"), (0, "1f2e3d40"), (1, "0"), (1, "1f2e3d40")):
            with self.subTest(byte=byte, timed=timed):
                line = K.pad_read_line(self._reply(byte, timed), block)
                if byte:
                    # GetButton is a prefix of GetButtonDown, so the set byte
                    # is checked to name the one and never the other.
                    self.assertIn(f"byte +{byte_at} is 1, set: slot 53 reads the pads with "
                                  "GetButton ", line)
                    self.assertNotIn("GetButtonDown", line)
                else:
                    self.assertIn(f"byte +{byte_at} is 0, clear: slot 53 reads the pads with "
                                  "GetButtonDown", line)
                if timed == "0":
                    self.assertIn(f"the timed list at +{list_at} is null", line)
                    self.assertNotIn("not null", line)
                else:
                    self.assertIn(f"the timed list at +{list_at} is not null, 0x1f2e3d40", line)

    def test_the_read_probe_answers_the_read_the_pad_read_names(self):
        # A clear byte is the GetButtonDown path and a set one the GetButton
        # path, and the probe answers that same read.
        self.assertEqual(K.read_probe_answer(K.pad_read_of(self._reply(0, "0"))),
                         "GetButtonDown")
        self.assertEqual(K.read_probe_answer(K.pad_read_of(self._reply(1, "0"))), "GetButton")

    def test_any_byte_but_zero_is_the_getbutton_path(self):
        # Slot 53's test is a compare with 0 and a jne (the listing line
        # pad_read.json's read_at names), so any set value takes GetButton.
        for byte in (1, 0x80, 0xFF):
            with self.subTest(byte=byte):
                pad = K.pad_read_of(self._reply(byte, "0"))
                self.assertTrue(pad.get_button)
                self.assertEqual(pad.path_byte, byte)
        self.assertFalse(K.pad_read_of(self._reply(0, "0")).get_button)

    def test_a_reply_lacking_either_field_raises_and_never_reads_as_a_default(self):
        block = K.load_pad_read()
        for field in K.PAD_READ_FIELDS:
            for how in ("absent", "null"):
                reply = self._reply(0, "0")
                if how == "absent":
                    del reply[field]
                else:
                    reply[field] = None
                with self.subTest(field=field, how=how):
                    with self.assertRaises(ValueError) as caught:
                        K.pad_read_line(reply, block)
                    self.assertIn(f"holds no {field}", str(caught.exception))

    def test_a_field_of_the_wrong_kind_raises(self):
        for reply in (self._reply(True, "0"), self._reply(256, "0"), self._reply(-1, "0"),
                      self._reply("0", "0"), self._reply(0, "not hex")):
            with self.subTest(reply=reply):
                with self.assertRaises(ValueError):
                    K.pad_read_of(reply)

    def test_each_offset_in_the_file_is_the_one_its_listing_line_reads(self):
        # pad_read.json names the listing line each offset was read from; that
        # line must address the player at that offset.
        block = K.load_pad_read()
        for key, cite in (("pad_path_byte", "read_at"), ("pad_path_byte", "stored_at"),
                          ("timed_list", "read_at")):
            path, line_no = block[key][cite].rsplit(":", 1)
            with open(os.path.join(_REPO_ROOT, path), encoding="utf-8") as f:
                line = f.read().splitlines()[int(line_no) - 1]
            with self.subTest(key=key, cite=cite):
                self.assertIn(f"+ {block[key]['offset'].lower()}]", line)


class ReadProbeTest(Rig):
    """ch_kit_read_probe and read_probe_lines, task FT2 of
    docs/superpowers/plans/2026-11-26-frame-tied-press.md: one pad answered
    inside the drums player's pad read, judged against LS3's pass line."""

    @staticmethod
    def pad_reply(byte=0, timed="0"):
        """A pad_read reply in kit.ts's shape (kit.ts's padRead)."""
        return {"pad_path_byte": byte, "timed_list": timed, "player_class": "DrumsPlayer",
                "game_manager": "10", "player": "2a0", "frame": 7}

    @staticmethod
    def probe_reply(scores, answered, frames=None, in_frame=None, reads=None,
                    answer_read="GetButtonDown", button_answers=2, failure=None,
                    hooks_out=True, unhook_error=None, done=True):
        """A read_probe reply in kit.ts's shape (kit.ts's readProbe, rows as
        padread.ts's ReadProbe logs them): one row per score in `scores`,
        a read each, frame 2000 on and 4 ms apart unless `frames` gives the
        frames; `answered` holds the row indexes answered, each with
        `button_answers` Rewired button reads answered. `in_frame` gives
        each row's read count in its frame, 1 for all when not given."""
        n = len(scores)
        frames = list(range(2000, 2000 + n)) if frames is None else frames
        in_frame = [1] * n if in_frame is None else in_frame
        rows = [{"read": 40 + i, "frame": frames[i], "read_in_frame": in_frame[i],
                 "clock_ms": 10_000 + 4 * i, "score": scores[i], "answered": i in answered,
                 "button_answers": button_answers if i in answered else 0,
                 "axis_answers": 1 if i in answered else 0, "thread": 7} for i in range(n)]
        return {"refused": None, "entry_found": "4C 8B DC 4D 89 43 18 53 41 55",
                "entry_expect": "4C 8B DC 4D 89 43 18 53 41 55", "hooked": True,
                "slot53": "7ffb2033a880", "seconds": 3, "wall_ms": 812,
                "answer_read": answer_read, "action": 1, "axis": 1.0, "at_ms": 10_010,
                "reads": len(answered) if reads is None else reads, "context_reads": 50,
                "done": done, "failure": failure, "unhook_error": unhook_error,
                "hooks_out": hooks_out, "install_frame": 1990, "end_frame": 2100,
                "reads_seen": 160, "rows": rows}

    def lines(self, reply, byte=0):
        pad = K.pad_read_of(self.pad_reply(byte))
        return K.read_probe_lines(reply, pad, "the pad read's line", "rows saved to X")

    def probe(self, replies, **kw):
        tools = self.set_up(replies)
        args = {"pad": "red", "at_ms": 10_010, "reads": 2, "seconds": 3, **kw}
        return tools.ch_kit_read_probe(**args).splitlines()

    def test_a_rise_on_the_next_read_passes_and_one_read_later_fails(self):
        # The first answered read is row 3. The score read as row 4 began
        # holds the judge of row 3's press when it was judged in its own
        # update; a rise only at row 5 is a judge one read late.
        on_time = self.lines(self.probe_reply([100, 100, 100, 100, 150, 150, 150], {3}))
        self.assertIn("score: rose from 100 to 150 between the first answered read and the "
                      "next read", on_time)
        self.assertTrue(on_time[-1].startswith("PASS against the read probe's pass line"),
                        on_time[-1])
        late = self.lines(self.probe_reply([100, 100, 100, 100, 100, 150, 150], {3}))
        self.assertIn("score: did not rise by the next read; it rose only 2 reads after the "
                      "first answered read", late)
        self.assertTrue(late[-1].startswith("FAIL against the read probe's pass line"), late[-1])
        self.assertIn("score rise (2 reads late, not the next read)", late[-1])

    def test_a_frame_with_two_pad_reads_fails(self):
        # Rows 1 and 2 share frame 2001, the second read of that frame: slot
        # 53 ran twice in one frame, which IN-115 says it does not when the
        # timed list is null (P14).
        reply = self.probe_reply([100, 100, 100, 100, 150, 150], {3},
                                 frames=[2000, 2001, 2001, 2002, 2003, 2004],
                                 in_frame=[1, 1, 2, 1, 1, 1])
        lines = self.lines(reply)
        self.assertIn("frame 2001 holds 2 pad reads", lines)
        self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])
        self.assertIn("one pad read per frame (1 frames with more than one", lines[-1])

    def test_a_frame_with_no_pad_read_fails(self):
        reply = self.probe_reply([100, 100, 100, 100, 150, 150], {3},
                                 frames=[2000, 2001, 2003, 2004, 2005, 2006])
        lines = self.lines(reply)
        self.assertIn("frames 2002 to 2002 hold no pad read", lines)
        self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])

    def test_two_answered_reads_count_their_hits_against_in_119(self):
        # Rows 3 and 4 are answered. On the GetButtonDown path each answered
        # read is a press of its own, so two reads give two hits; on the
        # GetButton path the second read is still held, so they give one.
        both = [100, 100, 100, 100, 150, 200, 200]
        first_only = [100, 100, 100, 100, 150, 150, 150]
        cases = (
            (0, both, "hits: 2 counted on the 2 answered reads; IN-119 gives 2 for 2 reads "
                      "in a row on the GetButtonDown path", True),
            (0, first_only, "hits: 1 counted on the 2 answered reads; IN-119 gives 2 for 2 "
                            "reads in a row on the GetButtonDown path", False),
            (1, both, "hits: 2 counted on the 2 answered reads; IN-119 gives 1 for 2 reads "
                      "in a row on the GetButton path", False),
            (1, first_only, "hits: 1 counted on the 2 answered reads; IN-119 gives 1 for 2 "
                            "reads in a row on the GetButton path", True),
        )
        for byte, scores, hits_line, passes in cases:
            with self.subTest(byte=byte, scores=scores):
                answer = "GetButton" if byte else "GetButtonDown"
                lines = self.lines(self.probe_reply(scores, {3, 4}, answer_read=answer), byte)
                self.assertIn(hits_line, lines)
                if passes:
                    self.assertTrue(lines[-1].startswith("PASS"), lines[-1])
                else:
                    self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])
                    self.assertIn("hits (", lines[-1])

    def test_an_answered_read_that_rewired_was_never_asked_fails(self):
        # The pad's action was never read on the answered call, so nothing
        # was answered there, whatever the score did.
        lines = self.lines(self.probe_reply([100, 100, 100, 100, 150, 150], {3},
                                            button_answers=0))
        self.assertIn("read 43: slot 53 never asked GetButtonDown for action 1", lines)
        self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])

    def test_no_answered_read_fails(self):
        lines = self.lines(self.probe_reply([100] * 6, set(), reads=2))
        self.assertIn("answered reads: none; no pad read came at or past at_ms while the probe "
                      "ran", lines)
        self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])

    def test_a_hook_left_in_or_a_fault_fails(self):
        scores = [100, 100, 100, 100, 150, 150]
        for kw, part in (({"hooks_out": False}, "hooks (not all out)"),
                         ({"unhook_error": "Error: x"}, "unhook (Error: x)"),
                         ({"failure": "in GetAxis: y"}, "fault (in GetAxis: y)")):
            with self.subTest(kw=kw):
                lines = self.lines(self.probe_reply(scores, {3}, **kw))
                self.assertTrue(lines[-1].startswith("FAIL"), lines[-1])
                self.assertIn(part, lines[-1])

    def test_the_probe_sends_the_pad_read_then_the_read_probe(self):
        # The pad read comes first and names the read; red is bound to action
        # 1 (KIT_BINDINGS), pressed at the plain gem's axis value.
        for byte, answer in ((0, "GetButtonDown"), (1, "GetButton")):
            with self.subTest(byte=byte):
                reply = self.probe_reply([100, 100, 100, 100, 150, 200, 200], {3, 4},
                                         answer_read=answer)
                self.events.clear()
                lines = self.probe([self.pad_reply(byte), reply])
                block = K.load_pad_read()
                self.assertEqual(self.posted()[-2], {"type": "pad_read", "block": block,
                                                     "cap_s": K.KIT_PRESS_CAP_S})
                self.assertEqual(self.posted()[-1], {
                    "type": "read_probe", "block": block, "answer_read": answer, "action": 1,
                    "axis": K.pad_axis(K.DYNAMIC_NONE), "at_ms": 10_010, "reads": 2,
                    "context_reads": K.READ_PROBE_CONTEXT_READS,
                    "clock_addr": self.CLOCK_ADDR, "score_addr": self.SCORE_ADDR,
                    "seconds": 3, "cap_s": 3 + K.KIT_PRESS_CAP_S})
                self.assertEqual(self.events.count("find addresses"), 1)
                self.assertTrue(lines[0].startswith("pad read: player DrumsPlayer"), lines[0])
                self.assertTrue(os.path.isfile(os.path.join(self.tmp, "read_probe-1.json")))
                os.remove(os.path.join(self.tmp, "read_probe-1.json"))

    def test_the_probe_refuses_with_nothing_hooked_when_slot_53_starts_otherwise(self):
        # The agent reads slot 53's first bytes at pad_read.json's RVA and
        # hooks nothing when they are not the file's. The message carries
        # both from the file, and a refusal prints no verdict.
        block = K.load_pad_read()
        refusal = {"refused": "slot 53 at 0x7ffb2033a880 starts E9 00 11 22 33 43 18 53 41 55, "
                              f"not the {block['slot53_entry_expect']} pad_read.json lists; "
                              "nothing hooked",
                   "entry_found": "E9 00 11 22 33 43 18 53 41 55",
                   "entry_expect": block["slot53_entry_expect"], "hooked": False}
        lines = self.probe([self.pad_reply(0), refusal])
        sent = self.posted()[-1]
        self.assertEqual(sent["block"]["slot53_rva"], block["slot53_rva"])
        self.assertEqual(sent["block"]["slot53_entry_expect"], block["slot53_entry_expect"])
        self.assertEqual(lines[-1], f"refused: {refusal['refused']}")
        self.assertFalse(any(line.startswith(("PASS", "FAIL")) for line in lines), lines)

    def test_a_pad_read_reply_without_a_field_stops_before_the_probe(self):
        reply = self.pad_reply(0)
        del reply["pad_path_byte"]
        lines = self.probe([reply])
        self.assertTrue(lines[0].startswith("read probe stopped at the pad read, nothing "
                                            "hooked:"), lines)
        self.assertNotIn("read_probe", [m["type"] for m in self.posted()])

    def test_arguments_outside_their_range_are_refused_before_any_message(self):
        tools = self.set_up()
        before = len(self.posted())
        for kw, want in (
                ({"pad": "kick"}, "pad is one of " + ", ".join(K.READ_PROBE_PADS)
                 + ", not 'kick'"),
                ({"at_ms": -1}, "at_ms is a song time in ms of 0 or more, not -1"),
                ({"reads": 0}, "reads is a whole number of 1 or more, not 0"),
                ({"reads": True}, "reads is a whole number of 1 or more, not True"),
                ({"seconds": K.FRAME_PROBE_SECONDS + 1},
                 f"seconds is at most {K.FRAME_PROBE_SECONDS:g} (FRAME_PROBE_SECONDS), "
                 f"not {K.FRAME_PROBE_SECONDS + 1!r}")):
            with self.subTest(kw=kw):
                args = {"pad": "red", "at_ms": 10_010, "reads": 2, "seconds": 3, **kw}
                self.assertEqual(tools.ch_kit_read_probe(**args), want)
        self.assertEqual(len(self.posted()), before)

    def test_the_probe_needs_the_kit(self):
        tools = self.tools()
        self.assertEqual(tools.ch_kit_read_probe("red", 10_010, 2, 3), K.NOT_SET_UP)

    def test_every_pad_is_bound_to_one_of_slot_53s_pad_actions(self):
        # Slot 53 reads the pads on the GetButtonDown path with actions 1, 2,
        # 3, 0, 0x25, 0x26 and 0x27 (drums_input_source.asm lines 58 to 148,
        # IN-118); each pad the probe takes is bound to one of them.
        actions = {K.KIT_BINDINGS[K.KIT_ELEMENTS[p].id][0] for p in K.READ_PROBE_PADS}
        self.assertEqual(actions, {1, 2, 3, 0, 0x25, 0x26, 0x27})


class GamePlayerFromKitTest(Rig):
    def test_the_kit_tools_player_is_none_until_setup_and_then_listens(self):
        self.assertIsNone(self.tools().game_player())
        tools = self.set_up()
        player = tools.game_player()
        self.assertIsInstance(player, K.GamePlayer)
        self.assertIsNotNone(tools._agent._listener)
        player.close()
        self.assertIsNone(tools._agent._listener)


class KitPressTest(Rig):
    def test_the_kit_press_reply_rides_into_the_press_row_and_the_log(self):
        tools = self.set_up([PRESS_REPLY])
        press = self.game.kit_source()
        wall = _FakeTime()
        lanes, dynamics = [Lane.GREEN, Lane.KICK], ["none", "none"]
        chords = [play_chart.Chord(7, 0, 1000.0, lanes, dynamics, presses=(play_chart.Press(
            index=7, chart_ms=1000.0, aim_ms=-2.0, lanes=lanes, dynamics=dynamics, axes=None,
            declined=False, rule="plain", window_from_ms=950.0, window_to_ms=1050.0),))]
        # The start read, the fresh read before the press, the read after it.
        score = iter([0, 0, 50])
        result = play_chart.play_chords(
            chords, _FakeSongClock(wall, start_s=0.5), lambda: next(score), press,
            now=wall.now, sleep=wall.sleep, out=io.StringIO(), kit=True)
        self.assertEqual(result.stop, "done")
        self.assertEqual(self.posted()[-1]["elements"],
                         [{"id": 3, "value": 1.0}, {"id": 7, "value": 1.0}])
        row = result.rows[0]
        self.assertEqual((row["down_frame"], row["up_frame"], row["down_ms"], row["up_ms"]),
                         (1200, 1202, 1762600005000, 1762600005013))
        self.assertNotIn("rewrite", row)
        path = os.path.join(self.tmp, "press.csv")
        play_chart.write_press_log(path, result.rows)
        with open(path, encoding="utf-8", newline="") as f:
            table = list(csv.DictReader(f))
        self.assertEqual((table[0]["down_frame"], table[0]["up_ms"]), ("1200", "1762600005013"))
        self.assertIsNotNone(self.game.kit_source())

    def test_a_faulted_kit_press_carries_the_fault_in_its_error(self):
        self.set_up([{**SETUP_FAULT, "error": "press failed: Error: access violation accessing 0x58"}])
        press = self.game.kit_source()
        with self.assertRaises(K.FA.ReadFailed) as caught:
            press([Lane.GREEN])
        lines = str(caught.exception).splitlines()
        self.assertEqual(lines[0], "the agent sent an error: press failed: "
                                   "Error: access violation accessing 0x58")
        self.assertEqual(lines[1], "fault: access-violation at GameAssembly.dll+0x1f557f2 "
                                   "(0x7ffb21f557f2), read of 0x58")
        self.assertEqual(caught.exception.reason, K.FA.END_AGENT_ERROR)
        self.assertEqual(caught.exception.reply["fault"]["type"], "access-violation")

    def test_a_kit_press_error_with_no_fault_is_raised_unchanged(self):
        self.set_up([{"error": "press failed: boom"}])
        with self.assertRaises(K.FA.ReadFailed) as caught:
            self.game.kit_source()([Lane.GREEN])
        self.assertEqual(str(caught.exception), "the agent sent an error: press failed: boom")

    def test_no_kit_press_before_setup(self):
        self.tools()
        self.assertIsNone(self.game.kit_source())


def _press(**kw):
    """A play_chart.Press of chord 7 at 1000 ms on the green pad, with the
    given fields changed."""
    fields = dict(index=7, chart_ms=1000.0, aim_ms=0.0, lanes=[Lane.GREEN],
                  dynamics=["none"], axes=None, declined=False, rule="plain")
    return play_chart.Press(**{**fields, **kw})


# Names an entry carried before the schedule spoke in judge times.
_RETIRED_ENTRY_KEYS = ("last_send_ms", "after_ms", "before_end_ms", "lead_ms")


class PlayEntryTest(unittest.TestCase):
    def test_a_plain_press_sends_its_judge_target_band_and_window(self):
        band = {"from_ms": 914.0, "to_ms": 1086.0, "from_strict": False}
        entry = K.play_entry(3, _press(aim_ms=-2.0, band=band, window_from_ms=914.0,
                                       window_to_ms=1086.0), None)
        self.assertEqual(entry["seq"], 3)
        self.assertEqual(entry["index"], 7)
        # The judge target is the chord's time plus the press's aim.
        self.assertEqual(entry["at_ms"], 998.0)
        self.assertEqual(entry["band"], band)
        self.assertEqual((entry["window_from_ms"], entry["window_to_ms"]), (914.0, 1086.0))
        self.assertIsNone(entry["after_seq"])
        self.assertNotIn("no_frame_aim_ms", entry)
        for key in _RETIRED_ENTRY_KEYS:
            self.assertNotIn(key, entry)

    def test_a_press_with_no_band_or_window_sends_neither(self):
        entry = K.play_entry(0, _press(), None)
        self.assertEqual(entry["at_ms"], 1000.0)
        for key in ("band", "window_from_ms", "window_to_ms", "no_frame_aim_ms"):
            self.assertNotIn(key, entry)

    def test_a_banded_press_with_a_plain_fallback_sends_where_it_goes_when_no_frame_lands(self):
        # A squeeze-in: its band ends at the Star Power end, and with no frame
        # in it the press goes plain, at its fallback's aim.
        band = {"from_ms": 914.0, "to_ms": 990.0, "from_strict": False}
        press = _press(aim_ms=-38.0, band=band, window_from_ms=914.0, window_to_ms=1086.0,
                       fallback={"action": play_chart.FALLBACK_PLAIN, "aim_ms": 0.0})
        entry = K.play_entry(1, press, None)
        self.assertEqual(entry["at_ms"], 962.0)
        self.assertEqual(entry["no_frame_aim_ms"], 1000.0)
        self.assertEqual(entry["no_frame_aim_ms"], press.no_frame_aim_ms)

    def test_a_later_group_names_the_seq_it_follows_and_no_gap(self):
        entry = K.play_entry(5, _press(group=1, follows=0), 4)
        self.assertEqual(entry["after_seq"], 4)
        for key in _RETIRED_ENTRY_KEYS:
            self.assertNotIn(key, entry)


class PressEventFieldsTest(unittest.TestCase):
    def test_a_press_event_carries_the_frame_picks_three_columns(self):
        # The press log's frame step, predicted judge time and real judge
        # time come from the event's fields of the same names.
        for column in overlay_logs.FRAME_PICK_PRESS_COLUMNS:
            self.assertIn(column, K.PRESS_EVENT_FIELDS)
        self.assertEqual(len(overlay_logs.FRAME_PICK_PRESS_COLUMNS), 3)

    def test_a_press_event_says_whether_a_frame_landed_in_its_band(self):
        self.assertIn("no_frame_in_band", K.PRESS_EVENT_FIELDS)
        self.assertIn("judged_in_band", K.PRESS_EVENT_FIELDS)
        self.assertEqual(K.NOTE_NO_FRAME_IN_BAND, "no_frame_in_band")
        self.assertNotEqual(K.NOTE_NO_FRAME_IN_BAND, K.NOTE_RETIME_MISSED)

    def test_each_note_word_is_its_own(self):
        # A row's agent_note joins its words with spaces and a reader tells
        # the causes apart by word, so no word may equal another or hold a
        # space.
        words = (K.NOTE_RETIME_MISSED, K.NOTE_NO_FRAME_IN_BAND, K.NOTE_BAND_EMPTIED_BY_READ)
        self.assertEqual(len(set(words)), len(words))
        for word in words:
            self.assertNotIn(" ", word)


class StatusTest(Rig):
    def test_the_frame_rate_comes_from_two_reads_one_second_apart(self):
        later = {**STATUS, "frame": 1160, "keyboard_now": False, "mouse_now": False,
                 "kit_exists": True, "kit_id": 7,
                 "players": [{"id": 0, "name": "Player1", "has_keyboard": False,
                              "has_mouse": False}]}
        tools = self.set_up([STATUS, later])
        lines = tools.ch_kit_status().splitlines()
        self.assertEqual(self.posted()[-2:], [{"type": "status", "tag": "hydra-kit"}] * 2)
        self.assertEqual(lines, [
            "frame: 1160",
            "frame rate: 160.0 frames a second (160 frames in 1.00 s)",
            "game focused: off",
            "ignoreInputWhenAppNotInFocus: on",
            "Keyboard.enabled: off",
            "Mouse.enabled: off",
            "kit: controller 7, tag hydra-kit",
            "player 0 Player1: keyboard off, mouse off",
            "foreground went to the game 0 times so far"])

    def test_no_agent_says_so_and_still_prints_the_foreground_line(self):
        tools = self.tools()
        self.game.fg = None
        self.assertEqual(tools.ch_kit_status().splitlines(), [
            "kit agent: not attached; call ch_kit_setup",
            "foreground: no watch (the server did not start the game)"])


class TeardownTest(Rig):
    def test_teardown_prints_each_check_and_detaches(self):
        tools = self.set_up([TEARDOWN_OK])
        lines = tools.ch_kit_teardown().splitlines()
        self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)
        self.assertEqual(lines, [
            "kit teardown: elements cleared: ok (2 cleared)",
            "kit teardown: kit gone: ok (no controller tagged hydra-kit)",
            "kit teardown: keyboard: ok (Keyboard.enabled true (was true))",
            "kit teardown: mouse: ok (Mouse.enabled true (was true))",
            "kit teardown: switch: ok (ignoreInputWhenAppNotInFocus true (was true))",
            "kit teardown: all checks ok",
            "kit agent: detached"])
        self.assertEqual(self.session.detach_calls, 1)
        self.assertIsNone(self.game.kit_source())

    def test_a_mismatch_is_printed_as_a_failure(self):
        tools = self.set_up([TEARDOWN_MISMATCH])
        lines = tools.ch_kit_teardown().splitlines()
        self.assertIn("kit teardown failed on player 0 flags: Player1: keyboard false "
                      "(was true), mouse false (was false)", lines)
        self.assertIn("kit teardown failed on keyboard: Keyboard.enabled false (was true)", lines)
        self.assertIn("kit teardown: mouse: ok (Mouse.enabled true (was true))", lines)
        self.assertIn("kit teardown: NOT all checks ok; see the lines above", lines)

    def test_a_mouse_mismatch_is_printed_as_a_failure(self):
        tools = self.set_up([TEARDOWN_MOUSE_MISMATCH])
        lines = tools.ch_kit_teardown().splitlines()
        self.assertEqual(lines, [
            "kit teardown: keyboard: ok (Keyboard.enabled true (was true))",
            "kit teardown failed on mouse: Mouse.enabled false (was true)",
            "kit teardown: switch: ok (ignoreInputWhenAppNotInFocus true (was true))",
            "kit teardown: NOT all checks ok; see the lines above",
            "kit agent: detached"])

    def test_refused_while_a_play_session_runs_and_with_nothing_attached(self):
        tools = self.tools()
        self.assertEqual(tools.ch_kit_teardown(), "no kit agent attached; nothing to tear down")
        self.game.play = {"last_row": None, "press_count": 3, "stop": None}
        self.assertEqual(tools.ch_kit_teardown(), K.PLAY_RUNNING)

    def test_the_stop_hook_tears_down_then_detaches(self):
        tools = self.set_up([TEARDOWN_OK])
        self.assertEqual(len(self.game.hooks), 1)
        said = self.game.hooks[0]().splitlines()
        self.assertEqual(self.posted()[-1]["type"], "teardown")
        self.assertEqual(said[-2:], ["kit teardown: all checks ok", "kit agent: detached"])
        self.assertEqual(self.session.detach_calls, 1)
        self.assertIsNone(tools._agent)
        self.assertIsNone(self.game.hooks[0]())


class KitIdTest(Rig):
    """The kit must hold the id the gate asks for; any other is refused."""

    def test_a_kit_at_id_6_passes_and_the_reply_names_all_seven_ids(self):
        tools = self.tools([STATUS, setup_reply()])
        lines = tools.ch_kit_setup().splitlines()
        self.assertIn("placeholders: controllers 0, 1, 2, 3, 4, 5 (6 created)", lines)
        self.assertIn("kit: controller 6, definition 1 (MIDI Drums), tag hydra-kit, created, "
                      "on Player1", lines)
        self.assertEqual(lines[-1], "bindings: all 10 match KIT_BINDINGS")
        self.assertIsNotNone(self.game.kit_source())

    def test_a_kit_at_any_other_id_is_refused_with_the_ids_and_torn_down(self):
        for kit_id in (0, 7):
            with self.subTest(kit_id=kit_id):
                tools = self.tools([STATUS, setup_reply(kit_id=kit_id), TEARDOWN_OK])
                lines = tools.ch_kit_setup().splitlines()
                self.assertIn(f"refused: the kit is controller {kit_id}, not "
                              "KIT_REQUIRED_ID 6; placeholder ids: 0, 1, 2, 3, 4, 5", lines)
                self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)
                self.assertIn("kit teardown: all checks ok", lines)
                self.assertEqual(lines[-1], "kit agent: detached")
                self.assertIsNone(self.game.kit_source())

    def test_a_reply_with_no_kit_id_is_refused_too(self):
        reply = setup_reply()
        del reply["kit"]["id"]
        tools = self.tools([STATUS, reply, TEARDOWN_OK])
        self.assertIn("refused: the kit is controller None, not KIT_REQUIRED_ID 6",
                      tools.ch_kit_setup())
        self.assertEqual(self.posted()[-1], TEARDOWN_MESSAGE)

    def test_the_id_refusal_says_a_new_launch_puts_the_kit_back_on_id_6(self):
        tools = self.tools([STATUS, setup_reply(kit_id=7), TEARDOWN_OK])
        lines = tools.ch_kit_setup().splitlines()
        self.assertIn("only a new launch of the game puts the kit back on id 6: a "
                      "teardown does not reset the game's id counter, so a setup after "
                      "one gets a higher id (docs/clone-hero/07-internals.md, IN-81); "
                      "ch_stop, then ch_start", lines)

    def test_a_setup_on_a_kit_already_set_up_does_not_advise_a_teardown_and_setup(self):
        tools = self.set_up()
        posted = len(self.posted())
        said = tools.ch_kit_setup()
        self.assertEqual(said, "the kit is already set up. ch_kit_teardown takes it "
                         "away, but a setup after that in the same launch is refused, "
                         "because the kit would not be on id 6; start the game again "
                         "(ch_stop, then ch_start) to set it up again")
        self.assertNotIn("call ch_kit_teardown first", said)
        self.assertEqual(len(self.posted()), posted)


# The fake game for KitAgentTest. It reads one case from stdin, loads the
# built kit.js's own code (built_kit_module) with a fake il2cpp bridge, posts
# each message the way Frida would, and prints the replies, every create,
# destroy and AddController call, and the controllers left in the fake game.
# Ids come from a counter that destroying never moves, as the game's does
# (IN-81).
AGENT_DRIVER = """
import { readFileSync } from "node:fs";
const c = JSON.parse(readFileSync(0, "utf8"));
const calls = [];
const live = [];
let nextId = c.first_id ?? 0;
let creates = 0;
// With a case's frame_ms the frame count moves on one frame per frame_ms of
// Node's clock, and every kit write is kept with its frame and time.
const t0 = Date.now();
const frame = () => 1000 + (c.frame_ms ? Math.floor((Date.now() - t0) / c.frame_ms) : 0);
const writes = [];
const keep = (kind) => (id, value) => {
    writes.push([id, value, frame(), Date.now() - t0, kind]);
};
function controller(tag) {
    const made = obj({SetAxisValueById: keep("axis"), SetButtonValueById: keep("button")},
                     {id: nextId++});
    made.tag = tag;
    live.push(made);
    return made;
}
function obj(methods, fields = {}) {
    return {
        handle: 1,
        isNull: () => false,
        method(name) {
            if (!(name in methods)) { throw new Error(`the fake has no method ${name}`); }
            const m = {
                invoke: (...args) => methods[name](...args), overload: () => m,
                virtualAddress: {isNull: () => false}, parameters: [],
                returnType: {fridaAlias: "void"}, handle: 2,
            };
            return m;
        },
        field: (name) => ({value: fields[name]}),
    };
}
const list = (xs) => obj({get_Count: () => xs.length, get_Item: (i) => xs[i]});
const flag = (get, set, value) => {
    const state = {value};
    return {[get]: () => state.value, [set]: (v) => { state.value = v; }};
};
const device = () => obj(flag("get_enabled", "set_enabled", true));
const devices = {keyboard: device(), mouse: device()};
function player(id, name) {
    const maps = obj({LoadMap() {}, GetMaps: () => list([])});
    const pc = obj({
        ...flag("get_hasKeyboard", "set_hasKeyboard", true),
        ...flag("get_hasMouse", "set_hasMouse", false),
        AddController(ctl) { calls.push(["add", ctl.field("id").value, name]); },
        RemoveController(ctl) { calls.push(["remove", ctl.field("id").value, name]); },
    }, {maps});
    return obj({get_id: () => id, get_name: () => ({isNull: () => false, content: name})},
               {controllers: pc});
}
const players = [player(9999999, "System"), player(0, "Player1")];
const helper = obj({
    get_Keyboard: () => devices.keyboard,
    get_Mouse: () => devices.mouse,
    GetFirstCustomControllerWithTag: (s) => live.find((x) => x.tag === s.content) ?? null,
    CreateCustomController(definition, s) {
        creates += 1;
        calls.push(["create", definition, s.content]);
        if (creates === c.fail_on_create) { throw new Error("create failed"); }
        return controller(s.content);
    },
    DestroyCustomController(ctl) {
        const id = ctl.field("id").value;
        calls.push(["destroy", id]);
        if ((c.stuck ?? []).includes(id)) { return false; }
        live.splice(live.indexOf(ctl), 1);
        return true;
    },
});
const cfg = obj(flag("get_ignoreInputWhenAppNotInFocus",
                     "set_ignoreInputWhenAppNotInFocus", true));
const classes = {
    "Rewired.ReInput": obj({
        get_configuration: () => cfg, get_controllers: () => helper,
        get_players: () => obj({get_AllPlayers: () => list(players)}),
    }),
    "Rewired.ControllerType": obj({}, {Custom: 20}),
    "UnityEngine.Time": obj({get_frameCount: frame}),
    "UnityEngine.Application": obj({get_isFocused: () => false}),
};
for (const tag of c.already_there ?? []) { controller(tag); }
let handler = null;
let answered = null;
globalThis.Il2Cpp = {
    domain: {assembly: () => ({image: {class: (name) => classes[name]}})},
    string: (content) => ({content, isNull: () => false}),
    perform: async (fn) => fn(),
    toFridaValue: (v) => v,
    ValueType: class {},
};
globalThis.NativeFunction = function () { return () => {}; };
globalThis.NativePointer = class {};
globalThis.recv = (fn) => { handler = fn; };
globalThis.send = (reply) => { answered(reply); };
await import(%(kit_url)s);
const replies = [];
for (const [i, m] of c.messages.entries()) {
    for (let tries = 0; handler === null && tries < 1000; tries++) {
        await new Promise((go) => setImmediate(go));
    }
    const fn = handler;
    handler = null;
    replies.push(await new Promise((go) => { answered = go; fn({...m, id: i}); }));
}
console.log(JSON.stringify({replies, calls, writes, live: live.map((x) => x.tag)}));
"""
NODE = shutil.which("node")
# One driver run is a fresh Node start; this is its stop.
NODE_CAP_S = 30
# The built kit agent the game loads; the Node tests run this file, so they
# test what a run would load.
KIT_JS = os.path.join(_REPO_ROOT, "tools", "ch_mcp", "agent", K.KIT_AGENT_FILE)
# esbuild opens each bundled module with a comment line naming its path. The
# first one outside node_modules opens the agent's own code: kit.ts and the
# agent modules it imports, which esbuild places ahead of it. What comes
# before is the il2cpp bridge, which needs a real Frida; the driver sets the
# global the bridge defines.
AGENT_CODE_MARKER = re.compile(r"^// (?!node_modules/)\S+\.ts$", re.M)


def built_kit_module(js_path):
    """The agent's own code as the built bundle holds it, the bridge left out."""
    text = BS.bundle_module(js_path)
    found = AGENT_CODE_MARKER.search(text)
    if found is None:
        raise BS.StampError(f"{js_path}: no agent module line in the bundle")
    return text[found.start():]


def kit_skip_reason(js_path):
    """Why the Node tests cannot run the built file, or None when they can."""
    if NODE is None:
        return "node is not on PATH"
    refusal = BS.check(js_path)
    if refusal is not None:
        return f"the built kit agent may not run: {refusal}"
    return None


KIT_SKIP = kit_skip_reason(KIT_JS)


class KitBuiltFileTest(unittest.TestCase):
    """Which file KitAgentTest runs, and why it skips."""

    def test_the_kit_tests_run_the_built_file(self):
        self.assertEqual(os.path.basename(KIT_JS), "kit.js")
        with tempfile.TemporaryDirectory() as d:
            folder = os.path.join(d, "agent")
            own = "// misstrace.ts\nvar ROWS = [];\n\n// kit.ts\nvar ALLOWED_CALLS = [];\n"
            js = make_built_agent(folder, "kit", module_text="// node_modules/bridge/index.js\n"
                                  "var bridge = 1;\n\n" + own)
            self.assertEqual(built_kit_module(js), own)
            if NODE is not None:
                self.assertIsNone(kit_skip_reason(js))
            with open(os.path.join(folder, "kit.ts"), "a", encoding="utf-8") as f:
                f.write("// an edit after the build\n")
            if NODE is not None:
                self.assertEqual(kit_skip_reason(js),
                                 f"the built kit agent may not run: {js} is stale: kit.ts "
                                 "changed since it was built; run npm run build:kit in "
                                 "tools/ch_mcp/agent first")
            os.remove(js)
            if NODE is not None:
                self.assertEqual(kit_skip_reason(js),
                                 f"the built kit agent may not run: {js} not found; run "
                                 "npm run build:kit in tools/ch_mcp/agent first")


@unittest.skipIf(KIT_SKIP is not None, str(KIT_SKIP))
class KitAgentTest(unittest.TestCase):
    """The built kit.js, run in Node against a fake game."""

    def run_agent(self, messages, **case):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        agent = os.path.join(tmp.name, "kit.mjs")
        with open(agent, "w", encoding="utf-8") as f:
            f.write(built_kit_module(KIT_JS))
        driver = os.path.join(tmp.name, "driver.mjs")
        with open(driver, "w", encoding="utf-8") as f:
            f.write(AGENT_DRIVER % {"kit_url": json.dumps(pathlib.Path(agent).as_uri())})
        done = subprocess.run([NODE, driver], input=json.dumps({"messages": messages, **case}),
                              capture_output=True, text=True, timeout=NODE_CAP_S)
        self.assertEqual(done.returncode, 0, done.stderr)
        return json.loads(done.stdout.splitlines()[-1])

    @staticmethod
    def of(out, kind):
        return [c[1:] for c in out["calls"] if c[0] == kind]

    @staticmethod
    def destroyed_checks(reply):
        return [c for c in reply["checks"] if c["what"].endswith(" destroyed")]

    def test_setup_makes_six_placeholders_then_the_kit_at_id_6(self):
        out = self.run_agent([K.setup_message("System")])
        reply = out["replies"][0]
        self.assertEqual(self.of(out, "create"),
                         [[1, tag] for tag in PLACEHOLDER_TAGS] + [[1, "hydra-kit"]])
        self.assertEqual(reply["placeholders"],
                         [{"id": i, "tag": tag} for i, tag in enumerate(PLACEHOLDER_TAGS)])
        self.assertEqual(reply["placeholders_created"], 6)
        self.assertEqual(reply["kit"]["id"], 6)
        self.assertIsNone(K.kit_id_problem(reply))

    def test_only_the_kit_is_handed_to_a_player(self):
        out = self.run_agent([K.setup_message("System")])
        self.assertEqual(self.of(out, "add"), [[6, "System"]])

    def test_teardown_destroys_all_seven_and_checks_each(self):
        out = self.run_agent([K.setup_message("System"), K.teardown_message()])
        reply = out["replies"][1]
        self.assertEqual(sorted(c[0] for c in self.of(out, "destroy")), list(range(7)))
        checks = self.destroyed_checks(reply)
        self.assertEqual(len(checks), 7)
        self.assertTrue(all(c["ok"] for c in checks), checks)
        self.assertEqual(out["live"], [])
        self.assertTrue(reply["all_ok"], reply)
        lines = K.teardown_lines(reply)
        self.assertEqual(len([s for s in lines if " destroyed: ok" in s]), 7)
        self.assertIn("kit teardown: hydra-placeholder-2 destroyed: ok "
                      "(controller 2: DestroyCustomController returned true)", lines)
        self.assertIn("kit teardown: kit gone: ok (no controller tagged hydra-kit or "
                      "a placeholder tag)", lines)

    def test_kit_gone_fails_when_a_placeholder_tag_remains(self):
        out = self.run_agent([K.setup_message("System"), K.teardown_message()], stuck=[3])
        reply = out["replies"][1]
        self.assertEqual(out["live"], ["hydra-placeholder-3"])
        self.assertFalse(reply["all_ok"])
        lines = K.teardown_lines(reply)
        self.assertIn("kit teardown failed on hydra-placeholder-3 destroyed: "
                      "controller 3: DestroyCustomController returned false", lines)
        self.assertIn("kit teardown failed on kit gone: controller 3 still tagged "
                      "hydra-placeholder-3", lines)

    def test_kit_gone_fails_when_the_kit_remains(self):
        out = self.run_agent([K.setup_message("System"), K.teardown_message()], stuck=[6])
        self.assertIn("kit teardown failed on kit gone: controller 6 still tagged hydra-kit",
                      K.teardown_lines(out["replies"][1]))

    def test_a_setup_that_throws_after_the_third_placeholder_leaves_three_to_destroy(self):
        out = self.run_agent([K.setup_message("System"), K.teardown_message()], fail_on_create=4)
        self.assertIn("create failed", out["replies"][0]["error"])
        reply = out["replies"][1]
        self.assertEqual(sorted(c[0] for c in self.of(out, "destroy")), [0, 1, 2])
        self.assertEqual(len(self.destroyed_checks(reply)), 3)
        self.assertEqual(out["live"], [])
        self.assertTrue(reply["all_ok"], reply)

    def test_a_setup_that_finds_the_kit_creates_nothing(self):
        out = self.run_agent([K.setup_message("System")],
                             already_there=[*PLACEHOLDER_TAGS, "hydra-kit"])
        reply = out["replies"][0]
        self.assertEqual(self.of(out, "create"), [])
        self.assertFalse(reply["kit"]["created"])
        self.assertEqual(reply["placeholders_created"], 0)
        self.assertEqual([p["id"] for p in reply["placeholders"]], list(range(6)))

    def test_a_second_setup_in_one_agent_creates_nothing_and_teardown_destroys_seven(self):
        out = self.run_agent([K.setup_message("System"), K.setup_message("System"),
                              K.teardown_message()])
        self.assertEqual(len(self.of(out, "create")), 7)
        self.assertEqual(len(out["replies"][1]["placeholders"]), 6)
        self.assertEqual(len(self.destroyed_checks(out["replies"][2])), 7)
        self.assertEqual(out["live"], [])

    def test_a_setup_after_a_throw_keeps_the_placeholders_it_finds(self):
        out = self.run_agent([K.setup_message("System"), K.setup_message("System")],
                             fail_on_create=4)
        self.assertEqual(self.of(out, "create").count([1, "hydra-placeholder-0"]), 1)
        self.assertEqual(out["replies"][1]["placeholders_created"], 3)
        self.assertEqual(len(out["replies"][1]["placeholders"]), 6)

    def test_a_later_group_goes_down_after_its_heads_frame_and_each_holds_its_own_frames(self):
        # A later group carries no gap: it goes down on a frame after the
        # group before it, never on the same one. The fake frame is 3 ms.
        message = K.press_message([K.KIT_ELEMENTS["red"]], 2,
                                  then=[([K.KIT_ELEMENTS["kick"]], None)])
        out = self.run_agent([K.setup_message("System"), message], frame_ms=3)
        reply = out["replies"][1]
        self.assertNotIn("error", reply)
        first, second = reply["groups"]
        self.assertEqual((reply["down_frame"], reply["down_ms"], reply["up_frame"]),
                         (first["down_frame"], first["down_ms"], first["up_frame"]))
        self.assertGreater(second["down_frame"], first["down_frame"])
        for group in (first, second):
            self.assertGreaterEqual(group["up_frame"] - group["down_frame"], 2)
        self.assertNotIn("after_ms", second)
        writes = out["writes"]
        # Each element's first write is its down. Red's release may come
        # before the kick's down, so the writes are read per element.
        first_writes = {}
        for w in writes:
            first_writes.setdefault(w[0], w[1])
        self.assertEqual(first_writes, {0: K.pad_axis("none"), 7: K.pad_axis("none")})
        self.assertEqual(writes[0][:2], [0, K.pad_axis("none")])
        # Every element goes through the agent's axis write, down and up.
        self.assertEqual({w[4] for w in writes}, {"axis"})
        # Every element's last write is its release.
        last = {w[0]: w[1] for w in writes}
        self.assertEqual(last, {0: 0, 7: 0})

    def test_a_press_with_no_later_groups_replies_with_no_groups(self):
        out = self.run_agent([K.setup_message("System"),
                              K.press_message([K.KIT_ELEMENTS["red"]], 2)], frame_ms=3)
        reply = out["replies"][1]
        self.assertNotIn("groups", reply)
        self.assertGreaterEqual(reply["up_frame"] - reply["down_frame"], 2)

    def test_a_later_group_with_a_gap_is_an_error(self):
        message = {**K.press_message([K.KIT_ELEMENTS["red"]], 2),
                   "then": [{"elements": [{"id": 7, "value": 1.0}], "after_ms": 8.0}]}
        out = self.run_agent([K.setup_message("System"), message], frame_ms=3)
        self.assertIn('a press "then" group is {elements}, with no "after_ms"',
                      out["replies"][1]["error"])

    def test_a_teardown_with_no_setup_record_finds_the_controllers_by_tag(self):
        out = self.run_agent([K.teardown_message()],
                             already_there=[*PLACEHOLDER_TAGS, "hydra-kit"])
        self.assertEqual(len(self.destroyed_checks(out["replies"][0])), 7)
        self.assertEqual(out["live"], [])


class KitIdLiteralTest(unittest.TestCase):
    """The kit's id is read from the object; no code compares it with 0."""

    # A comparison of the kit's id with a bare 0, either way round, and a
    # truth test that would read id 0 as "no kit".
    KIT_ID = r"""(?:kitId\([^)]*\)|\bkit_id\b|\bkit\.id\b|kit\.get\(["']id["']\))"""
    COMPARE = r"(?:===|!==|==|!=|<=|>=|<|>)"
    ZERO_AGAINST_ID = re.compile(
        rf"{KIT_ID}\s*{COMPARE}\s*0\b|\b0\s*{COMPARE}\s*{KIT_ID}|\bnot\s+{KIT_ID}|!{KIT_ID}")

    def test_the_pattern_catches_each_form(self):
        for line in ("kitId(kit) === 0", "0 != kit_id", 'kit.get("id") == 0', "not kit_id",
                     "!kitId(kit)"):
            self.assertIsNotNone(self.ZERO_AGAINST_ID.search(line), line)
        self.assertIsNone(self.ZERO_AGAINST_ID.search("kitId(kit) === wanted"))

    def test_no_literal_0_is_compared_with_the_kits_id(self):
        for rel in (("agent", "kit.ts"), ("kit_tools.py",)):
            path = os.path.join(_REPO_ROOT, "tools", "ch_mcp", *rel)
            with open(path, encoding="utf-8") as f:
                found = [line for line in f if self.ZERO_AGAINST_ID.search(line)]
            self.assertEqual(found, [], path)


class ReadPauseSettingTest(unittest.TestCase):
    def test_reads_the_game_sections_line(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, G.SETTINGS), "wb") as f:
                f.write(b"[audio]\r\npause_on_focus_lost = 7\r\n[game]\r\n"
                        b"pause_on_focus_lost = 0\r\nnote_speed = 7\r\n")
            self.assertEqual(K.read_pause_setting(d), "0")


class MissTraceTest(unittest.TestCase):
    """The miss trace's rows and file, from miss_trace.json as it ships. The
    rows are the shape the kit agent replies with (misstrace.ts)."""

    @staticmethod
    def block():
        return K.load_miss_trace()

    def test_the_agent_and_python_name_the_same_row_fields(self):
        path = os.path.join(_REPO_ROOT, "tools", "ch_mcp", "agent", "misstrace.ts")
        with open(path, encoding="utf-8") as f:
            text = f.read()
        m = re.search(r"MISS_ROW_FIELDS = \[([^\]]*)\]", text)
        self.assertIsNotNone(m)
        self.assertEqual(tuple(re.findall(r'"(\w+)"', m.group(1))), K.MISS_ROW_FIELDS)

    def test_each_outcome_follows_the_state_bits_the_file_names(self):
        block = self.block()
        missed = int(block["state_missed"], 16)
        hit = int(block["state_hit"], 16)
        self.assertEqual(K.miss_outcome(missed, block), K.MISS_OUTCOME_MISSED)
        self.assertEqual(K.miss_outcome(hit, block), K.MISS_OUTCOME_GRANTED)
        self.assertEqual(K.miss_outcome(0, block), K.MISS_OUTCOME_NEITHER)
        self.assertEqual(K.miss_outcome(None, block), K.MISS_OUTCOME_NEITHER)

    def test_a_row_names_its_pads_and_cymbal_from_the_file(self):
        block = self.block()
        cymbal_bits = [int(k, 16) for k in block["pads"] if int(k, 16) & int(block["cymbal_mask"], 16)]
        tom_bits = [int(k, 16) for k in block["pads"] if not int(k, 16) & int(block["cymbal_mask"], 16)]
        self.assertTrue(cymbal_bits and tom_bits)
        state = int(block["state_missed"], 16)
        reply = {"columns": list(K.MISS_ROW_FIELDS),
                 "rows": [[1.5, cymbal_bits[0], 0, state, 1.6, 10],
                          [2.0, tom_bits[0], 0, None, 2.1, 11]]}
        rows = K.miss_csv_rows(reply, block)
        self.assertEqual([r["pad"] for r in rows],
                         [block["pads"][f"0x{cymbal_bits[0]:X}"], block["pads"][f"0x{tom_bits[0]:X}"]])
        self.assertEqual([r["cymbal"] for r in rows], [1, 0])
        self.assertEqual([r["note_time_ms"] for r in rows], [s_to_ms(1.5), s_to_ms(2.0)])
        self.assertEqual([r["outcome"] for r in rows],
                         [K.MISS_OUTCOME_MISSED, K.MISS_OUTCOME_NEITHER])
        self.assertEqual(rows[1]["state_after"], "")
        self.assertEqual(set(rows[0]), set(K.MISS_CSV_COLUMNS))

    def test_a_reply_with_other_columns_or_a_short_row_is_refused(self):
        block = self.block()
        with self.assertRaises(ValueError):
            K.miss_csv_rows({"columns": ["frame"], "rows": []}, block)
        with self.assertRaises(ValueError):
            K.miss_csv_rows({"columns": list(K.MISS_ROW_FIELDS), "rows": [[1.0]]}, block)

    def test_the_log_holds_a_header_and_every_row(self):
        block = self.block()
        reply = {"columns": list(K.MISS_ROW_FIELDS),
                 "rows": [[1.5, 1, 0, int(block["state_hit"], 16), 1.6, 10]]}
        rows = K.miss_csv_rows(reply, block)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "misses-1.csv")
            K.write_miss_log(path, rows)
            with open(path, newline="", encoding="utf-8") as f:
                read = list(csv.reader(f))
        self.assertEqual(tuple(read[0]), K.MISS_CSV_COLUMNS)
        self.assertEqual(len(read), 2)
        self.assertEqual(read[1][K.MISS_CSV_COLUMNS.index("outcome")], K.MISS_OUTCOME_GRANTED)


# padread.ts's ReadProbe and entryBytes run by plain Node (it erases the type
# annotations; padread.ts imports nothing), with a fake pointer for the entry
# bytes. The driver reads one case from stdin and prints what each call gave.
PADREAD_DRIVER = """
import { readFileSync } from "node:fs";
const lib = await import(%(url)s);
const c = JSON.parse(readFileSync(0, "utf8"));
const out = [];
try {
    if (c.entry) {
        const bytes = Uint8Array.from(c.entry.at);
        out.push(lib.entryBytes({ readByteArray: (n) => bytes.slice(0, n).buffer },
                                c.entry.expect));
    } else {
        const probe = new lib.ReadProbe(lib.readProbeConfig(c.cfg));
        probe.start(c.start);
        for (const op of c.ops) {
            if (op.op === "enter") {
                probe.enter(op.thread, op.frame, op.clock, op.score); out.push(null);
            } else if (op.op === "leave") {
                probe.leave(op.thread); out.push(null);
            } else if (op.op === "button") {
                out.push(probe.answerButton(op.thread, op.action));
            } else {
                out.push(probe.answerAxis(op.thread, op.action));
            }
        }
        out.push({ rows: probe.rows, done: probe.done, seen: probe.seen });
    }
} catch (e) { out.push({ error: e.message }); }
console.log(JSON.stringify(out));
"""
PADREAD = os.path.join(_REPO_ROOT, "tools", "ch_mcp", "agent", "padread.ts")


@unittest.skipIf(NODE is None, "node is not on PATH, so padread.ts cannot run")
class PadReadNodeTest(unittest.TestCase):
    """padread.ts, which kit.ts's readProbe hooks go through: which slot-53
    calls answer, for which thread and action, and the entry-bytes check."""

    CFG = {"answer_read": "GetButtonDown", "action": 1, "axis": 1.0, "at_ms": 100.0,
           "reads": 2, "context_reads": 2}

    def run_driver(self, case):
        driver = PADREAD_DRIVER % {"url": json.dumps(pathlib.Path(PADREAD).as_uri())}
        done = subprocess.run([NODE, "--input-type=module", "-e", driver],
                              input=json.dumps(case), capture_output=True, text=True,
                              timeout=NODE_CAP_S, check=False)
        if done.returncode != 0:
            raise AssertionError(f"node exited {done.returncode}: {done.stderr}")
        return json.loads(done.stdout)

    @staticmethod
    def read(thread, frame, clock, score=0):
        """One slot-53 call: enter, a Rewired button read and an axis read of
        the probe's action, leave. Four results: null, the button answer, the
        axis answer, null."""
        return [{"op": "enter", "thread": thread, "frame": frame, "clock": clock,
                 "score": score},
                {"op": "button", "thread": thread, "action": 1},
                {"op": "axis", "thread": thread, "action": 1},
                {"op": "leave", "thread": thread}]

    def test_it_answers_reads_in_a_row_from_the_first_at_or_past_at_ms(self):
        ops = []
        for frame, clock in ((5, 90.0), (6, 96.0), (7, 100.0), (8, 104.0), (9, 108.0),
                             (10, 112.0), (11, 116.0), (12, 120.0)):
            ops += self.read(7, frame, clock)
        got = self.run_driver({"cfg": self.CFG, "start": 4, "ops": ops})
        summary = got[-1]
        rows = summary["rows"]
        self.assertEqual([r["frame"] for r in rows if r["answered"]], [7, 8])
        # Two reads before the first answer and two after the last.
        self.assertEqual([r["frame"] for r in rows], [5, 6, 7, 8, 9, 10])
        self.assertTrue(all(r["button_answers"] == 1 and r["axis_answers"] == 1
                            for r in rows if r["answered"]))
        self.assertTrue(summary["done"])
        # Calls 1 and 2 (frames 5, 6) are left to Rewired; 3 and 4 answer.
        per_call = [got[i * 4 + 1:i * 4 + 3] for i in range(8)]
        self.assertEqual(per_call[0:2], [[False, None]] * 2)
        self.assertEqual(per_call[2:4], [[True, 1.0]] * 2)
        self.assertEqual(per_call[4:8], [[False, None]] * 4)

    def test_it_answers_only_its_thread_and_its_action(self):
        ops = [{"op": "enter", "thread": 7, "frame": 5, "clock": 100.0, "score": 0},
               {"op": "button", "thread": 8, "action": 1},
               {"op": "axis", "thread": 8, "action": 1},
               {"op": "button", "thread": 7, "action": 2},
               {"op": "axis", "thread": 7, "action": 2},
               {"op": "button", "thread": 7, "action": 1},
               {"op": "axis", "thread": 7, "action": 1},
               {"op": "leave", "thread": 7},
               {"op": "button", "thread": 7, "action": 1},
               {"op": "axis", "thread": 7, "action": 1}]
        got = self.run_driver({"cfg": self.CFG, "start": 4, "ops": ops})
        # Another thread, then another action: left to Rewired.
        self.assertEqual(got[1:5], [False, None, False, None])
        # The probe's thread and action: answered.
        self.assertEqual(got[5:7], [True, 1.0])
        # After the call left: left to Rewired.
        self.assertEqual(got[8:10], [False, None])

    def test_the_frame_the_hooks_went_in_on_is_never_answered_or_logged(self):
        ops = self.read(7, 4, 150.0) + self.read(7, 5, 154.0)
        got = self.run_driver({"cfg": self.CFG, "start": 4, "ops": ops})
        self.assertEqual([r["frame"] for r in got[-1]["rows"]], [5])
        self.assertEqual(got[1:3], [False, None])

    def test_two_reads_in_one_frame_are_counted_in_the_frame(self):
        ops = self.read(7, 5, 100.0) + self.read(7, 5, 101.0) + self.read(7, 6, 105.0)
        got = self.run_driver({"cfg": self.CFG, "start": 4, "ops": ops})
        self.assertEqual([r["read_in_frame"] for r in got[-1]["rows"]], [1, 2, 1])

    def test_a_message_without_a_field_is_refused(self):
        for key in ("answer_read", "action", "axis", "at_ms", "reads", "context_reads"):
            with self.subTest(key=key):
                cfg = {k: v for k, v in self.CFG.items() if k != key}
                got = self.run_driver({"cfg": cfg, "start": 0, "ops": []})
                self.assertIn(key, got[-1]["error"])

    def test_the_entry_bytes_check_names_a_difference(self):
        expect = "4C 8B DC 4D"
        same = self.run_driver({"entry": {"at": [0x4C, 0x8B, 0xDC, 0x4D, 0x89],
                                          "expect": expect}})
        self.assertEqual(same[0], {"found": expect, "same": True})
        other = self.run_driver({"entry": {"at": [0xE9, 0x8B, 0xDC, 0x4D, 0x89],
                                           "expect": expect}})
        self.assertEqual(other[0], {"found": "E9 8B DC 4D", "same": False})
        bad = self.run_driver({"entry": {"at": [1], "expect": "not bytes"}})
        self.assertIn("not a list of bytes", bad[0]["error"])


if __name__ == "__main__":
    unittest.main()
