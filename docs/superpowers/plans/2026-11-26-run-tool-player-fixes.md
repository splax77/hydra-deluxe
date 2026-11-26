# Run-tool audit: player and kit agent fixes

Task RTA-T9-PLAN-PLAYER, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, written at main `f53a515472b8cee336af0e5201a43e1afa9e4e9b`. Task J1 joined it with the schedule plan (`2026-11-26-run-tool-schedule-fixes.md`) and the compare plan (`2026-11-26-run-tool-compare-fixes.md`) and reread it at `ebc354cd59348991418285a3f3bb5f865c398cf6`, whose `src` and `tools` match main `58811e1b98dcc89ed582f36ef97867b6b9b41035`. Nothing here is built until the user says yes.

## What moved on main since the draft

Main merged the song hold and the miss trace between the two tips. Five files this plan cites changed: `press_schedule.ts`, `game_tools.py`, `kit_tools.py`, `kit.ts` and `live.py`. `play_chart.py` and `edge_probe.py` did not. Every line number below is the new one.

One change touches a task. Both stop checks now count a stall only once the song clock has moved, so a song held still before its release is not a stall. The scheduler always works that way. `live.StoppedCheck` does so only when it is built with `wait_for_move=True`; built without it, it still counts from the first read. PL3's stall case is rewritten for this (C2). The difference between the two forms is new on main and the audit never saw it; J1's report names it for the main session, and no task here changes it.

No change on main makes a task unneeded.

## The plain version

The audit found that the player (the Python script that presses a chart) and the kit agent (the script inside the game that picks the frame for each press) sometimes say one thing in two places, or guess at something the play already knows. This plan fixes the parts that live in the player's own files.

Four tasks can start on main today. PL1 fixes two wrong comments, makes the play remember that the song clock jumped back, and gives the two different "no frame in band" causes their own words. PL2 makes the run's reply read those facts instead of working them out again, fixes two reply lines, and makes the path refusal count paths from 1. PL3 adds tests that hold the Python and TypeScript copies of the stop and start-skip checks to the same answers. PL4 is one comment in the kit agent that cites the wrong page block.

Two more tasks wait. PL5 follows PL1, because both edit `play_chart.py`; it makes the refusal count activations from 1 and gives the Python tools one function for that number. PB1 waits for the schedule branch to land on main, because the code it changes exists only there.

The kit agent's frame pick does not change (Q2, IN-93 and IN-95). No task edits a rule in `press_schedule.ts` or `kit.ts`.

One change would have altered what a keys-route run sends, and the user's words do not name it. It was Question 1, item 1 of "For the user" at the top of the schedule plan. No kept run shows a later press sent past its window, so it is decided: no change, no task PL6. Nothing is left under Stops: task J1 settled each from the user's recorded words, and `docs/audit/2026-11-26-run-tool-audit/log.md`, section "J1", holds each settlement.

The order of every task across the three plans, and which task owns which file when, is the table in the schedule plan's "Other plans" section.

## Owner map

The rows below are copied from the scouts' maps, cut to the rows this plan builds from. Ids keep their family: `F5-O3` is row O3 of `owner-map-F5.md`. The full rows, with every line number, are in `docs/audit/2026-11-26-run-tool-audit/owner-map-F5.md`, `owner-map-F1.md`, `owner-map-F2.md` and `owner-map-F3.md`.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| F5-O3: When a row says the press went down with "no frame in its band", which event said so? | The picker's flag (`press_schedule.ts:855-861`, on the event at `:1083`) and the player's `Press.no_frame_in_band` (`play_chart.py:169-172`, `:187`); `play_in_game` ORs them (`play_chart.py:1299`) into `NOTE_NO_FRAME_IN_BAND` (`kit_tools.py:814`) | Picker: "true when no frame could land in its band and it took the fallback frame". Player: "True on a press retime_from_end found no band for" | `split` |
| F5-O8: Has the song clock stopped moving or jumped back, so the run must stop? | `live.StoppedCheck` (`live.py:76-106`), `stopFor` (`press_schedule.ts:974-991`); numbers `STALL_S` (`live.py:61`), `JUMP_BACK_S` (`live.py:65`) | "the jump back and the stall follow in live.StoppedCheck's order" | `split` |
| F5-O9: Which presses does a run skip at the start because they are too close to the clock? | `live.first_note_index` (`live.py:198-206`), `skipAtLoad` (`press_schedule.ts:1000-1027`); number `START_LEAD_MS` (`live.py:195`) | "skips every note less than this far ahead of the clock" | `split` |
| F5-O10: What cap does a run have, and what does the comment on it say? | `bot_run.run_cap_s` (`bot_run.py:432-436`) through `game_tools.cap_for_end` (`game_tools.py:172-176`); `RUN_CAP_S` (`play_chart.py:131`); decision-log D272 item 3 | D272 item 3: "the run cap of song length plus `bot_run.POLL_CAP_EXTRA_S` (60 s) when the folder is known, else 240 s" | `found` |
| F5-O14: What song speed does a schedule file mean when it has no `speed_percent`? | `song_speed_refusal` (`game_tools.py:529-548`, default at `:537`) and `load_schedule` (`play_chart.py:330`) | D318 item 2: "refuse a score file that lacks a key the play depends on" | `split` |
| F5-O15: What is the normal song speed, as one value? | `kNormalSpeedPercent` (`src/core/model.h:133`); the file's `speed_percent` (`replay_schedule.cpp:1121`) | "no Python line reads the constant, so `UNRECORDED_SCHEDULE_SPEED` and `GAME_DEFAULT_SONG_SPEED` are copies" (the scout's row) | `carry out` |
| F5-O21: How far does a squeeze's own end move when the game's read end lands off its plan? | `own_end_now_ms` with `_conversion_base` (branch `play_chart.py:448-467`); the file writes only "plan" (`replay_schedule.cpp:1518`, branch) | "the planned ones ... for a file that says `conversion_from: plan`, else the stored ones, as an older file's conversion was worked out" | `split` |
| F5-O22: How many chords did a run drop, and which? | `RunResult.dropped` (`play_chart.py:1324-1333`), `dropped_line` (`game_tools.py:273-278`), `_play_lines` (`game_tools.py:2188-2208`) | "Which chords play_chart dropped (a row saying DROPPED in the send column), each once" | `split` |
| F5-O23: Did the song clock jump back during the run? | The play's own knowledge (`play_chart.py:1235-1244`, `:907-927`); `RunResult` has no field for it | `game_tools.py:2183-2187`: "the rows it logged this run, not the counts, say whether the song clock jumped back" | `carry out` |
| F5-O25: At what song time did the game judge a probe press? | `judged_ms` on each sent row (`press_schedule.ts:98-100`, copied at `play_chart.py:1313-1314`) | "the song time the game judged it at (IN-93)" | `found` |
| F5-O27a: Which field does a play file's press send, and what does the header say? | `load_schedule` reads `entry["gems"]` (`play_chart.py:350-353`) | Header, `play_chart.py:15-16`: "its press sends the gems the schedule's `kept_gems` names." | `found` |
| F5-O27c: What does the `retime_from_end` docstring say, against what the function does? | The function's body on the branch | (branch only) | `found` |
| F5-O28: What does the `order:` line say about when a later group goes down? | Kit route `press_schedule.ts:844-852`; keys route `play_chart.py:956-962`; the line is `order_lines` (`game_tools.py:422-442`) | Keys route: "each later group goes out on the first clock read after the group before it was sent" | `split` |
| F2-O5: Is a judge time exactly on a note's hit-window edge inside the window? | TM-25 (`docs/clone-hero/03-timing.md:333-335`); the picker's header cites TM-27 (`press_schedule.ts:61-62`) | TM-25: "a press is valid up to and including the window end" | `split` |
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

Files owned: `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/tests/test_game_tools.py`.

Blocked by: PL1 (it reads `RunResult.jumped_back`) and PL5 (it calls PL5's number function). It blocks the compare plan's CF6, which owns the same two files after it. Rows closed: the reply half of L-F5-041, L-F5-039, L-F5-040, L-F5-064, L-F2-044, and the text half of L-F3-005, -031, -032, -033, -050.

The draft's step 3 changed the probe line in `edge_probe.py` to read `judged_ms`. The compare plan's CF7 does the same fix in the same function, so J1 gave it to CF7, with rows L-F5-043 and L-F5-044, and took `edge_probe.py` out of this task. Step 3 and check B3 are kept below as struck numbers so the other numbers do not move.

What it does, in four small steps (1, 2, 4 and 5).

1. `_play_lines` decides the clock jumped back by comparing two row counts (P10). It reads `result.jumped_back` instead (F5-O23). The line's text stays as it is.
2. A chord whose first press was sent and whose later group was dropped shows as sent in the sent line and as dropped in the dropped list (F5-O22, P11). `dropped_line` keeps listing every chord with a dropped row, and marks a chord whose first row was not dropped as `(later group only)`. It reads only the rows' send column. No count changes.
3. Moved to the compare plan's CF7.
4. The `order:` line says "the frame after" on both routes. The keys route has no frame (F5-O28, P14, P15). `order_lines` takes the route. On the kit route the text is unchanged. On the keys route it says "on the next clock read", the keys route's own words.
5. `path_index_refusal` prints the file's path index as it is, from 0 (P37). D354 item 5 says run-tool text numbers paths from 1. The `path_index` argument and the file's `path_source.index` stay counted from 0, because they are data, not text (`log.md`, "J1"). So the text names each path the way a person counts it, through PL5's function, and names each `path_index` by its own name with its own value. The two can then never read as one number counted two ways.

Acceptance criteria.

- B1. `_play_lines` on a finished play whose result has `jumped_back == 1` and equal row counts prints the jumped-back line; with `jumped_back == 0` and unequal row counts it does not. This fails if the row-count compare is left in.
- B2. Rows from a real kit-route play (the real `play_in_game`, fed one sent head and one dropped later group of the same chord) give a dropped line that names the chord with `(later group only)`; a chord whose head row is dropped has no such mark.
- B3. Moved to the compare plan's CF7 with step 3.
- B4. `order_lines` for a split chord prints "the frame after" for `ROUTE_KIT` and "on the next clock read" for `ROUTE_KEYS`, both routes read by constant name.
- B5. `path_index_refusal` on a schedule made from the first path, asked for the second, returns text that holds the number PL5's function gives for each of the two places, and holds each `path_index` value beside the word `path_index`. The test calls PL5's function for the expected numbers. It fails if the text prints a bare 0-based index as a path number.
- B6. `path_index_refusal` asked for the same `path_index` the file holds returns no refusal, for the first path and for the second. This fails if the argument's own base moved.

### PL3: the Python and TypeScript checks are held to one answer

Files owned: `tools/ch_mcp/tests/test_press_schedule.py` only. It changes no product code.

Blocked by: nothing. Rows closed: L-F5-015, L-F5-016, L-F5-018 (the part that can be held; see Stops for the frame part), L-F5-008.

The stop check and the start skip are each written once in Python and once in TypeScript, because one runs outside the game and one inside (F5-O8, F5-O9, P16 to P19). Neither language can call the other. So one set of clock reads is fed to both, and the test requires the same answer from each. The three numbers are read from `live.py` by name and sent in the play message, as the real play sends them (P20). The test file's `play()` helper types its own 150, 5000 and 1000 (P21); the new cases pass `live`'s values over them.

Acceptance criteria.

- C1. Jump back. For a fall of exactly `JUMP_BACK_S` and for one clock step more, `live.StoppedCheck.check` and the scheduler's stop agree: neither stops at exactly the limit, both stop past it.
- C2. Stall. Main changed both checks after the draft: each counts a stall only once the clock has moved (P16, P17). The scheduler always does. `StoppedCheck` does when built with `wait_for_move=True`, so the test builds it that way, the form that matches the scheduler. First, the clock moves once and then holds: for a hold of exactly `STALL_S` of wall time and for one wall step more, neither stops at the limit and both stop past it. Second, the clock never moves and holds past `STALL_S`: neither stops. The second case fails if either side goes back to counting from the first read.
- C3. Start skip. For a first press exactly `START_LEAD_MS` ahead of the first clock, and one step nearer, `live.first_note_index` and the scheduler's `skipped` event agree on whether it is skipped.
- C4. Back edge. A head whose predicted judge time is exactly its window's back edge is sent, and one step later is dropped (TM-25, P22). This is the kit side of F5-O4's "equal is inside".
- Each case states the expected behaviour in words and takes the answer from the production code on both sides. None pins a number copied from a run.

### PL4: the picker's header cites the right page block

Files owned: `tools/ch_mcp/agent/press_schedule.ts` (one comment line).

Blocked by: nothing. Rows closed: the kit half of L-F2-002, L-F2-035 and L-F2-036 (F2-O5).

The picker's header says a window's edges are "both inside (TM-27)" (P23). TM-25 is the block that holds that rule (P22). The comment is changed to name TM-25. No code line changes, so the compiled agent's behaviour does not change. The compiled agent does need a rebuild after it (P36: the stamp hashes each source file's whole text, comments included), and the executor says so in its report; the main session does the build.

Acceptance criteria.

- D1. The reviewer reads the comment against TM-25's heading. No test pins comment text.

### PL5: the refusal names an activation the way the screen does

Files owned: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/tests/test_play_chart.py`.

Blocked by: PL1 (same file). It blocks PL2 and the compare plan's CF8, which call its function, and PB1, which owns the same file after it. Rows closed: L-F3-003 and L-F3-004, the `play_chart.py` lines of row F3-O1.

The draft made this task wait for a schedule-plan task that would write each activation's screen number into the schedule file. The schedule plan has no such task and will not get one: J1 settled that the file's fields stay counted from 0 and only text counts from 1 (`log.md`, "J1", resting on D354 item 5's word "text"). So this task no longer waits on the schedule plan.

`load_schedule`'s refusal for a squeeze the game cannot make prints `activation {index}` from the file's 0-based `index`, in the refusal and in the label it gives a squeeze's fields (P24). D354 item 5 says run-tool text numbers activations from 1, as the screens do. The screens count it in C++, at three sites with no shared function (F3-O1), and Python cannot call them. So the Python tools get one home for it: one small function in `play_chart.py` that gives the number text shows for a place counted from 0. This task's two text lines call it. PL2's path refusal and CF8's ready lines call it too. Two more Python sites already count a path place for text: `sp_compare.py:616` (`path activation {k + 1}`), which the compare plan's CF4 changes to call this function, and `_Activation.number` at `sp_compare.py:301`, which is the order the game made its activations in, not a path place, and stays. No other Python line adds one to an index for text (searched `tools/ch_mcp/*.py` and `tools/ch_probe/experiments/*.py` for `+ 1` on an activation or path index). The file's `index` is read exactly as before.

The three C++ screen sites stay three. Merging them is in `src/app` and `src/pathbuilder`, no run-tool row needs it, and no plan here holds it; J1's report names it for the main session.

Acceptance criteria.

- E1. The function gives 1 for the first place and 2 for the second. The test says so directly, because "the first reads 1" is the behaviour D354 item 5 asks for.
- E2. A schedule file with an infeasible squeeze in its second activation is refused with text that holds the function's number for that activation's `index` and does not hold the bare index as the activation's number. The test calls the function for the expected number. Its file is built in the test from the existing case `test_an_infeasible_squeeze_stops_the_load_naming_it` (`tools/ch_probe/tests/test_play_chart.py:231`, P35), which holds one activation at `index` 0: the new test copies that document, gives it a second activation with `index` 1 that holds the infeasible squeeze, and asks the loader. No built `hydra_replay` is needed.
- E3. The diff changes no read of the file's `index` and no key the loader requires. The reviewer reads the diff for that; the existing loader tests pass unchanged.

### PB1: one conversion base, and the docstring that matches

Files owned: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/tests/test_play_chart.py`.

Blocked by: `claude/schedule-refusal-fixes` landing on main (not planned here), PL1 and PL5 (same file). Rows closed: L-F5-032, L-F5-033, L-F1-030, L-F5-061, and the `play_chart.py` comment of L-F2-041.

On the branch the player keeps two bases for the read-end sum and picks one by the file's `conversion_from` key (P26). The file writes only "plan" (F5-O21). So the second base answers for a file nobody writes. The stored base goes. A press timed from an end read whose file lacks `conversion_from` is refused naming the key, the way the loader refuses every other missing key (P25). The `retime_from_end` docstring is rewritten to say what the function does on the branch: the plan base, and the floor (F5-O27c). The TM-50 comment in this file points at `src/core/pad_order.h`, which exists once the branch sits on main (F2-O13).

P27 is checked at the pin `a1f07c97c`. Main has since merged the branch, so the executor rereads how the loader reads `conversion_from` on main's tip before it edits, and stops if a value other than "plan" is accepted anywhere else.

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
| The reply's probe line | moved to the compare plan's CF7, which lists its before and after | | CF7 |
| The path refusal, a file made from the first path, asked for the second | `refused: s.json was made from path 0 of dump.json, but path_index is 1; nothing started` | `refused: s.json was made from path 1 of dump.json (path_index 0), but this run asked for path 2 (path_index 1); nothing started` | PL2 |
| The reply's order line, keys route | `order: chords 7 (red, then kick the frame after)` | `order: chords 7 (red, then kick on the next clock read)` | PL2 |
| The jumped-back line | shown when two row counts differ | shown when the play recorded a jump; same text | PL2 |
| The infeasible-squeeze refusal | `chord 90 (activation 1, SqIn, ...)` for the second activation | `chord 90 (activation 2, SqIn, ...)` | PL5 |
| A branch-made file with no `conversion_from` | played with the stored base | refused: `... has no \`conversion_from\`; make the file again with hydra_replay schedule` | PB1 |

The chord numbers and leads above are made-up fillers to show the wording. Each task's test takes its values from a real play.

All of these are message wording, a carried-out value, or a refusal the recorded choice D318 item 2 already covers. None changes a score or a Hydra screen.

## Questions

Question 1 is decided: no change and no task PL6, because no kept run shows the case (item 1 of "For the user" at the top of the schedule plan holds the search). It is kept below as a record, and it comes back as a question if a real run shows a later press sent past its window. Question 2 was settled by J1 and is kept below as a record.

1. **A later press of a split chord, on the keys route, after its window has closed.** The kit route drops a later group once its judge time is past its window's back edge (`press_schedule.ts:848-851`). The keys route tests only the chord's first press (`play_chart.py:939-940`) and then sends every later group whatever the clock says (`:959-962`). The game's rule is TM-25: a note is missed once the clock is strictly past its window end. So today the keys route can send a press the game can only count as a miss. Should the keys route test each later group against its own back edge, with the clock read it already takes for that group, and drop it when past? A yes adds one small task on `play_chart.py` after PL1. Rows: L-F5-009. It changes what a keys-route run sends, which is why it is asked.

2. **A schedule file with no `speed_percent`. Settled: it is read as 100, as today, and nothing changes.** `hydra_replay` took no song speed before commit 217ee2039 of 2026-11-25, the commit that added the key: a search of `tools/replay.cpp` and `tools/replay_schedule.cpp` at its parent for "speed" finds nothing. So every file without the key was made at the default speed. The six kept schedule files without the key, two folders deep under `hydra-data\ch-mcp-runs`, are dated 2026-11-12 to 2026-11-22, all before that commit. The comment on `UNRECORDED_SCHEDULE_SPEED` says the same (P30). The user's words it rests on: "i care that runs are working". Refusing these files would stop runs that play correctly today. Rows L-F5-025, L-F5-055, L-F5-026 and the speed part of L-F5-023 take no change. The draft's text follows. `song_speed_refusal` reads such a file as made at 100% and plays it (`game_tools.py:537`). `load_schedule` refuses a file without a key it reads. D318 item 2 chose "Stop the run (Recommended)" for "a score file that lacks a key the play depends on", but the audit's ledger says the speed key did not exist when that was answered, and the scout left it to the user. Should a file with no `speed_percent` be refused, with "make it again with hydra_replay schedule"? A yes adds one small step to PL2: the default goes, and so does `UNRECORDED_SCHEDULE_SPEED`, which closes L-F5-023 (speed part), L-F5-025, L-F5-055 and L-F5-026. `GAME_DEFAULT_SONG_SPEED` stays either way: it answers a different question, the speed of a game whose start set none, and its home is the Clone Hero page it cites.

## Stops

None left. The draft stopped on five groups of rows. J1 settled each as below; `log.md`, section "J1", records each with the words it rests on.

- **F3-O2, path numbers in the run tool's refusal.** Settled: the text says "path 1" for the first path, and the `path_index` argument and the file's field stay counted from 0. It is PL2 step 5.
- **F5-O24 and F2-O15, which skipped fill earned the points between two presses (L-F5-042, L-F2-043).** Settled: no change. It is under "Rows this plan leaves".
- **F1-O9 and F1-O10, the Python band and fallback edges (`play_chart.py:538`, `:546`, `:599`), with L-F2-003, -023, -024 and -025, which are the same exact-back-edge case.** The draft wanted the schedule plan's task id to wait on. The schedule plan has none: it lists the C++ half under "Waits for the branch", with no task. So the Python half waits for the same thing, the branch landing (B1), and both halves go to the plan written after it. Not a stop; a wait.
- **F5-O16 to F5-O20, the same-pad floor rows (L-F5-029, -030, -031, -034, -035, -036, -046, -047), and L-F5-037 and -038.** The same: each fix starts in `tools/replay_schedule.cpp` on the branch, the schedule plan holds no task for it, and both halves wait for B1. The schedule plan's "Waits for the branch" list now names these rows.
- **F5-O13, a chord that is the read chord of two activations (L-F5-024, and the reads part of L-F5-023).** No chart reaches it, and the player's refusal is loud. By the user's words, "give me a real example on a real chart and ill decide", it is not a question until a real chart shows it. It is under "Rows this plan leaves".

## Rows this plan leaves, and why

- L-F5-001, -002 (kit side, F5-O1): `found`. `JUDGE_FRAMES` already cites IN-93. Nothing to build. Keys side (F5-O2): `none`; `log.md` says no change, open list.
- L-F5-003, -004, -005: Q2, no change.
- L-F5-010, and the frame part of L-F5-018: the two routes differ because the keys route has no judge time to predict (F5-O2, `none`). No change, by `log.md`.
- L-F5-009 (F5-O28, Question 1): no change. No kept run sends a later group past its window (the schedule plan's "For the user", item 1). It comes back as a question if one does.
- L-F5-011, -012, -013 (F5-O5, F5-O6): the keys side waits on F5-O2 and Question 1. The older `kit.ts` press handler takes no chart window and no schedule; its own comment says it follows the play route's frame rule. The pad wait in the picker has no sentence of its own to merge onto. Left as they are.
- L-F5-014: the hold (F5-O7a) is `found`, no change. The gap (F5-O7b) is `none`; `log.md` says no change, open list.
- L-F5-020, -021 (F5-O11, F5-O12): the pad tables agree for every in-scope pad. The one case that differs, red or kick with a cymbal flag, is out of scope by the user's words (`log.md`, "Scope decisions").
- L-F5-059 (F5-O27b): the card's write-back marker. The main session clears write-back markers (`CLAUDE.md`, "Past sessions"); no agent task.
- Every F5 row marked `no change` or exit 4 in `exits.md`.
- L-F5-042 and L-F2-043 (F5-O24, F2-O15), the "scored between presses" line: no change. No engine value says which chord earned a rise, the line decides nothing, and the user let message wording through as recommended. With no engine value to print, the recommendation is to leave the line as it is.
- L-F5-025, L-F5-055, L-F5-026 and the speed part of L-F5-023 (F5-O14, F5-O15): no change. Question 2 above says why a file with no `speed_percent` is read as 100.
- L-F5-024 and the reads part of L-F5-023 (F5-O13): no change until a real chart reaches it.
- L-F3-011 and L-F3-012: `exits.md` says the Python player and the TypeScript picker each state the same Star Power end edge again "and agrees". Neither language can call the engine's edge function, and no input is shown where they differ. No change.
- The rows waiting for the branch, listed under Stops.

## Other plans

The table of every task in the three plans, with its files and blockers, is in the schedule plan's "Other plans" section. What this plan takes from and gives to the others:

- **Schedule plan.** S1 stops writing the empty press (F5-O26; L-F5-027, -028, -048, -049), so the player's keys filter and the agent's refusal have nothing left to answer and are left alone. No player task waits on S1. The schedule plan holds no task for F5-O16 to F5-O20, F1-O8 to F1-O10, F2-O4 or the C++ half of F5-O21: they are in its "Waits for the branch" list, and PB1 and the waiting rows above wait for the same branch.
- **Compare plan.** CF7 owns `edge_probe.py` and the probe line this plan's draft also changed. CF6 owns `game_tools.py` after PL2. CF8 calls PL5's number function, so it waits for PL5.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The play records each clock jump on both routes | PL1 step 3 | PL1 | A1 (kit, counts 0, 1, 2) and A2 (keys) |
| Each "no frame" cause has its own word, never the other's | PL1 step 4 | PL1 | A3, all three flag pairs |
| The header and cap comment match the code and D272 | PL1 steps 1, 2 | PL1 | A4, reviewer read |
| The reply reads the recorded jump, not row counts | PL2 step 1 | PL2 | B1, both directions |
| A later-group-only drop is marked; no count changes | PL2 step 2 | PL2 | B2 |
| The probe line shows the judge time when the row has one | moved to the compare plan | CF7 | CF7's acceptance in the compare plan |
| The path refusal counts paths from 1 in text and keeps `path_index` from 0 | PL2 step 5 | PL2 | B5 (text), B6 (the argument's base) |
| The Python tools have one function for a number shown in text | PL5 | PL5, PL2, CF8 | E1; B5 and CF8's test call it for their expected numbers |
| The file's `index` is read as before | PL5 | PL5 | E3 |
| The stall check is compared in the form that matches the scheduler, and a clock that never moved is not a stall on either side | PL3, C2 | PL3 | C2, both cases |
| Rows that wait for the branch are in no task until it lands | Stops | none (a wait, listed in the schedule plan's "Waits for the branch") | the reviewer checks no task here closes one of those rows |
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

Reread by task J1 at `ebc354cd59348991418285a3f3bb5f865c398cf6`. A row whose Status says "at ebc354cd" cites a file main changed after the draft; J1 opened its lines at that tip and fixed the numbers. The other rows cite files that did not change between `f53a5154` and that tip (`git diff --stat` over `src` and `tools` lists none of them), so they stand as their writer left them. P1 names the draft's tip, not this one.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Main's tip is f53a515472b8cee336af0e5201a43e1afa9e4e9b, and the F5 map was read at it | code | `docs/audit/2026-11-26-run-tool-audit/owner-map-F5.md:3` | checked 2026-11-26; `git rev-parse main` printed the same hash |
| P2: The F5 rows and their exits are as this plan lists them | code | `docs/audit/2026-11-26-run-tool-audit/exits.md:203-271` | checked 2026-11-26 |
| P3: `play_in_game` ORs the event's flag and the press's flag into one note word | code | `tools/ch_probe/experiments/play_chart.py:1296-1301` | checked 2026-11-26 |
| P4: The one note word is `NOTE_NO_FRAME_IN_BAND`, and its comment names both causes | code | `tools/ch_mcp/kit_tools.py:811-814` | checked 2026-11-26 at ebc354cd |
| P5: On the kit route a jumped-back stop event replaces the result with a new `RunResult()` | code | `tools/ch_probe/experiments/play_chart.py:1235-1244` | checked 2026-11-26 |
| P6: On the keys route `ClockJumpedBack` replaces the result the same way, and `RunResult` has no jump field | code | `tools/ch_probe/experiments/play_chart.py:907-927`, `tools/ch_probe/experiments/play_chart.py:683-729` | checked 2026-11-26 |
| P7: The header names `kept_gems`; the loader reads the press's `gems` | code | `tools/ch_probe/experiments/play_chart.py:12-16`, `tools/ch_probe/experiments/play_chart.py:350-353` | checked 2026-11-26 |
| P8: The cap comment says no ruling sets the 240 s | code | `tools/ch_probe/experiments/play_chart.py:128-131` | checked 2026-11-26 |
| P9: D272 item 3 records the run cap of song length plus 60 s, else 240 s | code | `docs/audit/2026-10-03-fix-decisions.md:1256` | checked 2026-11-26 |
| P10: `_play_lines` infers a jump from `logged != len(rows)` | code | `tools/ch_mcp/game_tools.py:2183-2208` | checked 2026-11-26 at ebc354cd; main's miss trace moved the lines, the code is the same |
| P11: `dropped_line` lists each chord with a DROPPED row once; the kit route counts a drop only for a head | code | `tools/ch_mcp/game_tools.py:273-278`, `tools/ch_probe/experiments/play_chart.py:1324-1333` | checked 2026-11-26 at ebc354cd |
| P12: `probe_row_lines` works its lead from `clock_ms_at_press` and prints "pressed" | code | `tools/ch_probe/experiments/edge_probe.py:182-198` | checked 2026-11-26 |
| P13: A sent row carries `judged_ms` when the event has one; the scheduler's header calls it the time the game judged the press | code | `tools/ch_probe/experiments/play_chart.py:1313-1314`, `tools/ch_mcp/agent/press_schedule.ts:98-101` | checked 2026-11-26 at ebc354cd |
| P14: `order_lines` takes no route and prints "the frame after" | code | `tools/ch_mcp/game_tools.py:422-442` | checked 2026-11-26 at ebc354cd |
| P15: The route is settled before the schedule's plan lines are built; the keys route sends a later group on the next clock read | code | `tools/ch_mcp/game_tools.py:1300-1322`, `tools/ch_probe/experiments/play_chart.py:956-962` | checked 2026-11-26 at ebc354cd; main added a refusal for a held game between the route and the schedule read |
| P16: `StoppedCheck.check` stops on a fall strictly past `JUMP_BACK_S` and a hold strictly past `STALL_S`; the hold counts only once the clock has moved when the check is built with `wait_for_move`, and from the first read when it is not | code | `tools/ch_probe/experiments/live.py:60-106` | checked 2026-11-26 at ebc354cd; the `wait_for_move` half is new on main since the draft |
| P17: `stopFor` tests the same two limits, strict the same way, and counts the hold only once the clock has moved | code | `tools/ch_mcp/agent/press_schedule.ts:966-991` | checked 2026-11-26 at ebc354cd; the moved-clock half is new on main since the draft |
| P18: `first_note_index` skips a note strictly less than `START_LEAD_MS` ahead | code | `tools/ch_probe/experiments/live.py:193-206` | checked 2026-11-26 at ebc354cd |
| P19: `skipAtLoad` skips a head strictly less than the start lead ahead and reports a `skipped` event | code | `tools/ch_mcp/agent/press_schedule.ts:993-1027` | checked 2026-11-26 at ebc354cd |
| P20: The play message carries `live.START_LEAD_MS`, `live.STALL_S` and `live.JUMP_BACK_S` | code | `tools/ch_probe/experiments/play_chart.py:1158-1163` | checked 2026-11-26 |
| P21: The scheduler test drives the real `press_schedule.ts` through Node, and its `play()` helper types its own three numbers | code | `tools/ch_mcp/tests/test_press_schedule.py:1-141` | checked 2026-11-26 |
| P22: TM-25 says a press is valid up to and including the window end, proven in the game's code | data | `docs/clone-hero/03-timing.md:333-336` | checked 2026-11-26 |
| P23: The picker's header cites TM-27 for "both inside"; the picker drops a press only when its prediction is strictly past the back edge | code | `tools/ch_mcp/agent/press_schedule.ts:61-62`, `tools/ch_mcp/agent/press_schedule.ts:848-865` | checked 2026-11-26 at ebc354cd |
| P24: The infeasible-squeeze refusal prints the file's activation `index` as it is | code | `tools/ch_probe/experiments/play_chart.py:318-332` | checked 2026-11-26 |
| P25: A missing key in a schedule file is refused naming the key | code | `tools/ch_probe/experiments/play_chart.py:263-279` | checked 2026-11-26 |
| P26: On the branch the player picks the plan base or the stored base by `conversion_from` | unchecked | `tools/ch_probe/experiments/play_chart.py` | read 2026-11-26 at the pin a1f07c97c (git show a1f07c97c:tools/ch_probe/experiments/play_chart.py, lines 448-467); the merge into main moved the lines, so not reread at main's tip |
| P27: On the branch the loader accepts no `conversion_from` value but "plan" or a missing key (read as none), and the writer writes the key on every press, `null` for a press with no link. | unchecked | `tools/ch_probe/experiments/play_chart.py`, `tools/replay_schedule.cpp` | read 2026-11-26 at the pin a1f07c97c (git show a1f07c97c:tools/ch_probe/experiments/play_chart.py, lines 437-444, and git show a1f07c97c:tools/replay_schedule.cpp, line 1518); main's merge ddbd0a921 moved the lines and they were not reread there |
| P28: On the branch the player holds `_floored`, `_after_floor` and `_plain_at` | unchecked | `tools/ch_probe/experiments/play_chart.py` | read 2026-11-26 at the pin a1f07c97c (git show a1f07c97c:tools/ch_probe/experiments/play_chart.py, lines 605-639); the merge into main moved the lines, so not reread at main's tip |
| P29: The keys route tests only the head against its back edge and sends later groups unchecked | code | `tools/ch_probe/experiments/play_chart.py:937-962` | checked 2026-11-26 |
| P30: `song_speed_refusal` reads a missing `speed_percent` as 100 | code | `tools/ch_mcp/game_tools.py:514-548` | checked 2026-11-26 at ebc354cd; the comment on the default says such files were made before `hydra_replay` took a speed |
| P31: D318 item 2 records "Stop the run (Recommended)" for a score file that lacks a key the play depends on | code | `docs/audit/2026-10-03-fix-decisions.md:1833` | checked 2026-11-26 |
| P32: D354 item 5 says run-tool text numbers activations and paths from 1 | code | `docs/audit/2026-10-03-fix-decisions.md:2051` | checked 2026-11-26 |
| P33: F5-O2 and F5-O7b take no change and go on the open list | code | `docs/audit/2026-11-26-run-tool-audit/log.md:104-109` | checked 2026-11-26 |
| P34: The older `kit.ts` press handler's comment says it follows the play route's frame rule | code | `tools/ch_mcp/agent/kit.ts:527-563` | checked 2026-11-26 at ebc354cd |
| P35: The player's test file holds one infeasible-squeeze case, with one activation at `index` 0 and no second one; it builds its document by dict, so a variant with a second activation needs no build. | code | `tools/ch_probe/tests/test_play_chart.py:231-246`, `tools/ch_probe/experiments/play_chart.py:318-332` | checked 2026-11-26 by J1-review; the earlier text said the case might hold a second activation, and it does not |
| P37: `path_index_refusal` prints the file's path index and the caller's `path_index` as they are, both from 0 | code | `tools/ch_mcp/game_tools.py:495-511` | checked 2026-11-26 at ebc354cd |
| P38: The screens count an activation's number as its place plus one at three sites, with no shared function, and the file's `index` is the place from 0. | code | `src/app/path_view.cpp:292` (the view's size plus 1), `src/app/path_view.h:165` (says 1-based), `src/app/preview_view.cpp:803` (the place plus 1 in to_string) and `src/pathbuilder/pb_text.cpp:84` (the place plus 1 in to_string) | checked 2026-11-26 by J1-review; a search of `src` for a shared activation-number function (`act_number`, `activation_number`, `activation_label`) found none |
| P36: A comment-only edit to `press_schedule.ts` makes the compiled agent's stamp read stale, so the agent must be rebuilt before a run loads it. | code | `tools/ch_mcp/build_stamp.py:76-81`, `tools/ch_mcp/build_stamp.py:154-159`, `tools/ch_mcp/build_stamp.py:198-205` (the stamp holds a SHA-256 of each source file's whole text, and the check function refuses the agent when one differs), `tools/ch_mcp/bot_run.py:733` | checked 2026-11-26 by J1-review; the earlier text had this as unchecked and as "needs no rebuild", which is wrong |

This plan has no live steps: every check is a Python test that needs no game.
