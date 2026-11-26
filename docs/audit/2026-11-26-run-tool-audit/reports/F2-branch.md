# F2-branch: when a press may be judged (ref branch a1f07c97, its own change only)

Task RTA-F2-branch, agent a033173925ff0bba2. All claims are "by reading"; nothing was run. The branch's change is `git diff 743bbddec...a1f07c97 -- tools src`.

## Stop notes first

1. The brief says main (743bbddec) has `src/core/pad_order.h`. It does not. `git show 743bbddec:src/core/pad_order.h` fails, and `git merge-base --is-ancestor 58c427443 743bbddec` is false. The owner landed at 58c427443 (and aa1f29fe1) and is on the current main tip (629b56975), after the pin. I read it with `git show 58c427443:src/core/pad_order.h` and `.cpp`. common.md says the pin moved because pad_order.h landed; the pin 743bbddec is on the wrong side of it.
2. No result here contradicts the user's words. The D322 Q16 quote is below.

D322 item 1 (decisions log, line 1858): "Q16, the far-press refusal (L56). `far_press_refusal` refused a press inside the nearest earlier same-pad chord's window whether or not that note was hit ... Sides: (a) follow TM-50 exactly: refuse a press only when an earlier note on its pad, whose window holds it, will still be unhit when it lands (no press for it, or its press sent later), and drop the later-note branch; (b) keep the stricter rule. The user chose "Follow TM-50 (Recommended)", which is (a)." This covers how much to refuse. It says nothing about moving a press early, flooring a band, or spacing moved notes.

## What pad_order.h answers (the owner)

`same_pad(a, b)`: "Whether two drum notes are on one pad. The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." `hit_before(chords, chord_place, after_tick)`: "The notes the game must hit before a press on a chord's pads can hit that chord: every note of an earlier chord that shares a pad ... and sits after `after_tick`". Header: "This file is the one home of the rule in Hydra." It works on chart notes and ticks. It has no press times, no windows in ms and no player sends.

## Candidates

### F2-branch-01 (C14): same_pad_floor, floored_band, judge_after_ms (C++ and Python `_floored`/`_after_floor`). Kind K5 (second owner of "which earlier same-pad notes come first") with K4 (TM-50 as a rule on a band) and K3 (none new).

Homes:
- `tools/replay_schedule.cpp:424-447` `same_pad_floor`: comment "The same walk back as far_press_refusal's." Question: which earlier chord's press on a shared pad may be judged latest at or after this band's start. The pad test is `std::find(before.chart_pads..., pad)` over `Pad = pair<NoteColor,bool cymbal>` (header :262), not `same_pad`/`lane_bit`.
- `:449-452` `floored_band`; `:454` `band_empty`; header :309 "`band` judged strictly after `after_ms`".
- `:1386-1462` (use), `:1459` sets `p.judge_after_ms`, `:1523` writes it to the file.
- `tools/ch_probe/experiments/play_chart.py` `_floored` (branch :605) "(floored_band in tools/replay_schedule.cpp)", `_after_floor` (:617), uses at :565, :634-637, :657-660, :683-689, and the `judge_after_ms` field (:210, :375). Python copies the floor rule from the C++.
- Engine homes: `core/pad_order.h` `same_pad`, `hit_before` (quoted above). Also `core/note_window.cpp:23` `window_side_ms`, which the walk's stop test uses through `window_side_ms(nullopt, nullopt)`.

Does pad_order.h answer it? Partly. "Do two notes share a pad" and "which earlier notes must be hit first" are its questions. The C++ asks the first through its own `Pad` equality and the second through its own backwards walk with a time cutoff (`band.from_ms - before.ms > widest_side`) instead of `hit_before`. So pad sharing and chart order are split: found owner, not called. "Latest time the player's press of that earlier chord may be judged" has no owner in core: the engine does not know the player's sends. Searched `src/core`, `src/app`, `src/ui`, `tools` for `pad_order`, `hit_before`, `same_pad`: only core/model.h, pad_order.{h,cpp} on main. No tool calls them.

Table (by reading):

| Input | Answer |
|---|---|
| No earlier same-pad chord whose window meets the band | `nullopt`, band unchanged |
| Earlier chord's press `s.to_ms` below `band.from_ms` | skipped (:442), no floor |
| Earlier chord has no press on the pad | skipped (:442 `!pressed_ms`); far_press_refusal treats the same case as a refusal (:411) |
| Floor exactly equal to `band.from_ms` | `floored_band` keeps `after_ms < from` test, so equal moves the start up, strict (:450) |
| Floor at or past `band.to_ms` | `band_empty` true if strict and `from >= to`; C++ refuses the chord (:1442-1448), Python `_floored` returns None and `_after_floor` plays it in the window after the floor with `no_frame_in_band` (raises if floor >= window back edge) |
| Several earlier chords | latest floor wins (:443) |

Splits (each its own line):
- S1: C++ band_empty on a floored band refuses the chord (:1442-1448); Python `_floored` None goes to `_after_floor` and still presses (play_chart.py :617-627). Same question, two answers for a band with no room. The Python comment says "which the schedule never writes" only for floor >= window back edge.
- S2: pad equality in the schedule (`Pad` pair) vs `core::same_pad` (`lane_bit`). Same question, two homes, agree today only if `lane_bit` separates exactly colour plus cymbal flag (core/model.cpp:104-116: kick is2x, otherwise cymbal flag); not read through.
- S3: "an earlier chord with no press on the pad": `same_pad_floor` skips it, `far_press_refusal` refuses on it.

### F2-branch-02 (C14, C13 touched): far_press_refusal with `judge_after_ms`. Kind K4 (TM-50 refusal), K2 with S3 above.

Homes: `replay_schedule.cpp:373-422`, comment "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note"; the branch adds the parameter (:381) and line :412 `if (pressed_ms && judge_after_ms && *pressed_ms <= *judge_after_ms) continue;`. Header :283-292 cites "TM-50 ... followed as D322 item 1 rules". The call at :1488 passes `p.judge_after_ms`; calls at :1361 and :1417 pass none.

D322 Q16 covers: refuse only when the earlier note will still be unhit; drop the later-note branch. The new `judge_after_ms` skip is a consequence of the floor (a press floored past an earlier chord's press is safe) and is covered by no quote. Does pad_order.h answer it? No: it has no press times. Edge rows: `pressed_ms == from_ms` is refused (`*pressed_ms < from_ms` is strict, :411); `pressed_ms == judge_after_ms` is safe (`<=`, :412). Those two edges lean opposite ways because the floor is strict.

### F2-branch-03 (C15): chain_judge_times / ChainSlot. Kind K3 (equal spacing) and K5.

Homes: `replay_schedule.cpp:464-484`; header :316-339. Quote: "Every press gets the same room ... the user's equal split (band_middle_ms)". It cites the user's equal split from the squeeze ruling (D320 item 1, Q9: "a squeeze's need is split equally", per the plan's list). That ruling is about the two presses of one squeeze, not about spacing a run of earlier chords moved for TM-50; reading it as covering this is a stretch and I report it as unconfirmed. No other home: searched `src/core` and `tools` for equal-room logic; the squeeze one is `equal_room_lead_ms` (`replay_schedule.cpp:152`, same file, a different quantity: it splits room between an anchor and a squeeze press). Engine owner: none; pad_order.h gives which notes, not when.

Table:

| Input | Answer |
|---|---|
| Empty slot list | empty list (:465) |
| Room 0 does not fit | `nullopt` (:477) |
| Room halves to a value not above 0 | `nullopt` (:480) |
| Slot `to_ms` equal to placed time | inside (`t > to_ms` refuses) |
| Two slots whose times collapse to the same double at room above 0 | refused (:472, strictly after) |
| `target_to_ms - t == room` | fits (`>=`, :475) |

The 200-step halving and the tolerance it ends at come from `last_lead_that_fits` (:121-129), shared with the squeeze split.

### F2-branch-04 (C15): early_move_refusal. Kind K3/K4, K2 with a squeeze rule.

Home: `replay_schedule.cpp:486-502`; header :341-354 "What stops an earlier chord's press from moving early: each fact by which its time changes Star Power itself". Each reason restates a fact the schedule already derived (`rule`, `activates`, `end_read`, `on_end`, `moves_end`, `phrase_changes_side`), built in `facts_of` (:1256-1273) from `presses[q].rule` strings, `act_number`, `read_after_chords`, `final_ends`, `end_movers`. `end_movers` reads `Activation::end_anchor_tick` (engine). `phrase_changes_side` reads `ReplayChord::is_sp_phrase_end` and `judged_inside` (:504, the schedule's own "start < t <= end" test, SP-29 cited). Engine owner of "is this chord paid inside an activation": `core::backend_row_value`/`after_sp_end` (core/backend_value.h, named by pad_order.h and the header :386); the schedule's `judged_inside` is its own copy of the edge, with a strict start (`> start_ms`) and inclusive end (`<=`). Not read against `after_sp_end` in full; marked by reading only. This reason list has no user ruling behind it that I found; D322 Q16 does not mention it.

The refusal itself, "the later chord is refused with the reason" (:1331, :1344, :1353), is the same K2 line as S1: a press that cannot be placed is refused here, while Python plays a no-room floor.

### F2-branch-05 (C14/C15 neighbour, not a scout id): pay_changes and overage

`replay_schedule.cpp:506-520`, `:1529-1545`. Header :381-388: the points are "what core::backend_row_value pays a chord that is not the squeezed-out one". Reads `ReplayNote::sp_points` instead of calling `backend_row_value`; a chord that is the squeezed-out one would be priced differently. Belongs to F3 (C18, C19). Noted here because it is the cost of the TM-50 moves.

### F2-branch-06: MeasureCount::ticks_at and end_at_lead_ms (src/core)

The branch adds engine code: `core/timing.cpp` `MeasureCount::ticks_at`, and `end_at_lead_ms`/`step_end_at_lead_ms` in `core/squeeze_rating`. These serve the end's position (F1), not this family. Not examined.

## Scout lines

- C11 (first_judge_ms/last_judge_ms, "equal is inside", TM-27): not on the branch's change. The branch only calls them (new uses at :286-287 of the diff, `same_pad_floor` and `ChainSlot`); the functions at :308-309 are unchanged.
- C12 (band edge rule in C++, Python, press_schedule.ts): touched. The branch adds `floored_band` and `_floored` with the strict start. `press_schedule.ts` has no change in `git diff --stat -- tools/ch_mcp` (empty); `git show a1f07c97:tools/ch_mcp/agent/press_schedule.ts` has no `judge_after`/`floor` match, so the TS picker does not read the floor. See F2-branch-01.
- C13 (far_press_refusal): touched. See F2-branch-02. Range test and D322 text above.
- C14 (same_pad_floor, floored_band, judge_after_ms, `_floored`, `_after_floor`): found, F2-branch-01 and 02.
- C15 (chain_judge_times/ChainSlot, early_move_refusal): found, F2-branch-03 and 04.
- C16 (sqout/sqin fallbacks): not on the branch's change (the diff has no changed line naming them).
- C17 (press_groups order, squeeze_out_inside_groups refusal): not on the branch's change.

## Side notes

- `replay_schedule.cpp:1413-1431` and `:1475-1494`: the after-pass loop calls `far_press_refusal` with the floor only for presses that have one; chords moved by `move_in_order` are checked with `checked = true` (:1280).
- `play_chart.py` comment at branch :623-627: "which the schedule never writes" asserts a schedule guarantee that C++ `band_empty` (:1442) enforces in a different place; a pointer to behaviour, not to a function.
- `tools/ch_mcp/agent/press_schedule.ts` was not diffed by the branch, so a file written with `judge_after_ms` reaches the TS picker with the floor applied only through the band the Python sends. Not read further.
- `docs/clone-hero/03-timing.md` TM-50 text mentions the press-order cases; the branch's three "TM-50" comments (:373, :1197, header :316) cite it by name, not line.

## Homes not reached

- `play_chart.py` between branch :540-600 and :690-760 (how `retime_from_end` and `play_chords` consume the floored press) was seen only by grep and the diff head.
- `core/backend_value.h` `after_sp_end` against `judged_inside`: not compared.
- Branch tests (`tools/ch_probe/tests/test_play_chart.py`, replay schedule tests): not read.
