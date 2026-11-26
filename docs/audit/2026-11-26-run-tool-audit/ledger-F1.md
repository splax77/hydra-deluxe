# F1 ledger: 62 rows, covering 30 candidate ids (F1-main-01 to 10, F1-branch-01 to 11, F1-wave2-01 to 09)

The 62 rows are 30 candidate rows, 16 split rows and 16 side-note rows. Where a verifier gave no separate verdict for a split, the row takes the verifier's listing as its verdict, and its Changes field says so.

### L-F1-001
- Source: F1-main-01, verifier V01
- Ref: main
- Kind: K1
- Verdict: holds with changes
- What: The tool works out how far an end moves when its anchor's press moves, and the engine works out the same ratio times the anchor's whole window side; these are one transfer asked at two inputs.
- Homes: tools/replay_schedule.cpp:104 (anchor_end_shift_ms); src/core/note_window.cpp:67 (scaled_anchor_ms), used at src/core/note_window.cpp:130 and in squeeze_safe_ms at src/core/note_window.cpp:69-70
- Differ at: none shown
- Changes: The verifier says the comment at tools/replay_schedule.cpp:103 ("the one place the end's shift is worked out") is not true, because lead times the ratio is also worked out at tools/replay_schedule.cpp:121, :207 and :224, as magnitudes for refusals that give the same size. The verifier also adds that the split uses the stored ratio (tools/replay_schedule.cpp:635) while the reads use the recomputed ratio (step_transfer_scale, tools/replay_schedule.cpp:641 and :738); both are engine owners (stored_scale and step_transfer_scale in src/core/squeeze_rating.cpp:71 and :25). No chart shown where they differ.
- Words: none
- Open: open: needs hydra_replay schedule on a chart with a tempo change (whether stored and recomputed ratios ever differ)
- Engine pay home: no

### L-F1-002
- Source: F1-main-02, verifier V01
- Ref: main
- Kind: K1
- Verdict: holds
- What: The two functions that name the moving side and the moving ratio only pass the engine's transfer side on, so they add no second answer.
- Homes: tools/replay_schedule.cpp:91 (moving_side); tools/replay_schedule.cpp:93 (moving_ratio); src/core/note_window.cpp:89 (transfer_side)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F1-003
- Source: F1-main-03, verifier V01
- Ref: main
- Kind: K1 and K2 candidate
- Verdict: holds with changes
- What: The tool splits each squeeze's need equally between its two presses, working from the chart's end and chord times, while the engine works out the same need from a stored offset, so two places derive one need.
- Homes: tools/replay_schedule.cpp:118-122 (equal_room_lead_ms); tools/replay_schedule.cpp:124 (press_room_ms); tools/replay_schedule.cpp:141-158 (split_at_lead); src/core/note_window.cpp:69 (squeeze_safe_ms); src/core/model.h:304 (squeeze_difficulty); src/core/model.h:439 (SPSqueeze::difficulty)
- Differ at: none shown (the splits below give the inputs)
- Changes: The verifier confirms the algebra for the anchor press: its room is the engine's safe sum divided by 1 plus the ratio. It corrects the finder's claim for the squeeze press. That room uses an absolute value (tools/replay_schedule.cpp:156 and :124), so the tool's rooms are non-negative together with the engine's safe sum only while gap minus r times L is at least 0. The verifier adds the three splits below.
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9), in the decision log, not under ## Confirmed: "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". Verifier: it covers that Hydra's rated need is split equally between the two presses, and "-45/+45" is not an option; it says nothing about the case where the end passes the chord. A search of docs/agents/rulings/ for "split equally" finds no line. Also docs/sessions/2026-11-08-31e4f22f.md:31 (a card quote, not a filed ruling). One-end ruling: the verifier found the code reads no 3 ms leeway, and says this is not a Star Power end question.
- Open: none
- Engine pay home: yes

### L-F1-004
- Source: F1-main-03 split 1, verifier V01
- Ref: main
- Kind: K1 and K2 candidate
- Verdict: holds
- What: Two places derive the need: the tool's gap comes from the end's ms and the chord's ms, and the engine's need comes from the stored search offset.
- Homes: tools/replay_schedule.cpp:120 and :634 (gap); src/core/model.h:145 (offset_ms as note_ms minus sp_end_ms); src/core/model.h:304 (negated for a SqOut); src/core/model.h:439 (SPSqueeze::difficulty)
- Differ at: none shown. The two agree on paper, and only when the stored offset equals chord ms minus end ms, which the tool does not check.
- Changes: The verifier confirms the finder's split as stated. It adds that the same JSON line carries both the tool's end_ms and the engine's offset_ms (tools/replay_schedule.cpp:424 and :428), and that equal_room_lead_ms reads neither the offset nor the engine's difficulty.
- Words: none
- Open: none
- Engine pay home: yes

### L-F1-005
- Source: F1-main-03 split 2, verifier V01
- Ref: main
- Kind: K1 and K2 candidate
- Verdict: holds
- What: A chord's two sides come from the song's sequence in the engine and from the replay's chord times in the tool: one function over two input lists.
- Homes: src/core/note_window.cpp:61 (chord_sides_ms over song.sequence); tools/replay_schedule.cpp:499 (chord_sides_ms over the replay's chord times); tools/replay_schedule.cpp:605-612 (refuses a replay whose chord list is not the song's, by index)
- Differ at: none shown
- Changes: The verifier says the two lists differ only where tools/replay_schedule.cpp:605-612 already refuses by index. It gives no separate verdict; this row takes its listing as holds.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-006
- Source: F1-main-03 split 3, verifier V01
- Ref: main
- Kind: K1 and K2 candidate
- Verdict: holds
- What: For a squeeze-out whose gap is below the ratio times the anchor side minus the squeeze side, the tool's two presses do not keep equal room, though the tool's comment says they do.
- Homes: tools/replay_schedule.cpp:109-117 (the comment's signed formula); tools/replay_schedule.cpp:118-122 (anchor press room); tools/replay_schedule.cpp:124 and :156 (squeeze press room, with an absolute value)
- Differ at: anchor side a = 100 ms, squeeze side s = 50 ms, r = 1, gap = 0 (end on the squeeze chord). The code gives 75 for the anchor press and 25 for the squeeze press. The comment's signed formula gives 75 for each press.
- Changes: The verifier found this input itself; the finder did not list it. The verifier says whether the user's "split equally" ruling covers this case is for the main session.
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9), in the decision log, not under ## Confirmed. Verifier: it says nothing about the case where the end passes the chord.
- Open: open: needs a chart with a squeeze whose end is close to its chord and whose anchor window is wider than its own
- Engine pay home: no

### L-F1-007
- Source: F1-main-04, verifier V01
- Ref: main
- Kind: K3
- Verdict: holds with changes
- What: The tool refuses an anchor's lead in four cases, including any lead that moves the anchor or its end past a tempo or time-signature change; no ruling found covers refusing instead of recomputing across a change.
- Homes: tools/replay_schedule.cpp:162-235 (anchor_lead_ms; refusals at :169-174, :192-198, :206-215, :220-233); src/core/squeeze_rating.cpp:148 (steady_spans, which the tool calls)
- Differ at: none shown
- Changes: The verifier confirms the finder's rules and edge rows. It adds that the two steady-span checks at :201-215 use only the winning squeeze's own span and ratio, so each other squeeze's own end can move by its lead times its ratio past a tempo change with no refusal; the loop at :220-233 checks each squeeze's read end, not its own end. The engine gives each squeeze its own ratio (src/core/squeeze_rating.cpp:71-76).
- Words: docs/audit/2026-10-03-fix-decisions.md searched whole for "steady", "tempo change" and "read end": only D17 (line 45, a hover hint) and line 1466 (a spec line) match, and neither is about this. Plan docs/superpowers/plans/2026-11-08-replay-press-schedule.md:73 and :199 (a plan, not user words) says the split refuses a lead that crosses a steady span, as today. Not under docs/agents/rulings/.
- Open: none
- Engine pay home: no

### L-F1-008
- Source: F1-main-05, verifier V01
- Ref: main
- Kind: K2 candidate across C++ and Python
- Verdict: holds with changes
- What: The conversion between the read end and the own end is written twice, once in C++ solving for the read and once in Python solving for the own end, from one sum.
- Homes: tools/replay_schedule.cpp:237-239 (end_conversion); tools/replay_schedule.cpp:243-246 (read_at_own_ms); tools/ch_probe/experiments/play_chart.py:428-436 (own_end_now_ms)
- Differ at: none shown; the two agree at every row the verifier checked
- Changes: The verifier corrects the finder's last paragraph. The read chords come only from three places (tools/replay_schedule.cpp:719-722), each a clamped step's tick or the activation tick (src/core/model.cpp:799-817; src/core/model.h:549), so the step's scale anchors at chord x by construction. The only exception would be two steps on one tick, and the verifier found nothing in the engine that rules that out or produces it (src/core/model.cpp:722-826). So "nothing checks it" is true, but the "Collected step" case cannot arise from these sources unless two steps share a tick.
- Words: docs/agents/rulings/code-and-engine.md:12, under ## Confirmed: "there should never be two different answers for where star power ends. ever." (session 61cee421). Verifier: no leeway is read, and this is not a Star Power end question.
- Open: open: needs a chart (or a search over the path files) with two SP-end steps on one tick
- Engine pay home: no

### L-F1-009
- Source: F1-main-05 split 1, verifier V01
- Ref: main
- Kind: K2 candidate across C++ and Python
- Verdict: holds
- What: One sum for the own end and the read end is written in two languages, and the two agree.
- Homes: tools/replay_schedule.cpp:237-246; tools/ch_probe/experiments/play_chart.py:428-436
- Differ at: none shown. The C++ side picks the late factor by own_ms >= own_stored_end_ms (tools/replay_schedule.cpp:244) and Python by read_end_ms >= read_stored_end_ms (play_chart.py:434). The same answer holds while the factors are positive.
- Changes: The verifier labels this "same question, two homes" and says they agree at every row.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-010
- Source: F1-main-06, verifier V01
- Ref: main
- Kind: K2 candidate
- Verdict: holds with changes
- What: The tool's lookup of the step read after a chord and the engine's lookup of a step's anchor answer different questions; the tool's lookup and the engine's bars-left loop answer the same question.
- Homes: tools/replay_schedule.cpp:566-573 (step_on; comment at :566-567); src/core/model.cpp:797-801 (end_anchor_tick); src/core/model.cpp:733-749 (meter_bars_at; comment "the one in force is the last one reached" at :736)
- Differ at: a tick with no step: the tool refuses (tools/replay_schedule.cpp:733-735); meter_bars_at takes the earlier step. No chart shown.
- Changes: The verifier says the candidate counts three step pickings as one question, which is wrong. step_on and meter_bars_at both answer which end is in force at a tick, and both take the last step on or before the tick. The one difference is a refusal against an answer, and the three read chords always hold a step (see F1-main-05), so the refusal is a guard.
- Words: docs/agents/rulings/code-and-engine.md:12, under ## Confirmed: "there should never be two different answers for where star power ends. ever." (session 61cee421). Verifier: no leeway is read; this is not a Star Power end question, since both lookups ask the same stored steps.
- Open: none
- Engine pay home: yes

### L-F1-011
- Source: F1-main-06 split 1, verifier V01
- Ref: main
- Kind: K2 candidate
- Verdict: holds
- What: On a tick with no SP-end step, the tool refuses, while the engine's bars-left loop answers with the earlier step.
- Homes: tools/replay_schedule.cpp:733-735 (the refusal, "has no SP-end step on chord"); src/core/model.cpp:733-749 (meter_bars_at)
- Differ at: a tick with no step: the tool refuses; meter_bars_at gives the earlier step. No chart shown.
- Changes: The verifier says the three read chords always hold a step, so this is a guard, not a reachable difference.
- Words: none
- Open: none
- Engine pay home: yes

### L-F1-012
- Source: F1-main-07, verifier V01
- Ref: main
- Kind: K1
- Verdict: holds with changes
- What: The C++ schedule and the Python player pick the same band middle and upper edge, but only the Python player empties a band when the end is before the front edge or at or past the back edge (strict).
- Homes: tools/replay_schedule.cpp:126-139 (band_middle_ms, end_band, late_gem_band); tools/ch_probe/experiments/play_chart.py:395-403 (end_band, band_middle_ms); tools/ch_probe/experiments/play_chart.py:576-607 (_ending_at, moved_band)
- Differ at: an end before the front edge: the C++ band runs from above its end (from greater than to) and is not marked; Python gives no band (no_frame_in_band). An end equal to the back edge with a strict lower edge: Python gives no band (play_chart.py:599, >=); C++ gives a strict band [back, back] with no marker.
- Changes: The verifier says the finder's "copies of one rule" is overstated. The edge rules are the same, but the empty-band rule exists only in Python. The C++ plans its band at schedule time and Python moves it at play time. The verifier's Python line numbers are play_chart.py:583-585 and :599-604.
- Words: play_chart.py:402 cites "design (c) of the squeeze timing plan". That is a plan, not user words. No user quote.
- Open: open: needs a chart where aim_end_ms is before a squeeze-in's front edge or at a squeeze-out's back edge
- Engine pay home: no

### L-F1-013
- Source: F1-main-07 split 1 (the verifier's (a)), verifier V01
- Ref: main
- Kind: K1
- Verdict: holds
- What: An end before a squeeze-in's front edge gives an inverted band in the C++ schedule and no band in the Python player.
- Homes: tools/replay_schedule.cpp:126-139 (end_band); tools/ch_probe/experiments/play_chart.py:583-585 (no band, no_frame_in_band)
- Differ at: aim end before the front edge: the C++ band is inverted (from greater than to); Python gives no band.
- Changes: The verifier says it is not shown on a chart whether the C++ planned end can reach this case at plan time.
- Words: none
- Open: open: needs a chart where aim_end_ms is before a squeeze-in's front edge
- Engine pay home: no

### L-F1-014
- Source: F1-main-07 split 2 (the verifier's (b)), verifier V01
- Ref: main
- Kind: K1
- Verdict: holds
- What: A strict band whose end is at or past the back edge: the C++ schedule writes a one-point strict band, and the Python player writes no band.
- Homes: tools/replay_schedule.cpp:126-139 (late_gem_band); tools/ch_probe/experiments/play_chart.py:599-604 (moved_band)
- Differ at: an end equal to the back edge, strict: the C++ band is [back, back] strict, with no judge time and no marker; Python gives no band.
- Changes: none beyond the above
- Words: none
- Open: open: needs a chart where aim_end_ms is at a squeeze-out's back edge
- Engine pay home: no

### L-F1-015
- Source: F1-main-08, verifier V01
- Ref: main
- Kind: K3 and an edge split
- Verdict: holds
- What: At a squeeze-out's late gem, a read end exactly at the back edge leaves the band empty but does not take the fallback, because the fallback test is strict.
- Homes: tools/replay_schedule.cpp:963 (if_end_after_ms), comment at :957-961; tools/replay_schedule.cpp:983 (if_end_before_ms), comment at :978-980; tools/replay_schedule.cpp:252-258 (the thresholds, comment at :252-253); tools/ch_probe/experiments/play_chart.py:538 (read_end_ms > if_end_after_ms); play_chart.py:546 (read_end_ms < if_end_before_ms); play_chart.py:598-604 (moved_band, own_now_ms >= p.window_to_ms)
- Differ at: a squeeze-out late gem with the read end exactly at if_end_after_ms (own end at the back edge): moved_band gives no band, and the press is aimed at the back edge with no_frame_in_band; the fallback test is false, so the press goes to retimed=RETIMED_LATE with no band (play_chart.py:544-545). A squeeze-in at the front edge is consistent: band [f,f] is not empty, and "<" does not fire.
- Changes: The verifier says the docstring's "keep at equality" is a claim, not a ruling. The C++ comment at :957 says "reaches", which matches moved_band's >=. The threshold comes from the inverse of the conversion, so an exact equality may miss by one ulp (the smallest floating-point step); open. The finder's "TM-27" is the schedule's own label at tools/replay_schedule.cpp:248 ("a judge time equal to either edge is inside"), not a user word.
- Words: docs/audit/2026-10-03-fix-decisions.md:1848 (D319 Q8). The verifier says it is about how late a press may be judged in frames, not this edge. Decision log, not under ## Confirmed.
- Open: open: needs a run (a real chart whose read lands on a threshold) to show whether the case is reachable
- Engine pay home: no

### L-F1-016
- Source: F1-main-08 split 1, verifier V01
- Ref: main
- Kind: K3 and an edge split
- Verdict: holds
- What: The band test and the fallback test disagree at exactly the squeeze-out's back edge.
- Homes: tools/ch_probe/experiments/play_chart.py:538 (read_end_ms > if_end_after_ms); tools/ch_probe/experiments/play_chart.py:598-604 (moved_band); tools/replay_schedule.cpp:957-961 (comment, "reaches")
- Differ at: a read end exactly at the back edge: the band is empty; the fallback does not fire.
- Changes: The verifier says this split holds; it is the finder's.
- Words: none
- Open: open: needs a run
- Engine pay home: no

### L-F1-017
- Source: F1-main-09, verifier V02
- Ref: main
- Kind: K2 candidate
- Verdict: holds with changes
- What: The engine's end-pay test works from the chord's tick, and the compare's game side tests the chord's earliest planned press time against the game's stored end; both are inclusive, but they test different inputs.
- Homes: src/core/backend_value.h:26-34 (paid_by_sp_walk at line 28; after_sp_end at line 34); tools/ch_probe/experiments/sp_compare.py:571-596 (_check_end_chord); src/core/replay.cpp:171-188 (sets the score JSON's in_sp, row.in_sp = sp_paid > 0)
- Differ at: a chord exactly at the end: paid on both sides. A chord with an early press whose chord time is after the end: the engine side says after the end; the compare side says paid, because it reads the earliest planned press. The verifier calls this a different input, not a different answer.
- Changes: The verifier says the compare does not call paid_by_sp_walk or after_sp_end. Its Hydra side reads in_sp, which uses core::paid_by_sp with the backend leeway (src/core/backend_value.h:39-41, counted_without_squeeze). The compare keeps only chords with tick at or before deact_tick, where the offset is 0 or less, so the leeway cannot change the answer there. "No leeway" is true only because of that filter.
- Words: docs/audit/2026-10-03-fix-decisions.md:1840 (D319 item 2, Q7), in the decision log, not under ## Confirmed: "the end check fails when the last chord the game pays inside Star Power is not Hydra's deactivation chord". The user chose the label "Judge vs Hydra (Recommended)". Verifier: that label does not say how "pays inside" is worked out for the game; the earliest-planned-press rule has no user words behind it.
- Open: open: needs a live run or a replay (a chart where an early press sits on a chord past the end)
- Engine pay home: yes

### L-F1-018
- Source: F1-main-10, verifier V02
- Ref: main
- Kind: none given by the finder
- Verdict: holds
- What: After a head press with a planned end, the player reads the game's stored end and retimes from it; a read end is inside the range when it is at or within the steady-span limits, with both ends counted.
- Homes: tools/ch_probe/experiments/play_chart.py:972-985 and :1338-1355 (the two read sites); tools/ch_probe/engine.py:193-206 (sp_end: None when the active byte is clear); tools/ch_probe/experiments/play_chart.py:439-448 (_in_read_range); tools/replay_schedule.cpp:790-792 (read_low_ms and read_high_ms, from steady_spans); tools/replay_schedule.cpp:206-232 (anchor_lead_ms refuses only when moved > span)
- Differ at: none shown. A read end exactly at low or high is inside; a null side is open; sp_end None means "no activation read".
- Changes: none
- Words: none (the verifier says the candidate has no quotes)
- Open: none
- Engine pay home: no

### L-F1-019
- Source: F1-branch-01, verifier V02
- Ref: branch
- Kind: K5, with a K2 edge at the sub-tick versus whole-tick end (as the finder gave it)
- Verdict: holds with changes
- What: The branch adds an engine function, end_at_lead_ms, that places a moved end on a fractional tick, beside the whole-tick rule (plusmeasure) the engine uses for chords; the verifier finds no input where the two give different answers.
- Homes: src/core/squeeze_rating.cpp:33-42 (end_at_lead_ms; header src/core/squeeze_rating.h:164-176); src/core/timing.cpp:333-335 (SongTiming::plusmeasure); src/core/timing.cpp:242 (MeasureCount::tick_after; header src/core/timing.h:234-237); src/search/graph.cpp:53-57 (the caller of plusmeasure); src/core/squeeze_rating.cpp:13-23 (transfer_scale_between); src/core/model.cpp:~735-749 (Activation::meter_bars_at)
- Differ at: none shown. At lead exactly 0 both give the stored whole-tick end.
- Changes: The verifier says the finder's "no engine test" is wrong: tests/test_replay_schedule.cpp:2641-2643 checks that the end at a lead equals the ratio times the lead (one chart, one 20 ms lead, inside every steady span; test lines 2625-2635). The engine has no function that places an end from a moved press, so the whole-tick end exists only for a chord's own tick. The past is measured to the stored whole-tick end, so the moved end moves continuously from the engine's end at lead 0. The sub-tick form differs from the game's decimal end, which is a question of engine against game, not tool against engine.
- Words: docs/clone-hero/05-star-power.md:339-347 (SP-32, label "Hydra assumes it, never checked"; its Ruling line cites card c0e1259d's choice "Exact count in both modes (Recommended)"). docs/sessions/2026-10-14-c0e1259d.md:31 (a card quote, not a filed ruling; it covers a whole number of measures in both modes, not "floored to a whole tick"). tests/single_owner/rules/core.json:1076 (a scan row, not a ruling).
- Open: open: needs a live run (SP-32 says the game stores a decimal) to show whether any real chart has a lead where the sub-tick end and a game stored end differ enough to change a pass line
- Engine pay home: yes

### L-F1-020
- Source: F1-branch-01 split 1 (the finder's S1), verifier V02
- Ref: branch
- Kind: K5, with a K2 edge
- Verdict: does not hold
- What: The finder's S1 says the moved end is sub-tick while the engine's rule for an end is whole-tick, so the two differ by up to one tick.
- Homes: src/core/squeeze_rating.cpp:33-42 (end_at_lead_ms); src/core/timing.cpp:333-335 (SongTiming::plusmeasure)
- Differ at: none shown. The engine has no function that places an end from a moved press, so there is no engine answer to the same input.
- Changes: The verifier says S1 as written does not hold. The engine has no second answer to the same input.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-021
- Source: F1-branch-02, verifier V02
- Ref: branch
- Kind: K5
- Verdict: holds
- What: Two walks of one change list answer the same question, the last and first change around a tick and around a moment, and the verifier finds no row where they disagree.
- Homes: src/core/squeeze_rating.cpp:133-144 (measure_length_changes); src/core/squeeze_rating.cpp:149-162 (spans_at); src/core/squeeze_rating.cpp:166-173 (steady_spans); src/core/squeeze_rating.cpp:175-188 (steady_spans_at_ms); src/core/squeeze_rating.h:99-105 (header comment)
- Differ at: none shown
- Changes: The verifier adds that the tick version compares integer ticks and the moment version compares doubles. For a value a hair off a change's ms, the float decides.
- Words: none (code comments only)
- Open: none
- Engine pay home: no

### L-F1-022
- Source: F1-branch-03, verifier V02
- Ref: branch
- Kind: K5
- Verdict: holds with changes
- What: MeasureCount::ticks_at turns a count position into a tick position, and tick_after adds whole measures to a whole tick, so the two answer different questions.
- Homes: src/core/timing.cpp:225-233 (measures_at); src/core/timing.cpp:235-240 (ticks_at); src/core/timing.cpp:242-282 (tick_after); src/core/timing.h:226-237 (declarations)
- Differ at: a whole number of measures added inside one span: tick_after gives the tick plus floor(add times ticks per measure); ticks_at(measures_at(ticks) plus add) gives the same number up to double rounding, so it can land a hair under a whole tick.
- Changes: The verifier says the finder's "ticks_at is the doubles route to the question tick_after answers exactly" is overstated. end_at_lead_ms feeds ticks_at a fractional position, which tick_after cannot take.
- Words: none (code comments only)
- Open: none
- Engine pay home: no

### L-F1-023
- Source: F1-branch-04, verifier V02
- Ref: branch
- Kind: K1 on main becomes K5/K2-adjacent on the branch (as the finder gave it)
- Verdict: holds with changes
- What: On the branch, a lead's end shift comes from the engine's end at that lead when timing is given, and from the ratio times the lead when it is not; the second form stands for one steady tempo, and production never reaches it.
- Homes: tools/replay_schedule.cpp:101-116 (end_shift_ms); src/core/squeeze_rating.cpp:33 (end_at_lead_ms); src/core/note_window.cpp:67 (scaled_anchor_ms); src/core/note_window.cpp:94-96 (transfer_side); tools/replay_schedule.h:76-81 (the struct comment)
- Differ at: a lead crossing a tempo or meter change between press and end: with timing, the true move; without timing, still the ratio times the lead (see the split row). A lead of 0 gives 0 both ways. A negative lead flips direction with timing; without timing, a negative lead gives a positive shift for an early anchor.
- Changes: The verifier says production sets g.timing at tools/replay_schedule.cpp:797, the only place that builds a geometry; the null path is reached only by tests (for example tests/test_replay_schedule.cpp:2652). The verifier also confirms the finder's last paragraph: the read after chord x takes its anchor from end_anchor_tick(step) (tools/replay_schedule.cpp:886 and :906-907), and that anchor can be a clamp earlier than x.
- Words: none (code comments only)
- Open: open: needs a chart or a run (whether a real chart has a step whose end_anchor_tick names a clamp earlier than chord x)
- Engine pay home: no

### L-F1-024
- Source: F1-branch-04 split 1 (the finder's S2), verifier V02
- Ref: branch
- Kind: K1 on main becomes K5/K2-adjacent on the branch
- Verdict: holds
- What: With timing and without it, the same lead moves the end differently across a tempo change.
- Homes: tools/replay_schedule.cpp:101-116 (end_shift_ms, both forms); tools/replay_schedule.h:76-81 (the struct comment)
- Differ at: a lead whose move crosses a change between press and end: with timing, the true move; without timing, the ratio times the lead.
- Changes: The verifier says the no-timing form stands for one steady tempo by the struct's own comment, and production never reaches it.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-025
- Source: F1-branch-04 split 2 (verifier-added), verifier V02
- Ref: branch
- Kind: K1 on main becomes K5/K2-adjacent on the branch
- Verdict: holds
- What: The lead and its rooms come from end_at_lead_ms, which is true across a change, while feasible comes from the engine's squeeze_window_ends, which uses one ratio; across a change the two can disagree.
- Homes: tools/replay_schedule.cpp:152-159 and :178-193 (rooms and lead from end_at_lead_ms); tools/replay_schedule.cpp:845 (feasible); src/core/note_window.cpp:112-125 (squeeze_window_ends; safe_ms = anchor_side * priced->ratio + squeeze_side - needed)
- Differ at: a squeeze across a change: a room can be negative while feasible is true, or the other way. Not run on a chart.
- Changes: The verifier gives no separate verdict; this row takes its listing as holds. The verifier lists it for the main session because the two answer neighbouring questions (where the planned presses sit, and whether the squeeze fits by Hydra's rating). Whether it is a split depends on the question each is meant to answer.
- Words: none
- Open: none written by the verifier
- Engine pay home: no

### L-F1-026
- Source: F1-branch-05, verifier V02
- Ref: branch
- Kind: K2 resolved on main (formula), now K3 (new numbers)
- Verdict: holds with changes
- What: On the branch, the equal-room lead is found by halving for up to 200 rounds, and a closed steady-tempo formula is kept for when the room at zero is not above zero.
- Homes: tools/replay_schedule.cpp:118-129 (last_lead_that_fits: 200 rounds, stops when mid <= lo or mid >= hi, returns lo); tools/replay_schedule.cpp:136-159 (equal_room_lead_ms, with its comment); tools/replay_schedule.cpp:132-134 (squeeze_end_at_lead_ms)
- Differ at: a tempo change inside the span: the halving finds the root of the true move, and the closed form gives the steady-tempo root; the two agree only when the move is the steady ratio.
- Changes: The verifier corrects the finder's line numbers ("branch lines 58-80" and "81-90" are not the real lines). It adds that with several squeezes on one anchor, anchor_lead_ms takes the largest equal-room lead (tools/replay_schedule.cpp:213-219), which can compare a positive halving result with a negative closed-form value. For a returned lead above 0 it checks nothing about the other squeezes' rooms (:236). The verifier found no document that names 200 (a git grep for halving, last_lead_that_fits and equal_room over the docs).
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9), in the decision log, not under ## Confirmed: "hydra already knows what timing you need and it can be split equally". The comment at tools/replay_schedule.cpp:136-137 quotes it. Also docs/audit/2026-11-08-player-audit/questions.md:265 and docs/sessions/2026-11-08-31e4f22f.md:31 (a card quote, not a filed ruling). Verifier: it covers Hydra's rated need shared equally between the two presses, and says nothing about tempo changes, halving or a cap. No hit for "split equal" or "equal room" under docs/agents or docs/adr.
- Open: none
- Engine pay home: no

### L-F1-027
- Source: F1-branch-05 split 1 (the finder's S3), verifier V02
- Ref: branch
- Kind: K3
- Verdict: holds
- What: The closed steady-tempo form is used when the room at zero is not above zero, and the halving otherwise; the two agree only when the move is the steady ratio.
- Homes: tools/replay_schedule.cpp:148-151 (the code's comment, "read only to say so"); tools/replay_schedule.cpp:155 (the closed-form line, per the finder's report); tools/replay_schedule.cpp:235-236 (anchor_lead_ms clamps a negative lead to 0)
- Differ at: a tempo change inside the span: the closed form and the halving give different leads.
- Changes: The verifier says the closed form for a room at zero that is not above zero is never placed as a press, because anchor_lead_ms clamps a negative lead to 0. It is not shown to be a second answer to a placed lead.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-028
- Source: F1-branch-06, verifier V02
- Ref: branch
- Kind: K3
- Verdict: holds with changes
- What: The branch deletes the tool's refusals of an anchor's lead that crosses a tempo or meter change, and of a lead below zero, and clamps a negative lead to zero; a press that main refused is now placed.
- Homes: tools/replay_schedule.cpp:198-253 (branch anchor_lead_ms; comments at :225-234); tools/replay_schedule.cpp:162-235 (main anchor_lead_ms, with the refusals)
- Differ at: a lead crossing a change: main refuses; the branch returns the lead. A lead below zero: main refuses; the branch returns 0 if every squeeze on the anchor has both rooms at 0 or more (the test is < 0.0, so exactly 0 passes), and otherwise refuses, naming the rooms. An end-span read check: main refuses; the branch does not check.
- Changes: The verifier says the finder named two removed refusals, and the code removed three, including the read end's span (tools/replay_schedule.cpp:216-233 on main). Every row where main refused and the branch accepts is a visible change. The verifier found no card, plan or decision for it. The commits are 5444ea52b and ceb3bfb32 (session aa0ce9ac). git grep for aa0ce9ac under docs at a1f07c97 finds nothing, and docs/sessions at a1f07c97 has no card for that id.
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9), in the decision log, not under ## Confirmed. The verifier says the user's Q9 words do not cover refusals or tempo changes.
- Open: none
- Engine pay home: no

### L-F1-029
- Source: F1-branch-07, verifier V03
- Ref: branch
- Kind: K2 (two languages, plus a "plan" and an older "stored" rule), K3 (the step size)
- Verdict: holds with changes
- What: On the branch, a read end is turned into an own end by a conversion measured from the planned ends in C++, and in Python from the planned ends for files marked "plan" and from the stored ends for files with no such key.
- Homes: tools/replay_schedule.cpp:260-272 (plan_conversion); tools/replay_schedule.cpp:274-293 (read_range_around_plan); tools/replay_schedule.cpp:295-298 (own_at_read_ms); tools/replay_schedule.cpp:302-305 (read_at_own_ms); tools/ch_probe/experiments/play_chart.py:448-455 (_conversion_base); tools/ch_probe/experiments/play_chart.py:458-467 (own_end_now_ms); tools/replay_schedule.cpp:237-239 (main's end_conversion, the older rule)
- Differ at: none shown on the branch's own files. For a file with no conversion_from key, Python takes the stored ends as its base (see the split row).
- Changes: The verifier says the finder's branch line numbers (203-215, 217-236, 238-241, 245-250) are wrong; the numbers above are the verifier's. It says the Python docstring's "worked out the conversion" is loose. C++ writes "plan" when p.link is set, and null otherwise (the C++ line 1518, in tools/replay_schedule.cpp). Python never reads that null case (play_chart.py:424-425). The 1e-3 ms step first appears in ceb3bfb32, with no ruling.
- Words: none. The verifier searched the decision log and docs/agents/rulings/ for a ruling on the 1e-3 ms step and found none.
- Open: open (the verifier's words): read_at_own_ms divides by the conversion (cpp 304) and nothing checks it is above zero there. Not settled; it needs a run only if someone wants it.
- Engine pay home: no

### L-F1-030
- Source: F1-branch-07 split 1, verifier V03
- Ref: branch
- Kind: K2 (two languages, plus a "plan" and an older "stored" rule)
- Verdict: holds
- What: For a file with no conversion key, Python uses the stored ends as its base, while the branch's C++ no longer writes that rule; a file made by main's tool and played by the branch's player takes the older rule.
- Homes: tools/ch_probe/experiments/play_chart.py:453-455 (stored ends as the base); tools/replay_schedule.cpp:237-246 and :789 (main, which wrote the stored-end rule)
- Differ at: none shown; no chart
- Changes: The verifier says this is what the code does, and whether it is a problem is for the main session. It gives no separate verdict; this row takes its listing as holds.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-031
- Source: F1-branch-08, verifier V03
- Ref: branch
- Kind: K5-adjacent (the tool builds a steady-span rule on the engine's steady_spans_at_ms), K3
- Verdict: holds with changes
- What: The tool combines the engine's nearest-change lookup on each end into one read range, taking the nearer side after converting the own end's span.
- Homes: tools/replay_schedule.cpp:274-293 (read_range_around_plan; calls steady_spans_at_ms at aim_end_ms and own_end_ms); src/core/squeeze_rating.cpp:46-59 (steady_spans_at_ms, as the V03 verifier numbers it; the V02 verifier gives :175-188 for the same function at the same ref, a conflict left for the main session); src/core/squeeze_rating.h near line 100 (header)
- Differ at: none shown
- Changes: The verifier says "no engine owner in src" is only partly right. steady_spans_at_ms is an engine function, and its header says "The schedule's read ranges around a planned end read it". The tool owns the combination. The "K5-adjacent" label is off, because K5 is core code and this code sits in the tool.
- Words: none (code comments)
- Open: none
- Engine pay home: no

### L-F1-032
- Source: F1-branch-09, verifier V03
- Ref: branch
- Kind: K2 candidate carried through
- Verdict: holds with changes
- What: The tool finds the step read after a chord by exact tick, then reads that step's anchor from the engine; the engine also has a bars-left loop that finds the step in force, which the finder did not name.
- Homes: tools/replay_schedule.cpp:725-732 (step_on; the verifier starts the comment at 725); src/core/model.cpp:797-801 (Activation::end_anchor_tick); src/core/model.cpp:735-750 (the meter_bars_at loop; header src/core/model.h:713-723); tools/replay_schedule.cpp:906 and :911 (the calls that feed step_on's result into end_anchor_tick)
- Differ at: a chord tick equal to a step's tick: the same answer (the last step with that tick). A chord between two steps' ticks: step_on gives none and the tool refuses ("has no SP-end step on chord"); the engine loop gives the earlier step. Before the first step: step_on gives none; the engine loop gives step 0.
- Changes: The verifier says the claim that no src function gives the step read after a given chord is not complete. meter_bars_at holds the loop, but it returns bars, not a step index. The verifier confirms the branch moved the read's anchor from the chord to the step's anchor, which is the engine's D1 rule (the comment in src/core/model.cpp:797-798). Main read from the chord's own tick (main :731 and :753).
- Words: none (code comments)
- Open: none
- Engine pay home: yes

### L-F1-033
- Source: F1-branch-09 split 1, verifier V03
- Ref: branch
- Kind: K2 candidate carried through
- Verdict: holds
- What: At a chord between two steps, the tool refuses where the engine's bars-left loop picks the earlier step; the two are related questions, not obviously the same one.
- Homes: tools/replay_schedule.cpp:725-732 (step_on); src/core/model.cpp:735-750 (the meter_bars_at loop)
- Differ at: a chord tick between two steps: the tool refuses; the engine loop gives the earlier step.
- Changes: The verifier says the engine's loop answers how many bars are left at this tick, for the gauge. The tool answers which end the player reads after this chord. The verifier found no chart where the rows differ. It gives no separate verdict; this row takes its listing as holds.
- Words: none
- Open: open: needs a chart where a read chord is not a step tick
- Engine pay home: yes

### L-F1-034
- Source: F1-branch-10, verifier V03
- Ref: branch
- Kind: K6-adjacent / dead code
- Verdict: holds with changes
- What: The engine has a function that pairs a step with its anchor and its end, nothing on the branch calls it, and the tool rebuilds the same pair by hand at each call.
- Homes: src/core/squeeze_rating.cpp:44-49 (step_end_at_lead_ms); src/core/squeeze_rating.h:180 (declaration); tools/replay_schedule.cpp:114-115, :256-257, :906-907, :928 and :947-948 (direct calls to end_at_lead_ms with end_anchor_tick and sp_end_steps[step].end_tick)
- Differ at: none shown (the same pair, the same call)
- Changes: The verifier says the caller question is settled: no caller anywhere on the branch (a git grep over the whole repo finds only the definition and declaration). It does not exist on main, and commit 5444ea52b added it. Whether the rebuilt pair is a finding is for the main session.
- Words: none. Nothing in docs names it.
- Open: none
- Engine pay home: no

### L-F1-035
- Source: F1-branch-11, verifier V03
- Ref: branch
- Kind: none given by the finder
- Verdict: holds with changes
- What: The branch changes only the floor in the player's band functions; at the late gem's back edge, the band check and the fallback test still differ in strictness.
- Homes: tools/ch_probe/experiments/play_chart.py:572 (fallback test, read_end_ms > if_end_after_ms); play_chart.py:580 (squeeze-in test, <); play_chart.py:656-657 (_ending_at keeps a one-point band at the front edge); play_chart.py:675-686 (moved_band, own_now_ms >= window_to_ms); tools/replay_schedule.cpp:174 (late_gem_band); tools/replay_schedule.cpp:311-313 (comment, "is empty once the end reaches that edge"); tools/replay_schedule.cpp:163 (band_middle_ms); tools/replay_schedule.cpp:169-172 (end_band)
- Differ at: a read exactly at the late gem's threshold: the band is empty (moved_band), and the fallback is not taken.
- Changes: The verifier says the finder names late_gem_band as a Python function. Python has none; it has end_band, band_middle_ms, moved_band and _ending_at, and the C++ has late_gem_band. The edge choices are at play_chart.py:571-572 and :580. Python end_band is at play_chart.py:407 and band_middle_ms at :412 (branch numbers). The verifier says the branch's changes to retime_from_end, _ending_at and moved_band touch only the floor (judge_after_ms), which the finder puts under F2.
- Words: none
- Open: open: needs a run
- Engine pay home: no

### L-F1-036
- Source: F1-branch-11 split 1, verifier V03
- Ref: branch
- Kind: none given by the finder
- Verdict: holds
- What: At a late gem's back edge, a read exactly on the threshold gets an empty band from one check and no fallback from the other.
- Homes: tools/ch_probe/experiments/play_chart.py:572 (read_end_ms > if_end_after_ms); play_chart.py:675-686 (moved_band); tools/replay_schedule.cpp:311-313 (comment)
- Differ at: a read exactly at the threshold: moved_band empties the band; the fallback test does not fire.
- Changes: none
- Words: none
- Open: open: needs a run
- Engine pay home: no

### L-F1-037
- Source: F1-wave2-01, verifier V03
- Ref: main
- Kind: K1 (one question, two answers inside the tool), or not a split depending on what each end is for; not graded by the finder
- Verdict: holds with changes
- What: The schedule names two ends for one activation: the deactivation node, which press timing and the end band use, and the point where Star Power is over as played, which the chord row's ends_sp flag prints.
- Homes: tools/replay_schedule.cpp:480-484 (comment); :492 (final_ends from deact_tick()); :493 (sp_ends from window_end_tick()); :547 (ends_sp); :873 (on_end); :993 (end band check); :1012 (deact_tick() for inside_moved_end); :396 (refusal with no steps); src/core/model.h:706-712 (window_end_tick header comment); src/core/model.cpp (deact_tick and window_end_tick)
- Differ at: an activation with a squeeze-out chord X before D: deact_tick gives D and window_end_tick gives X; ends_sp is true on X and false on D; line 993 skips D's chord for the end band.
- Changes: The verifier corrects the finder's row for a squeeze-out after D. Line 993 is "if (on_end && acts[end_act[c.tick]]->sqout_tick == std::nullopt)", so any set sqout_tick skips the end band, before, at or after D. The finder's "yes" there is wrong; the answer is no. The verifier also says the pairing is not new: tests/single_owner/rules/core.json already has a scan row for tools/replay_schedule.cpp that reads D ("Owner map row T5-8"), near line 2770.
- Words: docs/agents/rulings/code-and-engine.md:12, under ## Confirmed: "there should never be two different answers for where star power ends. ever." (session 61cee421). Verifier: this says one end. tests/single_owner/rules/core.json near line 2770 ("Owner map row T5-8"): a scan row, not a ruling.
- Open: none
- Engine pay home: yes

### L-F1-038
- Source: F1-wave2-01 split 1, verifier V03
- Ref: main
- Kind: K1 (one question, two answers inside the tool), or not a split depending on what each end is for
- Verdict: holds
- What: For a squeeze-out before D, the chord row says Star Power ends on X, while the press timing and end band for D's chord measure from D; the engine's own comments name two questions, "would end with nothing squeezed out" and "as played".
- Homes: tools/replay_schedule.cpp:547 (ends_sp, from sp_ends); tools/replay_schedule.cpp:873 and :993 (end judgement from D); src/core/model.cpp (deact_tick and window_end_tick)
- Differ at: the squeeze-out-before-D case: ends_sp is on X, and the end judgement is on D.
- Changes: none
- Words: see the row for F1-wave2-01 (docs/agents/rulings/code-and-engine.md:12, under ## Confirmed: the one-end rule says there is one end).
- Open: none
- Engine pay home: yes

### L-F1-039
- Source: F1-wave2-02, verifier V03
- Ref: both
- Kind: none given by the finder
- Verdict: holds
- What: On an anchor with several squeezes, the tool uses the largest equal-room lead for all of them and does not check each squeeze's own rooms.
- Homes: main: tools/replay_schedule.cpp:162-235 (anchor_lead_ms; largest lead at :175-183; every squeeze split at :662; rooms written at :687-688; feasible at :691). Branch: tools/replay_schedule.cpp:198-253 (anchor_lead_ms; largest lead at :211-219; chosen = max(0, lead) at :235; early return at :236; room check at :242-251)
- Differ at: one squeeze with a lead below 0: main refuses (tools/replay_schedule.cpp:192-198); the branch uses 0 and checks both rooms, accepting exactly 0 (cpp 244). Two squeezes at 20 and 35: both use 35, and neither ref checks the first squeeze's own rooms.
- Changes: The verifier says the branch's room check runs only when the lead was clamped. The squeeze press room is side_s minus the absolute value of aim_end minus squeeze_ms (cpp 192), so it need not rise with the lead; nothing bounds it at a lead of 0 or more. No chart shown.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-040
- Source: F1-wave2-03, verifier V03
- Ref: branch
- Kind: none given by the finder
- Verdict: holds
- What: The refusal of a lead that crosses a steady span was added on main on 2026-11-08 and removed on the branch on 2026-11-25; no user words for crossing a tempo change are on record.
- Homes: tools/replay_schedule.cpp main :186-187 (refusal comment); commit b60fd96dd (main, 2026-11-08); commit c1053c6ce (main, 2026-11-13, the read end's span); branch commits 32d83694d, 5444ea52b and ceb3bfb32 (session aa0ce9ac); commit fe7f4bd29 (main, 2026-11-22, zero lead allowed); removed plan docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md, read with git show 9f6ad74b5^: (line 63)
- Differ at: a lead crossing a change: main refuses; the branch accepts. A lead below zero: main refuses; the branch clamps to 0. A lead exactly 0: main refused until fe7f4bd29, then allowed; the branch allows.
- Changes: The verifier confirms each history fact and each subject quote. The body of commit 32d83694d says the lead is clamped to the range from zero to the largest every steady span allows; later commits removed that.
- Words: the removed plan at line 63: "A ratio is true only while the end stays between two tempo or time signature changes. The schedule already refuses a lead that moves the anchor or the own end past such a change." A plan, not user words. Its Question 1 (about where a middle step's ratio is stored) is not about the refusal. docs/agents/rulings/ has no hit for "steady" or "tempo change". The decision log has only D17 (a hover hint) and a spec line on a meter. No card for aa0ce9ac.
- Open: none
- Engine pay home: no

### L-F1-041
- Source: F1-wave2-04, verifier V04
- Ref: branch
- Kind: K6-adjacent
- Verdict: holds
- What: The step form of the end-at-lead function has no caller on the branch; every reader uses the tick form.
- Homes: src/core/squeeze_rating.cpp:44 (definition); src/core/squeeze_rating.h:180 (declaration)
- Differ at: none (no input changes the answer)
- Changes: The verifier says the finder's "K6-adjacent" label is a reading of the result; the code facts are right.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-042
- Source: F1-wave2-05, verifier V04
- Ref: branch
- Kind: none given by the finder
- Verdict: holds with changes
- What: One test checks that inside a steady span the engine's end at a lead is the ratio times the lead, on one timing with a tempo change, no time-signature change, and one 20 ms lead.
- Homes: tests/test_replay_schedule.cpp:2593-2653 (the test case starts at about 2617; the lines above it are the helper plan_equal_split); src/core/squeeze_rating.h (the comment "transfer_scale_between is this rule's slope at a lead of zero, so inside the steady spans the end moves exactly the ratio times the lead")
- Differ at: none shown
- Changes: The verifier says the finder's row "MsIndex::tick_at_ms on its own: no test found" is false. tests/test_timing.cpp tests it at lines 333, 524-541 and 583-594. MeasureCount::ticks_at has no direct test. measures_at_tick_f has direct tests at tests/test_timing.cpp:353-364. The "every span exceeds the lead" check passes an unset span as fitting, which the finder's wording leaves out. Other tests at tests/test_replay_schedule.cpp:2662, :2706 and :2728 cross a change; the verifier did not read them.
- Words: none (the header comment is quoted word for word)
- Open: none
- Engine pay home: no

### L-F1-043
- Source: F1-wave2-06, verifier V04
- Ref: branch
- Kind: none given by the finder
- Verdict: holds
- What: Before the song's first tick, the tick and measure functions run the opening tempo and meter backwards, while the display clamps to tick zero, so the two give different ticks for a press before time zero.
- Homes: src/core/timing.cpp:35-39 (index_at: "or 0 before the first entry: a key before the first one reads the opening entry"); src/core/timing.cpp (MsIndex::ms_at_tick_f and MsIndex::tick_at_ms, which use the first section for a key before it); src/core/timing.cpp:223 (span_at), :225-233 (measures_at), :235-239 (ticks_at); src/core/timing.cpp:351-354 (SongTiming::display_tick_at_ms: "return tick < 0 ? 0 : tick"); src/core/squeeze_rating.cpp:33-42 (end_at_lead_ms, no clamp)
- Differ at: a press time below 0 ms: end_at_lead_ms gives a negative tick, with the first section's tempo and meter run backwards; display_tick_at_ms gives 0. A press at exactly 0 ms gives tick 0 both ways.
- Changes: none. The verifier confirms the D325 and TM-11 quotes.
- Words: docs/audit/2026-10-03-fix-decisions.md:1875 (D325), in the decision log, not under ## Confirmed: the engine's clock is below zero through every song's lead-in. docs/clone-hero/03-timing.md:111 (TM-11), a Clone Hero page, not a ruling: "The raw clock starts at least one second before chart time 0".
- Open: open: needs a live read (whether the game's own timeline before time 0 runs the opening tempo and meter backwards, as end_at_lead_ms does)
- Engine pay home: no

### L-F1-044
- Source: F1-wave2-07, verifier V04
- Ref: branch
- Kind: none given by the finder
- Verdict: holds with changes
- What: Inside src, only end_at_lead_ms places a sub-tick end, and the search places every end as a whole tick; inside tools, two other pieces place an end in milliseconds by a straight-line rule, which the verifier says answer a different question.
- Homes: src/search/graph.cpp:53-58 (ScoreGraph::plusmeasure, used at :317, :321, :323, :402, :409); src/core/timing.cpp:333 (SongTiming::plusmeasure, which calls tick_after); src/search/engine.cpp:1092-1093 (sp_end_time = mit->second.to_tick) and :1353 (sqin_time); src/core/sqout_chord.h:108 (comment on one tick of slack, "plusmeasure's rounding (decision D40, recorded in ADR 0014)"); src/app/preview_view.cpp:393-399 (reads measure_count spans; places nothing) and :436 (reads window_end_tick); src/core/model.cpp:746-747 (measures between a tick and an end; places nothing); src/core/squeeze_rating.cpp:33-42 (end_at_lead_ms; callers tools/replay_schedule.cpp:114, :115, :256 and :257); tools/replay_schedule.cpp:302 (read_at_own_ms, used at :1130 and :1150); tools/ch_probe/experiments/play_chart.py:458 (own_end_now_ms); tools/replay_schedule.cpp:112-116 (end_shift_ms; its no-timing branch returns ratio times lead)
- Differ at: none shown
- Changes: The verifier says the headline is true only inside src. In tools, tools/replay_schedule.cpp:302 (read_at_own_ms) and its Python mirror, tools/ch_probe/experiments/play_chart.py:458, place an own end for a read end by the stored conversion, and end_shift_ms's no-timing branch returns ratio times lead. These answer a different question, so the verifier does not call them a split. The finder did not search tools for this.
- Words: none for this row. The header words of squeeze_rating.h are quoted word for word. D40 is in the decision log (docs/audit/2026-10-03-fix-decisions.md, line 97, per the verifier), not under ## Confirmed. ADR 0014 line 300: "### Three numbers the extreme-tempo rules use (D40)".
- Open: none
- Engine pay home: yes

### L-F1-045
- Source: F1-wave2-08, verifier V04
- Ref: main
- Kind: none given by the finder
- Verdict: holds with changes
- What: The tool decides whether a chord is paid past a moved end by comparing ms, while the engine has an ms form of the same pay test (core::paid_by_sp_walk) that the tool does not call.
- Homes: tools/replay_schedule.cpp:1005-1022 (the comment at main; :1012 acts[a]->deact_tick(); :1014 moved_end = ms_of(*d) + final_shift[a]; :1015 if (c.ms <= moved_end) continue;; :1019 the inside_moved_end band); src/core/backend_value.h:28 (paid_by_sp_walk: offset_ms <= 0.0); src/core/backend_value.h:34 (after_sp_end: chord_tick > end_tick); src/core/backend_value.h:40 (core::paid_by_sp, a caller of paid_by_sp_walk)
- Differ at: none shown. A chord with ms below or exactly at the moved end: the tool continues (no band), and the engine pays it. A chord above the moved end: the tool gives the inside_moved_end band, and the engine does not pay it at the moved end.
- Changes: The verifier says "The engine has no function for a moved, sub-tick end, so the tool compares ms" overstates. The engine has an ms form of the same pay test, core::paid_by_sp_walk(offset_ms), which the tool does not call (a git grep for paid_by_sp_walk and after_sp_end at f70b623ac finds nothing in tools). c.ms <= moved_end gives the same truth value as paid_by_sp_walk(c.ms - moved_end). Under the verifier's check ("reading an engine value is not asking the engine"), this file reads deact_tick() and decides the side itself. The engine's other callers are src/search/engine.cpp:1306 and model.h:322. The verifier also notes lines tools/replay_schedule.cpp:1010-1011, which skip an anchor shifted later and the activating chord's own row; the finder's table left these out.
- Words: none (the quoted comment is code)
- Open: none
- Engine pay home: yes

### L-F1-046
- Source: F1-wave2-09, verifier V04
- Ref: main
- Kind: none given by the finder
- Verdict: holds
- What: The equal-room formula on main traces to two commits, and its comment quotes the user's "it can be split equally"; the 200-round halving on the branch has no user words on record.
- Homes: tools/replay_schedule.cpp:109-122 (main equal_room_lead_ms; lines 109-117 and 120-122 from commit 9e9ffd33c, 2026-11-21; lines 118-119 from b60fd96dd, 2026-11-08); branch: tools/replay_schedule.cpp:152 (equal_room_lead_ms), :122 (last_lead_that_fits, halving, 200 rounds), :155 (the at_zero <= 0.0 steady-form line)
- Differ at: none shown
- Changes: The verifier says the finder's comment line numbers (146-151) are a few lines early; the branch comment starts at line 136. It adds that last_lead_that_fits is also used at tools/replay_schedule.cpp:479 on the branch, for a different room search, so the halving has two users.
- Words: docs/audit/2026-10-03-fix-decisions.md:1845 (D320 item 1, Q9), in the decision log, not under ## Confirmed: "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". The code comment at tools/replay_schedule.cpp:110 quotes it. Verifier: it covers Hydra's rated need split equally between the two presses; it says nothing about tempo changes or the halving.
- Open: none
- Engine pay home: no

### L-F1-047
- Source: F1-main side note 1, verifier V01
- Ref: main
- Kind: none (side note)
- Verdict: holds
- What: Two functions are both named end_band: one in play_chart.py builds a dict, and one in replay_schedule.cpp builds a band.
- Homes: tools/ch_probe/experiments/play_chart.py:395; tools/replay_schedule.cpp:132
- Differ at: none shown (the two do different jobs)
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F1-048
- Source: F1-main side note 2, verifier V01
- Ref: main
- Kind: none (side note)
- Verdict: holds with changes
- What: The engine's squeeze-ratio header names the functions the tool reads, but leaves out step_transfer_scale, which the tool also calls.
- Homes: src/core/squeeze_rating.h:16-23 (the header); tools/replay_schedule.cpp:641, :738, :766 and :782 (step_transfer_scale calls)
- Differ at: none shown
- Changes: The verifier says the header understates by one function, step_transfer_scale. It does name steady_spans. squeeze_window_ends (src/core/note_window.cpp), and end_anchor_tick and squeeze_end_step (src/core/model.cpp), are not names that header would carry.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-049
- Source: F1-main side note 3, verifier V01
- Ref: main
- Kind: none (side note)
- Verdict: holds
- What: The TypeScript scheduler holds no SP end rule; it carries end_read_after and the retime.
- Homes: tools/ch_mcp/agent/press_schedule.ts:74, :126, :511, :807 and :907
- Differ at: none shown
- Changes: The verifier checked the names at those lines. It did not check the finder's pointer that band edge rules belong to F2.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-050
- Source: F1-main side note 4, verifier V01
- Ref: main
- Kind: none (side note)
- Verdict: holds with changes
- What: The ch_mcp tools print or pass an end but hold no end rule of their own.
- Homes: tools/ch_mcp/game_tools.py:272-310 (activation_end_lines; planned_end_ms at :282 and :297); tools/ch_mcp/kit_tools.py:693 and :851 (end_read_after); tools/ch_mcp/sp_tools.py:102-103 and :570 (prints the game's end); tools/ch_mcp/bot_run.py (no end name)
- Differ at: none shown
- Changes: The verifier says the files are under tools/ch_mcp/, not tools/ch_probe/. The cited lines hold.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-051
- Source: F1-main side note N1, verifier V01
- Ref: main
- Kind: K6
- Verdict: holds
- What: The Clone Hero page cites two constants, kFrameMs and kJudgeEarlyMs, in replay_schedule.cpp, and that file holds neither.
- Homes: docs/clone-hero/05-star-power.md:365 (the page's cite); tools/replay_schedule.cpp:18-24 (comment: the schedule keeps no millisecond value of its own)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F1-052
- Source: F1-main side note N2, verifier V01
- Ref: main
- Kind: K6
- Verdict: holds
- What: The Clone Hero page names SongTiming::sp_end_ms and activation_initial_end_times at places that do not hold them.
- Homes: docs/clone-hero/05-star-power.md:295 (the page's cite); src/core/timing.cpp:336-344 (ms_per_measure_at and measures_at_tick_f; no sp_end_ms in src/core); src/search/graph.h:179 (activation_initial_end_times)
- Differ at: none shown
- Changes: The verifier says activation_initial_end_times is at src/search/graph.h:179, not the page's line 167.
- Words: none
- Open: none
- Engine pay home: yes

### L-F1-053
- Source: F1-branch side note 1, verifier V02
- Ref: branch
- Kind: none (side note)
- Verdict: holds with changes
- What: The Clone Hero page cites plusmeasure at src/core/timing.cpp line 320 (and line 326 in one place); the function is at line 326 on main and line 333 on the branch.
- Homes: docs/clone-hero/05-star-power.md:159, :343 and :345 (cite line 320); :283 (cites line 326); src/core/timing.cpp:326 (main); src/core/timing.cpp:333 (branch)
- Differ at: none shown (line numbers only)
- Changes: The verifier says the page was already stale on main, not only on the branch as the finder said.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-054
- Source: F1-branch side note 2, verifier V02
- Ref: branch
- Kind: none (side note)
- Verdict: holds with changes
- What: A comment in the branch's replay_schedule.h cites the removed schedule-ratios plan by design-point number, and the numbering no longer matches the code.
- Homes: tools/replay_schedule.h:174-175 (cites the removed plan through git show 48401572); tools/replay_schedule.cpp:102 ("design point 4"); tools/replay_schedule.cpp:346 ("Design point 5 of docs/superpowers/plans/2026-11-07-player-limits.md")
- Differ at: none shown
- Changes: The verifier says the pointer is already in the "removed; git show" form, so it does not dangle. The point numbers are stale: the removed plan's point 4 is thresholds and fallbacks, and its point 5 is the steady-tempo rule. The finder's "not design point 5 any more" holds for the .h block. replay_schedule.cpp:346 cites a different plan.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-055
- Source: F1-branch side note 3, verifier V02
- Ref: branch
- Kind: none (side note)
- Verdict: holds
- What: Two ways in one file turn "early by x" into an end: a Press value through end_shift_ms, and a signed offset through end_at_offset_ms; a third place turns a press into a sign.
- Homes: tools/replay_schedule.cpp:255-258 (end_at_offset_ms); tools/replay_schedule.cpp:181 and :910 (anchor_goes_early ? -lead : lead)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F1-056
- Source: F1-branch side note 4, verifier V02
- Ref: branch
- Kind: none (side note)
- Verdict: holds
- What: Two scan-rule "why" texts in tests/single_owner/rules/core.json name end_shift_ms as the shift's owner and say end_at_lead_ms needs a fractional tick.
- Homes: tests/single_owner/rules/core.json:768-774 and :1076; tools/replay_schedule.cpp:96-130 (the unnamed namespace that holds end_shift_ms)
- Differ at: none shown
- Changes: The verifier says lines 768 and 773 are copies of test lines in tests/test_replay_schedule.cpp.
- Words: none (scan list text)
- Open: none
- Engine pay home: no

### L-F1-057
- Source: F1-branch side note 5, verifier V02
- Ref: branch
- Kind: none (side note)
- Verdict: holds
- What: The branch adds 137 lines to the play-chart test file.
- Homes: tools/ch_probe/tests/test_play_chart.py (git diff f70b623ac...a1f07c97 --stat: 137 insertions, 0 deletions)
- Differ at: none shown
- Changes: The verifier did not read the file's contents either.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-058
- Source: F1-branch side note N1 (the finder's note)
- Ref: branch
- Kind: none given by the finder
- Verdict: none (no verifier covered this note)
- What: The Clone Hero page still cites kFrameMs, and the branch has no such constant either.
- Homes: docs/clone-hero/05-star-power.md (the SP-30 block, which cites kFrameMs 3.0 at tools/replay_schedule.cpp line 37)
- Differ at: none shown
- Changes: none (not verified by a verifier)
- Words: none
- Open: none
- Engine pay home: no

### L-F1-059
- Source: F1-branch side note N2 (the finder's note)
- Ref: branch
- Kind: K6
- Verdict: none (no verifier covered this note)
- What: The Clone Hero page names SongTiming::sp_end_ms at src/core/timing.cpp line 340, a name the branch does not have.
- Homes: docs/clone-hero/05-star-power.md:295 (SP-27); src/core/timing.cpp (no sp_end_ms in src or tools; the finder found PathAct::sp_end_ms in src/app/preview_view.* and a parameter at src/core/model.h:143)
- Differ at: none shown
- Changes: none (not verified by a verifier)
- Words: none
- Open: none
- Engine pay home: no

### L-F1-060
- Source: F1-wave2 side note 1, verifier V03
- Ref: main
- Kind: none (side note)
- Verdict: holds with changes
- What: A main comment cites the removed schedule-ratios plan through a git show commit, and the pointer works.
- Homes: tools/replay_schedule.cpp:700 and :219 (main comments); commit 48401572 (a merge, 484015728, "Merge branch 'claude/ch-save-files'"); commit 9f6ad74b5 ("Remove the finished schedule-ratios plan")
- Differ at: none shown
- Changes: The verifier says the note's "was not checked" is now checked: git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md prints the plan.
- Words: none
- Open: none
- Engine pay home: no

### L-F1-061
- Source: F1-wave2 side note 2, verifier V03
- Ref: branch
- Kind: none (side note)
- Verdict: holds
- What: The branch commit 6df3c63d5 has a subject that says an anchor's lead may cross a tempo change, and a body that holds only trailers; it is a merge.
- Homes: commit 6df3c63d5 on branch a1f07c97 (parents b41e72fd5 and 4f277543c)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

### L-F1-062
- Source: F1-wave2 side note 3, verifier V03
- Ref: branch
- Kind: none (side note)
- Verdict: holds
- What: The developer doc names end_at_lead_ms as the engine's rule, and nothing in docs names step_end_at_lead_ms.
- Homes: docs/development.md:558 (branch)
- Differ at: none shown
- Changes: none
- Words: none
- Open: none
- Engine pay home: no

## Notes for the main session

- Every one of the 30 candidate ids is the Source of exactly one candidate row. No id was left unplaced.
- Side notes: all F1-main and F1-wave2 side notes have verifier verdicts. The two F1-branch notes labelled N1 and N2 were never covered by any verifier, so rows 058 and 059 carry no verdict.
- Conflict between verifiers: V02 gives steady_spans_at_ms at src/core/squeeze_rating.cpp:175-188 on the branch; V03 gives it at src/core/squeeze_rating.cpp:46-59 on the same branch. Row 031 gives both, and the main session should settle which is right.
- The 16 split rows are 004, 005, 006, 009, 011, 013, 014, 016, 020, 024, 025, 027, 030, 033, 036 and 038. Where a verifier gave no separate verdict, the row takes the verifier's listing as holds, and Changes says so.
