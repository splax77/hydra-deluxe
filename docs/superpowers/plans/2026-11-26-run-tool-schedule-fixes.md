# Run-tool audit fixes: the press schedule and the score file

Plan for task RTA-T9-PLAN-SCHEDULE, written 2026-11-26. Fixes land on main's tip, `f53a515472b8cee336af0e5201a43e1afa9e4e9b` (printed by `git rev-parse main`). Nothing here starts without the user's yes.

## The plain version

The audit found places where `hydra_replay` works out an answer the engine already has, and places where the engine has an answer the score file never writes down. This plan fixes the ones that live in the schedule tool and the score file.

Three things can be built on main today.

1. The engine hands out two values it already works out but keeps nowhere a tool can read: a chord's full Star Power value, and the chart's base score for a caller that has no stored path.
2. The score file (`hydra_replay score`) writes down six engine values the compare tools rebuild today: the multiplier Hydra shows on each chord, which Star Power window paid each chord, the base score, the chart's note, phrase, accent and ghost counts, and the chart's resolution. The path dump also writes where each Star Power bar arrived.
3. The schedule stops writing a press for a skipped fill that has no gem left to send (D354 item 1). The chord's row still says it was declined.

One thing waits. The "inside Star Power" span exists only on the branch `claude/schedule-refusal-fixes`, which is not on main. Once that branch lands, the span's end is read from `Activation::window_end_tick`, as D354 item 5 says. This plan does not plan that branch's merge; it names it as a blocker.

Six map rows cannot be built from. They are in "Stops", each with what is missing. Many branch-only rows get no task yet, because any line read on today's branch file is stale once the branch is merged with main; they are listed under "Waits for the branch".

There are no live steps. Nothing in this plan touches the game.

## Owner map

These are the rows this plan builds from, copied from the scouts' maps (`owner-map-F1.md` to `owner-map-F4.md` under `docs/audit/2026-11-26-run-tool-audit/`). The ids carry their family so they stay unique.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| F5-O26: Does a skipped fill with no gem left get a press? | `kept_gems` (`tools/replay_schedule.cpp:80-87`) says which gems are left; `press_groups` (`:268`) turns none into one empty group | D354 item 1, the user's choice: "Stop writing it (Recommended)" | `found` (answered by the user) |
| F2-O1: How far does a chord's hit window reach on each side of its time? | `ChordTimes::sides_ms` (`src/core/note_window.h:65-73`) | "Built once from the song by chord_times, so every reader sees the same list." | `found` |
| F3-O4: Is a chord at a given time at or before the Star Power end, for a time the tool moves? | `core::paid_by_sp_walk` (`src/core/backend_value.h:28`) with `core::offset_from_sp_end` (`src/core/model.h:145`) | "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)" | `found` |
| F3-O6 / F2-O8: Where does this activation's Star Power end, as played? | `Activation::window_end_tick` (`src/core/model.h:723`) | "Where this window's Star Power is over as played: the squeezed-out chord when core::after_sp_end says it is not after deact_tick() ... otherwise deact_tick()." | `found` |
| F3-O9: What is one chord's full Star Power value? | `ChordScoreRow::sp` (`src/core/scoring.h:111`), read in `replay_path` as `sg.sp` | "One chord's points, the same on every path ... core::backend_row_value prices that from `sp` and `sqout_sp`." | `carry out` |
| F3-O3 / F4-O11: What multiplier does Hydra show on a chord? | `ReplayChord::multiplier_shown` (`src/core/replay.h:205`), from `core::shown_multiplier` | "multiplier_after, doubled when in_sp (shown_multiplier)" | `carry out` |
| F4-O8: Which Star Power window or windows paid this chord? | `ReplayChord::paid_by` (`src/core/replay.h:219`) | "Every window whose core::paid_by_sp is true for this chord" | `carry out` |
| F4-O6: What is the chart's base score, every note at 1x? | `Path::chart_base_score` (`src/core/model.h:975`) | "The chart's base score: every note at 1x with no Star Power" | `carry out` |
| F4-O5: How many gems, phrase ends, accents and ghosts does the chart have? | `Song::note_count` (`src/core/song.h:244`), `Song::sp_phrase_count` (`:238`), `count_dynamics` (`src/app/dynamics_breakdown.h:167`) | "The one answer to the chart's note total." | `carry out` |
| F4-O13: Where did each bar an activation spends arrive? | `Activation::bank_rise_ticks` (`src/core/model.h:686`) | "Where each bar this activation spends arrived ... A phrase hit at the cap gains nothing and is not here." | `carry out` |
| F4-O14 (resolution half): What is the chart's resolution? | `Song::tick_resolution` (`src/core/song.h:131`) | no comment on the line | `carry out` |
| F1-O13: Which engine functions does the squeeze-rating header say the schedule tool reads? | the header comment, `src/core/squeeze_rating.h:17-23` | "The Dynamic Hit Window row and the hydra_replay schedule tool read stored_scale and squeeze_multiplier." | `found` |
| F2-O7: What do the two fallback comments say? | the code they sit on, `tools/replay_schedule.cpp:957-986` | "Question 3 (a): once the own end is before the window's front edge the band is empty, so the chord is pressed plain at its own time" | `found` |

## Tasks

Order: E1 first. R1 and S1 start when E1 is merged; they own different files and run side by side. SB1 waits for the blocker.

### E1: the engine hands out the chord's Star Power value and a base score with no stored path

Owns `src/core/model.h`, `src/core/model.cpp`, `src/core/replay.h`, `src/core/replay.cpp`, `src/core/squeeze_rating.h` (comment only), `tests/test_replay.cpp`.

Closes the engine half of L-F3-046, L-F3-051 and L-F3-041, and all of L-F1-048.

1. Base score. `Path::chart_base_score` is the owner, but `hydra_replay score` has no `Path`: it replays typed windows (P7). The total already solves this the same way: `score_total` is a free function "so a caller with no Path can too" (P8), and both `Path` and `ReplayScore::total` call it. Do the same for the base score. Add one free function in `model.h` that takes the notes, ghost and accent points and returns their sum. `Path::chart_base_score` calls it. `ReplayScore` gains `chart_base_score()` that calls it with its own `notes`, `ghost` and `accent`. After this there is one sum, in one place.
2. Chord value. `ReplayChord` gains one field holding `ChordScoreRow::sp` for its chord, filled in `replay_path` from `sg.sp` beside the other row fields (P5). It is filled with `scores_only` too, because it comes from the row, not the notes.
3. Header comment. The comment at `squeeze_rating.h:17-18` names two functions the schedule tool reads and leaves out `step_transfer_scale`, which the tool calls (P19). Add it.

Acceptance criteria:
- A1. For every corpus path, `ReplayResult::final.chart_base_score()` equals that stored path's `Path::chart_base_score()`. The test calls both production functions and compares them. It fails if either stops calling the shared sum, or if the replay's three categories drift from the path's.
- A2. For every chord of every corpus path, the new field equals `chord_score_table(...).rows[i].sp` for that chord, in a full replay and in a `scores_only` replay. It fails if the field is filled from the notes or left 0 under `scores_only`.
- A3. The diff adds no member to `Path` or `Activation` and touches no file under `src/store`. The reviewer reads `git diff --stat` and the two structs. This keeps stored records as they are.

Stop condition: if A1's two values differ on any corpus path, stop and report the chart and both numbers. Do not adjust the sum.

### R1: the score file and the path dump write the engine's values

Owns `tools/replay.cpp`, `tools/replay_json.cpp`, `tools/replay_json.h`, `tests/test_cli.cpp`. Blocker: E1.

Closes the carry-out half of L-F3-006, -007, -008, -030, L-F4-011, -012 (shown multiplier); L-F4-005, -006, -007 (paid by); L-F3-041 (base score); L-F4-001 (counts); L-F4-013, -014 (bar arrivals); L-F4-019 (resolution). The half where a compare tool reads the new key is the compare-tools plan's.

`cmd_score` builds each chord object at `tools/replay.cpp:478-495` and the top object at `:510-518` (P6). Add these keys, each read straight from its owner:

- Each chord: `multiplier_shown` from `ReplayChord::multiplier_shown`, and `paid_by`, a list with one object per `ReplayPayment` holding its three fields as they are (`act_tick`, `deact_tick`, `offset_ms`).
- Top level: `base_score` from `r.final.chart_base_score()` (E1); `resolution` from `song.tick_resolution()`; `counts`, an object with `notes` from `song.note_count()`, `sp_phrases` from `song.sp_phrase_count()`, and `accents` and `ghosts` from `count_dynamics(song)`.
- In `paths_json` (`tools/replay_json.cpp:154-180`), each activation gains `bank_rise_ticks`, the stored list as it is. The score command has no `Activation`, so the dump is where this value can be read (P9, P10).

The accent and ghost counts are `count_dynamics(song).played_total(bass2x)`, whose result holds `accent` and `ghost` (P20). `played_total` is "every note that counts" under the 2x Bass setting, so it needs that setting.

Step 0: find the call the Dynamics tab's Totals make to `played_total`, and pass `bass2x` from the same setting, read off `cmd_score`'s `Settings` (P20b). If the settings `cmd_score` holds do not expose it, stop and report; do not pick a value and do not add rows up in the tool.

Acceptance criteria, all in one CLI test that runs the real `hydra_replay` the way the test at `tests/test_cli.cpp:996` does (P17):
- B1. Run `score` on the fixture chart with a path from `dump`. For every chord, the file's `multiplier_shown` equals `replay_path(...).chords[i].multiplier_shown`, and its `paid_by` list equals that chord's `paid_by`, field by field. The test also requires at least one chord with a non-empty `paid_by`, so an always-empty list fails.
- B2. `base_score`, `resolution` and the four `counts` each equal the owner's value for a `Song` loaded at the same settings.
- B3. In the dump, each activation's `bank_rise_ticks` equals `Activation::bank_rise_ticks` of the same stored path, and at least one activation's list is not empty.
- B4. Every key the score file wrote before is still there with the same value. The test reads `chartmode`, `speed_percent`, `in_sp` and `final.total` and compares each with its owner, as B2 does.

### S1: no press for a skipped fill with nothing to send, and three small owner calls

Owns `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`. Blocker: E1 (only so the wave has one build order; S1 reads nothing E1 adds).

Closes L-F5-048, -027, -028, -049 (schedule half; D354 item 1), L-F2-001, L-F2-007, and the main-tip half of L-F3-010 and L-F3-029.

1. D354 item 1. Today a declined chord's sent gems come from `kept_gems` (`:517-518`). When that list is empty, `press_groups` returns one empty group (`:268`), and the press loop writes it as a press row with `"gems": []` (P1, P2). Change the press loop (`:867`): a chord that is declined and whose sent list is empty gets no press at all. The chord row is written earlier (`:541-552`) and is not touched, so it still says `"declined": true` with `"kept_gems": []`.
2. L-F2-001. `schedule_json` builds `chord_times(song)` at `:465` and then works the sides out again from its own copy of the times at `:496-499` (P3). Read `chords.sides_ms` instead and delete the second list. The existing refusal for a replay whose chord list is not the song's stays.
3. L-F3-010, L-F3-029. The older rule tests `c.ms <= moved_end` by hand at `:1015` (P4). Ask the engine's edge instead: `core::paid_by_sp_walk(core::offset_from_sp_end(c.ms, moved_end))`. The answer is the same for every input (P11, P12); only the owner changes.
4. L-F2-007. The comments at `:957-961` and `:978-980` cite "question 3 (a)" as if it were answered. The map found no recorded answer. Reword both so they say what the code does and cite no question.

Acceptance criteria:
- C1. On `testdata/input/test_path_reduction`, the schedule for a path that declines a fill whose only gem is its activation note has no press row for that chord, and the chord's row has `declined` true and `refused` false. The test first requires that the fixture path has such a chord (P18); if it has none the test fails, not passes.
- C2. On every corpus path's schedule, no press row has an empty `gems` list. This fails if any other route still writes one.
- C3. On every corpus path's schedule, every chord that is not declined-with-nothing-left and not refused still has at least one press row. This fails if the new skip drops a chord it should not.
- C4. On every corpus path's schedule, each chord row's `side_ms` equals `chord_times(song).sides_ms` at its place.
- C5. The reviewer reads step 3's line and confirms it calls the two engine functions and holds no comparison of its own. Existing tests that reach the `inside_moved_end` rule must pass unchanged.

Stop condition: if C3 fails on a corpus chart, stop and report the chart and chord. Do not narrow the skip.

### SB1: the branch's "inside Star Power" span ends where Star Power ends

Waits for: blocker B1 (the branch `claude/schedule-refusal-fixes` is on main). Also blocked by E1 and S1. Owns `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp` after B1.

Closes L-F2-029, -030, -032, L-F3-017, -024 (the one-end fix), L-F2-031 and the branch half of L-F3-029 (the end edge), and the tool half of L-F3-046, -051.

Line numbers below are the branch's at `a1f07c97` and will move in the merge. The executor's first step finds `judged_inside`, `pay_changes` and the span loop by name; if one is gone after the merge, it stops and reports which (P22). The corpus fact D2 needs is P21.

1. One end. The span's end is built from `deact_tick()` plus the anchor's shift (branch `:1243-1249`, P13). Take the tick from `window_end_tick()` instead and keep the shift as it is. This is D354 item 5 and the one-end ruling (P15). `log.md` says the shift stays "as the branch does today" (P16).
2. End edge. `judged_inside` compares `judge_ms <= span.end_ms` itself (branch `:504`, P14). Its end half asks `core::paid_by_sp_walk(core::offset_from_sp_end(judge_ms, span.end_ms))`. Its start half, `judge_ms > span.start_ms`, is not touched: `log.md` rules "no change" for the start edge (P16).
3. Chord value. `pay_changes` adds up the notes' `sp_points` (branch `:508-509`, P14). Read E1's field instead.

Acceptance criteria:
- D1. For every activation of every corpus path with no anchor shift, the span's end in ms equals the chart time of `window_end_tick()`. The test reads the span through whatever the branch's tests already read it through.
- D2. The corpus holds, or the test builds from a real chart, at least one activation where `window_end_tick()` differs from `deact_tick()`; D1 must cover it. If the corpus has none, the executor reports that and D1 is marked as not proving the fix.
- D3. The reviewer confirms `judged_inside` holds no end comparison of its own and `pay_changes` holds no sum over notes.

Stop condition, from `log.md`: if any corpus chart has an activation whose squeezed-out chord sits before `deact_tick()` and whose anchor shift is not zero, stop before merge and report the chart. That case goes to the user (Stops, ST6).

## What changes that someone can see

1. Schedule file, S1. Before, for a skipped fill whose only gem is its activation note, `presses` holds a row with `"gems": []` (on Hail The Sun – Discography (2025) at 5000%, chord 12846 at 46,336 ms is the first of 12, per `questions.md`). After, `presses` holds no row for that chord. The chord's row is the same before and after: `"declined": true`, `"kept_gems": []`. The kit route's refusal "needs a list of elements" no longer fires for these files. The user chose this (D354 item 1).
2. Score file, R1. Before, a chord object ends `..., "in_sp": true, "points": {...}, "cum": {...}, "cum_onscreen_total": N`. After, it also holds `"multiplier_shown": N` and `"paid_by": [{"act_tick": N, "deact_tick": N, "offset_ms": X}]`. The top object gains `"base_score"`, `"resolution"` and `"counts": {"notes", "sp_phrases", "accents", "ghosts"}`. No existing key changes.
3. Path dump, R1. Each activation gains `"bank_rise_ticks": [...]`. No existing key changes.
4. Schedule file on the branch, SB1. For an activation whose squeezed-out chord is at or before the deactivation node, the span the branch judges moved presses against ends at that chord, not at the node. No chart reaching this has been shown; D2 and SB1's stop condition are how one is found.
5. S1 steps 2 to 4 and E1 change no output.

## Questions

None. Every visible change above is asked for by D354 items 1, 5 or 6, or adds a key without changing one.

## Stops

Map rows this plan cannot build from. Each needs a row or a ruling from the main session before a task can be written.

- ST1. L-F1-045 and L-F3-009 (F1-O11, F3-O5): "is a chord pressed after a moved end still paid". The map names `core::paid_by_sp`. It needs the chord's squeezed-out value, its position against the squeezed-out chord and the points this window is forced to pay. `ReplayChord` carries none of those, and no map row carries them out. F1-O11's own caveat says the forced points are worked out for the stored end, not a moved one. F3-O4 names a different owner, `paid_by_sp_walk`, for the same line (`tools/replay_schedule.cpp:1015`); the two differ for a chord under 3 ms after the moved end and for a forced chord. S1 builds only the F3-O4 half, which changes no answer.
- ST2. L-F2-016, L-F3-018, -019, -020, -039, -040, -047 (F2-O10, F3-O8): `pay_changes` should price a move with `core::backend_row_value`. Same missing inputs as ST1, at a judge time the engine never priced.
- ST3. L-F1-025, -028, -040 (F1-O7, D354 item 3): `feasible` is "to ask the same owner as the rooms". The map says the rooms are worked out in the tool and the engine has no room function, so which place is "the rooms' owner" is not settled by the code. The row is `split` with no owner to merge into.
- ST4. L-F3-025, -026 and the `--index` half of L-F3-005 (F3-O1, F3-O2): D354 says run-tool "text" counts from 1. The schedule file's `index`, the score file's `path_source.index`, the `--index` argument and the branch's `overage[].activation` are data that other tools read back. The map says whether data fields move "is not in the user's words". This plan leaves them as they are.
- ST5. L-F3-037, -038 (F3-O10): the refusal for a squeezed-out chord whose late gem pays below an inside gem cites "the user's answer to its question 5". The map found no recorded answer. Two engine functions each claim part of the question and neither claims the tool's.
- ST6. F2-O9, second half (`none`): whether an anchor's shift applies when Star Power ends on the squeezed-out chord. `log.md` settles what to build (keep the shift). SB1 carries the stop that sends a real chart to the user.

## Waits for the branch (no task yet)

Blocker B1: `claude/schedule-refusal-fixes` (at `a1f07c97`, 102 commits behind main) lands on main. The user accepted its change (Q3). This plan does not plan that merge.

These rows' fixes land in code the branch rewrites. A fix written against main's copy would be overwritten, and one written against today's branch file would cite lines the merge moves. A follow-up plan is written after B1, from the same map rows.

- L-F1-003, L-F1-004 (main ref; F1-O1, F1-O2): the squeeze's need from `SPSqueeze::difficulty` and `squeeze_safe_ms`. The branch replaces `equal_room_lead_ms`, where the tool's own gap lives.
- L-F1-034, L-F1-041 (F1-O5): call `step_end_at_lead_ms`, which exists only on the branch.
- L-F1-006, -026, -039 (F1-O3, F1-O4), the C++ half of L-F1-008, -009, -029 (F1-O8) and of L-F1-012 to -016, -035, -036 (F1-O9, F1-O10): tool-only rules with no engine owner. D354 item 5 sends them to the family's Owner map, where they now are. No code change is planned.
- L-F2-004, L-F2-022 (F2-O2, F2-O3): `far_press_refusal` calls `same_pad` and `hit_before`. The branch has no `pad_order.h` until main is merged into it.
- The C++ half of L-F2-009, -026, -027, -028 (F2-O4, branch only).
- L-F1-054, L-F2-041 (C++ comments on the branch), L-F1-056 (`tests/single_owner/rules/core.json`), L-F1-062 (`docs/development.md`).

## Rows this plan leaves, with the reason

- L-F1-007: nothing left to fix once the branch's removal lands (`log.md`, last section).
- L-F2-008 (F2-O12), L-F2-015 start edge, L-F3-021, -022 (F3-O7): `none` rows; `log.md` rules "no change".
- L-F2-015 leeway part: the 3 ms rule is the counting rule in the one-end ruling, not a second end (`exits.md`, L-F3-015).
- L-F2-002, -035, -036 (F2-O5): three tool copies of the window edge and no engine owner; the map holds them. No input is shown where they differ.
- L-F2-006, -018, -019: the map says page 03's TM-50 line was already fixed on main at `9e9dc8dea`. Not reopened here.
- L-F1-051, -052, -053, -058, -059 (F1-O14 to O16): fixes to `docs/clone-hero/05-star-power.md`. They land in none of this plan's files and neither named plan covers Clone Hero pages; the main session places them.

## Other plans

Player-and-kit plan: the Python and kit half of Q1 (L-F5-048 and its rows); L-F1-008, -009, -029, -030 Python half; L-F1-012 to -016, -035, -036 Python half; L-F2-003, -023, -024, -025; L-F2-009, -026 to -028 Python half; L-F2-034; L-F2-041 (`play_chart.py:180`); L-F2-043, -044; L-F3-003, -004 (`play_chart.py` lines), L-F3-005, -031, -032, -033, -050 (`game_tools.py` text); L-F3-011, -012.

Compare-tools plan: L-F1-017; L-F3-001, -002, -027, -034, -035, -036 (`sp_tools.py` and `sp_compare.py` lines); the reading half of L-F3-006, -007, -008, -030, -041 and of L-F4-001, -005, -006, -007, -011, -012, -013, -014, -019.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| No press is written for a skipped fill with no gem left | S1 step 1 | S1 | C1 on the fixture, C2 on every corpus schedule |
| The chord row still says declined | S1 step 1 | S1 | C1 reads `declined` true and `refused` false |
| The skip drops no other chord | S1 stop condition | S1 | C3 |
| Chord sides come from the engine's one list | S1 step 2 | S1 | C4 |
| The moved-end test asks the engine's edge and changes no answer | S1 step 3 | S1 | C5 and the unchanged existing tests |
| One base-score sum, callable without a stored path | E1 step 1 | E1 | A1 |
| The chord's Star Power value is the table's, with `scores_only` too | E1 step 2 | E1 | A2 |
| Nothing stored changes | E1 | E1 | A3 |
| The score file's new keys equal the engine's values | R1 | R1 | B1, B2 |
| `paid_by` is not always empty | R1 | R1 | B1's non-empty requirement |
| The dump's bar arrivals are the stored list | R1 | R1 | B3 |
| No existing score-file key changes | "What changes", item 2 | R1 | B4 |
| The accent and ghost counts come from `played_total`, never added up or given a picked setting in the tool | R1 step 0 | R1 | B2 compares both with `played_total` at the same setting; step 0's stop |
| The span ends at `window_end_tick`, shift kept | SB1 step 1 | SB1 | D1, D2 |
| The start edge is not touched | SB1 step 2 | SB1 | D3 |
| A chart with a squeeze-out before D and a shift goes to the user before merge | SB1 stop condition | SB1 | the executor's report line; the reviewer checks it is present |
| E1 comes before the tool tasks that call it | Tasks, order | E1, R1, SB1 | each task's Blocker line |
| SB1 does not start before the branch is on main | SB1 | SB1 | its `Waits for:` line |

## Premise map

Code rows cite main's checkout by absolute path, because the plan worktree's `src` and `tools` are behind main's tip. Rows about the branch cite the pinned worktree.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: A declined chord sends only its kept gems, and the chord row writes `declined` and `kept_gems` before any press is planned. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:517-552` | checked 2026-11-26 |
| P2: `press_groups` returns one empty group when no gem is left, the press loop passes it on, and the press row writes `p.gems` as it is. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:264-282`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:867-872`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:1057-1063` | checked 2026-11-26 |
| P3: `schedule_json` builds `chord_times(song)` and then calls `chord_sides_ms` on its own copy of the times; `ChordTimes` already holds `sides_ms`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:463-499`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/note_window.h:62-74` | checked 2026-11-26 |
| P4: The older moved-end rule on main builds its end from `deact_tick()` plus the shift and tests `c.ms <= moved_end` itself. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:1002-1023` | checked 2026-11-26 |
| P5: `replay_path` reads each chord's table row as `sg`, prices with `sg.sp`, and fills `in_sp`, `paid_by` and `multiplier_shown` in one loop. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/replay.cpp:136-219`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/scoring.h:105-124` | checked 2026-11-26 |
| P6: The score file writes `multiplier`, `multiplier_after`, `in_sp` and `cum_onscreen_total` per chord and no `multiplier_shown` or `paid_by`; its top object has no base score, counts or resolution. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay.cpp:471-518` | checked 2026-11-26 |
| P7: `cmd_score` replays a list of `ReplayWindow` and never holds a `Path` or an `Activation`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay.cpp:435-449` | checked 2026-11-26 |
| P8: `score_total` is a free function so a caller with no `Path` can call it; `Path::chart_base_score` is a three-term sum inside `Path`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.h:181-187`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.cpp:888-890`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.h:971-975` | checked 2026-11-26 |
| P9: `paths_json` walks each path's `Activation` and writes per-activation fields; it writes no `bank_rise_ticks`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_json.cpp:121-191` | checked 2026-11-26 |
| P10: `Activation::bank_rise_ticks` is a stored list the search stamps. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.h:681-686` | checked 2026-11-26 |
| P11: `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/backend_value.h:26-28` | checked 2026-11-26 |
| P12: `offset_from_sp_end(note_ms, sp_end_ms)` is `note_ms - sp_end_ms`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.h:143-147` | checked 2026-11-26 |
| P13: On the branch, each span's end is `ms_of(deact_tick) + final_shift[a]`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/replay_schedule.cpp:1238-1250` | checked 2026-11-26, at the pin a1f07c97 |
| P14: On the branch, `judged_inside` is `judge_ms > start && judge_ms <= end`, and `pay_changes` sums the notes' `sp_points`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/replay_schedule.cpp:504-520` | checked 2026-11-26, at the pin a1f07c97 |
| P15: The user ruled "there should never be two different answers for where star power ends. ever." | ruling | `C:/Users/Patrick/Downloads/Hydra/hydra-test/docs/agents/rulings/code-and-engine.md` (line 12, under Confirmed) | checked 2026-11-26 |
| P15b: `window_end_tick` returns the squeezed-out chord when it is not after `deact_tick()`, otherwise `deact_tick()`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.cpp:728-732`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/model.h:717-723` | checked 2026-11-26 |
| P16: The audit log says the span fix keeps the shift, the start edge takes no change, and a chart reaching a squeeze-out before D comes back to the user before merge. | code | `docs/audit/2026-11-26-run-tool-audit/log.md:104-113` | checked 2026-11-26 |
| P16b: D354 items 1, 3, 5 and 6 say what this plan quotes from them. | code | `docs/audit/2026-10-03-fix-decisions.md:2047-2052` | checked 2026-11-26 |
| P17: A CLI test can copy the real `hydra_replay`, run `dump` on the fixture chart and compare the output with a `Song` loaded at the same settings. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tests/test_cli.cpp:996-1019` | checked 2026-11-26 |
| P17b: A schedule test can walk every corpus path's replay through `stored_path_schedules`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tests/test_replay_schedule.cpp:278-303` | checked 2026-11-26 |
| P18: `testdata/input/test_path_reduction` has a path that declines a fill whose only gem is its activation note (path 0, chord 3). | unchecked | reported only by `docs/audit/2026-11-26-run-tool-audit/questions.md`; the chart was not opened | S1 (C1 requires the chord to exist and fails without it) |
| P19: The schedule tool calls `step_transfer_scale`, and the header comment names only `stored_scale` and `squeeze_multiplier` for it. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:640-641`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/core/squeeze_rating.h:17-23` | checked 2026-11-26 |
| P20: `count_dynamics(song)` returns a `DynamicsBreakdown`, whose `played_total(bass2x)` is "every note that counts" and returns counts with `ghost` and `accent`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/app/dynamics_breakdown.h:25-31`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/app/dynamics_breakdown.h:86-113`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/src/app/dynamics_breakdown.h:167` | checked 2026-11-26 |
| P20b: `cmd_score`'s `Settings` expose the 2x Bass setting the Dynamics tab passes to `played_total`. | unchecked | the setting's name was not found in the lines read of `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay.cpp`; the tab's call was not opened | R1 (step 0) |
| P21: The corpus holds an activation whose `window_end_tick()` differs from `deact_tick()`. | unchecked | no chart was opened; `docs/audit/2026-11-26-run-tool-audit/owner-map-F2.md` reports none | SB1 (D2) |
| P22: The branch lands on main with `judged_inside`, `pay_changes` and the span loop still present by name. | unchecked | read today only at the pin, `C:/Users/Patrick/Downloads/Hydra/hydra-test/worktrees/run-tool-audit-branch-pin/tools/replay_schedule.cpp` | SB1 (its first step finds each by name and stops if one is gone) |
