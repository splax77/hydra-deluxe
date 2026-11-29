# Plan: a wrong-pad press for skipped fills, a 5 ms margin on each real squeeze limit, and a trace of what each press took

Planner PSB2-plan, session f9168c5d-7bc2-4d96-9801-f74e80492779, 2026-11-27. Revised by PSB2-plan-rev on 2026-11-28, after the user corrected Part A and Part B. It follows `docs/plans/2026-11-27-press-schedule-bands.md`, whose tasks T1 to T4 are on main. The code this plan cites was read in the main checkout, so its code citations are absolute paths.

## The short version

The last run, LS1, lost 258 notes and 17 phrases. This plan changes three things so the next run does not.

Part A. Today the schedule sends no press for the activation gem of a fill the path skips. The gem then sits unhit, and the next press on its pad hits it instead of its own note. This plan sends one extra press at the fill's chart time, on a pad that no chord in an open window has. The game gives that leftover press to the fill's activation gem and does not activate. The schedule picks the pad from what Hydra already knows. No new engine function is added.

Part B. Each press a squeeze needs placed is aimed 5 ms clear of each real limit it would otherwise sit on. An edge the squeeze does not depend on gets no margin. No band function in the engine changes. Only the schedule's aims and band fronts move.

Part C. A hit trace rides along on a run. It records which note each press took, every combo break, every overhit and every activation. It is run first on LS1's own schedule, so the 7 lost phrases with no known cause can be traced before anything else changes.

The plan asks the user nothing. Where the 5 ms margin and chart order on one pad meet, the schedule's own order guard and the kit agent already answer it, and the user's words settle the rest (see "Where the margin meets chart order on one pad").

## What the user asked for

Five lines are filed under `## Confirmed` in `docs/agents/rulings/clone-hero.md` on main (rows G1 to G3, U7, U8).

1. On skipped fills: "this is actually an issue that can come up at normal speed as well, and the way to handle it is to intentionally play the wrong note when you want to skip a fill. that wrong note will satisfy the activation note's hit window"
2. On presses aimed right at an SP end: "you can just... aim for a bigger window? you dont have to cut it so close"
3. On the number: "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin"

Two more lines corrected the first version of this plan. They are filed too (rows U7 and U8).

4. On the margin (governs Part B, whole): "i asked for a safety margin of 5ms. that means 5ms on top of whatever the squeeze already calls for. i don't know why you chose to interpret it as aim for a fixed 5ms on everything. that doesnt even make sense."
5. On the wrong pad (governs Part A): "why do you need new code for this? hydra already knows what the activation chord is. you just need to pick something different"

## What LS1 showed, checked against its files

LS1's folder is `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1`. Every number below was counted from its files for this plan (rows R1 to R12). The scout scripts of the earlier session were not used as a source.

The game logged 142,078 of 142,336 notes hit, 2 excess hits, 944 of 961 phrases and 379 activations (the stats copy, row R1). The schedule plans 306 activations (row R2). So the game activated 73 times more than the plan.

The schedule marks 355 chords `declined` and leaves out one gem on each (row R2). The miss trace has 357 rows: 258 `missed` and 99 `granted` (row R3). Of the 355 left-out gems, 95 were granted, 60 were missed, and 200 have no row at all. A gem with no row was hit by some press before its window ran out (IN-104).

That fits the game's rule. A press goes to the earliest unhit note on its pad whose window holds it (TM-50). When that note is a fill's activation gem and Star Power can activate, the press activates first and then hits the gem (TM-50, FL-31). So a left-out gem that a later same-pad press reaches is hit by that press, Star Power turns on off plan, and that press's own note waits for the next press. This plan did not trace all 200 gems and 73 activations one by one. That is premise U3, and LS1 of this plan settles it.

The two excess hits are chords 32383 and 55466. Each is a squeeze-out of a kick and a green cymbal. The cymbal is the gem paid inside Star Power, so it must be judged by the end. The kick is the late gem, which must fall after the end (row R10). The end sits on the chord's own chart time, so the cymbal's press had no aim and went down on the first read inside its band. Chord 32383's cymbal was judged at 126,599.89 ms. The chord before it, 32382, has a shorter window side, so its window opened later, at 126,601.48 ms. The press came 1.59 ms before that. Chord 55466's cymbal came 3.80 ms before chord 55465's window opened (row R6). The game's press walk stops at the first chord whose window has not opened, so no press can reach a chord past it (TM-50). The cymbal's chord was past it. No note took the press, and it was an overhit (TM-71).

Six more presses with no aim sit in the same spot on paper: chords 1041, 29414, 53575, 61912, 88129 and 97304. Their own window opens 13.52 to 22.55 ms before an earlier chord's. In LS1 each was judged 10.54 to 50.94 ms after that earlier window opened, so each hit (row R6). The kit agent holds a press back while an earlier press on the same pad is still waiting (row C27), and each of the six has such a press before it in the schedule (row R10). The run did not record that this is what held them.

## Part A: the wrong-pad press

### Which pad

The game's rule is TM-50. The press handler walks the chords whose windows hold the clock, in chart order. A note takes the press when one of its pads was pressed and the note is not yet hit or missed. After the walk, a pressed pad that no note took is a leftover. A fill's activation gem the walk saw (flag 0x800) takes the leftover when it is not already hit, Star Power can activate and the engine byte at `+0x40` is set. Otherwise the leftover is an overhit, which breaks the combo (TM-71).

The schedule picks the pad itself, from owners Hydra already has (Owner row O8). The press goes at the fill chord's chart time. The schedule looks at every chord whose window is open at that time. That is each later chord whose window has opened, asked of `first_judge_ms`, and each earlier chord whose window is still open, asked of `last_judge_ms`, that has a press not yet due or a gem left out. It adds the fill chord's own gems. The pads of all those gems come from `lane_bit`. The activation gem is the one `Chord::activation_note` names, and its pad is never picked, because a press on that pad activates (TM-50 caveat 5, SP-20). The press goes on a pad none of them has. Where several pads are free the schedule takes the first in lane-bit order; any free pad does what the user's words ask.

`same_pad_walk` is not called for this. It answers for a hit on one of a chord's own notes, and refuses a note place the chord does not have (row C29). The wrong pad is on no note of the fill chord.

No single fixed pad works. On the LS1 schedule, counting only later chords whose window is open at the fill's chart time, a fixed pad outside the fill chord is on a neighbour at 2 of the 355 fills for pad 0x8 and at 270 for red, pad 0x2. At chord 2434 (9,016.48 ms, kick and green cymbal, cymbal left out) red and pad 0x40 are both on chord 2435, whose window opened at 8,974.82 ms. Every one of the 355 fills has a free pad, with or without the kick counted as a choice. The fewest free pads at one fill is 1, at 8 fills. No fill has an earlier chord still waiting in an open window (row R12). At chord 2434 the pick is the yellow tom, pad 0x4.

If no pad is free, the schedule stops and names the chord. It writes no file.

At the press's time every earlier chord's window is already open, because each one's chart time is earlier and a window opens before its chord's time. So the walk reaches the fill chord.

### Does it activate

No, by the game's code. The leftover path hits the gem through slot 11 and never makes the slot 14 call that activates (TM-50 caveat 5, SP-20). The activating call sits only on the walk's own branch, where the pressed pad matches the gem's pad. Both blocks are labelled "Proven in the game's code". No run has shown the leftover path (TM-71). LS2 of this plan is the first, and its pass line checks it.

The path needs Star Power to be ready. If the game's Star Power has drifted from the plan and is not ready, the wrong-pad press is an overhit and the gem is a miss as well. Today that gem is only a miss. This is run cause 27.

If two activation gems are in the open windows at once, the leftover goes to the later one (TM-50 caveat 5). On this path no two skipped fills have overlapping windows, and no skipped fill is within 100 ms of an activation chord (row R7). The schedule stops and names both chords if it ever meets that case.

### Why six left-out gems were missed while Star Power showed ready

The chords are 21630, 30562, 51483, 66486, 81566 and 85762. The miss handler grants a missed gem only when two tests pass: Star Power can activate, and the gem carries the activation flag. The listing shows the two tests in that order (row C14). The Star Power watch shows the first test passing: the meter read 7,200, the half mark, with Star Power off, at each of the six (row R5). So the code leaves one reading: the gems did not carry the flag, which means the game never spawned those fills.

The run supports that. Hydra planned Star Power ready 0.02 to 1,359.59 ms before each fill's deadline. In the game the meter reached 7,200 only 44.77 to 60.64 ms before each chord. Worked from the schedule's own figures (deadline = planned ready time plus the fill's `e_offset_ms`), the game's meter rose at or after every one of the six deadlines (row R5). At five of the six the plan had Star Power ready 244.62 to 1,359.59 ms before the deadline, so the game's meter was behind the plan there. The sixth (chord 30562) had 0.02 ms to spare in the plan.

No file of the run recorded the flag, so this is not proven. It is premise U2. Part C adds the note's flag word to the miss trace, and LS1 settles it.

## Part B: 5 ms on top of what each squeeze calls for

### The limits, and who owns each

A press near a Star Power end has real limits on both sides. Each has one owner already, and the schedule calls it (Owner rows O4, O5, O10, O11).

- The end a press must be judged by, or must fall after. `end_band` and `late_gem_band` give it.
- The press's own window. `first_judge_ms` and `last_judge_ms` give its two edges.
- The opening of every earlier chord's window. A press that comes before one reaches no note (TM-50's walk exit). `first_judge_ms`, asked of each earlier chord, gives it.

The margin is one named constant, 5 ms, in `tools/replay_schedule.h`, with the user's words beside it. The schedule is its only reader.

### The rule

It covers the 5,475 presses the schedule bands near an end (row R8). It has three cases, one for each thing a squeeze can call for.

A press that must fall after an end is a squeeze-out's late gem. Its earliest point is the latest of three things: the end, the opening of every earlier chord's window, and its own window's front edge. It aims 5 ms after that point. Today it aims on the end itself. There are 26 of these. For all 26 the end is the latest of the three, so each moves 5 ms later. The one with least room still has 38.70 ms to its window's back edge (row R11).

A press that must be judged by an end, and whose chart time is before that end, aims at its chart time today. When its chart time is less than 5 ms before the end, it now aims 5 ms before the end. There are 391 of these. They move earlier by 0.05 to 4.99 ms (row R11). The other 4,694 are 5 ms or more before their end already and do not move.

A press that must be judged by an end, and whose chart time is on that end or after it, has no aim today. It goes down on the first read inside its band (the earlier plan's press rule, row C8). It keeps that rule. Its band's front moves to 5 ms after its earliest real point, which is the later of its own window's front edge and the opening of every earlier chord's window. There are 364 of these. For 356 the own front edge is the limit, so the band front moves 5 ms later. For 8 an earlier chord's window opens later, and the band front moves 7.11 to 27.55 ms later (row R11). These 8 are the chords of cause 22.

The front is written as the band's front and not as an aim, for a reason in the code. The schedule's guard checks every aimed press against the aimed press before it on the same pad, and stops when they are out of chart order (row C28). The kit agent already holds a press with no aim behind earlier presses on its pad (row C27). Of the 364 presses, 340 wait on such an earlier press past their new band front (row R11). An aim at the band front would put them before that press and stop the schedule.

A press that cannot be 5 ms clear of both its limits stops the schedule. The stop names the chord and the two limits. On the LS1 schedule no press is stopped by its own two limits (row R11).

When two presses on one pad both want the same margin, the next section says which keeps it.

### The ten chords

All ten are presses that must be judged by an end. None is a late gem. The numbers are from LS1's schedule (row R10). "Goes from" is the first song time the press may go down.

| Chord | Gems | Today | Earliest real point | Goes from | Must be judged by | Own window | Inside its window |
|---|---|---|---|---|---|---|---|
| 32383 | green cymbal | no aim | 126,601.48 (chord 32382's window opens) | 126,606.48 | 126,651.31 | 126,599.37 to 126,703.26 | yes |
| 55466 | green cymbal | no aim | 225,906.17 (chord 55465's window opens) | 225,911.17 | 225,955.97 | 225,901.80 to 226,010.14 | yes |
| 1041 | blue cymbal | no aim | 4,342.96 (chord 1040's window opens) | 4,347.96 | 4,393.81 | 4,329.44 to 4,458.18 | yes |
| 29414 | green cymbal | no aim | 116,279.77 (chord 29413's window opens) | 116,284.77 | 116,329.92 | 116,257.94 to 116,401.89 | yes |
| 53575 | red, green cymbal | no aim | 219,478.00 (chord 53574's window opens) | 219,483.00 | 219,528.15 | 219,456.18 to 219,600.12 | yes |
| 61912 | kick, yellow cymbal, green cymbal | no aim | 254,305.65 (chord 61911's window opens) | 254,310.65 | 254,357.79 | 254,285.82 to 254,429.77 | yes |
| 88129 | yellow cymbal, green cymbal | no aim | 358,719.71 (chord 88128's window opens) | 358,724.71 | 358,769.13 | 358,697.16 to 358,841.11 | yes |
| 97304 | yellow cymbal, green cymbal | no aim | 402,469.08 (chord 97303's window opens) | 402,474.08 | 402,520.98 | 402,449.01 to 402,592.95 | yes |
| 80649 | kick, red, green cymbal | aims at 324,751.88 | 324,701.90 (chord 80648's window opens) | aims at 324,748.72 | 324,753.72 | 324,679.91 to 324,823.86 | yes |
| 94841 | kick, red, green cymbal | aims at 388,993.03 | 388,941.06 (chord 94840's window opens) | aims at 388,991.85 | 388,996.85 | 388,923.68 to 389,062.38 | yes |

The first plan put chord 32383's cymbal at 126,604.37 ms, which is 5 ms after its own window's front and only 2.89 ms after the real limit. It now goes from 126,606.48 ms.

Chords 80649 and 94841 are not exposed to an earlier window at all under this rule. Their chart times are 1.84 and 3.82 ms before their ends, so they move to 5 ms before the end. That is 46.82 and 50.79 ms after the earlier chord's window opens.

The late kicks of the six squeeze-outs in the table each move from their end to 5 ms after it. Chord 32383's kick aims at 126,656.31 ms and chord 55466's at 225,960.97 ms.

### What moves, and what does not

The first plan said the margin left band middles and the engine's judge times unchanged. Under this rule that holds for a stronger reason: the engine is not touched. `end_band`, `late_gem_band`, `window_band` and the squeeze split are as they are. No squeeze's judge time moves. No Hydra screen reads a band or a press, so nothing Hydra shows changes.

What moves is in the schedule's file only. 781 of the 5,475 presses near an end change: 391 aims go earlier by up to 4.99 ms, 26 late-gem aims go 5 ms later, and 364 band fronts go 5 to 27.55 ms later (row R11). On top of that, 115 presses lose their aim to keep chart order beside a margin holder (row R13). A plain press, an anchor and a squeeze that needs no timing keep their band and aim.

### Where the margin meets chart order on one pad

Two same-pad presses can both want the last 5 ms before one end. Chords 2164 and 2165 are both red, both judged by the end at 8,203.34 ms (chord 2166), and both would aim at 8,198.34 ms. The game hits notes on one pad in chart order, so the later press must be judged strictly after the earlier (TM-50). In the other direction, a squeeze-out's late gem moved 5 ms after its end can land after the next chord's press on the same pad: chord 15136's kick aims at 56,460.19 ms, and chord 15137's kick would aim at 56,457.85 ms.

The user's words settle it. The margin is 5 ms on top of whatever the squeeze already calls for (row U7), and chart order on one pad is part of what the squeeze calls for (TM-50). So the press the squeeze depends on keeps its 5 ms, and the other press on that pad needs no aim of its own, because order on one pad already has two owners and neither uses a gap in milliseconds (row C32):

- The schedule's guard, `pad_press_order_failure`, takes only presses that have an aim and asks each to be strictly after the one before (row C28).
- The kit agent sends a press with no aim on the first read inside its band, and holds it while an earlier press on one of its pads is still pending (row C27).

The rule is one line. On one pad, taken in chart order, when an aimed press is not strictly after the aimed press before it, the one that does not carry the margin loses its aim and keeps its band. The margin holders are the late gems and the presses judged by an end. Where two end-judged presses meet, the earlier one loses its aim, so the last press before the end aims 5 ms before it and each earlier one goes down before it, on the first read inside its band. Where a late gem comes first, the later press loses its aim and goes down on the read after the late gem's press. Chords 2164 and 2165 give 2165 the aim 8,198.34 ms and 2164 none. Chords 15136 and 15137 give 15136 its aim and 15137 none. A press that loses its aim keeps the band front of "The rule", so it never goes down before an earlier chord's window is open (cause 22).

The plan does not make up a gap between presses. The header comments of `tools/replay_schedule.h` and `tools/replay_schedule.cpp` say the schedule keeps no millisecond constant of its own; B1 changes them to name the user's 5 ms as the one exception.

On LS1's schedule this was worked by script from the file's chart times, sides and bands (row R13). 115 presses lose their aim: 107 end-judged and 8 plain. After that, no press is outside its own window or past its end, no press the squeeze depends on is pushed off its aim, and no end-judged press is judged later than 5 ms before its end. The model treats the gap between two same-pad presses as no time, because the file holds none; the kit agent's reads are what separate them in the run. LS1 has no press outside its window, so no run risk is added for this. If M1's file has one, the schedule stops and names the chord, as "The rule" says.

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

One C++ build. Tasks A2 and B1 share one tree and one build. A3, C1, C2 and C3 are TypeScript and Python and need no C++ build. A second build happens only if the reviewer's C++ fix fails the first (agent rule 5).

## The tasks

Executors run on Opus and reviewers on Sonnet (agent rule 2). No executor builds or runs a test that needs a build (rule 14). Each branch gets one fresh reviewer (rule 5). The first plan's tasks A1 and B2 are gone: A1 was the new engine function the user refused, and B2 is folded into B1.

### PRE1: confirm the calls that made LS1

The main session. No blockers. Settles premise U5.

It reads its own record of the psb-ls1 run and the folder's launch and state logs, and confirms the run was made with `ch_start(human=True)`, `ch_run_chart`, `ch_wait_stats` and `ch_stop`.

Acceptance: the go request for LS1 names where each of the four calls was seen. A call that is not shown is marked never tried, and LS1 is split so that each never-tried call has its own step.

### C1: the hit trace agent and its data file

Executor (Opus), TypeScript and Python. Branch `claude/psb2-trace`, cut from main. Owned files: `tools/ch_mcp/hit_trace.json` (new), `tools/ch_mcp/agent/hittrace.ts` (new), `tools/ch_mcp/agent/misstrace.ts`, `tools/ch_mcp/miss_trace.json`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/kit_tools.py`), `tools/ch_mcp/tests/test_kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_kit_tools.py`), `docs/clone-hero/07-internals.md`. Tests it may run: `tools/ch_mcp/tests/test_kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_kit_tools.py`). No blockers. Uses premises C18, C19, C21 to C23 and settles U6.

The executor reads each hooked method's first bytes with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) on the 6142 DLL, and each field's name and offset from the dump, as `miss_trace.json` did. It adds what it reads to page 07 in the same commit. If the agent's bundled `.js` must be rebuilt, the executor says so in its report and the main session does it.

Acceptance, each a case in `test_kit_tools.py` unless it says otherwise:

- `hittrace.ts` holds no address, field name or offset of its own; all come in the start message from `hit_trace.json`. The reviewer greps the file for hex literals.
- The start refuses, and hooks nothing, when a method's first bytes differ from the file's, or a field resolves by name to another offset. The reviewer reads both refusals in `hittrace.ts` against the two in `misstrace.ts`.
- Every hook is on entry only. The reviewer greps `hittrace.ts` for `onLeave` and finds none.
- The stop reply's column list equals the Python side's field list for each of the four row kinds. The case fails if either side gains or loses a column.
- The miss trace's rows carry the note's flag word, and `miss_csv_rows` writes it. The case feeds a stop reply with a flag of 0x800 and one without and checks both rows.
- Page 07 has a block for each new fact, and `py -I `tools/ch_mcp/dump_facts.py` (removed; `git show b205e16ed:tools/ch_mcp/dump_facts.py`) --check` passes. The main session runs it, because it reads the dump.

### C2: `ch_run_chart` starts and stops the hit trace

Executor (Opus), Python. Same branch as C1, after C1. Owned files: `tools/ch_mcp/game_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/game_tools.py`), `tools/ch_mcp/server.py` (removed; `git show b205e16ed:tools/ch_mcp/server.py`), `tools/ch_mcp/tests/test_game_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_game_tools.py`), `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_game_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_game_tools.py`). Blockers: C1. Uses premise C15.

`ch_run_chart` gains `hit_trace: bool = False`. With it on, the hit trace starts beside the miss trace and its rows are written to `hits-<n>.csv` in the session folder when the play ends.

Acceptance, each a case in `test_game_tools.py`:

- With `hit_trace=True` the start message goes after the pad read line and before the play, and the stop goes when the play ends. The case reads the order of the messages the rig received.
- With `hit_trace=False` no hit trace message is sent at all.
- A start the agent refuses stops the run before the first press, and the reply gives the agent's words.
- A run writes one CSV row for each row the agent handed back, of all four kinds. The case hands back two of each and counts.
- A hit trace still in at teardown is taken out. The case tears down mid-run and checks the stop was sent.

### C3: the report of what each press took

Executor (Opus), Python. Same branch, after C2. Owned files: `tools/ch_mcp/hit_report.py` (removed; `git show b205e16ed:tools/ch_mcp/hit_report.py`) (new), `tools/ch_mcp/tests/test_hit_report.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_hit_report.py`) (new), `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_hit_report.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_hit_report.py`). Blockers: C2. Uses premises C19, C20.

Acceptance, each a case in `test_hit_report.py`, on rows written for the real report code to read:

- A hit whose note is not on the chord its frame's press was sent for is listed with both chords, the pad and the clock.
- A hit that came from the miss handler's grant is listed as a grant, not as a press. It is known by the miss trace's row for the same note.
- Every overhit row is listed with its pads and its frame's press.
- Every combo break is listed beside the miss, the overhit or neither that shares its frame. A break with neither is named as unexplained; the case has one.
- For a phrase `sp_compare` marks OFF, the report lists the rows between the phrase end before it and its own. The report asks `sp_compare` which phrases are OFF and never decides that itself. The reviewer reads the file for any meter arithmetic.
- A run with no steal, overhit or break prints none and exits zero.

### A2: the schedule writes one wrong-pad press for each left-out fill gem

Executor (Opus), C++. Branch `claude/psb2-schedule`, cut from main. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `docs/clone-hero/03-timing.md`, `docs/clone-hero/04-fills.md`. Tests it may run: none, they need a build. No blockers. Uses rows O1, O2, O3, O5, O6, O7, O8 and premises C1 to C4, C11, C12, C29 to C31, D1 to D4, G1, U8.

For each chord `fill_gem_left_out` names, the schedule writes one more press row: rule `skip_fill`, no gems, one pad, aim 0, and the fill chord's `window_band`. The pad is picked as "Which pad" says, by calls to `first_judge_ms`, `last_judge_ms`, `lane_bit` and `Chord::activation_note`. The task adds no function to `src/core`. The gem itself is still left out, and the chord row's `declined` and `kept_gems` stay as they are.

Acceptance, each a test in `tests/test_schedule_from_engine.cpp` on real charts from `testdata/input` unless it says otherwise:

- Every chord the schedule leaves a gem out of has exactly one `skip_fill` press, and no other chord has one. The test fails, by name, if the corpus holds no skipped fill, so it never passes on nothing.
- The press's pad is on no gem of any later chord whose `first_judge_ms` is at or before the fill's chart time (TM-27: equal is inside). The test asks the owners itself and fails naming the chord and pad. It fails by name if no fill in the corpus has such a later chord.
- The press's pad is on no gem of an earlier chord whose `last_judge_ms` is at or after the fill's chart time and that still has a press due or a gem left out. A chart written for the test has such a chord.
- The press's pad is never the pad of the gem `Chord::activation_note` names, nor of a kept gem of its chord.
- The press's aim is the chord's chart time and its band is the chord's `window_band`.
- A fill with no free pad stops the schedule, and the stop names the chord. A fill whose window overlaps another activation gem's window stops it and names both. Each has a test on a chart written for it.
- A skipped fill that needs an early hit (`early_fill_needs_timing` true) gets no `skip_fill` press, because its gem is pressed.
- `src/core` is not in the diff. The reviewer checks.
- FL-46's Hydra line on page 04 and TM-71's on page 03 say the schedule now presses a wrong pad and name the owners it calls.

### B1: the margin, in the schedule

Executor (Opus), C++. Same branch, after A2. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `docs/agents/clone-hero-mcp.md`. Tests it may run: none, they need a build. Blockers: A2. Uses rows O4, O5, O9, O10, O11, O13, O14 and premises C5 to C10, C27, C28, C30, C32, G2, G3, U7.

One constant in `tools/replay_schedule.h` holds the 5 ms, with the user's words beside it. The header comments there and in `tools/replay_schedule.cpp` that say the schedule keeps no millisecond constant name it as the one exception. The schedule applies "The rule" of Part B and the same-pad line of "Where the margin meets chart order on one pad" where it works out each banded press's aim and band. It adds no gap between presses. The schedule's `constants` object carries the constant out, so no reader types it again. `src/core` is not changed.

Acceptance, each a test in `tests/test_schedule_from_engine.cpp` over `testdata/input` unless it says otherwise. Every test reads the constant by name and never types 5. Each corpus test fails by name if the corpus holds no press of its kind.

- Every late gem aims the constant after the latest of three owner answers: its `late_gem_band` front, `first_judge_ms` of its own chord, and `first_judge_ms` of every earlier chord. A chart written for the test has an earlier chord whose window opens after the end, so the test fails if that limit is dropped.
- Every press banded by `end_band` whose chart time is before the end by less than the constant aims the constant before the end. One whose chart time is the constant or more before the end aims at its chart time.
- Every press banded by `end_band` whose chart time is on or past the end has no aim, and its band's front is the constant after the latest `first_judge_ms` among its own chord and every earlier chord. A chart written for the test copies the shape of chords 32382 and 32383: a chord with a shorter side just before a squeeze-out. The test fails if the earlier chord's opening is dropped, and fails if the own front edge is dropped.
- Every aim and every band the schedule writes lies inside its chord's `window_band`.
- Every `plain`, `anchor` and `needs_no_timing` press has the band and aim the schedule gives it on main. The test compares with the owners (`window_band`, the split's anchor target), not with a saved file.
- On one pad, taken in chart order, no two aimed presses are out of order or equal, and the aimless one of any pair is the one that does not carry the margin: for two end-judged presses the earlier, for a late gem followed by another press the later. One chart written for the test copies chords 2164 and 2165 (two same-pad presses within the constant of one end) and a second copies chords 15136 and 15137 (a late gem before a plain press on its pad). The test runs the schedule's own guard over the written file and gets no failure. It fails if the later press of the first pair loses its aim, and fails if a press that keeps its aim is judged later than the constant before its end.
- A press that loses its aim keeps a band front at the constant after the latest `first_judge_ms` among its own chord and every earlier chord, and its band's back edge is unchanged.
- A press that cannot be the constant clear of both its limits stops the schedule, and the stop names the chord and both limits. One chart written for it has the end less than twice the constant after the earliest point. A second has a late gem whose earliest point is less than the constant before its window's back edge.
- The tests in `tests/test_replay_schedule.cpp` that pin a late gem's aim to its band's front are rewritten to the rule above.
- `src/core`, `src/app`, `src/ui` and `src/pathbuilder` are not in the diff. The reviewer checks. That is the check that no engine judge time and no screen moves.
- The schedule section of `docs/agents/clone-hero-mcp.md` states the rule and points at the constant.

### A3: the player, the kit agent and the dry run carry a press with no gem

Executor (Opus), Python and TypeScript. Branch `claude/psb2-agent`, cut from main. Owned files: `tools/ch_probe/experiments/play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`), `tools/ch_probe/tests/test_play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/tests/test_play_chart.py`), `tools/ch_mcp/kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/kit_tools.py`), `tools/ch_mcp/tests/test_kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_kit_tools.py`), `tools/ch_mcp/agent/frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py`), `tools/ch_mcp/tests/test_frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_frame_dry_run.py`), `tools/ch_probe/experiments/sp_compare.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/sp_compare.py`), `tools/ch_probe/tests/test_sp_compare.py` (removed; `git show b205e16ed:tools/ch_probe/tests/test_sp_compare.py`). Tests it may run: those four test files. No blockers. Uses premises C13, C24, C25. It conflicts with C1 on `kit_tools.py`, so it is cut after C1 merges.

Today a press's lanes come from its gems (row C13). A `skip_fill` press has none, so its lane comes from the row's own pad, through the same colour and cymbal table the gems use.

Acceptance:

- A schedule with a `skip_fill` row loads, and its press has one lane, the row's pad. The case reads the lane from the table by the row's colour and cymbal.
- The play entry for it carries its aim and band like any other entry, and the kit agent's scheduler is not changed. The reviewer checks `press_schedule.ts` is not in the diff.
- The run's press log marks the row `skip_fill`, and the status line counts it apart from sent and declined presses.
- The dry run names a `skip_fill` press read outside its band, and one never pressed, the way it names any other.
- `sp_compare` and the press log's readers skip a press with no gems where they read a gem. Each reader that indexes a press's gems has a case with a `skip_fill` row.

### M1: build, test, make the schedule, dry run

The main session. Waits for A2, B1, A3 and their reviews. One build.

It runs the tests the merge's precheck lists. It makes the 10 ms schedule from the same dump and path index LS1 used, then runs the dry run on LS1's frame log.

Acceptance:

- The schedule writes a file, its replay is faithful and its total is the dump's. A stop goes to the user with the chord it names.
- The file holds 355 `skip_fill` presses, one on each chord the LS1 schedule marks `declined`. A different count is reported, not adjusted.
- The file's presses near an end match Part B's counts: 26 late gems, 391 moved aims and 364 moved band fronts, 115 presses that lost their aim to same-pad order, and the ten chords of the table read as the table says. A difference is reported, not adjusted.
- The dry run exits zero, or every gem it names is shown to the user before LS2.
- The report lists every press with no aim that waits behind a same-pad press aimed less than the constant before its own end. The go request for LS2 names them (run cause 22).

## Known causes of a miss or a wrong score on the next runs

The main session shows this list in each go request. Causes 1 to 25 are the earlier plan's and still stand, except where a line below changes one.

- Cause 22, now seen. A press sent before an earlier chord's window opens reaches no note and is an overhit. It cost two notes in LS1. Under Part B all eight presses that were exposed go no earlier than 5 ms after that window opens: chords 32383, 55466, 1041, 29414, 53575, 61912, 88129 and 97304. Chords 80649 and 94841 aim 46.82 and 50.79 ms after it. The other side is closed on this path: no press with no aim goes down later than 5 ms before its end, because the same-pad press ahead of it is moved earlier or loses its own aim (row R13). It stays open only if M1's file shows otherwise, and M1 lists any such press.
- Cause 25, now measured. In LS1 the game activated 379 times against 306 planned.

New with this plan:

26. The wrong-pad press has never been seen in a run. The code says the fill gem takes it; LS2 is the first test.
27. If Star Power is not ready in the game when a wrong-pad press lands, the press is an overhit and the fill gem is a miss too. In LS1, 54 left-out gems reached the miss handler with Star Power not ready (53 under half, 1 active, row R4). The steal chain that caused most of that drift should be gone, but that is not proven.
28. If the game did not spawn a fill Hydra planned to skip, its gem has no flag, so the wrong-pad press is an overhit and the gem is a miss. Six gems in LS1 look like this (premise U2).
29. The wrong pad is free at the fill's chart time. A long frame can carry the press to a later read, when a later chord with that pad may have its window open. The press then hits that chord's note. LS1's longest frame steps are in its frame log.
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

None. The user's rulings 4 and 5 are filed (rows U7, U8) and settle Parts A and B. The same-pad order under the margin is answered by the schedule's guard and the kit agent (row C32), and the count that would have been a run risk is zero on LS1 (row R13).

## Out of scope

- Tracing each of LS1's 200 stolen fill gems and 73 extra activations from the old files. LS1 of this plan records them directly.
- A margin on `window_band`, or on any edge a squeeze does not depend on. A plain press and an anchor aim inside their window already; the smallest anchor room on this path is 43.70 ms (row R8).
- Any change to `src/core`. No band function, split or judge time changes.
- Fills passed over after the last activation (`Path::trailing_skipped_fill_ticks`). The schedule presses them in full today and this plan leaves that.
- Any change to a Hydra screen. No screen reads a band or a press.
- A hook or gate that can refuse. This plan adds none.

## Owner map

The brief asked the planner to write this map. Every row names an owner or the calls that answer it.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: Which fills did the path pass over without activating? | `Activation::skipped_fill_ticks`, `src/core/model.h:702-707` | "The fills the path was shown and passed over before this activation, in chart order." | found |
| O2: Is the activating gem of a passed-over fill left unpressed? | `fill_gem_left_out`, `tools/replay_schedule.cpp:98-106` | "Whether the schedule leaves out the gem of the k-th fill `act` passed over. The answer is early_fill_needs_timing's, asked on that fill's own figure" | found, tool only |
| O3: Which gem of a chord is the one the game activates on? | `Chord::activation_note`, `src/core/model.h:297` | "The note Clone Hero flags to activate Star Power on this chord" | found |
| O4: Where may a press land to be paid by the end, or to fall after it? | `end_band` and `late_gem_band`, `src/core/squeeze_split.h:135-143` | "A press that must be judged by the Star Power end `end_ms` to be paid inside: from the window's front edge to that end"; "A squeeze-out's late gem: after its own end `end_ms`, up to its window's back edge." | found |
| O5: When may a note be hit and still count? | `first_judge_ms`, `last_judge_ms`, `src/core/note_window.h:64-65` | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." | found |
| O6: Which pad is a note on? | `lane_bit`, `src/core/model.h:77`, read through `same_pad`, `src/core/pad_order.h:25` | "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." | found |
| O7: Does a fill with time to spare appear however the note before it is hit? | `early_fill_needs_timing`, `src/core/model.h:398-403` | "A fill with time to spare spawns however the player hits the activation." | found |
| O8: Which pad can be hit at this moment so that no note takes the press? | No one function. The schedule answers it by three calls. Which chords have an open window: `first_judge_ms` and `last_judge_ms` (O5). Which pads their gems are on: `lane_bit` (O6). Which gem activates: `Chord::activation_note` (O3). The user's words say to pick from what Hydra knows and add no code for it. `same_pad_walk` is not the owner: it takes a hit on a chord's own note. | O5, O6 and O3's words above. The user: "hydra already knows what the activation chord is. you just need to pick something different" | found, by calls; the user's words are row U8 |
| O9: Where in its band does a press aim? | Engine: `band_middle_ms`, `src/core/squeeze_split.h:128-130`, read only by the squeeze split. Tool: `band_aim_ms`, `tools/replay_schedule.h:86-92`, read by every press the schedule writes. | Engine: "where a banded press aims, the same room from each edge (the user's equal split)". Tool: "A chord time on the band's last point or after it ... has no aim: the press goes on the first read inside its band (the user's option 3)." | split; the earlier plan left it so. This plan changes the tool half only, by the user's margin (O10) |
| O10: How far clear of a real squeeze limit should a press aim? | The number is the user's, filed. Each limit has its owner: the end, O4; the press's own window, O5; an earlier chord's window opening, O11. | The user: "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin" | found: the ruling gives the number, the owners give the limits |
| O11: Can the game reach this chord yet, or is an earlier chord's window still closed? | `first_judge_ms`, `src/core/note_window.h:64`, asked of each earlier chord. A chord's window has opened when the clock is at or past that time. TM-50 states the game's walk exit. | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." TM-50: "The walk also ends at the first chord whose window has not opened, so a chord past it is not in the array that update and no press can reach it." | found, by call |
| O12: Did the game credit this phrase? | `_check_phrase_rises`, `tools/ch_probe/experiments/sp_compare.py:394` (removed; `git show b205e16ed:tools/ch_probe/experiments/sp_compare.py`) | "phrase rises: each phrase-end chord's own rise in the SP amount" | found, tool only |
| O13: Are the presses on one pad in chart order? | `pad_press_order_failure`, `src/core/pad_order.h:108-114`, for the schedule's aimed presses. The kit agent keeps the same order in the run for every press. | "it returns the place of the first chord whose press is outside its own window ... or is not strictly after the press before it" | found; where it meets the margin, "Where the margin meets chart order on one pad" |
| O14: Who puts presses on one pad in chart order inside a run, and with what gap between them? | The kit agent: `waitsOnPad`, `tools/ch_mcp/agent/press_schedule.ts:393-405`, and the schedule's guard (O13). Neither holds a millisecond gap: the guard asks "strictly after", the kit agent waits for the earlier press to be settled. A grep of `tools/replay_schedule.*`, `src/core/pad_order.*` and `tools/ch_mcp/agent/press_schedule.ts` for a same-pad step found none. | "an entry waits while an earlier entry on one of its elements is still pending." | found; no gap exists, so the plan adds none |

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Each left-out fill gem gets exactly one wrong-pad press, and no other chord gets one | Part A; A2 | A2 | corpus test; fails by name on a corpus with no skipped fill |
| The wrong pad is on no later chord whose window has opened, equal counted as open | "Which pad" | A2 | corpus test that asks `first_judge_ms` and `lane_bit`; fails by name with no such neighbour |
| The wrong pad is on no earlier chord still waiting in an open window | "Which pad" | A2 | test on a chart written for it |
| The wrong pad is never the activation gem's pad or a kept gem's | "Which pad" | A2 | corpus test |
| The wrong press goes at the fill chord's chart time, in its window | "Which pad" | A2 | aim and band test |
| No free pad, or two activation gems in one window, stops the schedule and names the chords | "Which pad"; "Does it activate" | A2 | two tests on charts written for them |
| A fill that needs an early hit gets no wrong-pad press | A2 | A2 | corpus test |
| No new engine function is added for the wrong pad | Short version | A2 | reviewer checks `src/core` is not in the diff |
| The wrong-pad press does not activate in the game | "Does it activate" | LS2 | LS2's pass line: a hit on the gem and no activation row in the press's frame |
| The margin is 5 ms, the user's number, typed once | Part B | B1 | every test reads the constant by name; reviewer greps for a second 5 |
| A late gem aims 5 ms after the latest of its end, its own front and every earlier chord's opening | "The rule" | B1 | corpus test, and a written chart where an earlier window is the limit |
| A press less than 5 ms before the end it must be judged by aims 5 ms before it; one farther away keeps its chart time | "The rule" | B1 | corpus test |
| A press with no aim keeps no aim, and its band starts 5 ms after the later of its own front and every earlier chord's opening | "The rule" | B1 | corpus test, and the written chart shaped like chords 32382 and 32383 |
| Every aim and band stays inside its chord's own window | "The ten chords" | B1 | corpus test against `window_band` |
| An edge the squeeze does not depend on gets no margin | Part B | B1 | corpus test: plain, anchor and no-timing presses keep main's band and aim |
| A press that cannot be 5 ms clear of both limits stops the schedule and names the chord | "The rule" | B1 | two tests on charts written for them |
| The engine is not touched, so no judge time and no screen moves | "What moves" | A2, B1 | reviewer checks `src/core`, `src/app`, `src/ui` and `src/pathbuilder` are not in either diff |
| The ten chords read as the table says, and the counts of moved presses hold | "The ten chords" | M1 | M1 reads them from the new file and reports any difference |
| On one pad the press that does not carry the margin loses its aim, so no two presses are equal or out of order and no gap is made up | "Where the margin meets chart order on one pad" | B1 | written charts shaped like chords 2164/2165 and 15136/15137, the guard run over the file; M1 reads the 115 |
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
| Every press with no aim that waits behind a same-pad press is judged no later than 5 ms before its end | Run cause 22 | M1 | M1's report line lists any that is not; the go request for LS2 names them |
| Every known run risk is shown before each run | Known causes | LS1, LS2 | the go request holds the list |
| No step chains two never-tried calls | The live steps | PRE1 | each `Calls:` line; PRE1 splits LS1 if a seen marker fails |
| A failed run is not repeated | LS1, LS2 | LS1, LS2 | each step's cap of one run |
| Nobody adjusts either score | LS3 | LS3 | LS3's pass line |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| G1: The user said to play a wrong note to skip a fill. | ruling | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\rulings\clone-hero.md:65` `intentionally play the wrong note when you want to skip a fill` | checked 2026-11-28 |
| G2: The user said to aim for a bigger window near an end. | ruling | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\rulings\clone-hero.md:66` `you dont have to cut it so close` | checked 2026-11-28 |
| G3: The user allowed one number, a 5 ms safety margin. | ruling | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\rulings\clone-hero.md:67` `aim for a 5ms safety margin` | checked 2026-11-28 |
| C1: The schedule leaves a passed-over fill's gem out exactly when the fill needs no early hit. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:104-106` `return !early_fill_needs_timing(act.skipped_fill_e_offsets.at(k));` | checked 2026-11-28 |
| C2: The gem left out is the one `Chord::activation_note` names; the chord's other gems are kept. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:88-95` `if (notes[k].color != top) out.places.push_back(k);` | checked 2026-11-28 |
| C3: The left-out chords are collected in one place, from each activation's passed-over list. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:291-292` `if (fill_gem_left_out(act, k)) declined.insert(act.skipped_fill_ticks[k]);` | checked 2026-11-28 |
| C4: A fill that needs no early hit is one with time to spare. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:401-403` `inline bool early_fill_needs_timing(double e_offset) {` | checked 2026-11-27 |
| C5: `end_band` runs from the window's front edge to the end, or to the window's back edge when the end is later. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:99-102` `return Band{first_judge_ms(chord_ms, side_ms), std::min(end_ms, last_judge_ms(chord_ms, side_ms)), false};` | checked 2026-11-28 |
| C6: `late_gem_band` runs from the end, strict, to the window's back edge. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:104-106` `return Band{end_ms, last_judge_ms(chord_ms, side_ms), true};` | checked 2026-11-28 |
| C7: The schedule takes a note's end band from `end_band`, for a plain note paid on an end and for a squeeze-out's inside gems. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:655` `const Band band = end_band(c.ms, side, e->second);` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:629` `const Band inside_band = end_band(c.ms, side, inside_end);` | checked 2026-11-28 |
| C8: A press whose chart time is on or past its band's last point has no aim; one before the band's front aims at the front. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:76-81` `if (chord_ms >= band.to_ms) return std::nullopt;` | checked 2026-11-28 |
| C9: A squeeze's late gem takes the engine split's band as it is. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:638-639` `late.band = s.squeeze_band;` | checked 2026-11-28 |
| C10: The engine reads a band near an end only for its middle, in the squeeze split. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:120-122` `s.squeeze_aim_ms = band_middle_ms(s.squeeze_band) - g.squeeze_ms;` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:93` `double band_middle_ms(const Band& band) { return (band.from_ms + band.to_ms) / 2.0; }` | checked 2026-11-27 |
| C11: Hydra's TM-50 guard answers for planned presses meant for their own chords. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\pad_order.h:108-114` `std::optional<int> pad_press_order_failure(const ChordTimes& chords, std::vector<PlacedHit> presses);` | checked 2026-11-28, the whole header read |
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
| C24: The kit agent sends an entry on the first read inside its band, at or past its aim, and tests only the read it is on. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\press_schedule.ts:42-47` `An entry goes down on the first pad read that is inside its band, at or` | checked 2026-11-28 |
| C25: The dry run names a press read outside the band the schedule wrote. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\frame_dry_run.py:390` `name(seq, "read outside its band")` | checked 2026-11-27 |
| C26: Hydra's fill deadline rule: a fill spawns when Star Power was ready by the deadline, or late by no more than the early-fill window. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:362-370` `inline bool fill_refuses(double e_offset, double window_ms) { return e_offset < -window_ms; }` | checked 2026-11-27 |
| C27: The kit agent sends the presses on each pad in chart order: a press waits while an earlier press on its pad is still pending. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\press_schedule.ts:55-57` `an entry waits while an earlier entry on one of its elements` | checked 2026-11-28 |
| C28: The schedule's guard skips a press with no aim, and fails an aimed press that is not strictly after the one before it on its pad. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:670` `if (!p.aim_ms) continue;` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\pad_order.cpp:155` `if (!inside || (before && !(*before < h.judge_ms))) return h.chord_place;` | checked 2026-11-28 |
| C29: `same_pad_walk` walks the pads of notes the moved chord has, and throws on a note place the chord lacks. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\pad_order.cpp:73-76` `is not in the moved chord` | checked 2026-11-28 |
| C30: A window opens at the chord's time less its side and closes at the chord's time plus its side. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\note_window.cpp:49-50` `double first_judge_ms(double chord_ms, double side_ms) { return chord_ms - side_ms; }` | checked 2026-11-28 |
| C31: `window_band` is a chord's whole window. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\squeeze_split.cpp:95-96` `Band window_band(double chord_ms, double side_ms) {` | checked 2026-11-28 |
| C32: Neither the schedule, its guard nor the kit agent holds a millisecond gap between same-pad presses. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.h:17-18` `The schedule keeps no millisecond constant of its` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\pad_order.cpp:155` `before && !(*before < h.judge_ms)` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\agent\press_schedule.ts:393-405` `waitsOnPad` | checked 2026-11-28, a grep of the three files for a pad step found none |
| D1: A press goes to the first unhit note on its pad in the open windows, and the walk stops at the first chord whose window has not opened. | data | `TM-50` `The walk also ends at the first chord whose window has not opened` | checked 2026-11-28 |
| D2: A pad no note took goes to a fill's activation gem in the window, when Star Power can activate, and the gem is hit without activating. | data | `TM-50` `it is then hit through slot 11 without activating` and `SP-20` `A press on the wrong pad while a fill-end note is in the window also hits that note, without activating.` | checked 2026-11-27 |
| D3: A press on the gem's own pad, while Star Power can activate, activates and then hits the gem. | data | `TM-50` `first calls the activation (slot 14, FL-31) and then hits the note` | checked 2026-11-28 |
| D4: A leftover press that nothing takes is an overhit and breaks the combo; no run has shown any let-off. | data | `TM-71` `No run has shown any of the let-offs` | checked 2026-11-27 |
| D5: Star Power can activate only when it is off and the meter holds at least half the bar. | data | `SP-16` `The player can activate only when Star Power is off and the meter holds at least half the full bar` | checked 2026-11-27 |
| D6: An unhit fill gem is granted while Star Power can activate and is a miss when it cannot. | data | `FL-31` `When Star Power can be activated, a missed fill-end note is granted as a hit` and `FL-46` | checked 2026-11-27 |
| D7: The miss handler runs once per unhit gem, and the note's state word tells a miss from a grant; the miss trace sees no break that does not come from a miss. | data | `IN-104` `a hook on the handler's entry sees every gem the game marked missed, one call each` | checked 2026-11-27 |
| D8: The combo break is slot 20 of the base engine and zeroes the streak. | data | `IN-87` `The combo break, virtual slot 20 of the base engine` | checked 2026-11-27 |
| D9: A missed phrase gem, or any combo break after a phrase note, strips the phrase's award. | data | `SP-48` | checked 2026-11-27, the heading read |
| D10: Activation is the method at RVA `0x20F5640`; it sets the active flag, adds one to the activation counter and doubles the multiplier. | data | `SP-19` `adds one to an activation counter` | checked 2026-11-27 |
| R1: LS1's stats: 142,078 of 142,336 notes hit, 2 excess hits, 944 of 961 phrases, 379 activations. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\scorestats-Hail_The_Sun_-_Discography_2025-20261127-231320.json` `"sp_activations": 379` | checked 2026-11-27 |
| R2: LS1's schedule holds 99,163 chords, 306 activations and 355 `declined` chords, each with one gem left out; 20 passed-over fills are not left out. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, the 355 and 306 counted again by script |
| R3: LS1's miss trace has 357 rows, 258 `missed` and 99 `granted`; of the 355 left-out gems 95 were granted, 60 missed and 200 have no row. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script; rows matched to chords by note time and pad |
| R4: By the last watch row before each miss-handler call, the 60 missed left-out gems split 53 with the meter under half, 1 with Star Power on and 6 with it ready; all 95 granted ones were ready. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\sp_watch-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` | checked 2026-11-27, counted by script |
| R5: At chords 21630, 30562, 51483, 66486, 81566 and 85762 the watch read the meter at 7,200 with Star Power off from 44.77 to 60.64 ms before the chord, and 3,600 on the row before; the schedule's planned ready time plus `e_offset_ms` puts each fill's deadline at or before that rise. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\sp_watch-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27; the watch steps about 4.5 ms, so each rise is known to that step |
| R6: Chords 32383 and 55466 each have a press judged 1.59 and 3.80 ms before the window front of the chord before them (32382 and 55465), and their own fronts are 2.11 and 4.38 ms earlier than those; the six chords 1041, 29414, 53575, 61912, 88129 and 97304 have fronts 13.52 to 22.55 ms earlier and were judged 10.54 to 50.94 ms after the earlier front. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\press-1.csv` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27; the window fronts read again from the schedule 2026-11-28, the press log not reopened |
| R7: No two left-out chords' windows overlap, and none is within 100 ms of an activation chord. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-27, counted by script |
| R8: The schedule bands 5,475 presses near an end: 5,432 `sp_end`, 16 `squeeze_out_inside`, 26 `squeeze_out_late` and 1 `squeeze_in`. 364 have no aim, 391 more aim less than 5 ms before their band's last point, and the narrowest band and the smallest anchor room are 43.70 ms. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, the rule counts, 364 and 391 counted again by script; the 43.70 is the 2026-11-27 count |
| R9: LS1's last traced miss was on frame 1,284,865. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` | checked 2026-11-27 |
| R10: The ten chords' gems, rules, chart times, window edges, band edges and earlier chords' window fronts are as "The ten chords" gives them. In each of the six squeeze-outs the cymbals are `squeeze_out_inside` with no aim and the kick is `squeeze_out_late`. Each of chords 1041, 29414, 53575, 61912, 88129 and 97304 has an earlier press on one of its pads that is due after its new band front. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, read by script, each chord's rows printed |
| R11: Under Part B's rule on this schedule: 26 late gems move 5 ms later, all 26 limited by their end, the least room to a window back 38.70 ms (chord 92196); 391 aims move earlier by 0.05 to 4.99 ms; 364 band fronts move later, 356 by 5 ms and 8 by 7.11 to 27.55 ms; 340 of the 364 wait on an earlier same-pad press past their new front, 174 of them on one aimed 5 ms or less before their own end (row R13 settles these); no press has its own two limits under 10 ms apart. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, worked by script from the file's chart times, sides and bands; the new schedule does not exist yet, and M1 reads these again from it |
| R12: At the 355 left-out chords' chart times, a fixed pad outside the chord is on a later chord with an open window at 2 fills for pad 0x8, 47 for the kick, 48 for 0x10, 49 for 0x80, 54 for 0x4, 107 for 0x40, 121 for 0x20 and 270 for red; chord 2435 has red and pad 0x40 and its window opens at 8,974.82 ms; every fill has a free pad, the fewest is 1 at 8 fills, with the kick counted or not; no fill has an earlier chord with a press still due. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, counted by script |
| R13: Under Part B's rule and the same-pad line, worked on LS1's schedule: 115 presses lose their aim (107 end-judged, 8 plain); after that no press is outside its own window or past its end, none the squeeze depends on is pushed off its aim, and none judged by an end is judged later than 5 ms before it. Chords 2164 (no aim) and 2165 (aim 8,198.34); 15136 (aim 56,460.19) and 15137 (no aim). The model treats the gap between two same-pad presses as no time, since the file holds none. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\schedule.json` | checked 2026-11-28, worked by script from the file's chart times, sides and bands; M1 reads it again from the new file |
| U2: The six ready-but-missed fill gems carried no activation flag, because the game never spawned their fills. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\misses-1.csv` holds no flag column | LS1; blocks nothing |
| U3: The 200 left-out gems with no miss row were each hit by a later press on their pad, and the 73 extra activations came from those hits. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\press-1.csv` does not say which note a press took | LS1; blocks nothing |
| U4: The hit trace's hooks do not lengthen the game's frames enough to move presses. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\frame_clock-1.csv` is the run without it | LS1; blocks nothing |
| U5: The psb-ls1 run was made with `ch_start(human=True)`, `ch_run_chart`, `ch_wait_stats` and `ch_stop`. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\psb-ls1\launch-20261127-230602.jsonl` shows a launch at speed 5000 and names no tool call | PRE1 |
| U6: The first bytes of the four hooked methods, and the names of the note's flag field and the engine's pressed-pads field, as the dump and the DLL give them. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\miss_trace.json` holds them only for the miss handler | C1 |
| U7: The user said the margin is 5 ms on top of whatever the squeeze already calls for. | ruling | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\rulings\clone-hero.md:68` `that means 5ms on top of whatever the squeeze already calls for` | checked 2026-11-28 |
| U8: The user said the wrong pad needs no new code, only a different pick. | ruling | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\rulings\clone-hero.md:69` `hydra already knows what the activation chord is. you just need to pick something different` | checked 2026-11-28 |
