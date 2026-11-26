52 rows, covering 15 candidate ids (F3-main-01 to 04, F3-branch-01 to 07, F3-wave2-01 to 04). Of the rows, 15 are candidate rows, 25 are split rows and 12 are side-note rows.

### L-F3-001
- Source: F3-main-01, verifier V06
- Ref: main
- Kind: K2 (finder; the verifier did not change it)
- Verdict: holds with changes
- What: Two places disagree on what number an activation carries: the schedule file and several tool lines count from 0, while the screen and other tool lines count from 1.
- Homes: Screen, from 1: src/app/preview_view.cpp:803 (`i + 1`); src/pathbuilder/pb_text.cpp:84 (`i + 1`); src/ui/paths_tab.cpp:309 (`a.number`; src/app/path_view.h:165 says "1-based"). Schedule file, from 0: tools/replay_schedule.cpp:485-488 (`one["index"] = a`), :477 ("place in path order"), :537, :754 (`{"activation", a}`), squeeze `{"index", k}` at :422. Player, from 0: tools/ch_probe/experiments/play_chart.py:382 (`Activation(act["index"], ...)`), :323 and :325. tools/ch_mcp/sp_tools.py:543 and :551 print act.index (from 0); :568 prints act.number (from 1); tools/ch_probe/experiments/sp_compare.py:265 ("1-based"), :301 (`len(found) + 1`), :616 (`k + 1`). replay.cpp:881 and its help text :132 (`--index N`, a path number from 0); replay.cpp:479 (the chord's `index`, from 0).
- Differ at: The first activation of a path: 1 on the screen (preview_view.cpp:803, pb_text.cpp:84, paths_tab.cpp:309) and at sp_tools.py:568; 0 in the schedule file (replay_schedule.cpp:488), at play_chart.py:323 and :325, and at sp_tools.py:543 and :551.
- Changes: The verifier corrected the refusal-text lines. replay_schedule.cpp:409 is right, but :753 (a steady_spans call) and :835 (a function signature) are not; the lines that print "the activation at <tick>'s squeeze <k>" are :594 and :681. The verifier also corrected the pairing in split A (see its row).
- Words: none. The verifier searched docs/agents/rulings/ for a line on how activations are numbered and found none. It notes the memory note "Activation numbers: screen, not file" is a session note, not the user's ruling.
- Open: none that a run settles.
- Engine pay home: no

### L-F3-002
- Source: F3-main-01 split A, verifier V06
- Ref: main
- Kind: K2 (same as parent; no kind given for this split)
- Verdict: holds with changes
- What: One reply from ch_sp_compare mixes two bases: the game's activations counted from 1, and the schedule's activations counted from 0.
- Homes: tools/ch_mcp/sp_tools.py:369 (ready_lines, the 0-based lines, is called only here, inside ch_sp_compare); sp_compare.py:516-563 (report.text(), which prints the game's activations as "activation n", from 1); sp_tools.py:543 and :551 ("ready for activation {act.index}", from 0).
- Differ at: The same reply can hold "activation n" from the game's list and "ready for activation n" from the schedule. The same number need not name the same activation, because the game counts the order it made them and the schedule counts path order.
- Changes: The verifier corrected the pairing the finder wrote. The finder's :289-292 and :332 pairing is wrong. ready_lines is called only at :369, inside ch_sp_compare. _activation_line (from 1) is called at :292 in ch_sp_watch_status and at :387 in ch_sp_between, which are other tools; :332 is inside ch_sp_compare's docstring. The verifier calls this a stronger split than the finder wrote.
- Words: none.
- Open: none that a run settles.
- Engine pay home: no

### L-F3-003
- Source: F3-main-01 split B, verifier V06
- Ref: main
- Kind: K2 (same as parent; no kind given for this split)
- Verdict: holds with changes
- What: The schedule file and the player's messages count an activation from 0, while the screen counts the same activation from 1.
- Homes: Schedule file: tools/replay_schedule.cpp:485-488. Player messages: tools/ch_probe/experiments/play_chart.py:323 and :325. Screen: src/app/preview_view.cpp:803, src/pathbuilder/pb_text.cpp:84, src/ui/paths_tab.cpp:309.
- Differ at: The first activation of a path: 0 in the schedule file and the player's messages, 1 on the screen.
- Changes: none.
- Words: none.
- Open: none that a run settles.
- Engine pay home: no

### L-F3-004
- Source: F3-main-01 split C, verifier V06
- Ref: main
- Kind: K2 (same as parent; no kind given for this split)
- Verdict: holds with changes
- What: The compare tool's "path activation" line counts from 1, and the player's line for the same path activation counts from 0.
- Homes: sp_compare.py:616 ("path activation {k + 1}"); play_chart.py:325 ("activation {act['index']}").
- Differ at: The same path activation: 1 at sp_compare.py:616, 0 at play_chart.py:325.
- Changes: none.
- Words: none.
- Open: none that a run settles.
- Engine pay home: no

### L-F3-005
- Source: F3-main-01 split D, verifier V06
- Ref: main
- Kind: K2 (same as parent; no kind given for this split)
- Verdict: holds with changes
- What: On one command line, `--index N` picks a path counted from 0, beside activation numbers that the same tools count from 0 or 1.
- Homes: replay.cpp:132 (help text: `--index N` picks a path, from 0); replay.cpp:881.
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none that a run settles.
- Engine pay home: no

### L-F3-006
- Source: F3-main-02, verifier V07
- Ref: main
- Kind: K1, with K5-like edge (finder's header; the finder's body says K1/K2; the verifier did not change the kind)
- Verdict: holds with changes
- What: The compare tool redoes the Star Power doubling of a chord's multiplier, while the engine already stores that shown multiplier per chord and the score file the tool reads leaves it out.
- Homes: Engine: src/core/replay.h:200-203 (comment), src/core/replay.cpp:189 (`row.multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)`), src/core/timing.cpp:29-30, src/core/timing.h:56 and :62-63, src/app/preview_view.cpp:250, src/app/preview_view.h:231. Tool: tools/ch_probe/experiments/sp_compare.py `header_int` :152, `sp_multiplier()` :170-175, `_expected_multipliers` :647-649, loop :697-699, `want` :707, `base * sp_multiplier()` at :520, :528, :561. Score file: tools/replay.cpp:478-495 writes multiplier, multiplier_after and in_sp per chord, and not multiplier_shown.
- Differ at: A chord in Star Power with combo multiplier m before the hit and m' after. The engine's multiplier_shown is 2m'. The tool accepts {2m, 2m'} for that chord, plus the same pair for the chord before it and the chord after it. Where they agree: the tool's multiplier_after * factor is exactly the engine's multiplier_shown formula.
- Changes: The verifier corrected the table. The first-chord and last-chord rows are wrong as the accepted set: the check at :696-699 unions chords i-1, i and i+1 (skipping any out of range), so the "chord not in SP" row is right for the per-chord function only. The verifier narrowed the finder's split B: :520, :528 and :561 check the game's own reading at the activation start and end, a different question. Only :649 and :707 copy the engine's per-chord rule. Carry out (the verifier's mark): the engine works out multiplier_shown and keeps it in ReplayChord, and the score file the tool reads leaves it out, so no tool reads it.
- Words: none. The verifier quotes two code comments only (replay.h:200-203 and sp_compare.py:664-673). D319 was not checked here.
- Open: needs a live Clone Hero run: whether the game's disc really reads multiplier_after * 2 on a chord hit just after SP ends (the engine's own comment says that is not claimed).
- Engine pay home: yes

### L-F3-007
- Source: F3-main-02 split 1, verifier V07
- Ref: main
- Kind: K1, with K5-like edge (same as parent)
- Verdict: holds with changes
- What: The Star Power doubling is applied twice, once in C++ and once in Python, for the same question: what a chord's shown multiplier is.
- Homes: timing.cpp:30 (C++, kStarPowerMultiplier applied); sp_compare.py:649 and :707 (Python copy).
- Differ at: none shown; the two agree (the tool's multiplier_after * factor is the engine's formula).
- Changes: The verifier narrowed the finder's split B to :649 and :707 only. :520, :528 and :561 are a different question and are not part of this split.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-008
- Source: F3-main-02 split 2, verifier V07
- Ref: main
- Kind: K1, with K5-like edge (same as parent)
- Verdict: holds with changes
- What: The engine keeps one shown multiplier per chord, while the tool accepts a set of up to six values per chord.
- Homes: src/core/replay.h:200-203 (one value per chord, `multiplier_shown`); sp_compare.py:696-699 (the accepted set).
- Differ at: A chord with multiplier m before and m' after, in Star Power: the engine says 2m'; the tool accepts 2m and 2m' for that chord, and the same pair for each neighbour. Duplicates collapse in the set.
- Changes: none; the verifier confirmed the split and the duplicate collapse.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-009
- Source: F3-main-03, verifier V07
- Ref: main
- Kind: K1, shared with F1 and F2 (finder; the verifier ran a K5 check and a K2 check and did not change the kind)
- Verdict: holds with changes
- What: Several places each state where the Star Power end is for a chord's pay, and they agree on the edge today: the engine, the C++ schedule bands, the Python player, the TypeScript picker and the compare tool.
- Homes: Engine: src/core/backend_value.h `paid_by_sp_walk` (`offset_ms <= 0.0`), `after_sp_end` (`chord_tick > end_tick`), `counted_without_squeeze` (`paid_by_sp_walk(offset) || offset < leeway`), `paid_by_sp` (`backend_row_value(...) > 0`); the replay asks it per window at src/core/replay.cpp:171-181 and stores paid_by and in_sp. C++ schedule: tools/replay_schedule.cpp:132-139 (end_band, late_gem_band), :996, and the older rule at :1002-1022 (test `c.ms <= moved_end` at :1015). Python: tools/ch_probe/experiments/play_chart.py:591-607 (moved_band), :395-397 (end_band), :576-588 (_ending_at). TypeScript: tools/ch_mcp/agent/press_schedule.ts:56-57 and :299-304. Compare tool: sp_compare.py:571-596 (_check_end_chord), tick bound at :579, game side at :590.
- Differ at: None shown at the end edge. The verifier's table: at -1 and 0 every home agrees (paid, inside, counted). At +1 ms the engine's paid_by_sp_walk says not paid, but the replay's stored in_sp (which includes the 3 ms leeway) says paid when the chord has SP points, while the bands and the compare tool say outside and not counted. The verifier calls this the leeway question (is a backend row counted), not a second end. At +3 ms exactly every home says not paid.
- Changes: The verifier corrected the table. The +1 ms row is wrong for the engine's stored answer: the replay's in_sp pays +1 ms when the chord has SP points. The verifier also fixed a wording: in replay_schedule.cpp, from_strict is the front edge's flag and the end (to_ms) is always inclusive; late_gem_band is the band whose front edge is the end, with from_strict true.
- Words: docs/agents/rulings/code-and-engine.md line 12, under ## Confirmed (the ledger writer checked the heading: ## Confirmed at line 7, ## Unconfirmed at line 61). Dated 2026-10-29 in the verifier's report, session 61cee421. The verifier's words for what it covers: one end point everywhere, and the 3 ms leeway is only the counted/uncounted test of a backend row. It says nothing about activation numbering, the multiplier check, same-pad order or overage. Also checked: docs/clone-hero/05-star-power.md line 311 (SP-29, a Clone Hero page fact, not a ruling), which the verifier says supports "equal to the end is inside". Also checked: D319 item 2, quoted in the compare tool's comment at sp_compare.py:573-576, which the verifier says holds.
- Open: a Clone Hero fact needing a live run: whether the game uses the first press or the judge time (the verifier's words).
- Engine pay home: yes

### L-F3-010
- Source: F3-main-03 split 1, verifier V07
- Ref: main
- Kind: K1, shared with F1 and F2 (same as parent)
- Verdict: holds with changes
- What: The engine's end functions and the schedule's band edges each write the end edge for themselves; the schedule never calls the engine's end functions.
- Homes: src/core/backend_value.h (paid_by_sp_walk, after_sp_end); tools/replay_schedule.cpp:132-139 (end_band, late_gem_band). The verifier searched tools/replay_schedule.cpp, its .h and tools/replay.cpp at main and at the branch: no call to these functions.
- Differ at: None shown. The verifier found no input where these differ at -1, 0, +1 (outside the leeway) or +3.
- Changes: The verifier's words: "same edge, stated separately, none a different answer today". This split has no separate verdict; its verdict is the parent's.
- Words: none for this split; the ruling check is on the candidate row.
- Open: none.
- Engine pay home: yes

### L-F3-011
- Source: F3-main-03 split 2, verifier V07
- Ref: main
- Kind: K1, shared with F1 and F2 (same as parent)
- Verdict: holds with changes
- What: The Python player rebuilds its moved bands with the same edge rules again.
- Homes: tools/ch_probe/experiments/play_chart.py:591-607 (moved_band), :395-397 (end_band), :576-588 (_ending_at).
- Differ at: None shown.
- Changes: none beyond the parent's; this split has no separate verdict.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-012
- Source: F3-main-03 split 3, verifier V07
- Ref: main
- Kind: K1, shared with F1 and F2 (same as parent)
- Verdict: holds with changes
- What: The TypeScript press picker states the same edge a fourth time.
- Homes: tools/ch_mcp/agent/press_schedule.ts:56-57 ("to_ms is inside, from_ms is inside unless from_strict") and :299-304 (beforeBand, inBand).
- Differ at: None shown.
- Changes: none beyond the parent's; this split has no separate verdict.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-013
- Source: F3-main-03 split 4, verifier V07
- Ref: main
- Kind: K1, shared with F1 and F2 (same as parent)
- Verdict: holds with changes
- What: The compare tool's game side decides "inside" by the game's first press time (earliest_ms), not by the judge time.
- Homes: sp_compare.py:590 (`reach[...].earliest_ms <= end_ms`); sp_compare.py:579 (tick bound); sp_compare.py:573-576 (the comment that quotes D319 item 2).
- Differ at: None shown.
- Changes: none beyond the parent's; this split has no separate verdict. The parent's open question covers which time the game uses.
- Words: none for this split; the D319 quote is on the candidate row.
- Open: none beyond the candidate row's open question.
- Engine pay home: no

### L-F3-014
- Source: F3-main-04, verifier V07
- Ref: main
- Kind: K1-ish (finder)
- Verdict: holds
- What: The schedule refuses a squeezed-out chord when its late gem would pay at a lower multiplier than a gem pressed inside Star Power, and it takes those multipliers from the engine.
- Homes: tools/replay_schedule.cpp:264-282 (press_groups; comment at :260-263); :284-312 (squeeze_out_inside_groups; refusal text :305-308; `highest > lowest_late` at :304); the call at :913-938 with sqout_late_notes at :917-918 (engine owner src/core/scoring.cpp:34 and src/core/scoring.h:71); ReplayNote::multiplier in replay.h.
- Differ at: None shown. The verifier recomputed the table against :296-311 and every row holds: a late gem at x1 with an inside gem at x2 is refused; a late gem whose multiplier equals the inside highest is not refused.
- Changes: The verifier answered the finder's open point. play_chart.py at main has neither _order_groups nor _squeeze_out_inside_groups (the whole file was searched), so the pay-order rule has one code home on main, press_groups. The verifier also searched src/core, src/app, src/ui and tools: no function answers "in what order must a chord's gems be pressed so each pays at its right multiplier"; the only hits are comments in replay_schedule.cpp and its .h.
- Words: The comment at replay_schedule.cpp:284-291 quotes "Only where it matters" as the user's words and points at docs/superpowers/plans/2026-11-07-player-limits.md, design point 5. The verifier did not open that plan, so it could not say whether the quote is there.
- Open: none that needs a run. The plan quote is left unchecked by the verifier.
- Engine pay home: yes

### L-F3-015
- Source: F3-branch-01, verifier V07
- Ref: branch
- Kind: K5, with a K1 part (finder)
- Verdict: holds with changes
- What: The branch's moved-press test writes its own "at or before the Star Power end" check beside the engine's, and both use the same edge today.
- Homes: Engine: src/core/backend_value.h `paid_by_sp_walk` (`offset_ms <= 0.0`) and `after_sp_end` (`chord_tick > end_tick`); src/core/model.h `offset_from_sp_end(note_ms, sp_end_ms)` ("negative before it, positive after"); src/core/replay.cpp:171-181. Branch: tools/replay_schedule.cpp:504 (`judge_ms > span.start_ms && judge_ms <= span.end_ms`); header comment at replay_schedule.h:366-368.
- Differ at: A judge time 0 to 3 ms after the end. The engine's paid_by_sp_walk is false, but the replay's stored paid_by and in_sp are true when the chord has SP points (the leeway), and judged_inside is false. The verifier calls this the leeway question, not a second end.
- Changes: The verifier corrected an overstatement. The engine functions can be fed the moved time: offset_from_sp_end takes two times and returns their difference, so the end half of judged_inside is core::paid_by_sp_walk(core::offset_from_sp_end(judge_ms, end_ms)) with no new offset logic. The branch calls neither. The verifier added split 2 (which end).
- Words: The verifier applied the 2026-10-29 ruling (docs/agents/rulings/code-and-engine.md line 12, under ## Confirmed) without quoting it. It covers the leeway as the counted/uncounted test, not a second end. Also: docs/clone-hero/05-star-power.md line 311 (SP-29, a Clone Hero page fact) supports "equal to the end is inside". Commit 4715f1de8 (joined by f9ba40d27) added judged_inside; its message records no user approval of the rule; its Session trailer is aa0ce9ac.
- Open: needs a live frame-exact run: whether the game really pays inside at a frame clock equal to the end (SP-29 says "Proven in the game's code").
- Engine pay home: yes

### L-F3-016
- Source: F3-branch-01 split 1, verifier V07
- Ref: branch
- Kind: K5, with a K1 part (same as parent)
- Verdict: holds with changes
- What: The engine's walk test and the branch's judged_inside both test "at or before the end", written twice, with the same edge today.
- Homes: src/core/backend_value.h paid_by_sp_walk (`offset_ms <= 0.0`); tools/replay_schedule.cpp:504 (`judge_ms <= span.end_ms`).
- Differ at: None shown at the edge. The two differ only in the 0 to 3 ms leeway case covered on the candidate row.
- Changes: none beyond the parent's.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-017
- Source: F3-branch-01 split 2, verifier V07
- Ref: branch
- Kind: K5, with a K1 part (same as parent)
- Verdict: holds with changes
- What: The branch's span ends at the deactivation node, while the engine's window end, which the branch's ends_sp uses, can be a different node for an activation that squeezes out.
- Homes: tools/replay_schedule.cpp:1243-1249 (span end `ms_of(*d) + final_shift[a]`, with d = deact_tick()); model.cpp (Activation::window_end_tick; its comment in model.h says the squeezed-out chord when core::after_sp_end says it is not after deact_tick(), otherwise deact_tick()); replay_schedule.cpp:493 (ends_sp uses window_end_tick()).
- Differ at: For an activation that squeezes out, deact_tick() and window_end_tick() differ when the squeezed-out chord is at or before deact_tick(). The verifier found no chord where this changes the overage output, by reading.
- Changes: The verifier added this split; the finder did not write it. The verifier says whether the ruling reads on it is the main session's call. Not run.
- Words: none checked for this split beyond the ruling on the candidate row.
- Open: none.
- Engine pay home: yes

### L-F3-018
- Source: F3-branch-02, verifier V07
- Ref: branch
- Kind: K1 and K2 on the squeezed-out chord (finder)
- Verdict: holds with changes
- What: The branch's pay_changes prices a moved chord by adding its notes' sp_points, while the engine prices it with backend_row_value. They agree for an ordinary chord. They differ for a squeezed-out chord, which by reading does not reach pay_changes today.
- Homes: Engine: src/core/backend_value.h `backend_row_value` ("The SP score this row adds on this path..."), `paid_by_sp`; src/core/scoring.cpp (chord sp is the sum of each note's sp: `out.sp += sp`); src/core/scoring.h `ChordScoreRow::sp` and `sqout_sp`; src/core/replay.cpp:142 (`note.sp_points = own.sp`). Branch: tools/replay_schedule.cpp:506-520 (sums note.sp_points at :509; writes value or -value at :517); header replay_schedule.h:381-388.
- Differ at: A squeezed-out chord with sqout_sp_points equal to 0: the engine pays 0, and the branch's into_sp reports the full sum. A squeezed-out chord with sqout_sp_points above 0, moved out: the branch writes -value (the full sum), while the engine would lose only sqout_sp_points.
- Changes: The verifier corrected a table row. For a squeezed-out chord with sqout_sp_points equal to 0, the finder's "exact at 0" is backwards. The overstatement is value minus sqout_sp_points, which is the whole sum at 0. The verifier confirmed by reading that early_move_refusal (replay_schedule.cpp:486-502) refuses squeeze presses, so a squeezed-out chord does not reach pay_changes. No run proves or contradicts it.
- Words: none quoted from the user.
- Open: needs a live run for the After-chord claim that the branch's into_sp full sum agrees with what the game pays if judged inside. Also: needs a run with a mis-hit ghost or accent (ReplayNote says a mis-hit dynamic note pays sp_points minus the dynamics bonus; pay_changes ignores that).
- Engine pay home: yes

### L-F3-019
- Source: F3-branch-02 split 1, verifier V07
- Ref: branch
- Kind: K1 and K2 on the squeezed-out chord (same as parent)
- Verdict: holds with changes
- What: The price of a moved chord is backend_row_value on the engine side and the sum of the notes' sp_points on the branch side. They agree for ordinary chords.
- Homes: src/core/backend_value.h (backend_row_value); tools/replay_schedule.cpp:506-520 (the sum of sp_points).
- Differ at: A squeezed-out chord: the engine's price is sqout_sp_points, the branch's is the full sum. The verifier says the branch cannot reach that case today.
- Changes: none beyond the parent's.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-020
- Source: F3-branch-02 split 2, verifier V07
- Ref: branch
- Kind: K1 and K2 on the squeezed-out chord (same as parent)
- Verdict: holds with changes
- What: The branch's docs say the file's points value is the engine's price, but the branch code does not call the engine's pricing function.
- Homes: docs/development.md:549-555 (says points is "the chord's Star Power value as the engine prices it"); tools/replay_schedule.cpp:506-520 (no call to backend_row_value; the verifier searched replay_schedule.cpp, its .h and replay.cpp).
- Differ at: None shown.
- Changes: none beyond the parent's.
- Words: none. The commit 4715f1de8 message says "the engine's points"; the verifier cites it as a claim about the code, not a ruling.
- Open: none.
- Engine pay home: no

### L-F3-021
- Source: F3-branch-03, verifier V07
- Ref: branch
- Kind: K2 candidate (finder)
- Verdict: holds
- What: The branch's pay_changes compares a moved chord's planned side with the side Hydra's path paid it on, and the start edge of an activation uses a strict test by judged time.
- Homes: tools/replay_schedule.cpp:511-517 (pay_changes); :1241-1250 (spans; start is the activation chord's judged time if it has a press, else its chart time, at :1246-1248); src/core/replay.cpp:150-151 (the window opens by tick, `row.tick >= wins[next_win].act_tick`); src/core/replay.cpp:171-181 (paid_by).
- Differ at: A chord judged exactly at the activation's start time: outside on the branch, because the start test is strict. The engine opens its window at the activation chord's tick, inclusive. Only a chord judged exactly at start_ms is affected.
- Changes: The verifier clarified one citation. replay.cpp does not mention frontend_sp_points at all. The activation chord is paid in the replay because the window opens at its tick (replay.cpp:150) and its offset is not above 0. The graph.cpp:390-394 and model.h:633 lines exist.
- Words: none. The verifier quotes only the branch's header comment, word for word.
- Open: none.
- Engine pay home: yes

### L-F3-022
- Source: F3-branch-03 split 1, verifier V07
- Ref: branch
- Kind: K2 candidate (same as parent)
- Verdict: holds
- What: At the start edge, the engine opens an activation's window by tick (inclusive), while the branch's judged-time test puts a chord judged exactly at the start outside.
- Homes: src/core/replay.cpp:150 (window opens by tick); tools/replay_schedule.cpp:504 (judged_inside, strict `>` on the start).
- Differ at: A chord judged exactly at start_ms: outside on the branch, decided by tick order in the engine.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-023
- Source: F3-branch-03 split 2, verifier V07
- Ref: branch
- Kind: K2 candidate (same as parent)
- Verdict: holds
- What: The span's end is the deactivation tick plus the anchor lead's shift, while the stored paid_by uses the deactivation tick alone, so the planned side and the paid side can disagree by design.
- Homes: tools/replay_schedule.cpp:1249 (span end `ms_of(*d) + final_shift[a]`); src/core/replay.cpp:171-181 (paid_by, from the stored deactivation tick).
- Differ at: The verifier gives no separate input; it points to the finder's table rows for a chord that the planned side and the paid side place differently.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-024
- Source: F3-branch-03 split 3, verifier V07
- Ref: branch
- Kind: K2 candidate (same as parent)
- Verdict: holds
- What: The same which-end difference as F3-branch-01 split 2: the branch's span uses the deactivation node, and the engine's window end can be a different node.
- Homes: tools/replay_schedule.cpp:1243-1249 (deactivation node); model.cpp (Activation::window_end_tick), as in F3-branch-01 split 2.
- Differ at: Where the squeezed-out chord is at or before deact_tick(), as in F3-branch-01 split 2.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-025
- Source: F3-branch-04, verifier V07
- Ref: branch
- Kind: K4/K5, no owner (finder)
- Verdict: holds
- What: The branch's overage rows number an activation from 0 in path order, while the screen numbers the same activation from 1.
- Homes: Branch: tools/replay_schedule.cpp:647 (`one["index"] = a`), :649 (`act_number[...] = a`), :696 (paid_by[].activation), :913 (reads[].activation = a), :1249 (SpSpan{a, ...}), :1540 ({"activation", pc.activation}). Screen: src/app/path_view.h ("int number = 0; // 1-based; the row's ##act<number> id"); src/app/path_view.cpp (av.number = view.acts.size() + 1); src/app/preview_view.cpp ("Next: activation " + i + 1). Tool: tools/ch_mcp/sp_tools.py:543 and :551 (index, from the file); :568 (number, from sp_compare, 1-based; sp_compare.py:265 comment "1-based, in the order the game made them").
- Differ at: The first activation: 0 in the file and in the overage rows; "Activation 1" on the screen; "activation 1 of N" in the preview.
- Changes: none to the verdict. The verifier says the branch's diff does not touch tools/ch_mcp, src/app or src/ui. Split 2 is F3-main-01's split A and is not new on the branch.
- Words: none found. The verifier searched docs/agents/rulings/ and docs/audit/2026-10-03-fix-decisions.md at main for activation numbering and found nothing (line 1092 is about a font). The session cards were not searched. The memory note "Activation numbers: screen, not file" is a session note, not a ruling.
- Open: none.
- Engine pay home: no

### L-F3-026
- Source: F3-branch-04 split 1, verifier V07
- Ref: branch
- Kind: K4/K5, no owner (same as parent)
- Verdict: holds
- What: For one activation, the file counts from 0 and the screen counts from 1, and the branch adds one more 0-based use, overage[].activation.
- Homes: tools/replay_schedule.cpp:1540 (overage[].activation); the file's 0-based numbers at :647, :649, :696, :913 and :1249; the screen at src/app/path_view.h and src/app/preview_view.cpp.
- Differ at: The first activation: 0 in the file, "Activation 1" on the screen.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-027
- Source: F3-branch-04 split 2, verifier V07
- Ref: branch
- Kind: K4/K5, no owner (same as parent)
- Verdict: holds
- What: Inside sp_tools.py, the same first activation prints as 0 on the schedule-based lines and as 1 on the sp_compare-based line.
- Homes: tools/ch_mcp/sp_tools.py:543 and :551 (0, schedule Activation.index); :568 (1, sp_compare activation number; sp_compare.py:265).
- Differ at: The first activation: 0 at :543 and :551, 1 at :568.
- Changes: The verifier says this is F3-main-01's split A and is not new on the branch.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-028
- Source: F3-branch-05, verifier V07
- Ref: branch
- Kind: K6 candidate (finder)
- Verdict: holds with changes
- What: The branch writes overage and overage_points into the schedule file, and no tool or engine code reads them.
- Homes: tools/replay_schedule.cpp:1531-1554 (written; the keys at :1553-1554); declared in the header comment at tools/replay_schedule.h:435-439. Searched by the verifier: git grep over a1f07c97 for the whole tree and every JSON file found only the writer, the header, docs/development.md:551 and :554, and a test name (tests/test_replay_schedule.cpp:2912). Nothing under tools/ch_mcp, tools/ch_probe, tools/replay.cpp or src/.
- Differ at: None shown. One writer, no reader.
- Changes: The verifier says the finder's search list missed docs/development.md:549-555, which documents the key. A doc is not a reader, so "written and not read" stands. The verifier gives the writer as :1531-1554 (the finder wrote 1529) and the header comment as replay_schedule.h:435-439 (the finder wrote about 419-423).
- Words: none from the user. Commit 4715f1de8 (session aa0ce9ac, task schedule-order-run) added the array; the verifier says its message records no user approval. The verifier did not open the session card.
- Open: none.
- Engine pay home: no

### L-F3-029
- Source: F3-branch-06, verifier V08
- Ref: branch
- Kind: K1 or K5 shape (the verifier's words; the finder gave K2 candidate)
- Verdict: holds with changes
- What: The older pre-existing rule and the branch's new spans check the same chord against the same end, with the same edge, in two separate copies.
- Homes: tools/replay_schedule.cpp:1169-1190 (older rule: `if (c.ms <= moved_end) continue;`, with moved_end = ms_of(*d) + final_shift[a], only when final_shift[a] < 0); tools/replay_schedule.cpp:504 (judged_inside: `judge_ms > start && judge_ms <= end_ms`); tools/replay_schedule.cpp:1249 (spans: `SpSpan{a, act_tick, start, ms_of(*d) + final_shift[a]}`). The older rule exists unchanged on main (rule name inside_moved_end, introduced in b60fd96dd).
- Differ at: None shown. A chord exactly on the end is inside in both.
- Changes: The verifier corrected the range to 1169-1190 (the finder wrote 1168-1190). The candidate is headed K2, but it is a second copy of one test with no differing input, so by the plan's kinds it is K1 or K5 shape, not K2. The two sites answer slightly different questions by their own comments: the older rule decides which time band a press is aimed at; SpSpan decides which side of a span a move puts a chord on. The older rule reads the chart time c.ms, while spans read planned and judged times. The older rule fires only for an end moved earlier; spans carry an end moved either way.
- Words: none. The verifier quotes no user words.
- Open: none.
- Engine pay home: no

### L-F3-030
- Source: F3-branch-07, verifier V08
- Ref: branch
- Kind: none given (the finder gave no kind)
- Verdict: holds with changes
- What: The branch changes nothing on the multiplier check. The score file leaves out the engine's shown multiplier, so the compare tool multiplies by the Star Power factor itself.
- Homes: src/core/replay.cpp:189 (`row.multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp)`); src/core/timing.cpp:29 (`in_sp ? combo_multiplier * kStarPowerMultiplier : combo_multiplier`); tools/ch_probe/experiments/sp_compare.py `_expected_multipliers` at :646-649; tools/replay.cpp chord keys at :475-495 (no multiplier_shown).
- Differ at: None shown on this ref.
- Changes: The verifier calls this a "nothing here" note, not a finding. The candidate hands the question to "F3-main or F4". That question is already F4-main-06, with its split F4-main-06-a (the tool accepts multiplier * factor as well as multiplier_after * factor), which another batch verifies. The branch's git diff of tools/ch_mcp and sp_compare.py is empty.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-031
- Source: F3-wave2-01, verifier V08
- Ref: main
- Kind: K2 (finder)
- Verdict: holds with changes
- What: The run tool's refusal text counts a dump file's paths from 0, while Path Builder's text names the same entry from 1.
- Homes: tools/ch_mcp/game_tools.py:455-471 (path_index_refusal; "was made from path {index} of {file}, but path_index is {path_index}"; refusals at :461-462). tools/replay.cpp: path_source written at :522 and :690 from a.index; `int index = 0` at :91; help text :132-133 ("--index picks the entry of that file's "paths" array (default 0)"); parse_index refuses below 0; windows_from_file indexes paths[index]. docs/adr/0031-the-store-keeps-one-record-per-chart-and-profile.md:52 and :63 ("ranked from 1"). docs/agents/ui-testing.md:125 (path buttons ##path<i>, 0-based; activation rows ##act<i>, 1-based). src/ui/paths_tab.cpp path_button (id ##path%zu; title, timing and detail; no "Path N" text). src/pathbuilder/pb_files.cpp:70 (added by the verifier: `"path " + std::to_string(i + 1) + " of " + file`, put into refusal text).
- Differ at: Entry 0 of a dump file's paths array: the run tool's text says "path 0 of <file>" and Path Builder's text says "path 1 of <file>". Whether the store's rank 1 names the same path is open.
- Changes: The verifier found a home and a split the finder missed (pb_files.cpp:70). The finder's claim that no screen text numbers a path is contradicted by that refusal text. The finder's side note 2 ("no other use") does not hold. The verifier confirmed the ADR 0031 lines, the ui-testing lines and the D318 item 4 line.
- Words: D318 item 4 in docs/audit/2026-10-03-fix-decisions.md (line 1835 region): the user chose "All of it (Recommended)" to side (a), which gives ch_run_chart a path_index; it says nothing on the base. That file is not under docs/agents/rulings/, so this is not a Confirmed ruling line. ADR 0031 and docs/agents/ui-testing.md:125 are checked as docs, not rulings.
- Open: needs a read of what `hydra_replay dump` writes (not a build): whether a dump file's paths array is in the store's rank order.
- Engine pay home: no

### L-F3-032
- Source: F3-wave2-01 split A, verifier V08
- Ref: main
- Kind: K2 (same as parent)
- Verdict: holds with changes
- What: The run tool's "path 0" for a dump file's first entry and the store's "rank 1" for the best kept path name the base differently. Only the base differs.
- Homes: tools/ch_mcp/game_tools.py:455-471; docs/adr/0031-the-store-keeps-one-record-per-chart-and-profile.md:52.
- Differ at: The first entry of a dump file (path 0 in run-tool text) against the best kept path (rank 1 in the store). Whether they are the same path is open.
- Changes: none to the split's content. The finder did not check whether a dump file's paths array is in rank order, and the verifier did not either.
- Words: none.
- Open: needs a read of what `hydra_replay dump` writes (not a build).
- Engine pay home: no

### L-F3-033
- Source: F3-wave2-01 split B, verifier V08
- Ref: main
- Kind: K2 (same as parent)
- Verdict: holds with changes
- What: Over the same dump-file array, the run tool's text names entry 0 "path 0", while Path Builder names it "path 1".
- Homes: tools/ch_mcp/game_tools.py:469 ("made from path {index} of {file}", from 0); src/pathbuilder/pb_files.cpp:70 ("path " + std::to_string(i + 1) + " of " + file, from 1).
- Differ at: Entry 0 of a dump file: "path 0" from the run tool, "path 1" from Path Builder.
- Changes: The finder missed this split. The verifier added it.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-034
- Source: F3-wave2-02, verifier V08
- Ref: main
- Kind: K2, changes F3-main-01 (finder)
- Verdict: holds
- What: The "ready for activation" line prints the schedule's 0-based activation index, and the one filed ruling on that line keeps it without fixing the number's base.
- Homes: tools/ch_mcp/sp_tools.py:543 and :551 (`ready for activation {act.index}`); :568 (`activation {act.number}`); sp_compare.py:265 (comment "1-based, in the order the game made them"); tools/replay_schedule.cpp:488 (`one["index"] = a`, 0-based); tools/ch_probe/experiments/play_chart.py:243 and :382 (the schedule activation's index is the file's act["index"]); play_chart.py:323 and :325 (extra home, added by the verifier).
- Differ at: A path with two activations: the ready line gives 0 and then 1; the "activation N at" line gives 1 and then 2.
- Changes: The verifier confirmed the finder's claim that the four main files print no activation number. play_chart.py:323 and :325 print the 0-based number as plain "activation N"; the verifier calls that an extra home, not a contradiction.
- Words: docs/agents/rulings/clone-hero.md:59, under ## Confirmed (heading at line 7; ## Unconfirmed at line 68). 2026-11-11, the user chose "Keep it (Recommended)" to a question whose example line reads "ready for activation 2: Hydra ready at 120,450 ms ...". The verifier says it covers keeping that line and its search window, and does not say whether "2" is the second activation or file index 2. Also checked: docs/plans/2026-11-25-squeeze-same-pad-order.md lines 21-23, a plan and not a ruling, which says "Hydra's screen counts activations from 1 (row P39)". Also checked: docs/sessions/2026-11-26-75aa6e2a.md, a session card, which lists "activation numbering" as a topic at line 8 and holds no user words on it.
- Open: none.
- Engine pay home: no

### L-F3-035
- Source: F3-wave2-02 split 1, verifier V08
- Ref: main
- Kind: K2 (same as parent)
- Verdict: holds
- What: One tool file prints the same first activation as 0 on the ready line and as 1 on the "activation N at" line.
- Homes: tools/ch_mcp/sp_tools.py:543 and :551 (0); :568 (1).
- Differ at: The first activation: 0 at :543 and :551, 1 at :568.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-036
- Source: F3-wave2-02 split 2, verifier V08
- Ref: main
- Kind: K2 (same as parent)
- Verdict: holds
- What: The plan's rule says the screen's number is used everywhere and the file's number is written "file index N". The ready line prints the file's number with no label.
- Homes: docs/plans/2026-11-25-squeeze-same-pad-order.md lines 21-23 (the rule); tools/ch_mcp/sp_tools.py:543 and :551 (the ready line, from the file).
- Differ at: The second activation: the ready line prints 1 with no label, while the plan's rule says the screen's number, 2, is used.
- Changes: none.
- Words: docs/plans/2026-11-25-squeeze-same-pad-order.md lines 21-23: a plan, not a ruling. Its table line 400 reads "Every activation number is the screen's...". The verifier confirmed both.
- Open: none.
- Engine pay home: no

### L-F3-037
- Source: F3-wave2-03, verifier V08
- Ref: main
- Kind: K1, changes F3-main-04 (finder)
- Verdict: holds
- What: The schedule decides a squeezed-out chord's refusal from the multipliers of the gems it sends, while the engine decides which gems are late and whether the whole chord straddles a multiplier step.
- Homes: src/core/scoring.cpp:27-41 (sqout_pays_outside; sqout_late_notes; comment "The squeeze-out rule's one body ..."); src/core/rules.h:15-22 (the enum comment); tools/replay_schedule.cpp:292-312 (squeeze_out_inside_groups; refusal at `highest > lowest_late`); :513-514 (mults[i] from note.multiplier); :918 (sqout_late_notes call); :923-931 (late_left_out refusal, before the multiplier test); src/core/replay.cpp:143 (note.multiplier = own.multiplier); src/core/model.cpp:386-388 ("Every chord of any size whose notes straddle a multiplier step").
- Differ at: A declined chord whose kept gems stop before the step the full chord crosses: the tool tests only the sent gems, so it can differ from the whole chord's multiplier and multiplier_after test (the finder's row 6, which the verifier confirmed).
- Changes: The verifier corrected the model.cpp citation to 386-388 (the finder wrote 385). The rest of the table holds. Under the default rule the refusal is the same test as the sent gems straddling a multiplier step.
- Words: The tool comment at replay_schedule.cpp:284-291 names design point 5 of docs/superpowers/plans/2026-11-07-player-limits.md and "the user's answer to its question 5". The verifier did not open the plan and did not find the answer.
- Open: needs a read of that plan's question 5 and its answer. Also open: the game's press order, a Clone Hero fact not settled by reading Hydra's code.
- Engine pay home: yes

### L-F3-038
- Source: F3-wave2-03 split 1, verifier V08
- Ref: main
- Kind: K1, changes F3-main-04 (same as parent)
- Verdict: holds
- What: The tool answers "does this squeezed-out chord pay its late gem lower than an inside gem" from per-note multipliers, while the engine owns the "chord straddles a step" answer.
- Homes: tools/replay_schedule.cpp:292-312 (the tool). The engine names are MultSqueeze::applies and crosses_multiplier_step (the verifier gives no file for them). The candidate's engine homes are src/core/scoring.cpp:27-41 and src/core/model.cpp:386-388.
- Differ at: None shown. The verifier says this is a multiplier question, not a second Star Power end.
- Changes: The verifier says this split is the finder's own, restated.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-039
- Source: F3-wave2-04, verifier V08
- Ref: branch
- Kind: K2, changes F3-branch-02 (finder)
- Verdict: holds with changes
- What: By reading, a squeezed-out chord never reaches the branch's pay_changes. A plain chord past it may reach it, and whether it can is not settled by reading.
- Homes: tools/replay_schedule.cpp:1533-1536 (the one non-test caller of pay_changes, a loop over moved_to); :1369 (moved_to is written once); :486-502 (early_move_refusal); :1036-~1130 (the press builder, which gives every chord in squeeze_at a rule or a refusal); model.cpp ~819-821 (Activation::squeeze_chord_tick returns sqout_tick for a SqOut); model.h ~800-806 (set_sqout); src/core/backend_value.h (sqout_position gives After; paid_by_sp); src/core/replay.cpp:142 (note.sp_points = own.sp).
- Differ at: A plain chord after the squeezed-out chord: the engine pays 0 and its paid_by is empty, while pay_changes writes into_sp with the full sum when the move puts it inside a span. Whether such a chord can be judged at or before the end is not settled by reading.
- Changes: The verifier says the squeezed-out part is confirmed: every route gives it a rule or a refusal that early_move_refusal turns away. The candidate's claim that an After chord reaches pay_changes is not settled. The verifier calls the After row a rule on paper, not a reached row, as with the squeezed-out rows.
- Words: none quoted from the user.
- Open: needs a real chart and a run of `hydra_replay schedule` (not a build).
- Engine pay home: yes

### L-F3-040
- Source: F3-wave2-04 split 1, verifier V08
- Ref: branch
- Kind: K2 (same as parent)
- Verdict: holds with changes
- What: For a squeezed-out chord with sqout_sp_points above 0, the branch's -value is the full sum, while the engine's own loss is only sqout_sp_points.
- Homes: tools/replay_schedule.cpp:506-520 (-value at :517); src/core/backend_value.h (sqout_sp_points, Exact).
- Differ at: A squeezed-out chord with sqout_sp_points above 0 moved out. The verifier says this is not reached by reading, so no input is shown.
- Changes: The verifier says the split is on paper only, because the squeezed-out chord is not reached.
- Words: none.
- Open: none beyond the candidate row's reachability question.
- Engine pay home: yes

### L-F3-041
- Source: F3-main side note 1, verifier V06
- Ref: main
- Kind: none given (side note)
- Verdict: holds with changes
- What: compare_scorestats.py adds three engine fields itself to make a notes total, and compares that total with the game's "earned" figure.
- Homes: tools/ch_mcp/compare_scorestats.py:76 (the sum; the verifier gives :76 on main).
- Differ at: None shown.
- Changes: The verifier says the claim holds in substance, but the lines are wrong: the sum is at :76 on main, not :73-74.
- Words: none.
- Open: open, no run needed: whether the engine has a function for that total.
- Engine pay home: no

### L-F3-042
- Source: F3-main side note 2, verifier V06
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: compare_scorestats.py counts the engine's activation list as a plain count.
- Homes: tools/ch_mcp/compare_scorestats.py:80 (`activations=len(score["activations"])`).
- Differ at: None shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-043
- Source: F3-main side note 3, verifier V06
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The compare tool reads kStarPowerMultiplier out of src/core/timing.h with a regex, so a reworded constant line stops it with a ValueError rather than letting a copy drift.
- Homes: tools/ch_probe/experiments/sp_compare.py:152-163 (`header_int`, which requires exactly one `inline constexpr int` match); :170-175 (`sp_multiplier()`); src/core/timing.h (the constant).
- Differ at: None shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-044
- Source: F3-main side note 4, verifier V06
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The Python player copies each chord's ends_sp value and never reads it.
- Homes: tools/ch_probe/experiments/play_chart.py:237 (field declared) and :381 (filled); tests/test_replay_schedule.cpp:342 (a C++ test reads the schedule's ends_sp column). The verifier ran git grep for ends_sp over *.py, *.ts, *.cpp and *.h and found no code that reads the player's field.
- Differ at: None shown.
- Changes: The verifier says "possibly dead on main" is true for the player; the schedule file's column is tested.
- Words: Card docs/sessions/2026-11-20-24688ced.md:22 records the user's typed words "why is this a question" on an ends_sp question, and says a filed ruling settles it. The verifier did not open that ruling.
- Open: none.
- Engine pay home: no

### L-F3-045
- Source: F3-main side note 5, verifier V06
- Ref: main
- Kind: none given (side note)
- Verdict: none given by verifier (the verifier wrote: "not a code claim; I cannot check it from the code")
- What: The finder's shared scratch file rs.cpp was overwritten by another agent during its reads, so its line numbers changed between reads. This is a process note, not a code claim.
- Homes: none.
- Differ at: none.
- Changes: The verifier says this is a process note about two agents writing one scratch file name, and it used its own folder.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-046
- Source: F3-branch side note 1, verifier V07
- Ref: branch
- Kind: none given (side note)
- Verdict: holds with changes
- What: ReplayChord has no chord-level full Star Power value, and two places rebuild one from notes.
- Homes: src/core/replay.h (ReplayChord: notes, points (the paid value), in_sp, paid_by; no full sp); src/core/scoring.h:104 (ChordScoreRow::sp, the engine's number); tools/replay_schedule.cpp:509 (the branch's sum of sp_points). The only sp_points sums on the branch are :509 and :527 (the JSON write).
- Differ at: None shown.
- Changes: The verifier says the second half is wrong. The older sqout_late_notes use at 1079-1085 is a comment and a call that picks which gems are late; it sums no Star Power. Only :509 sums sp_points on the branch.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-047
- Source: F3-branch side note 2, verifier V07
- Ref: branch
- Kind: none given (side note)
- Verdict: holds
- What: The pay_changes header names core::backend_row_value as its price, but the code never calls it.
- Homes: tools/replay_schedule.h:385-386 (the one mention in the schedule files); src/core/backend_value.h (backend_row_value, the function the header names). The verifier found no include or call in replay_schedule.cpp, replay_schedule.h or replay.cpp at a1f07c97, and the same at main.
- Differ at: None shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-048
- Source: F3-branch side note 3, verifier V07
- Ref: branch
- Kind: none given (side note)
- Verdict: holds
- What: pay_changes would return 0 on a scores_only replay, because such a replay leaves the notes list empty. No caller reaches it today.
- Homes: tools/replay_schedule.cpp:1579 (replay_path called without scores_only); replay.cpp:118 and :129 (notes filled only when !options.scores_only; the engine's replay_path); scores_only is set only at preview_view.cpp:245, replay.cpp:441-444 and tools/bench.cpp:458.
- Differ at: None shown; not reachable today.
- Changes: none.
- Words: none.
- Open: none that needs a run. The verifier did not search tests/ for a caller that passes a scores_only replay into schedule_json.
- Engine pay home: yes

### L-F3-049
- Source: F3-wave2 side note 1, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The one filed ruling on a numbered tool line, clone-hero.md:59, gives an example "ready for activation 2" without fixing the number's base.
- Homes: docs/agents/rulings/clone-hero.md:59 (under ## Confirmed).
- Differ at: None shown.
- Changes: none.
- Words: docs/agents/rulings/clone-hero.md:59, under ## Confirmed. The verifier says the example text "ready for activation 2" has no base.
- Open: none.
- Engine pay home: no

### L-F3-050
- Source: F3-wave2 side note 2, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: does not hold
- What: The finder said the run tool's 0-based "path" word has no other use in the repo text. The verifier found a 1-based use of the same word over the same entries.
- Homes: tools/ch_mcp/game_tools.py:455-471 (0-based, the path_index refusal, and the --index number); src/pathbuilder/pb_files.cpp:70 ("path " + std::to_string(i + 1) + " of " + file, 1-based).
- Differ at: Entry 0 of a dump file: "path 0" in the run tool's text, "path 1" in Path Builder's text.
- Changes: The verifier says the first half holds: --index is 0-based and the refusal prints it. The "no other use" half does not hold, because pb_files.cpp:70 uses the same word from 1 over the same array. The 0-based use is the one that stands alone, not the one without a rival.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F3-051
- Source: F3-wave2 side note 3, verifier V08
- Ref: both
- Kind: none given (side note)
- Verdict: holds
- What: ReplayChord still carries no chord-level Star Power value. pay_changes sums the notes' sp_points, and ChordScoreRow::sp is the engine's number.
- Homes: src/core/scoring.h:104-108 (ChordScoreRow::sp and sqout_sp); src/core/scoring.cpp (per-note `sp = (kStarPowerMultiplier - 1) * value.paid` and `out.sp += sp`; the verifier gives about lines 70 and 78); src/core/replay.cpp:142 (note.sp_points = own.sp); tools/replay_schedule.cpp:509 (pay_changes sums).
- Differ at: None shown.
- Changes: The verifier says the finder's line numbers differ slightly from what the verifier reads; the sum is at about scoring.cpp lines 70 and 78.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F3-052
- Source: F3-wave2 side note 4, verifier V08
- Ref: main
- Kind: none given (side note)
- Verdict: holds
- What: The squeeze-out rule sqout_rule decides which notes lose their doubling. The schedule's late set and the engine's price both go through sqout_pays_outside, so they cannot differ on the set.
- Homes: src/core/scoring.cpp:73 (loses_sp = sqout_pays_outside(i, sqout_rule)); src/core/scoring.h:57-58; tools/replay_schedule.cpp:918 (the sqout_late_notes call).
- Differ at: None shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: yes
