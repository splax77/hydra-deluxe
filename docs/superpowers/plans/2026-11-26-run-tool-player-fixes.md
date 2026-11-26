# Run-tool audit: player and kit agent fixes

Task RTA-T9-PLAN-PLAYER, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. Fixes land on main's tip, `f53a515472b8cee336af0e5201a43e1afa9e4e9b` (printed by `git rev-parse main` on 2026-11-26). Nothing here is built until the user says yes.

## The plain version

The audit found that the player (the Python script that presses a chart) and the kit agent (the script inside the game that picks the frame for each press) sometimes say one thing in two places, or guess at something the play already knows. This plan fixes the parts that live in the player's own files.

Four tasks can start on main today. PL1 fixes two wrong comments, makes the play remember that the song clock jumped back, and gives the two different "no frame in band" causes their own words. PL2 makes the run's reply read those facts instead of working them out again, and fixes three reply lines. PL3 adds tests that hold the Python and TypeScript copies of the stop and start-skip checks to the same answers. PL4 is one comment in the kit agent that cites the wrong page block.

Two more tasks wait. PL5 waits for the schedule plan to write each activation's screen number into the file. PB1 waits for the schedule branch to land on main, because the code it changes exists only there.

The kit agent's frame pick does not change (Q2, IN-93 and IN-95). No task edits a rule in `press_schedule.ts` or `kit.ts`.

Two changes would alter what a run does, and the user's words do not name them. They are under Questions, not in a task. Five rows cannot be built from the maps; they are under Stops.

## Owner map

The rows below are copied from the scouts' maps, cut to the rows this plan builds from. Ids keep their family: `F5-O3` is row O3 of `owner-map-F5.md`. The full rows, with every line number, are in `docs/audit/2026-11-26-run-tool-audit/owner-map-F5.md`, `owner-map-F1.md`, `owner-map-F2.md` and `owner-map-F3.md`.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| F5-O3: When a row says the press went down with "no frame in its band", which event said so? | The picker's flag (`press_schedule.ts:839-845`, on the event at `:1061`) and the player's `Press.no_frame_in_band` (`play_chart.py:169-172`, `:187`); `play_in_game` ORs them (`play_chart.py:1299`) into `NOTE_NO_FRAME_IN_BAND` (`kit_tools.py:813`) | Picker: "true when no frame could land in its band and it took the fallback frame". Player: "True on a press retime_from_end found no band for" | `split` |
| F5-O8: Has the song clock stopped moving or jumped back, so the run must stop? | `live.StoppedCheck` (`live.py:76-99`), `stopFor` (`press_schedule.ts:953-969`); numbers `STALL_S` (`live.py:61`), `JUMP_BACK_S` (`live.py:65`) | "the jump back and the stall follow in live.StoppedCheck's order" | `split` |
| F5-O9: Which presses does a run skip at the start because they are too close to the clock? | `live.first_note_index` (`live.py:191-199`), `skipAtLoad` (`press_schedule.ts:978-1005`); number `START_LEAD_MS` (`live.py:188`) | "skips every note less than this far ahead of the clock" | `split` |
| F5-O10: What cap does a run have, and what does the comment on it say? | `bot_run.run_cap_s` (`bot_run.py:432-436`) through `game_tools.cap_for_end` (`game_tools.py:169-173`); `RUN_CAP_S` (`play_chart.py:131`); decision-log D272 item 3 | D272 item 3: "the run cap of song length plus `bot_run.POLL_CAP_EXTRA_S` (60 s) when the folder is known, else 240 s" | `found` |
| F5-O14: What song speed does a schedule file mean when it has no `speed_percent`? | `song_speed_refusal` (`game_tools.py:526-545`, default at `:534`) and `load_schedule` (`play_chart.py:330`) | D318 item 2: "refuse a score file that lacks a key the play depends on" | `split` |
| F5-O15: What is the normal song speed, as one value? | `kNormalSpeedPercent` (`src/core/model.h:133`); the file's `speed_percent` (`replay_schedule.cpp:1121`) | "no Python line reads the constant, so `UNRECORDED_SCHEDULE_SPEED` and `GAME_DEFAULT_SONG_SPEED` are copies" (the scout's row) | `carry out` |
| F5-O21: How far does a squeeze's own end move when the game's read end lands off its plan? | `own_end_now_ms` with `_conversion_base` (branch `play_chart.py:448-467`); the file writes only "plan" (`replay_schedule.cpp:1518`, branch) | "the planned ones ... for a file that says `conversion_from: plan`, else the stored ones, as an older file's conversion was worked out" | `split` |
| F5-O22: How many chords did a run drop, and which? | `RunResult.dropped` (`play_chart.py:1324-1333`), `dropped_line` (`game_tools.py:270-275`), `_play_lines` (`game_tools.py:2090-2108`) | "Which chords play_chart dropped (a row saying DROPPED in the send column), each once" | `split` |
| F5-O23: Did the song clock jump back during the run? | The play's own knowledge (`play_chart.py:1235-1244`, `:907-927`); `RunResult` has no field for it | `game_tools.py:2083-2087`: "the rows it logged this run, not the counts, say whether the song clock jumped back" | `carry out` |
| F5-O25: At what song time did the game judge a probe press? | `judged_ms` on each sent row (`press_schedule.ts:96-98`, copied at `play_chart.py:1313-1314`) | "the song time the game judged it at (IN-93)" | `found` |
| F5-O27a: Which field does a play file's press send, and what does the header say? | `load_schedule` reads `entry["gems"]` (`play_chart.py:350-353`) | Header, `play_chart.py:15-16`: "its press sends the gems the schedule's `kept_gems` names." | `found` |
| F5-O27c: What does the `retime_from_end` docstring say, against what the function does? | The function's body on the branch | (branch only) | `found` |
| F5-O28: What does the `order:` line say about when a later group goes down? | Kit route `press_schedule.ts:828-836`; keys route `play_chart.py:956-962`; the line is `order_lines` (`game_tools.py:419-439`) | Keys route: "each later group goes out on the first clock read after the group before it was sent" | `split` |
| F2-O5: Is a judge time exactly on a note's hit-window edge inside the window? | TM-25 (`docs/clone-hero/03-timing.md:333-335`); the picker's header cites TM-27 (`press_schedule.ts:59-60`) | TM-25: "a press is valid up to and including the window end" | `split` |
| F3-O1: What number does the Nth activation carry in text a person reads (first = 1)? | `path_view.cpp:292`, `preview_view.cpp:803`, `pb_text.cpp:84`; the file's `index` is from 0, printed at `play_chart.py:323`, `:325` | `path_view.h:165`: "1-based; the row's ##act<number> id" | `split` |

## What the user's words bind

D354 item 5 says a tool rule with an engine owner calls it, a rule with none goes to its family's Owner map, and run-tool text numbers activations and paths from 1. `log.md`, "T9 owner maps and the pass rule", says F5-O2 (the keys route's judge delay) and F5-O7b (how close two presses on one pad may be) take no change and go on the open list. "The wording of a message can go through as recommended" (D354) covers the reply-line wording in PL2.

## Tasks

### PL1: the player tells the truth about itself

Files owned: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_mcp/kit_tools.py`, `tools/ch_probe/tests/test_play_chart.py`, `tools/ch_probe/tests/test_play_in_game.py`, `tools/ch_mcp/tests/test_kit_tools.py`.

Blocked by: nothing. Rows closed: L-F5-006, L-F5-007, L-F5-019, L-F5-053, L-F5-054, L-F5-069 (main's copy), L-F2-034, and the play half of L-F5-041.

What it does, in four small steps.

1. The file header says a declined chord's press sends the gems `kept_gems` names. The loader reads the press's own `gems` (F5-O27a, P7). The header is changed to say that.
2. The comment on `RUN_CAP_S` says "no ruling sets it". Decision-log D272 item 3 does (F5-O10, P8, P9). The comment is changed to name D272 item 3 and to stop saying the opposite. It names where the rule lives and does not restate it.
3. The play knows the moment the song clock jumps back, on both routes, and then throws its result away and starts a new one (F5-O23, P5, P6). `RunResult` gains one field, `jumped_back`, the number of times that happened. Each of the two restart places sets it on the new result to the old count plus one. Nothing else about a restart changes.
4. A press row's note says `no_frame_in_band` for two different causes (F5-O3, P3, P4). The picker's cause keeps that word. The player's cause, a read end that left the press no band, gets its own word, `band_emptied_by_read`, as a new constant beside the old one in `kit_tools.py`. `play_in_game` stops ORing the two: it writes each word only for its own flag, and both when both are set.

Acceptance criteria, each with its check.

- A1. A kit-route play fed a `jumped_back` stop event, then a normal run to the end, returns a result with `jumped_back == 1`; with two jump events, 2; with none, 0. Test in `test_play_in_game.py`, through the real `play_in_game` with the test file's existing fake player.
- A2. A keys-route play whose clock falls back by more than `live.JUMP_BACK_S` (read by name) returns `jumped_back == 1`, and 0 on a run with no fall. Test in `test_play_chart.py`, through `play_chords`.
- A3. A row for a sent event whose `no_frame_in_band` is true, on a press whose own flag is false, carries the picker's word and not the player's. A row for a press whose own flag is true (made by the real `retime_from_end` on a read end before the window's front edge), with an event flag of false, carries the player's word and not the picker's. A row with both carries both. Test in `test_play_in_game.py`. The test reads both words by constant name.
- A4. The header and the cap comment are read by the reviewer against P7 and P9; no test pins comment text.

### PL2: the reply reads what the play recorded

Files owned: `tools/ch_mcp/game_tools.py`, `tools/ch_probe/experiments/edge_probe.py`, `tools/ch_mcp/tests/test_game_tools.py`, and the test file that already covers `edge_probe.probe_row_lines` (the executor finds it with one grep and names it in its report).

Blocked by: PL1 (it reads `RunResult.jumped_back`). Rows closed: the reply half of L-F5-041, L-F5-039, L-F5-040, L-F5-043, L-F5-044, L-F5-064, L-F2-044.

What it does, in four small steps.

1. `_play_lines` decides the clock jumped back by comparing two row counts (P10). It reads `result.jumped_back` instead (F5-O23). The line's text stays as it is.
2. A chord whose first press was sent and whose later group was dropped shows as sent in the sent line and as dropped in the dropped list (F5-O22, P11). `dropped_line` keeps listing every chord with a dropped row, and marks a chord whose first row was not dropped as `(later group only)`. It reads only the rows' send column. No count changes.
3. The probe line says "pressed N ms early" from the clock on the frame the press was written. The row already holds `judged_ms`, the time the game judged it (F5-O25, P12, P13). The line reads `judged_ms` and says "judged". A row with no `judged_ms` (a keys-route row, or a press the stop lifted first) keeps the old number and says "sent", so the word matches what was measured.
4. The `order:` line says "the frame after" on both routes. The keys route has no frame (F5-O28, P14, P15). `order_lines` takes the route. On the kit route the text is unchanged. On the keys route it says "on the next clock read", the keys route's own words.

Acceptance criteria.

- B1. `_play_lines` on a finished play whose result has `jumped_back == 1` and equal row counts prints the jumped-back line; with `jumped_back == 0` and unequal row counts it does not. This fails if the row-count compare is left in.
- B2. Rows from a real kit-route play (the real `play_in_game`, fed one sent head and one dropped later group of the same chord) give a dropped line that names the chord with `(later group only)`; a chord whose head row is dropped has no such mark.
- B3. `probe_row_lines` on a row with `chart_ms`, `clock_ms_at_press` and a different `judged_ms` prints the lead worked from `judged_ms` with the word "judged". On a row with no `judged_ms` it prints the lead from `clock_ms_at_press` with the word "sent". The test rows come from a scheduler run through the real `play_in_game`, not typed by hand.
- B4. `order_lines` for a split chord prints "the frame after" for `ROUTE_KIT` and "on the next clock read" for `ROUTE_KEYS`, both routes read by constant name.

### PL3: the Python and TypeScript checks are held to one answer

Files owned: `tools/ch_mcp/tests/test_press_schedule.py` only. It changes no product code.

Blocked by: nothing. Rows closed: L-F5-015, L-F5-016, L-F5-018 (the part that can be held; see Stops for the frame part), L-F5-008.

The stop check and the start skip are each written once in Python and once in TypeScript, because one runs outside the game and one inside (F5-O8, F5-O9, P16 to P19). Neither language can call the other. So one set of clock reads is fed to both, and the test requires the same answer from each. The three numbers are read from `live.py` by name and sent in the play message, as the real play sends them (P20). The test file's `play()` helper types its own 150, 5000 and 1000 (P21); the new cases pass `live`'s values over them.

Acceptance criteria.

- C1. Jump back. For a fall of exactly `JUMP_BACK_S` and for one clock step more, `live.StoppedCheck.check` and the scheduler's stop agree: neither stops at exactly the limit, both stop past it.
- C2. Stall. For a held clock over exactly `STALL_S` of wall time and for one wall step more, both agree in the same way.
- C3. Start skip. For a first press exactly `START_LEAD_MS` ahead of the first clock, and one step nearer, `live.first_note_index` and the scheduler's `skipped` event agree on whether it is skipped.
- C4. Back edge. A head whose predicted judge time is exactly its window's back edge is sent, and one step later is dropped (TM-25, P22). This is the kit side of F5-O4's "equal is inside".
- Each case states the expected behaviour in words and takes the answer from the production code on both sides. None pins a number copied from a run.

### PL4: the picker's header cites the right page block

Files owned: `tools/ch_mcp/agent/press_schedule.ts` (one comment line).

Blocked by: nothing. Rows closed: the kit half of L-F2-002, L-F2-035 and L-F2-036 (F2-O5).

The picker's header says a window's edges are "both inside (TM-27)" (P23). TM-25 is the block that holds that rule (P22). The comment is changed to name TM-25. No code line changes, so the compiled agent does not change. Whether a comment edit needs the compiled agent rebuilt is unchecked (P36): the executor reads the stamp check before it edits, and if a rebuild is needed it says so in its report and the main session does it.

Acceptance criteria.

- D1. The reviewer reads the comment against TM-25's heading. No test pins comment text.

### PL5: the refusal names an activation the way the screen does

Files owned: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/tests/test_play_chart.py`.

Blocked by: PL1 (same file), and by the schedule plan's task that writes each activation's screen number into the schedule file (the F3-O1 merge; that plan names the task and the field). Rows closed: the `play_chart.py` half of the F3-O1 rows (the main session matches the exact ids from `exits.md` when the schedule plan names its task).

`load_schedule`'s refusal for a squeeze the game cannot make prints `activation {index}` from the file's 0-based `index` (P24). D354 item 5 says run-tool text numbers activations from 1. The number is the screens' (F3-O1), and three screen sites count it today. So the player does not add one itself: that would be a fourth copy. It prints the field the schedule plan writes. That field does not exist yet (P35, unchecked), so this task does not start until that plan's task has merged.

Acceptance criteria.

- E1. A schedule file made by `hydra_replay schedule` from a checked-in chart with an infeasible squeeze in its second activation is refused with text that says activation 2. The test reads the number from the file's new field and requires the refusal to hold it. The main session makes the file, because that needs a build.
- E2. A file without the new field is refused naming the key, as every other missing key is (P25).

### PB1: one conversion base, and the docstring that matches

Files owned: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/tests/test_play_chart.py`.

Blocked by: `claude/schedule-refusal-fixes` landing on main (not planned here), PL1 and PL5 (same file). Rows closed: L-F5-032, L-F5-033, L-F1-030, L-F5-061, and the `play_chart.py` comment of L-F2-041.

On the branch the player keeps two bases for the read-end sum and picks one by the file's `conversion_from` key (P26). The file writes only "plan" (F5-O21). So the second base answers for a file nobody writes. The stored base goes. A press timed from an end read whose file lacks `conversion_from` is refused naming the key, the way the loader refuses every other missing key (P25). The `retime_from_end` docstring is rewritten to say what the function does on the branch: the plan base, and the floor (F5-O27c). The TM-50 comment in this file points at `src/core/pad_order.h`, which exists once the branch sits on main (F2-O13).

P27 is unchecked: the executor reads how the branch's loader reads `conversion_from` before it edits, and stops if a value other than "plan" is accepted anywhere else.

Acceptance criteria.

- F1. `own_end_now_ms` on a press loaded from a real branch-made schedule file gives the same result as before for that file. The test takes the expected value from the file's own fields through the one remaining sum, not from a typed number.
- F2. The same file with `conversion_from` removed from one press is refused with text naming the key.
- F3. The reviewer reads the docstring against the function's body.

## Visible changes

Every change someone can see, with its text before and after.

| Where | Before | After | Task |
|---|---|---|---|
| A press row's `agent_note`, when a read end left the press no band | `no_frame_in_band` | `band_emptied_by_read` | PL1 |
| A press row's `agent_note`, when the picker found no frame in the band | `no_frame_in_band` | `no_frame_in_band` (unchanged) | PL1 |
| The reply's dropped line, chord 12's later group dropped and its head sent | `dropped: chords 12` | `dropped: chords 12 (later group only)` | PL2 |
| The reply's probe line, kit route | `probe chord 40: asked 30 ms early, pressed 31.5 ms early, score step 50` | `probe chord 40: asked 30 ms early, judged 30 ms early, score step 50` | PL2 |
| The reply's probe line, a row with no judge time | `... pressed 31.5 ms early ...` | `... sent 31.5 ms early ...` | PL2 |
| The reply's order line, keys route | `order: chords 7 (red, then kick the frame after)` | `order: chords 7 (red, then kick on the next clock read)` | PL2 |
| The jumped-back line | shown when two row counts differ | shown when the play recorded a jump; same text | PL2 |
| The infeasible-squeeze refusal | `chord 90 (activation 1, SqIn, ...)` for the second activation | `chord 90 (activation 2, SqIn, ...)` | PL5 |
| A branch-made file with no `conversion_from` | played with the stored base | refused: `... has no \`conversion_from\`; make the file again with hydra_replay schedule` | PB1 |

The chord numbers and leads above are made-up fillers to show the wording. Each task's test takes its values from a real play.

All of these are message wording, a carried-out value, or a refusal the recorded choice D318 item 2 already covers. None changes a score or a Hydra screen.

## Questions

1. **A later press of a split chord, on the keys route, after its window has closed.** The kit route drops a later group once its judge time is past its window's back edge (`press_schedule.ts:832-835`). The keys route tests only the chord's first press (`play_chart.py:939-940`) and then sends every later group whatever the clock says (`:959-962`). The game's rule is TM-25: a note is missed once the clock is strictly past its window end. So today the keys route can send a press the game can only count as a miss. Should the keys route test each later group against its own back edge, with the clock read it already takes for that group, and drop it when past? A yes adds one small task on `play_chart.py` after PL1. Rows: L-F5-009. It changes what a keys-route run sends, which is why it is asked.

2. **A schedule file with no `speed_percent`.** `song_speed_refusal` reads such a file as made at 100% and plays it (`game_tools.py:534`). `load_schedule` refuses a file without a key it reads. D318 item 2 chose "Stop the run (Recommended)" for "a score file that lacks a key the play depends on", but the audit's ledger says the speed key did not exist when that was answered, and the scout left it to the user. Should a file with no `speed_percent` be refused, with "make it again with hydra_replay schedule"? A yes adds one small step to PL2: the default goes, and so does `UNRECORDED_SCHEDULE_SPEED`, which closes L-F5-023 (speed part), L-F5-025, L-F5-055 and L-F5-026. `GAME_DEFAULT_SONG_SPEED` stays either way: it answers a different question, the speed of a game whose start set none, and its home is the Clone Hero page it cites.

## Stops

Rows the plan cannot build from the maps. Each needs the main session.

- **F3-O2, path numbers in the run tool's refusal (`game_tools.py:506`).** The text prints the file's path index from 0 beside the caller's `path_index`, also from 0. D354 says text numbers paths from 1. The F3 map says whether the `path_index` argument and the file's field move is not in the user's words. Printing the path from 1 beside an argument that counts from 0 would make the refusal contradict itself. No task until the main session gives the row.
- **F1-O9 and F1-O10 on main, the Python band and fallback edges (`play_chart.py:538`, `:546`, `:599`).** When the read end lands exactly on the window's back edge, `moved_band` empties the band and the fallback test keeps the press. The thresholds are fields the schedule writes, and what "equal" means for them is the file's. The player's comparison can only follow the schedule plan's fix. This plan needs that plan's task id to name as a blocker; until then there is no player task.
- **F5-O16 to F5-O20, the same-pad floor rows (L-F5-029, -030, -031, -034, -035, -036, -046, -047), and L-F5-037 and -038.** The file refuses a chord the player would play, the file writes a fallback the player moves, and the floor is not moved when a read moves the earlier band. Each fix starts in `tools/replay_schedule.cpp`, on the branch. The player's `_floored`, `_after_floor` and `_plain_at` (P28) then follow what the file writes. Same need: the schedule plan's task ids.
- **F5-O24 and F2-O15, which skipped fill earned the points between two presses (L-F5-042, L-F2-043).** The line's rule ("the latest declined chord not yet credited") is the reply builder's own. F2-O15 is `none`. F5-O24 names per-gem points in the file, which answer how much a gem is worth, not which chord earned a rise; using them for that would be using an owner for a question its words do not claim. `log.md` says the row is taken "as recommended", and no recommendation says what the line should print. Not built.
- **F5-O13, a chord that is the read chord of two activations (L-F5-023 reads part, L-F5-024).** The file can write two reads and the player refuses them. No chart is shown that reaches it. The player's refusal is loud and stays. A fix needs a real chart first.

## Rows this plan leaves, and why

- L-F5-001, -002 (kit side, F5-O1): `found`. `JUDGE_FRAMES` already cites IN-93. Nothing to build. Keys side (F5-O2): `none`; `log.md` says no change, open list.
- L-F5-003, -004, -005: Q2, no change.
- L-F5-010, and the frame part of L-F5-018: the two routes differ because the keys route has no judge time to predict (F5-O2, `none`). No change, by `log.md`.
- L-F5-011, -012, -013 (F5-O5, F5-O6): the keys side waits on F5-O2 and Question 1. The older `kit.ts` press handler takes no chart window and no schedule; its own comment says it follows the play route's frame rule. The pad wait in the picker has no sentence of its own to merge onto. Left as they are.
- L-F5-014: the hold (F5-O7a) is `found`, no change. The gap (F5-O7b) is `none`; `log.md` says no change, open list.
- L-F5-020, -021 (F5-O11, F5-O12): the pad tables agree for every in-scope pad. The one case that differs, red or kick with a cymbal flag, is out of scope by the user's words (`log.md`, "Scope decisions").
- L-F5-059 (F5-O27b): the card's write-back marker. The main session clears write-back markers (`CLAUDE.md`, "Past sessions"); no agent task.
- Every F5 row marked `no change` or exit 4 in `exits.md`.

## Other plans

- **Schedule plan** (`tools/replay_schedule.*`, `tools/replay.cpp`, `src`): F5-O26 (Q1, L-F5-027, -028, -048, -049: stop writing the empty press; the player's keys filter and the agent's refusal then have nothing to answer and are left alone), F5-O4's helper comment that cites TM-27, F5-O16 to F5-O20, the C++ half of F5-O21, F3-O1's merge and new field (blocks PL5), F1-O8 to F1-O10, F2-O4, F2-O6.
- **Compare-tools plan**: none of this plan's rows. `edge_probe.py` is owned here by PL2; if the compare-tools plan also edits it, one must be the other's blocker.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The play records each clock jump on both routes | PL1 step 3 | PL1 | A1 (kit, counts 0, 1, 2) and A2 (keys) |
| Each "no frame" cause has its own word, never the other's | PL1 step 4 | PL1 | A3, all three flag pairs |
| The header and cap comment match the code and D272 | PL1 steps 1, 2 | PL1 | A4, reviewer read |
| The reply reads the recorded jump, not row counts | PL2 step 1 | PL2 | B1, both directions |
| A later-group-only drop is marked; no count changes | PL2 step 2 | PL2 | B2 |
| The probe line shows the judge time when the row has one, and says "sent" when it has none | PL2 step 3 | PL2 | B3, both row kinds |
| The order line uses each route's own words | PL2 step 4 | PL2 | B4, both routes |
| The Python and TypeScript stop checks agree at both limits | PL3 | PL3 | C1, C2 |
| The two start skips agree at the lead's edge | PL3 | PL3 | C3 |
| A judge time on the back edge is inside | PL3 | PL3 | C4 |
| PL3 changes no product code | PL3 files line | PL3 | the reviewer reads the diff's file list |
| The picker's header names TM-25 | PL4 | PL4 | D1 |
| The kit agent's frame pick does not change | The plain version | PL4, PL3 | PL4's diff holds one comment line; C4 and the file's existing pick tests still pass |
| The refusal prints the screens' activation number and adds no count of its own | PL5 | PL5 | E1, E2 |
| One conversion base; a file without the key is refused | PB1 | PB1 | F1, F2 |
| The docstring matches the function | PB1 | PB1 | F3 |
| No task holds a change the user's words did not ask for | Questions | none (Questions 1, 2) | the reviewer reads Visible changes against the tasks |

## Out of scope

For the user to approve: the Stops list, and the rows under "Rows this plan leaves".

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Main's tip is f53a515472b8cee336af0e5201a43e1afa9e4e9b, and the F5 map was read at it | code | `docs/audit/2026-11-26-run-tool-audit/owner-map-F5.md:3` | checked 2026-11-26; `git rev-parse main` printed the same hash |
| P2: The F5 rows and their exits are as this plan lists them | code | `docs/audit/2026-11-26-run-tool-audit/exits.md:203-271` | checked 2026-11-26 |
| P3: `play_in_game` ORs the event's flag and the press's flag into one note word | code | `tools/ch_probe/experiments/play_chart.py:1296-1301` | checked 2026-11-26 |
| P4: The one note word is `NOTE_NO_FRAME_IN_BAND`, and its comment names both causes | code | `tools/ch_mcp/kit_tools.py:810-813` | checked 2026-11-26 |
| P5: On the kit route a jumped-back stop event replaces the result with a new `RunResult()` | code | `tools/ch_probe/experiments/play_chart.py:1235-1244` | checked 2026-11-26 |
| P6: On the keys route `ClockJumpedBack` replaces the result the same way, and `RunResult` has no jump field | code | `tools/ch_probe/experiments/play_chart.py:907-927`, `tools/ch_probe/experiments/play_chart.py:683-729` | checked 2026-11-26 |
| P7: The header names `kept_gems`; the loader reads the press's `gems` | code | `tools/ch_probe/experiments/play_chart.py:12-16`, `tools/ch_probe/experiments/play_chart.py:350-353` | checked 2026-11-26 |
| P8: The cap comment says no ruling sets the 240 s | code | `tools/ch_probe/experiments/play_chart.py:128-131` | checked 2026-11-26 |
| P9: D272 item 3 records the run cap of song length plus 60 s, else 240 s | code | `docs/audit/2026-10-03-fix-decisions.md:1256` | checked 2026-11-26 |
| P10: `_play_lines` infers a jump from `logged != len(rows)` | code | `tools/ch_mcp/game_tools.py:2083-2108` | checked 2026-11-26 |
| P11: `dropped_line` lists each chord with a DROPPED row once; the kit route counts a drop only for a head | code | `tools/ch_mcp/game_tools.py:270-275`, `tools/ch_probe/experiments/play_chart.py:1324-1333` | checked 2026-11-26 |
| P12: `probe_row_lines` works its lead from `clock_ms_at_press` and prints "pressed" | code | `tools/ch_probe/experiments/edge_probe.py:182-198` | checked 2026-11-26 |
| P13: A sent row carries `judged_ms` when the event has one; the scheduler's header calls it the time the game judged the press | code | `tools/ch_probe/experiments/play_chart.py:1313-1314`, `tools/ch_mcp/agent/press_schedule.ts:96-99` | checked 2026-11-26 |
| P14: `order_lines` takes no route and prints "the frame after" | code | `tools/ch_mcp/game_tools.py:419-439` | checked 2026-11-26 |
| P15: The route is settled before the schedule's plan lines are built; the keys route sends a later group on the next clock read | code | `tools/ch_mcp/game_tools.py:1292-1314`, `tools/ch_probe/experiments/play_chart.py:956-962` | checked 2026-11-26 |
| P16: `StoppedCheck.check` stops on a fall strictly past `JUMP_BACK_S` and a hold strictly past `STALL_S` | code | `tools/ch_probe/experiments/live.py:60-99` | checked 2026-11-26 |
| P17: `stopFor` tests the same two limits, strict the same way | code | `tools/ch_mcp/agent/press_schedule.ts:950-969` | checked 2026-11-26 |
| P18: `first_note_index` skips a note strictly less than `START_LEAD_MS` ahead | code | `tools/ch_probe/experiments/live.py:186-199` | checked 2026-11-26 |
| P19: `skipAtLoad` skips a head strictly less than the start lead ahead and reports a `skipped` event | code | `tools/ch_mcp/agent/press_schedule.ts:971-1005` | checked 2026-11-26 |
| P20: The play message carries `live.START_LEAD_MS`, `live.STALL_S` and `live.JUMP_BACK_S` | code | `tools/ch_probe/experiments/play_chart.py:1158-1163` | checked 2026-11-26 |
| P21: The scheduler test drives the real `press_schedule.ts` through Node, and its `play()` helper types its own three numbers | code | `tools/ch_mcp/tests/test_press_schedule.py:1-141` | checked 2026-11-26 |
| P22: TM-25 says a press is valid up to and including the window end, proven in the game's code | data | `docs/clone-hero/03-timing.md:333-336` | checked 2026-11-26 |
| P23: The picker's header cites TM-27 for "both inside"; the picker drops a press only when its prediction is strictly past the back edge | code | `tools/ch_mcp/agent/press_schedule.ts:59-60`, `tools/ch_mcp/agent/press_schedule.ts:832-849` | checked 2026-11-26 |
| P24: The infeasible-squeeze refusal prints the file's activation `index` as it is | code | `tools/ch_probe/experiments/play_chart.py:318-332` | checked 2026-11-26 |
| P25: A missing key in a schedule file is refused naming the key | code | `tools/ch_probe/experiments/play_chart.py:263-279` | checked 2026-11-26 |
| P26: On the branch the player picks the plan base or the stored base by `conversion_from` | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/ch_probe/experiments/play_chart.py:448-467` | checked 2026-11-26, at the branch pin a1f07c97 |
| P27: On the branch the loader accepts no `conversion_from` value but "plan" or a missing key | unchecked | `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/ch_probe/experiments/play_chart.py` (lines 444-445 only were read; the loader's read of the key was not) | PB1 |
| P28: On the branch the player holds `_floored`, `_after_floor` and `_plain_at` | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/ch_probe/experiments/play_chart.py:605-639` | checked 2026-11-26, at the branch pin |
| P29: The keys route tests only the head against its back edge and sends later groups unchecked | code | `tools/ch_probe/experiments/play_chart.py:937-962` | checked 2026-11-26 |
| P30: `song_speed_refusal` reads a missing `speed_percent` as 100 | code | `tools/ch_mcp/game_tools.py:511-545` | checked 2026-11-26 |
| P31: D318 item 2 records "Stop the run (Recommended)" for a score file that lacks a key the play depends on | code | `docs/audit/2026-10-03-fix-decisions.md:1833` | checked 2026-11-26 |
| P32: D354 item 5 says run-tool text numbers activations and paths from 1 | code | `docs/audit/2026-10-03-fix-decisions.md:2051` | checked 2026-11-26 |
| P33: F5-O2 and F5-O7b take no change and go on the open list | code | `docs/audit/2026-11-26-run-tool-audit/log.md:104-109` | checked 2026-11-26 |
| P34: The older `kit.ts` press handler's comment says it follows the play route's frame rule | code | `tools/ch_mcp/agent/kit.ts:524-560` | checked 2026-11-26 |
| P35: The schedule plan will write an activation's screen number into the file | unchecked | `docs/audit/2026-11-26-run-tool-audit/owner-map-F3.md` (it names the split and no field) | PL5 (its blocker line; the task does not start until that plan's task has merged) |
| P36: A comment-only edit to `press_schedule.ts` needs no rebuild of the compiled agent | unchecked | `tools/ch_mcp/agent/press_schedule.ts` (the stamp files beside it were listed, not read) | PL4 |

This plan has no live steps: every check is a Python test that needs no game.
