# Verify V08 (task RTA-V08, agent a7e512f66b278e7d6, session 75aa6e2a)

Batch: F3-branch-06, -07; F3-wave2-01 to -04; F4-main-01, -02; plus the side notes of `reports/F3-wave2.md` (4) and `reports/F4-main.md` (6). Refs: main f70b623ac, branch a1f07c97. Every claim below is "by reading" (`git show` / `git grep` at those refs). Nothing was run. Out of scope per the user: launch tools and red/kick pads with a cymbal flag; no row here touched either. Line numbers are as I found them; where the finder's number was off by one or two I say so only when it matters.

## F3-branch-06 (branch a1f07c97): verdict HOLDS WITH CHANGES

Homes found, all read:
- The older rule: `tools/replay_schedule.cpp` lines 1169 to 1190 on the branch (the finder said 1168 to 1190). Comment: "A chord paid inside, before an end a lead moved earlier, is judged by that end when its own time is after it: SP-29 would pay a hit at its own time without Star Power." The test is `if (c.ms <= moved_end) continue;` with `moved_end = ms_of(*d) + final_shift[a]` and only when `final_shift[a] < 0`. The rule exists unchanged on main (rule name `inside_moved_end`, introduced in b60fd96dd); the branch diff does not touch it.
- The branch's own: `spans.push_back(SpSpan{a, act_tick, start, ms_of(*d) + final_shift[a]})` at 1249 and `judged_inside` at 504, `judge_ms > start_ms && judge_ms <= end_ms`.
- Neither calls `paid_by_sp_walk`, `after_sp_end` or `offset_from_sp_end`: `git grep` of those three names under `tools/` on the branch finds nothing.

Where they differ: no input. Same end (`ms_of(deact) + final_shift[a]`), same `<=`. A chord exactly on the end is inside in both (older rule `continue`s to plain, `judged_inside` is true).

What is overstated: the candidate is headed "K2". The finder's own text says it found no input where the two differ, so by the plan's kinds it is a second copy of one test (K1 or K5 shape), not a K2 split. Also the two sites do not answer quite the same question, by their own comments: the older one decides which time band a press is aimed at ("is judged by that end"); `SpSpan` is "Each activation as the presses play it: from its chord's press to its final end as its anchor's lead moved it", used to say which side of a span a move puts a chord on. They also read different times (the older rule reads the chart time `c.ms`; `spans` read planned and judged times) and the older rule only fires for an end moved earlier, while `spans` carry an end moved either way.

Splits: none found. Quote checks: none (no user words quoted). Open: nothing.

## F3-branch-07 (branch a1f07c97): verdict HOLDS WITH CHANGES

It is a "nothing here" note, not a finding. Verified: `git diff f70b623ac...a1f07c97 --stat -- tools/ch_mcp tools/ch_probe/experiments/sp_compare.py` is empty, and the diff of `tools/replay_schedule.cpp` and `.h` holds no line with `multiplier`, `in_sp` or `multiplier_shown`. Engine home confirmed: `replay.cpp:189` `row.multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)`; `timing.cpp:29` `in_sp ? combo_multiplier * kStarPowerMultiplier : combo_multiplier`; `sp_compare.py` `_expected_multipliers` returns `{multiplier * factor, multiplier_after * factor}` with `factor = sp_multiplier() if in_sp else 1` (lines 646 to 649).

Change: the candidate hands the real question to "F3-main or F4". That question is already written up as F4-main-06 and its split F4-main-06-a (the tool accepts `multiplier * factor` as well as `multiplier_after * factor`, where the engine keeps one shown value), which another batch verifies. So this id stands for no finding on the branch ref; the engine value `multiplier_shown` is not in the score JSON (`tools/replay.cpp` chord keys listed at 475 to 495 have no `multiplier_shown`), which is what leaves the tool its own multiply.

Splits: none on this ref. Quote checks: none. Open: none.

## F3-wave2-01 (main): verdict HOLDS WITH CHANGES (a home and a split were missed, and one claim is false)

Homes found and read:
- `tools/ch_mcp/game_tools.py:455 to 471` `path_index_refusal`; docstring quoted correctly ("...a schedule without one is refused, because its path is unknown (D318 item 4)"); the message "was made from path {index} of {file}, but path_index is {path_index}"; whole-number and bool refusals at 461 to 462.
- `tools/replay.cpp`: `path_source` written at 522 and 690 from `a.index`; `int index = 0` at 91 ("which entry of that file's "paths" array"); help text 132 to 133: "--index picks the entry of that file's "paths" array (default 0)"; `parse_index` refuses below 0; `windows_from_file` indexes `paths[index]`. So 0-based, confirmed.
- ADR 0031 line 52 "`record_paths` holds the record's kept paths, ranked from 1" and line 63 "ranks from 1": confirmed.
- `docs/agents/ui-testing.md:125` "path buttons `##path<i>` (0-based) ... activation rows `##act<i>` (1-based)": confirmed. `src/ui/paths_tab.cpp` `path_button` makes the id `##path%zu` and draws title, timing and detail; no "Path N" text: confirmed.
- D318 item 4 (fix-decisions.md line 1835 region): the user chose "All of it (Recommended)", side (a), which gives `ch_run_chart` a `path_index`. It says nothing on the base. Confirmed word for word as the finder describes it.

What the finder missed (found by reading): `src/pathbuilder/pb_files.cpp:70` reads the same `paths` array of the same hydra_replay dump file and builds `const std::string entry = "path " + std::to_string(i + 1) + " of " + file;`, which it puts into refusal text (`entry + ": " + e.what()` and "does not fit this chart"). So Path Builder names entry 0 of a dump file "path 1 of <file>", and the run tool's refusal names the same entry "path 0 of <file>". That contradicts the candidate's line "no screen text numbers a path" (the Path Builder's refusal is user-visible text that numbers a path, from 1) and its side note that the 0-based path word "has no other use in the repo text I read".

Splits, each its own line:
- Split A (the finder's): run-tool text "path 0" for a dump file's first entry against the store's rank 1 (ADR 0031). Only the base differs; the finder did not check whether a dump file's array is in rank order, and I did not either: open, needs a read of what `hydra_replay dump` writes (not a build).
- Split B (missed): `game_tools.py:469` "path {index} of {file}" (0-based) against `pb_files.cpp:70` "path {i+1} of {file}" (1-based), over the same file and the same array. This is a split about one question ("what number names this dump-file entry"), both in the repo's own error text.

Quote checks: the D318 line is correct. No other user words quoted. Open: Split A's rank order.

## F3-wave2-02 (main; first-wave id F3-main-01 Split A): verdict HOLDS

Homes found, each read:
- `tools/ch_mcp/sp_tools.py:543` and `:551`: `f"ready for activation {act.index}: ..."`; `:568` `f"  activation {act.number} at ..."`. `sp_compare.py:265` comment `number: int  # 1-based, in the order the game made them`. `play_chart.py:243` and `:382` show the schedule activation's `index` is the file's `act["index"]`, written by `tools/replay_schedule.cpp:488` `one["index"] = a` (0-based place in path order, comment line 477 "act tick -> place in path order").
- Commit 92647d321 (2026-11-11) added the "ready for activation" text (`git log -S` finds it; subject "F6: the Star Power watch's ready test reads the game's own half...").
- `docs/agents/rulings/clone-hero.md` line 59 sits under `## Confirmed` (that heading is line 7, `## Unconfirmed` is line 68). It reads "2026-11-11 chose "Keep it (Recommended)" to "F6 ... Example: "ready for activation 2: Hydra ready at 120,450 ms ..."...". Word for word as the finder describes; it covers keeping that line and that search window. It does not say whether "2" is the second activation or file index 2: the finder is right.
- `docs/plans/2026-11-25-squeeze-same-pad-order.md` lines 21 to 23 ("Hydra's screen counts activations from 1 (row P39). The `hydra_replay` files count from 0 ... A file's number is always written "file index N"."): confirmed, and it is a plan, not a ruling. Its table row at line 400 ("Every activation number is the screen's...") exists.
- The session card `docs/sessions/2026-11-26-75aa6e2a.md` exists and lists "activation numbering" as a topic only (line 8).

Table rows hold: first activation prints 0 on the `ready for activation` line and 1 on the `activation N at` line; a chord missing from the schedule prints `ready for activation {act.index}: ...; its chord ... is not in the schedule`. I grepped `docs/agents/rulings` for "activation N", "from 1", "0-based", "1-based" and found only clone-hero.md:59 as a numbered line; no ruling sets a base.

Splits: the same tool file prints one activation as 0 on one line and as 1 on the next (sp_tools.py 543/551 against 568); and the plan's rule (screen's number everywhere, file number as "file index N") against both lines. One more place prints the 0-based number as plain "activation N": `tools/ch_probe/experiments/play_chart.py:323` and `:325` ("squeeze {k} of activation {act['index']}", "chord ... (activation {act['index']}, ..."). The finder's "four main files print no activation number" is correct for the four it named; play_chart.py was not one of them, so this is an extra home, not a contradiction.

Quote checks: done above. Open: none.

## F3-wave2-03 (main; first-wave id F3-main-04): verdict HOLDS

Homes found, read at main:
- Engine, which gems are late: `src/core/scoring.cpp:27 to 41`: `sqout_pays_outside(place, rule)` is `place == 0 || rule == WholeChord`; `sqout_late_notes` collects the places of `chord.note_list(true)`; comment "The squeeze-out rule's one body ..." quoted correctly. `src/core/rules.h:15 to 22` enum comment quoted correctly ("FirstNote -- only the first note in base-sorted order (the default). WholeChord -- every note in the chord.").
- Engine, each note's multiplier: `category_scores` increments `combo` per note and calls `to_multiplier(combo)`, so multipliers do not fall from place 0 up; `replay.cpp:143` `note.multiplier = own.multiplier`; chord rows hold `multiplier` and `multiplier_after` (`replay.cpp:126` and `scoring.cpp` step). `model.cpp:386 to 388` "Every chord of any size whose notes straddle a multiplier step" (the finder cited 385).
- Tool: `tools/replay_schedule.cpp:292 to 312` `squeeze_out_inside_groups`: `inside` = places not late; `if (inside.empty()) return {}` (WholeChord, or a one-note chord); `lowest_late` is the minimum over late; `highest` the maximum over inside; refuses when `highest > lowest_late`; the refusal text holds "Hydra assumes an order no press gives, since the late gem goes last". `mults[i]` filled at 513 to 514 from `note.multiplier` (the finder's 513-514 is right). Called at 934 with `late_gems` from `sqout_late_notes(..., rules.sqout_rule)` at 918; `late_left_out` refusal at 923 to 931, before the multiplier test. All of the table's rows follow from this code.

The claim "under the default rule the refusal is the same test as the sent gems straddling a multiplier step" holds: with FirstNote, late is place 0 and the refusal fires exactly when a sent inside gem has a higher multiplier than place 0. For a declined chord the tool tests only the sent gems, so it can differ from the whole-chord `multiplier` vs `multiplier_after`: the finder's row 6 is right.

Split (the finder's own, restated): "does this squeezed-out chord pay its late gem lower than an inside gem" is answered in the tool by recomputing from per-note multipliers, where the engine owns "the chord straddles a step" (`MultSqueeze::applies`, `crosses_multiplier_step`). Not a second Star Power end; it is a multiplier question.

One thing the finder did not note: the tool's own comment above the function (lines 284 to 291) names a source for the "order no press gives" claim: "Design point 5 of docs/superpowers/plans/2026-11-07-player-limits.md and the user's answer to its question 5 say why that is Hydra's question, not the player's." That plan file exists. I did not open it or find the user's answer to its question 5, so whether the user ruled on the order assumption is open: needs a read of that plan's question 5 and its answer. The finder's own "I did not check whether the game orders by press" stands as open (a Clone Hero fact, not settled by reading Hydra's code).

Quote checks: the refusal text and the comments are quoted correctly. Open: the player-limits plan's question 5; the game's press order.

## F3-wave2-04 (branch a1f07c97; first-wave id F3-branch-02): verdict HOLDS WITH CHANGES (the reading holds; one part is unproven and is marked so)

Homes read:
- `pay_changes` has one non-test caller, the loop over `moved_to` at `tools/replay_schedule.cpp:1533 to 1536`; tests call it directly (`tests/test_replay_schedule.cpp` 2919 to 2956). `git grep -w "pay_changes|PayChange|moved_to" a1f07c97 -- tools src tests` finds nothing else except an unrelated `moved_to` in `src/parse/note_shuffle.cpp:26` and a note text in `tests/single_owner/rules/parse/concept-F8.json`.
- `moved_to` is written at one place (1369), at the end of `move_in_order`. `facts_of` (1256 to 1271) sets `f.rule` to the first non-"plain" rule among the chord's presses, and `pressed` false when the chord has no press or is in `refused`. `early_move_refusal` (486 to 502) refuses `!pressed`, "anchor", "needs_no_timing" or any rule starting "squeeze", "sp_end", "inside_moved_end", any other non-plain rule, `activates`, `end_read`, `on_end`, `moves_end` and `phrase_changes_side`. The press builder (1036 to ~1130) gives a chord in `squeeze_at` one of: refused (lead and squeeze, no split, etc.), "needs_no_timing", "squeeze_out_inside" or "squeeze_out_late". `Activation::squeeze_chord_tick` returns `sqout_tick` for a SqOut (model.cpp ~819 to 821), and `sqout_tick` is stamped only together with a SqOut entry (`set_sqout`, model.h ~800 to 806), so a squeezed-out chord is always registered in `squeeze_at` (the only gap, `q["chord"]` null at 755, means no chord tick exists at all). So by reading a squeezed-out chord never reaches `pay_changes`. Confirmed.
- The "chord after the squeezed-out chord" rows: `backend_value.h` `sqout_position` gives `After`; `paid_by_sp` is `backend_row_value(...) > 0` and `After` returns 0, so `paid_by` is empty; `ReplayNote::sp_points = own.sp` is the full share (`replay.cpp:142`); `pay_changes` sums those (509) and writes `into_sp` with the full sum when the move puts the chord inside a span and `paid` is false. Confirmed by reading.

What is overstated or unproven: the candidate says the first wave "did not separate" an After chord that reaches `pay_changes`. That chord can reach the function only if its judge time can be at or before `ms_of(deact) + final_shift`, and the finder itself found no input that proves or rules this out. I could not settle it either: an After chord lies later in tick than the squeezed-out chord, which is past the end, so a move would have to carry it earlier than the end while it stays after the squeezed-out chord in chart order. That is open: needs a real chart and a run of `hydra_replay schedule` (not a build). So the "After" row is a rule on paper, not a reached row, the same as the squeezed-out rows.

Split (inherits F3-branch-02's): for a squeezed-out chord with `sqout_sp_points` > 0 the branch's `-value` is the full sum and the engine's own loss is only `sqout_sp_points`. Not reached by reading (above).

Quote checks: none. Open: reachability of the After row.

## F4-main-01 (main): verdict HOLDS WITH CHANGES (one claim is false)

Homes found, read:
- `tools/ch_mcp/compare_scorestats.py:67 to 81` `hydra_counts`: `gems = sum(len(c["notes"]) ...)`, `sp_phrase_ends = sum(1 for c in chords if c["is_sp_phrase_end"])`, accent and ghost via `Counter(n["dynamic"] ...)`, `activations = len(score["activations"])`. Confirmed.
- Engine: `Song::note_count()` (`song.cpp:92 to 96`, comment in `song.h`: "...every chord's Chord::count(), added up. The one answer to the chart's note total.") and `Song::sp_phrase_count()` (`song.cpp:83`, counts `ts.flag_sp`). The score JSON row `is_sp_phrase_end` is `ts.flag_sp` (`replay.cpp:124`). The score JSON (`tools/replay.cpp` 458 to 520) has chord, activation, final, section and warning keys; no `note_count` or `sp_phrase_count`; it does write `chartmode` and `speed_percent` (line 511 to 512). All confirmed. `Chord::count()` and the replay's notes list agree (replay.cpp:128 throws if they differ).
- Table rows (0-note chord, two phrase ends on a chord, etc.) hold.

False claim: "Accent and ghost counts: no engine function found that counts them; I searched src/core". There is one, in `src/app`: `count_dynamics(const Song&)` in `src/app/dynamics_breakdown.cpp:163`, filling `DynamicsCounts` (`ghost`, `accent`, `normal`, with `dynamic()` described as "the one place ..." in `dynamics_breakdown.h`), and `song.h`'s own `note_count()` comment says "the Dynamics tab's Totals are pinned against it by test". So the question "how many ghost gems and accent gems does the chart have" has an owner in `src/app`. Whether it reads the same chart reading as the score JSON is open (it counts at a fixed bass-2x parse, `analysis_parse_counts_dynamics`, and the finder's search missed it because of the folder), but the "none found" line is wrong. The tool counts the JSON's `dynamic` words itself.

Split F4-main-01-a (the finder's, confirmed): the settings check `_check_settings` (cs.py 99 to 117) compares the game's `playback_speed` against the run's request, never against the JSON's `speed_percent`, and `compare_scorestats.py` never mentions `chartmode` or `speed_percent` (I grepped the file: no hit). So "was Hydra's score worked out for the speed and difficulty the game played" is answered nowhere in the tool.

Quote checks: none in the candidate itself. Open: none beyond the above.

## F4-main-02 (main): verdict HOLDS

Homes read: `compare_scorestats.py:135 to 186`: `total_notes == gems`, `notes_hit == gems`, `sp_phrases_total == phrase ends`, `sp_phrases_earned == phrase ends`, settings, `score == final.total`, accent and ghost counts equal, `sp_activations == len(activations)`; `base_score` is "reported only" (lines 181 to 184) and not in the return. Header comment (lines 7 to 27) names each line's source: confirmed.

Quote check: D319 Q6 (fix-decisions.md line 1839) and Q7 (line 1840) are quoted word for word, including "Source facts (Recommended)" and "Judge vs Hydra (Recommended)", and side (a) in each. What they cover: Q6 covers "notes_hit, sp_phrases_earned and score equal Hydra's"; Q7 covers "`total_notes` against the gem count only". The extra lines (accent and ghost counts, `sp_phrases_total`, `sp_activations`) are named in neither Q6 nor Q7: the finder is right. Q6 also says "every chord passes", which is not in this file (it lives in `score_compare`; see F4-main-09, another batch).

Table rows hold: empty `players` or a bad index raises `ValueError` (127 to 129); `game_tools.ch_compare` catches `OSError, ValueError, KeyError, TypeError` and returns "compare failed: ..." with no final "pass"/"fail" line (the `lines.append("pass" if ok else "fail")` runs only on the success path); `main` has no try, so the command line shows a traceback; `modifiers` compared as `tuple == tuple`, order-sensitive; `checksum` is `str == str`, case-sensitive; a score off by 1 fails.

Split F4-main-02-a (the finder's): `final.total` against `cum_onscreen_total`. I checked the engine: `replay.cpp:217` `row.cum_onscreen_total = cum.total() - solo_pending`, `solo_pending` is 0 on a solo's last chord, and `out.final = cum` at 222, so the last chord's value and `final.total` agree whenever each solo ends inside the chart (the engine throws if a solo chord lies in no section). By reading, no difference at the song's end; the two are listed as one engine value kept two ways, not as differing answers.

Open: none.

## Side notes, reports/F3-wave2.md (4)

1. "`docs/agents/rulings/clone-hero.md:59` is the only ruling on a numbered line the tool prints, and its example text does not fix a base..." HOLDS. I grepped `docs/agents/rulings` for "activation N", "from 1", "0-based", "1-based": only this line is a numbered tool line; the other hits are unrelated. The example text "ready for activation 2" has no base.
2. "`game_tools.py:455-471`'s message ... use the same 0-based number as the user would type for `--index`; the user-facing word "path" with a 0 base has no other use in the repo text I read." DOES NOT HOLD as written. The first half holds (`--index` is 0-based and the refusal prints it). The second half is a "no other use" claim of the kind that needs the wider search: `src/pathbuilder/pb_files.cpp:70` builds "path {i+1} of {file}" over the same array (see F3-wave2-01, Split B), a 1-based use of the same word for the same entries. The 0-based use is the one that is alone, not the one without a rival.
3. "`ReplayChord` still carries no chord-level Star Power value; `pay_changes` sums notes' `sp_points` and `ChordScoreRow::sp` is the engine's number ... same number by scoring.cpp:78/:70". HOLDS. `ChordScoreRow::sp` is at `scoring.h:104 to 108` (and `sqout_sp`); `scoring.cpp` per note has `sp = (kStarPowerMultiplier - 1) * value.paid` and `out.sp += sp`, so the chord's number is the sum of the notes' `sp`; `ReplayNote::sp_points = own.sp` (`replay.cpp:142`). The finder's line numbers differ slightly (the sum is at about lines 70 and 78 of the file I read, as it said).
4. "`scoring.cpp:73` and `scoring.h:57-58` say `sqout_rule` decides which notes' doubling `sqout_reduction` takes; the schedule's late set and the engine's price both go through `sqout_pays_outside`, so the two cannot differ on the set." HOLDS. `scoring.h` 57 to 58 reads "sqout_rule decides which notes' SP doubling sqout_reduction takes: the notes sqout_pays_outside names"; `scoring.cpp` computes `loses_sp = sqout_pays_outside(i, sqout_rule)` per note and `sqout_late_notes` calls the same function; the tool calls `sqout_late_notes` (`replay_schedule.cpp:918`).

## Side notes, reports/F4-main.md (6)

1. "`compare_scorestats.main` does not catch the `ValueError` for a bad player index; `main`'s run settings are built only when `--checksum`, `--speed` and `--no-fail` are all given (line 202); `--modifier` alone does not count, and `ch_compare` requires all four arguments or none." HOLDS. `main` has no try around `compare`; `run` is built only under that three-way `is not None` test (modifiers default to an empty list); `ch_compare` refuses unless all four of checksum, playback_speed, no_fail, modifiers are given or none (`missing` list, `0 < len(missing) < len(given)`). The two entry points differ on three-of-four.
2. "`ch_compare` prints a final "pass" or "fail" line; on `OSError`, `ValueError`, `KeyError` or `TypeError` it prints "compare failed: ..." with no final verdict line." HOLDS (code at `game_tools.py:1096 to 1123` read; the exception branch returns before the verdict append). The wording remark about a reader scanning for "fail" is true of the text.
3. "`sp_compare.sp_multiplier` reads `kStarPowerMultiplier` out of src/core/timing.h by regex ... the header read raises if the line moves, so it is not a copy of the number." HOLDS. `header_int` (sp_compare.py ~152 to 167) raises `ValueError` unless the regex finds exactly one `inline constexpr int` line; `sp_multiplier()` is `functools.cache`d and reads `src/core/timing.h`. The engine function that applies it is `shown_multiplier` (timing.cpp:29). It is a second path to one value, as the finder says.
4. "`sp_compare._points_landed_row` (652-661) uses `engine.pressed_input_hit` ... after D332 ... which says "it stays for `watch_window.py`"." HOLDS. `sp_compare.py:661` `if pressed_input_hit(before, rows[k]["score"])` (import at line 73 from `tools.ch_probe.engine`); D332 is at fix-decisions.md line 1898 and contains "stays for `watch_window.py`". The finder says it did not ask what the function answers beyond its name; neither did I, so what `pressed_input_hit` decides is open.
5. "`sp_compare._check_phrase_rises` (line 387) indexes `reach[chord["index"]]` directly ... `KeyError`, which `ch_sp_compare` catches into "compare failed: KeyError" (sp_tools.py:367)." HOLDS. Line 387 `presses = reach[chord["index"]]` confirmed; `ch_sp_compare`'s compare call sits in `except (OSError, ValueError, KeyError, TypeError)` returning `f"compare failed: {type(e).__name__}: {e}"`.
6. "`sp_compare.compare` raises on `resolution is None` (758-760); `sp_compare.main` makes `--resolution` required." HOLDS. Lines 756 and 759 read "Raises ValueError with no resolution" and `raise ValueError("no chart resolution given; sp_max is checked against ..."`; `main` passes `type=int, required=True` for the resolution flag (around 815 to 819).

## Count

Verdicts: 18 = 8 candidates (F3-branch-06, -07; F3-wave2-01, -02, -03, -04; F4-main-01, -02) + 4 side notes of F3-wave2 + 6 side notes of F4-main.

Tally. Candidates: holds 3 (F3-wave2-02, F3-wave2-03, F4-main-02); holds with changes 5 (F3-branch-06, F3-branch-07, F3-wave2-01, F3-wave2-04, F4-main-01); does not hold 0. Side notes: holds 9 (F3-wave2 #1, #3, #4; F4-main #1 to #6); does not hold 1 (F3-wave2 #2).
