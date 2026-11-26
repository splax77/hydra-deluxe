# Run-tool audit fixes: the press schedule and the score file

Plan for task RTA-T9-PLAN-SCHEDULE, written 2026-11-26 at main `f53a515472b8cee336af0e5201a43e1afa9e4e9b`. Task J1 joined it with the player plan (`2026-11-26-run-tool-player-fixes.md`) and the compare plan (`2026-11-26-run-tool-compare-fixes.md`) and reread it at `ebc354cd59348991418285a3f3bb5f865c398cf6`, whose `src` and `tools` match main `58811e1b98dcc89ed582f36ef97867b6b9b41035`. Nothing here starts without the user's yes.

## For the user

Nothing here waits on you now. Items 1, 2 and 4 had no real chart, so reviewer J1-review decided each with its reason; each comes back as a question if a real run ever shows it. Item 3 is decided by your audit request ("using what hydra already has") and CLAUDE.md rule 15: the schedule calls the engine's price. Your words: "i dont care if something fails on a fake chart you invented. give me a real example on a real chart and ill decide", and "i only care about the top two" (a Hydra screen or score, or a run's outcome). The search covered the run folders under `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\`: every press log, and the eleven `schedule*.json` files two and three folders deep. The other settlements are in `docs/audit/2026-11-26-run-tool-audit/log.md`, section "J1".

1. **A later press of a split chord on the keys route, sent after that chord's window closed** (player plan, Question 1; audit row L-F5-009). Decided: no change, and the player plan has no task PL6. The keys route tests only a chord's first press against the window's back edge (`tools/ch_probe/experiments/play_chart.py:939-940`) and sends each later group as the clock allows (`:959-962`); the kit route drops a later group whose window is gone (`tools/ch_mcp/agent/press_schedule.ts:848-851`). Searched: the 26 press logs that hold a chord with more than one row. The latest any later-group row was sent, by `clock_ms_at_press` less `chart_ms`, is 21.05 ms (`2026-11-12\ls-g4-run1\press-2.csv`, chord 1893); the two Hail The Sun 5000% logs (`2026-11-26\speed-run-plain\live-5` and `live-6`) peak at 1.30 ms. The seven kept schedule files that have split chords give each such chord a `side_ms` of at least 48.15 ms. So no kept run sent a later group past its window, and the change would have altered none. Limits: a later row's `chart_ms` is its chord's time, and the window's back edge is the chord's time plus `side_ms` (the schedule's own press rows show `window_to_ms` equal to chord `ms` plus `side_ms`); the logs do not say which route each run used, so the check covers both.
2. **Is a chord pressed after a moved Star Power end still paid?** (ST1 below; rows L-F1-045, L-F3-009.) Decided: S1 builds only the same-answer swap (its step 3); the forced-points half is left. Searched: the eleven schedule files for an `inside_moved_end` band; none holds one, so the rule has not fired in any schedule kept there.
3. **What a moved press gains or loses in Star Power points** (ST2 below; rows L-F2-016, L-F3-018, -019, -020, -039, -040, -047). A real chart exists: `2026-11-26\pathed-run\schedule.json`, Hail The Sun - Discography (2025), made 2026-11-26 14:51 from `dump.json` path 0 by the branch's code. Its `overage` list holds 88 moved presses in 12 activations, every one with `"pay": "out_of_sp"`, and its `overage_points` is -23540 (the 88 `points` add up to the same). The first is activation 0, chord 220, judged at 834.79 ms against a planned 873.36 ms, points -260. Decided: the schedule prices a moved press with the engine's own price, and E1 carries out the inputs that price needs (E1 step 4, SB1 step 3).

What the code shows (P31 to P34). The schedule decides "inside Star Power" with its own `judged_inside`, a bare start-to-end test with no leeway, and prices the chord by adding up its notes' `sp_points`. The engine's price is `core::backend_row_value`. It takes the chord's offset from the Star Power end as an input, so it prices any time, a moved press included. It counts a chord less than the 3 ms leeway after the end, pays a squeezed-out chord only its `sqout_sp`, and pays a chord the same-pad order forces inside its forced points. The replay already calls it for every chord, with every input. The forced points are worked out once per window, from that window's end and squeezed-in chords, and do not depend on when a press lands; a press that would move a Star Power end is refused by the schedule. What the replay hands out per chord, `ReplayChord`, holds each note's `sp_points` and, for each paying window, its offset. It does not hold the chord's `sqout_sp`, the window's squeezed-out chord or its forced points. Those are the only missing pieces: no new engine pricing is needed.

What you would see: the schedule file's `overage` points and `overage_points`, and any reply or refusal that reads them. They change only where the engine's price differs from the branch's sum: a press that lands less than 3 ms after the end, the squeezed-out chord, or a chord with forced points. Whether any of the 88 presses here is one of those is not known until the fixed schedule is built and run on this file; SB1's acceptance criterion D4 runs it and reports `overage_points` before and after.
4. **Your Q3 follow-up, "`feasible` is to ask the same owner as the rooms"** (ST3 below; rows L-F1-025, -028, -040). Decided: the flag stays as it is, and the row goes to the plan written after the re-pin below. Searched: three of the eleven files hold a `"feasible": false` squeeze (`2026-11-21\sqt-t0-petal\schedule.json`, `2026-11-25\speed-run\schedule.json`, `2026-11-26\speed-run-plain\schedule-hydra.json`); none holds the branch's `overage` key (only `pathed-run` does), so main's code made them, where the rooms and the flag come from one tempo. That last step is the author's reading of main's code; J1-review did not reread it.

**Main moved after J1's reread.** Main now holds the branch `claude/schedule-refusal-fixes` (merge `ddbd0a921f7439bfc19d56fba1754b91dfb49ebe`, which changes `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tools/ch_probe/experiments/play_chart.py` and `src/core/squeeze_rating.*`). Every line number in the three plans was read at main `58811e1b9`. So the blocker "B1" below has happened, and SB1 and PB1 no longer wait on it. The plans were checked against main at `ec502a359`: of the 33 citations into files main changed since, 32 cite text that is unchanged (3 at the same lines, 29 shifted down by code added above them), and the one that changed, P19's call to `step_transfer_scale`, still holds (`tools/replay_schedule.cpp:939` on main). The `squeeze_rating.h` comment E1 step 3 fixes is unchanged. So no fact a task stands on moved. Each executor's first step finds its code by name at main's tip and uses the line numbers there.

## The plain version

The audit found places where `hydra_replay` works out an answer the engine already has, and places where the engine has an answer the score file never writes down. This plan fixes the ones that live in the schedule tool and the score file.

Three things can be built on main today.

1. The engine hands out two values it already works out but keeps nowhere a tool can read: a chord's full Star Power value, and the chart's base score for a caller that has no stored path.
2. The score file (`hydra_replay score`) writes down six engine values the compare tools rebuild today: the multiplier Hydra shows on each chord, which Star Power window paid each chord, the base score, the chart's note, phrase, accent and ghost counts, and the chart's resolution. The path dump also writes where each Star Power bar arrived.
3. The schedule stops writing a press for a skipped fill that has no gem left to send (D354 item 1). The chord's row still says it was declined.

One thing waits. The "inside Star Power" span exists only on the branch `claude/schedule-refusal-fixes`, which is not on main. Once that branch lands, the span's end is read from `Activation::window_end_tick`, as D354 item 5 says. This plan does not plan that branch's merge; it names it as a blocker.

A fourth task, DOC1, fixes six stale lines on two Clone Hero pages that the audit found and no plan held.

Four map rows cannot be built from. They are in "Stops", each with what is missing; three of them are items 2 to 4 of "For the user", of which only item 3 still waits on the user. Many branch-only rows get no task yet, because any line read on today's branch file is stale once the branch is merged with main; they are listed under "Waits for the branch".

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

Order: E1 and DOC1 first, side by side. R1 and S1 start when E1 is merged; they own different files and run side by side. SB1 waits for the blocker. The order across all three plans is the table in "Other plans".

### E1: the engine hands out the chord's Star Power value and a base score with no stored path

Owns `src/core/model.h`, `src/core/model.cpp`, `src/core/replay.h`, `src/core/replay.cpp`, `src/core/squeeze_rating.h` (comment only), `tests/test_replay.cpp`.

Closes the engine half of L-F3-046, L-F3-051 and L-F3-041, and all of L-F1-048.

1. Base score. `Path::chart_base_score` is the owner, but `hydra_replay score` has no `Path`: it replays typed windows (P7). The total already solves this the same way: `score_total` is a free function "so a caller with no Path can too" (P8), and both `Path` and `ReplayScore::total` call it. Do the same for the base score. Add one free function in `model.h` that takes the notes, ghost and accent points and returns their sum. `Path::chart_base_score` calls it. `ReplayScore` gains `chart_base_score()` that calls it with its own `notes`, `ghost` and `accent`. After this there is one sum, in one place.
2. Chord value. `ReplayChord` gains one field holding `ChordScoreRow::sp` for its chord, filled in `replay_path` from `sg.sp` beside the other row fields (P5). It is filled with `scores_only` too, because it comes from the row, not the notes.
3. Header comment. The comment at `squeeze_rating.h:17-18` names two functions the schedule tool reads and leaves out `step_transfer_scale`, which the tool calls (P19). Add it.
4. The price's other inputs. `replay_path` already prices each chord with `core::backend_row_value`, from the row's `sp` and `sqout_sp`, the window's squeezed-out chord and the window's forced points (P33). Carry out what a caller needs to ask the same function at another time: `ReplayChord` gains the row's `sqout_sp` beside step 2's field, and `ReplayResult` gains one entry per window holding its two ticks, its end in ms, its squeezed-out chord and its forced-points list, each read from the `Window` that `replay_path` already builds (P34). Nothing is worked out again; each value is the one the replay used.

Acceptance criteria:
- A1. For every corpus path, `ReplayResult::final.chart_base_score()` equals that stored path's `Path::chart_base_score()`. The test calls both production functions and compares them. It fails if either stops calling the shared sum, or if the replay's three categories drift from the path's.
- A2. For every chord of every corpus path, the new field equals `chord_score_table(...).rows[i].sp` for that chord, in a full replay and in a `scores_only` replay. It fails if the field is filled from the notes or left 0 under `scores_only`.
- A3. The diff adds no member to `Path` or `Activation` and touches no file under `src/store`. The reviewer reads `git diff --stat` and the two structs. This keeps stored records as they are.
- A4. For every chord of every corpus path, `core::backend_row_value` called with step 4's values at the chord's own time returns the SP points the replay paid that chord in that window. The test calls the production function and types no number. It fails if any carried value differs from the one the replay used.

Stop condition: if A1's two values differ on any corpus path, stop and report the chart and both numbers. Do not adjust the sum.

### R1: the score file and the path dump write the engine's values

Owns `tools/replay.cpp`, `tools/replay_json.cpp`, `tools/replay_json.h`, `tests/test_cli.cpp`. Blocker: E1.

Closes the carry-out half of L-F3-006, -007, -008, -030, L-F4-011, -012 (shown multiplier); L-F4-005, -006, -007 (paid by); L-F3-041 (base score); L-F4-001 (counts); L-F4-013, -014 (bar arrivals); L-F4-019 (resolution). The half where a compare tool reads the new key is the compare-tools plan's.

`cmd_score` builds each chord object at `tools/replay.cpp:478-495` and the top object at `:510-518` (P6). Add these keys, each read straight from its owner:

- Each chord: `multiplier_shown` from `ReplayChord::multiplier_shown`, and `paid_by`, a list with one object per `ReplayPayment` holding its three fields as they are (`act_tick`, `deact_tick`, `offset_ms`).
- Top level: `base_score` from `r.final.chart_base_score()` (E1); `resolution` from `song.tick_resolution()`; `counts`, an object with `notes` from `song.note_count()`, `sp_phrases` from `song.sp_phrase_count()`, and `accents` and `ghosts` from `count_dynamics(song)`.
- In `paths_json` (`tools/replay_json.cpp:154-180`), each activation gains `bank_rise_ticks`, the stored list as it is. The score command has no `Activation`, so the dump is where this value can be read (P9, P10).
- In the same place each activation gains `window_end_tick`, read from `Activation::window_end_tick()` (row F3-O6 / F2-O8, P15b, P23). The dump writes `deact_tick` and `sqout_tick` today and not the end as played. The one-end ruling (P15) is why the end as played is written by its owner and not left for a reader to work out from those two. No tool reads the new key yet: the compare plan's flag-clear clue keeps printing the deactivation node and says so (its open list, item O10).

The accent and ghost counts are `count_dynamics(song).played_total(bass2x)`, whose result holds `accent` and `ghost` (P20). `played_total` is "every note that counts" under the 2x Bass setting, so it needs that setting.

Step 0: the Dynamics tab's Totals call `bd.played_total(app.settings.effective_bass2x())` (`src/ui/dynamics_tab.cpp:190-191`), and `cmd_score` receives an `app::Settings` that `settings_from` fills, including `view_bass2x` from `--bass2x` (`tools/replay.cpp:210-215`, P20b). Pass `s.effective_bass2x()` from that same `Settings`. If `cmd_score`'s `Settings` is not the one that reaches the replay's other values, stop and report; do not pick a value and do not add rows up in the tool.

Acceptance criteria, all in one CLI test that runs the real `hydra_replay` the way the test at `tests/test_cli.cpp:996` does (P17):
- B1. Run `score` on the fixture chart with a path from `dump`. For every chord, the file's `multiplier_shown` equals `replay_path(...).chords[i].multiplier_shown`, and its `paid_by` list equals that chord's `paid_by`, field by field. The test also requires at least one chord with a non-empty `paid_by`, so an always-empty list fails.
- B2. `base_score`, `resolution` and the four `counts` each equal the owner's value for a `Song` loaded at the same settings.
- B3. In the dump, each activation's `bank_rise_ticks` equals `Activation::bank_rise_ticks` of the same stored path, and at least one activation's list is not empty.
- B5. In the dump, each activation's `window_end_tick` equals `Activation::window_end_tick()` of the same stored path. The test calls the production function and types no tick. It fails if the key is filled from `deact_tick` alone on any activation where the two differ; whether the corpus holds such an activation is P21, and the test says in its output how many it covered.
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
3. Price. `pay_changes` adds up the notes' `sp_points` (P14, P31). Replace the sum with the engine's price: for each window, call `core::backend_row_value` with the chord's offset from that window's end at the planned time and at the judged time, using E1 step 4's values, and record the difference. Where the end half of step 2 and the price disagree, the price decides, because it is the engine's whole answer (leeway, squeezed-out chord, forced points) and step 2's `paid_by_sp_walk` is only its first part. The start half stays as step 2 says.

Acceptance criteria:
- D1. For every activation of every corpus path with no anchor shift, the span's end in ms equals the chart time of `window_end_tick()`. The test reads the span through whatever the branch's tests already read it through.
- D2. The corpus holds, or the test builds from a real chart, at least one activation where `window_end_tick()` differs from `deact_tick()`; D1 must cover it. If the corpus has none, the executor reports that and D1 is marked as not proving the fix.
- D3. The reviewer confirms `judged_inside` holds no end comparison of its own and `pay_changes` holds no sum over notes.
- D4. The main session runs the fixed schedule on `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\dump.json` path 0 (Hail The Sun - Discography (2025)) and reports `overage_points` before (-23540) and after, with each press whose points changed. A change is reported, not judged: the engine's price is the answer.

Stop condition, from `log.md`: if any corpus chart has an activation whose squeezed-out chord sits before `deact_tick()` and whose anchor shift is not zero, stop before merge and report the chart. That case goes to the user (Stops, ST6).

### DOC1: two Clone Hero pages name code that is there

Owns `docs/clone-hero/05-star-power.md` and `docs/clone-hero/03-timing.md`. Blocker: none. No other task in the three plans owns either page.

Closes L-F1-051, -052, -053, -058, -059 (page 05) and L-F4-038 (page 03). All six are `fix doc` in `exits.md`. The audit found them and no plan held them; task J1 placed them here.

1. SP-47's "Hydra:" line (page 05, line 365) says the schedule holds `kFrameMs` at line 37 and `kJudgeEarlyMs` at line 42 (P24). The schedule holds neither: its own comment says it keeps no millisecond value, and the one frame count is `JUDGE_FRAMES` in the kit agent (P25). The line is rewritten to say that, pointing at the schedule's comment and at `JUDGE_FRAMES` with IN-93. The sentence about D319 item 3 hangs on `kJudgeEarlyMs`, so it goes with it; D354 item 2 is the record for the kit agent's pick. The `retime_from_end` half of the line stays.
2. SP-27's "Hydra:" line (line 295) names `SongTiming::sp_end_ms` at `timing.cpp` line 340 and `activation_initial_end_times` at `graph.h` line 167 (P26). The second is at line 188 (P26). The first does not exist as a `SongTiming` member (P26b, checked): the executor's first step repeats the search and stops if a `SongTiming` member of that name has appeared. A field named `sp_end_ms` on `app::PreviewActivation` exists and is not the one the page cites. The line is rewritten from row F1-O15 of `owner-map-F1.md`, which lists what exists. Line 149, in the block above SP-15, cites the same `graph.h` line 167 and is fixed with it.
3. `SongTiming::plusmeasure` is cited at `timing.cpp` line 320 on lines 159, 343 and 345, and at 326 on line 283. It is at 326 (P27). The three are fixed. Row F1-O16 lists three more moved line numbers on the same page that are not audit rows; the executor checks each against the code and fixes the ones that are wrong.
4. TM-23's "Hydra:" line (page 03, line 309) says "no owner in `src/`" for the game's stored window fields. That is true of the stored fields. The whole-window values the block describes are what `whole_window_ms` works out, which TM-21 names (P28). The line gains a pointer to TM-21. Nothing else on TM-23 changes.

The branch moves `plusmeasure` again (line 333 at `a1f07c97`, per row F1-O16). The plan written after the branch lands rechecks page 05's line numbers.

Acceptance criteria:
- G1. A search of page 05 for `kFrameMs`, `kJudgeEarlyMs` and `SongTiming::sp_end_ms` finds nothing. It fails if any of the three stale names is left.
- G2. The reviewer opens every file and line the changed "Hydra:" lines cite and finds the named thing there. A wrong line number fails it.
- G3. The diff touches only the lines steps 1 to 4 name (page 05 lines 149, 159, 295, 343, 345 and 365, and page 03 line 309, as numbered at this tip) and the lines step 3's check finds. No Rule, Label or Evidence line changes, so no game fact moves. The reviewer reads the diff for that.

## What changes that someone can see

1. Schedule file, S1. Before, for a skipped fill whose only gem is its activation note, `presses` holds a row with `"gems": []` (on Hail The Sun – Discography (2025) at 5000%, chord 12846 at 46,336 ms is the first of 12, per `questions.md`). After, `presses` holds no row for that chord. The chord's row is the same before and after: `"declined": true`, `"kept_gems": []`. The kit route's refusal "needs a list of elements" no longer fires for these files. The user chose this (D354 item 1).
2. Score file, R1. Before, a chord object ends `..., "in_sp": true, "points": {...}, "cum": {...}, "cum_onscreen_total": N`. After, it also holds `"multiplier_shown": N` and `"paid_by": [{"act_tick": N, "deact_tick": N, "offset_ms": X}]`. The top object gains `"base_score"`, `"resolution"` and `"counts": {"notes", "sp_phrases", "accents", "ghosts"}`. No existing key changes.
3. Path dump, R1. Each activation gains `"bank_rise_ticks": [...]` and `"window_end_tick": N`. No existing key changes.
4. Schedule file on the branch, SB1. For an activation whose squeezed-out chord is at or before the deactivation node, the span the branch judges moved presses against ends at that chord, not at the node. No chart reaching this has been shown; D2 and SB1's stop condition are how one is found.
5. S1 steps 2 to 4 and E1 change no output.
6. Clone Hero pages, DOC1. Six "Hydra:" lines on page 05 and one on page 03 name code that exists, at the line it is on. No game fact changes.

## Questions

None in this plan's own tasks. Every visible change above is asked for by D354 items 1, 5 or 6, or adds a key without changing one. No item across the three plans is open; "For the user" at the top says how each was decided. SB1's D4 changes `overage_points` on a real chart only where the engine's price differs from the old sum, and reports the change.

## Stops

Map rows this plan cannot build from. ST1, ST2 and ST3 are items 2, 3 and 4 of "For the user"; items 2 and 4 were decided there for want of a real chart. ST2 is no longer a stop: E1 step 4 and SB1 step 3 build it. ST4 and ST5 were settled by task J1 from the user's recorded words and are now under "Rows this plan leaves"; `log.md`, section "J1", holds each settlement. The ids are kept so the other plans' references still read.

- ST1. L-F1-045 and L-F3-009 (F1-O11, F3-O5): "is a chord pressed after a moved end still paid". The map names `core::paid_by_sp`. It needs the chord's squeezed-out value, its position against the squeezed-out chord and the points this window is forced to pay. `ReplayChord` carries none of those, and no map row carries them out. F1-O11's own caveat says the forced points are worked out for the stored end, not a moved one. F3-O4 names a different owner, `paid_by_sp_walk`, for the same line (`tools/replay_schedule.cpp:1015`); the two differ for a chord under 3 ms after the moved end and for a forced chord. S1 builds only the F3-O4 half, which changes no answer.
- ST2 (built, no longer a stop). L-F2-016, L-F3-018, -019, -020, -039, -040, -047 (F2-O10, F3-O8): `pay_changes` prices a move with `core::backend_row_value`. The function takes any offset; the inputs it needs are the ones E1 step 4 carries out of the replay (P32 to P34).
- ST3. L-F1-025, -028, -040 (F1-O7, D354 item 3): `feasible` is "to ask the same owner as the rooms". The map says the rooms are worked out in the tool and the engine has no room function, so which place is "the rooms' owner" is not settled by the code. The row is `split` with no owner to merge into.
- ST6. F2-O9, second half (`none`): whether an anchor's shift applies when Star Power ends on the squeezed-out chord. `log.md` settles what to build (keep the shift). SB1 carries the stop that sends a real chart to the user.

## Waits for the branch (no task yet)

Blocker B1: `claude/schedule-refusal-fixes` (at `a1f07c97`, 102 commits behind main) lands on main. The user accepted its change (Q3). This plan does not plan that merge.

These rows' fixes land in code the branch rewrites. A fix written against main's copy would be overwritten, and one written against today's branch file would cite lines the merge moves. A follow-up plan is written after B1, from the same map rows.

- L-F1-003, L-F1-004 (main ref; F1-O1, F1-O2): the squeeze's need from `SPSqueeze::difficulty` and `squeeze_safe_ms`. The branch replaces `equal_room_lead_ms`, where the tool's own gap lives.
- L-F1-034, L-F1-041 (F1-O5): call `step_end_at_lead_ms`, which exists only on the branch.
- L-F1-006, -026, -039 (F1-O3, F1-O4), the C++ half of L-F1-008, -009, -029 (F1-O8) and of L-F1-012 to -016, -035, -036 (F1-O9, F1-O10): tool-only rules with no engine owner. D354 item 5 sends them to the family's Owner map, where they now are. No code change is planned.
- L-F2-004, L-F2-022 (F2-O2, F2-O3): `far_press_refusal` calls `same_pad` and `hit_before`. The branch has no `pad_order.h` until main is merged into it.
- The C++ half of L-F2-009, -026, -027, -028 (F2-O4, branch only).
- The C++ half of the same-pad floor rows L-F5-029, -030, -031, -034, -035, -036, -046, -047, and of L-F5-037 and -038 (F5-O16 to F5-O20). The player plan says each of these fixes starts in `tools/replay_schedule.cpp` on the branch. No task in this plan holds them, so the player plan's Python half has no task id to wait on: both halves go to the plan written after B1. The same holds for the Python band and fallback edges of F1-O9 and F1-O10, whose C++ half is two lines up.
- L-F1-054, L-F2-041 (C++ comments on the branch), L-F1-056 (`tests/single_owner/rules/core.json`), L-F1-062 (`docs/development.md`).

## Rows this plan leaves, with the reason

- L-F1-007: nothing left to fix once the branch's removal lands (`log.md`, last section).
- L-F2-008 (F2-O12), L-F2-015 start edge, L-F3-021, -022 (F3-O7): `none` rows; `log.md` rules "no change".
- L-F2-015 leeway part: the 3 ms rule is the counting rule in the one-end ruling, not a second end (`exits.md`, L-F3-015).
- L-F2-002, -035, -036 (F2-O5): three tool copies of the window edge and no engine owner; the map holds them. No input is shown where they differ.
- L-F2-006, -018, -019: the map says page 03's TM-50 line was already fixed on main at `9e9dc8dea`. Not reopened here.
- L-F3-025, -026 and the `--index` half of L-F3-005 (F3-O1, F3-O2; was ST4): no change. D354 item 5 says run-tool "text" numbers activations and paths from 1. The schedule file's `index`, the score file's `path_source.index`, the `--index` argument and the branch's `overage[].activation` are data other tools read back, not text, so they stay counted from 0. The text that prints them counts from 1: the player plan's PL5 and PL2, and the compare plan's CF8.
- L-F3-037, -038 (F3-O10; was ST5): no change. The refusal's comment cites "the user's answer to its question 5" of `docs/superpowers/plans/2026-11-07-player-limits.md` (P29). That question's recommended side was (a), the refusal "as written" (P29). The session card for that plan's session records the user's answer to "Approve the plan with every recommended answer?" as "Yes, all recommended" (P30). So the answer the comment cites exists, and the refusal is the one the user approved. No real schedule file kept under `ch-mcp-runs` holds this refusal's text.

## Other plans

The three plans are one piece of work. Each task below owns its files alone while it runs. Where two tasks own one file, the later one is blocked by the earlier one, so no two branches edit the same file at once. B1 is the branch `claude/schedule-refusal-fixes` landing on main, which none of the three plans does.

| Task | Plan | Files it owns | Blocked by |
|---|---|---|---|
| E1 | schedule | `src/core/model.h`, `model.cpp`, `replay.h`, `replay.cpp`, `squeeze_rating.h`, `tests/test_replay.cpp` | nothing |
| DOC1 | schedule | `docs/clone-hero/05-star-power.md`, `docs/clone-hero/03-timing.md` | nothing |
| R1 | schedule | `tools/replay.cpp`, `tools/replay_json.cpp`, `tools/replay_json.h`, `tests/test_cli.cpp` | E1 |
| S1 | schedule | `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp` | E1 |
| SB1 | schedule | the same three files as S1 | B1, E1, S1 |
| PL1 | player | `tools/ch_probe/experiments/play_chart.py`, `tools/ch_mcp/kit_tools.py`, `tools/ch_probe/tests/test_play_chart.py`, `test_play_in_game.py`, `tools/ch_mcp/tests/test_kit_tools.py` | nothing |
| PL3 | player | `tools/ch_mcp/tests/test_press_schedule.py` | nothing |
| PL4 | player | `tools/ch_mcp/agent/press_schedule.ts` | nothing |
| PL5 | player | `play_chart.py`, `test_play_chart.py` | PL1 |
| PL2 | player | `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/tests/test_game_tools.py` | PL1, PL5 |
| PB1 | player | `play_chart.py`, `test_play_chart.py` | B1, PL1, PL5 |
| CF1 | compare | `tools/ch_mcp/compare_scorestats.py`, `tools/ch_mcp/tests/test_compare_scorestats.py` | nothing |
| CF2 | compare | `tools/ch_probe/experiments/score_compare.py`, `tools/ch_probe/tests/test_score_compare.py` | nothing |
| CF7 | compare | `tools/ch_probe/experiments/edge_probe.py`, `tools/ch_probe/tests/test_edge_probe.py` | nothing |
| CF9 | compare | `tools/ch_probe/experiments/watch_window.py`, `tools/ch_probe/tests/test_watch_window.py` | nothing |
| CF11 | compare | `docs/audit/2026-10-03-fix-decisions.md` (one pointer on D332; the main session) | nothing |
| CF3 | compare | `tools/ch_probe/experiments/sp_compare.py`, `tools/ch_probe/tests/test_sp_compare.py` | CF2 |
| CF0 | compare | `tools/ch_probe/tests/data/score_carried.json` (the main session) | R1 |
| CF4 | compare | `sp_compare.py`, `test_sp_compare.py` | CF0, CF3, PL5 |
| CF5 | compare | `compare_scorestats.py`, `test_compare_scorestats.py` | CF0, CF1 |
| CF6 | compare | `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/sp_tools.py`, `tools/ch_mcp/server.py`, `tools/ch_mcp/tests/test_game_tools.py`, `tools/ch_mcp/tests/test_sp_tools.py` | CF1, CF4, CF7, PL2 |
| CF8 | compare | `sp_tools.py`, `test_sp_tools.py` | CF6, PL5 |
| CF10 | compare | `docs/agents/clone-hero-mcp.md` | CF6, CF8 |

The four files more than one plan touches, and who goes first:

- `game_tools.py` and its test: PL2, then CF6. PL2 changes the reply lines and the path-number refusal; CF6 changes `ch_compare` and `anchor_lines`.
- `edge_probe.py`: CF7 only. The player plan's draft also changed the probe line from `judged_ms` (its old PL2 step 3). That was the same fix written twice, so J1 gave it to CF7 and took the file out of PL2.
- `sp_tools.py`: CF6, then CF8.
- `server.py`: CF6 only.

The order has no cycle. Wave 1: E1, DOC1, PL1, PL3, PL4, CF1, CF2, CF7, CF9, CF11. Wave 2: R1, S1, PL5, CF3. Wave 3: CF0, PL2. Wave 4: CF4, CF5. Wave 5: CF6. Wave 6: CF8. Wave 7: CF10. After B1: SB1 and PB1.

What each other plan takes from this one, by task:

Player plan: the Python and kit half of Q1 (L-F5-048 and its rows) needs no task once S1 has merged, because no empty press is written. L-F3-003, -004 (`play_chart.py` text) are PL5. L-F3-005, -031, -032, -033, -050 (`game_tools.py` text) are PL2. L-F2-034 is PL1. L-F2-044 is PL2, with the order line. L-F2-043 takes no change. L-F1-030 and the `play_chart.py` comment of L-F2-041 are PB1. The Python halves of L-F1-008, -009, -029, of L-F1-012 to -016, -035, -036, and of L-F2-009, -026 to -028 wait for B1 with their C++ halves, and so do L-F2-003, -023, -024 and -025, which are the same exact-back-edge case. L-F3-011 and -012 take no change; the player plan's "Rows this plan leaves" says why. The draft of the player plan named none of those six rows; J1 placed them.

Compare plan: the reading half of L-F3-006, -007, -008, -030 and of L-F4-005, -006, -007, -011, -012, -019 is CF4, after CF0 has saved a file R1 wrote. L-F3-041 and L-F4-001 are CF5. L-F1-017 (Hydra's side) is CF4. L-F3-001 (its `sp_tools.py` part), -002, -027, -034, -035, -036 are CF8. L-F4-013 and -014 keep their meter half open (the compare plan's open list).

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
| The dump's end as played is the engine's, never worked out from two other keys | R1, the `window_end_tick` step | R1 | B5 |
| Page 05 names no constant or function that does not exist | DOC1 steps 1, 2 | DOC1 | G1's search; G2 |
| Every line number DOC1 writes is where the thing is | DOC1 steps 2, 3 | DOC1 | G2, the reviewer opens each |
| DOC1 moves no game fact | DOC1 | DOC1 | G3 |
| `SongTiming::sp_end_ms` is searched for before the page drops it | DOC1 step 2 | DOC1 | the executor's report line naming the search; step 2's stop |
| One task owns a file at a time across the three plans | "Other plans", the table | every task | each row's "Blocked by" cell; the reviewer checks that any two rows naming one file are ordered |
| The cross-plan order has no cycle | "Other plans", the waves | every task | the wave list places every task after all of its blockers; the reviewer checks each row against it |
| File fields stay counted from 0; only text counts from 1 | "Rows this plan leaves", the ST4 row | S1, R1 | B4 (existing keys keep their values); S1's and R1's diffs touch no `index` key, read by the reviewer |
| An item reaches the user only with a real chart or run behind it; one without is decided with its reason | "For the user" | none (a section, not a task) | the reviewer reads each of the four items for its "Searched:" sentence, and item 3 for the run it names |

## Premise map

Reread by task J1 at `ebc354cd59348991418285a3f3bb5f865c398cf6`. Between the drafts' tip `f53a5154` and that tip, `git diff --stat` over `src` and `tools` lists only files under `tools/ch_mcp` and `tools/ch_probe`. So no file a row P1 to P22 cites changed, and those rows stand as their writer left them. Rows P23 to P30 are J1's, read in the plan's own worktree at that tip and cited by path from the repo root.

Rows P1 to P22 cite main's checkout by absolute path, because the first draft's worktree was behind main's tip. Rows about the branch cite the pinned worktree.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: A declined chord sends only its kept gems, and the chord row writes `declined` and `kept_gems` before any press is planned. | code | `tools/replay_schedule.cpp:517-552` | checked 2026-11-26 |
| P2: `press_groups` returns one empty group when no gem is left, the press loop passes it on, and the press row writes `p.gems` as it is. | code | `tools/replay_schedule.cpp:264-282`, `tools/replay_schedule.cpp:867-872`, `tools/replay_schedule.cpp:1057-1063` | checked 2026-11-26 |
| P3: `schedule_json` builds `chord_times(song)` and then calls `chord_sides_ms` on its own copy of the times; `ChordTimes` already holds `sides_ms`. | code | `tools/replay_schedule.cpp:463-499`, `src/core/note_window.h:62-74` | checked 2026-11-26 |
| P4: The older moved-end rule on main builds its end from `deact_tick()` plus the shift and tests `c.ms <= moved_end` itself. | code | `tools/replay_schedule.cpp:1002-1023` | checked 2026-11-26 |
| P5: `replay_path` reads each chord's table row as `sg`, prices with `sg.sp`, and fills `in_sp`, `paid_by` and `multiplier_shown` in one loop. | code | `src/core/replay.cpp:136-219`, `src/core/scoring.h:105-124` | checked 2026-11-26 |
| P6: The score file writes `multiplier`, `multiplier_after`, `in_sp` and `cum_onscreen_total` per chord and no `multiplier_shown` or `paid_by`; its top object has no base score, counts or resolution. | code | `tools/replay.cpp:471-518` | checked 2026-11-26 |
| P7: `cmd_score` replays a list of `ReplayWindow` and never holds a `Path` or an `Activation`. | code | `tools/replay.cpp:435-449` | checked 2026-11-26 |
| P8: `score_total` is a free function so a caller with no `Path` can call it; `Path::chart_base_score` is a three-term sum inside `Path`. | code | `src/core/model.h:181-187`, `src/core/model.cpp:888-890`, `src/core/model.h:971-975` | checked 2026-11-26 |
| P9: `paths_json` walks each path's `Activation` and writes per-activation fields; it writes no `bank_rise_ticks`. | code | `tools/replay_json.cpp:121-191` | checked 2026-11-26 |
| P10: `Activation::bank_rise_ticks` is a stored list the search stamps. | code | `src/core/model.h:681-686` | checked 2026-11-26 |
| P11: `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0`. | code | `src/core/backend_value.h:26-28` | checked 2026-11-26 |
| P12: `offset_from_sp_end(note_ms, sp_end_ms)` is `note_ms - sp_end_ms`. | code | `src/core/model.h:143-147` | checked 2026-11-26 |
| P13: On the branch, each span's end is `ms_of(deact_tick) + final_shift[a]`. | unchecked | `tools/replay_schedule.cpp` | read 2026-11-26 at the pin a1f07c97c (git show a1f07c97c:tools/replay_schedule.cpp, lines 1238-1250); the merge into main moved the lines, so not reread at main's tip |
| P14: On the branch, `judged_inside` is `judge_ms > start && judge_ms <= end`, and `pay_changes` sums the notes' `sp_points`. | unchecked | `tools/replay_schedule.cpp` | read 2026-11-26 at the pin a1f07c97c (git show a1f07c97c:tools/replay_schedule.cpp, lines 504-520); the merge into main moved the lines, so not reread at main's tip |
| P15: The user ruled "there should never be two different answers for where star power ends. ever." | ruling | `docs/agents/rulings/code-and-engine.md` (line 12, under Confirmed) | checked 2026-11-26 |
| P15b: `window_end_tick` returns the squeezed-out chord when it is not after `deact_tick()`, otherwise `deact_tick()`. | code | `src/core/model.cpp:728-732`, `src/core/model.h:717-723` | checked 2026-11-26 |
| P16: The audit log says the span fix keeps the shift, the start edge takes no change, and a chart reaching a squeeze-out before D comes back to the user before merge. | code | `docs/audit/2026-11-26-run-tool-audit/log.md:104-113` | checked 2026-11-26 |
| P16b: D354 items 1, 3, 5 and 6 say what this plan quotes from them. | code | `docs/audit/2026-10-03-fix-decisions.md:2047-2052` | checked 2026-11-26 |
| P17: A CLI test can copy the real `hydra_replay`, run `dump` on the fixture chart and compare the output with a `Song` loaded at the same settings. | code | `tests/test_cli.cpp:996-1019` | checked 2026-11-26 |
| P17b: A schedule test can walk every corpus path's replay through `stored_path_schedules`. | code | `tests/test_replay_schedule.cpp:278-303` | checked 2026-11-26 |
| P18: `testdata/input/test_path_reduction` has a path that declines a fill whose only gem is its activation note (path 0, chord 3). | unchecked | reported only by `docs/audit/2026-11-26-run-tool-audit/questions.md`; the chart was not opened | S1 (C1 requires the chord to exist and fails without it) |
| P19: The schedule tool calls `step_transfer_scale`, and the header comment names only `stored_scale` and `squeeze_multiplier` for it. | code | `tools/replay_schedule.cpp:640-641`, `src/core/squeeze_rating.h:17-23` | checked 2026-11-26 |
| P20: `count_dynamics(song)` returns a `DynamicsBreakdown`, whose `played_total(bass2x)` is "every note that counts" and returns counts with `ghost` and `accent`. | code | `src/app/dynamics_breakdown.h:25-31`, `src/app/dynamics_breakdown.h:86-113`, `src/app/dynamics_breakdown.h:167` | checked 2026-11-26 |
| P20b: `cmd_score` receives an `app::Settings` with the 2x Bass setting, and the Dynamics tab passes `effective_bass2x()` of its own `Settings` to `played_total`. | code | `tools/replay.cpp:210-215`, `tools/replay.cpp:435-435`, `src/ui/dynamics_tab.cpp:188-191`, `src/app/config.cpp:337` | checked 2026-11-26 by J1-review |
| P21: The corpus holds an activation whose `window_end_tick()` differs from `deact_tick()`. | unchecked | no chart was opened; `docs/audit/2026-11-26-run-tool-audit/owner-map-F2.md` reports none | SB1 (D2) |
| P22: The branch lands on main with `judged_inside`, `pay_changes` and the span loop still present by name. | unchecked | read only at the pin a1f07c97c (git show a1f07c97c:tools/replay_schedule.cpp), in `tools/replay_schedule.cpp` | SB1 (its first step finds each by name and stops if one is gone) |
| P23: `paths_json` writes each activation's `deact_tick` and `sqout_tick` and no end as played. | code | `tools/replay_json.cpp:154-180` | checked 2026-11-26 at ebc354cd |
| P24: Page 05's SP-47 line says the schedule holds `kFrameMs` at line 37 and `kJudgeEarlyMs` at line 42. | code | `docs/clone-hero/05-star-power.md:365` | checked 2026-11-26 at ebc354cd |
| P25: The schedule's own comment says it keeps no millisecond value, and the kit agent's header says its one count is `JUDGE_FRAMES`, the game's (IN-93). | code | `tools/replay_schedule.cpp:18-24`, `tools/ch_mcp/agent/press_schedule.ts:12-13` | checked 2026-11-26 at ebc354cd |
| P26: Page 05 cites `SongTiming::sp_end_ms` at `timing.cpp` line 340 and `activation_initial_end_times` at `graph.h` line 167, on lines 295 and 149; `activation_initial_end_times` is at `graph.h` line 188. | code | `docs/clone-hero/05-star-power.md:295`, `docs/clone-hero/05-star-power.md:149`, `src/search/graph.h:188` | checked 2026-11-26 at ebc354cd |
| P26b: No `SongTiming::sp_end_ms` exists. `timing.h` and `timing.cpp` hold no `sp_end` name, and `timing.cpp:340` is `SongTiming::ms_per_measure_at`; the only `sp_end_ms` names in `src` and `tools` are `app::PreviewActivation::sp_end_ms` (`src/app/preview_view.h:111`) and a parameter of `offset_from_sp_end` (`src/core/model.h:145`). | code | `src/core/timing.cpp:336-342`, `src/app/preview_view.h:111`, `src/core/model.h:145` | checked 2026-11-26 by J1-review: `grep -rn sp_end_ms src tools` and `grep -n sp_end src/core/timing.h src/core/timing.cpp` |
| P27: `SongTiming::plusmeasure` is at `timing.cpp` line 326; page 05 cites line 320 on lines 159, 343 and 345, and 326 on line 283. | code | `src/core/timing.cpp:326`, `docs/clone-hero/05-star-power.md:159`, `docs/clone-hero/05-star-power.md:283`, `docs/clone-hero/05-star-power.md:343-345` | checked 2026-11-26 at ebc354cd |
| P28: TM-23's "Hydra:" line says "no owner in `src/`", and TM-21's names `whole_window_ms`. | code | `docs/clone-hero/03-timing.md:309`, `docs/clone-hero/03-timing.md:289` | checked 2026-11-26 at ebc354cd |
| P29: The squeeze-out refusal's comment cites "the user's answer to its question 5" of the player-limits plan, and that plan's question 5 recommends side (a), the refusal as written. | code | `tools/replay_schedule.cpp:284-312`, `docs/superpowers/plans/2026-11-07-player-limits.md:102` | checked 2026-11-26 at ebc354cd |
| P30: In the session that wrote the player-limits plan, the user chose "Yes, all recommended" to "Approve the plan with every recommended answer?" | ruling | `docs/sessions/2026-11-08-d0a3868c.md` (line 33, under "Rulings"; a card quote, not a filed ruling) | checked 2026-11-26; the card's header names session d0a3868c, the session the plan's first line names |
| P31: On main, the schedule decides "inside Star Power" with its own bare start-to-end test, prices a move by adding up the notes' `sp_points`, and refuses a press that would move a Star Power end. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:550` `return judge_ms > span.start_ms && judge_ms <= span.end_ms;`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:555` `value += note.sp_points;`, `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/replay_schedule.cpp:543` `a Star Power end moves with its time` | checked 2026-11-26 in main's checkout at ec502a359; the plan branch's tip predates the merge that brought `pay_changes` to main |
| P32: The engine's price takes the chord's offset from the end as an input, counts a chord less than the leeway after the end or one with forced points, and pays a squeezed-out chord its `sqout_sp_points`. | code | `src/core/backend_value.h:53-58` `inline int backend_row_value(double offset_ms, int sp_points, int sqout_sp_points,`, `src/core/backend_value.h:45` `offset_ms < leeway_ms || forced_sp_points > 0` | checked 2026-11-26 |
| P33: The replay already prices every chord with `backend_row_value`, from the row's `sp` and `sqout_sp`, the window's squeezed-out position and the window's forced points, which it works out once per window from that window's end. | code | `src/core/replay.cpp:202-208` `sp_points += core::backend_row_value(offset, sg.sp, sg.sqout_sp, pos,`, `src/core/replay.cpp:95-96` `win.forced = forced_sp_points(*chord_list, table.rows, sqins, win.deact_tick,` | checked 2026-11-26 |
| P34: What the replay hands out per chord holds each note's `sp_points` and each paying window's two ticks and offset, and no `sqout_sp`, squeezed-out chord or forced points; the replay's own `Window` holds the squeezed-out chord and the forced list. | code | `src/core/replay.h:177-220` `std::vector<ReplayPayment> paid_by;`, `src/core/replay.h:166-169` `double offset_ms = 0.0;`, `src/core/replay.cpp:20-31` `std::vector<ForcedSpRow> forced;` | checked 2026-11-26; the whole of `ReplayChord` and `ReplayPayment` read |
