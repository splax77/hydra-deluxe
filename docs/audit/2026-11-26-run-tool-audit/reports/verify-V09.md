# Verify V09: F4-main-03 to F4-main-10 (ref main, f70b623ac)

Task RTA-V09, agent aefda006492bb2bd2, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. I read every home with `git show f70b623ac:<path>`. All claims are "by reading" unless a line says "open". None of the eight rows touches a launch tool or a red/kick cymbal-flag (lefty flip) case, so none is out of scope. Line numbers in the finder's report matched the code at f70b623ac unless I say otherwise.

Two checks from `common.md` apply to F4-main-03 and F4-main-05-a (the only ones that touch where Star Power ends). In both, each side answers a different question, and I name the comment for each side below. Neither is a second Star Power end.

## F4-main-03: "Hydra's deactivation chord" is worked out again in sp_compare

Verdict: holds with changes.

Homes found (all read):
- `tools/ch_probe/experiments/sp_compare.py:571-596` `_check_end_chord`. The docstring says "Hydra's is the last chord its score JSON marks `in_sp` from act_tick to deact_tick" (lines 575-576, word for word). The code is line 578-579: `c["in_sp"] and want["act_tick"] <= c["tick"] <= want["deact_tick"]`, then `hydra[-1]`.
- `src/core/replay.cpp:158-189`. The loop sets `row.in_sp = sp_paid > 0` and pushes a `ReplayPayment{w.act_tick, w.deact_tick, offset}` into `row.paid_by` for each window that pays the chord (177-182).
- `src/core/replay.h:212-217`: the `paid_by` comment is as quoted. `src/core/backend_value.h:59-67` is "Did Star Power pay this row anything on this path? The one yes/no for 'inside SP'". `Activation::deact_tick()` is at `src/core/model.h:707` ("the last step's end").
- The score JSON writer (`tools/replay.cpp` chord object, about 477-495) writes `in_sp` and per-activation `act_tick`, `deact_tick`, `deact_ms`. It does not write `paid_by` (checked: the key list in the chord object has no `paid_by`).

Where the homes differ (inputs and answers):

| input | tool | engine |
|---|---|---|
| chord on `deact_tick`, paid | included | `paid_by_sp_walk` offset <= 0, paid, same |
| chord one or more ticks after `deact_tick`, less than the leeway (`rules.backend_leeway_ms`) later in ms | excluded by `tick <= deact_tick` | `in_sp` true, `paid_by` names the window (`counted_without_squeeze`, backend_value.h:39-41) |
| chord in the tick range that this window pays 0 but another overlapping window pays | included, `in_sp` is true | `paid_by` names the other window only |
| no `in_sp` chord in range | FAIL "Hydra pays no chord inside Star Power" (581) | nothing to compare |
| squeezed-out chord with 0 SP points | skipped (`in_sp` false) | same, `replay.h:195-197` |

Splits, each its own line:
- Split F4-main-03-a: a chord after the deactivation node that the engine pays as a counted backend row. The tool's last chord stops at the node; the engine's last paid chord can be later. By reading. Open: reaching this takes a chart with a chord within the leeway (3 ms) after an activation's end tick; I did not find a real chart that does it, so it has not been shown to happen.
- Split F4-main-03-b: the overlap row. The engine comment at `replay.cpp:153-157` says a chord can be paid by two windows ("a chord in one activation's leeway that is also the next activation's frontend is paid by both"). The tool takes any `in_sp`. By reading.

One-end check: the tool's question is "which chord is the last one paid inside this activation" and its own docstring says so. The engine's question for the backend row is "is this row counted" (backend_value.h:36-38: "Counted under Star Power with no squeeze: at or before the SP end, or less than the leeway ... after it."). The end is one point (`deact_tick`) in both. Not a second end.

What the finder got wrong or left out:
- The finder says the engine "keeps the answer in `paid_by`". The engine keeps per-chord `paid_by`, not "the last chord of this activation". The last-chord reduce does not exist in the engine. I searched `deactivation chord`, `deact_chord`, `last chord.*inside`, `last paid` in `src`, `tools`, `docs/agents`, `docs/clone-hero` and `CONTEXT.md` at f70b623ac. Only the tool, its tests and `src/parse/song.cpp:411` (a phrase rule, a different question) turn up. So "carry out" is right for `paid_by` but the last-chord answer has no home.
- Not in the candidate: `docs/clone-hero/05-star-power.md` SP-31 (line 329-331) words the same comparison as "the game's stored end and Hydra's deactivation chord agree within 3 ms". The tool compares by chord with no ms. I did not call this a split: SP-31 is a recorded run result, the tool's check is chord identity. Open: whether the page and the tool are meant to be the same check is not settled in either text.

Quote check: the finder's quote of `_check_end_chord` is not in the candidate as a quote; the D319 Q7 words are in the report header and I checked them below.

## F4-main-04: the game's end chord is taken from planned or judged press times

Verdict: holds.

Homes found: `sp_compare.py:589-596` as written (`end_ms = C.s_to_ms(rows[act.drop_row-1]["sp_end_s"])`, `paid = [c for c in chords if reach[c["index"]].earliest_ms <= end_ms]`, `game = paid[-1]`). `run_reach` at 125-150 as written: per chord, judged times replace planned ones (`reach.update(judged)`), and the header line says which. The pass is `game["index"] == deact["index"]` with no ms tolerance; `end_ms - deact['ms']` is printed only.

Inputs: a chord with two presses uses its earliest press (`PressReach.earliest_ms`). No press log, or a log with no `judged_ms` on any row, gives planned times for every chord (header text names this at 120-122 and 141-143). `drop_row is None` gives a FAIL before the chord is computed (585-588). No chord at or before `end_ms` gives "none" and a FAIL.

Splits: none found beyond what the finder wrote. One thing the finder did not say and the reader should know: the "game's last chord inside" is the last chord whose first press time is at or before the game's end time. It does not read whether the game scored that chord (the press log's `score_before`/`score_after` are never read by this check). So it is a timing answer, not a "paid" answer. I note it; I do not call it a split.

Game-side owner search: the game's own paid-chord has no engine answer (it is game data). Agreed with "found".

Quote check: D319 Q7 as quoted in the report matches `docs/audit/2026-10-03-fix-decisions.md:1840` word for word. It covers the end check ("the last chord the game pays inside Star Power is not Hydra's deactivation chord"), and says nothing on how the game's chord is found.

## F4-main-05: fixed time windows 100 ms and 150 ms

Verdict: holds with changes.

Homes found: `EVENT_WINDOW_MS = 100.0` (sp_compare.py:79-82) and `LANDING_WINDOW_MS = 150.0` (84-86); the two comments say "The plan's Task S names this window", as quoted. Uses: 389 (rise search end), 513 (doubling and end-time-ahead window), 554 (flag clear vs Hydra's `deact_ms`), 560 (halving window), 440 (hint text), 501 (landing). All line numbers hold.

Edge table for 554, recomputed: `abs(drop_ms - hydra_end_ms) <= 100.0`; exactly 100.0 passes, 100.1 fails, the check is two-sided (an early flag fails the same as a late one). Flag never clears: FAIL at 540. No path activation: FAIL at 551. All as the finder wrote.

Split F4-main-05-a (one value, five questions): holds. The five questions are phrase rise, doubling, end time ahead, flag clear vs Hydra, halving.

Changes needed (what the finder overstated or missed):
- The finder says Task S states 100 ms "for each in turn" including the flag-clear check at 554. In the removed plan (`git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md`), line 148 says "At `sp_end_s`, within 100 ms, the flag returns to 0 and the multiplier halves": that is the flag against the game's own end time. The code's 554 compares the flag with Hydra's `deact_ms`, which is D319 Q7's later change. The plan's own go rule (line 204) says the game's end time must match Hydra's deactivation ms "within 50 ms". So the 100 at 554 is not the plan's number for that question; the plan gives 50 for end-vs-Hydra and 100 for flag-vs-game-end. The finder's "Task S names this window" for line 554 is therefore not true as written. (By reading; plan lines 146, 148, 204, 249 opened.)
- The finder says it searched for approval of the numbers and found none. I searched `docs/audit/2026-10-03-fix-decisions.md`, `docs/agents/rulings/` and `docs/sessions/` for `EVENT_WINDOW_MS`, `LANDING_WINDOW_MS` and "100 ms". No approval of these numbers. The only 100 ms hits are other matters (D339 item 3, `fix-decisions.md:1960`, a gap between a Star Power end read and the first press it moves; plus unrelated session cards). Agreed: no record found that the user approved them.

One-end check: the 100 ms at 554 is a flag-timing tolerance. The question it answers (when did the game's flag clear, against Hydra's end) is not the same as the 3 ms backend leeway (is a backend row counted). Not a second end.

Quote check: D319 Q7 side (b), "print the end difference as a FAIL line past a fixed number of ms and leave the rest", is in fix-decisions.md:1840 word for word, and was the side not chosen. Side (a) names no number. The finder's reading ("I do not read the ruling as settling or forbidding that number") is accurate to the text.

## F4-main-06: "one chord of lag allowed" and the neighbour set in the multiplier check

Verdict: holds with changes.

Homes found: `sp_compare.py:664-727` and `_expected_multipliers` 647-649. `accepted` is the union over chords i-1, i, i+1 (696-700). The docstring text "One chord of lag either way is allowed, because a 4 ms poll can land on either side of a credit" is at 670-672. Engine: `shown_multiplier` at `src/core/timing.cpp:29`, `timing.h:61-63` ("The multiplier the game's disc shows for a chord: its combo multiplier, times kStarPowerMultiplier when Star Power pays the chord"), stored at `replay.cpp:189` as `multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)`. The score JSON does not write `multiplier_shown` (checked). The factor is read from `timing.h` by `header_int` (152-175), as the finder wrote.

Table rows all recompute: compared == 0 FAILs (714); 1 of 1 passes; only the first mismatch is printed (705-709); after the games part from the path the later chords are not compared and a note says so (719-727). The tool's printed "expected" uses `chord["multiplier"]` (707), not `multiplier_after`.

Split F4-main-06-a: the tool accepts four values per chord's neighbours (multiplier and multiplier_after, each times the factor or 1, over three chords); the engine gives one (`multiplier_shown`). True by reading. The question each answers: the engine's is "what Hydra's disc shows after this chord"; the tool's is "what did a 4 ms poll read near this chord's credit". The lag allowance comes from plan line 249 ("one-chord lag allowed").

Changes needed:
- The finder's kind line "K3/K4" and "(no engine owner for the game side)" holds. But the finder did not say that the tool also uses the factor in `_check_activation` (`base * sp_multiplier()` at 520, and `* sp_multiplier()` at 561). That is the same engine value (`kStarPowerMultiplier`) read through the header regex. Not a split; same value, one reader.
- Open: whether the neighbour-set union also hides a real one-chord-off error cannot be settled by reading. It needs a real run with a one-chord-late game multiplier.

## F4-main-07: phrase-rise check works out a meter edge the engine keeps elsewhere

Verdict: holds with changes.

Homes found: `sp_compare.py:374-430` (`_check_phrase_rises`) and 449-472 (`_full_meter_note`), the note text quoted as written (467-472). Engine: `replay.h:322-328` "Not offered: a simulated SP meter and skip count ... Read both off the record instead (Activation::sp_meter / ::skips)". `ready_lines` is at `sp_tools.py:530-553` (the def starts at 530; the finder's "524-553" includes the `_first_ready` helper) and prints Hydra's `sp_ready_ms` beside the game's first-ready row with no PASS or FAIL.

Edge table recomputed: all six rows hold (rise in window passes; full since an earlier phrase's rise gives a Note; full from row 0 gives a Note; full from a rise no phrase end took FAILs; `rows` empty FAILs at 778 before the loop; `k < 0` (no row at or before the first press) goes to FAIL).

Changes needed:
- The finder names `Activation::sp_meter` (`model.h:679`) as the engine's meter on the record. That is the count of bars an activation spends (`bank_rise_ticks.size()`), not the meter level at a moment. The engine's answers to "what is the meter at this moment" are `Activation::meter_bars_at(tick, timing, just_before)` (`model.h:723`, `model.cpp:733`), `Path::bank_arrivals(i)` (`model.h:914`, `model.cpp:589`), and the app's `build_sp_meter_curve` / `sp_meter_bars_at(curve, ms)` (`src/app/preview_view.cpp:126, 517`). `bank_rise_ticks` omits a phrase hit at the cap ("A phrase hit at the cap gains nothing and is not here", `model.h:673-675`), which is exactly the "no room for a rise" case. So the engine does answer the Hydra-side question. These are the homes the finder missed.
- The tool's own question is about the game's meter ("was the game's meter already full"), taken from the game's rows, which no engine value can give. What the engine could give is what Hydra's path expects at that phrase; the note at 470-472 says the report cannot say that. So the gap is a missing Hydra-side comparison, not a re-derivation of the same value. "carry out" is right (the score JSON carries none of these), but "the tool derives meter state the engine keeps" is half the story.
- Split F4-main-07-a (rise taken by the other phrase end): by reading it can happen when two phrase-end chords sit within a few ms (the loop gives each chord the first unused rise at or after its `lo`). The comment at 91-93 warns of the same thing for the reach. Open: needs two real phrase ends a few ms apart on a real run; I did not find one.

## F4-main-08: activations are paired by order, not by identity

Verdict: holds with changes.

Homes found: `sp_compare.py:599-644` `_check_activations`. `path[k]` is paired with `game[k]` by index (610-612, 622). The table recomputes: fewer game activations FAIL "the game made no activation" for each missing (615-620); more game activations get `want` None, FAIL at 551 (if the flag cleared) and FAIL at the landing check 637-638; flag on at row 0 FAILs at 515-518; flag never clears FAILs at 538-543 and the end-chord FAIL at 585-588 only runs when the landing chord matched (line 629-632); a moved end time is a Note (546-548).

Split lines: none new. The pairing is by position, and identity (`landed_chord` against `act_tick`) is used only as a check on the k-th pair. If the game makes an extra first activation, every later pair is off by one and each fails at 637. By reading.

Change needed: the finder says `_slip_note` (730-744) "tells the reader to count them as one cause" ("them" = the shifted FAILs). The note's text says "Missed notes from <chord> on may all come from this one slip ... Count them as one cause, not one each": "them" is the missed notes, not the shifted activation FAILs. The note is also written only when `parted_ms` is set. So the FAILs of the shifted pairs get no such note.

Owner search: no engine owner for pairing the game's activations to the path's (the game side is game data). Agreed "found".

## F4-main-09: the per-chord score step check reaches no tool a user calls

Verdict: holds with changes.

Homes found: `tools/ch_probe/experiments/score_compare.py:157-191` (`compare_scores`) and 225-276 (`report`), as the finder wrote. Callers, searched at f70b623ac over `tools`, `src`, `docs/agents`, `CLAUDE.md` and `.claude` for `score_compare`, `compare_scores`, `score_compare.report`: `report` is called only from `score_compare.main` (295); `compare_scores` only from `report` (235). `sp_compare.py:77` imports `load_press_log, stop_check`. `ch_compare` (`game_tools.py:1096`, calls `compare_scorestats`) and `ch_sp_compare` (`sp_tools.py:316`, calls `sp_compare.compare`) never call either. Only tests and the command line reach the per-chord check. The finder's search holds.

Table recomputed: all seven rows hold (`points = chord.total - previous total`, `chords[i-1]` skipped at `i == 0`; keys-route ghost or accent gives `ghost_accent`; empty log returns False at 231-233). The "Final:" line prints the game's score beside `score['final']['total']` and does not compare them (268-270). True.

Split lines:
- Split F4-main-09-a (not in the candidate; found while reading the table): `compare_scores` takes "Hydra's points for this chord" as `cum.total` of this chord minus `cum.total` of the previous one (`score_compare.py:136-137, 180`). The engine writes `cum_onscreen_total` per chord, documented as "the running total as the game's counter shows it: a solo's bonus is withheld until the last chord of that solo run, then paid in full" (`replay.h:208-210`, `replay.cpp:203-217`). Each chord in a solo carries its own solo bonus in `points.solo` (`scoring.cpp:152`, `replay.cpp:195`), so `cum.total` rises at every solo chord while the game's counter does not until the section's last chord. So on a chart with a solo, the tool's step and the screen's step can differ at the solo's chords. By reading. Open: needs a run on a chart that has a solo, to see whether the game's score step at a solo chord is withheld as the engine comment says. `test_score_compare.py` was not read; the one grep for `solo` in that test file and in `score_compare.py` found none.
- The two halves of D319 Q6 sit in two tools (`score_compare.report` for the chord step; `compare_scorestats.compare` for `notes_hit`, `sp_phrases_earned` and score) with no single call giving both. True by reading; this is a split of the ruling's one pass across two places.

Quote check: D319 Q6 as quoted is at `fix-decisions.md:1839`, as the finder says. The words match. It covers: a chord passes when the game's score step equals Hydra's points for it, with the keys-route forgiveness and a stop before the end a failure. It does not say through which tool or call that pass is reached.

## F4-main-10: sp_max against the game's full meter is a game constant copied into the tool

Verdict: holds with changes.

Homes found: `sp_compare.py:177-180` (`GAME_FULL_METER_PER_RESOLUTION = 30`, comment "SP-11 in docs/clone-hero/05-star-power.md"), `game_full_meter` at 234-236, `_check_sp_max` at 475-488: `values == [want]`, so every row must carry one value, and it must be `30 * resolution`. `docs/clone-hero/05-star-power.md` SP-11 (line 113-123) says the game's full bar is 30 times the resolution, "Proven in a live run", and lists Hydra's `kCloneHeroSpCap` and `kMeasuresPerSpBar` as its Hydra values (32 times the resolution in 4/4, "different units for the same length"). I searched `src` and `tools/*.cpp` for `full meter`, `full_meter`, `kSpMeter`, `sp_max`, `SpMax`, `sp_bar_ticks`, `kMeasuresPerSpBar`, `sp_bars_to_measures`, `kCloneHeroSpCap`. Only the bar-and-measure counters and display text turn up. No engine value is the game's 30-times figure. The number's "none" holds.

Changes needed:
- The finder says the resolution "comes from the caller ... because 'no file here holds' it" and that "the score JSON has no `resolution` key". The second is true: the JSON's top-level keys are `chart, chartmode, speed_percent, safe_paths, activations, chords, final, sections, warnings` (`tools/replay.cpp`, after line 504), and `resolution` appears nowhere in that file. But the engine does hold the chart's resolution: `Song::tick_resolution()` (`src/core/song.h:131`). So the resolution has an engine owner that the score JSON does not carry out. The finder marked the whole candidate "none"; the number 30 is "none", the resolution is a "carry out". The comment "no file here holds" is from `sp_tools.py:316-330` and is true only of the files the tool can read.
- Edge as the finder wrote: a wrong `resolution` makes the check fail or pass on the wrong number; nothing cross-checks it with the chart. By reading.

## Verdict counts

F4-main-03 holds with changes. F4-main-04 holds. F4-main-05 holds with changes. F4-main-06 holds with changes. F4-main-07 holds with changes. F4-main-08 holds with changes. F4-main-09 holds with changes. F4-main-10 holds with changes.

Number of verdicts: 8
