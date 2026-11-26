# F1 on main (pin f70b623ac; code read at 743bbddec, which differs in src and tools only by pad_order.h and a model.h comment, outside F1)

Task RTA-F1-main, agent acd854c512f4facc0. Every claim is "by reading"; nothing was run. Ref `main` throughout.

Read: brief-preamble, common.md, finder.md, the plan's kinds, families and read-first sections, scout-candidates.md, D319 items 2 and 3, D320 Q9, D353. Code: tools/replay_schedule.cpp lines 1-270, 365-460, 560-1050; play_chart.py 340-630, 960-990, 1330-1370; engine.py `sp_end`; sp_compare.py `_check_end_chord`, `press_reach`, `_landed_chord`; press_schedule.ts (grep for ends and retime); game_tools.py `activation_end_lines`; engine model.cpp 700-850, squeeze_rating.cpp 1-200, note_window.cpp 60-160, backend_value.h.

Not read: the ADRs, the older plans, the session cards, the rest of play_chart.py and press_schedule.ts outside the F1 lines.

## F1-main-01 (scout C01) the end's shift by the anchor's lead. K1, by reading.
Homes: replay_schedule.cpp:104 `anchor_end_shift_ms`: "How far an anchor judged `lead_ms` off its chord's time moves the end ... The one place the end's shift is worked out". Engine: note_window.cpp:67 `scaled_anchor_ms(anchor_side, ratio) = anchor_side * ratio`, used by `squeeze_window_ends` (:130) as `frontend_effective_ms`. Same product (ratio times the ms an anchor moves). The engine's input is the anchor's whole side; the tool's is the chosen lead. The tool takes the ratio side from the engine's `transfer_side`; the multiply and the sign by Press are the tool's.
Table: lead 0 gives shift 0 (both). Early anchor gives -r*L, late +r*L (the engine function has no sign). Ratio exactly 1 gives shift = lead.
Split: none shown.

## F1-main-02 (C02) moving_side and moving_ratio. K1, by reading.
replay_schedule.cpp:91,93 forward to `transfer_side` (note_window.cpp:89). Pure forwarding, no second answer. One value for many: `moving_ratio(g)` reads g.anchor_press; `anchor_lead_ms` refuses an anchor that is both early and late (:169-174), so one press per anchor. Line :224 uses `need->anchor_press` with each squeeze's own read ratio.

## F1-main-03 (C03) the equal-room split. K1 and K2 candidate, by reading.
Homes: replay_schedule.cpp:109-122 `equal_room_lead_ms`, comment: "both presses of a squeeze keep the same room, the user's 'it can be split equally' ... L = (side_a - side_s + gap) / (1 + r)". Engine: note_window.cpp:69 `squeeze_safe_ms = anchor_side*ratio + squeeze_side - needed` (the schedule calls it at :669 for `safe_ms` and `feasible`). Ruling D320 Q9 (fix-decisions.md:1845): "Hydra's rated need is split equally between the two presses".
- Algebra: the tool's per-press room is side_a - L = (r*side_a + side_s - gap)/(1+r) = engine safe_ms / (1+r). So the tool's rooms are non-negative exactly when the engine's safe sum is. The schedule keeps both: rooms from its own formula (:153,156), `feasible` from the engine (:691). Not run on a chart.
- Split line (two derivations of the need): the tool's `gap` is recomputed from the end's ms and the chord's ms (:120, 634). The engine's "needed" is `SPSqueeze::difficulty()` = `squeeze_difficulty(kind, offset_ms)` (model.h:302, "a SqIn's offset, or a SqOut's offset negated"), the stored search offset. They agree only if the stored offset equals chord ms minus end ms. The tool does not check. No differing answer shown on a chart.
- Steady tempo only: the formula assumes one ratio; `anchor_lead_ms` refuses when the move crosses a steady span instead of recomputing (see 04).

## F1-main-04 (C04) anchor_lead_ms refusals. K3, by reading.
replay_schedule.cpp:162-235. The tool's own rules: (1) early and late on one anchor refused; (2) lead below 0 refused (:192, "Below zero the split would judge the anchor past its own time the other way, where the ratio it rests on does not hold"); (3) lead or lead*r past a steady span refused (:206-215); (4) the read end's span refused (:220-233). The engine owns the spans (`steady_spans`, squeeze_rating.cpp:148), which the tool calls; the strict `moved > span` compare and the choice to refuse are the tool's. I found no ruling for refusing instead of recomputing across a tempo change. Searched fix-decisions.md D318-D339 for "steady", "equal", "read end"; found only Q9 (split) and Q17 (line 1859, a press moved earlier).
Edge rows: lead exactly 0 returned (plain press); moved equal to span allowed; null span allowed.
One value used for many: with several squeezes on one anchor the largest lead wins (:177-183) and every other squeeze is split at that lead (:662), not at its own equal-room lead, so their two rooms are no longer equal. The engine gives each squeeze its own need.

## F1-main-05 (C05) read-to-own conversion. K2 candidate across C++ and Python, by reading.
Homes: C++ `end_conversion` :237 (`own/read` per side, scales from engine `step_transfer_scale`, squeeze_rating.cpp:25) and `read_at_own_ms` :241-246, comment "The player's sum (retime_from_end in play_chart.py), solved for the read". Python `own_end_now_ms` play_chart.py:428-436: "Every number in the sum is the file's; the schedule worked out the conversion". One sum written twice (C++ solves for the read, Python for the own end). Side pick: C++ by `own_ms >= own_stored_end_ms` (:244), Python by `read_end_ms >= read_stored_end_ms` (:434). Same answer while factors are positive.
Edge rows: read equal to read_stored gives own = own_stored (no move); own equal to own_stored gives read = read_stored; early and late factors differ, so a move across the stored point is piecewise.
Question the code does not answer: own/read equals the true ratio of the two ends' movement only if both ends move with the same anchor lead. For a squeeze press the own end's anchor is `squeeze_anchor_tick`; the read is `step_on(act, anchor chord tick)` with that step's own scale (:640-645, :738), whose anchor is `end_anchor_tick` of that step. Nothing checks it equals chord x. If the step on the chord is a Collected one (anchor is an earlier clamp), the read end does not move with x, yet `read_plan` (:749-751) shifts it by x's lead. Not shown on a chart.

## F1-main-06 (C06) step_on and end_anchor_tick. K2 candidate, by reading.
Homes: replay_schedule.cpp:566-573 `step_on`: "The step whose end the player reads after the chord at `tick`: the last step on that chord, the end in force after it". Engine model.cpp:797-801 `end_anchor_tick`: "D1: an end is measured from the note whose timing moves it, the latest clamp at or before the step that set it, else the activation". Engine `meter_bars_at` (model.cpp:733-749): "the one in force is the last one reached". Three step pickings: equal tick (tool), latest clamp at or before (engine anchor), last reached (engine meter).
Table: two steps on one tick: tool takes the last; `end_anchor_tick(s)` takes the clamp at or before s. A chord with no step on it: tool refuses (:733 "has no SP-end step on chord"); `meter_bars_at` uses the earlier step. No chart shown where it matters.

## F1-main-07 (C09) band copies in Python. K1, by reading.
C++ replay_schedule.cpp:126-139 `band_middle_ms`, `end_band`, `late_gem_band`. Python play_chart.py:395-403 `end_band`, `band_middle_ms`; 576-607 `_ending_at`, `moved_band`. Same rules: upper edge min(end, last judge); late gem lower edge strict at the end; middle (from+to)/2. Python adds the empty cases (own end before the front edge; strict end at or past the back edge): no band, aimed at the edge, `no_frame_in_band`. C++ `end_band` returns a band with from > to in the first case and marks nothing there (what checks it is past line 1050, not read).
Edge rows: end equal to front edge: Python band [f,f], non-empty. End equal to back edge, strict: Python empty (:599 `>=`). End past back edge, non-strict: both clamp to the back edge.

## F1-main-08 (C10) fallback thresholds. K3 and an edge split, by reading.
C++ :963 `if_end_after_ms = read_at_own_ms(link, sqout_fallback_after_ms(...))` (comment :957 "once the own end reaches the window's back edge the late gem's band is empty") and :983 `if_end_before_ms` ("once the own end is before the window's front edge"). Python :538 `read_end_ms > if_end_after_ms`, :546 `read_end_ms < if_end_before_ms`; docstring "A read end equal to a threshold keeps the press."
Split line: squeeze-out late gem, read exactly at the threshold, so own end equals the back edge. The C++ comment says "reaches" (empty band), and Python `moved_band` (:599) already gives that press no band, aimed at the back edge, with `no_frame_in_band`. The fallback test uses `>`, so the join or end-band action does not fire and the press goes as `retimed=RETIMED_LATE` with no band (:545). Squeeze-in at the front edge is consistent (band [f,f] non-empty, `<` does not fire). No ruling found for the edge (D319 Q8 is about frame lateness only). The threshold values are window edges (TM-27, :248), not tool numbers; the unruled part is which side of the edge.

## F1-main-09 which chord is the last one paid inside Star Power, compare side. K2 candidate, by reading.
Homes: engine backend_value.h:28,34 `paid_by_sp_walk(offset_ms) = offset_ms <= 0.0`, `after_sp_end(chord_tick, end_tick) = chord_tick > end_tick`, comment "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)". sp_compare.py:571-596 `_check_end_chord`: "The game's is the last chord whose first press (press_reach) is at or before the game's end time; Hydra's is the last chord its score JSON marks `in_sp`" (D319 item 2, Q7). The compare's game side tests the chord's earliest planned press time against the game's stored end; the engine side tests chord time. Both inclusive. No leeway involved, so the one-end ruling holds. Different input (press time against chord time); no chart shown where they differ. F4 may own it.

## F1-main-10 (C08, main part) how the player reads the live end. by reading.
play_chart.py:975-983 and :1343-1351: after a head press whose `planned_end_ms` is set, `read_sp_end()` (engine.py:193, the game's stored end in song seconds, None when the active byte is clear) goes through `C.s_to_ms`, then `retime_from_end(rest, chord.index, end_read, chord_lanes)`. None gives `NO_ACTIVATION_READ` and presses stay (:1348). `_in_read_range` (:439) tests the schedule's `read_range_ms` (null side open), which the schedule writes from `steady_spans` (:791-792), inclusive both ends; `anchor_lead_ms` allows `moved == span`, so the two agree on the edge.

## Scout lines
- C01 found: F1-main-01.
- C02 found: F1-main-02.
- C03 found: F1-main-03.
- C04 found: F1-main-04.
- C05 found: F1-main-05 (`own_end_now_ms` is at play_chart.py:428, as said).
- C06 found: F1-main-06 (code differs; no chart shown).
- C07 not reached: branch only.
- C08 main part found: F1-main-10; the branch parts not reached.
- C09 found: F1-main-07.
- C10 found: F1-main-08 (thresholds at play_chart.py:538 and 546).
- N1 found: docs/clone-hero/05-star-power.md:365 cites `kFrameMs` (replay_schedule.cpp line 37) and `kJudgeEarlyMs` (line 42). `git grep` for both at 743bbddec in src and tools finds none; replay_schedule.cpp:18-24 says "The schedule keeps no millisecond value of its own". K6.
- N2 found: 05-star-power.md:295 names `SongTiming::sp_end_ms` in src/core/timing.cpp line 340 and `activation_initial_end_times` in src/search/graph.h line 167. timing.cpp:340 holds `SongTiming::display_tick_at_ms`-area code, with no `sp_end_ms` in src; `activation_initial_end_times` is at graph.h:179. K6. The engine's own words for where SP ends: `Activation::window_end_tick` and `deact_tick` (model.cpp:722-731), read by preview_view.cpp:435.

## Side notes
- play_chart.py `end_band` (:395) and replay_schedule.cpp `end_band` (:132) share a name and do different jobs (dict builder against band maker).
- squeeze_rating.h header says the schedule tool reads `stored_scale` and `squeeze_multiplier`; the tool also calls `step_transfer_scale`, `steady_spans`, `squeeze_window_ends`, `end_anchor_tick`, `squeeze_end_step`. The header understates (K6, mild).
- press_schedule.ts holds no SP end rule; it carries `end_read_after` and the retime (lines 74, 126, 511, 807, 907). Its band edge rules belong to F2.
- kit_tools.py, bot_run.py, sp_tools.py hold no end rule. game_tools.py:272-310 prints planned against game end; kit_tools.py:693,851 passes `end_read_after`.

## Homes not reached
The branch ref; the ADRs; the session cards; the older plans; replay_schedule.cpp 270-365 and 454-560 and everything after line 1050 (press_groups, far_press_refusal, the room and far-press checks); play_chart.py outside the lines named; the live and stall code.
