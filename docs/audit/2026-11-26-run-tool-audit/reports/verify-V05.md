# Verify V05 (task RTA-V05, agent a512c2ed294e1127d)

Batch V05: F2-main-03, -04, -05; F2-branch-01 to -05; the four side notes in F2-branch. Refs: main f70b623ac, branch a1f07c97 (merge base with main is fb3d4936, so the branch does not contain `src/core/pad_order.h`; `git cat-file -e a1f07c97:src/core/pad_order.h` fails). I read code only with `git show <ref>:<path>`. Every claim below is "by reading"; I ran nothing. Where I say "open", only a run or a live game could settle it.

Line numbers: at f70b623ac the finder's main line numbers are off by up to six lines (`far_press_refusal` starts at 320, its comment at 314). The branch line numbers in F2-branch match a1f07c97 exactly.

## F2-main-03 (K5/K4/K6, main): pad order and the far-press refusal. Verdict: holds

Homes found, all read:
- `src/core/pad_order.h/.cpp` at f70b623ac. `same_pad(a, b)` is `lane_bit(a) == lane_bit(b)`. `hit_before` lists earlier chords' notes that share a pad, after `after_tick` by `core::after_sp_end`. Header: "This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra".
- `tools/replay_schedule.cpp` `far_press_refusal` (320-361), called at 1035-1056. Own pad test: `has(before.chart_pads, pad)` on `Pad = pair<NoteColor,bool>`. Comment: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note."
- `git grep -E "same_pad|hit_before|pad_order" f70b623ac -- tools src` finds only the owner files and a comment at `src/core/model.h:75`. No tool calls the owner. Confirmed.
- Python `_KEY_FOR_PAD` (`play_chart.py:137`, keyed by `(color, cymbal)`).

The finder's table rows all hold. Rechecked: refusal is `*pressed_ms < from_ms` continue (line 351 area), so an earlier press at exactly `from_ms` is refused; no send on the pad is refused ("sends it no press on that pad"); the walk stops at `from_ms - before.ms > widest_side`; `checked` false or empty gems skipped; the pass repeats until nothing more is refused. `hit_before` has an `after_tick` filter and the tool has none, as the finder says.

What the finder left unread, now read. `lane_bit` (`src/core/model.cpp:108`): Kick 0x1 whatever its 2x flag, Red 0x2 whatever its cymbal flag, Yellow/Blue/Green by cymbal flag. The tool's `Pad` is `(colortype, is_cymbal())` (`replay.cpp:141`). They give the same answer for every note I found the parser able to make. They would differ for a Red or Kick note that carried a cymbal flag, because `lane_bit` ignores the flag there and `Pad` does not. `Chord::apply_cymbal` (`model.cpp:307`) sets the flag without checking the colour, so I did not prove no such note exists. Open: needs a chart or the parser read for a cymbal marker on a red note. The Python `_KEY_FOR_PAD` has no `("Red", True)` or `("Kick", True)` key.

Splits, each its own line:
- S-a: pad identity is asked three ways (engine `lane_bit` via `same_pad`; the schedule's `Pad` pair; Python's `_KEY_FOR_PAD`). They agree on every input I found; the only input where two differ is a flagged Red or Kick note (above). Not a split on found inputs.
- S-b (docs): at f70b623ac `docs/clone-hero/03-timing.md:369` says "Hydra: no owner in `src/`; the press schedule's `far_press_refusal` ... follows this rule", while `pad_order.h` says it is "the one home of TM-50 in Hydra". Two places say where TM-50's Hydra home is. The page line also says the schedule refuses when the earlier press is "at the same clock or later", which matches the `<` test in the code.

The two questions differ, as the finder says: the engine's is "which earlier chart notes come first", the tool's is "will an earlier note on this pad still be unhit when this press lands, given what the player sends". The tool has no use of `hit_before`.

Quote check: D322 Q16 is in `docs/audit/2026-10-03-fix-decisions.md` line 1858 at f70b623ac and reads as the finder quotes: "refuse a press only when an earlier note on its pad, whose window holds it, will still be unhit when it lands (no press for it, or its press sent later) ... The user chose "Follow TM-50 (Recommended)", which is (a)." It covers how much to refuse. Equal clocks are not in those words (the finder is right).

## F2-main-04 (K3/K6, main): the two fallbacks cite a plan question. Verdict: holds with changes

What is wrong or overstated: the finder says it "found no text for squeeze-in in Q3". The two code comments cite two different plans' question 3.
- Squeeze-out (`replay_schedule.cpp:957`): "The freak-fixes plan's question 3 (a)". Plan text `docs/superpowers/plans/2026-11-08-player-freak-fixes.md:86`, recommended (a): the late gem joins the last inside group, row says `retimed=inside`. This is squeeze-out only.
- Squeeze-in (`replay_schedule.cpp:978`): "Question 3 (a)". That is question 3 of `docs/superpowers/plans/2026-11-08-replay-press-schedule.md` line 158: "The fallback for a timed squeeze-in whose read end comes too early ... (a) press the chord plain at `kPressLeadMs` early ... the row says `retimed=plain`; (b) drop it ... Recommended: (a), the mirror of the approved squeeze-out answer". So the text exists, in the other plan.

Homes found: `sqout_fallback_after_ms` (254) and `sqin_fallback_before_ms` (258); branches at 957-973 and 975-987; written as `if_end_after_ms` / `if_end_before_ms`. The Python applies them in `retime_from_end` (`play_chart.py` 523-550 at the finder's ref).

Approval check (the finder had not opened these). The replay plan line 33 quotes the user: "Yes, start it", approval of every recommended answer of the freak-fixes plan, "questions 1 to 3", and spells out the squeeze-out answer only (frame 3.0, margin 3.0, late gem joins the last inside group). It is not a filed ruling (it is not under `## Confirmed` in `docs/agents/rulings/`; I searched that folder for "retimed", "late gem" and "squeeze-in" and found no line about this). For the squeeze-in question I found no approval: line 33 does not cover it, and the planning session's card `docs/sessions/2026-11-08-6341c618.md` line 47 lists a squeeze-in fallback question as "unanswered" in that session. Open: whether a later session answered it (I searched the sessions index and the decisions log for `retimed=plain` and `replay-press-schedule`; nothing).

Where the code differs from the plan text it cites (by reading): the plan says press the chord plain at `kPressLeadMs` early and the threshold is `chord.ms - side_ms + kSpEndLeadMs + kJudgeEarlyMs` (plan line 85); the code writes `aim_ms 0.0` (the chord's own time) and a threshold at the window's front edge (`first_judge_ms`, through `read_at_own_ms`). The card line 47 also names "+18 or +12 ms" as unanswered.

Engine side: no function says what a squeeze press does once its end has moved past its window. Searched `src/core` for `fallback`, `no_frame`, `retimed`; none (agrees with the finder).

Splits: none between two homes. One line for the record: comment text and code disagree on the squeeze-in action and threshold (above).

## F2-main-05 (K2/K4, main): order of gems inside a chord and the late-gem refusal. Verdict: holds with changes

Homes found: `press_groups` (261-282; comment quotes `_order_groups`); `squeeze_out_inside_groups` (284-312; refuses when `highest > lowest_late`, so equal is allowed); `flagged()` (859-866) asks `Chord::activation_note()`. Table rows hold: one multiplier gives one group; several give one group per multiplier, lowest first; a flagged gem goes first alone; empty gem list gives one empty group (`press_groups` first lines).

Overstated or wrong:
1. "No engine function names press order." The engine does own the order its prices are in. `Chord::note_list` (`model.h:247-250`): "Non-empty notes, in lane order (KRYBG). basesorted uses a stable sort on basescore ... The one owner of a chord's note order." `replay.cpp:132` lists `ReplayNote`s in that order, and `ReplayNote::multiplier` is each note's own price. `06-scoring.md` SC-10: "Hydra prices the best order (cheapest gem first)". What the engine does not hold is a press order for the player: the tool derives groups from the engine's per-note multipliers. So "the order Hydra priced" has an owner (`note_list(true)` plus the per-note multiplier); "the order a player presses" has none I found. The finder's own words ("a rule the tool states about how to press") match only the second half.
2. The finder says `activation_note` has a comment "owns the pad order". That phrase is in the tool's comment (`replay_schedule.cpp:77`: "Chord::activation_note owns the pad order"), not in `model.cpp`. The engine's own comment (`model.cpp:320-327`) says it is "The note Clone Hero flags as the chord's activation note: the pad with the highest lane_bit, and the kick only when the chord has no pad".
3. SC-38 quote is there: `06-scoring.md` has "a green cymbal before a kick and a yellow cymbal before a green cymbal" and "Whether the order is a fixed lane order, and which gem activates, was not read in the code." Its Ruling line says the player picks the order (card 56ac5b71) and "the open point is the auto-player's press order".

Splits: none between two homes. Open: needs a live run (or the game's code read) to say how the game orders gems in one frame; page 06 SC-38 says that is unread.

## F2-branch-01 (K5/K4, branch): same_pad_floor, floored_band, judge_after_ms. Verdict: holds with changes

Homes found at a1f07c97: `replay_schedule.cpp` 424-447 (`same_pad_floor`; comment "The same walk back as far_press_refusal's"), 449-452 (`floored_band`), 454 (`band_empty`), use at 1386-1462, `p.judge_after_ms = *floor` at 1459, written at 1523. Python: `_floored` (605), `_after_floor` (617), uses at 565, 634-637, 657-660, 683-689, field at 210 and 375. Engine `core/note_window.cpp:23` `window_side_ms` (read through `window_side_ms(nullopt, nullopt)` at 428). `pad_order.h` is not on the branch at all. The Python `_floored` matches `floored_band` plus `band_empty` rule for rule (floor below `from` leaves the band; floor at or past `to` gives none; otherwise a strict start at the floor).

Table rows hold (by reading): no earlier same-pad chord whose window meets the band gives `nullopt`; an earlier press with `to_ms < band.from_ms` is skipped (442); an earlier chord with no press on the pad is skipped (`!pressed_ms`, 442) while `far_press_refusal` refuses it (413-418); a floor equal to `band.from_ms` is not below it, so the band gets a strict start at it; the latest floor wins (443).

What is wrong or overstated:
- The finder's S1 ("Same question, two answers for a band with no room") compares different inputs. The C++ refusal at 1442-1448 acts on the planned band at schedule time (and before that, for a blocked band, the schedule first tries `move_in_order` at 1396-1405, which the finder does not mention: it moves earlier chords early and refuses only if that fails). The Python `_floored` returning None happens on a band the run-time read has moved (`retime_from_end`, `_ending_at`, `moved_band`), a band the C++ never saw. Every banded press that carries a floor has `band.to_ms` at or below its window's back edge (`window_band`/`end_band`/`late_gem_band`, 165-176), and C++ refuses at 1442 when the floor reaches `band.to_ms`, so the floor is always below the window's back edge and `_after_floor`'s ValueError cannot fire from a written file. So the C++ has no answer for a moved band that the read empties; the Python's `_after_floor` is the only one. This is a gap (one home answers, the other cannot), not two answers to one input.
- "Python copies the floor rule from the C++": true for the band arithmetic (comment names `floored_band`).

Splits, each its own line:
- S1 (as above, restated): C++ refuses a chord whose planned floored band is empty; Python, on a read-moved band that is empty, plays it after the floor with `no_frame_in_band`. Different inputs; no input where both answer differently.
- S2: pad equality in the schedule (`Pad` pair) vs `core::same_pad` (`lane_bit`). Agree on every note I found; differ only for a Red or Kick note carrying a cymbal flag (see F2-main-03). On the branch the owner is not even present.
- S3: an earlier chord with no press on the pad: `same_pad_floor` skips it; `far_press_refusal` refuses it. The code comment at 1419 says the second is the next stage ("the far-press check below refuses it, saying why"), and banded presses are `checked`, so the final loop at 1482-1493 does refuse. The final answer for the chord is the same (refused); the two functions answer different halves.

Quote checks: the candidate quotes no user words. Open: how `retime_from_end`/`play_chords` consume a floored press at run time (I read `retime_from_end`, `_ending_at`, `moved_band`, `_plain_at`; not `play_chords`).

## F2-branch-02 (K4/K2, branch): far_press_refusal with judge_after_ms. Verdict: holds

Homes found: `replay_schedule.cpp` 373-422; parameter at 381; skip at 412 (`pressed_ms && judge_after_ms && *pressed_ms <= *judge_after_ms`); call at 1488 passes `p.judge_after_ms`; calls at 1361 and 1417 pass none; header 283-295 cites TM-50 "followed as D322 item 1 rules".

Table: `pressed_ms == from_ms` is refused (411 is strict `<`); `pressed_ms == judge_after_ms` is safe (412 is `<=`). Both hold. A floored press's `judged_from_ms` is `band.from_ms` (line 992), which is the floor, so the two tests differ only at `pressed == floor`, where 412 expresses the band's strict start. The finder's remark that the edges "lean opposite ways because the floor is strict" is the same strictness shown twice, not two rules; I record no split.

D322 quote: read at `fix-decisions.md:1858`; it says nothing about a floor. The finder's "covered by no quote" holds. Additional observation, by reading: D322 Q16 words are "refuse a press only when ...". On the branch the schedule instead moves earlier chords early (`move_in_order`, 1294-1371) before it refuses. I found no quote that covers moving.

Engine owner: `pad_order.h` has no press times; not on the branch. Agrees with the finder.

## F2-branch-03 (K3/K5, branch): chain_judge_times / ChainSlot. Verdict: holds with changes

Homes found: `replay_schedule.cpp` 464-484, header 316-339 (the header comment reads "the user's equal split (band_middle_ms)"); the squeeze's own equal room is `equal_room_lead_ms` (152) and `split_squeeze` (196), a different quantity as the finder says. Both use `last_lead_that_fits` (122).

Table rows hold: empty slots give an empty list (465); room 0 not fitting gives `nullopt` (477); a halved room not above 0 gives `nullopt` (480); `t > to_ms` refuses (471); a collapse is refused only when `room > 0` (472); `target_to_ms - t >= room` fits (475).

Change: "tolerance it ends at" is wrong. `last_lead_that_fits` halves until the two bounds meet in a double or 200 steps (lines 122-129); there is no tolerance.

Quote check. The user's words are in `docs/audit/2026-10-03-fix-decisions.md` line 1845 (D320 item 1, "Q9, how a squeeze's need is shared between its two presses") word for word: "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". The card `docs/sessions/2026-11-08-31e4f22f.md` line 31 has the last sentence and labels it "on how a squeeze's timing is shared between its two presses". It covers the two presses of one squeeze. It is not a line under `## Confirmed` in `docs/agents/rulings/` (I searched `docs/agents` for "split equally"; no hit). Spacing a run of earlier chords moved for TM-50 is not in those words; the finder's "a stretch, unconfirmed" holds. Engine owner: none (searched `src/core` for equal-room logic; `band_middle_ms` is in `tools/replay_schedule.cpp:163`).

Splits: none between two homes. Two separate implementations of "equal room" (the squeeze split and the chain), sharing `last_lead_that_fits`, each answering its own quantity.

## F2-branch-04 (K3/K4, branch): early_move_refusal. Verdict: holds with changes

Homes found: `early_move_refusal` 486-502; header 341-354; `facts_of` 1256-1273 builds each fact from `presses[q].rule`, `act_number`, `read_after_chords`, `final_ends`, `end_movers`; `phrase_changes_side` at 1351-1352 from `ReplayChord::is_sp_phrase_end` and `changes_side` (1251-1255, built on `judged_inside`, 504); the refusal reasons are used at 1331, 1344 and 1353 as the finder says.

Engine comparison the finder left open, now read. `judged_inside(span, t)` is `t > start_ms && t <= end_ms`. Engine end edge: `core::after_sp_end` is `chord_tick > end_tick` and `paid_by_sp_walk` is `offset <= 0` (`core/backend_value.h:28,34`), so the end edge matches (inclusive). Engine start: `replay.cpp:150` opens an activation's window for `row.tick >= wins[].act_tick` (inclusive, by tick), where the tool's start is strict in milliseconds and is the judged time of the activation chord's press; they differ on a chord at exactly that time, and I did not show whether any chord can sit there (the tool refuses to move an activation chord).

Engine owner of "inside SP" by its own words: `core::paid_by_sp` (`backend_value.h:60-66`, "The one yes/no for 'inside SP'"), which also pays a backend row within the leeway after the end and prices a chord after a squeezed-out chord as 0. `judged_inside` ignores both. Input where they differ: a non-squeezed chord at 0 < offset < leeway after the end: engine yes (counted backend), `judged_inside` no. Per `common.md` the leeway is a backend rule, not a second end; I do not call this a split, and I have not shown the two answer the same question (the tool's header says "paid inside ... after the activation's own press and no later than its end (SP-29)"). The tool avoids the leeway case by comparing with the engine's own `paid_by` (`pay_changes`, 514-516).

The finder's claim that no user ruling backs the reason list: I found none (D322 Q16 does not mention it); a search that finds nothing is not proof.

Splits: none shown. Open: the start-edge difference (tick inclusive vs ms strict) and the leeway row need a chart with a chord on the press time or inside the leeway.

## F2-branch-05 (K5/K3, branch): pay_changes and overage. Verdict: holds

Homes found: `pay_changes` 506-520, use at 1529-1545, header 381-388 ("The points are the chord's Star Power value, the sum of its gems' ReplayNote::sp_points: what core::backend_row_value pays a chord that is not the squeezed-out one"). It reads `ReplayNote::sp_points` (`replay.h`: "what this note contributes to the chord's doubling; reported whether or not the chord is under Star Power"), not `backend_row_value`. `backend_row_value` returns 0 after the squeezed-out chord, `sqout_sp_points` on it, and `sp_points` before it (`backend_value.h:44-49`). The tool's sum equals the engine's only for a chord before the squeezed-out one. The comment says so. Input where they differ: a moved chord that is the squeezed-out one, or after it. Whether such a chord can be moved by this code is open (needs the `squeezed_out` flag read in `facts_of`; `early_move_refusal` refuses a squeeze press, which covers the squeezed-out chord itself, not chords after it). The finder's note that this belongs to F3 stands.

## Side notes in F2-branch

- SN1 (loops at 1413-1431 and 1475-1494 call the refusal with the floor only for presses that have one; moved chords are `checked`, 1280): holds. 1488 passes `p.judge_after_ms`, set only at 1459 for banded presses with a link; `place_chord` sets `checked = true` at 1280.
- SN2 (`play_chart.py` comment at 623-627, "which the schedule never writes"): holds. The guarantee is true by reading and is enforced by the C++ at 1442 plus the band construction (every band ends at or before its window's back edge, 165-176). The comment points at a behaviour, not at a function, as the finder says.
- SN3 (`press_schedule.ts` not changed, floor reaches the TS only through the band): holds for the first half (`git grep -i "judge_after\|floor" a1f07c97 -- tools/ch_mcp` finds only unrelated test text); the second half I did not read. Open: how `press_schedule.ts` picks a frame in a strict-start band.
- SN4 (TM-50 comments "three", cited by name): holds with changes. The branch names TM-50 in comments at `replay_schedule.cpp:373`, `:1197`, and `replay_schedule.h:289, 298, 316, 435`, and `play_chart.py:180`, seven places, not three. None cites a line. The finder's other half, that the page's TM-50 text mentions the press-order cases, is vague; the page (f70b623ac, lines 363-371) describes the one-pad two-window walk and caveat 3 (same clock).

## Count

Verdicts: 12 (F2-main-03, F2-main-04, F2-main-05, F2-branch-01, F2-branch-02, F2-branch-03, F2-branch-04, F2-branch-05, SN1, SN2, SN3, SN4). The batch has 8 candidates and 4 side notes, so 12 matches.

Tally: holds 6 (F2-main-03, F2-branch-02, F2-branch-05, SN1, SN2, SN3); holds with changes 6 (F2-main-04, F2-main-05, F2-branch-01, F2-branch-03, F2-branch-04, SN4); does not hold 0.
