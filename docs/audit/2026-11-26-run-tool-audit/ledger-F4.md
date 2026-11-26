38 rows, covering 16 candidate ids (F4-main-01 to -11 and F4-wave2-01 to -05). The rows are 16 candidate rows, 10 split rows and 12 side-note rows. Ref for every row is main (f70b623ac).

### L-F4-001
- Source: F4-main-01, verifier V08
- Ref: main
- Kind: K1 (as the finder gave it; the verifier did not change it)
- Verdict: holds with changes
- What: The compare tool counts Hydra's gems, phrase ends, accent and ghost gems, and activations again from the score JSON rows, where the engine already has a gem count (Song::note_count) and a phrase-end count (Song::sp_phrase_count).
- Homes: tools/ch_mcp/compare_scorestats.py:67-81 (hydra_counts); src/core/song.cpp:92-96 and src/core/song.h (Song::note_count); src/core/song.cpp:83 (Song::sp_phrase_count); src/core/replay.cpp:124 (is_sp_phrase_end is ts.flag_sp); src/app/dynamics_breakdown.cpp:163 (count_dynamics, the app's ghost and accent count).
- Differ at: none shown for the counts: the tool and the engine agree at each input the verifier tried (a chord with no notes, two phrase ends on one chord, a phrase whose end has no chord, a chart with no accent or ghost). For a score JSON made at another difficulty or speed than the run, the tool does no check and never reads chartmode or speed_percent (see L-F4-002).
- Changes: The finder said no engine function counts accent and ghost gems. The verifier says that is wrong: count_dynamics in src/app/dynamics_breakdown.cpp:163 fills DynamicsCounts (ghost, accent, normal), and the song.h note_count comment says the Dynamics tab's Totals are pinned against it by test. Whether count_dynamics reads the chart the same way as the score JSON is open. The tool counts the JSON's dynamic words itself.
- Words: none. The verifier checked no user words for this row.
- Open: none.
- Engine pay home: yes

### L-F4-002
- Source: F4-main-01 split 1, verifier V08
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: The run's settings check compares the game's playback speed with the run's request, and it never reads the score JSON's speed_percent or chartmode, so nothing checks that Hydra's score was worked out for the speed and difficulty the game played.
- Homes: tools/ch_mcp/compare_scorestats.py:99-117 (_check_settings); tools/replay.cpp:511-512 (writes chartmode and speed_percent).
- Differ at: a score JSON worked out for another speed or difficulty than the one the game played: the tool shows no mismatch; a mismatch would show only as a different score or count.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-003
- Source: F4-main-02, verifier V08
- Ref: main
- Kind: K3 (as the finder gave it; the verifier kept it)
- Verdict: holds
- What: The compare tool judges a run by exact equality: total notes must equal the gem count, and notes hit, phrase counts, score, accent and ghost counts, and activation count must each equal Hydra's.
- Homes: tools/ch_mcp/compare_scorestats.py:135-171 and 185-186 (the pass lines); compare_scorestats.py:7-27 (header comment names each line's source); compare_scorestats.py:181-184 (base_score, reported only).
- Differ at: none shown between homes. Inside the tool: an empty players list or a bad index raises ValueError (lines 127-129); ch_compare catches it and main does not; modifiers compare in order; checksum compares case-sensitively; a score off by 1 fails.
- Changes: The verifier notes that D319 Q6 also says "every chord passes", which is not in this file; that half lives in score_compare (see L-F4-016).
- Words: D319 Q6 at docs/audit/2026-10-03-fix-decisions.md:1839, chosen "Source facts (Recommended)", side (a); the verifier says it covers "notes_hit, sp_phrases_earned and score equal Hydra's". D319 Q7 at docs/audit/2026-10-03-fix-decisions.md:1840, chosen "Judge vs Hydra (Recommended)", side (a); the verifier says it covers "total_notes against the gem count only". Neither is under ## Confirmed in docs/agents/rulings/ (both sit in the decision log). The verifier says the extra lines (accent and ghost counts, sp_phrases_total, sp_activations) are named in neither Q6 nor Q7.
- Open: none.
- Engine pay home: no

### L-F4-004
- Source: F4-main-02 split 1, verifier V08
- Ref: main
- Kind: not given (split)
- Verdict: does not hold
- What: The compare tool's score check reads final.total, the whole-chart total, while the engine also writes cum_onscreen_total per chord, the running total as the game's counter shows it.
- Homes: tools/ch_mcp/compare_scorestats.py:76 (final.total); src/core/replay.cpp:217 (row.cum_onscreen_total = cum.total() - solo_pending); src/core/replay.cpp:222 (out.final = cum).
- Differ at: none shown. The two agree at the song's end, because solo_pending is 0 on a solo's last chord and the engine throws if a solo chord lies in no section.
- Changes: The finder called this a split. The verifier's words: "the two are listed as one engine value kept two ways, not as differing answers." Read as the verdict, it does not hold as a split. (The verdict word is this ledger's reading of those words; the verifier gave no separate word.)
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F4-005
- Source: F4-main-03, verifier V09
- Ref: main
- Kind: K1 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The end-chord check in sp_compare works out which chord Star Power last paid in each activation, from the score JSON's in_sp flags and tick range, while the engine keeps a per-chord paid_by record that names the window that paid each chord.
- Homes: tools/ch_probe/experiments/sp_compare.py:571-596 (_check_end_chord); src/core/replay.cpp:158-189 (sets row.in_sp; pushes paid_by at 177-182); src/core/replay.h:212-217 (paid_by comment); src/core/backend_value.h:59-67 (paid_by_sp, "Did Star Power pay this row anything on this path?"); src/core/model.h:707 (Activation::deact_tick); tools/replay.cpp chord object, about 477-495 (writes in_sp, act_tick, deact_tick, deact_ms; no paid_by).
- Differ at: a chord exactly on deact_tick and paid: both include it. A chord after deact_tick, less than the leeway later in ms: the tool excludes it, and the engine counts it as paid (in_sp true, paid_by names the window; backend_value.h:39-41). A chord in the range that this window pays nothing but another overlapping window pays: the tool includes it (in_sp true), and the engine's paid_by names the other window only.
- Changes: The finder said the engine keeps the answer in paid_by. The verifier says that is wrong: paid_by is kept per chord, and no last-chord answer exists in the engine. The verifier searched deactivation chord, deact_chord, last chord.*inside and last paid in src, tools, docs/agents, docs/clone-hero and CONTEXT.md, and found none. The verifier also notes that docs/clone-hero/05-star-power.md SP-31 (lines 329-331) words the same comparison as "within 3 ms", while the tool compares by chord with no ms. The verifier did not call that a split.
- Words: none checked for this row. The SP-31 page is a Clone Hero fact page, not a ruling.
- Open: the verifier says whether the page and the tool are meant to be the same check is not settled in either text.
- Engine pay home: yes

### L-F4-006
- Source: F4-main-03 split 1, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: The tool's last chord stops at the deactivation node, while the engine can count a chord after that node as a paid backend row, so the two answer "last chord inside Star Power" differently.
- Homes: tools/ch_probe/experiments/sp_compare.py:571-596 (stops at deact_tick); src/core/backend_value.h:36-41 (counted_without_squeeze: counted "at or before the SP end, or less than the leeway ... after it"); src/core/replay.cpp:158-189.
- Differ at: a chord after deact_tick that is less than the leeway later in ms: the tool names the earlier chord as Hydra's deactivation chord; the engine's last paid chord is this later one.
- Changes: The verifier says this is not a second Star Power end. The two ask different questions (which chord is last paid, and whether a row is counted). The engine's end is one point (the deactivation node), and the 3 ms leeway only decides whether such a row is counted.
- Words: none.
- Open: the verifier says reaching this takes a chart with a chord within the leeway (3 ms) after an activation's end tick; it has not been shown to happen, since no real chart was found.
- Engine pay home: yes

### L-F4-007
- Source: F4-main-03 split 2, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: The tool counts a chord as inside Star Power when any window marks it in_sp, while the engine's paid_by names which window paid it; a chord in one activation's leeway that is also the next activation's frontend is paid by both.
- Homes: tools/ch_probe/experiments/sp_compare.py:571-596 (any in_sp counts); src/core/replay.cpp:153-157 (comment: paid by both windows); src/core/replay.cpp:177-182 (paid_by).
- Differ at: a chord in this window's range that this window pays nothing for and another overlapping window pays: the tool includes it (in_sp true); the engine's paid_by names the other window only.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F4-008
- Source: F4-main-04, verifier V09
- Ref: main
- Kind: K3 (as the finder gave it; the verifier kept it)
- Verdict: holds
- What: The game's end chord is taken from press times (judged times where the press log has them, planned times otherwise), and it is the last chord whose first press is at or before the game's end time.
- Homes: tools/ch_probe/experiments/sp_compare.py:589-596 (end_ms, paid, game = paid[-1]); sp_compare.py:125-150 (run_reach: judged times replace planned ones); sp_compare.py:585-588 (drop_row None gives FAIL).
- Differ at: none shown. The game side has no second home to compare with.
- Changes: The verifier adds, not as a correction, that the check reads timing only. It does not read the press log's score_before and score_after columns, so it answers "timed last", not "paid last". The verifier does not call this a split.
- Words: D319 Q7 at docs/audit/2026-10-03-fix-decisions.md:1840 (the end check: "the last chord the game pays inside Star Power is not Hydra's deactivation chord"). The verifier says it says nothing on how the game's chord is found. Not under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-009
- Source: F4-main-05, verifier V09
- Ref: main
- Kind: K4 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The sp_compare tool uses fixed time windows of 100 ms and 150 ms, and the 100 ms value serves five different questions.
- Homes: tools/ch_probe/experiments/sp_compare.py:79-82 (EVENT_WINDOW_MS = 100.0); sp_compare.py:84-86 (LANDING_WINDOW_MS = 150.0); uses at 389, 513, 554 and 560; hint text at 440; landing check at 501.
- Differ at: none shown between homes (one value in one file). The flag check at 554: exactly 100.0 ms off passes; 100.1 ms off fails; a flag that never clears fails at 540; no path activation fails at 551.
- Changes: The finder said the removed plan's Task S names this window for each use. The verifier says that is not true for line 554. The plan's line 148 gives 100 ms for the flag against the game's own end time. The plan's line 204 gives "within 50 ms" for the game's end against Hydra's deactivation ms. So the 100 ms at 554 (flag against Hydra's end) is not the plan's number for that question. The verifier found no record that the user approved 100 or 150 ms (it searched fix-decisions.md, the rulings and docs/sessions for the names and "100 ms"). The one unrelated 100 ms hit is D339 item 3 (fix-decisions.md:1960).
- Words: D319 Q7 side (b) at docs/audit/2026-10-03-fix-decisions.md:1840 was the side not chosen ("print the end difference as a FAIL line past a fixed number of ms"); side (a) names no number. D339 item 3 at docs/audit/2026-10-03-fix-decisions.md:1960 concerns another gap (between a Star Power end read and the first press it moves). The removed plan, git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md, lines 146, 148, 204 and 249, is a plan, not a user word. None of these is under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-010
- Source: F4-main-05 split 1, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: One 100 ms value is used for five questions: the phrase rise, the multiplier doubling, the end-time-ahead window, the flag clearing against Hydra's end, and the halving. Separately, the end-chord check compares by chord identity with no tolerance.
- Homes: tools/ch_probe/experiments/sp_compare.py:79-82 (EVENT_WINDOW_MS); uses at 389, 513, 554 and 560; tools/ch_probe/experiments/sp_compare.py:571-596 (_check_end_chord, by chord).
- Differ at: none shown. The two checks answer different questions (when the flag dropped, and which chord was last paid). The verifier does not call them two ends.
- Changes: none.
- Words: none for this split (see L-F4-009).
- Open: none.
- Engine pay home: no

### L-F4-011
- Source: F4-main-06, verifier V09
- Ref: main
- Kind: K3/K4 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The multiplier check accepts the game's value if it matches this chord's expected value or the expected value of the chord before or after it, allowing one chord of lag.
- Homes: tools/ch_probe/experiments/sp_compare.py:664-727 (_check_multipliers); 647-649 (_expected_multipliers); 696-700 (accepted union of chords i-1, i, i+1); 670-672 (docstring); 520 and 561 (_check_activation also multiplies by sp_multiplier()); src/core/timing.cpp:29 (shown_multiplier); src/core/timing.h:61-63; src/core/replay.cpp:189 (multiplier_shown stored per chord).
- Differ at: none shown on the tool's own table. The engine keeps one shown value per chord, multiplier_shown; the tool accepts both multiplier and multiplier_after, each times the factor, across three chords (see L-F4-012).
- Changes: The verifier adds that _check_activation also multiplies by sp_multiplier() at 520 and 561. That is the same value read through the header regex, so it is not a split. The tool's printed "expected" uses chord["multiplier"] (line 707), not multiplier_after.
- Words: none. The lag allowance comes from the removed plan's line 249 ("one-chord lag allowed"). That is a plan, not a user word.
- Open: the verifier says whether the neighbour-set union hides a real one-chord-off error cannot be settled by reading; it needs a real run with a one-chord-late game multiplier.
- Engine pay home: yes

### L-F4-012
- Source: F4-main-06 split 1, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: The tool accepts several candidate values per chord (multiplier and multiplier_after, each times the factor or not, from three neighbouring chords), while the engine gives one shown value per chord.
- Homes: tools/ch_probe/experiments/sp_compare.py:647-649 and 696-700; src/core/replay.cpp:189 (multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)).
- Differ at: a game value that equals this chord's multiplier times the factor passes in the tool; the engine's one shown value is shown_multiplier(multiplier_after, in_sp), so the tool accepts values the engine does not show.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F4-013
- Source: F4-main-07, verifier V09
- Ref: main
- Kind: K1 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The phrase-rise check works out from the game's own rows whether the meter was already full when a phrase was completed, while the engine keeps a meter record on the path that the score JSON does not carry.
- Homes: tools/ch_probe/experiments/sp_compare.py:374-430 (_check_phrase_rises); 449-472 (_full_meter_note; note text at 467-472); src/core/replay.h:322-328 (simulated meter not offered; read Activation::sp_meter and ::skips off the record instead); src/core/model.h:723 (Activation::meter_bars_at); src/core/model.cpp:733; src/core/model.h:914 (Path::bank_arrivals); src/core/model.cpp:589; src/core/model.h:673-675 (bank_rise_ticks omits a phrase hit at the cap); src/app/preview_view.cpp:126 and 517 (build_sp_meter_curve and sp_meter_bars_at); tools/ch_mcp/sp_tools.py:530-553 (ready_lines prints Hydra's sp_ready_ms beside the game's first-ready row, with no PASS or FAIL).
- Differ at: none shown between a tool table and an engine answer. At a phrase end with no rise, the tool gives a Note, not a verdict, when the meter was full from an earlier phrase's rise, and FAIL when the meter was full from a rise no phrase end took.
- Changes: The finder named Activation::sp_meter (model.h:679) as the meter on the record. The verifier says it is the count of bars an activation spends (bank_rise_ticks.size()), not the meter level at a moment. The engine's meter-level answers are Activation::meter_bars_at, Path::bank_arrivals and the app's sp_meter_bars_at curve, so the engine does answer the Hydra-side question, which the finder missed. The tool's own question is about the game's meter, which only the game's rows can answer. So the gap is a missing Hydra-side comparison, not a re-derivation of the same value.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F4-014
- Source: F4-main-07 split 1, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: Two phrase-end chords a few ms apart can take each other's meter rise, depending on the order the loop walks the chords.
- Homes: tools/ch_probe/experiments/sp_compare.py:374-430 (the loop gives each chord the first unused rise at or after its lo); sp_compare.py:91-93 (the same risk named for the reach).
- Differ at: none shown. By reading it can happen; no real case was found.
- Changes: none.
- Words: none.
- Open: needs two real phrase ends a few ms apart on a real run; the verifier did not find one.
- Engine pay home: no

### L-F4-015
- Source: F4-main-08, verifier V09
- Ref: main
- Kind: K3 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The activation check pairs the game's k-th activation with the path's k-th activation by position, so one extra or missing game activation shifts every later pair.
- Homes: tools/ch_probe/experiments/sp_compare.py:599-644 (_check_activations; path[k] with game[k] at 610-612 and 622); 615-620 (missing activation FAIL); 637-638 (landing FAIL); 515-518 (flag on at row 0); 538-543 (flag never clears); 585-588 (end chord FAIL); 546-548 (moved end is a Note); 730-744 (_slip_note).
- Differ at: none shown between homes. The table rows (fewer game activations, more game activations, an activation already on at the first watch row, a flag that never clears, a moved end) all recompute as the finder wrote.
- Changes: The finder said the _slip_note tells the reader to count the shifted FAILs as one cause. The verifier says "them" in that note means the missed notes, not the shifted activation FAILs. The note is also written only when parted_ms is set, so shifted pairs get no such note.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-016
- Source: F4-main-09, verifier V09
- Ref: main
- Kind: K2 (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The per-chord score step check is written, but no tool a user calls reaches it: only tests and the command line reach score_compare's compare_scores and report, while ch_compare and ch_sp_compare run the other checks.
- Homes: tools/ch_probe/experiments/score_compare.py:157-191 (compare_scores); 225-276 (report); score_compare.py:295 (main, the only caller of report); sp_compare.py:77 (imports load_press_log and stop_check only); tools/ch_mcp/game_tools.py:1096 (ch_compare, calls compare_scorestats); tools/ch_mcp/sp_tools.py:316 (ch_sp_compare, calls sp_compare.compare).
- Differ at: none shown in the candidate's own table; all seven rows recompute as the finder wrote.
- Changes: none. The verifier's extra points are in L-F4-017 and L-F4-018.
- Words: D319 Q6 at docs/audit/2026-10-03-fix-decisions.md:1839. The verifier says the words match the quote, cover the chord step, the keys-route forgiveness and a stop before the end as a failure, and do not say through which tool the pass is reached. Not under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-017
- Source: F4-main-09 split 1, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: The tool takes Hydra's points for a chord as the change in cum.total, while the engine's running total (cum_onscreen_total) withholds a solo's bonus until the solo's last chord, so the two steps can differ on a chord inside a solo.
- Homes: tools/ch_probe/experiments/score_compare.py:136-137 and 180 (cum.total steps); src/core/replay.h:208-210 (cum_onscreen_total comment); src/core/replay.cpp:203-217; src/core/scoring.cpp:152 and src/core/replay.cpp:195 (each solo chord carries its own points.solo).
- Differ at: a solo chord: the tool's step rises at each solo chord, while the engine's cum_onscreen_total rises only at the section's last chord. By reading.
- Changes: The verifier added this split; the finder did not have it. The verifier did not read test_score_compare.py; its one grep for "solo" in that file and in score_compare.py found nothing.
- Words: none.
- Open: needs a run on a chart that has a solo, to see whether the game's score step at a solo chord is withheld as the engine comment says.
- Engine pay home: yes

### L-F4-018
- Source: F4-main-09 split 2, verifier V09
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: One run's pass is split across two tools: the chord step is checked in score_compare.report, and notes_hit, sp_phrases_earned and score are checked in compare_scorestats.compare; no single call gives one pass for both.
- Homes: tools/ch_probe/experiments/score_compare.py:225-276 (report); tools/ch_mcp/compare_scorestats.py:135-171 (compare).
- Differ at: none shown. A run's chord-step half and its count half are judged in two places, with no combined pass.
- Changes: none.
- Words: D319 Q6 at docs/audit/2026-10-03-fix-decisions.md:1839, side (a): "a chord passes when the game's score step equals Hydra's points for it", with "a run passes only when every chord passes and the game's notes_hit, sp_phrases_earned and score equal Hydra's". Not under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-019
- Source: F4-main-10, verifier V09
- Ref: main
- Kind: K1 for the number (as the finder gave it; the verifier kept it)
- Verdict: holds with changes
- What: The sp_max check requires every row's full meter to equal 30 times the chart resolution, a game constant copied into the tool, and the caller supplies the resolution.
- Homes: tools/ch_probe/experiments/sp_compare.py:177-180 (GAME_FULL_METER_PER_RESOLUTION = 30, comment "SP-11 in docs/clone-hero/05-star-power.md"); sp_compare.py:234-236 (game_full_meter); sp_compare.py:475-488 (_check_sp_max); tools/ch_mcp/sp_tools.py:334-336 (refuses without a resolution); src/core/song.h:131 (Song::tick_resolution()); docs/clone-hero/05-star-power.md:113-123 (SP-11, "Proven in a live run").
- Differ at: none shown. No engine value equals the game's 30 times resolution; the verifier searched full meter, full_meter, kSpMeter, sp_max, SpMax, sp_bar_ticks, kMeasuresPerSpBar, sp_bars_to_measures and kCloneHeroSpCap. A wrong resolution from the caller makes the check pass or fail on the wrong number, and nothing cross-checks it with the chart.
- Changes: The engine does hold the chart's resolution (Song::tick_resolution(), song.h:131), and the score JSON does not carry it. So the resolution has an engine owner that the score JSON does not carry out. The number 30 stays none. The finder's "no file here holds" comment is true only of the files the tool can read.
- Words: none. SP-11 on docs/clone-hero/05-star-power.md is a Clone Hero fact page, not a user word or ruling.
- Open: none.
- Engine pay home: no

### L-F4-020
- Source: F4-main-11, verifier V10
- Ref: main
- Kind: K3 (as the finder gave it; the verifier kept it)
- Verdict: holds
- What: The run-end check passes only when the run's stop word is "done" and fails on any other word, so it judges the stop word the player's kit agent reports, not the game's own end.
- Homes: tools/ch_probe/experiments/score_compare.py:194-204 (stop_check); tools/ch_mcp/sp_tools.py:338-342 (stop taken from play_snapshot; a play still running is refused at 339-340); tools/ch_probe/experiments/sp_compare.py:775 (calls stop_check); tools/ch_probe/experiments/play_chart.py:677 (STOP_DONE = "done"), its docstring at 696.
- Differ at: none shown. All homes read the same word: play None gives FAIL (stop not given); play still running gives a refusal; "done" gives PASS; any other word gives FAIL with the message.
- Changes: The verifier notes the PASS text says "reached the song's end", while STOP_DONE's own docstring (play_chart.py:696) says "every chord pressed". The word is set when the kit agent reports done (play_chart.py:1245-1254), and it becomes "reply" when the agent reports a cause or a failed lift (1271-1272). The verifier says compare_scorestats' notes_hit check, against Hydra's gem count, is the separate check on the game's own notes.
- Words: D319 Q6 at docs/audit/2026-10-03-fix-decisions.md:1839, side (a): "a stop before the song's end a failure" (chosen "Source facts (Recommended)"). D329 at docs/audit/2026-10-03-fix-decisions.md:1886, chosen "Keep them (Recommended)": the verifier says it records that ch_sp_compare "prints a run-end FAIL line that ends with the run's stop message when the run stopped before the song's end". Neither says the word must come from the game rather than the player. Not under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-021
- Source: F4-wave2-01, verifier V10
- Ref: main
- Kind: K1 for the Hydra side (as the finder gave it); none for the game side
- Verdict: holds
- What: The ready line and the between line print Hydra's ready time beside the game's first-ready row, and neither gives a pass or fail, so sp_compare has no answer to whether the meter was ready when Hydra says it should be.
- Homes: tools/ch_mcp/sp_tools.py:46-55 (HALF_COL, game_ready); 524-527 (_first_ready); 530-553 (ready_lines); 371-402 (ch_sp_between); src/core/model.cpp:708-714 (sp_ready_tick reads kSpActivationBars); src/core/timing.h:59 (kSpActivationBars = 2); tools/replay_schedule.cpp:397 and 441-442 (writes sp_ready_tick and sp_ready_ms); tools/ch_probe/experiments/play_chart.py:383 (reads sp_ready_ms); docs/clone-hero/05-star-power.md:165-169 (SP-16).
- Differ at: none shown. The tool prints the game's half-meter row and Hydra's sp_ready_ms side by side and never compares them. A row at the earlier activation's chord ms could fall in both windows (both ends are inclusive, lines 546 and 552); the verifier did not find a real log with that row.
- Changes: The verifier adds that SP-16 says kSpActivationBars is at timing.h line 51, but at f70b623ac it is at line 59. That is page drift, not part of the candidate.
- Words: D323 item 1 at docs/audit/2026-10-03-fix-decisions.md:1864: option (a) is "the watch takes when the meter should reach the activation level from Hydra (kSpActivationBars, the path's sp_ready_ms) through hydra_replay, and whether it has from the game's own stored half +0x1B8 (SP-16)"; the user chose "Hydra + game (Recommended)". D328 at fix-decisions.md:1884: the printed ready line, "Keep it (Recommended)". Neither is under ## Confirmed in docs/agents/rulings/.
- Open: needs a real watch log with a row on exactly that ms; the verifier did not look for one.
- Engine pay home: yes

### L-F4-022
- Source: F4-wave2-02, verifier V10
- Ref: main
- Kind: K1 for the cap and floor values; K3 for the two tolerances (as the finder gave it)
- Verdict: holds with changes
- What: The window probe holds typed numbers for the game's window cap and floor, where the engine holds the formula that gives them.
- Homes: tools/ch_probe/constants.py:251-252 (WINDOW_CAP_MS = 171.4313, WINDOW_FLOOR_MS = 96.2932); 257-258 (CAP_FROM_GAP_MS, FLOOR_UP_TO_GAP_MS); 227-232 (EXPECT_NORMAL_BACK_S, EXPECT_NORMAL_FRONT_S); 234-236 (CONST_MATCH_TOLERANCE_MS); 260-263 (WINDOW_MATCH_TOLERANCE_MS); tools/ch_probe/experiments/watch_window.py:142-145 (_verdict), 177-196 (steps 1 and 2), 211-237 (window_verdict); src/core/note_window.h:34-35 (kWindowFrontMs, kWindowBackMs); src/core/note_window.h:39-42 (formula constants); src/core/note_window.cpp:11-25 (half_gap_ms, whole_window_ms); docs/clone-hero/03-timing.md:289 (TM-21 names whole_window_ms).
- Differ at: none shown. The engine's formula gives 171.4313075014281 at 170 ms and 96.29316724107123 at 75 ms (the verifier ran this sum), which the typed 171.4313 and 96.2932 shorten. The probe's 0.01 ms tolerance covers the gap.
- Changes: (1) window_verdict is called only from tools/ch_probe/tests/test_s2_window_constants.py (lines 129, 139, 149). The live run calls window_report (watch_window.py:321), which does not call it, so the "windows empty" ValueError row cannot be reached live. (2) No test ties WINDOW_CAP_MS or WINDOW_FLOOR_MS to whole_window_ms or the schedule's formula constants. They are tied to measured poll_windows.csv rows (test_s2_window_constants.py:73-79). CAP_FROM_GAP_MS and FLOOR_UP_TO_GAP_MS are tied to the schedule's constants (lines 84-97). (3) The live _verdict uses a strict < against 0.01, while window_verdict uses <= and >, both in one file.
- Words: none. The two tolerance comments (constants.py:234-236 and 260-263) say no rule or ruling names the numbers. The verifier did not re-search the session cards.
- Open: none.
- Engine pay home: no

### L-F4-023
- Source: F4-wave2-03, verifier V10
- Ref: main
- Kind: K6 (a record naming a caller the code does not have), with a K2 edge (as the finder gave it)
- Verdict: holds with changes
- What: D332 says pressed_input_hit stays for watch_window.py, but watch_window.py does not call it; its one live caller, sp_compare._points_landed_row, uses it to find which watch row the last chord's points landed on.
- Homes: tools/ch_probe/engine.py:46-50 (pressed_input_hit; "A rise is no verdict on a press"); tests/single_owner/rules/probe.json:271-296 (rule "Did the score rise between two reads?"); docs/audit/2026-10-03-fix-decisions.md:1898 (D332); tools/ch_probe/experiments/sp_compare.py:73 (import) and 661 (call in _points_landed_row); tools/ch_probe/tests/test_engine.py:134-140; tools/ch_probe/experiments/watch_window.py:303 (cur.score != last.score, a change test, not a rise count).
- Differ at: score_after equal to score_before gives False; a score drop gives False, so a drop reads as no hit; the first row of the run gives no landing row (sp_compare.py:657-658); a rise from an earlier chord's late credit is taken as this chord's landing (by reading only; no real log searched).
- Changes: D332 was accurate when it was written (2026-11-11). Commit 51b39ed69 (2026-11-21) removed watch_window.py's import and use of the function, and D332 was not updated. The verifier says the "one function, two meanings" point is not a split, because there is only one live caller.
- Words: D332 at docs/audit/2026-10-03-fix-decisions.md:1898: "`play_chords` no longer calls `engine.pressed_input_hit` (it stays for `watch_window.py`, which counts score rises with it)". It is a decision record, not under ## Confirmed in docs/agents/rulings/.
- Open: none.
- Engine pay home: no

### L-F4-024
- Source: F4-wave2-04, verifier V10
- Ref: main
- Kind: K2 (as the finder gave it; the verifier kept it)
- Verdict: holds
- What: The probe calls a lead of exactly zero "early", while the anchor line calls an aim of exactly zero "late", so the same zero-ms press reads two ways.
- Homes: tools/ch_probe/experiments/edge_probe.py:177 (probe_lines: 'early' if lead_ms >= 0 else 'late'); 201-202 (_lead_words); header line 23; tools/ch_mcp/game_tools.py:279-280 (anchor_lines: 'early' if aim < 0 else 'late'); tools/ch_probe/experiments/play_chart.py:202-206 (lead_ms = -aim_ms); src/core/squeeze_rating.h:154 (enum class Press { Early, Late }); src/core/note_window.h:104-116 (squeeze_presses, no "on time" value).
- Differ at: lead 0 with aim 0: the probe gives "0 ms early" and the anchor line gives "0.0 ms late". Lead +5 with aim -5 gives "5 ms early" and "5.0 ms early"; lead -5 with aim +5 gives "5 ms late" and "5.0 ms late".
- Changes: The verifier adds the float detail: an aim of -0.0 also reads "late" (since -0.0 < 0 is false), while a lead of -0.0 reads "early". The verifier adds that replay_schedule.cpp:685 writes only the signed anchor_aim_ms, so anchor_lines re-derives the word from the sign; the schedule carries no early or late word for an anchor.
- Words: none.
- Open: needs a real schedule with a timed anchor at aim exactly 0; the verifier did not look for one.
- Engine pay home: no

### L-F4-025
- Source: F4-wave2-04 split 1, verifier V10
- Ref: main
- Kind: not given (split)
- Verdict: holds
- What: Two places answer one question, which word names a press offset of zero ms, and they give different words.
- Homes: tools/ch_probe/experiments/edge_probe.py:177 and 201-202; tools/ch_mcp/game_tools.py:279-280.
- Differ at: an offset of exactly zero: "early" from the probe, "late" from the anchor line. The code's comments give no reason for the difference.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-026
- Source: F4-wave2-05, verifier V10
- Ref: main
- Kind: K3 for the tolerance only (as the finder gave it; kept)
- Verdict: holds
- What: The edge probe holds one rounding tolerance and refuses to time a press that another rule timed; it has no pass line and judges nothing.
- Homes: tools/ch_probe/experiments/edge_probe.py:38-41 (_SAME_MS = 1e-6); 125-129 and 169-172 (refusal for presses with timed_from_end, _timed_by_another_rule); 182-198 (probe_row_lines); 156-166 (_moved sets band and window ends to None); tools/replay_schedule.cpp:1071 (carries timed_from_end); read at tools/ch_probe/experiments/play_chart.py:362.
- Differ at: none shown. The probe has no pass line or band of its own.
- Changes: none. The verifier adds, not as a correction, that _SAME_MS serves both the "wrong" and the "changed" check in probe_chords, and that _moved ties a probe press to the kit agent's pick (F5-main-02).
- Words: D319 Q6 at docs/audit/2026-10-03-fix-decisions.md:1839, which the probe's docstring cites as "(D319 item 1)"; the verifier found the citation accurate. Not under ## Confirmed in docs/agents/rulings/.
- Open: whether a probe press may be judged depends on play_chart.play_chords (F2's home), which neither the finder nor the verifier read.
- Engine pay home: no

### L-F4-027
- Source: F4-main side note 1, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The command-line main of compare_scorestats does not catch a bad player index's ValueError, and its rule for building run settings (checksum, speed and no-fail all given) differs from ch_compare's rule (all four settings or none).
- Homes: tools/ch_mcp/compare_scorestats.py:189-206 (main, no try around compare; run built only under the three-way test, line 202 per the finder); tools/ch_mcp/game_tools.py:1108-1111 (ch_compare's missing-settings refusal, per the finder).
- Differ at: three of the four settings given: the two entry points differ on this.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-028
- Source: F4-main side note 2, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: ch_compare prints a final pass or fail line only when the compare runs; on OSError, ValueError, KeyError or TypeError it prints "compare failed" with no verdict, so a reader scanning for "fail" sees only "compare failed".
- Homes: tools/ch_mcp/game_tools.py:1096-1123 (ch_compare; verdict append at 1122; exception branch at 1119-1121).
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-029
- Source: F4-main side note 3, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: sp_compare reads kStarPowerMultiplier out of src/core/timing.h with a regex, and the engine's shown_multiplier applies the same factor; the header read raises if the line moves, so this is a second path to one value, not a copy of the number.
- Homes: tools/ch_probe/experiments/sp_compare.py:152-175 (header_int and the cached sp_multiplier, which reads src/core/timing.h); src/core/timing.cpp:29 (shown_multiplier).
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-030
- Source: F4-main side note 4, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: _points_landed_row uses pressed_input_hit ("the score rose") for the song's last chord, although D332 says a press is no longer called a hit on a score rise and that the function stays for watch_window.py.
- Homes: tools/ch_probe/experiments/sp_compare.py:661 (the call); sp_compare.py:73 (import from tools.ch_probe.engine); docs/audit/2026-10-03-fix-decisions.md:1898 (D332).
- Differ at: none shown.
- Changes: none.
- Words: D332 at docs/audit/2026-10-03-fix-decisions.md:1898; the verifier confirms the text "stays for watch_window.py" is there. It is not under ## Confirmed in docs/agents/rulings/.
- Open: what pressed_input_hit decides beyond its name is open; neither the finder nor the verifier asked.
- Engine pay home: no

### L-F4-031
- Source: F4-main side note 5, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: _check_phrase_rises indexes the schedule's reach by chord index with no check, so a phrase-end chord missing from the schedule raises KeyError, which ch_sp_compare reports as "compare failed: KeyError".
- Homes: tools/ch_probe/experiments/sp_compare.py:387 (presses = reach[chord["index"]]); tools/ch_mcp/sp_tools.py:367 (the except block that prints "compare failed").
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-032
- Source: F4-main side note 6, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: sp_compare.compare raises ValueError when no chart resolution is given, and sp_compare's main makes --resolution required.
- Homes: tools/ch_probe/experiments/sp_compare.py:756-760 (the ValueError "no chart resolution given"); main's --resolution flag, required (about 815-819).
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-033
- Source: F4-wave2 side note 1, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: Two watch-window tools count hits within EXPECT_NORMAL_BACK_MS (85 ms) and print a count line with no verdict, which is a second typed copy of kWindowBackMs.
- Homes: tools/ch_mcp/frida_tools.py:601-616 (count line at 614-616; the verifier gives the bare file name, and the finder's path is tools/ch_mcp/frida_tools.py); tools/ch_mcp/trace_hits.py:265-267; the tests test_frida_tools.py:1088-1099 and test_trace_hits.py:176-185 pin the same name.
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-034
- Source: F4-wave2 side note 2, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The Star Power watch's row-gap threshold GAP_MS = 50 is also used by the machine recorder's stall count; the plan recommended 50 for the gap line, and the user's bulk yes is on a different question.
- Homes: tools/ch_mcp/sp_tools.py:57-62 (GAP_MS = 50); machine_report.py:33 and 286-288 (imports the number and applies it to recorder samples; the verifier gives only the bare file name).
- Differ at: none shown.
- Changes: The verifier settles the finder's open part. docs/superpowers/plans/2026-11-07-ch-run-timing.md Question 7 recommends GAP_MS 50 (the other side is 30 ms). Line 210 of that plan records the user's answer to "Take all eleven recommendations and start the build?" as "yes all. stop and create a handoff". The verifier says the 50 has the user's bulk yes on that question, but the user's words do not name 50 on their own. The plan says the number was reused on purpose "so the two are comparable".
- Words: docs/superpowers/plans/2026-11-07-ch-run-timing.md line 210: the user's answer "yes all. stop and create a handoff" to "Take all eleven recommendations and start the build?". It is a plan file, not under ## Confirmed in docs/agents/rulings/. It covers the bulk yes, and it does not name 50. Question 7 in the same plan is the plan's own recommendation, not a user word.
- Open: none.
- Engine pay home: no

### L-F4-035
- Source: F4-wave2 side note 3, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: _gap_line says "song length not known: every row counted" when the song's end is unknown.
- Homes: tools/ch_mcp/sp_tools.py:508-521 (_gap_line); the text is at 519-520.
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-036
- Source: F4-wave2 side note 4, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: watch_window prints "Marker notes (100 ms gaps)" as a fixed text string, and no code checks it against the marker gap in probe_songs.
- Homes: tools/ch_probe/experiments/watch_window.py:175 (a literal string); probe_songs.py:77 (MARKER_GAP_MS = 100; the verifier gives only the bare file name).
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-037
- Source: F4-wave2 side note 5, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds with changes
- What: The live watch run reads the game's window sizes and prints them; the only comparison to the typed 85 ms is in window_verdict, which has no caller outside tests, so the live guard is process.check_normal_constants with a 0.5 ms tolerance.
- Homes: tools/ch_probe/experiments/watch_window.py:301 (each Sample built from model.snapshot()'s window_ms, snapshot at 285); 271-272 (back_window() and front_window(), printed); 220 (window_verdict's compare to 85); tools/ch_probe/process.py:92-114 (check_normal_constants); process.py:227 (its call).
- Differ at: none shown.
- Changes: The verifier says the finder's claim holds with one change: the comparison to 85 is in window_verdict, which the live run does not reach. The live guard is process.check_normal_constants.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F4-038
- Source: F4-wave2 side note 6, verifier V10
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The timing page's TM-23 says "Hydra: no owner in src/" for the game's stored window fields, which is true; the whole-window values it describes are what whole_window_ms computes, and TM-21 names that function.
- Homes: docs/clone-hero/03-timing.md:309 (TM-23); docs/clone-hero/03-timing.md:289 (TM-21 names whole_window_ms).
- Differ at: none shown.
- Changes: none.
- Words: none. TM-23's ruling line points to "questions page Q-32", which the verifier did not check.
- Open: whether a reader is meant to see both lines together cannot be settled from the code (the verifier says so).
- Engine pay home: no
