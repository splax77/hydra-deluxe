# Plan: presses from Hydra's bands, pressed by the kit agent, proved by the dry run

Planner PSB-P, session 39b8f4a1-c2d8-4077-8702-485c969b4fe4, 2026-11-27. Brief: `docs/plans/2026-11-27-press-schedule-bands-brief.md`.

## Read this first: what the planner did not finish

The planner ran out of its time limit before it had read everything the brief asked for. Nothing below is a guess, but five facts were not opened, and each is an `unchecked` row in the Premise map (U1 to U5). Task T0 settles all five by reading, before any executor starts. If T0 finds one of them false, the task that names that row does not start and the finding goes to the user.

The planner did not run `git show` on the eight `claude/sfe-t2` commits. So the keep-or-drop list below rests on the brief's description of each commit (row U1).

## The short version

The goal is one live run of Hail The Sun - Discography (2025), Expert Pro Drums 2x Bass, at 5000% speed, whose recorded score equals 38,880,215. That number is `paths[4].total` in the 10 ms dump (row R1).

Three parts change.

The schedule stops placing presses. For each gem it writes the chart time, one band taken from one engine owner, and its order. It walks nothing, takes no middle of a band and overlaps no two bands.

The kit agent starts reading the band. Today it presses on the first pad read at or past the aim and tests no band (row C7). After this plan it presses on the first read that is inside the band and at or past the aim.

The dry run starts naming failures. Today it prints each press's band beside its read clock and names nothing (row C9). After this plan it names every gem whose read lies outside its band and every gem never pressed, and it fails when it names one.

## The press rule, worked out from the owner map

Each gem gets one band from one owner. Nothing combines two owners.

A plain note's band is its whole window (O1, `window_band`). A note that Hydra pays inside Star Power takes the band `end_band` gives for that end (O9 says it must be paid, O14 says where the press may land). A squeeze-out's late gem takes `late_gem_band` (O11, O14). A squeeze's two presses take the engine split's values as they are: the anchor's judge target and the squeezed press's band (O12, O13, and the engine half of O15).

The aim is the chart time. Two cases move it, and both are the brief's clamp.

1. The chart time lies before the band's front. This is a squeeze-out's late gem: its band starts after the end. The aim becomes the band's front, so the press goes on the first read past the end.
2. The chart time is not before the band's last point. This is a note Hydra pays inside whose chart time sits on the end or after it. No read can be counted on to be both at or past that time and inside the band, because the game pays a hit by the clock of its read and only a clock exactly on the end still pays (rows D1, D2). So the press has no aim: it goes on the first read inside its band. This is the user's option 3 as the brief quotes it.

The agent's rule is then one sentence. A gem goes down on the first pad read that is inside its band, at or past its aim when it has one, and after its order allows.

Order is per pad, in chart order (O3, O4's engine half), with the activating gem first in its chord (O5). A later gem on a pad waits for the earlier gem on that pad to have gone down. How soon the pad may go down again is the game's rule: back-to-back reads on the GetButtonDown path, one read later on the GetButton path, and the kick always follows the GetButtonDown rule (rows D4, D5, C8).

No part of this needs to know that a read is the last one before an end. The agent only ever tests the read it is on.

The old schedule file holds 251 payments at offset 0 and 112 after an end, the largest 2.97 ms after (row R3). Those are the notes case 2 covers. Two more payments sit within 0.75 ms before an end (row R3). They keep their chart time as their aim, and a read step longer than their gap carries them past the end. T6 names them.

## The 9957 activation under this rule

These numbers are from the old 10 ms schedule file, `schedule.json` (row R2). Times are song ms at 5000%.

Chord 9957 activates at 36518.434. It is kick, red and green cymbal. Chords 9958 to 9980 are kick, red and blue cymbal, about 2.9 ms apart. Chord 9980 sits 2.899 ms before the end. Chord 9981 sits exactly on the end, at 36586.226, and is kick, red and green cymbal. Chord 9982 sits 2.778 ms after the end and Hydra still pays it inside. Chord 9983 has no payment. Every chord's window side is 48.15 ms.

Chord 9957: the gem `Chord::activation_note` names goes down first, on the first read at or past 36518.434. The other two go down on the read after.

Chords 9958 to 9980: each gem aims at its chart time. Nothing is walked early. Chord 9980 has 2.899 ms of room before the end.

Chord 9981 (case 2): its kick and red wait for 9980's kick and red, then go down on the next read their pad allows. That is about one read after 36583.327, so about 2.6 ms before the end. Its green cymbal has no earlier green cymbal inside its band, so it goes down on the first read at or past the band's front. The front is 36586.226 less 48.15, so 36538.08. That is about 48 ms before its chart time, while chords near 9964 are being played. This is Question 1.

Chord 9982 (case 2): its band ends at the end too. Its kick and red wait for 9981's, so they go down one or two reads after them. Its blue cymbal waits for 9980's blue cymbal, then goes down on the next read.

Chord 9983 on: plain notes at their chart times, after the end.

What the dry run must check here: every gem of 9957 to 9982 is read inside its band; every gem of 9958 to 9982 is read after 9957's activating gem; every gem of 9983 is read after the end; on each pad the gems go down in chart order; and no gem is left unpressed. It names each gem that fails, with its read clock and its band.

## What is kept of `claude/sfe-t2`

This list rests on row U1. T0 confirms each line with `git show` before T1 starts.

- T2a (814e483df, 8a3eb541d, 887c31238): keep. They drop the re-aim checks from the tests, and this design has no re-aim.
- T2b1 (52d2d6b90): keep the removal of the schedule's own placement rules. Its other changes are drift 3 and are Question 3.
- T2c (71da00c41): drop. It walks notes on an end as moved hits, which is what stops the schedule at chord 9957. This design moves no neighbour.
- T2d (b77011566): drop. It overlaps bands, and the user never said yes to it. A gem with two bands is Question 5.
- T2e (d07140caf): not decided. The planner did not read it. T0 reads it and reports what it does.
- T2f (8f330a3f5) and its tests (15f3948bd): drop the held squeeze press (drift 6). The stop for a not-feasible squeeze is Question 4.

`claude/sfe-t4` is kept whole. T3 builds on it.

## Builds

One build. T1 and T2 share one tree and one build. T3 and T4 are TypeScript and Python and need no C++ build. A second build happens only if the reviewer's C++ fix fails the first (agent rule 5). So one build, two at most.

## The tasks

### T0: settle the five unread facts

A read-only scout. It changes nothing. It settles rows U1 to U5 and reports each as true or false with the line that shows it. Tests: none. Blockers: none.

Acceptance: the report holds one line per row, each with a file and line or a commit. A false row stops the task that names it.

### T1: the schedule writes facts and places nothing

Executor, C++. Branch `claude/psb-t1`, cut from `claude/sfe-t2`. Owned files: `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `tests/schedule_charts.h`. Tests it may run: none, they need a build. Blockers: T0, and Questions 3, 4, 5 and 6. Uses rows O1, O2, O3, O5, O9, O11, O12, O13, O14, O15 (engine half), O18, O19, O25. Uses premises C1 to C4 and U1.

For each gem the file holds its chart time, one band, its aim or no aim (the two cases above), and its order. The same-pad walk of end notes, `overlap_band` and the held squeeze press go.

Acceptance, each a test in `tests/test_schedule_from_engine.cpp` on real charts from `testdata/input`:

- Every gem's band equals what its one owner returns for it: `window_band`, `end_band` or `late_gem_band`, or the engine split's band. The test calls the owner and compares.
- A gem whose chart time is inside its band and before its last point has that chart time as its aim. The test fails if any such gem's aim differs from its chart time.
- A gem whose chart time is not before its band's last point has no aim. A late gem's aim is its band's front.
- No press's time depends on another chord's press, except a squeeze anchor's engine lead. The test changes nothing and checks that removing a same-pad neighbour from the walk input is not possible: the schedule calls `same_pad_walk` nowhere (a source check the reviewer reads).
- On the 10 ms path, T5 checks the five chords the old rebuild stopped at.

### T2: the schedule's `feasible` key asks the engine's one owner

Executor, C++, same branch as T1, after T1. Owned files: the same as T1. Blockers: T1, T0 (row U3). This is drift 8, which the user asked to fold in.

For a squeeze that needs no timing, `feasible` reads `WindowEnds::is_short()` and nothing else.

Acceptance: on "Mike Orlando - Tapped Out" path 0, "The Faceless - The Spiraling Void" path 0 and "Venetian Snares - Epidermis" path 0, every squeeze's `feasible` equals the negation of `is_short()` for that squeeze, asked of the engine in the test. What the schedule then does with a squeeze that is not feasible is Question 4.

### T3: the kit agent presses on the first read inside the band

Executor, TypeScript and Python. Branch `claude/psb-t3`, cut from `claude/sfe-t4`. Owned files: `tools/ch_mcp/agent/press_schedule.ts`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/tests/test_press_schedule.py`, `docs/agents/clone-hero-mcp.md`. Tests it may run: `tools/ch_mcp/tests/test_press_schedule.py`. Blockers: Questions 1 and 2. Uses rows O23, O24. Uses premises C7, C8, C10, D4, D5.

The play message already carries each entry's band (row C10). The scheduler now reads it. It holds no number of its own.

Acceptance, each a case in `test_press_schedule.py` driven with made-up read clocks:

- A gem with an aim goes down on the first read at or past its aim that is inside its band. A read before the aim sends nothing.
- A gem with no aim goes down on the first read inside its band.
- A gem never goes down before the earlier gem on its pad. On the GetButton path it waits one more read; on the GetButtonDown path and on the kick it does not.
- The scheduler never asks for a later read's clock. The test hands it one clock at a time and passes.
- A gem whose band has passed with no read inside it does what Question 2 settles, and the `sent` or new event names it.

### T4: the dry run names every gem outside its band

Executor, Python. Same branch as T3, after T3. Owned files: `tools/ch_mcp/agent/frame_dry_run.py` and its test file under `tools/ch_mcp/tests/`. Tests it may run: that test file. Blockers: T3.

Acceptance:

- A frame log that puts one press's read past its band makes the dry run print that gem's index, read clock and band, and exit non-zero. The test builds that log and checks both.
- A frame log that leaves a gem unpressed names it the same way.
- A log where every read is inside its band prints no name and exits zero.
- The dry run compares against the band the schedule wrote, with its strict flags. It works out no band of its own.

### T5: build, test, and make the 10 ms schedule

The main session. Waits for T1, T2 and their review. One build. It runs the schedule tests and makes the 10 ms schedule from `dump.json` index 4.

Acceptance: the schedule writes a file. Chords 257, 4912, 90532, 6542 and 9957 each have every gem written with one band. If the schedule stops, the stop names the chord and the engine owner that had no answer, and that goes to the user. The file's replay is faithful (O25) and its total is the dump's total.

### T6: dry run the schedule on the live-6 frame log

The main session. Waits for T4 and T5. Uses rows U6 and R3.

Acceptance: the dry run exits zero, or every named gem is shown to the user before LS1. Nothing is adjusted to make a name go away. The report says what the two chords within 0.75 ms of an end did.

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
10. Only a clock exactly on the end pays a hit doubled on the end. No run has done it.
11. The game's end is a decimal time and Hydra's is a whole tick. They can differ by about 1.7 ms.
12. In one run a phrase collected during Star Power did not move the end.
13. Six early activations once ended 33 to 83 ms early, cause unknown. Chord 9957's is one.
14. Hydra's plan and the game's meter disagreed at fills on one run.
15. Some press-timing facts were never read in the game.
16. Long frames and clock jumps have no cause found. Live-6 had jumps of 6.9, 7.8 and 16.4 ms.
17. The frame step varies from run to run at the same settings.

New with this design:

18. The dry run's frames are not the live run's frames. A gem that passes on the recorded log can still miss live when its room is smaller than a long frame.
19. A note on an end is now hit early, out of chart order with other pads. Whether that changes a multiplier, or collects a Star Power phrase early, is not read (row U2).
20. A note's band front can lie before its activation's start when the activation is shorter than the window side. The dry run names such a gem if it is read before the activating gem; the schedule does not move it.

## The live steps

No step is timed from chat. The game holds the song, the agent gets the whole schedule, and every press goes on the game's own clock.

### LS1: play the 10 ms schedule at 5000%

Waits for: T5, T6. Uses rows U6, U7.

Calls: `ch_start` (seen: speed-run-plain live-6), `ch_run_chart` (never tried), `ch_wait_stats` (seen: speed-run-plain live-6), `ch_stop` (seen: speed-run-plain live-6)

The seen markers rest on row U7. Pass: the stats copy exists. Cap: one run. A failed run is not repeated; the report leads with the misses and each one's traced cause.

### LS2: compare the game's score with Hydra's

Waits for: LS1's run folder.

Calls: `ch_compare` (never tried)

Pass: the game's recorded score equals 38,880,215 and the settings line passes. Cap: one call. Nobody adjusts either number.

## Questions

1. A note on a Star Power end, or just after one, goes down on the first read inside its band. You will see chord 9981's green cymbal hit about 48 ms before its place, while its kick and red are hit about 2.6 ms before the end. 251 chords sit on an end and 112 just after. Is that what you want?
2. When a long frame leaves no read inside a press's band, does the agent press anyway and report it (what `claude/sfe-t4` does today) or leave the gem unpressed and report it? The owner map calls this split (O24).
3. Commit 52d2d6b90 removed the overage list and its pricing, added the band key `to_strict` and turned every refusal into a stop. Nobody asked you. Keep or undo?
4. A squeeze Hydra marks not feasible: does the schedule stop, or write the file and leave it to the player? Three `testdata/input` paths have one.
5. A gem that two engine bands apply to (chord 4912 is the brief's example, row U4): the plan overlaps nothing, so the schedule would stop and name it. What should it do?
6. The owner map has two answers for where Star Power ends on a squeeze-out, `deact_tick` and `window_end_tick` (O7). Your filed words say there is one. Which one does a band's end read?
7. Your words quoted in the brief sit in no rulings file and no session card. File them?

## Out of scope

Row O10 has status `none`. The brief reads it as answered by O9 and O14, and this plan follows the brief. `docs/agents/owner-map.md` says a `none` row goes to the user first, so the main session confirms that with the user before T1.

The step measurement PSB-S1 names is not planned. Nothing here needs to know the next read's clock.

## Owner map

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: When may this note be hit and still count? | `window_side_ms`, `first_judge_ms`, `last_judge_ms`, `src/core/note_window.h:54,64-65` | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." | found |
| O2: How wide is that window at 5000% speed? | `chord_times`, `src/core/note_window.h:81`, together with `window_side_ms` | TM-43's Hydra line (`docs/clone-hero/03-timing.md:555`): "`window_side_ms` ... holds no speed term, and `chord_times` ... takes each chord's time from the song's timing, which is played time at the song speed". The header says "at 100% speed", but the page says the window runs in real time at every speed. | found |
| O3: Are two gems on one pad? | `same_pad`, `src/core/pad_order.h:25` | "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." | found |
| O4: Which earlier notes on the same pad must be hit before this press can hit this chord? | Engine: `hit_before` (`pad_order.h:46`), `same_pad_walk` (`:105`), `pad_press_order_failure` (`:114`). Tool: `far_press_refusal` (`tools/replay_schedule.cpp:312`), `same_pad_floor` (`:355`). | Engine: "The TM-50 guard on planned presses: `presses` holds the planned judge time of every press on one pad." Tool: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note." | split |
| O5: Which gem of an activation chord goes down first? | `Chord::activation_note`, `src/core/model.h:295-297` | "The note Clone Hero flags to activate Star Power on this chord; the rank and its sources are in model.cpp." The user's "Match the game" ruling is quoted at FL-09 (`docs/clone-hero/04-fills.md:97`). | found |
| O6: In what order must a chord's other gems go down so each is paid the multiplier Hydra counted? | Engine: `Chord::note_list(basesorted)` (`model.h:254-257`) and `multsqueeze_gain` (`scoring.h:189-194`). Tool: `press_groups` (`tools/replay_schedule.cpp:252-274`). | Engine: "The one owner of a chord's note order"; "The best order is Chord::notes(true), cheapest first". Tool: "_order_groups in tools/ch_probe/experiments/play_chart.py, moved: ... the lower multiplier first." | split |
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

How the plan treats each split row. O4, O6, O15 and O17: only the engine half is used; the tool halves are the placement rules that go. O7 is Question 6. O22: the schedule decides nothing from it; the dry run's order check names a gem read before its activating gem. O24 is Question 2.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Each gem's band comes from one engine owner | "Each gem gets one band from one owner" | T1 | The test calls the owner and compares every gem's band |
| A note inside its band aims at its chart time | "The aim is the chart time" | T1 | The test fails on any such gem whose aim differs |
| A late gem aims at its band's front; a note on or after its band's last point has no aim | cases 1 and 2 | T1 | The two aim tests in T1 |
| The schedule walks nothing and overlaps nothing | "It walks nothing" | T1 | The reviewer's source check that `same_pad_walk` and `overlap_band` are not called |
| `feasible` asks `is_short()` only | T2 | T2 | The test on the three named paths |
| A gem goes down on the first read inside its band, at or past its aim | "The agent's rule is then one sentence" | T3 | The first two cases of `test_press_schedule.py` |
| Per-pad chart order, with the game's rule for each pad path | "Order is per pad" | T3 | The third case |
| The agent never needs the next read's clock | "No part of this needs to know" | T3 | The one-clock-at-a-time case |
| The dry run names every gem outside its band and every gem unpressed, and fails | "The dry run starts naming failures" | T4 | The three log cases |
| The dry run works out no band of its own | T4 | T4 | The fourth criterion, read by the reviewer |
| The 10 ms schedule writes a file past the five old stops | T5 | T5 | T5's acceptance line |
| Nothing is adjusted to make a named gem pass | T6 | T6 | T6's report shows every name to the user |
| One build, two at most | "Builds" | T5 | The main session's build count in its report |
| The recorded score equals 38,880,215 | "The short version" | LS2 | `ch_compare`'s score line |
| A failed live run is not repeated | LS1 | LS1 | The cap of one run |
| The five unread facts are settled before any executor starts | "Read this first" | T0 | T0's one line per row |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| R1: Path index 4 of the 10 ms dump has total 38,880,215 and 306 activations | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\dump.json` | checked 2026-11-27, read with a script |
| R2: In the old 10 ms schedule file, chord 9957 is at 36518.434 ms, 9981 at 36586.226 with a payment at offset 0.0, 9982 has a payment at offset 2.778, 9983 has none, and each side is 48.15 ms | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json` | checked 2026-11-27, read with a script |
| R3: That file holds 251 payments at offset 0, 112 above 0 with the largest 2.970, and 2 within 0.7475 ms before an end | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json` | checked 2026-11-27, counted with a script |
| C1: Hydra pays a chord at or before the end by chart time | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\backend_value.h:28` `inline bool paid_by_sp_walk(double offset_ms) { return offset_ms <= 0.0; }` | checked 2026-11-27 |
| C2: Hydra also counts a row less than the leeway after the end | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\backend_value.h:43-46` `offset_ms < leeway_ms` | checked 2026-11-27 |
| C3: `end_band` runs from the window's front edge to the end, and the end is inside it | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\squeeze_split.h:135-139` `Band end_band(double chord_ms, double side_ms, double end_ms);` | checked 2026-11-27 |
| C4: `late_gem_band` starts after its end | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\src\core\squeeze_split.h:141-143` `Band late_gem_band(double chord_ms, double side_ms, double end_ms);` | checked 2026-11-27 |
| C5: The T2 schedule overlaps bands today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2\tools\replay_schedule.cpp:94` `GemBand overlap_band(const GemBand& a, const GemBand& b) {` | checked 2026-11-27 |
| C7: The kit agent tests no band against a read today | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\press_schedule.ts:42-45` `the scheduler tests no band or window against a read` | checked 2026-11-27 |
| C8: The agent's header states when a pad may go down again on each path | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\press_schedule.ts:47-54` `may go down again only on the read after` | checked 2026-11-27 |
| C9: The dry run works out no band rule and names no press outside its band | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\agent\frame_dry_run.py:13` `It works out no window or band rule` | checked 2026-11-27, by a search of the file for "band" and "outside", not a whole read |
| C10: The play message carries each entry's band | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t4\tools\ch_mcp\kit_tools.py:843-844` `if press.band is not None:` | checked 2026-11-27 |
| D1: A hit judged in a frame past the end is paid without Star Power | data | `SP-29` `So a hit judged in a frame past the end is paid without Star Power.` | checked 2026-11-27 |
| D2: The game decides by the hit's judged clock, and the equal case needs the clock exactly on the end | data | `SP-33` `The game decides by the hit's judged clock, not the chord's chart time` | checked 2026-11-27 |
| D3: A press inside two unhit same-pad windows goes to the earlier note | data | `TM-50` | checked 2026-11-27, heading and label only |
| D4: A byte picks GetButtonDown or GetButton for the pads | data | `IN-118` | checked 2026-11-27, heading and label only |
| D5: A pad newly down twice in a row is two presses on GetButtonDown and one on GetButton | data | `IN-119` | checked 2026-11-27, heading and label only |
| U1: Each `claude/sfe-t2` commit does what the brief says it does | unchecked | `docs/plans/2026-11-27-press-schedule-bands-brief.md` reports it; no commit was opened with git show | T0 |
| U2: Hitting a note on an end early changes no multiplier and collects no Star Power phrase that Hydra did not count; the old file marks chord 9981 with the key ends_sp set true | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\schedule.json` holds the key; what the key means was not read | T0 |
| U3: `WindowEnds::is_short()` exists and the `feasible` key reads only `forces_sqout` | unchecked | `docs/plans/2026-11-27-press-schedule-bands-brief.md` reports it; one search of three files found nothing and proves nothing | T0 |
| U4: Why the rebuilt schedule stopped at chords 257, 4912, 90532 and 6542 | unchecked | `docs/plans/2026-11-27-press-schedule-bands-brief.md` reports the stops; their causes were not read | T0 |
| U5: The step numbers of the live-6 frame log | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\frame_clock-1.csv` was read by scout PSB-S1, not by the planner | T0 |
| U6: Which pad path the kit takes on this chart | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\plan-schedule-from-engine\docs\plans\2026-11-27-schedule-from-engine.md` reports GetButtonDown in two runs | T6 |
| U7: `ch_start`, `ch_wait_stats` and `ch_stop` ran on this chart and player in live-6 | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\plan-schedule-from-engine\docs\plans\2026-11-27-schedule-from-engine.md` reports it; the run folder was not opened | LS1, blocks nothing |
| U8: The user's words quoted in the brief | unchecked | `docs/plans/2026-11-27-press-schedule-bands-brief.md` quotes them; `docs/sessions/index.md` has no card for session a495479b | question 7 |
