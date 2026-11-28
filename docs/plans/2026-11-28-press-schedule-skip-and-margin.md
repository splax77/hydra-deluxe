# Plan: a wrong-pad press for skipped fills, a 5 ms margin near Star Power ends, and a trace of what each press took

Planner PSB2-plan, session f9168c5d-7bc2-4d96-9801-f74e80492779, 2026-11-27. It follows `docs/plans/2026-11-27-press-schedule-bands.md`, whose tasks T1 to T4 are on main. The code this plan cites was read in the main checkout, so its code citations are absolute paths.

## The short version

The last run, LS1, lost 258 notes and 17 phrases. This plan changes three things so the next run does not.

Part A. Today the schedule sends no press for the activation gem of a fill the path skips. The gem then sits unhit for one window side, and the next press on its pad hits it instead of its own note. This plan sends one extra press at the fill's chart time, on a pad no note can take. The game gives that leftover press to the fill's activation gem and does not activate.

Part B. Bands near a Star Power end get a 5 ms margin taken off both edges. The 5 ms is the user's number.

Part C. A hit trace rides along on a run. It records which note each press took, every combo break, every overhit and every activation. It is run first on LS1's own schedule, so the 7 lost phrases with no known cause can be traced before anything else changes.

Three things in this plan need the user's answer before their tasks start. Two are Owner map rows with no owner (O8 and O11). One is a split the margin opens in an earlier choice (Question 3). They are listed under Questions.

## What the user asked for

These are the user's words, as the brief quotes them. They are not yet in a rulings file or a session card (premise U1, Question 1).

1. On skipped fills: "this is actually an issue that can come up at normal speed as well, and the way to handle it is to intentionally play the wrong note when you want to skip a fill. that wrong note will satisfy the activation note's hit window"
2. On presses aimed right at an SP end: "you can just... aim for a bigger window? you dont have to cut it so close"
3. On the number: "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin"

## What LS1 showed, checked against its files

LS1's folder is `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1`. Every number below was counted from its files for this plan (rows R1 to R9). The scout scripts of the earlier session were not used as a source.

The game logged 142,078 of 142,336 notes hit, 2 excess hits, 944 of 961 phrases and 379 activations (the stats copy, row R1). The schedule plans 306 activations (row R2). So the game activated 73 times more than the plan.

The schedule marks 355 chords `declined` and leaves out one gem on each (row R2). The miss trace has 357 rows: 258 `missed` and 99 `granted` (row R3). Of the 355 left-out gems, 95 were granted, 60 were missed, and 200 have no row at all. A gem with no row was hit by some press before its window ran out (IN-104).

That fits the game's rule. A press goes to the earliest unhit note on its pad whose window holds it (TM-50). When that note is a fill's activation gem and Star Power can activate, the press activates first and then hits the gem (TM-50, FL-31). So a left-out gem that a later same-pad press reaches is hit by that press, Star Power turns on off plan, and that press's own note waits for the next press. This plan did not trace all 200 gems and 73 activations one by one. That is premise U3, and LS1 of this plan settles it.

The two excess hits are chords 32383 and 55466. Each is a squeeze-out whose green cymbal had no aim and went down on the first read inside its band. Chord 32383's cymbal was judged at 126,599.89 ms. The chord before it, 32382, has a shorter window side, so its window opened later, at 126,601.48 ms. The press came 1.59 ms before that. Chord 55466's cymbal came 3.80 ms before chord 55465's window opened (row R6). The game's press walk stops at the first chord whose window has not opened, so no press can reach a chord past it (TM-50). The cymbal's chord was past it. No note took the press, and it was an overhit (TM-71). So these two were not lost to the closeness of the edge itself. They were lost because the press came before an earlier chord's window opened.

Six more presses with no aim sit in the same spot on paper: chords 1041, 29414, 53575, 61912, 88129 and 97304. Their own window opens 13.52 to 22.55 ms before an earlier chord's. In LS1 each was judged 10.54 to 50.94 ms after that earlier window opened, so each hit (row R6). Why they went down that late was not traced; pad order is the likely reason.

## Part A: the wrong-pad press

### Which pad

The game's rule is TM-50. The press handler walks the chords whose windows hold the clock, in chart order. A note takes the press when one of its pads was pressed and the note is not yet hit or missed. After the walk, a pressed pad that no note took is a leftover. A fill's activation gem the walk saw (flag 0x800) takes the leftover when it is not already hit, Star Power can activate and the engine byte at `+0x40` is set. Otherwise the leftover is an overhit, which breaks the combo (TM-71).

So the pad must be one that no unhit note in the open windows has. Hydra has no code that answers "which pad would no note take". That is Owner map row O8, status `none`, and Question 2.

What the plan proposes, if the user allows it: a pad is free at a time when no note of any chord whose window holds that time is on it. This ignores whether such a note was already hit, so it never picks a pad a slow press could still be waiting on. On the LS1 schedule every one of the 355 skipped fills has a free pad at its chart time by this test. For 353 of them the pad stays free for the fill gem's whole remaining window. The two shortest are chord 87961 with 17.31 ms and chord 43741 with 31.85 ms (row R7).

The press goes at the fill chord's chart time, the same aim a plain note has. At that time every earlier chord's window is already open, so the walk reaches the fill chord.

### Does it activate

No, by the game's code. The leftover path hits the gem through slot 11 and never makes the slot 14 call that activates (TM-50 caveat 5, SP-20). The activating call sits only on the walk's own branch, where the pressed pad matches the gem's pad. Both blocks are labelled "Proven in the game's code". No run has shown the leftover path (TM-71). LS2 of this plan is the first, and its pass line checks it.

The path needs Star Power to be ready. If the game's Star Power has drifted from the plan and is not ready, the wrong-pad press is an overhit and the gem is a miss as well. Today that gem is only a miss. This is run cause 27.

If two activation gems are in the open windows at once, the leftover goes to the later one (TM-50 caveat 5). On this path no two skipped fills have overlapping windows, and no skipped fill is within 100 ms of an activation chord (row R7). The schedule stops and names both chords if it ever meets that case, as the user chose for presses it cannot place ("Keep the stop", Question 3 of the earlier plan).

### Why six left-out gems were missed while Star Power showed ready

The chords are 21630, 30562, 51483, 66486, 81566 and 85762. The miss handler grants a missed gem only when two tests pass: Star Power can activate, and the gem carries the activation flag. The listing shows the two tests in that order (row C14). The Star Power watch shows the first test passing: the meter read 7,200, the half mark, with Star Power off, at each of the six (row R5). So the code leaves one reading: the gems did not carry the flag, which means the game never spawned those fills.

The run supports that. Hydra planned Star Power ready 0.02 to 1,359.59 ms before each fill's deadline. In the game the meter reached 7,200 only 44.77 to 60.64 ms before each chord. Worked from the schedule's own figures (deadline = planned ready time plus the fill's `e_offset_ms`), the game's meter rose at or after every one of the six deadlines (row R5). At five of the six the plan had Star Power ready 244.62 to 1,359.59 ms before the deadline, so the game's meter was behind the plan there. The sixth (chord 30562) had 0.02 ms to spare in the plan.

No file of the run recorded the flag, so this is not proven. It is premise U2. Part C adds the note's flag word to the miss trace, and LS1 settles it.

## Part B: the 5 ms margin

The one owner of a band's edges near a Star Power end is `end_band` and `late_gem_band` in `src/core/squeeze_split.cpp` (rows O4, C5, C6). The schedule calls them and keeps no copy (rows C7 to C9). The margin goes there, as one named constant with the user's words beside it.

`end_band` today runs from the window's front edge to the end. With the margin it runs from 5 ms after the front edge to 5 ms before the end. `late_gem_band` today runs from the end to the window's back edge. With the margin it runs from 5 ms after the end to 5 ms before the back edge.

The engine reads these bands in one place: the squeeze split aims the squeezed press at its band's middle (row C10). Taking the same 5 ms off both edges leaves the middle where it was. So no squeeze's judge time moves, and nothing Hydra shows changes. Task B1 has a test for exactly that.

On the LS1 schedule the narrowest band near an end is 43.70 ms wide, so every band keeps at least 33 ms (row R8). A band narrower than 10 ms would be empty after the margin. The schedule stops and names the chord then; it invents no smaller margin.

What the margin does to the two lost presses: chord 32383's cymbal goes down no earlier than 2.89 ms after chord 32382's window opens, and chord 55466's no earlier than 0.62 ms after chord 55465's (5 ms less the 2.11 and 4.38 ms of row R6). Both are covered, the second one barely. The six other chords named above are not covered by 5 ms. That gap is Owner map row O11 and Question 3.

The margin also changes which presses have an aim. Today a press whose chart time is on or past its band's last point has no aim and goes on the first read inside its band (the user's option 3, row C8). 364 presses are like that today. With the band ending 5 ms before the end, 391 more presses have a chart time inside the last 5 ms and fall under the same rule (row R8). Whether they should go as early as possible, or aim at the band's last point 5 ms before the end, is Question 3.

## Part C: the hit trace

What already exists. `ch_trace_start` hooks the method that runs once per scored note and lines each call up with the nearest note by time. It does not read which note was hit (rows C16, C17). The miss trace inside `ch_run_chart` hooks the miss handler's entry and reads the note itself: its time, pad and state (rows C18, C19). It sees no combo break that does not come from a miss (IN-104). `ch_sp_compare` already says, for each phrase-end chord, whether the game's meter rose (row C20). Nothing records which note a press took, an overhit, a combo break or an activation.

So the new trace is built the way the miss trace is. One data file holds every address and field name. One agent file hooks four entries and reads, with no return address replaced:

- the drum hit (RVA `0x20DE770`, engine in rcx, note in rdx, row C21): the note's time, pad, flag word and state, the pads pressed this poll (the engine's `+0x152`), the engine clock and the frame;
- the overhit method (RVA `0x20DE9A0`, engine in rcx, leftover pads in dx, row C22): the pads, the clock and the frame;
- the combo break (RVA `0x20F4B60`, engine in rcx, row C23): the streak before it, the clock and the frame;
- the activation (RVA `0x20F5640`, SP-19): the meter, the clock and the frame.

The miss trace gains one column, the note's flag word, which settles U2.

A report then joins the rows with the schedule and the press log by frame. It lists every hit whose note is not the note its press was sent for, every overhit, and every combo break beside the miss, overhit or neither that shares its frame. For each phrase `ch_sp_compare` marks OFF, it lists the rows between the phrase end before it and its own end. The report states facts from the files. It works out no rule.

The drum hit runs about 142,000 times in this song. The kit agent already hooks the game's update once a frame, about 1.28 million frames in LS1 (row R9). Whether the extra hooks lengthen frames is premise U4. LS1 measures it against the old run's frame log.

## Builds

One C++ build. Tasks A1, A2, B1 and B2 share one tree and one build. A3, C1, C2 and C3 are TypeScript and Python and need no C++ build. A second build happens only if the reviewer's C++ fix fails the first (agent rule 5).

## The tasks

Executors run on Opus and reviewers on Sonnet (agent rule 2). No executor builds or runs a test that needs a build (rule 14). Each branch gets one fresh reviewer (rule 5).

### PRE1: confirm the calls that made LS1

The main session. No blockers. Settles premise U5.

It reads its own record of the psb-ls1 run and the folder's launch and state logs, and confirms the run was made with `ch_start(human=True)`, `ch_run_chart`, `ch_wait_stats` and `ch_stop`.

Acceptance: the go request for LS1 names where each of the four calls was seen. A call that is not shown is marked never tried, and LS1 is split so that each never-tried call has its own step.

### C1: the hit trace agent and its data file

Executor (Opus), TypeScript and Python. Branch `claude/psb2-trace`, cut from main. Owned files: `tools/ch_mcp/hit_trace.json` (new), `tools/ch_mcp/agent/hittrace.ts` (new), `tools/ch_mcp/agent/misstrace.ts`, `tools/ch_mcp/miss_trace.json`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/tests/test_kit_tools.py`, `docs/clone-hero/07-internals.md`. Tests it may run: `tools/ch_mcp/tests/test_kit_tools.py`. No blockers. Uses premises C18, C19, C21 to C23 and settles U6.

The executor reads each hooked method's first bytes with `tools/ch_mcp/chdis.py` on the 6142 DLL, and each field's name and offset from the dump, as `miss_trace.json` did. It adds what it reads to page 07 in the same commit. If the agent's bundled `.js` must be rebuilt, the executor says so in its report and the main session does it.

Acceptance, each a case in `test_kit_tools.py` unless it says otherwise:

- `hittrace.ts` holds no address, field name or offset of its own; all come in the start message from `hit_trace.json`. The reviewer greps the file for hex literals.
- The start refuses, and hooks nothing, when a method's first bytes differ from the file's, or a field resolves by name to another offset. The reviewer reads both refusals in `hittrace.ts` against the two in `misstrace.ts`.
- Every hook is on entry only. The reviewer greps `hittrace.ts` for `onLeave` and finds none.
- The stop reply's column list equals the Python side's field list for each of the four row kinds. The case fails if either side gains or loses a column.
- The miss trace's rows carry the note's flag word, and `miss_csv_rows` writes it. The case feeds a stop reply with a flag of 0x800 and one without and checks both rows.
- Page 07 has a block for each new fact, and `py -I tools/ch_mcp/dump_facts.py --check` passes. The main session runs it, because it reads the dump.

### C2: `ch_run_chart` starts and stops the hit trace

Executor (Opus), Python. Same branch as C1, after C1. Owned files: `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/server.py`, `tools/ch_mcp/tests/test_game_tools.py`, `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_game_tools.py`. Blockers: C1. Uses premise C15.

`ch_run_chart` gains `hit_trace: bool = False`. With it on, the hit trace starts beside the miss trace and its rows are written to `hits-<n>.csv` in the session folder when the play ends.

Acceptance, each a case in `test_game_tools.py`:

- With `hit_trace=True` the start message goes after the pad read line and before the play, and the stop goes when the play ends. The case reads the order of the messages the rig received.
- With `hit_trace=False` no hit trace message is sent at all.
- A start the agent refuses stops the run before the first press, and the reply gives the agent's words.
- A run writes one CSV row for each row the agent handed back, of all four kinds. The case hands back two of each and counts.
- A hit trace still in at teardown is taken out. The case tears down mid-run and checks the stop was sent.

### C3: the report of what each press took

Executor (Opus), Python. Same branch, after C2. Owned files: `tools/ch_mcp/hit_report.py` (new), `tools/ch_mcp/tests/test_hit_report.py` (new), `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_hit_report.py`. Blockers: C2. Uses premises C19, C20.

Acceptance, each a case in `test_hit_report.py`, on rows written for the real report code to read:

- A hit whose note is not on the chord its frame's press was sent for is listed with both chords, the pad and the clock.
- A hit that came from the miss handler's grant is listed as a grant, not as a press. It is known by the miss trace's row for the same note.
- Every overhit row is listed with its pads and its frame's press.
- Every combo break is listed beside the miss, the overhit or neither that shares its frame. A break with neither is named as unexplained; the case has one.
- For a phrase `sp_compare` marks OFF, the report lists the rows between the phrase end before it and its own. The report asks `sp_compare` which phrases are OFF and never decides that itself. The reviewer reads the file for any meter arithmetic.
- A run with no steal, overhit or break prints none and exits zero.

### A1: the engine says which pads no note takes

Executor (Opus), C++. Branch `claude/psb2-schedule`, cut from main. Owned files: `src/core/pad_order.h`, `src/core/pad_order.cpp`, `tests/test_pad_order.cpp`, `docs/clone-hero/03-timing.md`. Tests it may run: none, they need a build. Blockers: Question 2. Uses rows O3, O8 and premises C11, C12, D1.

One new function beside TM-50's other owners: for a chord list and a song time, the pads no note has among the chords whose windows hold that time, and for each how long it stays that way. It reads windows through `first_judge_ms` and `last_judge_ms` and pads through `lane_bit`, and adds no test of its own for either.

Acceptance, each a test in `tests/test_pad_order.cpp` on real charts from `testdata/input`:

- For every chord of every chart, no returned pad is the pad of a note whose window holds the time asked. The test walks the chords itself only to find a counter-example, and fails naming the chord and pad.
- A pad of a note whose window opened exactly at the time asked is not returned (TM-27: equal is inside).
- The free span of a returned pad ends at the first later window front on that pad. The test asks the function again at that front and requires the pad gone.
- TM-50's Hydra line on page 03 names the new function.

### A2: the schedule writes one wrong-pad press for each left-out fill gem

Executor (Opus), C++. Same branch, after A1. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `docs/clone-hero/04-fills.md`. Blockers: A1, Question 2. Uses rows O1, O2, O3, O5, O6, O7, O8 and premises C1 to C4, D1 to D4.

For each chord `fill_gem_left_out` names, the schedule writes one more press row: rule `skip_fill`, no gems, the pad A1's function returns with the longest free span (the lowest pad on a tie), aim 0, and a band from the fill chord's window front to the earlier of its window back and the end of the pad's free span. The gem itself is still left out, and the chord row's `declined` and `kept_gems` stay as they are.

Acceptance, each a test in `tests/test_schedule_from_engine.cpp` on real charts from `testdata/input`:

- Every chord the schedule leaves a gem out of has exactly one `skip_fill` press, and no other chord has one. The test fails, by name, if the corpus holds no skipped fill, so it never passes on nothing.
- The press's pad is one A1's function returns for that chord's time, asked in the test.
- The press's pad is never the pad of the left-out gem or of a kept gem of its chord.
- The press's aim is the chord's chart time and its band lies inside the chord's window.
- A fill with no free pad stops the schedule, and the stop names the chord. A fill whose window overlaps another activation gem's window stops it and names both. Each has a test on a chart written for it.
- A skipped fill that needs an early hit (`early_fill_needs_timing` true) gets no `skip_fill` press, because its gem is pressed.
- FL-46's Hydra line on page 04 says the schedule now presses a wrong pad.

### B1: the margin, in the band owners

Executor (Opus), C++. Same branch, after A2. Owned files: `src/core/squeeze_split.h`, `src/core/squeeze_split.cpp`, `tests/test_squeeze_split.cpp`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `tools/replay_schedule.cpp`. Blockers: Question 1 (the number's record). Uses rows O4, O9, O10 and premises C5 to C10.

One constant in `squeeze_split.h` holds the 5 ms, with the user's words beside it. `end_band` and `late_gem_band` take it off both edges. `window_band` is not changed. The schedule's `constants` object carries the constant out, so no reader types it again.

Acceptance:

- For every squeeze of every path over `testdata/input`, `squeeze_judge_times` gives the same two judge times with the margin as with a margin of zero passed to the same functions. This is the check that the engine's answers do not move. It fails if either edge takes a different amount.
- Every `end_band` and `late_gem_band` the schedule writes over the corpus has each edge the constant's distance inside the edge the same owner gives at margin zero. The test reads the constant by name and never types 5.
- A band narrower than twice the constant stops the schedule, and the stop names the chord and the band's width. The test uses a chart written for it.
- The three tests that pin a band's edge to the end or the window edge (`tests/test_replay_schedule.cpp` lines 890 to 897 and 1354) are rewritten to the rule above.
- No file under `src/app`, `src/ui` or `src/pathbuilder` reads a `Band`. The reviewer greps for `end_band`, `late_gem_band` and `squeeze_band`.

### B2: where a press past its band's last point aims

Executor (Opus), C++. Same branch, after B1. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`. Blockers: Question 3. Uses row O9 and premise C8.

`band_aim_ms` is the one place this is answered. The task builds the answer the user gives to Question 3 and nothing else. If the answer is to keep today's rule, the task changes no code and adds one test.

Acceptance:

- A late gem's aim is its band's front, which is now the constant's distance after the end. The test reads both from the file.
- A press whose chart time is on or past its band's last point does what Question 3 settles, on every such press over the corpus.
- A press whose chart time is inside its band keeps its chart time as its aim.

### A3: the player, the kit agent and the dry run carry a press with no gem

Executor (Opus), Python and TypeScript. Branch `claude/psb2-agent`, cut from main. Owned files: `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/tests/test_play_chart.py`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/tests/test_kit_tools.py`, `tools/ch_mcp/agent/frame_dry_run.py`, `tools/ch_mcp/tests/test_frame_dry_run.py`, `tools/ch_probe/experiments/sp_compare.py`, `tools/ch_probe/tests/test_sp_compare.py`. Tests it may run: those four test files. Blockers: Question 2. Uses premises C13, C24, C25. It conflicts with C1 on `kit_tools.py`, so it is cut after C1 merges.

Today a press's lanes come from its gems (row C13). A `skip_fill` press has none, so its lane comes from the row's own pad, through the same colour and cymbal table the gems use.

Acceptance:

- A schedule with a `skip_fill` row loads, and its press has one lane, the row's pad. The case reads the lane from the table by the row's colour and cymbal.
- The play entry for it carries its aim and band like any other entry, and the kit agent's scheduler is not changed. The reviewer checks `press_schedule.ts` is not in the diff.
- The run's press log marks the row `skip_fill`, and the status line counts it apart from sent and declined presses.
- The dry run names a `skip_fill` press read outside its band, and one never pressed, the way it names any other.
- `sp_compare` and the press log's readers skip a press with no gems where they read a gem. Each reader that indexes a press's gems has a case with a `skip_fill` row.

### M1: build, test, make the schedule, dry run

The main session. Waits for A1, A2, B1, B2, A3 and their reviews. One build.

It runs the tests the merge's precheck lists. It makes the 10 ms schedule from the same dump and path index LS1 used, then runs the dry run on LS1's frame log.

Acceptance:

- The schedule writes a file, its replay is faithful and its total is the dump's. A stop goes to the user with the chord it names.
- The file holds 355 `skip_fill` presses, one on each chord the LS1 schedule marks `declined`. A different count is reported, not adjusted.
- The dry run exits zero, or every gem it names is shown to the user before LS2.
- For every press with no aim, the report gives its band's front beside the latest window front among the chords before it. Every press whose front is the earlier of the two is named in the go request for LS2 (run cause 22).

## Known causes of a miss or a wrong score on the next runs

The main session shows this list in each go request. Causes 1 to 25 are the earlier plan's and still stand, except where a line below changes one.

- Cause 22, now seen. A press sent before an earlier chord's window opens reaches no note and is an overhit. It cost two notes in LS1. The margin covers those two by 2.89 and 0.62 ms. Six chords with no aim today are not covered by it: 1041, 29414, 53575, 61912, 88129 and 97304, by 8.52 to 17.55 ms after the margin. If Question 3 keeps today's rule, chords 80649 and 94841 join them, by 16.99 and 12.38 ms (row R8).
- Cause 25, now measured. In LS1 the game activated 379 times against 306 planned.

New with this plan:

26. The wrong-pad press has never been seen in a run. The code says the fill gem takes it; LS2 is the first test.
27. If Star Power is not ready in the game when a wrong-pad press lands, the press is an overhit and the fill gem is a miss too. In LS1, 54 left-out gems reached the miss handler with Star Power not ready (53 under half, 1 active, row R4). The steal chain that caused most of that drift should be gone, but that is not proven.
28. If the game did not spawn a fill Hydra planned to skip, its gem has no flag, so the wrong-pad press is an overhit and the gem is a miss. Six gems in LS1 look like this (premise U2).
29. A wrong-pad press that a long frame carries past its pad's free span can hit a real note on that pad. The shortest free span is 17.31 ms, at chord 87961. LS1's longest frame steps are in its frame log; live-6 had steps of 6.9, 7.8 and 16.4 ms.
30. The hit trace adds about 142,000 hook calls to the run and may lengthen frames (premise U4).
31. Seven of LS1's 17 lost phrases have no known cause. Until LS1 of this plan traces them, the same loss can recur.

## The live steps

No step is timed from chat. The game holds the song, the agent gets the whole schedule, and every press goes on the game's own clock.

### LS1: replay LS1's own schedule with the hit trace on

Waits for: C1, C2, C3, PRE1. Uses premises U2, U3, U4, U5.

Calls: `ch_start` (seen: psb-ls1 run 1), `ch_run_chart` (never tried), `ch_wait_stats` (seen: psb-ls1 run 1), `ch_stop` (seen: psb-ls1 run 1)

`ch_start` is called with `human=True`. `ch_run_chart` gets the psb-ls1 folder's `schedule.json` and `score.json` unchanged, and `hit_trace=True`; it is never tried because the trace is new. The three seen markers rest on premise U5, which PRE1 settles first.

Pass: `hits-1.csv` and the stats copy exist, and the hit report runs. Cap: one run. A failed run is not repeated. The report leads with the misses and each one's traced cause. It also gives: the flag word of each left-out gem the miss trace logs as missed (U2); for each activation the plan does not hold, the note and press that made it (U3); the frame step's median and its largest values beside psb-ls1's (U4); and the report's rows for every phrase `ch_sp_compare` marks OFF.

### LS2: play the new schedule

Waits for: M1, and LS1's run folder.

Calls: `ch_start` (seen: psb-ls1 run 1), `ch_run_chart` (never tried), `ch_wait_stats` (seen: psb-ls1 run 1), `ch_stop` (seen: psb-ls1 run 1)

`ch_run_chart` gets M1's schedule and `hit_trace=True`, unless LS1 showed the trace lengthens frames; then the go request says so and asks. It is never tried because the schedule's wrong-pad presses and margin are new. The hit trace tells the two apart: each row names the press and the note.

Pass: the stats copy exists, and the hit report shows, for every `skip_fill` press, a hit on that chord's activation gem in the press's frame and no activation row in that frame. Cap: one run. A failed run is not repeated; the report leads with the misses and each one's traced cause.

### LS3: compare the game's score with Hydra's

Waits for: LS2's run folder.

Calls: `ch_compare` (never tried)

Pass: the game's recorded score equals the schedule's replay total and the settings line passes. Cap: one call. Nobody adjusts either number.

## Questions

1. **File the three lines.** The three quotes under "What the user asked for" are in no rulings file and no session card, so no plan row can cite them yet. File them? Nothing on screen or in a run changes.

2. **A new owner for the wrong pad (row O8).** Hydra has no code that says which pad no note would take. The game's own rule is TM-50: a press goes to a note on its pad whose window holds it, and only a pad no note took is left for the fill's gem. May the plan add that as one new function in `src/core/pad_order.h`, Hydra's home of TM-50? What you would see in a run: at each skipped fill the bot hits one extra pad at the fill's time. On chord 2434 (9,016.48 ms, kick and green cymbal, cymbal left out) it would hit the yellow tom, which no note uses for the cymbal's whole window. No Hydra screen changes.

3. **Where a note in the last 5 ms before an end goes (row O11).** You chose earlier that a note on or just after an end goes on the first read inside its band. In LS1 that put two cymbals down before an earlier chord's window had opened, and the game counted both as stray hits (chords 32383 and 55466; the earlier windows opened 1.59 and 3.80 ms after the presses). With the 5 ms margin those two are clear by 2.89 and 0.62 ms. Six others (chords 1041, 29414, 53575, 61912, 88129 and 97304) would still be 8.52 to 17.55 ms too early if nothing on their pad holds them back, as something did in LS1. The margin also puts 391 more notes under the same rule, because their time is inside the last 5 ms; two of those (80649 and 94841) are 16.99 and 12.38 ms too early the same way. The game's rule is that a press cannot reach a chord while an earlier chord's window is closed (TM-50), and Hydra has no code for it. Which should the bot do for a note whose time is past its band: keep going on the first read inside the band, about 43 ms early (755 notes on this path), or aim 5 ms before the end, where every earlier window is already open? Example: chord 32383's green cymbal must land by its end at 126,651.31 ms, and its band opens at 126,599.37 ms. In LS1 it went down at 126,599.89 ms and was a stray hit. With the margin and today's rule it goes down from 126,604.37 ms. With the second choice it goes down near 126,646.31 ms (row R6).

## Out of scope

- A Hydra owner for "an earlier chord's window is still closed" (row O11). The plan builds none. M1 reports each exposed press, and Question 3 decides what the bot does.
- Tracing each of LS1's 200 stolen fill gems and 73 extra activations from the old files. LS1 of this plan records them directly.
- A margin on `window_band`. A plain press and an anchor aim inside their window already; the smallest anchor room on this path is 43.70 ms (row R8).
- Fills passed over after the last activation (`Path::trailing_skipped_fill_ticks`). The schedule presses them in full today and this plan leaves that.
- Any change to a Hydra screen. No screen reads a band or a press.
- A hook or gate that can refuse. This plan adds none.

## Owner map

The brief asked the planner to write this map. Rows O8 and O11 have no owner.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: Which fills did the path pass over without activating? | `Activation::skipped_fill_ticks`, `src/core/model.h:702-707` | "The fills the path was shown and passed over before this activation, in chart order." | found |
| O2: Is the activating gem of a passed-over fill left unpressed? | `fill_gem_left_out`, `tools/replay_schedule.cpp:98-106` | "Whether the schedule leaves out the gem of the k-th fill `act` passed over. The answer is early_fill_needs_timing's, asked on that fill's own figure" | found, tool only |
| O3: Which gem of a chord is the one the game activates on? | `Chord::activation_note`, `src/core/model.h:297` | "The note Clone Hero flags to activate Star Power on this chord" | found |
| O4: Where may a press land to be paid by the end, or to fall after it? | `end_band` and `late_gem_band`, `src/core/squeeze_split.h:135-143` | "A press that must be judged by the Star Power end `end_ms` to be paid inside: from the window's front edge to that end"; "A squeeze-out's late gem: after its own end `end_ms`, up to its window's back edge." | found |
| O5: When may a note be hit and still count? | `first_judge_ms`, `last_judge_ms`, `src/core/note_window.h:64-65` | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." | found |
| O6: Which pad is a note on? | `lane_bit`, `src/core/model.h:77`, read through `same_pad`, `src/core/pad_order.h:25` | "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." | found |
| O7: Does a fill with time to spare appear however the note before it is hit? | `early_fill_needs_timing`, `src/core/model.h:398-403` | "A fill with time to spare spawns however the player hits the activation." | found |
| O8: Which pad can be hit at this moment so that no note takes the press? | None. `src/core/pad_order.h` is Hydra's home of TM-50, and its three functions answer only for a press meant for its own chord. A search of `src` and `tools/replay_schedule.cpp` for overhit, wrong pad, free pad and leftover found no such answer; TM-71's Hydra line says the same. | TM-71: "Hydra: no owner: Hydra's paths press only the chart's notes" | none; Question 2 |
| O9: Where in its band does a press aim? | Engine: `band_middle_ms`, `src/core/squeeze_split.h:128-130`, read only by the squeeze split. Tool: `band_aim_ms`, `tools/replay_schedule.h:86-92`, read by every press the schedule writes. | Engine: "where a banded press aims, the same room from each edge (the user's equal split)". Tool: "A chord time on the band's last point or after it ... has no aim: the press goes on the first read inside its band (the user's option 3)." | split; the earlier plan left it so. This plan changes only the tool half, and only as Question 3 settles |
| O10: How far inside a band's edge near a Star Power end should a press aim? | None in code. A search of `src/core` and the schedule for "margin" found only an unrelated comment. The user's third quote gives the number. | The user: "aim for a 5ms safety margin" | none in code; the user's words answer it; Question 1 files them |
| O11: Can the game reach this chord yet, or is an earlier chord's window still closed? | None. TM-50 states the game's rule; its Hydra line names no function for the unopened-window exit. | TM-50: "The walk also ends at the first chord whose window has not opened, so a chord past it is not in the array that update and no press can reach it." | none; Question 3; not built |
| O12: Did the game credit this phrase? | `_check_phrase_rises`, `tools/ch_probe/experiments/sp_compare.py:394` | "phrase rises: each phrase-end chord's own rise in the SP amount" | found, tool only |

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Each left-out fill gem gets exactly one wrong-pad press, and no other chord gets one | Part A; A2 | A2 | corpus test; fails by name on a corpus with no skipped fill |
| The wrong pad is one no note's open window holds | "Which pad" | A1, A2 | A1's counter-example test; A2 asks A1's function |
| A pad whose window opens exactly then is not free | A1 | A1 | the equal-is-inside test |
| The wrong press goes at the fill chord's chart time, inside its window | "Which pad" | A2 | aim and band test |
| No free pad, or two activation gems in one window, stops the schedule and names the chords | "Does it activate" | A2 | two tests on charts written for them |
| A fill that needs an early hit gets no wrong-pad press | A2 | A2 | corpus test |
| The wrong-pad press does not activate in the game | "Does it activate" | LS2 | LS2's pass line: a hit on the gem and no activation row in the press's frame |
| The margin is 5 ms, the user's number, typed once | Part B | B1 | the test reads the constant by name; reviewer greps for a second 5 |
| Both edges of `end_band` and `late_gem_band` take the margin | Part B | B1 | corpus test against the owner at margin zero |
| No squeeze's judge time moves, so nothing Hydra shows changes | Part B | B1 | `squeeze_judge_times` equal at the margin and at zero, over the corpus |
| No screen reads a band | Part B; Out of scope | B1 | reviewer's grep of app, ui and pathbuilder |
| A band narrower than 10 ms stops the schedule and names the chord | Part B | B1 | test on a chart written for it |
| `window_band` is not changed | B1 | B1 | corpus test: every plain press's band equals `window_band` |
| A press past its band's last point does what Question 3 settles | Part B | B2 | corpus test |
| A late gem aims 5 ms after its end | B2 | B2 | test reads aim and band front from the file |
| The player and dry run carry a press with no gem, and the scheduler is unchanged | A3 | A3 | the four test files; reviewer checks the diff |
| The hit trace holds no address of its own and refuses on a mismatch | Part C | C1 | reviewer's grep; the two refusals read against `misstrace.ts` |
| The hit trace replaces no return address | Part C | C1 | reviewer's grep for `onLeave` |
| The miss trace records the note's flag word | Part C | C1 | case with and without 0x800 |
| The trace is off unless asked for, and sends nothing then | C2 | C2 | case with `hit_trace=False` |
| A refused trace start stops the run before the first press | C2 | C2 | case |
| The report lists steals, grants, overhits and breaks, and names a break with no cause | Part C | C3 | cases in `test_hit_report.py` |
| The report decides no phrase credit itself | Part C | C3 | reviewer reads for meter arithmetic |
| The seven unexplained phrases are traced | Short version | LS1 | LS1's report gives the rows for every OFF phrase |
| The six ready-but-missed gems are explained or not | Part A | LS1 | LS1's report gives each one's flag word |
| The trace's cost in frame time is measured before LS2 relies on it | Part C | LS1 | LS1's report gives the frame steps beside psb-ls1's |
| The schedule holds 355 wrong-pad presses for this path | M1 | M1 | M1 counts them against the LS1 schedule's `declined` chords |
| Every press exposed to a closed earlier window is named before LS2 | Run cause 22 | M1 | M1's report line and the LS2 go request |
| Every known run risk is shown before each run | Known causes | LS1, LS2 | the go request holds the list |
| No step chains two never-tried calls | The live steps | PRE1 | each `Calls:` line; PRE1 splits LS1 if a seen marker fails |
| A failed run is not repeated | LS1, LS2 | LS1, LS2 | each step's cap of one run |
| Nobody adjusts either score | LS3 | LS3 | LS3's pass line |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| C1: The schedule leaves a passed-over fill's gem out exactly when the fill needs no early hit. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:104-106` `return !early_fill_needs_timing(act.skipped_fill_e_offsets.at(k));` | checked 2026-11-27 |
| C2: The gem left out is the one `Chord::activation_note` names; the chord's other gems are kept. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:88-95` `if (notes[k].color != top) out.places.push_back(k);` | checked 2026-11-27 |
| C3: The left-out chords are collected in one place, from each activation's passed-over list. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:291-292` `if (fill_gem_left_out(act, k)) declined.insert(act.skipped_fill_ticks[k]);` | checked 2026-11-27 |
| C4: A fill that needs no early hit is one with time to spare. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:401-403` `inline bool early_fill_needs_timing(double e_offset) {` | checked 2026-11-27 |
| C5: `end_band` runs from the window's front edge to the end, or to the window's back edge when the end is later. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:99-102` `return Band{first_judge_ms(chord_ms, side_ms), std::min(end_ms, last_judge_ms(chord_ms, side_ms)), false};` | checked 2026-11-27 |
| C6: `late_gem_band` runs from the end, strict, to the window's back edge. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:104-106` `return Band{end_ms, last_judge_ms(chord_ms, side_ms), true};` | checked 2026-11-27 |
| C7: The schedule takes a note's end band from `end_band`, for a plain note paid on an end and for a squeeze-out's inside gems. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:655` `const Band band = end_band(c.ms, side, e->second);` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:629` `const Band inside_band = end_band(c.ms, side, inside_end);` | checked 2026-11-27 |
| C8: A press whose chart time is on or past its band's last point has no aim; one before the band's front aims at the front. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:76-81` `if (chord_ms >= band.to_ms) return std::nullopt;` | checked 2026-11-27 |
| C9: A squeeze's late gem takes the engine split's band as it is. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:638-639` `late.band = s.squeeze_band;` | checked 2026-11-27 |
| C10: The engine reads a band near an end only for its middle, in the squeeze split. A search of `src`, `tools` and `tests` for the three band functions and `squeeze_band` found no other reader outside the schedule and the tests. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:120-122` `s.squeeze_aim_ms = band_middle_ms(s.squeeze_band) - g.squeeze_ms;` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:93` `double band_middle_ms(const Band& band) { return (band.from_ms + band.to_ms) / 2.0; }` | checked 2026-11-27 |
| C11: Hydra's TM-50 guard answers for planned presses meant for their own chords, and nothing in the file answers for a press no note should take. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\pad_order.h:108-114` `std::optional<int> pad_press_order_failure(const ChordTimes& chords, std::vector<PlacedHit> presses);` | checked 2026-11-27, the whole header read |
| C12: A note's pad is its lane bit, one function. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:77` `uint32_t lane_bit(const ChordNote& note);` | checked 2026-11-27 |
| C13: The player takes a press's lanes from its gems' colour and cymbal, so a press with no gems has no lane today. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\play_chart.py:321-323` `lanes=[_KEY_FOR_PAD[(gem["color"], gem["cymbal"])] for gem in gems],` | checked 2026-11-27 |
| C14: The miss handler grants a gem only after the can-activate test and then the activation-flag test both pass. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\audit\drum-lanes\f20dcad0.asm:7-16` `call 0x18214bb50` | checked 2026-11-27 |
| C15: `ch_run_chart` is the one call that attaches, sets the kit up, starts the watch and plays. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\game_tools.py:1354-1356` `def ch_run_chart(self, song_folder: str, score_json: str, schedule_json: str,` | checked 2026-11-27 |
| C16: `ch_trace_start` hooks the method that runs once per hit note. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\frida_tools.py:519-527` `Hook the engine method that runs once per hit note` | checked 2026-11-27 |
| C17: By default that trace hooks one method, the score add, and `ch_notes` lines calls up with the nearest note. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\constants.py:77` `PER_NOTE_DEFAULT_RVAS = (RVA_NOTE_SCORE_ADD,)` | checked 2026-11-27 |
| C18: The miss trace attaches one listener, on entry, and reads the note's time, pad and state. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\misstrace.ts:119-131` `t.listener = Interceptor.attach(at, {` | checked 2026-11-27 |
| C19: The miss trace's addresses and field names live in one data file. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\miss_trace.json` `"handler_rva": "0x20DCAD0"` | checked 2026-11-27 |
| C20: `sp_compare` already checks each phrase-end chord's rise in the meter. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:394` `def _check_phrase_rises(report: Report, rows: list, chords: list,` | checked 2026-11-27 |
| C21: The drum hit takes the engine in rcx and the note in rdx. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\audit\drum-lanes\f20de770.asm:4-5` `mov rdi, rdx` | checked 2026-11-27 |
| C22: The overhit method takes the engine in rcx and the leftover pads in dx. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\audit\drum-lanes\play\f20de9a0.asm:3-7` `cmp byte ptr [rcx + 0xf0], 0` | checked 2026-11-27 |
| C23: The combo break takes the engine in rcx and two flags. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\audit\drum-lanes\play\f20f4b60_combo_break.asm:8-10` `movzx r14d, dl` | checked 2026-11-27 |
| C24: The kit agent sends an entry on the first read inside its band, at or past its aim, and tests only the read it is on. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\press_schedule.ts:42-47` `An entry goes down on the first pad read that is inside its band, at or` | checked 2026-11-27 |
| C25: The dry run names a press read outside the band the schedule wrote. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\frame_dry_run.py:390` `name(seq, "read outside its band")` | checked 2026-11-27 |
| C26: Hydra's fill deadline rule: a fill spawns when Star Power was ready by the deadline, or late by no more than the early-fill window. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:362-370` `inline bool fill_refuses(double e_offset, double window_ms) { return e_offset < -window_ms; }` | checked 2026-11-27 |
| D1: A press goes to the first unhit note on its pad in the open windows, and the walk stops at the first chord whose window has not opened. | data | `TM-50` `The walk also ends at the first chord whose window has not opened` | checked 2026-11-27 |
| D2: A pad no note took goes to a fill's activation gem in the window, when Star Power can activate, and the gem is hit without activating. | data | `TM-50` `it is then hit through slot 11 without activating` and `SP-20` `A press on the wrong pad while a fill-end note is in the window also hits that note, without activating.` | checked 2026-11-27 |
| D3: A press on the gem's own pad, while Star Power can activate, activates and then hits the gem. | data | `TM-50` `first calls the activation (slot 14, FL-31) and then hits the note` | checked 2026-11-27 |
| D4: A leftover press that nothing takes is an overhit and breaks the combo; no run has shown any let-off. | data | `TM-71` `No run has shown any of the let-offs` | checked 2026-11-27 |
| D5: Star Power can activate only when it is off and the meter holds at least half the bar. | data | `SP-16` `The player can activate only when Star Power is off and the meter holds at least half the full bar` | checked 2026-11-27 |
| D6: An unhit fill gem is granted while Star Power can activate and is a miss when it cannot. | data | `FL-31` `When Star Power can be activated, a missed fill-end note is granted as a hit` and `FL-46` | checked 2026-11-27 |
| D7: The miss handler runs once per unhit gem, and the note's state word tells a miss from a grant; the miss trace sees no break that does not come from a miss. | data | `IN-104` `a hook on the handler's entry sees every gem the game marked missed, one call each` | checked 2026-11-27 |
| D8: The combo break is slot 20 of the base engine and zeroes the streak. | data | `IN-87` `The combo break, virtual slot 20 of the base engine` | checked 2026-11-27 |
| D9: A missed phrase gem, or any combo break after a phrase note, strips the phrase's award. | data | `SP-48` | checked 2026-11-27, the heading read |
| R1: LS1's stats: 142,078 of 142,336 notes hit, 2 excess hits, 944 of 961 phrases, 379 activations. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\scorestats-Hail_The_Sun_-_Discography_2025-20261127-231320.json` `"sp_activations": 379` | checked 2026-11-27 |
| R2: LS1's schedule holds 99,163 chords, 306 activations and 355 `declined` chords, each with one gem left out; 20 passed-over fills are not left out. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script |
| R3: LS1's miss trace has 357 rows, 258 `missed` and 99 `granted`; of the 355 left-out gems 95 were granted, 60 missed and 200 have no row. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script; rows matched to chords by note time and pad |
| R4: By the last watch row before each miss-handler call, the 60 missed left-out gems split 53 with the meter under half, 1 with Star Power on and 6 with it ready; all 95 granted ones were ready. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\sp_watch-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` | checked 2026-11-27, counted by script |
| R5: At chords 21630, 30562, 51483, 66486, 81566 and 85762 the watch read the meter at 7,200 with Star Power off from 44.77 to 60.64 ms before the chord, and 3,600 on the row before; the schedule's planned ready time plus `e_offset_ms` puts each fill's deadline at or before that rise. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\sp_watch-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27; the watch steps about 4.5 ms, so each rise is known to that step |
| R6: Chords 32383 and 55466 each have a press judged 1.59 and 3.80 ms before the window front of the chord before them (32382 and 55465), and their own fronts are 2.11 and 4.38 ms earlier than those; the six chords 1041, 29414, 53575, 61912, 88129 and 97304 have fronts 13.52 to 22.55 ms earlier and were judged 10.54 to 50.94 ms after the earlier front. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\press-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27 |
| R7: Every one of the 355 left-out chords has a pad no chord's window holds at its chart time; the shortest free spans are 17.31 ms (chord 87961) and 31.85 ms (chord 43741); no two left-out chords' windows overlap, and none is within 100 ms of an activation chord. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script |
| R8: Of the schedule's 5,475 presses near an end, 364 have no aim, 391 more aim less than 5 ms before their band's last point, the narrowest band is 43.70 ms, and the smallest anchor room is 43.70 ms; after a 5 ms front margin six no-aim chords and chords 80649 and 94841 still have a front before an earlier chord's. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script |
| R9: LS1's last traced miss was on frame 1,284,865. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` | checked 2026-11-27 |
| U1: The user said the three lines quoted under "What the user asked for". | unchecked | `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\f9168c5d-7bc2-4d96-9801-f74e80492779.jsonl` holds the words; no rulings file or session card does (searched the docs folder for each quote) | question 1 |
| U2: The six ready-but-missed fill gems carried no activation flag, because the game never spawned their fills. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` holds no flag column | LS1; blocks nothing |
| U3: The 200 left-out gems with no miss row were each hit by a later press on their pad, and the 73 extra activations came from those hits. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\press-1.csv` does not say which note a press took | LS1; blocks nothing |
| U4: The hit trace's hooks do not lengthen the game's frames enough to move presses. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\frame_clock-1.csv` is the run without it | LS1; blocks nothing |
| U5: The psb-ls1 run was made with `ch_start(human=True)`, `ch_run_chart`, `ch_wait_stats` and `ch_stop`. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\launch-20261127-230602.jsonl` shows a launch at speed 5000 and names no tool call | PRE1 |
| U6: The first bytes of the four hooked methods, and the names of the note's flag field and the engine's pressed-pads field, as the dump and the DLL give them. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\miss_trace.json` holds them only for the miss handler | C1 |
