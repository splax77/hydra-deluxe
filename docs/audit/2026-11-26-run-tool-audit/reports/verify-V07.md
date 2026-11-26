# Verify V07 (task RTA-V07, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, agent ac9c653bdd034c03e)

Batch V07: F3-main-02, F3-main-03, F3-main-04, F3-branch-01 to F3-branch-05, and the three side notes from F3-branch. Refs: main f70b623ac, branch a1f07c97. Every line number below comes from `git show <ref>:<path>` or `git grep <ref>`, not from the working tree (one early read of a doc through the Grep tool hit the working tree; I redid it at the pinned refs and the text matches). Every claim is "by reading" unless it says "open". I ran nothing.

Short version. Eight candidates and three side notes, eleven verdicts: 5 hold, 6 hold with changes, 0 do not hold. No candidate is false. The changes are mostly table rows that do not match the code (F3-main-02 first and last chord, F3-main-03 at +1 ms, F3-branch-02 at zero squeezed-out points), one overstated "cannot be fed" claim (F3-branch-01), and one search that missed a doc (F3-branch-05). No candidate contradicts the 2026-10-29 ruling: the 3 ms leeway is never a Star Power end in any of them (checked below).

The user's ruling, found word for word: `docs/agents/rulings/code-and-engine.md` line 12 at f70b623ac, "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted. it's an arbitrary number chosen by dragondelgar and i am fine with keeping it so our scores use the same methodology as delgar's hydra" (session 61cee421). It covers: one end point everywhere, and the 3 ms leeway is only the counted/uncounted test of a backend row. It says nothing about activation numbering, the multiplier check, same-pad order, or overage.

---

## F3-main-02: the multiplier check redoes the doubling the engine stores (ref main)

Verdict: **holds with changes.**

Homes found (all read):
- Engine: `src/core/replay.h:200-203` (comment: "multiplier_after, doubled when in_sp (shown_multiplier): doubled only when Star Power paid this chord something. It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends."), `src/core/replay.cpp:189` `row.multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)`, `src/core/timing.cpp:29-30` (`in_sp ? combo_multiplier * kStarPowerMultiplier : combo_multiplier`), `src/core/timing.h:56` (`kStarPowerMultiplier = 2`) and `:62-63` (comment "The multiplier the game's disc shows for a chord ... times kStarPowerMultiplier when Star Power pays the chord"). The Preview reads it: `src/app/preview_view.cpp:250`, `preview_view.h:231`.
- Tool: `tools/ch_probe/experiments/sp_compare.py` `header_int` :152, `sp_multiplier()` :170-175, `_expected_multipliers` :647-649, the loop :697-699, `want` at :707, and `base * sp_multiplier()` at :520, :528, :561. All line numbers hold.
- Carry out: `tools/replay.cpp:478-495` writes `multiplier`, `multiplier_after` and `in_sp` per chord and not `multiplier_shown`. `git grep multiplier_shown f70b623ac` finds it only in `src/` and `tests/` (checked `tools/`, `src/`, `tests/`; none in any Python or TypeScript file). So the engine works the value out, keeps it in `ReplayChord`, and the score JSON the tool reads leaves it out. Mark: carry out. Confirmed.

Input where they differ: a chord that is in Star Power with combo multiplier m before and m' after. Engine `multiplier_shown` is 2m'. The tool accepts {2m, 2m'} for that chord plus the same pair for the chord before and the chord after. Where it agrees: the tool's `multiplier_after * factor` is exactly the engine's `multiplier_shown` formula (same `in_sp`, same constant). So the copy of the arithmetic is real at :649 and :707.

What is wrong or overstated in the candidate:
- Split B ("the doubling is done twice ... :520, :528, :561, :649, :707") lumps two different jobs. Lines :520, :528 and :561 take a game reading (`sp_mult_u32` of the game's own row) and check that it doubled or halved at the activation start or end. They answer "did the game's multiplier double when the game turned Star Power on", not "what does Hydra's disc show after this chord". Only :649 and :707 copy the engine's per-chord rule.
- Table rows "First chord of the song | {m, m'} only" and "Last chord" are not what the loop does. `_expected_multipliers` for one chord does return {m, m'}-style pairs, but the check at :696-699 unions chords i-1, i and i+1 (skipping out of range). First chord: chord 0 and chord 1 sets. Last chord: chord i-1 and i sets. The `0 <= n` test at :698 only drops the missing neighbour. The "Chord not in SP" row is right for the per-chord function and wrong as the accepted set.
- Split A (up to six values where the engine has one) holds, with duplicates collapsing in the set.
- "Lag" tolerance: the tool's own words at :664-673 hold ("One chord of lag either way is allowed, because a 4 ms poll can land on either side of a credit"). The engine's own comment (replay.h:201-203) says its figure is not a claim about the game's disc. So the two answer different questions: the engine's field is Hydra's stated disc value; the tool tests whether the game's real disc is within one chord of Hydra's. That is a code-comment fact, not a verdict on whether a split exists.

Splits, each its own line:
- Split 1 (by reading): `kStarPowerMultiplier` is applied in C++ at `timing.cpp:30` and again in Python at `sp_compare.py:649` and `:707`, for the same question "what is this chord's shown multiplier".
- Split 2 (by reading): the engine keeps one value per chord (`multiplier_shown`); the tool accepts a set of up to six per chord (:696-699).
- Not a split: :520, :528, :561 (different question, see above).

Quote checks: the finder quotes code comments only (replay.h, sp_compare.py:664-673); both are word for word. It quotes no user words. It says "D319 is F4's"; not checked here.
Open: whether the game's disc is really `multiplier_after * 2` on a chord hit just after SP ends needs a live Clone Hero run (the engine's own comment says it is not claimed).

---

## F3-main-03: which side of the Star Power end a chord is paid on (ref main)

Verdict: **holds with changes.** One row of the table is wrong for the engine's stored answer, and one wording is loose. The central claim (several homes each state the edge for themselves, and they agree at the edge today) holds.

Homes found (all read):
- Engine: `src/core/backend_value.h` `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0` (comment: "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node), before any backend pricing happens"); `after_sp_end` is `chord_tick > end_tick`; `counted_without_squeeze` is `paid_by_sp_walk(offset) || offset < leeway` (strict, D29); `paid_by_sp` is `backend_row_value(...) > 0` ("The one yes/no for 'inside SP'"). The replay asks it per window at `src/core/replay.cpp:171-181` and stores `paid_by` (:181) and `in_sp` (:188).
- C++ schedule: `tools/replay_schedule.cpp:132-139` (`end_band`, `late_gem_band`), `:996`, and the older rule at `:1002-1022` (comment "SP-29 would pay a hit at its own time without Star Power", test `c.ms <= moved_end` at :1015). All hold.
- Python: `tools/ch_probe/experiments/play_chart.py:591-607` `moved_band` and its helper `end_band` (:395-397) and `_ending_at` (:576-588): the player rebuilds bands with the same edge rule (min with the window back edge for an end band; strict lower edge for a late gem's band). Holds.
- TS: `tools/ch_mcp/agent/press_schedule.ts:56-57` ("to_ms is inside, from_ms is inside unless from_strict") and `:299-304` `beforeBand` / `inBand`. Holds.
- Compare tool: `sp_compare.py:571-596`. Hydra's last chord is tick-bounded (`want["act_tick"] <= c["tick"] <= want["deact_tick"]`, :579) and uses the engine's `in_sp`. The game's is `reach[...].earliest_ms <= end_ms` (:590). Quote at :573-576 holds ("D319 item 2").
- `ends_sp`: written at `tools/replay_schedule.cpp:547` from `sp_ends` (:484, :493 from `window_end_tick()`), read into `play_chart.py:237` and `:381` only. Across `tools/` and `src/` at main the word appears only in play_chart.py, replay_schedule.cpp, the checked-in schedule JSON files and `tools/ch_probe/tests/test_play_chart.py`. No other reader.

Table, recomputed:

| Input (chord ms minus end ms) | Engine `paid_by_sp_walk` | Engine `in_sp` / `paid_by` (what the replay stores) | C++ bands, TS, Python | Compare tool game side |
|---|---|---|---|---|
| -1 ms | paid | paid | inside | counted |
| 0 ms exactly | paid | paid | inside (to_ms inclusive; late band strict, so not late) | counted |
| +1 ms | not paid | **paid** (inside the 3 ms leeway, if the chord has SP points) | outside | not counted |
| +3 ms exactly | not paid | not paid (leeway is strict, `offset < 3`) | outside | not counted |
| No deactivation tick | no window end | n/a | `final_link` null, chord plain (:995, :1016-1017, :1023) | "Hydra pays no chord inside" fails (:581) |

The finder's table has only the `paid_by_sp_walk` column, so its row "d = +1 | not paid" is true of that function and not of the engine's stored answer. The replay's `in_sp` is `paid_by_sp`, which includes the leeway. This is the leeway question (is a backend row counted), not a second end: `backend_value.h` says so in its own comments and D29, and the compare tool escapes it because its Hydra side is cut at `deact_tick` by tick (:579), so a leeway chord past the end tick is never in its list. So under the ruling it is not a split; the row just needed the second column.

Wording to fix: "`end_band` ends at the end inclusive (`from_strict = false`)". In `replay_schedule.cpp` `from_strict` is the front edge's flag; the end is `to_ms`, always inclusive. `late_gem_band` is the one whose front edge is the end, with `from_strict = true`. The behaviour the finder describes is right.

Splits, each its own line (all "same edge, stated separately", none a different answer today):
- Split 1: the engine (`paid_by_sp_walk`, `after_sp_end`) and the schedule's `end_band` / `late_gem_band` each write the end edge for themselves; the schedule never calls `core::paid_by_sp_walk`, `after_sp_end` or `offset_from_sp_end` (searched `tools/replay_schedule.cpp`, `.h` and `tools/replay.cpp` at main and at the branch: no hit except one comment in the branch's header).
- Split 2: `play_chart.py` `moved_band` / `end_band` / `_ending_at` copy those edges again.
- Split 3: `press_schedule.ts` `beforeBand` / `inBand` state them a fourth time.
- Split 4: `sp_compare._check_end_chord` decides "inside" for the game by `earliest_ms <= end_ms`, the first press, not the judge time.
No input found where any of these differ at -1, 0, +1 (outside leeway) or +3.

K5 check (3 ms): the leeway is not a second end here; both the engine and the finder agree. K2 check (what each answers): each home answers "is a press judged at this time paid inside this end"; the compare tool's game side answers "did the game press it by the end", which the finder rightly leaves open.

Quote checks: the ruling is in the file word for word (above). "SP-29" in `replay_schedule.cpp:1003` and `play_chart.py:594-595` are the code's own words. SP-29 on `docs/clone-hero/05-star-power.md` (both refs, line 311) says a hit is judged with Star Power on "only when the frame clock equals the end exactly", which matches the "own frame is inside" edge. Its Hydra line (315) says Hydra "pays a note by its chart time against one end (`paid_by_sp_walk`...)".
Open: whether the game uses the first press or the judge time is a Clone Hero fact needing a live run.

---

## F3-main-04: pay of a squeezed-out chord's late gem (ref main)

Verdict: **holds** as a description. It is a note that the schedule reads the engine's multipliers and refuses; it claims no disagreement.

Homes found: `tools/replay_schedule.cpp:264-282` `press_groups` (comment at :260-263 quotes "_order_groups ... moved"); `:284-312` `squeeze_out_inside_groups` (refusal text :305-308; `highest > lowest_late` at :304); the call at :913-938 with `sqout_late_notes(...)` at :917-918 (engine owner `src/core/scoring.cpp:34`, `scoring.h:71`); `ReplayNote::multiplier` in `replay.h` (comment "The combo multiplier this note was paid at ... Notes of one chord can differ"). All hold.

Table rows recomputed against :296-311: late x2 with inside x2: no refusal, inside group plus separate late press (holds). Late x1 with inside x2: refusal (holds). Late equal to inside highest: no refusal (`>` not `>=`; holds). Empty `late`: `press_groups` over all gems (holds; `inside` equals all places then). Empty `inside`: returns an empty vector (:298), so only the late press is made (holds, see :942 `if (!inside->empty())`).

The finder left open whether the Python copy ("`_order_groups`", "`_squeeze_out_inside_groups`" in play_chart.py) still exists. Answer by reading: it does not. `play_chart.py` at main has neither name (searched the whole file), and `git grep` over `tools/` and `src/` at main finds the two helpers only in `replay_schedule.cpp`/`.h`. So the pay-order rule has one home in code on main.

Splits: none found. The "lower multiplier first" order is written in one place on main (`press_groups`); the TS player takes the order from the file.

Owner note: I found no function in `src/core`, `src/app`, `src/ui` or `tools` that answers "in what order must a chord's gems be pressed so each pays at its right multiplier"; the only hits for "lower multiplier first" are the comments in `replay_schedule.cpp` and `.h`. Searched with `git grep -i "lowest multiplier|lower multiplier|multiplier first"` in `src tools docs/clone-hero`.
Quote checks: the comment quotes "Only where it matters" as the user's words and points at `docs/superpowers/plans/2026-11-07-player-limits.md` design point 5; I did not open that plan, so I cannot say whether the quote is there. Open: not checked.

---

## F3-branch-01: `judged_inside` is a second place that answers "at or before the end" (ref branch, K5 with K1 part)

Verdict: **holds with changes.**

Homes found: engine `src/core/backend_value.h` `paid_by_sp_walk`, `after_sp_end`, `src/core/model.h` `offset_from_sp_end(note_ms, sp_end_ms)` ("negative before it, positive after"), `src/core/replay.cpp:171-181`. Branch: `tools/replay_schedule.cpp:504` `judge_ms > span.start_ms && judge_ms <= span.end_ms`, header comment at `replay_schedule.h:366-368` ("after the activation's own press and no later than its end (SP-29: a hit in a frame whose clock equals the end is paid inside)"). Added by commit 4715f1de8 (joined by f9ba40d27), whose message does not record any user approval of this rule; the commit trailer session is aa0ce9ac.

Input where they differ: a judge time 0 to 3 ms after the end. Engine `paid_by_sp_walk` false, but the replay's `paid_by` / `in_sp` true (leeway); `judged_inside` false. This is the 3 ms leeway versus the game's frame rule, which the ruling covers: not a second end (K5 check passed). Each side's question, from its own words: engine "is this backend row counted in Hydra's optimal score" (backend_value.h, D29); branch "is a press judged at this time paid inside" (SP-29).

Table rows recomputed (end_ms = `ms_of(deact) + final_shift[a]`):

| Input | Engine | Branch |
|---|---|---|
| judge exactly on the end | `paid_by_sp_walk(0)` true | inside |
| judge 0 to 3 ms after | walk false; stored `paid_by` true if the chord has SP points | outside |
| judge before the end | paid | inside |
| squeezed-out chord | `sqout_position` Exact pays `sqout_sp_points` | not looked at |

All hold.

What is overstated: "the engine functions cannot be fed the moved time without building an offset first". `offset_from_sp_end(double note_ms, double sp_end_ms)` takes two times and returns the difference, so the end half of `judged_inside` is `core::paid_by_sp_walk(core::offset_from_sp_end(judge_ms, end_ms))` with no new offset logic. The branch never calls either (confirmed: `git grep` for `paid_by_sp_walk|after_sp_end|offset_from_sp_end|backend_row_value|backend_value` in `tools/replay_schedule.cpp`, `.h` and `tools/replay.cpp` at a1f07c97 finds one comment, `replay_schedule.h:386`).

Splits, each its own line:
- Split 1: end-side test for a moved press: engine `paid_by_sp_walk` (`<= 0`) against branch `judged_inside` (`<= end_ms`). Same edge today, written twice.
- Split 2 (not in the candidate): which end. The span's end is `ms_of(*d) + final_shift[a]` with `d = deact_tick()` (`replay_schedule.cpp:1243-1249`). The engine also has `Activation::window_end_tick()` (`model.cpp`, comment in `model.h`: "Where this window's Star Power is over as played: the squeezed-out chord when core::after_sp_end says it is not after deact_tick(), otherwise deact_tick()"). For an activation that squeezes out, those two ticks differ. The branch's span (and the pre-existing rule at :1181 on main and branch) use the deactivation node, while `ends_sp` (:493) uses `window_end_tick()`. By reading I found no chord for which this changes the `overage` output (a chord after the squeezed-out chord is not paid by Hydra, so `now == paid` skips it), but it is a second answer to "where does Star Power end" inside one file. Whether the ruling reads on it is the main session's call. Not run.

Quote checks: the finder quotes the branch comment and the engine comment word for word. The ruling is applied, not quoted. SP-29 line 311 on `docs/clone-hero/05-star-power.md` supports "equal to the end is inside".
Open: whether the game really pays inside at frame clock equal to end: SP-29 says Proven in the game's code; a live frame-exact run is the only way to see it in play.

---

## F3-branch-02: `pay_changes` prices a chord as the sum of its notes' `sp_points` (ref branch)

Verdict: **holds with changes.** One table row is wrong.

Homes found: `src/core/backend_value.h` `backend_row_value` ("The SP score this row adds on this path. `sp_points` is the row's full SP value, `sqout_sp_points` what is left when it is the squeezed-out chord"), `paid_by_sp`; `src/core/scoring.cpp` (chord `sp` is the sum of each note's `sp`: `out.sp += sp`, `note_scores.sp = sp`), `scoring.h` `ChordScoreRow::sp` and `sqout_sp` (comment: "core::backend_row_value prices that from `sp` and `sqout_sp`"); `src/core/replay.cpp:142` `note.sp_points = own.sp`; `ReplayChord` has `notes`, `points` (the paid value), `in_sp`, `paid_by`, and no chord-level full SP value. Branch `replay_schedule.cpp:506-520` sums `note.sp_points` (:509) and writes `value` or `-value` (:517); header `replay_schedule.h:381-388`. All hold.

Rows recomputed:
- Ordinary chord: the engine pays `sp_points` when counted, else 0; the branch's `value` is the same number (chord `sp` equals the sum of notes). Agrees. Holds.
- Squeezed-out chord, partly paid: moved inside, `now == paid` so nothing is written; moved out, `-value` is the full sum while the engine would lose only `sqout_sp_points` (the engine paid `sqout_sp_points` through Exact). Holds as written.
- **Squeezed-out chord with `sqout_sp_points` equal to 0: the finder's row is wrong.** It says the gain "is overstated by `sqout_sp_points` only if that is non-zero; at 0 it is exact". From the code: the engine pays `sqout_sp_points` (0) for an Exact row, so `paid` is false; if the branch then reports `into_sp`, it reports `value` (the full sum). The overstatement is `value - sqout_sp_points`, which is the whole sum at 0. The finder's sentence has it backwards.
- Chord after the squeezed-out chord (`After`): the engine pays 0 and `paid_by` is empty, so the branch's `now == paid` test skips an inside-to-outside move and reports nothing. The finder's "into_sp full sum ... agrees with what the game pays if judged inside" is not checked here; it needs a live run (open).

Reachability (finder: "probably never reached"): confirmed by reading. `early_move_refusal` (:486-502) refuses any chord whose first non-plain rule is not "plain", including every squeeze rule (`squeeze*`, `needs_no_timing`), and `moved_to` (:1285, :1369, :1533) only holds chords that passed that test. A squeezed-out chord's presses carry a `squeeze_out_*` rule (:943, :952), so it is refused first. I found no run that proves or contradicts it.

Splits, each its own line:
- Split 1: the price of a moved chord, engine `backend_row_value` against branch `sum of sp_points` (agree for ordinary chords, differ for the squeezed-out chord, which the branch cannot reach).
- Split 2: docs against code. The branch's `docs/development.md:549-555` says `points` is "the chord's Star Power value as the engine prices it", and the commit message of 4715f1de8 says "the engine's points". The code does not call the engine's pricing function.
- Side fact: `ReplayNote` says (replay.h) "A mis-hit dynamic note pays `sp_points` minus [dynamics_bonus]". `pay_changes` ignores that. By reading I cannot say whether it matters, since Hydra's path assumes every note hit as charted. Open: needs a run with a mis-hit ghost or accent.

Quote checks: none quoted from the user. Header and engine comments quoted word for word.

---

## F3-branch-03: edges of `pay_changes` (ref branch)

Verdict: **holds** (every table row and the start-edge text recomputed from `replay_schedule.cpp:506-520` and `:1241-1250`). Two small clarifications, not errors.

Homes found: `pay_changes` :511-517; `spans` :1241-1250; `replay.cpp:150-151` (`while (... row.tick >= wins[next_win].act_tick) open.push_back(...)`); `replay.cpp:171-181`.

Rows recomputed (S the span; P = Hydra paid it under S):
- outside to inside, P no: `now` true, planned false, `paid` false, so `into_sp` +value. Holds.
- outside to inside, P yes: `now == paid`, nothing. Holds (leeway row, or end shifted earlier than the stored end).
- inside to outside, P yes: `out_of_sp`, -value. Holds.
- inside to outside, P no: nothing. Holds.
- inside to inside: skipped at :513 before `paid` is read. Holds. The finder's remark that a chord whose planned side already differs from Hydra's paid side adds no overage when moved within a side holds by reading.

Start edge: `start` is the activation chord's judged time when it has a press, else its chart time (:1246-1248); `judged_inside` is strict `>` on the start. Holds. The engine opens a window by tick (`row.tick >= act_tick`, replay.cpp:150), so a time test at the start edge has no engine twin (searched `src/core` for `act_tick`, `row.tick >=`, `activation_can_squeeze`, `offset_from_sp_end`: only the tick rule found). `early_move_refusal` refuses `activates` (:494), so the activation chord itself is never moved, which means the strict `>` is never asked about it by `pay_changes`; other chords at exactly `start_ms` would be outside. One correction to the finder's text: the finder says the replay pays the activation chord "by its own window (`add_act_edge(frontend_sp_points, ...)`, graph.cpp:390)". Lines `graph.cpp:390-394` and `model.h:633` exist, but `replay.cpp` does not mention `frontend_sp_points` at all; in the replay the chord is paid because the window opens at its tick (replay.cpp:150) and its offset is not above 0.

Splits, each its own line:
- Split 1: which side of the start counts as outside. By tick, the engine opens its window at the activation chord (inclusive). By judged time, `judged_inside` says outside at `judge == start_ms` (strict). Only a chord judged exactly at `start_ms` is affected.
- Split 2: which end the span uses and which end `paid_by` used. `paid_by` uses the stored deactivation tick; the span uses it plus `final_shift[a]` (an end an anchor lead moved earlier). The planned side and the paid side can disagree by design; the finder's table covers this.
- Split 3: the same "which end" difference as F3-branch-01 Split 2 (deact node against `window_end_tick`).

K2 check: each home's question (engine "is the chord paid by this window on Hydra's path", branch "is the moved press now inside the end the player's plan produces") is written in the branch's own header comment (`replay_schedule.h:381-386`: "where the new side is not the one Hydra's path paid it on"). Not a 3 ms split.
Quote checks: header comment quoted word for word.

---

## F3-branch-04: which activation a chord's pay belongs to, and its number (ref branch)

Verdict: **holds.**

Homes found (all at a1f07c97): `tools/replay_schedule.cpp:647` `one["index"] = a;`, `:649` `act_number[act.timecode.ticks()] = a;`, `:696` chord row `paid_by[].activation`, `:913` `reads[].activation = a`, `:1249` `SpSpan{a, ...}`, `:1540` `{"activation", pc.activation}`. All use the 0-based place `a`. Screens: `src/app/path_view.h` (`int number = 0; // 1-based; the row's ##act<number> id`), `src/app/path_view.cpp` (`av.number = view.acts.size() + 1`), `src/app/preview_view.cpp` "Next: activation " + `i + 1`. Tool side: `tools/ch_mcp/sp_tools.py:543, 551` (index, from the file) and `:568` (number, from sp_compare, 1-based; `sp_compare.py:265` comment "1-based, in the order the game made them"). `git diff --stat f70b623ac...a1f07c97 -- tools/ch_mcp src/app src/ui` is empty, so the branch changed none of these.

Table rows recomputed: first activation is 0 in the file and "Activation 1" on screen; nth is n-1 against n. Holds.

Splits, each its own line:
- Split 1: file (0-based) against screen (1-based) for the same activation. Branch adds one more 0-based use, `overage[].activation` (:1540).
- Split 2: inside `sp_tools.py`, `:543/551` (0-based, schedule `Activation.index`) against `:568` (1-based, `sp_compare` activation number). This is F3-main-01's split A and is not new on the branch.
No ruling found: I searched `docs/agents/rulings` and the decision log (`docs/audit/2026-10-03-fix-decisions.md`) at main for activation numbering and 0-based or 1-based and found nothing that names it (only line 1092 about the Paths-tab timeline's mono font). I did not search the session cards. The memory note "Activation numbers: screen, not file" is a session note, not a ruling.
Quote checks: none quoted from the user.

---

## F3-branch-05: `overage` and `overage_points` have no reader (ref branch)

Verdict: **holds with changes.** The claim "no reader" holds; the search list in the candidate missed a doc.

Homes found: written at `tools/replay_schedule.cpp:1531-1554` (`overage`, `overage_points`, the keys at :1553-1554); declared in the header comment `replay_schedule.h:435-439`. A word search, `git grep -n -w overage a1f07c97` over the whole tree (and over every `*.json` file), gives: `docs/development.md:551,554`, `tests/test_replay_schedule.cpp:2912` (a test name), `tools/replay_schedule.cpp`, `tools/replay_schedule.h`. Nothing under `tools/ch_mcp`, `tools/ch_probe`, `tools/replay.cpp`, `src/`, and no checked-in schedule JSON. `pay_changes` and `judged_inside` appear in `tools/replay_schedule.cpp/.h`, `tests/test_replay_schedule.cpp`, and once in `docs/clone-hero/03-timing.md`.

Change: the finder's search listed `docs/agents` and `docs/clone-hero` but missed `docs/development.md:549-555`, which documents the key and says `points` is "the chord's Star Power value as the engine prices it" and `overage_points` is "how far the run's score may differ from Hydra's because of those moves". A doc is not a reader, so "written and not read" stands; the doc text is a claim about the code (see F3-branch-02, Split 2).

Split: none (one writer, no reader). Kind: a written value no tool reads. Whether a compare tool should read it is not asked here.
History: added by commit 4715f1de8 (session aa0ce9ac, task schedule-order-run). Its message calls the new array "overage ... with the engine's points". No approval by the user is recorded in the commit text. I did not open the session card.
Quote checks: none.

---

## Side notes from F3-branch

1. "`ReplayChord` has no chord-level 'full Star Power value' field; the branch (replay_schedule.cpp:509) and the older `sqout_late_notes` use at 1079 to 1085 both rebuild one from notes." Verdict: **holds with changes.** The first half holds: `ReplayChord` (replay.h at a1f07c97) has `notes`, `points` (paid), `in_sp`, `paid_by`, and no full `sp`; `ChordScoreRow::sp` (`scoring.h`) is the engine's number. The second half is wrong: lines 1079-1085 are a comment and the call `sqout_late_notes(...)` that picks which gems are late; they sum no SP. The only place on the branch that sums `sp_points` is :509 (`git grep sp_points` in the file gives :509 and :527, the JSON write).
2. "The `pay_changes` header names `core::backend_row_value` as the price, but the code never calls it; it calls nothing in `backend_value.h`." Verdict: **holds.** `replay_schedule.h:385-386` is the only mention in the schedule files; no include or call (`git grep` for `backend_row_value|backend_value|paid_by_sp|after_sp_end|offset_from_sp_end` in `tools/replay_schedule.cpp`, `.h`, `tools/replay.cpp` at a1f07c97). The same is true at main.
3. "`replay_schedule.cpp:1579` calls `replay_path(...)` without `scores_only`, so `chord.notes` is filled; `pay_changes` would silently return value 0 on a `scores_only` replay." Verdict: **holds.** :1579 matches; `replay.cpp:118` and `:129` fill `notes` only when `!options.scores_only`; so with `scores_only` the sum at :509 is 0. Not reachable today: the only callers of `schedule_json` in `tools/` and `src/` are :1580 (non-`scores_only`); `scores_only` is set only in `preview_view.cpp:245`, `replay.cpp:441-444` and `tools/bench.cpp:458`. (I did not search `tests/` for a caller that passes a `scores_only` replay into `schedule_json`.)

---

## Count of verdicts

11 verdicts for 11 ids and side notes: F3-main-02, F3-main-03, F3-main-04, F3-branch-01, -02, -03, -04, -05 (8 candidates) plus 3 side notes. Tally: holds = F3-main-04, F3-branch-03, F3-branch-04, side note 2, side note 3 (5). Holds with changes = F3-main-02, F3-main-03, F3-branch-01, F3-branch-02, F3-branch-05, side note 1 (6). Does not hold = 0. 5 + 6 + 0 = 11.

## Other things I saw and did not chase

- The working tree (HEAD) already has `forced_sp_points` in `src/core/backend_value.h`, `scoring.h`, `replay.cpp` and `model.h`, and its `05-star-power.md` SP-29 Hydra line names it. Neither pinned ref has that symbol (`git grep forced_sp` at f70b623ac and a1f07c97 finds nothing in `src` or `tools`). So newer main changes what the engine pays "inside Star Power" for same-pad chords; the F3 candidates are all against the pinned refs.
- One of my own status lines said 11:22 when the real time was 11:08; I wrote a correction line.

Scratch folder: `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\V07` (extracts of the files read at each ref).
