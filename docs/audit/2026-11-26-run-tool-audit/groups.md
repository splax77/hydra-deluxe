# Run-tool audit: groups (T5 grouping scout, task RTA-T5-GROUP)

Read first: eight rows are marked "(tip)" because they were set against main's tip 59ad0c38b from `tip-recheck.md`. No row in the five ledgers reaches a Hydra screen. Zero rows are at `screen`. Two rows are shown at `run outcome` (F1-028 and F1-040, the branch dropping the tempo-change refusals), and 77 more are `run outcome, unshown`, because no row names a real chart. "Unshown" below means the row gives its input only in words, with no chart named. Scope held out as the user said: launch tools, and red or kick pads carrying a cymbal flag (rows F2-020, F2-021 and F5-056 are marked `out of scope` for the cymbal case; F5-068 for its own verdict).

## The nine or fewer groups

1. G1, 31 rows. Where a Star Power activation ends, and which chords it pays (its end, its start edge, the 3 ms leeway, the compare's end-chord check).
2. G2, 49 rows. How far a squeeze's end moves when its press moves, and how the need is shared between its two presses (the lead, the rooms, the refusals across a tempo change, the read-to-own-end conversion).
3. G3, 42 rows. Which press times count as inside a window or band edge, and what happens when a band is empty or a floor reaches its back edge.
4. G4, 15 rows. Which pad a note is on, and which earlier same-pad notes must be hit first.
5. G5, 57 rows. When and how a press is sent in the game: the frame it goes down on, the judge delay, what is dropped, pad holds, stop and run limits, reply wording.
6. G6, 25 rows. What a chord's shown multiplier and Star Power points are, including a declined or squeezed-out chord.
7. G7, 32 rows. How the compare tools decide a run passes or fails (counts, score, settings, activations, phrase rises, run end).
8. G8, 16 rows. How an activation or a path is numbered in a tool's text (from 0 or from 1).

Total 267. There are 8 groups.

## What goes to the user, group by group

Rows are listed highest first. A ruling-breaking row comes first of all, then `screen`, then `run outcome`. Every other `run outcome` row of the group is under "also visible". Rows with `message` or `none` take their `rec`.

### G1. Where a Star Power activation ends, and which chords it pays

Bring to the user:

1. F1-037 (with the same case in F1-038, F2-030 and F2-032). The schedule file holds two ends. Press timing and the end band measure from the deactivation node D (`deact_tick()`), and the chord row's `ends_sp` flag comes from the point where Star Power is over as played (`window_end_tick()`). For an activation with a squeeze-out chord X before D, `ends_sp` is true on X and false on D, and the end-band check at replay_schedule.cpp:993 skips D's chord. The user's ruling at `docs/agents/rulings/code-and-engine.md:12`, under `## Confirmed`: "there should never be two different answers for where star power ends. ever." The engine itself keeps both functions, and its comments name two questions ("would end with nothing squeezed out" and "as played"), so how the ruling applies is the main session's call. No chart is shown.
2. F4-005 (with F4-006 and F4-007). The compare's end-chord check works out the last paid chord from `in_sp` flags and a tick range. A chord less than the 3 ms leeway after `deact_tick` is excluded by the tool and counted as paid by the engine (`in_sp` true, `paid_by` names the window). A chord that another overlapping window pays is included by the tool, while the engine's `paid_by` names the other window. The ruling at code-and-engine.md:12 says the 3 ms rule decides only whether a backend is counted. No chart shown.
3. F3-021 (with F3-022 and F2-015). A chord judged exactly at an activation's `start_ms` is outside on the branch (strict millisecond test) and inside in the engine (the window opens at the activation chord's tick, inclusive). No ruling names the start edge. No chart shown.

Also visible: F1-017 (tip), F1-045 (tip) and F3-009 (tip). Eight rows (F1-017, F1-045, F2-016, F3-009, F3-018, F3-019, F4-005, F4-006) were set from `tip-recheck.md`: main's tip now pays a chord strictly after the end when the same-pad order forces it (`forced_sp_points`, `window_forced_sp`), so F4-005 and F4-006 now have a second input, a chord more than 3 ms after the end that the engine pays as forced, and the tool still stops at the deactivation node.

### G2. How far a squeeze's end moves with its press, and how the need is shared between its two presses

Bring to the user:

1. F1-028 (with F1-040). Main refuses an anchor's lead that crosses a tempo or time-signature change, refuses a lead below zero, and refuses a read end past its steady span. The branch deleted all three: a lead crossing a change is accepted, a negative lead is clamped to 0 when both rooms stay at or above 0, and the read end's span is not checked. Every such press is now placed where main refused it. The verifier found no card, plan or ruling for it (commits 5444ea52b and ceb3bfb32, session aa0ce9ac, with no card). Decision-log D320 Q9 covers only the equal split of the need.
2. F1-006. For a squeeze-out whose gap is below the ratio times the anchor side minus the squeeze side, the tool's two presses do not keep equal room. Input: anchor side 100 ms, squeeze side 50 ms, ratio 1, gap 0. The code gives 75 ms of room for the anchor press and 25 ms for the squeeze press; the code's own comment (its signed formula) gives 75 for each. Decision-log D320 Q9 ("it can be split equally") is not a filed ruling and says nothing about this case. Needs a chart whose end sits close to its chord.
3. F1-026. On the branch the equal-room lead is found by up to 200 rounds of halving and a closed steady-tempo formula; inside a tempo change they give different leads. No user words name the halving or the 200.

Also visible: F1-007 (refusal uses only the winning squeeze's ratio), F1-025 (planned room versus `feasible` across a change), F1-039 (the largest lead is used for every squeeze on one anchor, 20 and 35 ms both use 35), F1-043 (a press before time 0 gives a negative end tick against a drawn tick 0).

### G3. Which press times count as inside a window or band edge

Bring to the user:

1. F2-003 (with F1-015, F1-016, F2-023, F2-024, F2-025, F1-035, F1-036). With the own end exactly on a late gem's back edge, `moved_band` (>=) and the C++ comments say the band is empty and the gem is paid inside, but the Python fallback test (strictly after) does not fire. The press is then retimed late and aimed at the window's last frame with `no_frame_in_band`. A squeeze-in at the front edge is consistent. Needs a run whose read lands exactly on the threshold.
2. F5-029 (with F5-030, F5-031, F2-028, F2-026). On the branch the file refuses a chord whose floor is at or past the end of its band, while the player plays the same press strictly after the floor. At a floor at or past the window's back edge the player raises `ValueError` in `_after_floor`. For a floor below the planned band's end but at or past the read-moved band's end, the file refuses only against the planned band and Python plays the chord after the floor. Needs a chart with two squeeze chords on one anchor sharing a pad.
3. F5-046 (with F5-047). Two squeeze chords on one anchor move on one end read. The later chord's floor was worked out at plan time from the earlier chord's planned band, so after a later-than-planned read the later press can be aimed at or before the earlier press's moved latest time. Needs a real chart and a `hydra_replay schedule` run.

Also visible: F1-012, F1-013, F1-014 (empty-band rule exists only in Python), F2-003's near copies listed above, F5-034, F5-035, F5-036 (plain fallback aim 0.0 in the file, the floor in the player).

### G4. Which pad a note is on, and which earlier same-pad notes must be hit first

Nothing to ask. Every row here is `none` or `message`; the only input where the homes differ is a red or kick note with a cymbal flag, which the user put out of scope. The recommendations are in the per-row lines.

### G5. When and how a press is sent in the game

Bring to the user:

1. F5-003 (with F5-004 and F5-005). The ruling at `docs/agents/rulings/clone-hero.md:21`, under `## Confirmed`, chose "Fire at the schedule time (Recommended)" to: "In the new design a press goes down on the first frame whose clock is at or past its time. At about 330 frames a second that is up to 3 ms later, about 1.5 ms on average." The kit route instead fires on the frame whose predicted judge time (clock plus two steps) is nearest `at_ms`. At a frame whose clock is one step before `at_ms` the ruling waits and the code fires. The keys route waits, as the ruling says. Needs a live press log.
2. F5-009 (with F5-008 and F5-010). A press is dropped for arriving past its window's back edge. A later group read after its window's back edge, while its head was sent in time, is dropped by the kit route (which tests clock plus two steps against each later group's own window) and sent by the keys route (which tests the raw clock against the head's window only). At a clock read of the back edge minus one step the kit route drops the press and the keys route sends it.
3. F5-048 (with F5-027, F5-028 and F5-049). A declined chord whose only note is the activation note: the keys route sends nothing, and the kit route sends a press with no elements that the agent refuses, which by reading stops the whole play before its first press. Needs a `hydra_replay schedule` run on a real chart at default settings to show such a chord exists.

Also visible: F5-001 and F5-002 (kit route judges two frame steps after the write, keys route zero), F5-011, F5-012, F5-013 (later-group timing and pad holds), F5-014 (pad hold of two frames, no engine hold rule), F5-018 (start skip reads a different clock), F5-023 and F5-024 (a chord read for two activations is refused by Python), F5-025 and F5-055 (a missing `speed_percent` plays at 100 in one place and refuses in another; decision-log D318 item 2 chose to stop the run).

### G6. What a chord's multiplier and Star Power points are

Bring to the user:

1. F3-006 (with F3-008, F4-011 and F4-012). The compare tool redoes the Star Power doubling and accepts several values per chord: for a chord in Star Power with combo multiplier m before the hit and m' after, it accepts 2m and 2m', plus the same pair for the chord before and the chord after (up to six values). The engine stores one shown multiplier per chord, 2m', and the score file the tool reads leaves it out. So the tool passes values the engine does not show, and a real one-chord-off error can hide. Whether the game reads 2m' on the chord right after Star Power ends needs a live run.
2. F2-016 (with F3-039). On the branch the pay-changes sum adds each moved chord's own `sp_points`. The engine's `backend_row_value` pays 0 after the squeezed-out chord and `sqout_sp_points` on it. For a plain chord after the squeezed-out chord, the engine pays 0 but the branch writes `into_sp` with the full sum when a move puts it inside a span. At main's tip (tip-recheck.md) the engine also prices a forced same-pad chord after the end by `forced_sp_points` (only the forced notes' sp), which the sum of full `sp_points` does not model. Whether a chord after the squeezed-out chord can be moved is not settled. Needs a real chart and a `hydra_replay schedule` run.
Also visible: F3-018 (tip) and F3-019 (tip), the same price question with the forced term.

3. F3-037. The schedule decides a squeezed-out chord's refusal from the multipliers of the gems it sends, while the engine decides which gems are late and whether the whole chord straddles a multiplier step. A declined chord whose kept gems stop before the step the full chord crosses is tested on the sent gems only.

### G7. How the compare tools decide a run passes or fails

Bring to the user:

1. F4-002. The run's settings check compares the game's playback speed with the run's request, but it never reads the score JSON's `speed_percent` or `chartmode`. Nothing checks that Hydra's score was worked out for the speed and difficulty the game played; a mismatch shows only as a different score or count.
2. F4-027. `compare_scorestats.py`'s command line builds run settings when three of four (checksum, speed, no-fail) are given, while `ch_compare` needs all four or none. The command line's main also does not catch a bad player index's `ValueError`.
3. F4-017. The tool takes a chord's points as the change in `cum.total`, while the engine's `cum_onscreen_total` withholds a solo's bonus until the solo's last chord, so the steps differ on a chord inside a solo. Needs a run on a chart with a solo.

Also visible: F4-014 (two phrase ends a few ms apart can take each other's rise), F4-018 (a run's pass is split across two tools with no combined pass), F4-019 (sp_max uses a game constant of 30 times the resolution, no engine value), F4-021 (the ready line gives no pass or fail).

### G8. How an activation or a path is numbered in a tool's text

Nothing to ask. All 16 rows are wording only (`message`, or `none`). The recommendation for each is in the per-row lines. The wording differences are real: the first activation is 0 in the schedule file, the player's lines and the "ready for activation" line, and 1 on the screen, in Path Builder and on `sp_tools.py:568`; a dump file's first path is "path 0" in the run tool and "path 1" in Path Builder. They are not at screen or run-outcome level, so the 2026-11-26 words do not bring them to the user.

## Notes for the main session

- The rec `owner map` is on 107 rows: no engine function answers the question, so the fix plan's Owner map scout settles where it lives. Most are copies of an edge rule or a conversion across C++, Python and TypeScript.
- `no change` is also used for rows with a single home and no second answer. Those rows say "single home" in the why.
- For F1-037 and its three copies, the ruling is quoted from the file, but the engine holds two end functions with two named questions; I did not read the engine to judge which function the ruling's "one end" is. That is the main session's call.
- Conflict left from F1: F1-031's two verifiers disagree on which line holds `steady_spans_at_ms`; I did not settle it.
- No ledger row carries a real chart name, so every `run outcome` is unshown except F1-028 and F1-040, which are differences between main and the branch rather than between two homes.

## Per-row lines

Form: row id | group | visible | rec | why. Groups: G1 Star Power end and pay; G2 squeeze end shift and press rooms; G3 window and band edges; G4 pad identity and same-pad order; G5 press timing and sending in the game; G6 multiplier and points; G7 compare pass or fail; G8 numbering in text.

L-F1-001 | G2 | visible: none | rec: no change | why: the tool asks how far an end moves for a given press shift and the engine (note_window.cpp:67 scaled_anchor_ms) asks the ratio times the anchor's window side; one transfer at two inputs, and no input shown where they differ.
L-F1-002 | G2 | visible: none | rec: no change | why: moving_side and moving_ratio only pass the engine's transfer_side through, so there is no second answer.
L-F1-003 | G2 | visible: none | rec: call squeeze_safe_ms (src/core/note_window.cpp:69) | why: the tool derives each squeeze's need from chart end and chord times while the engine derives it from the stored offset; the two agree on paper and no input is shown where they differ.
L-F1-004 | G2 | visible: none | rec: call SPSqueeze::difficulty (src/core/model.h:439) | why: the tool's gap comes from the end's ms and the chord's ms, the engine's need from the stored search offset; they agree only if the stored offset equals chord ms minus end ms, which the tool never checks.
L-F1-005 | G2 | visible: none | rec: no change | why: the engine's chord_sides_ms runs over the song's sequence and the tool's over the replay's chord times; the tool already refuses a replay whose chord list is not the song's (replay_schedule.cpp:605-612).
L-F1-006 | G2 | visible: run outcome, unshown | rec: owner map | why: for a squeeze-out with gap below ratio times anchor side minus squeeze side the tool's two presses keep 75 and 25 ms of room against the comment's 75 and 75, and no engine function splits the need between two presses (the engine owns only the sum).
L-F1-007 | G2 | visible: run outcome, unshown | rec: call stored_scale (src/core/squeeze_rating.cpp:71) | why: the tool refuses an anchor's lead across a tempo or time-signature change using only the winning squeeze's span and ratio, while the engine gives each squeeze its own ratio; no ruling covers refusing instead of recomputing.
L-F1-008 | G2 | visible: none | rec: owner map | why: the own-end and read-end conversion is one sum written in C++ and in Python and they agree at every row checked; no engine function owns it.
L-F1-009 | G2 | visible: none | rec: owner map | why: the same sum in two languages agrees today while the factors are positive; no engine owner.
L-F1-010 | G2 | visible: none | rec: no change | why: the tool's step_on and the engine's bars-left loop (model.cpp:735 meter_bars_at) both take the last step on or before a tick; the tool refuses where the engine answers only for a tick no read chord can have.
L-F1-011 | G2 | visible: none | rec: no change | why: on a tick with no SP-end step the tool refuses and the engine's loop gives the earlier step; the three read chords always hold a step, so this is a guard.
L-F1-012 | G3 | visible: run outcome, unshown | rec: owner map | why: only the Python player empties a band when the end is before the front edge or at the back edge; the C++ schedule writes an inverted or one-point band, and no engine function decides band edges.
L-F1-013 | G3 | visible: run outcome, unshown | rec: owner map | why: an end before a squeeze-in's front edge gives an inverted C++ band and no Python band; whether the planned end can reach it is not shown.
L-F1-014 | G3 | visible: run outcome, unshown | rec: owner map | why: a strict band whose end is at the back edge is a one-point band in C++ and no band in Python.
L-F1-015 | G3 | visible: run outcome, unshown | rec: owner map | why: at a squeeze-out's late gem with the read end exactly on the back edge the band is empty but the fallback test (strict) does not fire, so the press is aimed at the back edge with no band.
L-F1-016 | G3 | visible: run outcome, unshown | rec: owner map | why: same exact-back-edge case as F1-015: the band test (>=) and the fallback test (>) disagree inside play_chart.py.
L-F1-017 (tip) | G1 | visible: run outcome, unshown | rec: owner map | why: at main's tip the engine also pays a chord strictly after the end when the same-pad order forces it (forced_sp_points, scoring.cpp:192-232, fed into paid_by_sp at replay.cpp:203-209), so Hydra's in_sp is true there while the compare's game side tests the earliest planned press against the game's stored end; no engine function answers what the game pays.
L-F1-018 | G3 | visible: none | rec: no change | why: the player's read-range test and the schedule's read_low/read_high both count both ends as inside, so they agree.
L-F1-019 | G2 | visible: none | rec: no change | why: end_at_lead_ms places an end moved by a press on a fractional tick and plusmeasure places an end for a chord's own whole tick; the engine has no function that places an end from a moved press, and at lead 0 both give the stored end.
L-F1-020 | G2 | visible: none | rec: drop | why: the verifier found the engine has no second answer to the same input, so the finder's sub-tick split does not hold.
L-F1-021 | G2 | visible: none | rec: no change | why: the tick version and the moment version of the steady-span walk answer the same question over one change list and no row disagrees.
L-F1-022 | G2 | visible: none | rec: no change | why: ticks_at turns a count position into a tick and tick_after adds whole measures to a whole tick; different questions, and end_at_lead_ms needs the fractional one.
L-F1-023 | G2 | visible: none | rec: no change | why: with timing the lead's end shift comes from end_at_lead_ms and without timing from ratio times lead, a path only tests reach (production sets g.timing at replay_schedule.cpp:797).
L-F1-024 | G2 | visible: none | rec: no change | why: the no-timing form stands for one steady tempo by its own comment and production never reaches it.
L-F1-025 | G2 | visible: run outcome, unshown | rec: owner map | why: across a tempo change the planned room can be negative while feasible (from squeeze_window_ends, one ratio) is true, or the reverse; the two answer neighbouring questions and the row is not run on a chart.
L-F1-026 | G2 | visible: run outcome, unshown | rec: owner map | why: the branch finds the equal-room lead by up to 200 halvings and keeps a closed steady-tempo form; inside a tempo change they give different leads, and no user words name the halving or the 200.
L-F1-027 | G2 | visible: none | rec: no change | why: the closed form for a room at zero not above zero is never placed as a press because anchor_lead_ms clamps a negative lead to 0, so it is not a second answer to a placed lead.
L-F1-028 | G2 | visible: run outcome | rec: owner map | why: the branch deletes the refusals of a lead that crosses a tempo or meter change, of a lead below zero and of a read end's span, so presses main refused are now placed; no card, plan or ruling covers it (decision-log D320 Q9 is about equal split only).
L-F1-029 | G2 | visible: none | rec: owner map | why: the branch's read-to-own-end conversion is measured from planned ends in C++ and in Python, with a stored-end fallback and a 1e-3 ms step that no ruling names; no engine owner.
L-F1-030 | G2 | visible: none | rec: owner map | why: a file with no conversion_from key uses the stored-end base in Python; only a file made by main's tool played by the branch's player reaches it.
L-F1-031 | G2 | visible: none | rec: no change | why: the tool already calls the engine's steady_spans_at_ms and owns only the combination of the two ends' ranges.
L-F1-032 | G2 | visible: none | rec: no change | why: the tool finds the step read after a chord by exact tick and refuses between steps, the engine's meter_bars_at loop answers how many bars are left for the gauge; related but not the same question.
L-F1-033 | G2 | visible: none | rec: no change | why: at a chord between two steps the tool refuses where the engine's gauge loop picks the earlier step; no chart shown where a read chord is not a step tick.
L-F1-034 | G2 | visible: none | rec: call step_end_at_lead_ms (src/core/squeeze_rating.cpp:44) | why: the engine function that pairs a step with its anchor and end has no caller, and the tool rebuilds the same pair by hand at five calls.
L-F1-035 | G3 | visible: run outcome, unshown | rec: owner map | why: at the late gem's back edge the band check and the fallback test still differ in strictness on the branch.
L-F1-036 | G3 | visible: run outcome, unshown | rec: owner map | why: a read exactly on the threshold gets an empty band from moved_band and no fallback from the other test.
L-F1-037 | G1 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: the schedule uses deact_tick() for press timing and the end band and window_end_tick() for the chord row's ends_sp, so for a squeeze-out chord X before D the file names two ends; the engine itself holds both functions with comments for two questions, so the main session must check how the ruling applies.
L-F1-038 | G1 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: for a squeeze-out before D the chord row says Star Power ends on X while the end judgement measures from D; same case as F1-037.
L-F1-039 | G2 | visible: run outcome, unshown | rec: owner map | why: with several squeezes on one anchor the tool applies the largest equal-room lead to all of them and does not check each squeeze's own rooms (two squeezes at 20 and 35 ms both use 35).
L-F1-040 | G2 | visible: run outcome | rec: owner map | why: the lead-crossing refusal was added on main 2026-11-08 and removed on the branch 2026-11-25 with no user words on record; a lead crossing a change is refused on main and accepted on the branch.
L-F1-041 | G2 | visible: none | rec: call step_end_at_lead_ms (src/core/squeeze_rating.cpp:44) | why: the step form of the end-at-lead function has no caller; every reader uses the tick form.
L-F1-042 | G2 | visible: none | rec: no change | why: a test checks the end at a lead equals ratio times lead inside a steady span; test coverage only.
L-F1-043 | G2 | visible: run outcome, unshown | rec: no change | why: for a press time below 0 ms end_at_lead_ms runs the opening tempo backwards (the clock is below zero through the lead-in, D325) while display_tick_at_ms draws tick 0; they answer where the game's clock is versus which tick to draw.
L-F1-044 | G2 | visible: none | rec: no change | why: inside src only end_at_lead_ms places a sub-tick end and the search places whole ticks; the tool's two other placements answer a different question.
L-F1-045 (tip) | G1 | visible: run outcome, unshown | rec: call core::paid_by_sp (src/core/backend_value.h:72-76) | why: at tip the engine pays a chord above the moved end when it is a squeezed-in chord or an earlier same-pad note (counted_without_squeeze through forced_sp_points, backend_value.h:43-46), while the tool's ms test (c.ms <= moved_end) says not paid; the engine owner now takes the forced argument.
L-F1-046 | G2 | visible: none | rec: no change | why: history only; the equal-room formula traces to two commits and quotes the user's split-equally words, the halving has none.
L-F1-047 | G3 | visible: none | rec: no change | why: two functions share the name end_band and do different jobs.
L-F1-048 | G2 | visible: none | rec: fix doc | why: the squeeze-ratio header leaves out step_transfer_scale, which the tool calls.
L-F1-049 | G1 | visible: none | rec: no change | why: the TypeScript scheduler holds no Star Power end rule, only end_read_after and the retime.
L-F1-050 | G1 | visible: none | rec: no change | why: the ch_mcp tools print or pass an end but hold no end rule.
L-F1-051 | G5 | visible: none | rec: fix doc | why: the Clone Hero page cites kFrameMs and kJudgeEarlyMs in replay_schedule.cpp, which holds neither.
L-F1-052 | G1 | visible: none | rec: fix doc | why: the Clone Hero page names SongTiming::sp_end_ms and activation_initial_end_times at places that do not hold them.
L-F1-053 | G2 | visible: none | rec: fix doc | why: the Clone Hero page cites plusmeasure at line 320 or 326; it is at 326 on main and 333 on the branch.
L-F1-054 | G2 | visible: none | rec: fix doc | why: comments cite the removed schedule-ratios plan by design-point numbers that no longer match.
L-F1-055 | G2 | visible: none | rec: no change | why: two ways in one file turn an early-by-x into an end, and a third turns a press into a sign; no differing answer shown.
L-F1-056 | G2 | visible: none | rec: fix doc | why: two scan-rule why texts name end_shift_ms as the shift's owner.
L-F1-057 | G3 | visible: none | rec: no change | why: the branch adds 137 lines to the play-chart test file; no claim to check.
L-F1-058 | G5 | visible: none | rec: fix doc | why: the page still cites kFrameMs, which the branch does not have either (no verifier covered it).
L-F1-059 | G1 | visible: none | rec: fix doc | why: the page names SongTiming::sp_end_ms at timing.cpp line 340, a name the branch does not have (no verifier covered it).
L-F1-060 | G2 | visible: none | rec: no change | why: a main comment cites the removed plan through a git show commit and the pointer works.
L-F1-061 | G2 | visible: none | rec: no change | why: a branch merge commit has a subject about a tempo-change lead and a body of trailers only.
L-F1-062 | G2 | visible: none | rec: fix doc | why: the developer doc names end_at_lead_ms and nothing names step_end_at_lead_ms.
L-F2-001 | G3 | visible: none | rec: call chord_sides_ms (src/core/note_window.cpp:61) | why: the tool rebuilds each chord's window side from its own copy of the chord times though the engine's chord list already holds the same sides.
L-F2-002 | G3 | visible: none | rec: owner map | why: C++, Python and TypeScript each decide whether a time on a window or band edge counts as inside and no engine function makes that call; no input shown where they differ except F2-003.
L-F2-003 | G3 | visible: run outcome, unshown | rec: owner map | why: with the own end exactly on a late gem's back edge the C++ comments and moved_band say the band is empty and paid inside, but the Python fallback test (strictly after) does not fire, so the gem goes out late with no band.
L-F2-004 | G4 | visible: none | rec: call same_pad and hit_before (src/core/pad_order.h) | why: the far-press refusal uses its own pad test and walk instead of the engine's one home of TM-50; they differ only for a red or kick note with a cymbal flag, which is out of scope.
L-F2-005 | G4 | visible: none | rec: drop | why: the verifier found the three pad tests agree on every input it checked.
L-F2-006 | G4 | visible: none | rec: fix doc | why: page 03 says Hydra has no owner for TM-50 in src/ while pad_order.h says it is the one home.
L-F2-007 | G3 | visible: none | rec: fix doc | why: the schedule's two fallback comments cite plan question 3 and describe a squeeze-in fallback (press at kPressLeadMs early) the code does not do (aim 0.0 at the chord's own time); no later session or ruling answers it.
L-F2-008 | G4 | visible: none | rec: owner map | why: no engine function owns the player's press order for the gems of one chord (activating gem first, then lowest multiplier first), and how the game orders gems in one frame is unread (SC-38).
L-F2-009 | G3 | visible: none | rec: owner map | why: the branch's floor makes a press wait until an earlier same-pad press is judged, and the C++ schedule and the Python player each cut the band with their own empty-band rule.
L-F2-010 | G3 | visible: none | rec: drop | why: the verifier found no input where both answer differently; the C++ plan-time refusal and the Python run-time empty band are different inputs.
L-F2-011 | G4 | visible: none | rec: drop | why: the schedule's Pad pair and the engine's same_pad agree on every note checked.
L-F2-012 | G3 | visible: none | rec: drop | why: the floor walk and the far-press check give the same final answer (refused).
L-F2-013 | G3 | visible: none | rec: no change | why: the far-press refusal's two edge tests lean opposite ways but are one strictness shown twice.
L-F2-014 | G2 | visible: none | rec: no change | why: the chain of moved presses and the squeeze split each answer their own quantity (equal room for a chain, equal split for one squeeze).
L-F2-015 | G1 | visible: run outcome, unshown | rec: owner map | why: a chord exactly on an activation's press time is inside by tick in the engine and outside by strict ms in the tool, and a chord 0 to 3 ms after the end is a counted backend in the engine but not judged_inside; the leeway part is a backend rule per the ruling, the start edge has no ruling.
L-F2-016 (tip) | G6 | visible: run outcome, unshown | rec: call core::backend_row_value (src/core/backend_value.h:53-59) | why: at tip the engine prices a forced chord after the end by forced_sp_points (only the forced notes' sp, scoring.cpp:192-232), so the tool's sum of full sp_points differs for a forced chord as well as for the squeezed-out chord and after.
L-F2-017 | G2 | visible: none | rec: no change | why: the branch adds two engine helpers for where an SP end lands when a press moves; no differing answer claimed or tested.
L-F2-018 | G4 | visible: none | rec: fix doc | why: page 03's TM-50 line says no owner in src/ and pad_order.h says it is the one home.
L-F2-019 | G4 | visible: none | rec: fix doc | why: same two claims about where TM-50 lives in Hydra as F2-018.
L-F2-020 | G4 | visible: none | rec: out of scope | why: the pad tests agree for every chart note and differ only for a red or kick note with a cymbal flag, the lefty-flip case the user put out of scope.
L-F2-021 | G4 | visible: none | rec: out of scope | why: the row's verdict is out of scope (red or kick note with a cymbal flag).
L-F2-022 | G4 | visible: none | rec: owner map | why: the engine's lane_bit throws on a note with no lane and the tool never asks; no input shown where a chart has such a note.
L-F2-023 | G3 | visible: run outcome, unshown | rec: owner map | why: own end exactly on a late gem's back edge: the C++ comment and moved_band (>=) say empty, but the fallback test (>) does not fire, so the press is aimed at the window's last frame with no_frame_in_band.
L-F2-024 | G3 | visible: run outcome, unshown | rec: owner map | why: at the exact back edge the C++ comment says the band is empty and the gem goes inside while the Python fallback leaves the gem late.
L-F2-025 | G3 | visible: run outcome, unshown | rec: owner map | why: inside one Python file moved_band treats an equal own end as no room (>=) and the fallback test treats an equal read end as room left (>).
L-F2-026 | G3 | visible: run outcome, unshown | rec: owner map | why: when a floor reaches the window's back edge three Python paths answer differently and _after_floor raises.
L-F2-027 | G3 | visible: none | rec: owner map | why: the three Python answers differ on a floor at or past the back edge, but a schedule-written file cannot reach it because the C++ refuses first.
L-F2-028 | G3 | visible: run outcome, unshown | rec: owner map | why: for a floor below the planned band's end but at or past the read-moved band's end the C++ refuses at schedule time only against the planned band and Python plays after the floor with no_frame_in_band.
L-F2-029 | G1 | visible: none | rec: no change | why: the tool's ms test for a press paid inside an activation agrees with the engine's tick tests at both edges; the one open input is a chord between a squeezed-out chord and deact_tick in pay_changes.
L-F2-030 | G1 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: the tool's span ends at deact_tick() plus the shift while the engine says the end as played is window_end_tick(); they differ when the squeezed-out chord is at or before deact_tick().
L-F2-031 | G1 | visible: none | rec: call core::paid_by_sp_walk (src/core/backend_value.h:28) | why: the tool's judged_inside is the only ms-level copy of the pay test while the engine has an ms form of it.
L-F2-032 | G1 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: inside replay_schedule.cpp one set of windows takes its end from deact_tick() and another from window_end_tick(); the same case as F2-030.
L-F2-033 | G2 | visible: none | rec: no change | why: a check that the first-wave rows, quotes and approvals match their texts; the approvals are button labels with no filed ruling.
L-F2-034 | G5 | visible: none | rec: fix doc | why: the Python player's 240 s cap comment says no ruling sets it, but decision-log D272 item 3 does.
L-F2-035 | G3 | visible: none | rec: owner map | why: the TypeScript picker drops a later press group past its window's back edge and keeps one exactly on it; one more copy of the edge rule, no differing answer shown.
L-F2-036 | G3 | visible: none | rec: owner map | why: Python, C++ and TypeScript each build the same plain press band from the same window edges and agree by reading.
L-F2-037 | G3 | visible: none | rec: no change | why: single home: the kit tool copies band and window fields into the agent's entry and decides nothing.
L-F2-038 | G3 | visible: none | rec: no change | why: single home: the after-pass loops pass the floor only for presses that have one and moved chords are still checked.
L-F2-039 | G3 | visible: none | rec: no change | why: single home: the comment that the schedule never writes a floor at or past the back edge is true for written files.
L-F2-040 | G3 | visible: none | rec: no change | why: single home: the branch does not change the TypeScript picker, so the floor reaches it only through the Python band.
L-F2-041 | G4 | visible: none | rec: fix doc | why: the branch's comments cite TM-50 by name in seven places, not three, and none cites a line.
L-F2-042 | G4 | visible: none | rec: no change | why: single home: a fourth pad table in the game tools names lanes for reply text and decides no press.
L-F2-043 | G6 | visible: message | rec: owner map | why: the reply text credits points between presses to the latest declined chord not yet credited, a rule about who earned points held in a text builder with no engine owner.
L-F2-044 | G5 | visible: message | rec: owner map | why: the order reply prints "then ... the frame after" though the frame step belongs to the picker and the keys route has no frame step.
L-F2-045 | G5 | visible: none | rec: no change | why: anchor_aim_ms below zero means early and a probe's lead is positive when early; different fields with opposite signs.
L-F2-046 | G3 | visible: none | rec: no change | why: single home: the _after_floor docstring is made true for written files by the C++ refusal.
L-F3-001 | G8 | visible: message | rec: owner map | why: the schedule file and several tool lines count the first activation as 0 while the screen (preview_view.cpp:803, pb_text.cpp:84, paths_tab.cpp:309) and sp_tools.py:568 count it as 1.
L-F3-002 | G8 | visible: message | rec: owner map | why: one ch_sp_compare reply mixes the game's activations counted from 1 with the schedule's counted from 0, and the same number need not name the same activation.
L-F3-003 | G8 | visible: message | rec: owner map | why: the schedule file and the player's messages count an activation from 0 while the screen counts it from 1.
L-F3-004 | G8 | visible: message | rec: owner map | why: the compare tool's "path activation" line counts from 1 (sp_compare.py:616) and the player's line for the same activation from 0 (play_chart.py:325).
L-F3-005 | G8 | visible: message | rec: owner map | why: on one command line --index N picks a path from 0 beside activation numbers the same tools count from 0 or 1.
L-F3-006 | G6 | visible: run outcome, unshown | rec: carry out multiplier_shown | why: the compare tool redoes the Star Power doubling and accepts {2m, 2m'} per chord (plus both neighbours) while the engine stores one shown multiplier (2m') per chord and the score file the tool reads leaves it out; whether the game reads 2x on the chord just after SP ends needs a live run.
L-F3-007 | G6 | visible: none | rec: carry out multiplier_shown | why: the doubling is applied twice, in C++ and in Python, and the two agree.
L-F3-008 | G6 | visible: run outcome, unshown | rec: carry out multiplier_shown | why: the engine keeps one shown multiplier per chord while the tool accepts up to six values, so it passes values the engine does not show.
L-F3-009 (tip) | G1 | visible: run outcome, unshown | rec: call core::paid_by_sp (src/core/backend_value.h:72-76) | why: at tip a chord after the end by any ms is paid when the same-pad order forces it (counted_without_squeeze, backend_value.h:43-46; replay.cpp:202-209), so the +3 ms edge no longer has every home saying not paid; the 3 ms leeway part still falls under the ruling at code-and-engine.md:12, the forced pay is a separate rule with no ruling.
L-F3-010 | G1 | visible: none | rec: call core::after_sp_end (src/core/backend_value.h:34) | why: the schedule writes the end edge for itself and never calls the engine's end functions; no input differs at -1, 0, +1 or +3.
L-F3-011 | G1 | visible: none | rec: owner map | why: the Python player rebuilds its moved bands with the same edge rules and agrees.
L-F3-012 | G1 | visible: none | rec: owner map | why: the TypeScript press picker states the same edge a fourth time and agrees.
L-F3-013 | G1 | visible: none | rec: no change | why: the compare's game side asks which chord the game paid by its first press time (earliest_ms), while the engine asks which chord Hydra pays; no differing input shown.
L-F3-014 | G6 | visible: none | rec: no change | why: the schedule refuses a squeezed-out chord whose late gem pays below an inside gem, taking those multipliers from the engine; every table row holds.
L-F3-015 | G1 | visible: none | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("the 3ms rule is for whether a backend is included in the optimal score or uncounted") | why: a judge time 0 to 3 ms after the end is paid in the stored in_sp (leeway) but false in judged_inside and paid_by_sp_walk; that is the leeway, not a second end.
L-F3-016 | G1 | visible: none | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("the 3ms rule is for whether a backend is included in the optimal score or uncounted") | why: the engine's walk test and judged_inside both test at-or-before the end and differ only in the 0 to 3 ms leeway case.
L-F3-017 | G1 | visible: none | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: the branch's span ends at the deactivation node while the engine's window end (used by ends_sp) can be another node for a squeeze-out; the verifier found no chord where this changes the overage output.
L-F3-018 (tip) | G6 | visible: run outcome, unshown | rec: call core::backend_row_value (src/core/backend_value.h:53-59) | why: at tip backend_row_value returns forced_sp_points for a chord the offset does not count, a sum of only the forced notes' sp, which pay_changes' full sum of note.sp_points does not model.
L-F3-019 (tip) | G6 | visible: run outcome, unshown | rec: call core::backend_row_value (src/core/backend_value.h:53-59) | why: at tip the engine's price has a forced term, so ordinary-chord agreement with the branch's sum holds only where nothing is forced.
L-F3-020 | G6 | visible: none | rec: call core::backend_row_value (src/core/backend_value.h) | why: the branch's docs say the points value is the engine's price but the code never calls the pricing function.
L-F3-021 | G1 | visible: run outcome, unshown | rec: owner map | why: a chord judged exactly at an activation's start_ms is outside on the branch (strict ms test) while the engine opens the window at the activation chord's tick, inclusive.
L-F3-022 | G1 | visible: run outcome, unshown | rec: owner map | why: same start-edge case as F3-021: engine tick order versus the branch's strict judged-time test.
L-F3-023 | G1 | visible: none | rec: no change | why: the span's end is the deactivation tick plus the anchor's shift (where the press will land) while stored paid_by uses the deactivation tick alone (where Hydra's path paid); they answer planned versus paid.
L-F3-024 | G1 | visible: none | rec: ruling applies docs/agents/rulings/code-and-engine.md:12 ("there should never be two different answers for where star power ends. ever.") | why: the same deact_tick() versus window_end_tick() case as F3-017.
L-F3-025 | G8 | visible: message | rec: owner map | why: the branch's overage rows number an activation from 0 while the screen says "Activation 1".
L-F3-026 | G8 | visible: message | rec: owner map | why: the file counts from 0 and the screen from 1, and the branch adds another 0-based use, overage[].activation.
L-F3-027 | G8 | visible: message | rec: owner map | why: inside sp_tools.py the same first activation prints as 0 on the schedule-based lines (:543, :551) and 1 on the sp_compare line (:568).
L-F3-028 | G6 | visible: none | rec: no change | why: single home: the branch writes overage and overage_points into the schedule file and nothing reads them.
L-F3-029 | G1 | visible: none | rec: call core::paid_by_sp_walk (src/core/backend_value.h:28) | why: the older rule and the branch's spans check the same chord against the same end with the same edge in two separate copies.
L-F3-030 | G6 | visible: none | rec: carry out multiplier_shown | why: the score file leaves out the engine's shown multiplier so the compare tool multiplies by the Star Power factor itself; the branch changes nothing here.
L-F3-031 | G8 | visible: message | rec: owner map | why: the run tool's refusal says "path 0 of <file>" for a dump file's first entry and Path Builder says "path 1 of <file>"; whether the store's rank 1 is the same path is open.
L-F3-032 | G8 | visible: message | rec: owner map | why: the run tool's "path 0" for a dump file's first entry and the store's "rank 1" for the best kept path name the base differently.
L-F3-033 | G8 | visible: message | rec: owner map | why: over the same dump-file array the run tool names entry 0 "path 0" and Path Builder names it "path 1".
L-F3-034 | G8 | visible: message | rec: owner map | why: the "ready for activation" line prints the schedule's 0-based index; the ruling at clone-hero.md:59 keeps the line (example "ready for activation 2") without fixing the number's base, so it does not name both sides.
L-F3-035 | G8 | visible: message | rec: owner map | why: one tool file prints the first activation as 0 on the ready line and 1 on the "activation N at" line.
L-F3-036 | G8 | visible: message | rec: owner map | why: the plan's rule says the screen's number is used everywhere and the file's number is written "file index N", but the ready line prints the file's number with no label (second activation prints 1, not 2).
L-F3-037 | G6 | visible: run outcome, unshown | rec: owner map | why: the schedule decides a squeezed-out chord's refusal from the multipliers of the gems it sends while the engine decides which gems are late and whether the whole chord straddles a multiplier step; the plan's question 5 answer was not read.
L-F3-038 | G6 | visible: none | rec: owner map | why: the tool answers "does the late gem pay below an inside gem" from per-note multipliers while the engine owns the "chord straddles a step" answer; a multiplier question, not a second SP end.
L-F3-039 | G6 | visible: run outcome, unshown | rec: call core::backend_row_value (src/core/backend_value.h) | why: a plain chord after the squeezed-out chord pays 0 in the engine but pay_changes writes into_sp with the full sum when a move puts it inside a span; whether such a chord can be judged at or before the end is not settled.
L-F3-040 | G6 | visible: none | rec: call core::backend_row_value (src/core/backend_value.h) | why: for a moved-out squeezed-out chord the branch writes the full sum while the engine loses only sqout_sp_points; not reached by reading.
L-F3-041 | G7 | visible: none | rec: owner map | why: compare_scorestats.py adds three engine fields itself to make a notes total and compares it with the game's earned figure; whether the engine has a function for that total is open.
L-F3-042 | G7 | visible: none | rec: no change | why: single home: compare_scorestats.py counts the engine's activation list as a plain count.
L-F3-043 | G7 | visible: none | rec: no change | why: the compare tool reads kStarPowerMultiplier out of timing.h with a regex and raises if the line moves, so it cannot drift.
L-F3-044 | G1 | visible: none | rec: no change | why: single home: the Python player copies each chord's ends_sp and never reads it.
L-F3-045 | G7 | visible: none | rec: no change | why: a process note about a shared scratch file, not a code claim.
L-F3-046 | G6 | visible: none | rec: carry out ChordScoreRow::sp | why: ReplayChord has no chord-level full Star Power value and two places rebuild one from notes while the engine's number is ChordScoreRow::sp.
L-F3-047 | G6 | visible: none | rec: call core::backend_row_value (src/core/backend_value.h) | why: the pay_changes header names core::backend_row_value as its price but the code never calls it.
L-F3-048 | G6 | visible: none | rec: no change | why: pay_changes would return 0 on a scores_only replay but no caller reaches it today.
L-F3-049 | G8 | visible: none | rec: no change | why: the ruling at clone-hero.md:59 gives the example "ready for activation 2" without fixing the number's base.
L-F3-050 | G8 | visible: none | rec: drop | why: the verifier found a 1-based use of the same word "path" over the same entries (Path Builder), so the finder's "no other use" does not hold.
L-F3-051 | G6 | visible: none | rec: carry out ChordScoreRow::sp | why: ReplayChord carries no chord-level Star Power value, pay_changes sums the notes' sp_points, and ChordScoreRow::sp is the engine's number.
L-F3-052 | G6 | visible: none | rec: no change | why: the schedule's late set and the engine's price both go through sqout_pays_outside, so they cannot differ on the set.
L-F4-001 | G7 | visible: none | rec: call Song::note_count and Song::sp_phrase_count | why: the compare tool recounts gems and phrase ends from the score JSON rows while the engine already has both counts, and they agree at every input tried.
L-F4-002 | G7 | visible: run outcome, unshown | rec: carry out speed_percent and chartmode (already in the score JSON, never read by the tool) | why: nothing checks that Hydra's score was worked out for the speed and difficulty the game played, so a mismatch shows only as a different score or count in the compare pass line.
L-F4-003 | G7 | visible: none | rec: no change | why: single home: the compare judges a run by exact equality and no second home answers it.
L-F4-004 | G7 | visible: none | rec: drop | why: final.total and cum_onscreen_total agree at the song's end, so the finder's split does not hold.
L-F4-005 (tip) | G1 | visible: run outcome, unshown | rec: carry out paid_by (the replay stores it, the compare reads only in_sp and a tick range) | why: at tip the engine's last paid chord can be after deact_tick by more than the leeway when the same-pad order forces it (replay.cpp:198-210, backend_value.h:43-46), and the tool excludes a chord past deact_tick and includes a chord another overlapping window pays.
L-F4-006 (tip) | G1 | visible: run outcome, unshown | rec: carry out paid_by (the replay stores it, the compare reads only in_sp and a tick range) | why: at tip counted_without_squeeze gained a forced_sp_points term, so the engine's last paid chord can be later than the leeway after deact_tick, while the tool stops at the deactivation node.
L-F4-007 | G1 | visible: run outcome, unshown | rec: carry out paid_by (the replay stores it, the compare reads only in_sp and a tick range) | why: the tool counts a chord as inside when any window marks it in_sp while the engine's paid_by names which window paid it.
L-F4-008 | G1 | visible: none | rec: no change | why: single home: the game's end chord is taken from press times and has no second home to compare with.
L-F4-009 | G7 | visible: none | rec: no change | why: single home: fixed time windows of 100 ms and 150 ms in sp_compare, one value serving five questions.
L-F4-010 | G7 | visible: none | rec: no change | why: the 100 ms value serves five questions and the end-chord check compares by identity; they answer different questions (when the flag dropped versus which chord was last paid).
L-F4-011 | G6 | visible: run outcome, unshown | rec: carry out multiplier_shown | why: the multiplier check accepts the game's value if it matches this chord or the chord before or after, which may hide a real one-chord-off error; the engine keeps one shown value per chord.
L-F4-012 | G6 | visible: run outcome, unshown | rec: carry out multiplier_shown | why: the tool accepts several candidate values per chord (multiplier and multiplier_after, each doubled or not, from three chords) while the engine gives one shown value per chord.
L-F4-013 | G7 | visible: none | rec: carry out the path's meter record | why: the phrase-rise check works out from the game's rows whether the meter was already full while the engine keeps a meter record the score JSON does not carry; the tool gives a Note or FAIL per case.
L-F4-014 | G7 | visible: run outcome, unshown | rec: owner map | why: two phrase-end chords a few ms apart can take each other's meter rise depending on the loop's order; no real case found.
L-F4-015 | G7 | visible: none | rec: no change | why: single home: the activation check pairs the game's k-th activation with the path's k-th by position, so one extra game activation shifts every later pair.
L-F4-016 | G7 | visible: none | rec: no change | why: single home: the per-chord score step check is reached only by tests and the command line, not by ch_compare or ch_sp_compare.
L-F4-017 | G7 | visible: run outcome, unshown | rec: carry out cum_onscreen_total | why: the tool takes a chord's points as the change in cum.total while the engine's cum_onscreen_total withholds a solo's bonus until the solo's last chord, so the steps differ on a solo chord.
L-F4-018 | G7 | visible: run outcome, unshown | rec: owner map | why: one run's pass is split across score_compare.report (chord steps) and compare_scorestats.compare (counts), with no single pass line for both.
L-F4-019 | G7 | visible: run outcome, unshown | rec: owner map | why: sp_max requires a full meter of 30 times the chart resolution, a game constant copied into the tool with the caller supplying the resolution; the verifier found no engine value for it.
L-F4-020 | G7 | visible: none | rec: no change | why: single home: the run-end check passes only on the stop word "done" and all homes read the same word.
L-F4-021 | G7 | visible: run outcome, unshown | rec: owner map | why: the ready line prints Hydra's ready time beside the game's first-ready row and gives no pass or fail, so sp_compare has no answer to whether the meter was ready when Hydra says.
L-F4-022 | G7 | visible: none | rec: call whole_window_ms (named on page TM-21) | why: the window probe holds typed 171.4313 and 96.2932 where the engine's formula gives 171.4313075014281 and 96.29316724107123; the probe's 0.01 ms tolerance covers the gap.
L-F4-023 | G7 | visible: none | rec: fix doc | why: D332 says pressed_input_hit stays for watch_window.py but its one live caller is sp_compare._points_landed_row.
L-F4-024 | G5 | visible: message | rec: owner map | why: a zero-ms press reads "0 ms early" in the probe and "0.0 ms late" on the anchor line; no comment gives a reason.
L-F4-025 | G5 | visible: message | rec: owner map | why: the probe and the anchor line name an offset of exactly zero ms with different words ("early" and "late").
L-F4-026 | G5 | visible: none | rec: no change | why: single home: the edge probe holds one rounding tolerance and judges nothing.
L-F4-027 | G7 | visible: run outcome, unshown | rec: owner map | why: compare_scorestats' command line builds run settings when three of the four are given while ch_compare needs all four or none, and its main does not catch a bad player index's ValueError.
L-F4-028 | G7 | visible: message | rec: owner map | why: ch_compare prints "compare failed" with no verdict on an OSError, ValueError, KeyError or TypeError, so a reader scanning for "fail" sees only that line.
L-F4-029 | G6 | visible: none | rec: no change | why: sp_compare reads kStarPowerMultiplier out of timing.h with a regex and raises if the line moves, so it is a second path to one value, not a copy.
L-F4-030 | G7 | visible: none | rec: fix doc | why: _points_landed_row uses pressed_input_hit for the last chord though D332 says a press is no longer called a hit on a score rise.
L-F4-031 | G7 | visible: message | rec: owner map | why: _check_phrase_rises indexes the schedule's reach by chord index with no check, so a missing phrase-end chord shows "compare failed: KeyError".
L-F4-032 | G7 | visible: none | rec: no change | why: single home: sp_compare.compare raises ValueError with no chart resolution and its main makes --resolution required.
L-F4-033 | G7 | visible: none | rec: carry out kWindowBackMs | why: two watch-window tools count hits within a typed 85 ms, a second copy of the engine's kWindowBackMs.
L-F4-034 | G7 | visible: none | rec: no change | why: the watch's row-gap threshold of 50 ms is also used by the recorder's stall count; the plan recommended 50 and the user's bulk yes names no value.
L-F4-035 | G7 | visible: message | rec: no change | why: single home: _gap_line says "song length not known: every row counted" when the end is unknown.
L-F4-036 | G7 | visible: none | rec: no change | why: watch_window prints "Marker notes (100 ms gaps)" as fixed text and no code checks it against probe_songs.
L-F4-037 | G7 | visible: none | rec: no change | why: the live watch reads and prints the game's window sizes; the live guard is process.check_normal_constants with a 0.5 ms tolerance and window_verdict has no caller outside tests.
L-F4-038 | G7 | visible: none | rec: fix doc | why: the timing page's TM-23 says no owner in src/ for the game's stored window fields while whole_window_ms (TM-21) computes the whole-window values.
L-F5-001 | G5 | visible: run outcome, unshown | rec: owner map | why: the kit route judges a press two frame steps after its write (JUDGE_FRAMES = 2) and the keys route adds no delay; no engine owner or ruling sets the 2.
L-F5-002 | G5 | visible: run outcome, unshown | rec: owner map | why: how long after a write a press is judged is two frame steps on the kit route and zero on the keys route.
L-F5-003 | G5 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/clone-hero.md:21 ("In the new design a press goes down on the first frame whose clock is at or past its time") | why: the kit route fires on the frame whose predicted judge time (clock plus two steps) is nearest at_ms, so one step before at_ms it fires where the ruling waits.
L-F5-004 | G5 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/clone-hero.md:21 ("In the new design a press goes down on the first frame whose clock is at or past its time") | why: one step before at_ms the ruling waits and the code fires.
L-F5-005 | G5 | visible: run outcome, unshown | rec: ruling applies docs/agents/rulings/clone-hero.md:21 ("In the new design a press goes down on the first frame whose clock is at or past its time") | why: the keys route fires on the first clock read at or past its target as the ruling says and the kit route fires a step earlier.
L-F5-006 | G5 | visible: message | rec: owner map | why: the row-note word no_frame_in_band is written for two events, the picker finding no frame in the band and the player sending the press with no band after a read end emptied it.
L-F5-007 | G5 | visible: message | rec: owner map | why: the one word covers the picker's flag and the player's flag, which are different causes.
L-F5-008 | G5 | visible: run outcome, unshown | rec: owner map | why: the kit route tests a predicted judge time against the head's and each later group's window and the keys route tests the raw clock against the head's window only; a time exactly on the back edge is inside on both.
L-F5-009 | G5 | visible: run outcome, unshown | rec: owner map | why: a later group read after its window's back edge while its head was sent in time is dropped by the kit route and sent by the keys route.
L-F5-010 | G5 | visible: run outcome, unshown | rec: owner map | why: at a clock read of the back edge minus one step the kit route predicts past the edge and drops the press while the keys route sends it.
L-F5-011 | G5 | visible: run outcome, unshown | rec: owner map | why: three places time a later group in a chord (kit route, older kit handler, keys route) with three frame rules; whether a live run reaches the older handler is open.
L-F5-012 | G5 | visible: run outcome, unshown | rec: owner map | why: the kit route puts a later group a frame after the previous one while the keys route sends it on the next clock read, possibly in the same game frame.
L-F5-013 | G5 | visible: run outcome, unshown | rec: owner map | why: a later group on a pad an earlier press still holds is waited for by the kit route and sent unchecked by the older kit handler and the keys route.
L-F5-014 | G5 | visible: run outcome, unshown | rec: owner map | why: the kit route keeps a pad busy for two game frames after each press (KIT_HOLD_FRAMES = 2) and the engine's schedule has no hold rule, so it can ask for two presses closer than the pad can be pressed.
L-F5-015 | G5 | visible: none | rec: owner map | why: the stop checks are written once in Python and once in TypeScript with shared numbers and agree at the boundaries.
L-F5-016 | G5 | visible: none | rec: owner map | why: the same two stop checks in two languages with shared numbers, no differing boundary found.
L-F5-017 | G5 | visible: none | rec: no change | why: the held-clock test (strict) asks whether the clock stood still while frames came and the silent-game test (at the limit) asks whether no frame came.
L-F5-018 | G5 | visible: run outcome, unshown | rec: owner map | why: the start skip reads the first raw clock on the keys route and the first frame's clock on the kit route, which differ by up to a frame, so a press within one frame of the 150 ms edge can differ.
L-F5-019 | G5 | visible: none | rec: fix doc | why: the comment says no ruling sets the 240 s run cap but decision-log D272 item 3 does.
L-F5-020 | G4 | visible: none | rec: owner map | why: five tables map each pad to a lane or key name and a separate function sets pad strengths copied from the game's bot and MIDI handler, because the engine has no velocity or threshold.
L-F5-021 | G4 | visible: none | rec: owner map | why: the Lane and NoteColor numbering differ (Green 0 and Kick 4 versus Kick 1 and Green 5) and are joined by _KEY_FOR_PAD and by spelling; no differing result for in-scope pads.
L-F5-022 | G6 | visible: none | rec: no change | why: Hydra's engine pays no dynamics difference from a press (SC-14) while pad_axis copies the game's strengths; an open item recorded in SC-14, not a pad-map split.
L-F5-023 | G5 | visible: run outcome, unshown | rec: owner map | why: the engine writes a list of reads per chord that can hold two and the player refuses any chord with two reads, and a missing speed_percent plays at 100 in one place and refuses in another.
L-F5-024 | G5 | visible: run outcome, unshown | rec: owner map | why: a chord that is the read chord for two activations gets two reads from the engine and a refusal from Python; no chart shown.
L-F5-025 | G5 | visible: run outcome, unshown | rec: owner map | why: song_speed_refusal reads speed_percent with a default of 100 and load_schedule reads it with none, so a file without it plays in one and refuses in the other; decision-log D318 item 2 chose "Stop the run" for a missing key.
L-F5-026 | G5 | visible: none | rec: carry out kNormalSpeedPercent (src/core/model.h:133) | why: the 100 default is a second copy of the engine's kNormalSpeedPercent and the same file holds a third copy as GAME_DEFAULT_SONG_SPEED.
L-F5-027 | G5 | visible: run outcome, unshown | rec: owner map | why: for a declined chord that keeps no gem the keys route sends nothing and the kit route sends a press with no elements that the agent refuses, which by reading refuses the whole play.
L-F5-028 | G5 | visible: run outcome, unshown | rec: owner map | why: the keys route filters out a declined chord that keeps no gem and the kit route does not; the kit route's answer is a refused play.
L-F5-029 | G3 | visible: run outcome, unshown | rec: owner map | why: the file refuses a chord whose floor is at or past the band's end and the player plays the same press strictly after the floor with no_frame_in_band, or raises ValueError at the window's back edge.
L-F5-030 | G3 | visible: run outcome, unshown | rec: owner map | why: the file refuses a chord whose floor is at or past its band's end and the player plays the band strictly after the floor.
L-F5-031 | G3 | visible: run outcome, unshown | rec: owner map | why: inside the player a floor at or past the back edge raises in _after_floor but the strict branch of moved_band builds an empty band with no raise.
L-F5-032 | G2 | visible: none | rec: owner map | why: the read-to-planned-end conversion is summed in the engine file and again in the player, which keeps a plan base and a stored base chosen by a file key; within one file only one applies.
L-F5-033 | G2 | visible: none | rec: owner map | why: the player holds two conversion bases and a file key selects one; the file writes only the plan base.
L-F5-034 | G3 | visible: run outcome, unshown | rec: owner map | why: the file writes a plain fallback at aim 0.0 without the floor and the player moves it to the floor when the floor reaches the chord time.
L-F5-035 | G3 | visible: run outcome, unshown | rec: owner map | why: for a plain fallback the file says "at its own time" and the player says after the floor when the floor is at or past the chord time.
L-F5-036 | G3 | visible: run outcome, unshown | rec: owner map | why: the picker's no-frame pick for a plain-fallback press aims at the unfloored chord time and can land at or before the floor while the entry's band carries the floor.
L-F5-037 | G3 | visible: message | rec: owner map | why: the row note says no_frame_in_band for a press the player sent with a floored band even when the picker put its pick inside that band.
L-F5-038 | G3 | visible: message | rec: owner map | why: the player's "no frame" flag and the picker's flag are ORed in the report, so the word shows although the picker found a frame in the floored band.
L-F5-039 | G5 | visible: message | rec: owner map | why: a chord whose head was sent and whose later group was dropped reads "sent" in the sent line, "dropped" in the dropped list, and the command line's Dropped: count is 0 for it.
L-F5-040 | G5 | visible: message | rec: owner map | why: same later-group-dropped case as F5-039 across the sent line, the dropped list and the Dropped: count.
L-F5-041 | G5 | visible: message | rec: owner map | why: the status text decides whether the song clock jumped back by comparing row counts while the play knows the moment it restarts, and its own jump message goes to a text stream nothing reads.
L-F5-042 | G6 | visible: message | rec: owner map | why: the line naming which chord earned the points between two presses credits the latest declined chord still waiting, with no engine value behind it; whether the game grants points for the declined chord's unpressed note is open.
L-F5-043 | G5 | visible: message | rec: owner map | why: the probe line says "pressed N ms early" using the clock on the write frame while the game judges the press about two frame steps later.
L-F5-044 | G5 | visible: message | rec: owner map | why: the probe line's "pressed" is the write-frame clock while judged_ms on the same row is the game's judge time, about two steps apart.
L-F5-045 | G5 | visible: none | rec: no change | why: single home: a 10-second cap on waiting for the frame clock log, with no user decision naming the value.
L-F5-046 | G3 | visible: run outcome, unshown | rec: owner map | why: two squeeze chords on one anchor move together on one end read but the later chord's floor stays at the plan-time end, so the later press can be aimed at or before the earlier press's moved latest time.
L-F5-047 | G3 | visible: run outcome, unshown | rec: owner map | why: when the later press may be judged is answered at plan time from the earlier planned band and the earlier press's range again at play time from its moved band.
L-F5-048 | G5 | visible: run outcome, unshown | rec: owner map | why: a declined chord whose only note is the activation note is skipped on the keys route and on the kit route reaches the agent with no elements, whose refusal stops the whole play before the first press.
L-F5-049 | G5 | visible: run outcome, unshown | rec: owner map | why: whether a press with no gems is sent is answered on the keys route (not sent) and on the kit route (refused).
L-F5-050 | G5 | visible: none | rec: no change | why: kit.ts stops at exactly stall_ms of no frame (>=) and the clock-held checks stop only past it (>); two different questions.
L-F5-051 | G5 | visible: none | rec: no change | why: a held clock stops only past the limit and a silent game stops at the limit; the two answer different questions by their own comments.
L-F5-052 | G5 | visible: none | rec: no change | why: the 5 s stall and 1.0 s jump-back numbers have one home and the TypeScript side reads them from the play message.
L-F5-053 | G5 | visible: none | rec: fix doc | why: a comment says no ruling sets the 240-second run cap but decision-log D272 item 3 does.
L-F5-054 | G5 | visible: none | rec: fix doc | why: the play file's header says the press sends the gems named by kept_gems but the loader reads entry["gems"].
L-F5-055 | G5 | visible: run outcome, unshown | rec: owner map | why: a schedule file with no speed_percent is played at 100 while the loader refuses a missing key everywhere else; decision-log D318 item 2 chose to stop the run on a missing key.
L-F5-056 | G4 | visible: none | rec: out of scope | why: the docstring/KeyError difference arises only for a red or kick pad with a cymbal flag, the lefty-flip case the user put out of scope.
L-F5-057 | G5 | visible: none | rec: no change | why: single home: the agent's TypeScript holds no frame-length constant.
L-F5-058 | G5 | visible: none | rec: no change | why: single home: the kit route's drop events carry no_frame_in_band and play_in_game adds that note to a dropped row.
L-F5-059 | G5 | visible: none | rec: fix doc | why: two frame-step measurements from card 7ff4eef0 are marked for write-back to live-checks.md but already sit on the TM-55 page and live-checks.md has no LS-S1 or LS-S2 entry.
L-F5-060 | G2 | visible: none | rec: no change | why: a plan file must still carry the stored end fields for retime_from_end to run though the plan-base sum does not read them.
L-F5-061 | G3 | visible: none | rec: fix doc | why: the retime_from_end docstring still describes the old move and says nothing about the floor or the plan base.
L-F5-062 | G2 | visible: none | rec: no change | why: replay_schedule.cpp still writes the stored end pair for every press with a link and the loader reads that pair for every file.
L-F5-063 | G5 | visible: none | rec: no change | why: the "sent" line prints its count in three bases and each form names its base in words.
L-F5-064 | G5 | visible: message | rec: owner map | why: the order_lines text "the frame after" repeats the picker's rule in prose and prints for every split chord even on the keys route, which has no frame step.
L-F5-065 | G5 | visible: message | rec: no change | why: single home: two gap lines print "0.0 later" and "0 ms before" for a gap of exactly zero, which the verifier calls cosmetic.
L-F5-066 | G5 | visible: none | rec: no change | why: the frame probe's 5-second limit is the one accepted under D339 item 3.
L-F5-067 | G5 | visible: none | rec: no change | why: the frame probe's PASS line never uses the frame rate; the rate is printed for information only (D341).
L-F5-068 | G5 | visible: none | rec: out of scope | why: the row's verdict is out of scope (the frame-multiplier maximum of 25 cited to TM-54 and TM-55).
L-F5-069 | G5 | visible: none | rec: fix doc | why: the play file's header names kept_gems but load_schedule reads entry["gems"], the same on both refs.

## Counts

Rows read per ledger: F1 62, F2 46, F3 52, F4 38, F5 69, total 267.
Rows placed: 267, each exactly once (checked by id against the ledgers' headings; the per-row lines number 267).
Rows per group: G1 31, G2 49, G3 42, G4 15, G5 57, G6 25, G7 32, G8 16.
Rows per visible level: screen 0; run outcome 79 (2 shown, 77 unshown); message 33; none 155.
Rows per rec: owner map 107, no change 77, fix doc 24, call 21, carry out 16, ruling applies 11, drop 7, out of scope 4.

