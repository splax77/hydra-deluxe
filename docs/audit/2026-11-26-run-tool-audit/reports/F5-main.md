# F5-main report: what the player and the frame picker decide while the game runs

Task RTA-F5-main, session 75aa6e2a, ref main (f70b623ac). The finder did not write files; the main session saved this report from its hand-back, unchanged in substance.

Every claim below is "by reading". Nothing was run. The working tree for `tools/` showed no diff against f70b623ac when the finder started, so it read those files directly, and used `git show` and `git grep` against f70b623ac for the engine and for history.

**What it read.** `brief-preamble.md`, `common.md`, and the plan sections on kinds, families and "What finders must read first". All of `press_schedule.ts`, all of `play_chart.py`, and `live.py` lines 56 to 204. Of `kit.ts`, the play handler (1150 to 1330) and the press handler (515 to 690). Of `kit_tools.py`, 90 to 400 and 836 to 905. From `game_tools.py`, the cap, load and refusal helpers (150 to 540) and the `ch_play_chart` entry (1225 to 1390). From `bot_run.py`, `run_cap_s` and the cap constants. In the engine, `tools/replay_schedule.cpp` (the kept-gems, reads, press-list and window code), `src/core/pad_order.h`, `model.cpp` (`lane_bit`, `allows_cymbals`) and `model.h`. D272 item 3, D318, D319 item 3, and D339 and D341 to D343 in full. IN-93 and SC-13, and session cards 7ff4eef0, 1390758e and 6ad668f7.

## Rulings that apply, quoted and not stretched

- **D339 item 5.** "Fire at the schedule time (Recommended)": "A press goes down on the first frame whose clock is at or past `chart_ms` plus its aim, with no offset added back." (fix-decisions.md:1967).
- **D339 item 4.** An exception that allows the kit agent's song clock read at engine+0x100 and its score read, at addresses Python passes in (1961).
- **D341.** No frame-rate floor. "The press timing itself needs no rate: the kit agent fires each press on the first frame whose song clock has reached the press's time" (1981).
- **D342.** "The kit route's presses are timed by the game only; the Python press loop leaves the kit route." The keys route keeps `play_chords` (1983).
- **D343.** Leaves the agent's old `press` `then` code, `play_chords`' `kit` flag, `kit_press` and the stall harness loop in place (1985).
- **D272 item 3.** The run cap is "song length plus `bot_run.POLL_CAP_EXTRA_S` (60 s) when the folder is known, else 240 s" (1256).
- **D319 item 3 (Q8).** "One frame (Recommended)": one frame of lateness, "as one constant the schedule and the player both read" (1841).
- **D318 item 2.** "Stop the run" on a reply missing what was asked, and refuse a score file that lacks a key the play depends on (1833).

## F5-main-01 (C24): `JUDGE_FRAMES = 2`

Kind: K4, or K3 for the number itself.

Home: `tools/ch_mcp/agent/press_schedule.ts:224`. Comment: "A press written on a frame is judged this many frame steps after the clock read on that frame: the clock is a frame old, and the write is read a frame later (IN-93)". Used at 747 and 755.

Engine owner: none. IN-93 on `07-internals.md` says "Hydra: no owner: Hydra never reads the running game" and "Ruling: none needed". The keys route has no such number; the `play_chords` docstring says "the keys route adds no judge delay of its own, because nobody has measured when the game judges a key press" (play_chart.py around 807). So "how long after a write is a press judged" is 2 frame steps on the kit route and 0 on the keys route.

The step it multiplies is the median of every forward clock step since play began (228 to 252, 741 to 748). A frame whose clock did not move adds nothing.

| Input | Answer |
|---|---|
| No step measured yet (first frame) | `nowMs`/`nextMs` are null and nothing fires (804); the 150 ms start lead is the only cover |
| Clock held still or went back | adds no step |
| Step long for a while (a build) | the median moves slowly, so a long stretch of slow frames shifts every prediction |
| Keys route | judge delay 0, no prediction |

Rulings: none for the 2. D339 and IN-93 record the measurement (live run LS-G1).

## F5-main-02 (C25): which frame a press goes into

Kind: K3, and a possible conflict with a ruling's words; the finder does not decide which.

Home: `press_schedule.ts:838-853` (the fire rule), `294-334` (`inWindow`, `inBand`, `distance`, `allowed`), `746-748` (the prediction). Introduced by commit aa21971da (2026-11-22, task SQT-T2, session 7ff4eef0), whose message says it "goes down on the frame nearest at_ms inside both" band and window.

The rule in the code's words (38-48): "An entry goes down on the frame whose prediction is nearest its at_ms among the frames inside its band and its window: it fires now unless the next frame is also inside and nearer."

Against D339 item 5: the ruling says the first frame whose clock is at or past the aim. The code predicts the judge time as clock + 2 steps and picks the nearest, so a press can go down while the clock is still before `at_ms`, by up to about two steps. The keys route, `wait_until` firing on "the first clock read at or past its judge target" (play_chart.py around 804), matches the ruling's wording.

Searched the decision log for "nearest", "JUDGE_FRAMES", "predicted judge" and "IN-93": no later ruling on the pick. Card 7ff4eef0's "The user's words" has nothing naming it; its words are "the plan is not the source of truth. the code and the chart is". Card 1390758e has "Probe, move if it works", an answer about where in the frame the write happens, not about the pick. No record found of the user approving the nearest-frame rule.

| Input | Answer |
|---|---|
| `now` exactly equals `at_ms` | distance 0, fires |
| `next` strictly nearer and inside band and window | waits one frame |
| `now` and `next` equally near | strict `<`, so it fires now |
| `now` in band, `next` out of band or window | fires now |
| Band edge with `from_strict` and `now == from_ms` | counts as before the band, not allowed |
| Entry with no band and no window (a probe) | always allowed, fires on the frame nearest `at_ms` |
| Entry with a window and no band | the window is its band |
| `now` exactly at `window.to_ms` | inside (inclusive), not dropped |
| `now` greater than `window.to_ms` | dropped, event says no_frame_in_band (see 03) |
| Frames straddle the band | enters the fallback pick (see 03) |

## F5-main-03 (C26): `no_frame_in_band` has two meanings

Kind: K2.

Homes. Picker: `press_schedule.ts:839-845` sets `noFrameInBand` when "this frame is past the band, or before it with the next one past it: no frame lands inside"; event field at 1061. Player: `play_chart.py:187` (`Press.no_frame_in_band`), docstring 167-172: "True on a press retime_from_end found no band for: its own end now lies before its window's front edge"; set at 475, 584-585 and 602-604. Joined: `play_chart.py:1299`, `no_frame = bool(event["no_frame_in_band"]) or part.no_frame_in_band`, which writes one `no_frame_in_band` word into the row note (`kit_tools.py:813`).

The picker's means the band has room but the frame grid skips it. The player's means the band is empty, so it sends no band; the picker then uses the window and its own flag stays false. One row-note word says both.

| Case | Picker | Player | Row note |
|---|---|---|---|
| Band has room, frames straddle it | true | false | no_frame_in_band |
| Read end leaves band empty, press sent with no band | false | true | no_frame_in_band |
| Both | true | true | one word |
| Neither | false | false | none |

## F5-main-04 (C27): when a press is dropped for being past its window

Kind: K2.

Homes. Kit route: `press_schedule.ts:846-849` for a head, `832-835` for a later group: drop when the predicted judge time `now` is greater than `window.to_ms`. Keys route: `play_chart.py:937-940`, `dropped = (sends and chord.window_to_ms is not None and raw_ms > chord.window_to_ms)`, citing question 5 of the player-freak-fixes plan; `raw_ms` is the raw clock read that sent it. Window edges owner: `replay_schedule.cpp:249-250`, `first_judge_ms` and `last_judge_ms`, "TM-27: a judge time equal to either edge is inside".

The kit route asks "will my predicted judge time be past the back edge"; the keys route asks "was the clock already past the back edge when I read it". The keys route does not check the front edge (it waits to `at_ms`); the kit route's `allowed` checks both.

| Input | Kit route | Keys route |
|---|---|---|
| Time exactly equal to back edge | inside | inside (`>` not `>=`) |
| Chord with no window (probe) | never dropped | never dropped |
| Later group whose own window is passed | dropped on its own `window.to_ms` | the message is judged only on the head's window; later groups sent on later reads with no check |
| Head dropped | its later groups dropped too (797-803, 821-824) | whole message dropped |

Against D319 Q8's "one frame": no one-frame constant found; `last_judge_ms` is chord ms plus side, with no frame added (searched `kFrame`, `frame_ms`, `kLateFrames` in `src/core` and `tools/replay_schedule.*`). F2 ground; pointer only.

## F5-main-05 (C28): order inside a chord, and who puts a later group down

Kind: K2 (three homes of one timing rule).

Homes. `press_schedule.ts:797-836`, comment 829-831: "A later group goes down the frame after the group it follows, so the game scores the groups in order (SC-38 on docs/clone-hero/06-scoring.md), unless its window is gone"; the check is `frame <= head.downFrame` so it waits, and order among entries of one frame is `byPlan` (`at_ms`, then `seq`, 490-492). `kit.ts:545-643`, the older `press` handler (a later group "goes down the frame after the one before"). `play_chart.py:957-962`, keys route: each later group on "the first clock read after the group before it was sent", no frame, no window check. `play_chart.py:610-631` (`press_messages`) matches a later press to its head by chord index and `follows`; the numbers come from the schedule (`group`, `follows`, `replay_schedule.cpp:1065-1066`).

Engine owner: the C++ writes the groups (`press_groups`, `follows`); no frame rule is in the engine. SC-38 holds the rule in the docs.

| Case | Kit route (TS) | Old press handler | Keys route |
|---|---|---|---|
| Later group earliest | first frame after head's down frame | frame after the previous group | next clock read after the previous send |
| A later group's pad still held | waits, dropped past window | not checked (waits a tick) | pads not tracked |
| Head dropped | later groups dropped | n/a | whole message dropped |
| Head skipped at start | later groups skipped (995-1002) | n/a | whole message skipped |

## F5-main-06 (C29): a pad that is still down (same-pad busy rule)

Kind: K4 (a kit fact the engine lacks) or K3.

Homes. `press_schedule.ts:761-776` (a pad lifted this frame takes no new press until the next one) and 854 (`this.held.has(el.id) || busy.has(el.id)`). The hold length is `KIT_HOLD_FRAMES = 2` at `kit_tools.py:97`, passed as `hold_frames` (`play_message`, 865); comment: "the user's answer to the plan's question 2, 2026-10-30". No D-number found; a grep of the decision log for "hold" and "frames" found only D10 and D319. Engine neighbour: `src/core/pad_order.h` `same_pad`/`hit_before`, "which earlier notes a press on a chord's pads has to hit first": chart order on a pad, a different question, with the same partition (`lane_bit`, `model.cpp:108`; `Lane` in input_driver has the same eight lanes).

The schedule does not mention hold frames (grepped `hold_frames`, `KIT_HOLD`, `busy` in `replay_schedule.*`), so it can ask for two presses on one pad closer than the pad can be re-pressed.

| Case | Answer |
|---|---|
| Same pad pressed on frame f | held through f and f+1, lifted on f+2, new press first on f+3 |
| Frame step | measured, not fixed (about 3 ms at 330 fps; 0.76 ms at multiplier 4 per card 7ff4eef0) |
| Same-pad press due before the pad is free | stays pending, then dropped if its predicted time passes its window |
| Different pad | no block |

No code found that says at what chord gap on one pad this drops presses.

## F5-main-07 (C30): start lead, stall, jump back

Kind: K1 and K3. Agrees with the scout's "checked".

Homes. `live.py:188` `START_LEAD_MS = 150.0` ("so the first press is never already late"); used by `first_note_index` (191-199) on the keys route and passed as `start_lead_ms` in `play_in_game` (play_chart.py:1161); the TS skip is `skipAtLoad` (`press_schedule.ts:978-1005`), stop `!(at_ms < clockMs + startLeadMs)`; both use `<`. `live.py:61` `STALL_S = 5.0`, `65` `JUMP_BACK_S = 1.0`, in `StoppedCheck` (76-99) with strict `>`/`<`; the TS copy `stopFor` (953-969) says it is "in live.StoppedCheck's order". Values pass in the play message (play_chart.py:1162-1163), so one number serves both routes; the checks are written twice. `kit.ts:1294-1312` is a stall timer for a game that stops sending frames, with `quiet >= p.stallMs`, where `stopFor` uses `>`. The cap check is `>=` on both sides.

Rulings: none for 150, 5 or 1. The first appears in commit ae03930c1 (2026-10-04, "one wait loop, start cursor...") with no user words found.

| Case | Keys route | Kit route |
|---|---|---|
| Press exactly 150 ms ahead of the clock | kept | kept |
| Clock sampled | first raw read | first frame's clock |
| Clock stalls exactly 5.000 s | not frozen (`>`) | not frozen (`>`) |
| No frame at all for exactly stall_ms | n/a | stopped by the timer (`>=`) |
| Clock falls back exactly 1.000 s | not a jump | not a jump |

## F5-main-08 (C31): run cap, score read delay, keys-route waits

Kind: K3, and one K6.

Cap. `play_chart.py:131` `RUN_CAP_S = 240.0`, comment "The 240 s is an engineering choice; no ruling sets it." `bot_run.py:432-436` `run_cap_s` is the song plus `POLL_CAP_EXTRA_S` (60 s). `game_tools.py:167-179` `cap_for_end` picks one or the other ("Every run cap the server picks comes through here"). D272 item 3 covers both, so the `play_chart.py:128-130` comment "no ruling sets it" is wrong (K6). The 240 s fallback is what `play_chart.main` runs with (it passes no cap, 1644). `sp_watch.RUN_CAP_S` is an alias (`sp_watch.py:62`). `game_tools.py:1290` prints `RUN_CAP_S` when no song folder is given.

Score read delay. `play_chart.py:126` `SCORE_READ_DELAY_S = 0.005`, "an engineering choice; no rule or ruling names it". Keys route: `sleep(0.005)` then read (991). Kit route: `score_delay_ms` goes in the message, and the TS reads on the first frame at least that long after the release (`press_schedule.ts:882`), so the delay rounds up to the next frame.

Keys-route waits. `live.py:149-151` (`_SPIN_WITHIN_S` 0.04, `_WAKE_BEFORE_S` 0.03, `_MAX_SLEEP_S` 0.5): no ruling found.

| Case | Answer |
|---|---|
| Song folder known | song length + 60 s |
| No folder (play_chart main, live_play default) | 240 s whatever the song's length |
| A song longer than 240 s with no folder | stops at the cap as "cap" |
| Kit route, delay shorter than one frame | read on the first frame at or after (about one frame) |

## F5-main-09 (C32): pad maps and pad strengths

Kind: K1 for the maps; K4 for the strengths (SC-13: "Hydra: no owner: Hydra has no velocity or threshold").

Maps, five tables: (1) `play_chart.py:137-146` `_KEY_FOR_PAD`, keyed by (color word, cymbal); (2) `input_driver.py:47-59` `Lane`, 81-85 `LANE_NAMES`, and `DEFAULT_BINDINGS`; (3) `kit_tools.py:154-165` `KIT_ELEMENTS`, 171-182 `KIT_BINDINGS`, 203-205 `lane_element`, which finds the element by `Lane(lane).name.lower()`, so the tables must agree by spelling; (4) `game_tools.py:205-210` `_LANE_WORDS`; (5) the engine: `src/core/model.h:56` `NoteColor` (Kick 1 to Green 5), `model.cpp:18-21` `allows_cymbals` (yellow, blue, green), `model.cpp:108-117` `lane_bit`, and `color_str` (model.cpp:23), which writes the color words the player reads (`replay_schedule.cpp:365-372`). Lane numbers differ: `Lane` has Green 0, Kick 4; `NoteColor` has Kick 1.

| Input | Answer |
|---|---|
| (Yellow, Blue, Green) with cymbal true or false | one Lane each, matches `allows_cymbals` today |
| ("Red", True) or ("Kick", True) | no row in `_KEY_FOR_PAD`: `KeyError` inside `load_schedule` (not the documented `ValueError`); `chords_to_play` catches it as "could not read" (game_tools.py:431); the engine never writes it today |
| 2x kick | the kick pad (comment at play_chart.py:133-136); `lane_bit` gives kick 0x1 for both |

Strengths. `kit_tools.py:268-296` `pad_axis`, "the one home of the strengths", copying "the game's own bot and MIDI handler" from SC-13's evidence line.

| Dynamic | Axis |
|---|---|
| none or accent | 0.5 + 127/254 = 1.0 |
| ghost, threshold 1 to 127 | 0.5 + (threshold-1)/254 |
| ghost, threshold missing, 0 or above 127 | `ValueError` |
| unknown word | `ValueError` |

The threshold is read from the game by `tools/ch_probe/engine.py:205` and `play_chart.py:642-657` (`with_axes`), only when a pressed gem is a ghost. Hydra's engine pays no dynamics difference from a press; SC-14's ruling line is "open split: see questions page Q-51". Noted only.

## F5-main-10 (C33): refusals the player makes at load

Kind: K2 for the reads refusal, K3 for the speed default.

Homes. `play_chart.py:291-384` `load_schedule`; `game_tools.py:418-439` `chords_to_play`, 455-508 `path_index_refusal` and `song_speed_refusal`; `kit_tools.py` `play_entry`; `press_schedule.ts:344-462` `readEntry`.

One chord, more than one read. Python refuses at `play_chart.py:369-371`: "chord N reads the end of N activations; play_chords reads one". The C++ writes a list: `replay_schedule.cpp:754` pushes one read per (activation, chord) into `chord_list[x]["reads"]`, so a chord that is the read chord for two activations gets two, and nothing in `replay_schedule.cpp` refuses it. The TS `retime` is keyed by one chord id (`retimedReads`, 946). The engine writes "a list", the player calls it "one".

Speed default. `game_tools.py:477-497`: `UNRECORDED_SCHEDULE_SPEED = 100`, used when the file lacks `speed_percent` ("hydra_replay wrote such files before it took a speed"). D318 item 2 chose to "refuse a score file that lacks a key the play depends on", and `load_schedule` refuses a missing key everywhere else (`_Fields.__getitem__`, 275-279, "never read with a default (D318 item 2)"). This is the one place found that reads a missing key with a value. Added by commit 610f8d60b (2026-11-25).

| Input | Answer |
|---|---|
| `refusals` list not empty | refuse (C++ owns the list) |
| squeeze `feasible` false | refuse (C++ computes feasibility) |
| `song_length_ms` null | refuse |
| empty chords | refuse |
| chord with no gems | refuse |
| press naming a missing chord or gem index | refuse |
| chord with 2 or more reads | refuse (Python only) |
| press with an empty `gems` list | not refused (see 11) |

## F5-main-11 (N3): `sends = not (chord.declined and not chord.lanes)`

Kind: K2 (the two routes differ). Not dead code.

Home: `play_chart.py:937`. For a declined fill whose only gems are the top pad's, `kept_gems` (`replay_schedule.cpp:80-87`) returns nothing; `press_groups` with no places gives one empty group (268), so a press with `gems: []` is written (1063). `load_schedule` accepts it (it checks only that gem indexes exist), and `Press.lanes` is `[]`. The tests show this is real: `test_game_tools.py:1199-1206` (a declined chord keeping no gem has `lanes == []`), `test_play_chart.py:871` (chord 134 of the Freak schedule), and `game_tools.declined_line` prints "(nothing sent)".

Keys route: `sends` is false, nothing is pressed, the row says declined. Kit route (`play_in_game`): no equivalent filter. `K.play_entry` (`kit_tools.py:841-859`) builds `elements: []`, and `press_schedule.ts:376-379` `readEntry` fails with "needs a list of elements", so the constructor throws. By reading, one such press refuses the whole play on the kit route. No test found of a kit play with an empty-lane press (grepped "nothing sent", "keeps no gem" and "needs a list of elements" in `tools/ch_probe/tests` and `tools/ch_mcp/tests`). LS-G4 (D342) had 9 declined and none dropped; whether any kept no gem is unknown.

The scout's other half is right: the module header (15-16) says the press "sends the gems the schedule's `kept_gems` names", but `load_schedule` reads `entry["gems"]`; only `game_tools.declined_line` (226) reads `kept_gems`.

## F1 pointers

`play_chart.py:428-607` (`own_end_now_ms`, `_in_read_range`, `retime_from_end`, `moved_band`, `_ending_at`) hold the Python move of a band after an end read, with their own edges: `read_end_ms >= press.read_stored_end_ms` picks the late side; `read_end_ms > if_end_after_ms` and `< if_end_before_ms` give the fallbacks; "A read end equal to a threshold keeps the press". Run at `play_chart.py:1344-1356`. F1's.

## Scout lines

- C24: found, F5-main-01.
- C25: found, F5-main-02. D339 has six numbered items; item 5 is the one about the pick.
- C26: found, F5-main-03.
- C27: found, F5-main-04.
- C28: found, F5-main-05.
- C29: found, F5-main-06.
- C30: found, F5-main-07.
- C31: found, F5-main-08. The cap is covered by D272 item 3's words, quoted and not stretched; the score delay and keys waits have no ruling found.
- C32: found, F5-main-09.
- C33: found, F5-main-10.
- N3: found, F5-main-11. The scout's "may be dead" is not right by reading.

## Side notes

- `play_chart.py:128-130`: the comment says "no ruling sets it" about the 240 s cap, but D272 item 3 does.
- `play_chart.py:15-16`: the header names `kept_gems` for the press, but the code reads `entry["gems"]` (K6).
- `game_tools.py:477-497`: the speed default, as in 10.
- `play_chart.py:293-304`: the `load_schedule` docstring says it raises `ValueError` for every refusal, but a pad with no `_KEY_FOR_PAD` row raises `KeyError`.
- N1 checks out against this file: `press_schedule.ts` holds no `kFrameMs`.
- The kit route's skip and drop events carry "no_frame_in_band" on dropped events too (`press_schedule.ts:1061`); `play_in_game` 1299-1300 adds the note to a dropped row.
- LS-S1 and LS-S2's measured frame steps (card 7ff4eef0) are already marked write-back to `docs/clone-hero/live-checks.md`; no new Clone Hero fact found.

## Homes not reached

- `tools/ch_mcp/kit_tools.py` lines 400-835 (ch_kit watch, status, `kit_press` at 638) and 905-1752 (`GamePlayer`, frame-probe text, `KitTools`).
- `tools/ch_mcp/game_tools.py` lines 540-1225 and 1390-1953 (`ch_run_chart` body, play session threads, status text).
- `tools/ch_mcp/bot_run.py` except the cap constants and `run_cap_s`.
- `tools/ch_mcp/agent/kit.ts` except the play and press handlers.
- `tools/ch_probe/experiments/stall_harness.py`, `edge_probe.py` and `overlay_logs.py`, the other callers of `play_chords`.
- The history of 150, 5 and 1 beyond commit ae03930c1.
- `tools/ch_mcp/tests/test_press_schedule.py` and the Python tests beyond a few grepped lines.
- ADRs 0011, 0013, 0014, 0021, 0023, the 2026-11-08 player audit's ledger and exits, and the other listed plans; an earlier-audit row id may exist for items 02, 04, 05 or 11.
