F2 ledger: 46 rows, covering 17 candidate ids (F2-main-01 to -05, F2-branch-01 to -06, F2-wave2-01 to -06).
Of the 46: 17 candidate rows, 16 split rows, 13 side-note rows.

### L-F2-001
- Source: F2-main-01, verifier V04
- Ref: main
- Kind: K1
- Verdict: holds
- What: The tool rebuilds each chord's window side from its own copy of the chord times, although the engine's chord list already holds the same sides.
- Homes: tools/replay_schedule.cpp:465 (main); tools/replay_schedule.cpp:496-499 (main); src/core/note_window.cpp:61 (main); src/core/note_window.h:62-69 (main)
- Differ at: none shown
- Changes: none to the claim. The verifier settled the finder's open item by reading: src/core/replay.cpp:116 sets ReplayChord::ms from timecode.ms() in the same order as chord_times (src/core/note_window.cpp:50-61), so the two lists hold the same numbers.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-002
- Source: F2-main-02, verifier V04
- Ref: main
- Kind: K2/K6
- Verdict: holds with changes
- What: The C++ tool, the Python player and the TypeScript picker each decide whether a press time on a window or band edge counts as inside, and no engine function makes that call.
- Homes: tools/replay_schedule.cpp:248-250 (main); tools/replay_schedule.cpp:327-332 (main); tools/replay_schedule.cpp:128-139 (main); tools/replay_schedule.h:106-107 (main); tools/replay_schedule.h:111-113 (main); tools/ch_probe/experiments/play_chart.py:439-448 _in_read_range (main); tools/ch_probe/experiments/play_chart.py:576-588 _ending_at (main); tools/ch_probe/experiments/play_chart.py:591-607 moved_band (main); tools/ch_mcp/agent/press_schedule.ts:294-304 (main); tools/ch_mcp/agent/press_schedule.ts:56-60 (main); src/core/note_window.h (main; gives the window side and no in-window test)
- Differ at: none shown on this row. The own-end-on-back-edge case is split out as L-F2-003.
- Changes: (1) The finder cites only TM-27. The verifier says TM-25 (docs/clone-hero/03-timing.md:335, main) states the rule: "A note counts as missed only when the clock is strictly later than its window end, and a press is valid up to and including the window end." TM-25 is labelled "Proven in the game's code". TM-26 (line 347) reads as inclusive on both sides. (2) The finder's search that found no window_side in src was wrong: window_side_ms is in src/core/note_window.h:51, and the tool calls it at tools/replay_schedule.cpp:338. (3) These are not splits, because each answers a different question: src/core/squeeze_rating.cpp:277-307 (timing_tiers and tier_for, each edge inclusive, D48 Q3), src/core/note_window.cpp safe_is_short (safe_ms < 0.0), and tools/ch_probe/experiments/sp_compare.py:332 _inside. (4) moved_band's >= applies only to a strict band, the late gem's.
- Words: none. The verifier checked page text (TM-25 line 335, TM-26 line 347, TM-27 lines 353-361) and commit 198171f45; none is a user quote, and the commit message holds no user words for either side.
- Open: needs a run that puts the own end on the back edge to one bit.
- Engine pay home: no

### L-F2-003
- Source: F2-main-02 split 1, verifier V04
- Ref: main
- Kind: none given (split of K2/K6)
- Verdict: holds
- What: With an own end exactly on the late gem's back edge, the C++ comments say the gem is empty and paid inside, but the Python fallback test does not fire, so the gem goes out late with no band.
- Homes: tools/replay_schedule.cpp:252-253 (main); tools/replay_schedule.cpp:957-963 (main); tools/ch_probe/experiments/play_chart.py:538 (main); tools/ch_probe/experiments/play_chart.py:545 (main; retimed = RETIMED_LATE); tools/ch_probe/experiments/play_chart.py:599 (main; moved_band >=)
- Differ at: an own end exactly equal to the late gem's back edge. The C++ comments and moved_band say the band is empty. The fallback test (strictly after) does not fire, so the row is retimed=late with no band.
- Changes: The verifier found that this equal case was chosen and tested in commit 198171f45 (2026-11-22, session b76a5e05), which added moved_band's >= branch and a test. The fallback's > is older (ea4d247e3, 2026-11-08). The C++ "reaches" comments are from 9e9ffd33c (2026-11-21). No user words for either side were found in the commit messages.
- Words: none
- Open: needs a run that puts the own end on the back edge to one bit.
- Engine pay home: no

### L-F2-004
- Source: F2-main-03, verifier V05
- Ref: main
- Kind: K5/K4/K6
- Verdict: holds
- What: The tool's far-press refusal uses its own pad test and its own walk, and never calls the engine's pad-order owner, which answers which earlier chart notes must be hit first.
- Homes: src/core/pad_order.h same_pad and hit_before (main; header: "This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra"); src/core/pad_order.cpp same_pad (main); src/core/model.cpp:108 lane_bit (main); tools/replay_schedule.cpp:320-361 far_press_refusal (main; its comment starts at :314); tools/replay_schedule.cpp:1035-1056 call (main); tools/replay_schedule.h:228 Pad (main); tools/ch_probe/experiments/play_chart.py:137 _KEY_FOR_PAD (main); src/core/model.h:75 comment naming same_pad (main)
- Differ at: a Red or Kick note with the cymbal flag set. lane_bit gives the plain note's pad, while the tool's Pad pair and Python's key give a different pad. The verifier did not prove such a note can exist.
- Changes: The verifier read lane_bit, which the finder had not: Kick 0x1 whatever its 2x flag, Red 0x2 whatever its cymbal flag, and Yellow, Blue and Green by cymbal flag. The verifier says Chord::apply_cymbal (model.cpp:307) sets the flag without checking the colour, so it did not prove no such note exists. The far_press_refusal function starts at :320 (its comment at :314), not at the finder's :314. The verifier confirms D322 Q16 does not cover equal clocks, as the finder said.
- Words: docs/audit/2026-10-03-fix-decisions.md:1858 (D322 Q16). The verifier quotes it: "refuse a press only when an earlier note on its pad, whose window holds it, will still be unhit when it lands (no press for it, or its press sent later) ... The user chose "Follow TM-50 (Recommended)", which is (a)." The verifier says it covers how much to refuse, not equal clocks. Under ## Confirmed: not stated by the verifier.
- Open: needs a chart or the parser read for a cymbal marker on a red note.
- Engine pay home: yes

### L-F2-005
- Source: F2-main-03 split 1, verifier V05
- Ref: main
- Kind: none given (split of K5/K4/K6)
- Verdict: does not hold
- What: Pad identity is asked three ways (lane_bit through same_pad, the schedule's Pad pair, and Python's _KEY_FOR_PAD), and the verifier found the three agree on every input it checked.
- Homes: src/core/model.cpp:108 lane_bit (main); tools/replay_schedule.h:228 Pad (main); tools/ch_probe/experiments/play_chart.py:137 _KEY_FOR_PAD (main)
- Differ at: only a Red or Kick note with the cymbal flag set. lane_bit gives the plain note's pad; Pad and the Python key give a different pad.
- Changes: The verifier's words: "Not a split on found inputs."
- Words: none
- Open: needs a chart or the parser read for a cymbal marker on a red note.
- Engine pay home: yes

### L-F2-006
- Source: F2-main-03 split 2, verifier V05
- Ref: main
- Kind: none given (split of K5/K4/K6)
- Verdict: holds
- What: Two places say where Hydra's home for TM-50 is, and they disagree: page 03 says there is no owner in src/, while pad_order.h says it is the one home.
- Homes: docs/clone-hero/03-timing.md:369 (main); src/core/pad_order.h header (main)
- Differ at: none shown. The two claims are about where the rule lives, not about one input.
- Changes: The verifier adds that the page line also says the schedule refuses when the earlier press is "at the same clock or later", which matches the < test in the code.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-007
- Source: F2-main-04, verifier V05
- Ref: main
- Kind: K3/K6
- Verdict: holds with changes
- What: The schedule's two fallbacks say what a squeeze press does when the read end leaves its late gem or its squeeze-in no room, and their comments cite plan question 3 for that choice.
- Homes: tools/replay_schedule.cpp:254-258 sqout_fallback_after_ms and sqin_fallback_before_ms (main); tools/replay_schedule.cpp:957-973 squeeze-out branch (main); tools/replay_schedule.cpp:975-987 squeeze-in branch (main); tools/ch_probe/experiments/play_chart.py:523-550 retime_from_end (main); docs/superpowers/plans/2026-11-08-player-freak-fixes.md:86 (main); docs/superpowers/plans/2026-11-08-replay-press-schedule.md:158 (main)
- Differ at: the squeeze-in fallback. The cited plan text says press the chord plain at kPressLeadMs early, with threshold chord.ms - side_ms + kSpEndLeadMs + kJudgeEarlyMs (the verifier cites "plan line 85" without naming the file). The code writes aim_ms 0.0 at the chord's own time, with a threshold at the window's front edge (first_judge_ms, through read_at_own_ms). The verifier says the comment and the code disagree, and lists this "for the record", not as a split.
- Changes: The finder said it found no text for squeeze-in in question 3. The verifier found it at docs/superpowers/plans/2026-11-08-replay-press-schedule.md:158: question 3 (a), recommended (a), "the mirror of the approved squeeze-out answer". The code comments cite "The freak-fixes plan's question 3 (a)" for squeeze-out (replay_schedule.cpp:957) and "Question 3 (a)" for squeeze-in (replay_schedule.cpp:978). The card docs/sessions/2026-11-08-6341c618.md line 47 lists the squeeze-in fallback as unanswered, with "+18 or +12 ms".
- Words: docs/superpowers/plans/2026-11-08-replay-press-schedule.md:33 quotes the user's "Yes, start it", a button label for "every recommended answer". The verifier says it covers squeeze-out only. Not under ## Confirmed: the verifier searched docs/agents/rulings/ for "retimed", "late gem" and "squeeze-in" and found no line. docs/sessions/2026-11-08-6341c618.md:47 (card) lists the squeeze-in fallback as unanswered in that session. The verifier searched the sessions index and the decisions log for "retimed=plain" and "replay-press-schedule" and found nothing.
- Open: whether a later session answered the squeeze-in fallback (the verifier searched the sessions index and the decisions log and found nothing).
- Engine pay home: no

### L-F2-008
- Source: F2-main-05, verifier V05
- Ref: main
- Kind: K2/K4
- Verdict: holds with changes
- What: The tool orders a chord's gems for pressing (activating gem first, then lowest multiplier first) and refuses a squeeze-out whose late gem pays less than an inside gem. The engine owns the priced order, but no engine function owns the player's press order.
- Homes: tools/replay_schedule.cpp:260-282 press_groups (main); tools/replay_schedule.cpp:284-312 squeeze_out_inside_groups (main); tools/replay_schedule.cpp:859-866 flagged() (main); tools/replay_schedule.cpp:77 comment "Chord::activation_note owns the pad order" (main); src/core/model.h:247-250 Chord::note_list (main; named by the verifier as the one owner of a chord's note order); src/core/replay.cpp:132 (main; lists the notes in that order); src/core/model.cpp:320-327 (main; activation note comment); docs/clone-hero/06-scoring.md SC-10 (main; "Hydra prices the best order (cheapest gem first)") and SC-38 (main; :113-119)
- Differ at: none shown
- Changes: (1) "No engine function names press order" is wrong. Chord::note_list (model.h:247-250) is "The one owner of a chord's note order", and replay.cpp:132 lists the notes in that order with each note's own price. What the engine lacks is the player's press order. (2) The phrase "owns the pad order" is in the tool's comment at replay_schedule.cpp:77, not in model.cpp. The engine's own comment at model.cpp:320-327 says the activation note is "the pad with the highest lane_bit, and the kick only when the chord has no pad". (3) The SC-38 quote is on the page: "a green cymbal before a kick and a yellow cymbal before a green cymbal", and "Whether the order is a fixed lane order, and which gem activates, was not read in the code." Its Ruling line says the player picks the order (card 56ac5b71) and that the open point is the auto-player's press order.
- Words: docs/clone-hero/06-scoring.md SC-38 Ruling line (page text) cites card 56ac5b71 for "the player picks the order". The verifier did not say whether that card is under ## Confirmed.
- Open: needs a live run (or the game's code read) to say how the game orders gems in one frame; page 06 SC-38 says that is unread.
- Engine pay home: yes

### L-F2-009
- Source: F2-branch-01, verifier V05
- Ref: branch
- Kind: K5/K4
- Verdict: holds with changes
- What: The branch adds a floor so that a press waits until an earlier same-pad press is judged. The C++ schedule and the Python player each cut the band with their own empty-band rule.
- Homes: tools/replay_schedule.cpp:424-447 same_pad_floor (branch); tools/replay_schedule.cpp:449-452 floored_band (branch); tools/replay_schedule.cpp:454 band_empty (branch); tools/replay_schedule.cpp:1386-1462 use (branch); tools/replay_schedule.cpp:1459 sets p.judge_after_ms (branch); tools/replay_schedule.cpp:1523 writes it (branch); tools/ch_probe/experiments/play_chart.py:605 _floored (branch); tools/ch_probe/experiments/play_chart.py:617 _after_floor (branch); play_chart.py:565, :634-637, :657-660, :683-689 uses (branch); play_chart.py:210 and :375 judge_after_ms field (branch); src/core/note_window.cpp:23 window_side_ms (branch; read through window_side_ms(nullopt, nullopt) at replay_schedule.cpp:428)
- Differ at: none shown. The split rows below are the places the two homes differ.
- Changes: The verifier notes that src/core/pad_order.h is not on the branch at all. same_pad_floor uses its own std::find over Pad, not same_pad. The finder's S1 compares different inputs: the C++ refusal at replay_schedule.cpp:1442-1448 acts on the planned band at schedule time, after the schedule first tries move_in_order (:1396-1405), which the finder did not mention. Python's _floored returns None on a band the run-time read has moved, which the C++ never sees. Python copies the floor rule from the C++ for the band arithmetic, as the finder said.
- Words: none. The verifier says the candidate quotes no user words.
- Open: how retime_from_end and play_chords consume a floored press at run time (the verifier read retime_from_end, _ending_at, moved_band and _plain_at, not play_chords).
- Engine pay home: no

### L-F2-010
- Source: F2-branch-01 split 1, verifier V05
- Ref: branch
- Kind: none given (split of K5/K4)
- Verdict: does not hold
- What: The C++ refuses a chord whose planned floored band is empty, while Python plays a band that the run-time read has emptied after the floor. The verifier says these are different inputs and a gap, not two answers to one input.
- Homes: tools/replay_schedule.cpp:1442-1448 (branch); tools/ch_probe/experiments/play_chart.py:605-614 _floored (branch); tools/ch_probe/experiments/play_chart.py:617-627 _after_floor (branch)
- Differ at: none shown. The verifier says there is "no input where both answer differently."
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-011
- Source: F2-branch-01 split 2, verifier V05
- Ref: branch
- Kind: none given (split of K5/K4)
- Verdict: does not hold
- What: The schedule's pad test (the Pad pair) and the engine's same_pad (lane_bit) are two homes for pad equality. The verifier found they agree on every note it checked.
- Homes: tools/replay_schedule.h:262 Pad (branch); tools/replay_schedule.cpp:674 Pad fill (branch); src/core/model.cpp:104-116 (main; the finder's range; the verifier read lane_bit at model.cpp:108 on main)
- Differ at: none shown on found inputs. The only differing input is a Red or Kick note with the cymbal flag (see L-F2-005).
- Changes: On the branch the engine owner is not present at all, because src/core/pad_order.h is not on the branch.
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-012
- Source: F2-branch-01 split 3, verifier V05
- Ref: branch
- Kind: none given (split of K5/K4)
- Verdict: does not hold
- What: An earlier chord with no press on the pad is skipped by the floor walk but refused by the far-press check. The verifier says the chord's final answer is the same (refused), so the two functions answer different halves.
- Homes: tools/replay_schedule.cpp:442 skip in same_pad_floor (branch); tools/replay_schedule.cpp:411-418 refusal in far_press_refusal (branch); tools/replay_schedule.cpp:1419 comment (branch); tools/replay_schedule.cpp:1482-1493 final loop (branch)
- Differ at: none shown. The final answer is the same.
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-013
- Source: F2-branch-02, verifier V05
- Ref: branch
- Kind: K4/K2
- Verdict: holds
- What: The far-press refusal takes a new floor argument and skips any press judged at or before that floor.
- Homes: tools/replay_schedule.cpp:373-422 far_press_refusal (branch); tools/replay_schedule.cpp:381 parameter (branch); tools/replay_schedule.cpp:412 skip test (branch); tools/replay_schedule.cpp:1488 call passing p.judge_after_ms (branch); tools/replay_schedule.cpp:1361 and :1417 calls passing none (branch); tools/replay_schedule.h:283-295 header (branch)
- Differ at: none shown. The two edge tests lean opposite ways (refused at exactly from_ms, safe at exactly the floor). The verifier calls that one strictness shown twice, not two rules.
- Changes: The finder's remark that the edges "lean opposite ways because the floor is strict" is the same strictness shown twice, not a split (the verifier). On the branch the schedule moves earlier chords early (move_in_order, :1294-1371) before it refuses. The verifier found no quote covering moving.
- Words: docs/audit/2026-10-03-fix-decisions.md:1858 (D322 Q16). The verifier says it says nothing about a floor. Under ## Confirmed: not stated by the verifier.
- Open: none
- Engine pay home: no

### L-F2-014
- Source: F2-branch-03, verifier V05
- Ref: branch
- Kind: K3/K5
- Verdict: holds with changes
- What: The chain of moved presses gives every press the same room, and it finds that room by halving until the chain fits.
- Homes: tools/replay_schedule.cpp:464-484 chain_judge_times (branch); tools/replay_schedule.cpp:316-339 ChainSlot header (branch); tools/replay_schedule.cpp:122 last_lead_that_fits (branch); tools/replay_schedule.cpp:152 equal_room_lead_ms (branch; the squeeze's own equal room, a different quantity); tools/replay_schedule.cpp:196 split_squeeze (branch); tools/replay_schedule.cpp:163 band_middle_ms (branch)
- Differ at: none shown. The verifier says the squeeze split and the chain are two implementations, each answering its own quantity, and not a split.
- Changes: The "tolerance it ends at" is wrong. last_lead_that_fits halves until the two bounds meet in a double or after 200 steps (lines 122-129). There is no tolerance.
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9): "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". The verifier says it covers how a squeeze's need is shared between its two presses. Not under ## Confirmed: the verifier searched docs/agents for "split equally" and found no hit. The card docs/sessions/2026-11-08-31e4f22f.md:31 labels the same sentence "on how a squeeze's timing is shared between its two presses".
- Open: none
- Engine pay home: no

### L-F2-015
- Source: F2-branch-04, verifier V05
- Ref: branch
- Kind: K3/K4
- Verdict: holds with changes
- What: The early-move refusal lists the reasons an earlier chord's press may not move early, and each reason comes from a Star Power fact the schedule already worked out.
- Homes: tools/replay_schedule.cpp:486-502 early_move_refusal (branch); tools/replay_schedule.cpp:341-354 header (branch); tools/replay_schedule.cpp:1256-1273 facts_of (branch); tools/replay_schedule.cpp:1351-1352 phrase_changes_side (branch); tools/replay_schedule.cpp:1251-1255 changes_side (branch); tools/replay_schedule.cpp:504 judged_inside (branch); tools/replay_schedule.cpp:1331, :1344, :1353 refusal uses (branch); tools/replay_schedule.cpp:514-516 pay_changes reads the engine's paid_by (branch); src/core/backend_value.h:28 and :34 after_sp_end and paid_by_sp_walk (branch); src/core/backend_value.h:60-66 core::paid_by_sp, "The one yes/no for 'inside SP'" (branch); src/core/replay.cpp:150 opens an activation's window for row.tick >= act_tick (branch)
- Differ at: (a) a non-squeezed chord at 0 < offset < leeway after the end: the engine pays it (a counted backend), and judged_inside does not. The verifier says the leeway is a backend rule, not a second end, so it is not called a split. (b) A chord at exactly the activation's press time: the engine's start is inclusive by tick, and the tool's start is strict in ms. The verifier did not show whether a chord can sit there.
- Changes: The verifier adds the engine comparison the finder left open. judged_inside's end edge is inclusive, matching core::after_sp_end and paid_by_sp_walk. The tool avoids the leeway case by comparing with the engine's own paid_by (pay_changes, :514-516). The finder's claim that no user ruling backs the reason list stands as far as the verifier found; D322 Q16 does not mention it. The verifier adds that a search that finds nothing is not proof.
- Words: none found. The verifier checked docs/audit/2026-10-03-fix-decisions.md:1858 (D322 Q16), which does not mention this reason list.
- Open: the start-edge difference (tick inclusive vs ms strict) and the leeway row need a chart with a chord on the press time or inside the leeway.
- Engine pay home: yes

### L-F2-016
- Source: F2-branch-05, verifier V05
- Ref: branch
- Kind: K5/K3
- Verdict: holds
- What: The pay-changes sum adds each moved chord's own Star Power points. That matches what the engine pays only for chords before the squeezed-out chord.
- Homes: tools/replay_schedule.cpp:506-520 pay_changes (branch); tools/replay_schedule.cpp:1529-1545 use (branch); tools/replay_schedule.cpp:381-388 header (branch); src/core/replay.h ReplayNote::sp_points (branch); src/core/backend_value.h:44-49 backend_row_value (branch)
- Differ at: a moved chord that is the squeezed-out one, or after it. backend_row_value returns 0 after the squeezed-out chord and sqout_sp_points on it, while the tool sums sp_points.
- Changes: The verifier confirms the finder. The finder's note that this belongs to F3 stands.
- Words: none
- Open: whether such a chord can be moved by this code (needs the squeezed_out flag read in facts_of; early_move_refusal refuses a squeeze press, which covers the squeezed-out chord itself, not chords after it).
- Engine pay home: yes

### L-F2-017
- Source: F2-branch-06, verifier V06
- Ref: branch
- Kind: none given
- Verdict: holds
- What: The branch adds two engine timing helpers for where an SP end lands when a press moves, and the schedule uses them as the engine's answer for that.
- Homes: src/core/timing.cpp:235 MeasureCount::ticks_at (branch; declared timing.h:232); src/core/squeeze_rating.cpp:33 end_at_lead_ms and :44 step_end_at_lead_ms (branch; declared squeeze_rating.h:174 and :180); src/core/timing.h:110 comment (branch); tools/replay_schedule.h:7, :78, :179, :207 (branch; name end_at_lead_ms as the engine's answer)
- Differ at: none shown. None is claimed and none is tested.
- Changes: none. The verifier confirms the finder's "serves the end's position (F1)".
- Words: none
- Open: none
- Engine pay home: no

### L-F2-018
- Source: F2-wave2-01, verifier V06
- Ref: main
- Kind: K6
- Verdict: holds with changes
- What: Page 03's TM-50 line says Hydra has no owner in src/, while src/core/pad_order.h says it is the one home of TM-50 in Hydra.
- Homes: docs/clone-hero/03-timing.md:369 (main; HEAD also has no pad_order mention); src/core/pad_order.h header (main); src/core/pad_order.cpp same_pad (main); src/core/model.h:72-77 (main; names same_pad as a reader of lane_bit); tests/test_pad_order.cpp (main; exists)
- Differ at: none shown
- Changes: (1) The verifier corrects the quote. The header says "the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra", not "the rule in Hydra". (2) On the branch the player has a check (tools/ch_probe/experiments/play_chart.py:605 _floored, :617 _after_floor, field judge_after_ms at :210), so the page's "has no check of its own" is true for main only. (3) src/core/pad_order.h is empty on the branch, which was cut before it.
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-019
- Source: F2-wave2-01 split 1, verifier V06
- Ref: main
- Kind: none given (split of K6)
- Verdict: holds
- What: The page says TM-50 has no owner in src/, and the core headers say the core file is the one home. Both are claims about where TM-50 lives in Hydra, and both exist at the pin.
- Homes: docs/clone-hero/03-timing.md:369 (main); src/core/pad_order.h header (main); src/core/model.h:72-77 (main)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-020
- Source: F2-wave2-02, verifier V06
- Ref: both
- Kind: K5
- Verdict: holds
- What: The tool's pad identity (its Pad pair and Python's key) matches the engine's lane_bit for every note a chart can make. Only a Red or Kick note with a cymbal flag differs, and the verifier found no chart path that sets that flag.
- Homes: src/core/model.cpp:108-117 lane_bit (main); src/core/model.cpp:101 set_lane_flag (main); src/core/model.cpp:123-125 Chord::code (main); src/core/model.cpp:222-235 disco flip (main); src/core/model.cpp:305 apply_cymbal (main); src/core/model.cpp:18 allows_cymbals (main); src/core/song.cpp:73 cymbal_counts (main); src/parse/song.cpp:479, :988-989 (guard at 988), and :1936 guarded writers (main); src/parse/song.cpp:1111-1113 and :1278-1283 MIDI marker setters (main); tools/replay_schedule.h:228 Pad (main; :262 on branch); tools/replay_schedule.cpp:515 pad fill (main; :674 on branch); src/core/replay.cpp:140-141 (main); tools/ch_probe/experiments/play_chart.py:137-146 _KEY_FOR_PAD (main; read at :356 and :379); tools/ch_mcp/game_tools.py:205-211 _LANE_WORDS (main; reply text only)
- Differ at: a Red or Kick note with the cymbal flag set. lane_bit gives the plain note's pad (0x02 or 0x01), the tool's Pad gives a different pad, and Python raises KeyError. The verifier marks these rows out of scope (see Words).
- Changes: The verifier corrects line numbers. The C++ Pad is at replay_schedule.h:228 on main (not :227; :262 on branch). The fill is at replay_schedule.cpp:515 on main (:674 on branch). The game tools table is at :205-211 (not :206-209). The verifier read cymbal_counts, which the finder had not: it is pro && allows_cymbals, and allows_cymbals holds for Yellow, Blue and Green only. Chord::code (model.cpp:123-125) says a red cymbal "never comes out of the parsers", and NoteCymbalType::Cymbal is written nowhere else in src or tools. The "no chart path found" fact is true for Hydra's own parse paths, separate from the lefty flip setting, which is a game setting.
- Words: log.md line 55 (the lefty flip setting). The verifier calls it the user's words for the out-of-scope verdict. The verifier did not say whether it is under ## Confirmed in docs/agents/rulings/.
- Open: none that a run settles.
- Engine pay home: yes

### L-F2-021
- Source: F2-wave2-02 split 1, verifier V06
- Ref: both
- Kind: none given (split of K5)
- Verdict: out of scope
- What: For a Red or Kick note with the cymbal flag, lane_bit puts it on the plain note's pad, while the tool's Pad and the Python key put it on a different pad.
- Homes: src/core/model.cpp:108-117 lane_bit (main); tools/replay_schedule.h:228 Pad (main); tools/ch_probe/experiments/play_chart.py:137-146 _KEY_FOR_PAD (main)
- Differ at: Red or Kick with the cymbal flag. lane_bit gives 0x02 or 0x01 (the plain note's pad). Pad gives (Red,true) or (Kick,true), a different pad. Python raises KeyError.
- Changes: The verifier gives the out-of-scope verdict by the user's words in log.md line 55 and gives no judgement on these rows.
- Words: log.md line 55 (the lefty flip setting, quoted by the verifier as the user's words). The verifier did not say whether it is under ## Confirmed.
- Open: none that a run settles.
- Engine pay home: yes

### L-F2-022
- Source: F2-wave2-02 split 2, verifier V06
- Ref: both
- Kind: none given (split of K5)
- Verdict: holds
- What: The engine throws on a note with no lane, and the tool never checks for that case.
- Homes: src/core/model.cpp:108-117 lane_bit, which throws std::logic_error("lane_bit: a note with no lane") (main)
- Differ at: a note with no lane: lane_bit throws, and the tool does not ask.
- Changes: The verifier says the throw only guards a bad enum value, since NoteColor has five values (model.h:56) and lane_bit covers all five.
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-023
- Source: F2-wave2-03, verifier V06
- Ref: both
- Kind: K2
- Verdict: holds with changes
- What: With an own end exactly on a late gem's back edge, the C++ comment says the gem is empty and paid inside, and the two Python tests disagree about that point.
- Homes: tools/replay_schedule.cpp:252-254 comment (main; :313-314 branch); tools/replay_schedule.cpp:138 late_gem_band (main; :174-176 branch); tools/replay_schedule.cpp:957-963 fallback (main; :1124-1130 branch); tools/ch_probe/experiments/play_chart.py:538 fallback test (main; :572 branch); tools/ch_probe/experiments/play_chart.py:591-599 moved_band (main; :667-676 branch)
- Differ at: an own end (read end) exactly equal to the back edge. The C++ comment and moved_band (>=) say empty, with no band. The fallback test (>) does not fire, so the row is retimed=late, aimed at the window's last frame, with no_frame_in_band.
- Changes: The finder wrote that the plan and the C++ comments say "reaches" and "no room". Only the C++ comments say "reaches". Freak-fixes plan line 86 says "leaves the late gem no room", but its old rule kept the late press at equality: "read_end + 15 + 2 * FRAME_MS <= chord.ms + side". On the branch with a floor set, the equal-edge row is not band None: moved_band returns end_band(floor, back, True) (branch :683-684). The verifier did not work out whether read_at_own_ms and own_end_now_ms are exact inverses in floating point.
- Words: docs/superpowers/plans/2026-11-08-replay-press-schedule.md:33 (plan text of question 3: "when the read end leaves a squeeze-out's late gem no room, the gem joins the last inside group and the row says retimed=inside"). The verifier says this is the plan's text, not the user's words. docs/sessions/2026-11-08-6341c618.md:25 (card): "Yes, start it" is the button chosen for "Start the Freak fixes plan with every recommended answer?". The verifier searched docs/agents/rulings/ and found no filed line for it. A different "Yes, start it" is filed at clone-hero.md:74, about five-lane charts. The verifier says the label covers the choice "join the last inside group", not the equality edge.
- Open: needs a numeric run, not a build (whether read_at_own_ms and own_end_now_ms are exact inverses in floating point).
- Engine pay home: no

### L-F2-024
- Source: F2-wave2-03 split 1, verifier V06
- Ref: both
- Kind: none given (split of K2)
- Verdict: holds
- What: At the exact back edge, the C++ comment says the band is empty and the gem goes inside, while the Python fallback test (strictly after) does not fire.
- Homes: tools/replay_schedule.cpp:252-254 (main; :313-314 branch); tools/ch_probe/experiments/play_chart.py:538 (main; :572 branch)
- Differ at: an own end (read end) exactly at the back edge. The C++ comment says empty and inside; the Python fallback leaves the gem late.
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-025
- Source: F2-wave2-03 split 2, verifier V06
- Ref: both
- Kind: none given (split of K2)
- Verdict: holds
- What: In the same Python file, moved_band treats an equal own end as no room (>=), while the fallback test treats an equal read end as room left (>).
- Homes: tools/ch_probe/experiments/play_chart.py:599 moved_band >= (main; :676 branch); tools/ch_probe/experiments/play_chart.py:538 fallback > (main; :572 branch)
- Differ at: exact equality of the own end and the back edge. moved_band gives no band; the fallback does not take the gem.
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-026
- Source: F2-wave2-04, verifier V06
- Ref: branch
- Kind: K2
- Verdict: holds with changes
- What: When a band is moved and its floor reaches the window's back edge, three Python paths answer differently, and one of them raises an error.
- Homes: tools/ch_probe/experiments/play_chart.py:605-614 _floored (branch); tools/ch_probe/experiments/play_chart.py:617-627 _after_floor (branch); tools/ch_probe/experiments/play_chart.py:667-690 moved_band, strict case at :676 and :683-684 (branch); tools/replay_schedule.cpp:1442 band_empty(floored_band(p.band, *floor)) (branch); tools/replay_schedule.cpp:449 floored_band and :454 band_empty (branch)
- Differ at: a floor equal to or above the window's back edge. _floored gives None, _after_floor raises ValueError, and moved_band gives an empty band (equal) or an inverted one (above), with no error.
- Changes: The verifier adds that _floored returns None when the floor reaches the band's own end, which can be earlier than the back edge, so the "below the back edge" row can also reach _after_floor. The verifier traced the schedule: judge_after_ms is set only at replay_schedule.cpp:1459, only for banded presses with a link, and only after :1442 checks the floored band. So in a schedule-written file the equal and above rows cannot happen by reading. They need a hand-edited file.
- Words: none
- Open: no run needed; nothing contradicts it.
- Engine pay home: no

### L-F2-027
- Source: F2-wave2-04 split 1, verifier V06
- Ref: branch
- Kind: none given (split of K2)
- Verdict: holds
- What: On the equal and above rows, _after_floor raises, _floored returns None, and moved_band returns an empty or inverted band. This is real in the code, but a schedule-written file cannot reach it by reading.
- Homes: tools/ch_probe/experiments/play_chart.py:605-614 _floored (branch); tools/ch_probe/experiments/play_chart.py:617-627 _after_floor (branch); tools/ch_probe/experiments/play_chart.py:683-684 (branch); tools/replay_schedule.cpp:1442 (branch)
- Differ at: a floor at or past the window's back edge.
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-028
- Source: F2-wave2-04 split 2, verifier V06
- Ref: branch
- Kind: none given (split of K2)
- Verdict: holds
- What: For a floor below the planned band's end but at or past a read-moved band's end, the C++ refuses the chord at schedule time only against the planned band. Python plays the chord after the floor with no_frame_in_band.
- Homes: tools/replay_schedule.cpp:1442 (branch); tools/ch_probe/experiments/play_chart.py:617-627 _after_floor (branch)
- Differ at: a floor below the planned band's end but at or past the read-moved band's end: the C++ refuses, and Python plays after the floor.
- Changes: The verifier confirms the finder's F2-branch-01 S1 here.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-029
- Source: F2-wave2-05, verifier V06
- Ref: branch
- Kind: K2/K1
- Verdict: holds
- What: The tool's ms test for a press paid inside an activation agrees with the engine's tick tests at both edges. The tool's end node differs from the engine's window end only in some cases (split 1).
- Homes: tools/replay_schedule.cpp:504 judged_inside (branch); tools/replay_schedule.h:365-368 header (branch); tools/replay_schedule.cpp:1241-1249 span (branch); src/core/backend_value.h:26-34 paid_by_sp_walk and after_sp_end (branch); src/pathbuilder/pb_text.cpp:83 (branch); src/app/preview_view.h:405-410 sp_running_in (branch); src/core/model.cpp:727 window_end_tick (branch); src/core/model.h:705-711 (branch); src/core/model.h:694-698 deact_tick (branch)
- Differ at: none shown on this row. All rows hold.
- Changes: The verifier adds split 3 (see L-F2-032). It confirms that the 3 ms leeway (counted_without_squeeze in backend_value.h) plays no part in judged_inside.
- Words: none
- Open: what a chord between a squeezed-out chord and deact_tick() does in pay_changes (not traced by the finder or by the verifier; F3 holds pay_changes).
- Engine pay home: yes

### L-F2-030
- Source: F2-wave2-05 split 1, verifier V06
- Ref: branch
- Kind: none given (split of K2/K1)
- Verdict: holds
- What: The tool's span ends at deact_tick() plus final_shift, while the engine says the end as played is window_end_tick(). The two differ when the squeezed-out chord is at or before deact_tick().
- Homes: tools/replay_schedule.cpp:1243 and :1249 (branch); src/core/model.h:705 window_end_tick (branch); src/core/model.cpp:727-731 (branch)
- Differ at: an activation whose squeezed-out chord is at or before deact_tick(). The tool's end is deact_tick() plus final_shift; the engine's end is the squeezed-out chord.
- Changes: none
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-031
- Source: F2-wave2-05 split 2, verifier V06
- Ref: branch
- Kind: none given (split of K2/K1)
- Verdict: holds
- What: No engine function asks whether a judge time in milliseconds is paid inside an activation. The tool's judged_inside is the only ms-level copy of that question.
- Homes: tools/replay_schedule.cpp:504 judged_inside (branch); src/core/backend_value.h:26-34 paid_by_sp_walk and after_sp_end, the tick forms (branch)
- Differ at: none shown (a gap, not two answers to one input).
- Changes: The finder wrote this as a note. The verifier lists it as a split.
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-032
- Source: F2-wave2-05 split 3, verifier V06
- Ref: branch
- Kind: none given (split of K2/K1)
- Verdict: holds
- What: Inside replay_schedule.cpp, one set takes each window's end from deact_tick() and another takes it from window_end_tick(), so the same file answers where Star Power ends from two owners.
- Homes: tools/replay_schedule.cpp:636-652 (branch); src/core/model.h:694-698 deact_tick (branch); src/core/model.h:705 and src/core/model.cpp:727 window_end_tick (branch)
- Differ at: none shown on its own. The difference is split 1 (L-F2-030).
- Changes: The verifier added this split; the finder did not list it.
- Words: none
- Open: none
- Engine pay home: yes

### L-F2-033
- Source: F2-wave2-06, verifier V06
- Ref: main
- Kind: K4
- Verdict: holds
- What: The cited ledger rows, quotes and approvals for the first-wave candidates match the texts they cite. The approvals are button labels with no filed ruling.
- Homes: ledger.md:492 and :499 (L46, 2026-11-08 player audit); exits.md:21 (L46 quote, 2026-11-08 player audit); docs/superpowers/plans/2026-11-08-replay-press-schedule.md:31 (main); ledger.md:598 and :604 (L56); docs/audit/2026-10-03-fix-decisions.md:1858 (D322 Q16); docs/audit/2026-10-03-fix-decisions.md:1859 (D322 Q17); exits.md:82 (2026-11-08 player audit); exits.md:23 (L12); exits.md:96 (L47); tools/ch_probe/experiments/play_chart.py:131 (L47); src/core/model.cpp:307-316 (L47); docs/superpowers/plans/2026-11-07-player-limits.md:68 (design point 5) and :102 (question 5); tools/replay_schedule.cpp:288-289 (main; "the user's answer to its question 5"); docs/clone-hero/06-scoring.md:113 (SC-38)
- Differ at: none shown
- Changes: none. The verifier adds that ledger L46 says of its quote: "Covers the screens, not the two copies of the formula."
- Words: exits.md:21 quote, "hydra does not currently account for the dynamic hit window, although that is a good idea for a new feature" (replay plan line 31 holds it; the verifier treats it as the user's words). docs/audit/2026-10-03-fix-decisions.md:1858 (D322 Q16): the user chose "Follow TM-50 (Recommended)". docs/audit/2026-10-03-fix-decisions.md:1859 (D322 Q17): "why is the real window different from what we planned? what is the flaw in our planning? how do we fix it?" exits.md:82: "the late edge stays closed by freak-fixes question 3". docs/superpowers/plans/2026-11-07-player-limits.md:68 (design point 5): "Hydra has assumed an order that no press pattern gives, and the loader refuses naming the chord as a Hydra question for the user, not a player bug." Same file :102 (question 5, recommended (a)). Card 2026-11-08-d0a3868c.md:33 (docs/sessions/): the user chose "Yes, all recommended" to "Approve the plan with every recommended answer?". The verifier says "Yes, start it" and "Yes, all recommended" are button labels. Its search of docs/agents/rulings/ for "Follow TM-50", "dynamic hit window" and "Yes, start it" found no filed line. Under ## Confirmed: none found.
- Open: none
- Engine pay home: yes

### L-F2-034
- Source: F2-main side note 1, verifier V04
- Ref: main
- Kind: none given
- Verdict: holds
- What: The Python player stops a run after 240 seconds when its caller gives no cap, and its own comment says the figure is an engineering choice that no ruling sets.
- Homes: tools/ch_probe/experiments/play_chart.py:127-131 RUN_CAP_S (main); bot_run.py:432 run_cap_s (main); sp_watch.py:62 RUN_CAP_S (main); game_tools.py:169-171 (main)
- Differ at: none shown
- Changes: none to the claim. The verifier adds the other run-cap homes (bot_run.py:432, sp_watch.py:62, game_tools.py:169-171) and says they are for F5.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-035
- Source: F2-main side note 2, verifier V04
- Ref: main
- Kind: none given
- Verdict: holds
- What: The TypeScript picker drops a later press group once its predicted time is past its window's back edge. A prediction exactly on that edge is kept.
- Homes: tools/ch_mcp/agent/press_schedule.ts:72-73 (main); tools/ch_mcp/agent/press_schedule.ts:832-834 (main); tools/ch_mcp/agent/press_schedule.ts:846-848 (main); tools/ch_mcp/agent/press_schedule.ts:839-845 (main; head press no_frame_in_band test)
- Differ at: none shown
- Changes: The verifier adds that the head-press branch sets no_frame_in_band through a separate test at :839-845. The edge is inclusive, the same edge as F2-main-02.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-036
- Source: F2-main side note 3, verifier V04
- Ref: main
- Kind: none given
- Verdict: holds with changes
- What: Three homes build the same plain press band from the same window edges: Python's _window_band, C++'s window_band, and the TypeScript bandOf.
- Homes: tools/ch_probe/experiments/play_chart.py:571-573 _window_band (main); tools/replay_schedule.cpp:128-130 window_band (main); tools/replay_schedule.cpp:843 use (main); tools/ch_mcp/agent/press_schedule.ts:306-312 bandOf (main); tools/replay_schedule.cpp:123 band_middle_ms (main); tools/ch_probe/experiments/play_chart.py:400 band_middle_ms (main)
- Differ at: none shown. The verifier says the three give the same numbers by reading.
- Changes: The finder listed two homes. The verifier adds the third, press_schedule.ts:306-312 bandOf, which builds the window as a band when an entry has none (from_strict: false). The verifier also says band_middle_ms is duplicated (C++ :123, Python play_chart.py:400).
- Words: none
- Open: none
- Engine pay home: no

### L-F2-037
- Source: F2-main side note 4, verifier V04
- Ref: main
- Kind: none given
- Verdict: holds
- What: The kit tool copies the band and window fields into the agent's entry, and it decides nothing about their values.
- Homes: tools/ch_mcp/kit_tools.py:848-858 (main; copies press.band, no_frame_aim_ms when a band exists, and window_from_ms and window_to_ms when set)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-038
- Source: F2-branch side note 1, verifier V05
- Ref: branch
- Kind: none given
- Verdict: holds
- What: The after-pass loops call the far-press check with the floor only for presses that have one. Moved chords are marked checked, so the check still runs on them.
- Homes: tools/replay_schedule.cpp:1413-1431 (branch); tools/replay_schedule.cpp:1475-1494 (branch); tools/replay_schedule.cpp:1488 passes p.judge_after_ms (branch); tools/replay_schedule.cpp:1459 sets it for banded presses with a link (branch); tools/replay_schedule.cpp:1280 place_chord sets checked = true (branch)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-039
- Source: F2-branch side note 2, verifier V05
- Ref: branch
- Kind: none given
- Verdict: holds
- What: A comment in the Python player says the schedule never writes a floor at or past a window's back edge. The schedule's check makes that true for written files.
- Homes: tools/ch_probe/experiments/play_chart.py:623-627 comment (branch); tools/replay_schedule.cpp:1442 (branch); tools/replay_schedule.cpp:165-176 band construction (branch)
- Differ at: none shown
- Changes: The verifier says the comment points at a behaviour, not at a function, as the finder said.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-040
- Source: F2-branch side note 3, verifier V05
- Ref: branch
- Kind: none given
- Verdict: holds
- What: The branch does not change the TypeScript picker, so the floor reaches it only through the band the Python player sends.
- Homes: tools/ch_mcp/agent/press_schedule.ts (branch; unchanged by the branch)
- Differ at: none shown
- Changes: The verifier checked the first half only: git grep for judge_after or floor in tools/ch_mcp finds only unrelated test text. The second half was not read.
- Words: none
- Open: how press_schedule.ts picks a frame in a strict-start band.
- Engine pay home: no

### L-F2-041
- Source: F2-branch side note 4, verifier V05
- Ref: branch
- Kind: none given
- Verdict: holds with changes
- What: The branch's comments cite TM-50 by name in seven places, not three, and none of them cites a line.
- Homes: tools/replay_schedule.cpp:373 and :1197 (branch); tools/replay_schedule.h:289, :298, :316, :435 (branch); tools/ch_probe/experiments/play_chart.py:180 (branch)
- Differ at: none shown
- Changes: The finder said three. The verifier counts seven. The page's TM-50 text (03-timing.md lines 363-371 at f70b623ac) describes the one-pad two-window walk and caveat 3 (same clock). The verifier calls the finder's claim that the page mentions press-order cases vague.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-042
- Source: F2-wave2 side note 1, verifier V06
- Ref: main
- Kind: none given
- Verdict: holds
- What: A fourth pad table in the game tools names each lane for the reply text, and it decides no press.
- Homes: tools/ch_mcp/game_tools.py:205-211 _LANE_WORDS (main); game_tools.py:213 _gem_words, used at :228, :376, :398-399 (main)
- Differ at: none shown
- Changes: The finder's range :206-209 is off. The table is at :205-211 on main.
- Words: none
- Open: none
- Engine pay home: no

### L-F2-043
- Source: F2-wave2 side note 2, verifier V06
- Ref: main
- Kind: none given
- Verdict: holds
- What: Points scored between presses go to the latest declined chord not yet credited. That is a rule about who earned points, held in a function that builds reply text.
- Homes: tools/ch_mcp/game_tools.py:327-349 scored_between_lines (main; pending.pop() takes the last pending)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-044
- Source: F2-wave2 side note 3, verifier V06
- Ref: main
- Kind: none given
- Verdict: holds
- What: The order reply prints each later press as "then ... the frame after". The frame step belongs to the picker, not to the reply.
- Homes: tools/ch_mcp/game_tools.py:398 order_lines (main); tools/ch_mcp/agent/press_schedule.ts:28-42 and :70 (main)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-045
- Source: F2-wave2 side note 4, verifier V06
- Ref: main
- Kind: none given
- Verdict: holds
- What: Two sign conventions for lead time are used in different fields. anchor_aim_ms below zero means early, and a probe's lead is positive when early.
- Homes: tools/ch_mcp/game_tools.py:278-281 (main); tools/ch_mcp/game_tools.py:1452-1453 (main)
- Differ at: none shown (the verifier says these are different fields with opposite signs)
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F2-046
- Source: F2-wave2 side note 5, verifier V06
- Ref: branch
- Kind: none given
- Verdict: holds
- What: The _after_floor docstring says the schedule never writes a floor at or past the window's back edge. The C++ refusal at schedule time is what makes that true for written files.
- Homes: tools/ch_probe/experiments/play_chart.py:622-627 (branch); tools/replay_schedule.cpp:1442 (branch)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no
