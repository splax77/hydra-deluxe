# Plan: presses from Hydra's bands, pressed by the kit agent, proved by the dry run

Planners PSB-P and PSB-P2, session 39b8f4a1-c2d8-4077-8702-485c969b4fe4, 2026-11-27. Brief: `docs/plans/2026-11-27-press-schedule-bands-brief.md`. Scout notes: `docs/plans/2026-11-27-press-schedule-bands-scout-notes.md`.

## The short version

The goal is one live run of Hail The Sun - Discography (2025), Expert Pro Drums 2x Bass, at 5000% speed, whose recorded score equals 38,880,215. That number is `paths[4].total` in the 10 ms dump (row R1).

Three parts change.

The schedule stops placing presses. For each gem it writes the chart time, one band taken from one engine owner, and its order. It walks nothing, takes no middle of a band and overlaps no two bands.

The kit agent starts reading the band. Today it presses on the first pad read at or past the aim and tests no band (row C7). After this plan it presses on the first read that is inside the band and at or past the aim.

The dry run starts naming failures. Today it prints each press's band beside its read clock and names nothing (row C9). After this plan it names every gem whose read lies outside its band and every gem never pressed, and it fails when it names one.

Three rows of the Premise map are still unchecked: U6, U7 and U9. Each names the task that settles it. They are listed again at the end of the Premise map.

## The press rule, worked out from the owner map

Each gem gets one band from one owner. Nothing combines two owners.

A plain note's band is its whole window (O1, `window_band`, row C6). A note that Hydra pays inside Star Power takes the band `end_band` gives when its window reaches past the end it is paid by, that is, when the window's last judged point (`last_judge_ms`) is later than that end (O9 says it must be paid inside, O1 gives the window's last point, O14 says where the press may land, rows C3 and C11). This reaches every gem paid inside within one window side before an end, not only the 363 paid on an end or after it. The reason: a read inside the plain window but past the end is judged without Star Power (rows D1, D2), so a plain window band would let the dry run pass a press that loses the points Hydra counted. A note paid inside whose window ends before the end keeps its plain window. The end each band uses is a half of row O7, and this plan does not settle it: see Question 6. A squeeze-out's late gem takes `late_gem_band` (O11, O14, row C4). A squeeze's two presses take the engine split's values as they are: the anchor's judge target and the squeezed press's band (O12, O13, and the engine half of O15).

The aim is the chart time. Two cases move it, and both come from the brief.

1. The chart time lies before the band's front. This is a squeeze-out's late gem: its band starts after the end. The aim becomes the band's front, so the press goes on the first read past the end.
2. The chart time is on the band's last point or after it. This is a note Hydra pays inside whose chart time sits on the end or up to 3 ms after it. The brief's clamp would put its aim on the end. But the game pays a hit by the clock of its read, and only a clock exactly on the end still pays (rows D1, D2). So a read that is both at or past that aim and inside the band almost never comes. The brief settles this case with the user's option 3: the press goes on the first read inside its band. So this gem carries no aim.

The agent's rule is then one sentence. A gem goes down on the first pad read that is inside its band, at or past its aim when it has one, and after its order allows.

Order is per pad, in chart order (O3, and the engine half of O4), with the activating gem first in its chord (O5). A later gem on a pad waits for the earlier gem on that pad to have gone down. How soon the pad may go down again is the game's rule: back-to-back reads on the GetButtonDown path, one read later on the GetButton path, and the kick always follows the GetButtonDown rule (rows D4, D5, C8).

No part of this needs to know that a read is the last one before an end. The agent only ever tests the read it is on.

The old schedule file holds 251 payments at offset 0 and 112 after an end, the largest 2.97 ms after (row R3). Those are the notes case 2 covers. Two more payments sit 0.0134 and 0.0137 ms before an end, in chords 21309 and 34026 (row R3). Under the rule above they take `end_band` too, and keep their chart time as their aim. A read is rarely inside a gap that small (the live-6 read step had a smallest value of 0.1782 ms and a median of 0.2344 ms, row D10), so the dry run will most likely name both. They are shown to the user before LS1 and nothing is adjusted for them.

## What an early press does, from the scout notes

A case 2 gem can go down up to one window side before its chart time. The scout notes checked what that changes. Each answer below became a check, a run cause or nothing.

**The multiplier.** Pressing pads out of chart order across pads changes no multiplier on this path. The notes read `score.json`: after chord 30 the multiplier is 4 on every chord, and none of the 363 end chords has a streak under 40. The game works the multiplier from the streak (row D6). Star Power doubling goes by the judged clock (rows D1, D2), which the band already covers. That reading of `score.json` is the scouts', so it is row U9, and T5 checks it on the new file.

**`ends_sp`.** It is only a label on a chord row. Nothing reads it (row C12). The plan uses it for nothing.

**A clamped end.** When a phrase fills the bar, the game puts the end one full bar after the collecting hit's own clock (rows D7, D8). So if a collecting note is pressed early, that end moves earlier, and Hydra counted it at chart time. The notes found that of the 363 end chords only 12 end a phrase, and all 12 are squeeze-outs whose late gems go after the end. Whether any end on path 4 is a clamp was not read. So T1 carries the engine's `clamp_tick()` out for each activation (row C13), and T5 checks that no gem without an aim sits on one. This is also run cause 21.

**The activation's start.** A hit judged before the activating press is paid single (row D9). Hydra counts by tick (row C14). The schedule does not cut a band at the start, because that would add a condition to an owner. Instead the dry run checks that every gem an activation pays is read after that activation's activating gem (T4). The notes say the cut never bites on this path: the shortest activation is 63.16 ms and the window side is 48.15 ms. That is part of row U9, and T6's dry run is what proves it.

**The game's window order.** The game's press handler stops at the first chord whose window has not opened (rows D3, D11). The notes found 158 chords on path 4 whose window front is earlier than the front of the chord before them. Eight are end presses: 1041, 29414, 32383, 53575, 55466, 61912, 88129 and 97304. For those, the game may admit the press only once the earlier chord's window opens. A press judged before its gem's window opens is an excess hit and breaks the combo (row D12). Whether the handler really holds these eight back is not settled by any page. The plan adds no rule for it. T6 reports, for each of the eight, the read clock of each gem beside the window front of the chord before it, both read from the files. A gem read before that front is shown to the user before LS1. It is run cause 22.

**The bot's window.** A bot's window opens at the note's own time, with no early half (row D13). So an early press only hits when the kit agent plays as a human. LS1 starts the game with `human=True`. It is run cause 23.

## The 9957 activation under this rule

These numbers are from the old 10 ms schedule file, `schedule.json` (row R2). Times are song ms at 5000%.

Chord 9957 activates at 36518.434. It is kick, red and green cymbal. Chords 9958 to 9980 are kick, red and blue cymbal, about 2.9 ms apart. Chord 9980 sits 2.899 ms before the end. Chord 9981 sits exactly on the end, at 36586.226, and is kick, red and green cymbal. Chord 9982 sits 2.778 ms after the end and Hydra still pays it inside. Chord 9983 has no payment. Every chord's window side is 48.15 ms.

Chord 9957: the gem `Chord::activation_note` names goes down first, on the first read at or past 36518.434. The other two go down on the read after.

Chords 9958 to 9980: each gem aims at its chart time. Nothing is walked early. Chord 9980 has 2.899 ms of room before the end.

Chord 9981 (case 2): its kick and red wait for 9980's kick and red, then go down on the next read their pad allows. That is about one read after 36583.327, so about 2.6 ms before the end. Its green cymbal has no earlier unhit green cymbal, so it goes down on the first read at or past the band's front. The front is 36586.226 less 48.15, so 36538.08. That is about 48 ms before its chart time, while chords near 9964 are being played. This is Question 1.

Chord 9982 (case 2): its band ends at the end too. Its kick and red wait for 9981's, so they go down one or two reads after them. Its blue cymbal waits for 9980's blue cymbal, then goes down on the next read.

Chord 9983 on: plain notes at their chart times, after the end.

What the dry run must check here: every gem of 9957 to 9982 is read inside its band; every gem of 9958 to 9982 is read after 9957's activating gem; every gem of 9983 is read after the end; on each pad the gems go down in chart order; and no gem is left unpressed. It names each gem that fails, with its read clock and its band.

## What is kept and undone of `claude/sfe-t2`

The scout notes list this by function and commit. The planner opened the lines named in rows C5, C11, C12, C15, C16 and C17 on `claude/sfe-t2` and they hold. The rest of the list is the scouts' reading, and T1's executor checks each function against the code before removing it.

**Kept as it is.**

- 814e483df, except its multiplier-grouping change, which is Question 5. It removes the live re-aim keys and their dead functions, adds each gem's `pad`, and writes `deact_tick` and `window_end_tick` under their own keys.
- 8a3eb541d and 887c31238, the T2a tests.
- From 52d2d6b90: the removal of the old placement rules (the same-pad floor, runs, chain spacing, read plan, refusal cascade, `anchor_lead_ms`, `kPlanSlopeStepMs`, `far_press_refusal`, `chain_judge_times`, `span_judge_times`); the squeeze presses' calls to `squeeze_judge_times` and `split_at_lead`; the squeeze-out late gem taking the split's band; and the `pad_press_order_failure` guard.
- From d07140caf: the pad-order guard's stop text and its three test lines.
- From 15f3948bd: the `plain_song` and `rules_with` helpers in `tests/schedule_charts.h`.
- The end-note rule's reach (`rule8_end`, row C11): notes on an end and after it, read from each chord's payments. The brief settles which notes these are (O9) and where they go (O14 and the user's option 3). Only its aim changes: no middle of the band.

**Kept only on the user's yes.**

- Drift 3, from 52d2d6b90: the overage list and `pay_changes` removed, and every refusal turned into a stop. Question 3.
- Drift 7, from 8f330a3f5: the stop on a squeeze Hydra marks not feasible, with `stopped_on_short_squeeze` and its tests. Question 4.
- The multiplier grouping 814e483df removed. Question 5.

**Undone, because each is a walk, an overlap or a middle aim.** T2b1 (52d2d6b90) cannot be kept whole: it already runs `same_pad_walk` over each squeeze's two hits and aims waiting gems at `band_middle_ms` (rows C15, C16).

- The walk and wait machinery in `tools/replay_schedule.cpp`: `Wait`, `waits`, `walk_moved`, `end_presses`, `given`, `gem_band`, `moved_by_bands`, `settled`, `add_waiting`, `meets_activating_gem`, `fixed_on_pad`, `Fixed` and the `same_pad_wait` rule. This is drift 4 (71da00c41) and drift 6 (8f330a3f5).
- The overlap helpers `GemBand`, `overlap_band`, `same_band` and `band_is_empty`. This is drift 5 (b77011566).
- Every `band_middle_ms` aim.
- The `to_strict` key, which only the walk's spans set.
- The off-time "keeps the pay" check from 52d2d6b90. It only has work when a press moves.
- The tests of all of these: the T2e walk test, the T2f "walk meets a squeeze press" test, and the waiting parts of the gem-order and corpus tests.

The eight T2b2 and T2b3 test commits were read by nobody. T1's executor reads each test it keeps, and removes a test only when it tests something on the undone list.

`claude/sfe-t4` is kept whole. T3 builds on it.

Drift 2 (T2 split into passes) and drift 9 (five builds, not two) are about how the work ran, not what the code does. This plan answers them with its own task list and build count below.

## Builds

One build. T1 and T2 share one tree and one build. T3 and T4 are TypeScript and Python and need no C++ build. A second build happens only if the reviewer's C++ fix fails the first (agent rule 5). So one build, two at most.

## The tasks

### T1: the schedule writes facts and places nothing

Executor, C++. Branch `claude/psb-t1`, cut from `claude/sfe-t2`. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `tests/schedule_charts.h`. Tests it may run: none, they need a build. Blockers: Questions 3, 4 and 5 for their own pieces, Question 1 for the rule that gives a note on or after an end no aim, and Question 6 for which end an end band reads. earlyStart: the undo list, the window bands and the aims of plain notes do not depend on those answers, so they may start on the user's go; the questioned pieces wait. Uses rows O1, O2, O3, O5, O9, O11, O12, O13, O14, O15 (engine half), O18, O19, O25. Uses premises C1 to C6 and C11 to C17.

For each gem the file holds its chart time, one band, its aim or no aim (the two cases above), its pad and its order. Each activation also carries the engine's `clamp_tick()` under its own key. Everything on the undo list goes.

Acceptance, each a test in `tests/test_schedule_from_engine.cpp` on real charts from `testdata/input`:

- Every gem's band equals what its one owner returns for it: `window_band`, `end_band` with the end Question 6 settles, `late_gem_band`, or the engine split's band. The test calls the owner and compares.
- A gem Hydra pays inside whose window's last point is later than its end takes `end_band`, and one whose window ends first takes `window_band`. The test fails if a paid gem within one window side before an end has a band that runs past the end.
- A gem whose chart time is inside its band and before its last point has that chart time as its aim. The test fails if any such gem's aim differs from its chart time.
- A gem whose chart time is on or after its band's last point has no aim. A late gem's aim is its band's front.
- Every gem of a plain chord with no squeeze has an aim equal to its chart time whatever its same-pad neighbours are. The test runs a chart with an end note behind a same-pad stream and fails if any stream note's aim is not its chart time. This is the check that nothing is walked.
- The schedule source calls none of `same_pad_walk`, `band_middle_ms` and `overlap_band`, and writes no `to_strict` key. The reviewer greps the file for the four names.
- Each activation's `clamp_tick` key equals `Activation::clamp_tick()` asked in the test.

### T2: the schedule's `feasible` key asks the engine's one owner

Executor, C++, same branch as T1, after T1. Owned files: the same as T1. Blockers: T1. This is drift 8, which the user asked to fold in. Uses rows C17, C18.

For a squeeze that needs no timing, `feasible` is `!is_short()` when the engine gives a row, the same call the timed squeeze already makes. When the engine gives no row it stays true, as today.

Acceptance: on "Mike Orlando - Tapped Out" path 0, "The Faceless - The Spiraling Void" path 0 and "Venetian Snares - Epidermis" path 0, every squeeze's `feasible` equals the negation of `is_short()` for that squeeze's row, asked of the engine in the test, and is true where the engine gives no row. A squeeze that needs no timing never has a short row: its safe sum subtracts a negative difficulty from two positive window sides, and its row never names an overlap chord, so `is_short()` is `forces_sqout` alone and T2 gives the same answer as the old line. The test checks that the schedule stops naming the first squeeze whose row is short. What the schedule then does with a squeeze that is not feasible is Question 4.

### T3: the kit agent presses on the first read inside the band

Executor, TypeScript and Python. Branch `claude/psb-t3`, cut from `claude/sfe-t4`. Owned files: `tools/ch_mcp/agent/press_schedule.ts`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py` (removed; `git show b205e16ed:tools/ch_mcp/kit_tools.py`), `tools/ch_mcp/tests/test_press_schedule.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_press_schedule.py`), `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_press_schedule.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_press_schedule.py`). Blockers: Question 2, for the last criterion only. earlyStart: everything but that criterion. Uses rows O23, O24. Uses premises C7, C8, C10, D4, D5.

The play message already carries each entry's band (row C10). The scheduler now reads it. It holds no number of its own.

Acceptance, each a case in `test_press_schedule.py`. The read clocks a case feeds in are test input for the real scheduler; a case that needs a long frame takes it from the recorded data under `testdata/ch_runs/2026-11-26-pad-timing-run3-56000-56320`.

- A gem with an aim goes down on the first read at or past its aim that is inside its band. A read before the aim sends nothing.
- A gem with no aim goes down on the first read inside its band. A read before the band's front sends nothing.
- A gem never goes down before the earlier gem on its pad. On the GetButton path it waits one more read; on the GetButtonDown path and on the kick it does not.
- The activating gem of a chord goes down before the chord's other gems.
- The scheduler is handed one clock at a time and never asks for a later one. The case fails if `step` reads anything but the clock it was given.
- A gem whose band has passed with no read inside it does what Question 2 settles, and an event names the gem, its band and the read clock.

### T4: the dry run names every gem outside its band

Executor, Python. Same branch as T3, after T3. Owned files: `tools/ch_mcp/agent/frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py`), `tools/ch_mcp/tests/test_frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_frame_dry_run.py`). Tests it may run: that test file. Blockers: T3.

Acceptance:

- A frame log that puts one press's read past its band makes the dry run print that gem's chord, pad, read clock and band, and exit non-zero. The test builds that log and checks both.
- A frame log that leaves a gem unpressed names it the same way.
- A gem read before the activating gem of the activation that pays it is named the same way. The test covers a gem read one read before the activating gem.
- A pad whose gems go down out of chart order is named the same way.
- A log where every read is inside its band and in order prints no name and exits zero.
- The dry run compares against the band the schedule wrote, with its strict flag. It works out no band of its own. The reviewer reads the file for any window or band arithmetic.

### T5: build, test, and make the 10 ms schedule

The main session. Waits for T1, T2 and their review. One build. It runs the schedule tests and makes the 10 ms schedule from `dump.json` index 4. Settles row U9.

Acceptance: the schedule writes a file. Its replay is faithful (O25) and its total is the dump's total. If the schedule stops, the stop names the chord and the engine owner that had no answer, and that goes to the user. The five chords the old rebuild stopped at each do this in the new file:

- **Chord 257**, a kick on activation 0's end. It is written with its `end_band` and no aim. Kick 254 before it keeps its chart time. No pad-order stop.
- **Chord 4912**, a plain red before activation 15's end. It is written with its window and its chart time as aim. Chords 4957 and 4958 are written with their `end_band` and no aim. None of the reds between them is moved.
- **Chord 90532**, activation 275's activating chord. Its activating gem is first in its chord. Chord 90545's green cymbal is written with its `end_band` and no aim.
- **Chord 6542**, a lone-kick squeeze-in that needs no timing. It keeps its chart time as aim. Chord 6562's kick is written with its `end_band` and no aim.
- **Chord 9957**. Its activating gem is first, and chords 9981 and 9982 are written as the 9957 section says.

T5 also reads three things from the new files, and shows the user any that fails before LS1. No gem without an aim sits on a tick that is some activation's `clamp_tick`. Every end chord's multiplier in `score.json` is 4 with a streak of 40 or more. No gem without an aim has a band front before its activation's activating chord.

### T6: dry run the schedule on the live-6 frame log

The main session. Waits for T4 and T5. Settles rows U6 and U7. Uses row R3.

The dry run needs the pad path the game takes on this chart (row U6). The planner did not find it in the live-6 files it opened. T6 reads it from the live-6 kit log. If no file of that run names it, T6 runs the dry run once on each of the game's two paths, and both must pass.

Acceptance: the dry run exits zero, or every named gem is shown to the user before LS1. Nothing is adjusted to make a name go away. The report says what each of these did, with read clocks:

- Chord 257's kick: read after 254's kick and at or before activation 0's end.
- The reds from 4912 to 4958: read in chart order, with 4957's and 4958's reds at or before activation 15's end. The scout notes count about 45 reds 1.53 ms apart, so a read step over 1.53 ms can push the last ones past the end.
- Chord 90545's green cymbal: read after 90532's activating gem.
- Chord 6562: its kick read after 6559's kick and at or before the end, and its red and green cymbal inside their bands.
- Chords 9957 to 9983: the checks the 9957 section lists.
- Chords 21309 and 34026, paid 0.0134 and 0.0137 ms before an end: each gem's read clock beside its end.
- The eight end presses 1041, 29414, 32383, 53575, 55466, 61912, 88129 and 97304: each gem's read clock beside the window front of the chord before it.

T6 also opens live-6's launch log and state log and confirms that run started with a human player and was stopped with `ch_stop` (row U7). If either is not shown, LS1's `ch_start` and `ch_stop` are marked never tried, and LS1 is split so each new call has its own step before the song is played.

## Known causes of a miss or a wrong score on this run

The main session shows this list in the go request for LS1. Causes 1 to 17 are the earlier plan's, reworded where this design changes them.

1. Two hits on one pad closer than one game frame: the second goes a read or two late.
2. The bot does not correct its aim. If the game ends Star Power somewhere else, presses near that end pay single.
3. A squeezed-out note is hit late and later same-pad notes wait behind it.
4. A long frame can carry a press past its band. The agent now sees that, but cannot undo it.
5. The clock leaps about 1 s when the hold is released.
6. Pressing inside the game's pad read has never played a whole song live.
7. The game's late hit side against Hydra's window is an open question (Q-32).
8. About 85 multiplier resets in an earlier 5000% run have no confirmed cause.
9. The one squeeze-in (chord 73003) has four earlier red notes still open at its hit.
10. Only a clock exactly on the end pays a hit doubled on the end. This design presses before the end instead (the `end_band` rule), so it applies only where a long frame carries an end gem to the end itself.
11. The game's end is a decimal time and Hydra's is a whole tick. They can differ by about 1.7 ms.
12. In one run a phrase collected during Star Power did not move the end.
13. Six early activations once ended 33 to 83 ms early, cause unknown. Chord 9957's is one.
14. Hydra's plan and the game's meter disagreed at fills on one run.
15. Some press-timing facts were never read in the game.
16. Long frames and clock jumps have no cause found. Live-6 had jumps of 6.9, 7.8 and 16.4 ms.
17. The frame step varies from run to run at the same settings.

New with this design:

18. The dry run's frames are not the live run's frames. A gem that passes on the recorded log can still miss live when its room is smaller than a long frame.
19. A note on an end is now hit early, out of chart order with other pads. Whether gems pressed in separate frames score in press order is unknown in the game (SC-41). On this path the multiplier is 4 at every end chord, so the order should not matter, but no run has shown it.
20. A note's band front can lie before its activation's start when the activation is shorter than the window side. The dry run names such a gem if it is read before the activating gem; the schedule does not move it.
21. If a collecting note that clamps an end is pressed early, the game's end moves earlier than Hydra's. T5 checks no early gem sits on a clamp.
22. Eight end presses have a window front earlier than the chord before them. The game may hold such a press back until the earlier chord's window opens, or count it as an excess hit that breaks the combo. Not settled.
23. The game's bot has no early half of the window. If the run starts as a bot instead of a human player, every early press misses.
25. The game's Star Power can drift from Hydra's plan, and a drift carries forward. Then a passed-over fill gem becomes a real miss, because the game spares an unhit fill gem only while its Star Power can activate (FL-31, FL-46). This path passes over 375 fills. In `pad-timing\live-2` (2026-11-26), 13 of the 181 phrases whose last chord was pressed earned no Star Power, though no gem in them was recorded missed. Chords 2670 to 2678 are one example: all nine pressed, the meter stayed at 0. A loss shortens the activation that phrase was meant for. This is traced for two of cause 13's six early ends. Activation 11 (chord 3148) lost chord 2678's phrase and started with 10,800 meter where Hydra planned a full 14,400. Activation 34 (chord 12748) lost its own squeeze-in, chord 12819, so its end stayed on the first step, 46,073.9 ms in the game against 46,074.4 planned. The other four (chords 5235, 9957, 10402 and 17293) have not been traced one by one. Activation 29 (chord 10402) shows a meter drop between phrases, from 7,200 to 3,600, that no planned activation explains. Nine of the 13 phrases end on a squeeze chord (1342, 2678, 4437, 5072, 5396, 12819, 12892, 20561 and 20662). Press earliness does not explain it: 53 phrases the game did credit had a press over 12 ms early. Why the game skipped them is not settled. The base hit credits a phrase only when two conditions hold that nobody has read: `r14b` and the byte at `+0x196` (`docs/audit/drum-lanes/play/f20f63f0_base_hit.asm` lines 206 to 209, SP-35). Live-6, which pressed every gem with the newer press code, earned all 961 phrases. Before LS1, the main session reads what those two conditions are, and LS1's report compares every phrase's credit with Hydra's.
24. Runs of same-pad notes closer than the read step, such as the 45 reds 1.53 ms apart before chord 4957, can run past the end when a read step is longer than their spacing.

## The live steps

No step is timed from chat. The game holds the song, the agent gets the whole schedule, and every press goes on the game's own clock.

### LS1: play the 10 ms schedule at 5000%

Waits for: T5, T6. Uses rows U6, U7, D13.

Calls: `ch_start` (seen: speed-run-plain live-6), `ch_run_chart` (never tried), `ch_wait_stats` (seen: speed-run-plain live-6), `ch_stop` (seen: speed-run-plain live-6)

`ch_start` is called with `human=True`. `ch_run_chart` is never tried because the agent's band rule is new. The seen markers for `ch_start` and `ch_stop` rest on row U7, which T6 settles before this step; `ch_wait_stats` rests on row R4. Pass: the stats copy exists. Cap: one run. A failed run is not repeated; the report leads with the misses and each one's traced cause.

### LS2: compare the game's score with Hydra's

Waits for: LS1's run folder.

Calls: `ch_compare` (never tried)

Pass: the game's recorded score equals 38,880,215 and the settings line passes. Cap: one call. Nobody adjusts either number.

## Questions

**Answered 2026-11-27, session 39b8f4a1-c2d8-4077-8702-485c969b4fe4.** The user chose in a question box:
1. "Yes, that's fine": the early cymbal stays. A gem with no aim goes on the first read inside its band.
2. "Press late (Recommended)": a gem whose whole band a long frame skipped is still pressed on the next read, and the run report names it.
3. "Keep the stop (Recommended)": the schedule writes no file and names the chord.
4. "Stop (Recommended)": a squeeze Hydra marks not feasible stops the schedule.
5. "Bring it back (Recommended)": a chord's gems are grouped lower multiplier first where it crosses a multiplier step, in the engine's `Chord::note_list(true)` order (owner-map row O6, engine half), and stay one press otherwise.
6. Not asked: the user's D269 call 4 settles it ("there should never be two different answers for where star power ends. ever."). End bands read the one end, the deactivation node each payment names. On an early squeeze-out the squeezed-out chord is the first note Hydra counts after that end, not a second end. In the old schedule, activation 5's chord 1343 sits exactly on its deactivation node (5,350.414 ms) and has no payment, while the squeezed-out chord 1342 (5,348.876 ms) takes `late_gem_band`. The engine comment on `Activation::window_end_tick()` (`src/core/model.h:730`), "where this window's Star Power is over as played", is wording to look at separately. It is not a plan question.

The questions as they were put follow.

1. A note on a Star Power end, or just after one, goes down on the first read inside its band, as you chose. Where no earlier note on its pad holds it back, that is a full window early: chord 9981's green cymbal is hit about 48 ms before its place, while chords near 9964 are playing, and its kick and red are hit about 2.6 ms before the end. 251 chords sit on an end and 112 just after. Hydra's score does not change. Is the early cymbal what you want to see?
2. When a long frame skips a note's whole band, should the bot still press the note on the next read, or leave it unpressed? Pressing late keeps the combo where the note's window is still open, but a note that had to land before a Star Power end is then paid without Star Power. Leaving it is a miss and breaks the combo. Today the bot presses late. Either way the run report names the note. A real case: chord 9980's kick, red and blue cymbal are aimed 2.899 ms before the end, so one read step over 2.9 ms carries them past it. Live-6 had steps of 6.9, 7.8 and 16.4 ms (cause 16 and row D10).
3. Before commit 52d2d6b90, when the schedule could not put a press where Hydra counted it, it still wrote the file and listed the points it expected to lose. Now it writes no file and names the chord. Nobody asked you. Keep the stop, or bring back the list?
4. When Hydra marks a squeeze not feasible, the schedule now stops and writes no file. The earlier plan wrote the file and left that squeeze to the player. "Mike Orlando - Tapped Out", "The Faceless - The Spiraling Void" and "Venetian Snares - Epidermis" each have one. Stop, or write the file?
5. The schedule used to press a chord's gems lower multiplier first when the chord crosses a multiplier step, and keep the chord as one press otherwise. The old comment tied that to your words "Only where it matters". Commit 814e483df removed it without asking: now the activating gem is one press and all other gems are a second press. On this path it can only show in the first 30 chords, before the multiplier reaches 4. Bring the grouping back, in Hydra's own cheapest-first order, or leave it out?

6. The game and Hydra each have an answer for where one Star Power ends, and on 12 of this path's 306 activations the two answers differ (your words, D269 call 4: "there should never be two different answers for where star power ends. ever."). Example: activation 5 ends at 5,350.414 ms by its deactivation node, but at 5,348.876 ms by the squeezed-out chord 1342, which is 1.54 ms earlier. The notes paid on that end must land by one of the two. Which end should the schedule's end bands read: the deactivation node, or the squeezed-out chord where the two differ? Hydra's score does not change either way.

## Out of scope

Row O10 has status `none`. The brief reads it as answered by O9 and O14 and by the user's option 3, and this plan follows the brief.

Row O7 is split, and this plan does not settle it. The kept end-note code (`rule8_end`, row C11) reads the end from each payment's `deact_tick` and stops if that differs from its activation's `deact_tick()`. So the kept code already takes the deactivation node for end bands, which is one half of O7 and is not a choice the user made. Question 6 puts the split to the user, and T1's end-band work waits on it.

A gem that two engine bands apply to is not handled. The schedule overlaps nothing, so it stops and names the chord and both owners (T5). The scout notes found chord 4912's two bands came from the walk, which is gone.

The step measurement PSB-S1 names is not planned. Nothing here needs to know the next read's clock.

Whether the game holds a press back until the earlier chord's window opens (cause 22) is not measured here. T6 only reports the eight chords.

## Owner map

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: When may this note be hit and still count? | `window_side_ms`, `first_judge_ms`, `last_judge_ms`, `src/core/note_window.h:54,64-65` | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." | found |
| O2: How wide is that window at 5000% speed? | `chord_times`, `src/core/note_window.h:81`, together with `window_side_ms` | TM-43's Hydra line (`docs/clone-hero/03-timing.md:555`): "`window_side_ms` ... holds no speed term, and `chord_times` ... takes each chord's time from the song's timing, which is played time at the song speed". The header says "at 100% speed", but the page says the window runs in real time at every speed. | found |
| O3: Are two gems on one pad? | `same_pad`, `src/core/pad_order.h:25` | "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." | found |
| O4: Which earlier notes on the same pad must be hit before this press can hit this chord? | Engine: `hit_before` (`pad_order.h:46`), `same_pad_walk` (`:105`), `pad_press_order_failure` (`:114`). Tool: `far_press_refusal` (`tools/replay_schedule.cpp:312`), `same_pad_floor` (`:355`). | Engine: "The TM-50 guard on planned presses: `presses` holds the planned judge time of every press on one pad." Tool: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note." | split |
| O5: Which gem of an activation chord goes down first? | `Chord::activation_note`, `src/core/model.h:295-297` | "The note Clone Hero flags to activate Star Power on this chord; the rank and its sources are in model.cpp." The user's "Match the game" ruling is quoted at FL-09 (`docs/clone-hero/04-fills.md:97`). | found |
| O6: In what order must a chord's other gems go down so each is paid the multiplier Hydra counted? | Engine: `Chord::note_list(basesorted)` (`model.h:254-257`) and `multsqueeze_gain` (`scoring.h:189-194`). Tool: `press_groups` (`tools/replay_schedule.cpp:252-274`). | Engine: "The one owner of a chord's note order"; "The best order is Chord::notes(true), cheapest first". Tool: "_order_groups in `tools/ch_probe/experiments/play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`), moved: ... the lower multiplier first." | split |
| O7: Where does this activation's Star Power end? | `Activation::deact_tick` and `Activation::window_end_tick`, `src/core/model.h:718-735` | The model.h comment on `deact_tick` says it is "the deactivation node D ... the node every backend row's offset was measured against ... Where SP ends as played is window_end_tick()". `window_end_tick` is "the squeezed-out chord when core::after_sp_end says it is not after deact_tick()". The tool keeps both: `final_ends` and `sp_ends` ("each read from its own owner and neither from the other", `replay_schedule.cpp:665-672`). | split |
| O8: Is a note hit inside Star Power, by which side of the end it sits on? | `paid_by_sp_walk`, `src/core/backend_value.h:28`. The tool reuses it at the judged time in `judged_inside` (`replay_schedule.cpp:502`). | "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)." The game decides by the judged clock, not chart time (SP-29, SP-33); Hydra "pays a note by its chart time against the one end". | found |
| O9: Must this note be hit inside Star Power to earn Hydra's total? | `ReplayChord::paid_by` and `in_sp`, `src/core/replay.h:201-205,225-230`, filled from `core::paid_by_sp` (`replay.cpp:205-211`) | "Every window whose core::paid_by_sp is true for this chord ... non-empty exactly when in_sp is true." | found |
| O10: Does a note just past the end (under 3 ms) need a press before the end to be paid? | None. The engine's answer is "counted": `counted_without_squeeze`, `backend_value.h:43`. No code says what press makes the game pay it. | Engine: "Counted under Star Power with no squeeze: at or before the SP end, or less than the leeway (Rules::backend_leeway_ms) after it." SP-42: "The game has no such rule: its end check pays by clock at or past the end only". | none (see Contradictions) |
| O11: Which gems of a squeezed-out chord must go after the end? | `sqout_late_notes`, `src/core/scoring.h:72-75` | "Every place in `chord`'s Chord::note_list(true) order that sqout_pays_outside names, in order: the gems a squeeze-out's late press holds (hydra_replay schedule)." | found |
| O12: Which way is each of a squeeze's two presses pressed? | `squeeze_presses`, `src/core/note_window.h:115-123` | "This is the one owner of which way each goes." The anchor "is always pressed the other way from the squeezed note." | found |
| O13: How far does an early or late anchor press move the end? | `end_at_lead_ms`, `src/core/squeeze_rating.h:165-176` | "Where the end at `end_tick` lands, in ms, once the note at `anchor_tick` that moves it is judged `lead_ms` off its own time, early or late as `press` says." | found |
| O14: Where must a press land to be paid by the end, or to fall after it? | `end_band` and `late_gem_band`, `src/core/squeeze_split.h:135-143` | "A press that must be judged by the Star Power end `end_ms` to be paid inside: from the window's front edge to that end"; "A squeeze-out's late gem: after its own end `end_ms`, up to its window's back edge." | found |
| O15: How is room shared between a squeeze's two presses, and which lead does an anchor take when several squeezes ride on it? | Engine: `equal_room_lead_ms`, `split_squeeze` (`squeeze_split.h:106-110,164`), for one squeeze. Tool: `anchor_lead_ms` (`replay_schedule.cpp:136`), for several. | Engine: "The lead the equal-room split gives the anchor of `g` alone". Tool: "The one lead an anchor takes for every timed squeeze it moves: the largest any of them needs." | split |
| O16: Which same-pad notes does a squeeze-in force inside Star Power, and does it force the squeezed-out chord? | `forced_sp_points`, `sqin_forces_sqout`, `src/core/scoring.h:156-183` | "What one Star Power window pays because the game hits a pad's notes in chart order." | found |
| O17: Where in its band does one press aim, and where do a run of same-pad presses go? | Engine: `band_middle_ms` (`squeeze_split.h:128-130`), for one press. Tool: `chain_judge_times` (`replay_schedule.cpp:406`) and `span_judge_times` (`:454`), for runs. | Engine: "where a banded press aims, the same room from each edge (the user's equal split)". Tool: "each is judged strictly after the one before it and the last before `target_to_ms`." | split (runs exist only in the tool) |
| O18: Which fills did the path pass over without activating? | `Activation::skipped_fill_ticks` and `skipped_fill_e_offsets`, `src/core/model.h:702-712` | "The fills the path was shown and passed over before this activation". | found |
| O19: Is the activating gem of a passed-over fill left unhit? | Only in the tool: `kept_gems` and `fill_gem_left_out`, `tools/replay_schedule.cpp:81-102`. It reads the engine's `early_fill_needs_timing` (`model.h:401`). | Tool: "Whether the schedule leaves out the gem of the k-th fill `act` passed over." FL-46 says "Hydra: no owner in `src/`: ... The schedule's `declined` chords come from tools/replay_schedule.cpp." | found, tool only |
| O20: By when must the note that makes Star Power ready be hit so the fill spawns? | `fill_e_offset`, `fill_refuses`, `is_e0` (`model.h:360-376`); `early_fill_window_end` (`note_window.h:207`) | "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window." The schedule does not use it: "The schedule times no early hit" (`replay_schedule.cpp:97`). | found (see Contradictions) |
| O21: Does moving a press across a Star Power start or end change whether a phrase is collected? | Only in the tool: `early_move_refusal` and `changes_side` (`replay_schedule.cpp:483,1299-1303`). It reads the engine's `ReplayChord::is_sp_phrase_end`. | Tool: "it ends a Star Power phrase, and the move takes it across an activation's start or end, so it changes whether Star Power collects that phrase". | found, tool only |
| O22: Which notes count as hit after Star Power started? | Engine: `replay_path` opens a window at `row.tick >= wins[...].act_tick` (`replay.cpp:179`), by tick, with no comment. Tool: `judged_inside` (`replay_schedule.cpp:502`), by judged time. | Tool: "after the activation's own press, and at or before its end". The engine line has no comment of its own. | split |
| O23: When does the game judge a press I send? | Only in the tool: the kit agent, `tools/ch_mcp/agent/press_schedule.ts` (sfe-t4). The engine has no frames. | "A head goes down on the first pad read whose clock is at or past its at_ms"; `judged_ms` is "the clock of its down read, the time the game judged it at". SP-29: "Hydra has no frames". | found, tool only |
| O24: What happens when a press lands outside its band? | Kit agent versus `play_chart.py`. | Kit agent (sfe-t4): "the scheduler tests no band or window against a read: every head is sent, however late its first read at or past at_ms comes." `kit_tools.play_entry`: "the agent decides nothing from them". A grep of `play_chart.py` shows it still handles the schedule's `fallback` block (`FALLBACK_JOIN`, `FALLBACK_END_BAND`, `FALLBACK_PLAIN`). | split |
| O25: What is the path's total, and does the replay stand for the path? | `replay_path` and `PathReplay::faithful`, `src/core/replay.h:280,318` | "The replay's six totals equal the stored ones." "Both: the replay provably stands for the path." | found |

How the plan treats each split row. O4, O6, O15 and O17: only the engine half is used; the tool halves are the placement rules that go. O6's engine order comes back only on a yes to Question 5. O7: the two ends differ on 12 of the path's 306 activations (row R5); Question 6 asks the user which one an end band reads, and the kept `rule8_end` is not final until it is answered. O22: the schedule decides nothing from it; the dry run's order check names a gem read before its activating gem. O24 is Question 2.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Each gem's band comes from one engine owner | "Each gem gets one band from one owner" | T1 | The test calls the owner and compares every gem's band |
| A paid note whose window reaches past its end takes a band that stops at that end | "takes the band `end_band` gives when its window reaches past the end" | T1 | The second T1 band criterion |
| Which end an end band reads is the user's answer, not the plan's | Question 6 | T1 | T1's end-band work does not start until Question 6 is answered |
| A note inside its band aims at its chart time | "The aim is the chart time" | T1 | The test fails on any such gem whose aim differs |
| A late gem aims at its band's front; a note on or after its band's last point has no aim | cases 1 and 2 | T1 | The third T1 criterion |
| The schedule walks nothing, overlaps nothing and takes no middle | "It walks nothing" | T1 | The stream test, and the reviewer's grep for the four names |
| Each activation's clamp tick is carried out | "T1 carries the engine's `clamp_tick()` out" | T1 | The `clamp_tick` key test |
| `feasible` asks `is_short()` for a no-timing squeeze with a row | T2 | T2 | The test on the three named paths |
| A gem goes down on the first read inside its band, at or past its aim | "The agent's rule is then one sentence" | T3 | The first two cases of `test_press_schedule.py` |
| Per-pad chart order, with the game's rule for each pad path, activating gem first | "Order is per pad" | T3 | The third and fourth cases |
| The agent never needs the next read's clock | "No part of this needs to know" | T3 | The one-clock-at-a-time case |
| A skipped band is named by the agent | T3's last criterion | T3 | The skipped-band case, once Question 2 is answered |
| The dry run names every gem outside its band and every gem unpressed, and fails | "The dry run starts naming failures" | T4 | The first, second and fifth T4 cases |
| The dry run names a gem read before its activating gem, and a pad out of chart order | "the dry run checks that every gem an activation pays is read after" | T4 | The third and fourth T4 cases |
| The dry run works out no band of its own | T4 | T4 | The sixth criterion, read by the reviewer |
| The 10 ms schedule writes a file, and the five old stop chords are written as stated | T5 | T5 | T5's five chord lines, read from the new file |
| No early gem sits on a clamp; every end chord is at multiplier 4; no early band starts before its activation | "T5 also reads three things" | T5 | T5's report, with each failing chord shown to the user |
| Nothing is adjusted to make a named gem pass | T6 | T6 | T6's report shows every name to the user |
| The eight window-order chords are reported, not ruled on | "The plan adds no rule for it" | T6 | T6's last report line |
| The dry run passes on whichever pad path the game takes | T6 | T6 | The kit log's path, or a pass on both paths |
| The live run starts with a human player | "LS1 starts the game with `human=True`" | LS1 | The `ch_start` call's argument in the run's launch log |
| One build, two at most | "Builds" | T5 | The main session's build count in its report |
| The recorded score equals 38,880,215 | "The short version" | LS2 | `ch_compare`'s score line |
| A failed live run is not repeated | LS1 | LS1 | The cap of one run |
| No kept drift without the user's yes | "Kept only on the user's yes" | T1 | Questions 3, 4 and 5 block the three pieces in T1 |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| R1: Path index 4 of the 10 ms dump has total 38,880,215 and 306 activations | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\dump.json` | checked 2026-11-27, read with a script |
| R2: In the old 10 ms schedule file, chord 9957 is at 36518.434 ms, 9981 at 36586.226 with a payment at offset 0.0, 9982 has a payment at offset 2.778, 9983 has none, and each side is 48.15 ms | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json` | checked 2026-11-27, read with a script |
| R3: That file holds 251 payments at offset 0, 112 above 0 with the largest 2.970, and 2 below 0 within 0.7475 ms before an end, at offsets -0.0134 (chord 21309) and -0.0137 (chord 34026) | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json` | checked 2026-11-27, counted with a script |
| R4: The live-6 run folder holds a launch log, a kit log, a frame clock log and a stats copy named for Hail The Sun - Discography (2025) | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\launch-20261126-134431.jsonl` `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\kit-1.jsonl` `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\frame_clock-1.csv` `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\scorestats-Hail_The_Sun_-_Discography_2025-20261126-135142.json` | checked 2026-11-27, folder listed and the first lines of the launch and kit logs read |
| C1: Hydra pays a chord at or before the end by chart time | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\backend_value.h:28` `inline bool paid_by_sp_walk(double offset_ms) { return offset_ms <= 0.0; }` | checked 2026-11-27 |
| C2: Hydra also counts a row less than the leeway after the end | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\backend_value.h:43-46` `offset_ms < leeway_ms` | checked 2026-11-27 |
| C3: `end_band` runs from the window's front edge to the end, and the end is inside it | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\squeeze_split.h:135-139` `Band end_band(double chord_ms, double side_ms, double end_ms);` | checked 2026-11-27 |
| C4: `late_gem_band` starts after its end | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\squeeze_split.h:141-143` `Band late_gem_band(double chord_ms, double side_ms, double end_ms);` | checked 2026-11-27 |
| C5: The T2 schedule overlaps bands today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:94` `GemBand overlap_band(const GemBand& a, const GemBand& b) {` | checked 2026-11-27 |
| C6: A press aimed at a point has its chord's whole window as its band | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\squeeze_split.h:132-133` `Band window_band(double chord_ms, double side_ms);` | checked 2026-11-27 |
| C7: The kit agent tests no band against a read today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\press_schedule.ts:42-45` `the scheduler tests no band or window against a read` | checked 2026-11-27 |
| C8: The agent's header states when a pad may go down again on each path | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\press_schedule.ts:47-54` `may go down again only on the read after` | checked 2026-11-27 |
| C9: The dry run works out no band rule and names no press outside its band | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\frame_dry_run.py:13` `It works out no window or band rule` | checked 2026-11-27, by a search of the file for "band" and "outside", which found only the print lines 308 to 320 |
| C10: The play message carries each entry's band | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\kit_tools.py:843-844` `if press.band is not None:` | checked 2026-11-27 |
| C11: The T2 schedule's end-note rule reads each chord's payments, takes those at offset 0 or more, and uses the end the payment names | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:513-522` `if (p.offset_ms < 0.0) continue;` | checked 2026-11-27 |
| C12: The `ends_sp` key is a label written from the set of `window_end_tick` values | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:374` `{"ends_sp", sp_ends.count(c.tick) > 0},` | checked 2026-11-27; that nothing reads the key is the scouts' search of tools and tests, and the plan uses the key for nothing |
| C13: The engine exposes each activation's clamp tick | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\model.h:747` `std::optional<int64_t> clamp_tick() const;` | checked 2026-11-27 |
| C14: Hydra's replay opens a Star Power window by tick | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\replay.cpp:179` `row.tick >= wins[next_win].act_tick` | checked 2026-11-27 |
| C15: The T2 schedule runs the same-pad walk today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:701` `same_pad_walk(chords, one, other, &pad_spans)` | checked 2026-11-27, at the branch tip; that 52d2d6b90 first added it is the scouts' reading |
| C16: The T2 schedule aims at the middle of a band today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:830` `band_middle_ms(band) - chord_ms` | checked 2026-11-27 |
| C17: `feasible` reads only `forces_sqout` for a squeeze that needs no timing, and `is_short()` for one that does | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:430` `feasible = !(ends && ends->forces_sqout);` `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:434` `feasible = !ends->is_short();` | checked 2026-11-27 |
| C18: `is_short()` is the engine's one answer, and `has_short_row` asks it | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\note_window.h:175` `forces_sqout; }` `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\search\engine.cpp:535` `if (row && row->is_short()) return true;` | checked 2026-11-27 |
| C19: The T2 schedule groups a chord as the activating gem and then every other gem as one press | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:161-163` `No engine owner groups the other gems, so they go` | checked 2026-11-27; the removed comment naming "Only where it matters" was read in the diff of commit 814e483df |
| D1: A hit judged in a frame past the end is paid without Star Power | data | `SP-29` `So a hit judged in a frame past the end is paid without Star Power.` | checked 2026-11-27 |
| D2: The game decides by the hit's judged clock, and the equal case needs the clock exactly on the end | data | `SP-33` `The game decides by the hit's judged clock, not the chord's chart time` | checked 2026-11-27 |
| D3: A press inside two unhit same-pad windows goes to the earlier note, and the handler's walk ends at the first chord whose window has not opened | data | `TM-50` | checked 2026-11-27, read in full by the reviewer |
| D4: A byte picks GetButtonDown or GetButton for the pads, and the kick is always read with GetButtonDown | data | `IN-118` | checked 2026-11-27, heading, label and the start of the rule line |
| D5: A pad newly down twice in a row is two presses on GetButtonDown and one on GetButton | data | `IN-119` | checked 2026-11-27, heading and label |
| D6: The multiplier is one plus a tenth of the streak, up to 4 | data | `SC-05` | checked 2026-11-27, heading and label |
| D7: A phrase that overfills the meter is cut to a full bar | data | `SP-24` | checked 2026-11-27, heading and label |
| D8: When the cap clamps, the scale is measured from the collecting note | data | `SP-40` | checked 2026-11-27, heading and label |
| D9: A hit judged before the activating press is paid single | data | `SP-19` (activation sets the flag and doubles the multiplier) and `SC-38` (on an activation chord "the gems scored before the activating gem stayed single", live) | checked 2026-11-27 in full by the reviewer; SP-19 alone does not say it, SC-38 does |
| D10: In live-6 the read step was 0.1782 ms at its smallest, 0.2344 at the median, 0.7475 at the 99th percentile and 16.4155 at its largest | data | `TM-55` | checked 2026-11-27, both end values found on the block's lines |
| D11: The hit check and the stored window, measured live | data | `TM-27` | checked 2026-11-27 in full by the reviewer; it supports only that the window list admits a note by its window, and it says that "the press handler takes notes only from that list was not read". The walk's stop at the first unopened window is TM-50's (D3) |
| D12: A press judged before its gem's window opens is an excess hit and breaks the combo | data | `SC-39` | checked 2026-11-27, heading, label and the start of the rule line |
| D13: A bot's window opens at the note's own time and runs a whole window late | data | `TM-72` | checked 2026-11-27, heading and label |
| R5: In that file 12 of the 306 activations have a squeezed-out chord that is not their deactivation node; activation 5 has `deact_tick` 376080 (5350.414 ms) and chord 1342 at tick 375960 (5348.876 ms) | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json`, chords with `ends_sp` whose tick is no activation's `deact_tick` | checked 2026-11-27 by the reviewer, with a script |
| U6: Which pad path the kit takes on this chart | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\kit-1.jsonl` was searched for the two path names and held neither in the fields searched | T6 |
| U7: Live-6 started with a human player through `ch_start` and was stopped with `ch_stop` | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\launch-20261126-134431.jsonl` was opened at its first lines only, which do not show it | T6 |
| U9: The scouts' readings of path 4: multiplier 4 at every end chord, 12 phrase ends among the 363 end chords, the shortest activation 63.16 ms, 158 chords with an earlier window front, and the times they give for chords 254 to 257, 4912 to 4958, 6542 to 6562 and 90532 to 90545 | unchecked | `docs/plans/2026-11-27-press-schedule-bands-scout-notes.md` reports them; the planner did not open `score.json` or recount | T5 |

Rows still unchecked: U6 and U7, which T6 settles before LS1, and U9, which T5 settles. No task before T5 uses U9 as settled: T1 to T4 build the rule for every chart, and the path-4 numbers appear only as what T5 and T6 must read back.
