# Run-tool audit log

The audit's running record: pins, T0's checks, each task's runs, and the open list. Plan: `docs/superpowers/plans/2026-11-26-run-tool-audit.md`.

## Pins

- `main` is read at 89328b718. Main has moved since, to d2701c0ad, but `git diff --stat 89328b718 d2701c0ad -- tools src` is empty, so the tool's code is the same at both. The one new file in between that bears on the audit is `docs/plans/2026-11-25-squeeze-same-pad-order.md` (merged at d2701c0ad). Its T3 waits for this audit's outcome on the schedule branch, and its "leaves alone" list names `far_press_refusal`'s range test, `same_pad_floor`, `chain_judge_times` and `pay_changes` as this audit's. Finders read it.
- The branch is read at a1f07c97cc596ffb232a152bdd90465234e348c4, in the detached worktree `worktrees/run-tool-audit-branch-pin` (`git -C worktrees\run-tool-audit-branch-pin rev-parse HEAD` printed that hash on 2026-11-26).

## T0 checks

- P16, the calibration file: `tools/replay_schedule.cpp` at 93754cc1add0c83cdd725c5ead49e77f00f0d3e0. The answer key is written by a read-only scout into the main session's scratchpad, never the repo. Its kind counts go here once written.
- P17, the user's words: session aa0ce9ac-24c9-4938-bb7c-fb0e540f4bff's transcript holds both sentences verbatim. A plain-text search of its `.jsonl` file found "keeps piling up more and more hand written rules" 17 times and "why is the schedule file inventing its own rules" 10 times (the counts include tool output and agents quoting them). The session was still writing to its transcript on 2026-11-26, so it has no card yet. Briefs quote the words with this source until its card exists.
- Probe scripts: the user answered Question 1 that unused scripts are deleted, not audited. The deletion is branch `claude/delete-dead-probe-scripts` (eight files: `milestone1.py`, `pad_flash_test.py`, `key_delivery_test.py`, `poll_cost.py`, `topmost_probe.py`, `find_checksum.py`, `il2cpp_strings.py`, `test_find_checksum.py`). Status: merged to main at 743bbddec after one review (no findings), the ch_probe and ch_mcp Python tests (414 and 1,160 passed) and the merge's single-owner and precheck tests (140 passed).

## Runs

- T1 run 1 (RTA-CAL, Sonnet scout), 2026-11-26. Against the 7 firm key items: found K-01 and K-04; partial on K-02 (named the owner, not every decision site) and K-07 (flagged the 15 ms constant but framed it as a split with the 3 ms backend leeway, the withdrawn error); missed K-03, K-05 and K-06. Cause, from the report: it listed engine fields the file reads (`deact_tick`, `transfer_post`, `SPSqueeze::transfer`) as correct uses without asking whether a function answers the question; and the calibration brief did not carry the one-end ruling. Reported to the user. Fix: both rules added to `briefs/calibrate.md` and the second to `briefs/common.md` ("Reading an engine value is not asking the engine"). Neither names a key item. Run 2 is the last allowed.
- T1 run 2 (RTA-CAL-2, fresh Sonnet scout), 2026-11-26. Found K-01, K-02, K-03, K-04 and K-05 with owners and tables; partial on K-06 (flagged line 689's fixed `transfer_post->late` with no owner, but not the per-step scale, `step_transfer_scale`); missed K-07 (the 15 ms `kSpEndLeadMs` is not in the report). The leeway was kept apart from the frame correctly. Second miss: by T1's cap the audit stops here and goes to the user. Likely cause of the K-07 miss: the calibration brief asks for "places where the file breaks Hydra's own rules" and never names the audit's kinds, so a number nobody chose (K3) was never asked for.
- The user chose "Fix brief, run 3" (2026-11-26), allowing a third run past T1's two-run cap. The fix: `briefs/calibrate.md` now lists the six kinds K1 to K6 in the plan's own words, as the finders get them, and says how to check a cited number against the rulings and the decision log. No key item is named.
- T1 run 3 (RTA-CAL-3, fresh Sonnet scout), 2026-11-26. Found K-01, K-02, K-03, K-05 and K-07 (the 15 ms `kSpEndLeadMs`, with no user words found for it), with owners and tables. Partial on K-04: it named the engine's safe sum and the 3 ms room margin, but did not call them a split on "can this squeeze be hit". Partial on K-06: it flagged line 689's fixed late side, not the per-step scale (`step_transfer_scale`). K-06 was missed in all three runs; K-04 was found in runs 1 and 2. It also found real items outside the key: the header's "TM-27: equal is inside" points at the wrong block (TM-25 holds that rule), SP-47's line numbers for `kFrameMs` are stale, and the open window-width split with `kTimingStepMs` (Q-32). Reported to the user.

- The user, after run 3 (2026-11-26): "the brief is never going to be perfect. just start the real looking". T1 ends there; T2 starts. The one class no run fully found (a value taken from one instance and used for many, K-06) is added to `briefs/common.md` as a general rule.
- T2 runs nine finders, not ten: `git diff --stat 743bbddec...a1f07c97 -- tools src` lists no compare tool, so family F4 has nothing on the branch to read. Wave 1: F1-main, F1-branch, F2-main, F2-branch. Wave 2: F3-main, F3-branch, F4-main. Wave 3: F5-main, F5-branch.

## Re-pin of main

Run 3 noticed `src/core/pad_order.h` (`same_pad`, `hit_before`), the TM-50 owner merged to main at f70b623ac after this plan's pin. `git log 89328b718..main -- src tools` lists it (58c427443, aa1f29fe1, f70b623ac) and the probe-script deletion. So finders read `main` at f70b623ac, not 89328b718, so that the tool is compared against the engine it can call today.

Correction: the main session first re-pinned at 743bbddec, reading `git log`'s newest-first order backwards. F2-branch's finder found `git show 743bbddec:src/core/pad_order.h` fails, and `git merge-base --is-ancestor f70b623ac 743bbddec` confirms f70b623ac is not in it. The pin moved to f70b623ac, where `pad_order.h` exists. `git diff --stat f70b623ac 629b56975 -- src tools` (629b56975 being main's tip then) is empty, so nothing in the tool or engine differs after it. Wave 1's main finders started on 743bbddec, and they differ from f70b623ac only by `src/core/pad_order.h`; each was told.

## Not reached in T2 (for T3's exact ids)

- F2-branch: `play_chart.py` at a1f07c97 lines 540-600 and 690-760 (read only by grep); `judged_inside` against `core::after_sp_end`; the branch's tests.
- F1-branch: decision log D318 to D353 and the ADRs; `git log -L` of the changed lines; a wider search of `src/search` and `src/app` for other end-placing code; the tests' check that `end_at_lead_ms` has `transfer_scale_between`'s slope at lead 0; callers of `step_end_at_lead_ms` in `tools` and `tests`; `MsIndex::tick_at_ms` and `MeasureCount::ticks_at` for a negative time.

- F2-main: `bot_run.py` and `game_tools.py` matches for window, band and refusal (grepped, not opened); the body of `lane_bit`, to compare with C++ `Pad` and Python `_KEY_FOR_PAD`; whether page 03's TM-50 "no owner in `src/`" line changed after f70b623ac; ADRs 0011, 0013, 0014, 0021, 0023; the replay-press-schedule plan line 33 and the player-limits plan design point 5.
- F1-main: the ADRs, session cards and older plans; `replay_schedule.cpp` at f70b623ac lines 270-365, 454-560 and after 1050; `play_chart.py` outside the lines its report names; the live and stall code.
- F3-main: `kit_tools.py`, `bot_run.py`, `game_tools.py` and `press_schedule.ts` read whole for numbering; `sqout_late_notes`; D318 to D339, the ADRs and the session cards for a ruling on activation numbering; the commits behind the numbering lines. F3-main also noted another agent overwrote its scratchpad copy of `replay_schedule.cpp`; it re-extracted every file and rechecked its line numbers against `git show f70b623ac:<path>`.
- F3-branch: whether `early_move_refusal` really keeps a squeezed-out chord out of `pay_changes` (by reading only, no run); the branch's tests beyond a grep; SP-29's page text in full; rulings beyond `code-and-engine.md` line 12.
- F4-main: `sp_tools.py` lines 371-570 (`ch_sp_between` and the other row questions); `edge_probe.py`, `watch_window.py` and `engine.pressed_input_hit`; the session cards beyond a grep for the two window names.
- F5-branch: whether two chords can be timed from one end read; `kit_tools.py` `entries_for` past the lines its report names, and the kit agent's `retime_message` path; whether later groups keep their order once their aims all move to the floor (C28); the branch's C++ tests.
- F5-main (it wrote no file; the main session saved its hand-back as `reports/F5-main.md`): `kit_tools.py` 400-835 and 905-1752; `game_tools.py` 540-1225 and 1390-1953; `bot_run.py` beyond the cap; `kit.ts` beyond the play and press handlers; `stall_harness.py`, `edge_probe.py` and `overlay_logs.py`; the history of 150, 5 and 1 beyond ae03930c1; the 2026-11-08 player audit's ledger and exits, for earlier row ids on F5-main-02, -04, -05 and -11.

## Coverage check after T2

Every scout id appears in some report: W1 (F3-branch, agrees with the withdrawal); C01-C10, N1, N2 (F1-main, F1-branch); C11-C17 (F2-main, F2-branch); C18-C21 (F3-main, F3-branch); C22, C23 (F4-main); C24-C33, N3 (F5-main, F5-branch). No id is unmentioned.

## T3 end and T4 start

T3 ran five second-wave finders, one per family, each on the exact homes in `briefs/second-wave.md`. Finding stopped there by the plan's stop rule. The reports hold 101 candidate ids (counted by id per report file: F1-main 10, F1-branch 11, F1-wave2 9, F2-main 5, F2-branch 6, F2-wave2 6, F3-main 4, F3-branch 7, F3-wave2 4, F4-main 11, F4-wave2 5, F5-main 11, F5-branch 4, F5-wave2 8). T4 verifies them in 13 batches of about eight (`briefs/verify.md`), run four at a time. Homes the second wave still did not reach are in each wave-2 report's "Homes not reached" and go to the user in T7 as "not audited".

## Scope decisions during the audit

- Red or kick with a cymbal flag (F2-wave2-02's two rows where `lane_bit`, C++ `Pad` and Python `_KEY_FOR_PAD` differ). The user, 2026-11-26: "the lefty flip setting enabled red cymbals. not sure exactly how that works but it doesnt change scoring at all so we can leave it out of scope for now". Out of scope for this audit; not a question. The Clone Hero pages know `lefty_flip` only as a score-submission field, "not traced (a setting getter)" (`docs/clone-hero/06-scoring.md:422`); how it maps a red cymbal is not on any page.

## T4 end

Thirteen verifier reports, `reports/verify-V01.md` to `verify-V13.md`. Each report's own closing count, read from the file: V01 12, V02 13, V03 11, V04 12, V05 12, V06 18, V07 11, V08 18, V09 8, V10 21, V11 8, V12 18, V13 5, which is 167. The candidates are 101 (8 in each of V01 to V12, 5 in V13) and the side notes 66 (V01 4, V02 5, V03 3, V04 4, V05 4, V06 10, V07 3, V08 10, V10 13, V12 10). 101 + 66 = 167, so T4's acceptance holds. No candidate got "does not hold"; one side note did (F3-wave2 side note 2: `pb_files.cpp:70` numbers paths from 1). Rows touching a red or kick pad with a cymbal flag, and one launch-tool side note, were marked out of scope.

T5's rows are drafted by five Haiku writers, one per family, from the finder and verifier reports (`briefs/ledger.md`); they copy facts and pick no exit. The main session picks every exit.

## How T5 and T7 run now (the user, 2026-11-26)

The user, typed in chat after T4: "most will be questions? im not manually reviewing 100 questions. find a way to group it into less than 10 questions. then, for each of those 10, only bring me the highest priority items that would change a value a user would see. otherwise, proceed with your recommendation."

This replaces the plan's "a question is the default for every split" (The four exits, exit 2; T5; T7). From here:
- The ledger's rows are grouped into fewer than 10 groups by the question they answer.
- Each group goes to the user as one question, holding only its highest-priority rows whose fix would change a value someone sees: a Hydra screen or score, a schedule file's result, a refusal, or a compare tool's pass line.
- Every other row takes the main session's recommendation. In `exits.md` it gets a fifth exit, "decided by the main session under the user's 2026-11-26 words", with the recommendation and its reason in one sentence. The recommendation follows agent rule 15: where an engine owner answers the question, the tool calls it; where none does, the row goes to the fix plan's Owner map and is not invented here.
- A row whose recommendation would change a value someone sees is never put in that fifth exit; it goes in its group's question.

The user, after the grouping brief's four levels were described (screen, run outcome, message, none): "i only care about the top two. the wording of a message can go through as recommended". So only `screen` and `run outcome` rows can reach a question; `message` and `none` rows take the fifth exit.

## Main moved during T4

V07 noticed `forced_sp_points` in `src/core/backend_value.h` on main's tip, which neither pin has. `git log f70b623ac..main -- src tools` lists two merges after the pin: b4dccadcc (T2 of the squeeze same-pad plan: a squeeze-in pays the same-pad notes the game must hit before it, in `backend_value.h`, `scoring`, `replay.cpp`, `src/search`) and 50394cd42 (the song hold, in `bot_run.py`, `game_tools.py`, `kit_tools.py`). `git diff --stat f70b623ac main` is empty for `tools/replay_schedule.*`, `tools/replay.cpp`, `play_chart.py`, `press_schedule.ts`, `sp_tools.py`, `compare_scorestats.py` and `sp_compare.py`. So the tool's own lines are as verified, but the engine they are compared with has new pay code. T5 rechecks, against main's tip, every finding whose engine home is in `backend_value.h`, `scoring`, `replay.cpp` or `model.h` (mostly F1 and F3 pay rows) before it picks an exit, and the song-hold changes are launch-side and out of scope unless a finding names those lines.

## Open list

- How Clone Hero's lefty flip setting produces a red cymbal, and whether a pad table needs a row for it. Out of this audit by the user's words above; it would take a read of the game's lefty-flip handling.

## T7 answers

Three groups went to the user (questions.md). Q1 was first asked on a test chart; the user asked for a real one ("give me a real example on a real chart and ill decide"), and on the Hail The Sun 5000% schedule chose "Stop writing it (Recommended)". Q2: the user asked what the game's code says; IN-93 and IN-95 settle it, so the kit pick stays (exit 5). Q3: "Accept (Recommended)".

Next: T6 checks rows that close with no fix (exit 3, exit 4, and exit 5 rows marked `no change`, 96 in all). Rows going to a fix plan (call, carry out, owner map, fix doc) are reread by each fix plan's Owner map scout.

## T6 result

Eight checkers, 96 rows: 89 PASS, 6 FIX, 1 REOPEN, 0 GONE (reports/check-C01.md to check-C08.md). FIX rows L-F2-029, -030, -032, L-F3-017, -024 take the span end from Activation::window_end_tick by the one-end ruling; L-F4-036 builds its label from probe_songs.MARKER_GAP_MS. REOPEN L-F3-050 is wording only and takes the screen's base. L-F1-037 and -038 move from exit 3 to exit 5 no change (C02: the ruling names neither chord). Exit 3 quote grep: 'the 3ms rule is for whether a backend is included in the optimal score or uncounted' found at docs/agents/rulings/code-and-engine.md:12 13, the only exit 3 quote left (L-F3-015, -016).

## The compare tools' 50, 100 and 150 ms (the user, 2026-11-26)

Asked where 50, 100 and 150 come from, the user chose "Leave it as is" for a separate 100 ms question, then typed: "50 - this is fine", "100 - why are are we using an arbitrary number here? the end score matching is the criteria for success", "150 - why is this necessary? why do we need an arbitrary number here?"

- 50 (sp_tools.GAP_MS): kept.
- 100 (sp_compare.EVENT_WINDOW_MS) and 150 (LANDING_WINDOW_MS): the fix plan for family F4 takes the user's criterion. A run passes when its final score matches Hydra's (compare_scorestats / ch_compare). sp_compare's Star Power event lines stop being PASS or FAIL and stop deciding its exit code; they stay as lines that show where a run left the path. Their searches are bounded by chords (from a chord's press to the next chord's press) instead of a fixed ms window, and the landing chord is the latest chord pressed at or before the flag turns on, with no 150 ms cut-off. Rows: L-F4-009, L-F4-010 and the F4 rows that cite EVENT_WINDOW_MS or LANDING_WINDOW_MS.

## T9 owner maps and the pass rule

Five owner maps (owner-map-F1.md to F5.md), read at main f53a515472 and the branch a1f07c97. The F4 map found the user's 2026-11-26 words against D319 Q6 on what decides a pass; the user chose "Score, plus settings guard (Recommended)" (D354 item 6).

Questions with no owner, and what the main session does with each under the user's words in "How T5 and T7 run now":
- F3 O7, where Star Power starts for a press judged at a moved time: a float-exact edge no chart reaches; no change.
- F2 O9 (second half), whether the anchor's shift applies when the end as played is a squeezed-out chord: the fix keeps the shift as the branch does today and takes the end from window_end_tick; a chart that reaches a squeeze-out before D comes back to the user before merge.
- F2 O12, the order a player presses a chord's gems: SC-38 says the game's order is unread; no change.
- F2 O15 and F4 O21: reply wording; taken as recommended.
- F5 O2 (keys route judge delay) and O7b (closest same-pad presses): game facts nobody has measured; no change, open list.
- F4 O9, the last chord an activation pays: read from the carried-out paid_by (F4 O8); the line no longer decides a pass.
- F4 O14, the game's full meter of 30 times the resolution: the game fact's owner is SP-11 on page 05; the resolution is carried out from Song::tick_resolution.
- F3 O11 is superseded by F4 O6 (Path::chart_base_score).
- L-F1-007 has nothing left to fix once the branch's removal (Q3) lands. L-F4-009 and L-F4-010 join the F4 plan (the 100 and 150 ms words).

## J1: joining the three fix plans (2026-11-26)

Task J1 (session fe86bf66) joined the schedule, player and compare fix plans at ebc354cd59348991418285a3f3bb5f865c398cf6, whose `src` and `tools` match main 58811e1b9. Each settlement below names the words it rests on. None is a new ruling; each applies words already in this log or in D354.

Settled from the user's words, and taken out of the plans' stops:

- Player Question 2, a schedule file with no `speed_percent`: read as 100, as today; no change. `hydra_replay` took no song speed before commit 217ee2039 (2026-11-25), which added the key: a search of `tools/replay.cpp` and `tools/replay_schedule.cpp` at its parent for "speed" finds nothing. The six kept schedule files without the key (two folders deep under `hydra-data\ch-mcp-runs`: `2026-11-12\efl-prep`, `2026-11-12\pitch-dark-prep`, `2026-11-13\pitch-dark-ratios-prep`, `2026-11-21\sqt-t0-petal`, `2026-11-22\ls-m16-prep`, `2026-11-22\ls-p2-prep`) all date from before it. Words: "i care that runs are working". Limit of the check: it shows the tool had no speed input; it did not open each old file.
- Player stop F3-O2, path numbers: the refusal's text says "path 1" for the first path; the `path_index` argument and the file's `path_source.index` stay counted from 0. Words: D354 item 5, "run-tool text numbers activations and paths from 1". Built by PL2.
- Player stop F5-O24 / F2-O15, the "scored between presses" line: no change. Words: "the wording of a message can go through as recommended"; this log's line "F2 O15 and F4 O21: reply wording; taken as recommended". No engine value says which chord earned a rise, so there is nothing to print in its place.
- Schedule ST4 and compare S3: file fields stay counted from 0; only text counts from 1. Words: D354 item 5 says "text". The Python tools get one function for the number (player PL5), and PL5, PL2 and compare CF8 call it. PL5 no longer waits on a schedule-plan task, because none writes a new field.
- Compare S4: the schedule plan's R1 writes `bank_rise_ticks` into the path dump. The compare's full-meter note stays a clue it cannot fill, on the compare plan's open list. Words: D354 item 6, the clue lines "decide nothing".
- Schedule ST5, the squeeze-out refusal that cites "the user's answer to its question 5": the answer exists. Question 5 of `docs/superpowers/plans/2026-11-07-player-limits.md` (line 102) recommends side (a), the refusal as written. The card `docs/sessions/2026-11-08-d0a3868c.md` (line 33) records that the user chose "Yes, all recommended" to "Approve the plan with every recommended answer?" in the session that wrote that plan. So the refusal and its comment stay; L-F3-037 and -038 take no change. The F3 map searched the rulings and the cards for "late gem" and so missed the bulk answer.
- Compare S1, the flag-clear clue prints `deact_ms`, the deactivation node: the line stops calling that value "Hydra's end" (compare CF3), and the schedule plan's R1 writes `Activation::window_end_tick` into the path dump, where an `Activation` is in hand. The score JSON still does not carry the end as played, so the clue cannot print it yet; open list. Words: the one-end ruling, `docs/agents/rulings/code-and-engine.md:12`, "there should never be two different answers for where star power ends. ever."; D354 item 6, the line decides nothing; "the wording of a message can go through as recommended".

Decided with a recorded reason, because the item changes no value a user sees and no run's outcome:

- L-F4-022 and L-F4-033 (typed 171.4313, 96.2932 and 85 in `constants.py`, `frida_tools.py`, `trace_hits.py`): no task. The ledger shows no input where they differ from the engine's values, the window probe's 0.01 ms tolerance covers the typed cap and floor, and the 85 ms count line gives no verdict. Reading the engine's values needs a carry-out the F4 map has no row for. Open list.
- L-F2-003, -023, -024, -025 (the exact-back-edge case in the Python fallback test): they wait for the branch with F1-O9 and F1-O10, whose C++ half the schedule plan lists under "Waits for the branch". L-F3-011 and -012: no change; the copies agree and neither language can call the engine's edge.
- Player F5-O13 (a chord that is the read chord of two activations): no chart reaches it; no change until one does. Words: "give me a real example on a real chart and ill decide".

Rows placed that no plan held: L-F1-051, -052, -053, -058, -059 and L-F4-038 are task DOC1 of the schedule plan (pages 05 and 03). L-F4-023 and -030 are task CF11 of the compare plan (a pointer on D332).

One fix written twice: the player draft's PL2 step 3 and the compare draft's CF7 both changed the probe line to read `judged_ms`. CF7 keeps it and `edge_probe.py`.

What moved on main since f53a5154 that touches a task: both stop checks now count a stall only once the clock has moved (`live.StoppedCheck` only when built with `wait_for_move=True`; the scheduler always). The player plan's PL3 stall case was rewritten for it. The difference between the two forms is new and was not audited.

Still for the user, in the schedule plan's "For the user" section: the keys route's late later press (player Question 1), and schedule ST1, ST2 and ST3. No real chart was found for any of the four.

Added to the open list: the end as played in the score JSON (compare S1); L-F4-022 and -033; the three C++ screen sites that each count an activation's number (F3 O1), which no run-tool row needs merged.
