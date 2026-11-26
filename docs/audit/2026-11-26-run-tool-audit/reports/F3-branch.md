# F3, ref branch (a1f07c97): what each chord pays and how things are numbered

Task RTA-F3-branch, agent a5dd534994fa7c5ae, session 75aa6e2a. All claims "by reading"; nothing was run. Branch own change only (`git diff f70b623ac...a1f07c97 -- tools src`). Read: the diff of `tools/replay_schedule.h/.cpp`, `src/core/{squeeze_rating,timing}.*`, `tools/ch_probe/experiments/play_chart.py` (grep only for pay words), then in the engine `src/core/backend_value.h`, `src/core/replay.h/.cpp` (the pay loop, lines 95 to 215), `src/core/scoring.cpp/.h`, `src/core/model.h` (offset_from_sp_end, Activation), `src/app/path_view.*`, `src/app/preview_view.cpp:803`, and `tools/ch_mcp/sp_tools.py`. The user's ruling (code-and-engine.md line 12) was applied: no value below is called a second Star Power end.

The branch's own pay code is `judged_inside`, `SpSpan`, `pay_changes`, `PayChange` (replay_schedule.h ~ lines 369 to 400, replay_schedule.cpp 504 to 520), the `spans` built at replay_schedule.cpp 1241 to 1250, `changes_side` (1251) feeding `EarlyMoveFacts::phrase_changes_side` (1351), and the file's `overage` / `overage_points` (1529 to 1554).

## RTA-F3-branch-01 (K5, with a K1 part): `judged_inside` is a second place that answers "is this chord at or before the Star Power end"

Ref: branch.

Homes:
- Engine, the owner: `core::paid_by_sp_walk(offset_ms)` in `src/core/backend_value.h`, comment "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node), before any backend pricing happens." `return offset_ms <= 0.0`. Also `core::after_sp_end(chord_tick, end_tick)` (same header): "A chord exactly on the end is not [after it]". The replay loop (`src/core/replay.cpp` ~ 165 to 175) asks `after_sp_end` and `offset_from_sp_end(row.ms, w.deact_ms)` (`src/core/model.h:143`, "negative before it, positive after").
- Branch: `judged_inside` (replay_schedule.cpp:504) `judge_ms > span.start_ms && judge_ms <= span.end_ms`. Header comment: "after the activation's own press and no later than its end (SP-29: a hit in a frame whose clock equals the end is paid inside)". It does not call `paid_by_sp_walk` or `offset_from_sp_end`; it writes `<=` itself on `end_ms`.

Question each answers: the engine one, "does the Star Power walk pay a chord at this offset from the end"; the branch one, "is a press judged at this time inside this activation" (a different input: a moved judge time, not a chord's chart time, so the engine functions cannot be fed the moved time without building an offset first).

Table (end side; end_ms = `ms_of(deact) + final_shift[a]`, one end, no leeway):

| input | engine (`paid_by_sp_walk`, offset = time - end) | branch `judged_inside` |
|---|---|---|
| judge exactly on the end | offset 0, paid | `<=`, inside. Agrees |
| judge 0 to 3 ms after the end (inside the backend leeway) | `paid_by_sp_walk` false; `counted_without_squeeze` true for a backend row, so `backend_row_value` pays it and the chord is in `paid_by` | outside. Differs in value but not as an end: the leeway answers "is this backend row counted in Hydra's optimal score" (backend_value.h comment, D29), the branch answers "does the game pay it". The ruling covers this: not a split. See row 03 for what this does to `pay_changes` |
| judge before the end | paid | inside. Agrees |
| a chord that is the squeezed-out chord | `sqout_position` Exact pays `sqout_sp_points` (may be 0 or part) | not looked at, see row 02 |

Scout line W1 is covered by this candidate's "0 to 3 ms" row.

## RTA-F3-branch-02 (K1 and K2 on the squeezed-out chord): `pay_changes` prices a chord at the sum of its notes' `sp_points`, the engine prices it at `backend_row_value`

Ref: branch.

Homes:
- Engine owner: `core::backend_row_value` (backend_value.h): "The SP score this row adds on this path. `sp_points` is the row's full SP value, `sqout_sp_points` what is left when it is the squeezed-out chord." Returns 0 for `After`, 0 when not `counted_without_squeeze`, `sqout_sp_points` when `Exact`, else `sp_points`. `core::paid_by_sp` is "the one yes/no for inside SP". The chord-level SP value is `ChordScoreRow::sp` and `sqout_sp` (src/core/scoring.h:104); scoring.cpp:78 builds the chord's `sp` as the sum of its notes' `sp`.
- Branch: `pay_changes` (replay_schedule.cpp:506 to 520) sums `ReplayNote::sp_points` over `chord.notes` (509) and writes `value` or `-value`. Its header comment says it is "what core::backend_row_value pays a chord that is not the squeezed-out one". `ReplayChord` carries no chord-level `sp` value (only the paid `points.sp`, the notes' `sp_points`, and `paid_by`), so the branch rebuilds the sum.

Table, per chord crossing a span edge (planned vs judge side differ):

| chord kind | engine value on Hydra's path | branch `value` | note |
|---|---|---|---|
| ordinary chord (not squeezed-out) | `sp_points` if counted else 0 | sum of notes' `sp_points`, same number (scoring.cpp:78) | agrees |
| squeezed-out chord, `sqout_sp_points` == 0 | 0, so `paid_by` empty, `paid` false | into_sp reports the full sum | the gain is overstated by `sqout_sp_points` only if that is non-zero; at 0 it is exact |
| squeezed-out chord, `sqout_sp_points` > 0 (partly paid) | paid, `paid_by` has the window | moved inside: `now == paid`, no change written; moved out: `-value` = full sum, engine would lose only `sqout_sp_points` | split: `-value` vs engine's own loss |
| chord after the squeezed-out chord (`After`) | 0, `paid_by` empty | into_sp full sum | agrees with what the game pays if it is judged inside |

Reachability by reading: `early_move_refusal` (replay_schedule.cpp:486 to 500) refuses any press whose rule is not "plain" and any squeeze press, so the squeezed-out chord's own late press is probably never in `moved_to` (1369). That makes the squeezed-out rows a rule on paper, not one the file reaches today. I did not find a run that proves it either way.

## RTA-F3-branch-03 (K2 candidate, edges of `pay_changes`): the side it tests is the planned time's side, the "paid" test is Hydra's path's side, and the two are not required to agree

Ref: branch.

Homes: `pay_changes` (replay_schedule.cpp:511 to 517): `now = judged_inside(s, judge)`; skip when `now == judged_inside(s, planned)`; `paid` = any `chord.paid_by` entry with `act_tick == s.act_tick`; skip when `now == paid`. The planned side comes from `spans` with the shifted end; `paid_by` comes from `replay_path` windows with the stored (unshifted) deact node and the leeway (replay.cpp 165 to 175).

Header comment: "one for each span the move takes it across ... where the new side is not the one Hydra's path paid it on (ReplayChord::paid_by)".

Table (S = the span, the chord moved earlier; P = Hydra paid it under S):

| planned side | judge side | P | branch output | what the game does vs Hydra |
|---|---|---|---|---|
| outside | inside | no | into_sp, +value | game pays more than Hydra, reported |
| outside | inside | yes (leeway row 0 to 3 ms after end, or end shifted earlier) | nothing | game now pays it, Hydra already did; no extra |
| inside | outside | yes | out_of_sp, -value | reported |
| inside | outside | no (end shifted later than the stored end, chord paid outside by Hydra) | nothing | game and Hydra already agree |
| inside | inside | any | nothing (never tested against P) | a chord whose planned side differs from Hydra's paid side, moved within a side, adds no overage even when the unmoved chord already differs from Hydra. The file's "overage_points" is documented only as "how far the run's score may differ from Hydra's because of those moves", so this is by wording, but the number does not include the end-shift or leeway differences |

Activation start edge (the user asked for it by name): `start` = the activation chord's judged time if it has a press, else its chart time (replay_schedule.cpp:1245 to 1248); the test is strict `>`. The engine opens a window by tick, not time: `while (... row.tick >= wins[next_win].act_tick) open.push_back` (replay.cpp ~ 149), so the activation chord itself is paid by its own window (`add_act_edge(frontend_sp_points, ...)`, graph.cpp:390; `Activation::frontend_sp_points`, model.h:633). The branch calls that chord "outside" (`judge == start_ms`). `early_move_refusal` says `activates` ("an activation is on its chord") refuses the move of that chord, so `pay_changes` is not asked about it by the branch's own code. No engine twin for the start edge by time exists: the engine has none because it decides by tick. Another chord judged exactly at `start_ms` is outside in the branch; by tick the engine decides it by tick order. Mark: start edge has no engine twin as a time test (`none`; searched `src/core` for `act_tick`, `row.tick >=`, `activation_can_squeeze`, `offset_from_sp_end`).

## RTA-F3-branch-04 (K4/K5, no owner): "which activation does this chord's pay belong to" and the numbering of that activation

Ref: branch.

Homes:
- `pc.activation = s.activation` = `a`, the 0-based place in path order (replay_schedule.cpp:1249 `SpSpan{a, ...}`, 1540 `{"activation", pc.activation}`).
- Same file, same 0-based number: `one["index"] = a` (647; on main it is line 488), `act_number[act.timecode.ticks()] = a` (649), and the chord rows' `paid_by` entry `"activation"` (696).
- Engine and screens: `ActivationRowView::number` "1-based; the row's ##act<number> id" (src/app/path_view.h:165; path_view.cpp:292 `size() + 1`), preview box "Next: activation i+1 of N" (src/app/preview_view.cpp:803).
- Tool side: `tools/ch_mcp/sp_tools.py:543, 551` print "ready for activation {act.index}" where `act` is a `play_chart.Schedule` activation (the file's 0-based "index"), and `:568` prints "activation {act.number}" where `act` is `sp_compare`'s activation (`number: int  # 1-based, in the order the game made them`, sp_compare.py:265). Not changed by the branch.

Question: "what is this activation's number". The engine answers 1-based on screen. The file answers 0-based. The branch adds one more 0-based use ("activation" in each overage row) and no reader in tools or src reads it (see 05).

| input | file `"activation"` (branch overage and existing paid_by) | screen |
|---|---|---|
| first activation of the path | 0 | "Activation 1", "activation 1 of N" |
| nth | n-1 | n |

Scout line C20 is this, with the sp_tools part unchanged by the branch (the branch's diff does not touch `tools/ch_mcp`).

## RTA-F3-branch-05 (K6 candidate, a number written for nobody): `overage` and `overage_points` have no reader

Ref: branch.

Home: written at replay_schedule.cpp:1529 to 1554; header comment (replay_schedule.h ~ 419 to 423) says "'overage_points' is their sum, how far the run's score may differ from Hydra's because of those moves." Search for readers: `git grep -n -w "overage\|overage_points\|pay_changes\|judged_inside" a1f07c97 -- tools src docs/agents docs/clone-hero tests` gives only the writer, the header, and `tests/test_replay_schedule.cpp` (2912 and on, direct calls to `judged_inside` and `pay_changes`). Nothing under `tools/ch_mcp`, `tools/ch_probe` (py, ts, or the checked-in schedule JSON files, which hold no "overage"), `tools/replay.cpp`, or `src/`. docs/agents/clone-hero-mcp.md matched only on the word "coverage" in other text, not on the key. Not found in: `play_chart.py` branch diff, `compare_scorestats.py`, `sp_compare.py` (unchanged). So by reading, the key is written and not read; whether a compare tool should read it is not for me.

## RTA-F3-branch-06 (K2 candidate, a second side-of-end test inside the schedule): the pre-existing "paid inside before an end a lead moved earlier" rule and the branch's `spans` use different ends for the same chord

Ref: branch (the older rule is on main; the branch adds `spans` beside it).

Homes:
- Older: replay_schedule.cpp:1168 to 1190. Comment: "A chord paid inside, before an end a lead moved earlier, is judged by that end when its own time is after it: SP-29 would pay a hit at its own time without Star Power." Test `c.ms <= moved_end` where `moved_end = ms_of(*d) + final_shift[a]`, `final_shift[a] < 0`.
- Branch: `spans` end `ms_of(*d) + final_shift[a]` (1249), `judged_inside` `<= end_ms`.

Both use the same end and the same `<=`, so they agree today. They are two code sites for one question, neither calling `paid_by_sp_walk`. I list it only because it is a second copy; I found no input where they differ.

## RTA-F3-branch-07: the multiplier shown after a chord (scout candidate C21)

The branch adds nothing here. `git diff f70b623ac...a1f07c97 --stat -- tools/ch_mcp tools/ch_probe/experiments/sp_compare.py` is empty, and `tools/replay_schedule.cpp`'s diff holds no line with `multiplier`, `in_sp` or `multiplier_shown`. The engine owner is `ReplayChord::multiplier_shown`, set from `shown_multiplier(row.multiplier_after, row.in_sp)` (replay.cpp:189; timing.cpp:29), and the replay's `in_sp` is `paid_by_sp` summed over windows. Whether `sp_compare.py` `_expected_multipliers` (lines 647 to 649, `factor = sp_multiplier() if chord["in_sp"] else 1`) agrees is a main-ref question; it is not reached here (F3-main or F4 should take it).

## Scout lines

- W1 (withdrawn: `judged_inside` "has no 3 ms leeway"): my reading agrees with the withdrawal. `judged_inside` ends at `<= end_ms`, the same edge as `paid_by_sp_walk` (`offset <= 0`); the leeway is `counted_without_squeeze` and decides only whether a backend row is counted. The leeway does show up as a seam in RTA-F3-branch-01 and -03 (a chord paid by the engine only through the leeway is outside in `judged_inside`), which is a difference in what is asked (counted in Hydra's optimal score vs paid by the game), not a second end.
- C18 (`pay_changes` ignores squeezed-out pay and the start edge has no engine twin): found, RTA-F3-branch-02 (squeezed-out) and RTA-F3-branch-03 (start edge). The scout's line number `:506-520` is correct on the branch. One correction: by reading, the squeezed-out chord is probably not reachable here because `early_move_refusal` refuses squeeze presses (see 02).
- C19 (`overage` has no reader): found, RTA-F3-branch-05. Line numbers on the branch are 1529 to 1554, correct.
- C20 (activation index 0-based vs screen 1-based): found, RTA-F3-branch-04. The `index` line is 647 on the branch (488 on main); `sp_tools.py` lines unchanged by the branch.
- C21 (`sp_compare.py` multiplier check): not reached on this ref; the branch does not change that file (RTA-F3-branch-07).

## Side notes

- `ReplayChord` has no chord-level "full Star Power value" field; the branch (replay_schedule.cpp:509) and the older `sqout_late_notes` use at 1079 to 1085 both rebuild one from notes. `ChordScoreRow::sp` (scoring.h:104) is the engine's number. Not a candidate by itself, listed because 02 leans on it.
- The `pay_changes` header (replay_schedule.h) names `core::backend_row_value` as the price, but the code never calls it; it calls nothing in `backend_value.h`.
- `replay_schedule.cpp:1579` calls `replay_path(song, windows_for_path(path), settings.rules)` without `scores_only`, so `chord.notes` is filled; `pay_changes` would silently return value 0 on a `scores_only` replay (the loop at replay.cpp ~ 130 leaves `notes` empty then). Not reachable today, by reading.

## Homes not reached

- `tools/ch_probe/experiments/play_chart.py` branch changes were checked only for pay and numbering words (none), not read in full: F5's job.
- The branch's tests (`tests/test_replay_schedule.cpp` 2912 on) were read only as far as the grep shows (they call `pay_changes` directly); not graded.
- `docs/clone-hero/05-star-power.md` SP-29 text was not opened in full; the quoted SP-29 words are the branch's own header comment.
- Rulings other than code-and-engine.md line 12 and D-numbers D318 to D353 were not re-read for this family; no candidate here is claimed covered.
