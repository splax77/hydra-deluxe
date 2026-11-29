# Plan: the press schedule rebuilt from what Hydra already knows

Planner PS-RB0, session f9168c5d-7bc2-4d96-9801-f74e80492779, 2026-11-28. Cut from main at efcb79c64. The code this plan cites was read in the main checkout.

## Read this first: what was settled on 2026-11-28

The first version of this plan held three questions and asked for three map rows. All six are now settled, and the plan has no open question. "Settled, so nobody asks again" below says how each was settled and quotes the words. The answers reached this planner through the main session's message, so they are row U9 until PRE0 puts them in a card.

## The short version

Live run LS2 pressed seven notes on time that Hydra's path needs hit early. Each is the note that makes Star Power ready just before an activation. I checked the run's `schedule.json`: for all seven, that note has one press, rule `plain`, aim 0, banded by its whole window (row R1). The schedule never reads the engine's early-fill figure (row C2). So the game saw Star Power ready too late, on the brief's account, and the planned fill never appeared (row U1).

That miss is one case of a wider fault. `schedule_json` in `tools/replay_schedule.cpp` is one function of about 580 lines. It reads engine answers and, in between, applies rules of its own: where a press aims (`band_aim_ms`), when a paid note is banded by an end (its own test at line 499), how gems are grouped (`press_groups`), and, on the unmerged branch, three more passes for the margin. When no branch of that function matches a chord, the chord falls through to the last line and gets a plain on-time press. That fall-through is why an activation with an early fill was pressed plain.

The rebuild changes the structure, not only this case.

1. A new engine-side list, the **hit needs**, says for each chord of a path what the path needs from that hit. Each entry is read from one row of the owner map and names it. The list decides nothing.
2. A chord the engine gives no answer for is a "no answer" entry. It is never a plain press.
3. The schedule becomes a writer. It turns each need into one press row. It holds no band, aim or order rule. The two things in it that are not Hydra's are the user's own: the wrong-pad press for a skipped fill, and the 5 ms margin. They sit in one marked section.
4. The early fill is the first need added that the old schedule lacked.

## What the user asked for

These are filed under `## Confirmed` (rows G1 to G5):

- "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin"
- "i asked for a safety margin of 5ms. that means 5ms on top of whatever the squeeze already calls for. i don't know why you chose to interpret it as aim for a fixed 5ms on everything. that doesnt even make sense."
- "this is actually an issue that can come up at normal speed as well, and the way to handle it is to intentionally play the wrong note when you want to skip a fill. that wrong note will satisfy the activation note's hit window"
- "you can just... aim for a bigger window? you dont have to cut it so close"
- "there should never be two different answers for where star power ends. ever."

These were typed in this session and reached me only through the brief. No file holds them yet, so they are row U3, and PRE0 puts them in a card:

- "hydra doesn't provide press times, but press times should be possible to derive using only values taken from hydra. hydra supplies the path, the schedule creates the presses"
- "this whole fucking time i have been trying to build up a tool that is using what hydra already knows. and you useless fuckers keep piling your own rules onto it that immediately fail when they encounter a case you didn't expect"
- "honestly i have no trust for tests because claude will just invent its own fake data and then test that the code it wrote produces the result it expects on that fake data"
- "this only addresses the result, not the fundamental code problem."
- "i made up the 5ms rule for hail the sun because we're aiming for a path under the path limit of 10 and i just want to prove a run is possible. i know there are issues with squeezing near the edges of the hit window and right now i am not concerned about that"
- On row O24: "this is literally just describing front end squeezing. a very significant part of achieving the optimal score????"

## What I checked, and what I could not

The seven activations are numbers 87, 119, 173, 205, 259, 274 and 278 of the path, on chords 31140, 40595, 58994, 69668, 86238, 90424 and 91350. Their ready notes are chords 31134, 40579, 58965, 69650, 86223, 90411 and 91332. Each ready note has one `plain` press with aim 0.0 and a band equal to its whole window. None of the seven passed over a fill (row R1).

I could not confirm two things the brief says. The schedule file and the path dump hold no early-fill figure for an activation's own fill, so "2.2 to 6.0 ms after the deadline" is not in any file I opened (row U2). And I did not trace in the run's files that the game failed to activate on those seven chords (row U1). PRE1 checks both.

The run's schedule holds 306 activations, and 12 of them have two different ends (row R2).

## The design

### The hit needs

One new pair of files, `src/core/hit_needs.h` and `.cpp`, holds one function. Given a song, a path's activations, the replay of that path and the rules, it returns one list per chord. Each entry has a kind, the owner-map row it came from, and that owner's value, unchanged.

| Kind | What the path needs from the hit | Owner rows | Status |
|---|---|---|---|
| window | The chord is hit inside its own window. | O21, O27 | ready |
| activation note first | On an activation's chord, the activation note goes down before the chord's other gems. | O1, O3, O24 | ready |
| pay order | A chord's gems go down in the order the engine paid them. | O23 | ready |
| squeeze anchor | The anchor is judged at the engine's judge time. | O12, O13, O14, O15, O16 | ready |
| squeezed note | The squeezed note is judged in the split's band; a squeeze-out's late gems after the end. | O10, O14, O15, O17 | ready |
| needs no timing | A squeeze the engine says needs no timing asks nothing more of the hit. | O11 | ready |
| skipped fill, gem held back | The activation gem of a passed-over fill the game will offer is not pressed. | O7, O8 | ready |
| ready early | The note that makes Star Power ready is judged early enough for the planned fill to appear. | O4, O5, O6, O35 | ready; the own-fill figure after a passed-over fill waits for CO1 |
| ready late | That note is judged late enough for a passed-over fill not to appear. | O4, O9 | ready |
| paid inside | A chord Star Power paid is judged by that window's end. | O18 (`deact_tick` only), O19, O20 | ready |
| same-pad order | Presses on one pad stay in chart order, each in its own window. | O25, O26 | ready |
| earlier window not yet open | A press does not go before the opening of every earlier chord's window. | O36 (player-side), O27 | added by MG, in the player-side section |
| after the end | A chord Hydra counts outside Star Power is judged after the end. | O37 (player-side), O18 (`deact_tick` only), O20 | added by MG, in the player-side section |
| no answer | The engine holds nothing for a question this chord raises. The entry names the question. | none | ready |

Two engine entries that bound the same side of one chord's judge time (two ends, or two fronts) are not combined. The writer stops and names the chord and both owners. M1 reports how many such chords the Hail The Sun path has, and they go to the user. The only intersections the writer makes are the two player-side bounds below (O36 and O37), which narrow a band after the fact; a band left empty stops the schedule the same way.

The activation-note-first entry holds O24's value, the activation's `frontend_sp_points`, unchanged. The entry exists on every activation chord (it needs only O1 and O3), so the writer needs no condition to put the activating gem first. The value tells the file, the dry run and the hit report what that order is worth. Today's `press_groups` already puts the activating gem first on every activation and never reads `frontend_sp_points` (row O24), so S1 changes no press. How far apart the two presses go is the player's (SC-41), named in "Out of scope".

The pay-order entry holds the engine's own order: the gems of `ReplayNote` in list order, each with `ReplayNote::multiplier` (row O23). Which gems share one press frame is today's `press_groups` rule, moved unchanged by S1. No engine owner names it (row O23's "Schedule today" cell), and its comment cites the user's "Only where it matters". The plan adds no new frame rule. That one rule still lives in the schedule, so the promise "holds no band, aim or order rule" means no rule beyond it.

The list is in `src/core` because it is a statement about the path, and the engine is where the path lives. No Hydra screen reads it in this plan.

### The writer

`schedule_json` keeps the file's shape. For each chord it reads the need list and writes press rows. It calls no band, split or window function itself. A "no answer" entry makes it throw, naming the chord and the question, and no file is written. That is today's stop behaviour, kept (row C19).

The plain press stops being a fall-through. A chord gets a plain press only when its list holds the window need and nothing that bounds its judge time.

### The user's two values

The wrong-pad press for a skipped fill (row O33) and the 5 ms margin (row O34) have no engine owner. The user gave both. They stay in the schedule, in one section headed as the user's, each beside its filed words. The wrong-pad code moves there unchanged in S1. The margin is added in MG.

### Where a press aims, and where Star Power ends

These are the map's two `split` rows, O29 and O18. Both are settled; see "Settled, so nobody asks again". Every banded press aims at `band_middle_ms`, and press timing reads `deact_tick` only. S1 still keeps today's calls as they are, so M0 can show S1 moved nothing; A1 and B1 then make the two changes.

### The player-side section

The user allowed one marked section for game rules that no Hydra code holds (row U9, answer A). It sits beside the 5 ms margin and the wrong-pad press. It holds exactly three rules, each citing its Clone Hero block: a press cannot reach its note before an earlier chord's window has opened (O36, TM-50); a chord Hydra counts outside Star Power is judged after the end (O37, SP-29); and the delay before the game judges a press (O32, SP-47), which stays in the player. Nothing Hydra knows is answered there. A rule in that section that an engine owner could answer is a review finding.

## The unmerged branch `claude/psb2-schedule`

The branch is dropped. It is never merged.

Its diff against main changes six files: the schedule's two source files, three test files and `docs/agents/clone-hero-mcp.md`. I read the two source files' diff. One thing in it has an owner in the map: the number, `kSqueezeMarginMs`, which row O34 gives to the user. Task MG types that constant again, with the user's two filed lines beside it.

The rest of the branch is the kind of rule this plan removes. `reach_from` is the latest opening of any earlier chord's window plus the margin. `hold_front` moves a band's front to it. A loop then drops the aim of whichever same-pad press "does not carry the margin". None of the three has a row in the map. `reach_from` answers a real game question, which is now row O36 and is written in the player-side section as one bound, with no margin folded in.

The branch's new tests are dropped too. Several run on charts written for the test, and the user asked for real charts only.

## Which rows of the two earlier plans this replaces

Both plan files are on main. F1 removes them when this work finishes.

From `docs/plans/2026-11-27-press-schedule-bands.md`, this plan replaces the whole section "The press rule, worked out from the owner map" and these Promise map rows: "Each gem's band comes from one engine owner", "A paid note whose window reaches past its end takes a band that stops at that end", "Which end an end band reads is the user's answer, not the plan's", "A note inside its band aims at its chart time", "A late gem aims at its band's front; a note on or after its band's last point has no aim", and "The schedule walks nothing, overlaps nothing and takes no middle". Its answer to its own Question 6 ("Not asked: the user's D269 call 4 settles it") is replaced by "Where a banded press aims: the middle of its band" under "Settled" here. Its T3 and T4 rows, the kit agent and the dry run, stand.

From `docs/plans/2026-11-28-press-schedule-skip-and-margin.md`, this plan replaces all of Part B and its Promise map rows from "The margin is 5 ms, the user's number, typed once" down to "On one pad the press that does not carry the margin loses its aim", plus M1's Part B counts. Part A (the wrong-pad press) and Part C (the hit trace) stand. Their code is on main.

## Builds

Two builds, both the main session's: M0 after S1, CO1 and E1, and M1 after E2, B1, A1 and MG. Agents build nothing.

## The tasks

Every executor is one Opus agent in its own worktree cut from main. Every new test runs on charts from `testdata/input` through the corpus helpers `tests/test_schedule_from_engine.cpp` already uses (row C21). No new test builds a chart, an `Activation` or a replay by hand. Each expected value is asked of the engine owner in the test, never worked out again and never typed. Executors run no test; these all need a build.

### PRE0: put this session's words where a plan can cite them

The main session. Runs beside S1.

It writes this session's card with the six quotes above and the answers row U9 names, and checks row G6's card line, under "The user's words", or asks the user to file them.

Acceptance: row U3's quotes are each found, letter for letter, in a file under `docs/sessions/` or `docs/agents/rulings/`.

### PRE1: read LS2's files for the two facts I could not confirm

One read-only Sonnet scout. Runs beside S1. Owns no file.

It reads `hit_report.txt`, `sp_watch-1.csv` and `launch-20261128-110742.jsonl` in the LS2 folder. For each of the seven chords it reports whether the game activated there, and the song time the game's meter first read ready beside the schedule's `sp_ready_ms`. It reports the tool calls the launch log shows, for LS1's `Calls:` line (row U6). It reports activation 5's two ends from `schedule.json` for the "Known split" note (row U4).

Acceptance: the report gives one line per chord with both times, or says which file lacks them. Cap: 20 minutes. Settles rows U1, U4 and U6.

### S1: the hit needs list, and the schedule as its writer

Owns `src/core/hit_needs.h`, `src/core/hit_needs.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_hit_needs.cpp`, and `CMakeLists.txt` (only its core source list, at line 332; test files are picked up by the glob at line 771, so no test list is edited). Uses owner rows O1 to O4, O7, O8, O10 to O17, O20, O21, O23 to O27 and O33.

It adds the list with every kind marked "ready" in the table. The paid-inside, aim and press-frame code (`press_groups`) moves into the list as it is today, calls unchanged, with a comment that names the two "Settled" answers A1 and B1 carry out. It rewrites `schedule_json` as a writer over the list. The wrong-pad press moves into the user's section unchanged. It changes no press.

Acceptance:

- For every stored path of every corpus chart, each entry's value equals what its owner returns when the test calls that owner directly for the same chord.
- For every corpus path, every chord has at least one entry, and every press row in the file belongs to an entry of its chord. A press with rule `plain` sits only on a chord whose list holds nothing that bounds its judge time. This is the check that fails if a fall-through comes back.
- For every corpus path, the schedule throws exactly when the list holds a "no answer" entry, and the line names that entry's chord. The test fails by name if the corpus yields no stop at all (row U7).
- The reviewer reads `tools/replay_schedule.cpp` and confirms it calls no function of `core/squeeze_split.h`, `core/note_window.h` or `core/pad_order.h` outside the user's section.
- M0's file comparison passes.

### E1: the file carries the engine's early-fill and frontend facts

Waits for: S1. Owns the same schedule files as S1 and `tests/test_schedule_early_fill.cpp`. Uses owner rows O4, O5 and O24.

Each activation in the file gains `e_offset_ms` (`Activation::e_offset`), `early_fill_needs_timing` (the engine function of that name on that figure), `skips`, `frontend_sp_points`, and an `early_fill` object from `early_fill_row`: the ready chord, its window side and the safe sum, or null when the engine gives no row. These are facts. No press moves.

Acceptance:

- For every corpus activation, each new key equals the engine accessor's value asked in the test.
- The test fails by name if the corpus holds no activation with zero skips whose `early_fill_needs_timing` is true (row U5).

### M0: build, test, and show S1 moved nothing

The main session. Waits for S1, CO1, E1 and their review.

It builds once and runs the tests the precheck lists. It makes the schedule for path 4 of the Hail The Sun dump with main's `hydra_replay` and with the branch's, and compares the two files.

Acceptance: outside the keys E1 adds and the build stamp, the two files are equal. Any other difference is reported with the chord and is not adjusted. The report gives `e_offset_ms` for the seven activations, which settles row U2.

### CO1: carry the activation's own early-fill figure out of the search

Runs beside S1. Owns `src/core/model.h`, `src/core/model.cpp`, `src/search/engine.cpp`, `src/store/stored_versions.h` if the record's stored layout changes, and `tests/test_own_fill_offset.cpp`. Uses owner row O35.

The search works the own fill's figure out at `src/search/engine.cpp:1290` and drops it when a fill was passed over (row C12). CO1 keeps that same value on the activation, in a new field, filled by that same line and by `Engine::own_early_fill`. It also keeps the deadline in ms that figure was measured against (`e.activation_fill_deadline_ms` for the own fill; for each passed-over fill, the deadline the search held when it passed that fill over), in a second new field, so E2 reads each deadline and never rebuilds one as ready time plus figure, which would be a second owner of `fill_e_offset`'s inverse (row C8). If the search does not hold a passed-over fill's deadline at that point, the executor stops and reports (row U12). It changes no existing field, so `Activation::e_offset` and every screen read as before. If keeping the field changes a stored layout or a stamp, the executor stops and reports before changing either; that is the user's call.

Acceptance:

- For every corpus activation with no passed-over fill, the new field equals `Activation::e_offset`.
- For every corpus activation, the new field is never below minus the activation's `e_window_ms`, because the search refuses such a fill (`fill_refuses`). The test asks `fill_refuses` and types no number.
- The test fails by name if the corpus holds no activation that passed over a fill.
- For every corpus activation, each carried deadline equals `activation_fill_deadline_ms` asked in the test for that fill, or the executor stops and reports (rows U8, U12).
- The reviewer confirms no path text, badge or stored figure changed.

### E2: the ready note's two needs

Waits for: A1 (which waits for B1 and M0), CO1. Owns `src/core/hit_needs.h`, `src/core/hit_needs.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h` and `tests/test_ready_note.cpp`. Uses owner rows O4, O5, O6, O8, O9, O22 and O35, and premise rows U8, U12 and D3.

It adds the "ready early" and "ready late" kinds. The limit of each is the deadline CO1 carries for that fill, read as it is (row O6). Ready early applies to an activation with no passed-over fill whose `early_fill_needs_timing` is true. The ready chord is the one on `sp_ready_tick`, and every gem of it shares the need, because the phrase's bar arrives when its last chord is hit (O22). Ready late applies to each passed-over fill whose gem is not left out. An activation that passed over a fill reads its own fill's figure from CO1's field, and gets the ready-early need when `early_fill_needs_timing` is true of it. A record whose CO1 fields are unset gets a "no answer" entry. That stop is covered by S1's corpus test, which already requires a stop exactly when such an entry exists; E2 adds no test on a record made by hand.

The press aims at the middle of its band (A1), and MG gives it the margin.

Acceptance:

- For every corpus activation the ready-early rule covers, the ready chord's press band ends at the deadline `activation_fill_deadline_ms` returns when the test asks it for that activation's fill. If the test cannot ask that owner for a fill from a `Song`, the executor stops and reports; it does not substitute a sum (row U8).
- For every corpus passed-over fill whose gem is kept, the ready chord's band starts at that fill's deadline, asked the same way.
- For every corpus activation that passed over a fill and whose own figure needs timing, the ready chord's band ends at its own fill's deadline, asked the same way.
- The test fails by name if the corpus holds no case of each of the three.
- LS1's pass line.

### B1: a paid chord is judged by the one end

Waits for: M0. Owns `src/core/hit_needs.h`, `src/core/hit_needs.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tools/ch_probe/experiments/play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`), `tools/ch_probe/tests/test_play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/tests/test_play_chart.py`) and `tests/test_paid_end.cpp`. Uses owner rows O18, O19 and O20, and premise rows U10 and U13.

It removes the schedule-made test "this chord's last judge point is later than the end" (row C16). Every chord in `ReplayChord::paid_by` gets `end_band` at `deact_tick`, the end its payment names, as its anchor's lead moves it. The schedule stops reading `window_end_tick` and stops writing `window_end_tick` and `window_end_ms`. The chord key `ends_sp` stays, because `tools/ch_probe/experiments/play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`) reads it on every chord (row U10); it is now true on the chord at `deact_tick`, and the ch_probe reader and its test change only if that needs it. `end_band` already returns the whole window when the end is past the window, so no test of the plan's own is needed (row C5). The file then prints one end per activation.

Acceptance:

- For every corpus chord with a payment, its band equals `end_band` called in the test with that end.
- No key of the file holds a second end. The reviewer reads `activation_json` for it.
- A Grep of `tools/replay_schedule.cpp` and `src/core/hit_needs.cpp` finds no `window_end_tick`. Before the keys go, the executor greps `tools` and `tests` for a reader of `window_end_tick` and `window_end_ms` besides the schedule's own files (row U13); one found is reported, not patched.

### A1: one owner for where a press aims

Waits for: B1 (same files). Owns `src/core/hit_needs.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h` and `tests/test_press_aim.cpp`. Uses owner row O29.

Every banded press aims at `band_middle_ms` of its band. `band_aim_ms` is removed from the code, and with it the press that has no aim.

Acceptance:

- For every corpus press with an aim, the aim equals the surviving owner's value for that press's band, asked in the test.
- A Grep of `src` and `tools` finds one definition that answers where a banded press aims.
- `pad_press_order_failure` still passes or stops on every corpus path; a new stop is reported with its chord, not worked around.

### MG: the user's 5 ms

Waits for: E2 (which waits for A1, B1 and M0). Owns `src/core/hit_needs.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h` and `tests/test_press_margin.cpp`. Uses owner rows O27, O32, O34, O36 and O37.

It adds `kSqueezeMarginMs` once, in the user's section, with the two filed lines beside it. It applies it to a squeeze's presses and to the ready note's early hit (row U9, answer B), and to no other press. It adds no pass that moves one press to make room for another.

It also writes the player-side section's two schedule rules, each beside its Clone Hero block id. For O36, a press whose band opens before the latest opening of any earlier chord's window takes that latest opening as its band's front, each opening read from `first_judge_ms` (row O27). For O37, a chord with no payment whose window opens before a Star Power end is judged after that end. Each is one bound on one press. A press whose band is empty after its bounds stops the schedule, naming the chord and the bounds. O32 stays in the player and is only named in the section's comment.

Acceptance:

- For every corpus press the margin covers, its aim is at least the constant, read by name, clear of each limit its need entry names. The limits are read from the entry, not worked out in the test.
- A press that cannot be that clear stops the schedule, naming the chord and both limits.
- For every corpus press, its band's front is at or after `first_judge_ms` of every earlier chord (O36), and for every corpus chord with no payment whose window opens before its activation's `deact_tick`, its band's front is after that end (O37). Each is asked of the owner in the test, not worked out.
- A Grep finds no `reach_from`, `hold_front` or second copy of the number.

### M1: build, make the schedule, dry run it on LS2's frame log

The main session. Waits for E2, B1, A1, MG and their review.

Acceptance:

- The schedule for path 4 writes a file, or its stop goes to the user with the chord and question it names.
- For each of the seven activations, the report gives the ready chord's press row.
- `tools/ch_mcp/agent/frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py`) runs on the new file and LS2's `frame_clock-1.csv`. It exits zero, or every gem it names is shown to the user before LS1.
- The report counts the chords stopped for two bounding needs.

### F1: finish

The main session, after LS2. It removes both earlier plan files and this one in the merge that finishes the work, fixes any line that still names them, updates `docs/agents/clone-hero-mcp.md` where it describes the margin, and writes what LS1 showed about FL-24 onto `docs/clone-hero/04-fills.md`.

Acceptance: `git ls-files docs/plans` lists none of the three, FL-24's block cites LS1's folder, and `git branch --merged main` does not list `claude/psb2-schedule`.

## Known causes of a miss or a wrong score on LS1

The main session shows this list in the go request, scaled to the new file.

1. The early hit may not move the game's ready moment the way Hydra models it. FL-24 is labelled "Hydra assumes it, never checked". LS1 is the first test (row D3).
2. The game judges a press a frame after the clock the player read (SP-47). A press aimed just before a deadline can be judged after it.
3. A press before an earlier chord's window opens reaches no note. The earlier plan says this cost two notes in the run before LS2; I did not check that. MG's O36 bound is the answer, and it has never been seen in a run.
4. A chord Hydra does not pay, whose window opens before a Star Power end, can be judged before that end and be paid. MG's O37 bound is the answer, and it has never been seen in a run.
5. The wrong-pad press needs Star Power ready in the game. If the meter has drifted, it is an overhit.
6. A long frame can skip a whole band. The player then presses late and names it.
7. Accents and ghosts need a hit velocity no owner gives (row O31).

## The live steps

No step is timed from chat. The game holds the song and every press goes on the game's clock.

### LS1: play the rebuilt schedule on Hail The Sun at 5000%

Waits for: M1, PRE1. Uses premise rows D3 and U6.

Calls: `ch_start` (seen: psb2-ls2 run 1), `ch_run_chart` (never tried), `ch_wait_stats` (seen: psb2-ls2 run 1), `ch_stop` (seen: psb2-ls2 run 1)

`ch_start` is called with `human=True`. `ch_run_chart` gets M1's schedule with `hit_trace=True`. It is never tried because the ready-early presses are new. The three seen markers rest on row U6.

Pass: the game activates on each of the 306 planned activation chords and on no other, read from the hit report. Cap: one run. A failed run is not repeated. The report leads with the misses and each one's traced cause.

### LS2: compare the game's score with Hydra's

Waits for: LS1's run folder.

Calls: `ch_compare` (never tried)

Pass: the game's recorded score equals the schedule's replay total, and the settings line passes. Cap: one call. Nobody adjusts either number.

## Questions

None. Each one the first version held is settled below.

## Settled, so nobody asks again

**Where a banded press aims: the middle of its band.** Every banded press aims at `band_middle_ms`. This is settled by the record and is not to be asked again. The sources are the filed ruling "you can just... aim for a bigger window? you dont have to cut it so close" (row G5); session 31e4f22f, "hydra already knows what timing you need and it can be split equally" (row G6); and session f741bc1a, "the goal is to hit every note" (row U9). Asked once more on 2026-11-28, the user answered: "how many times have i been asked this in the past 4 days and why does this keep coming up?? why is it impossible for you to remember my answers??" (row U9).

**The 5 ms margin covers the ready note's early hit.** The user, 2026-11-28: "i only mentioned squeezes because nobody told me early fills were a concern!!!!!! honestly i dont understand these insanely stupid questions" (row U9).

**Game rules with no Hydra code go in one player-side section.** To "May the schedule keep these as player-side rules taken from the Clone Hero pages, in one marked section next to your 5 ms margin and wrong-pad press?" the user chose "Yes, one section (Recommended)" (row U9). That covers rows O36, O37 and O32.

**Press timing reads `deact_tick` only.** The scout read both functions and their callers. `deact_tick` is the end every backend offset and every payment is measured from; `window_end_tick` is read by displays and by the chord row's `ends_sp` (rows C6, C7, C22). This is not a user question for this plan.

**The activation's own early-fill figure is carried out.** Row O35 is `carry out`, and CO1 does it.

## Known split, not in this plan

Hydra's displays still read a second end. `window_end_tick` feeds the Preview's end marker, the Path Builder's text and the dump. On activation 5 of this path, `deact_tick` is tick 376,080 (5,350.414 ms, chord 1343) and `window_end_tick` is tick 375,960 (5,348.876 ms, chord 1342, its squeeze-out), 1.538 ms apart. Twelve of the 306 activations differ this way (row R2; the activation 5 figures are the scout's, row U4). The filed ruling says there is never a second answer (row G4). This plan does not fix the displays and gives the split no task.

## Out of scope

For the user to approve.

- How hard a ghost or accent is hit (row O31). No owner; nothing is added.
- How long after a send the game judges a press (row O32). It stays the player's.
- The gap between the activation note's press and its chord's other gems (row O24's player-side half, SC-41).
- A read whose clock equals a fill's deadline exactly. `Band` has no strict back edge (row C18), and this plan adds none.
- Any change to what a Hydra screen shows. None is made.
- The existing tests on written charts. They stay as they are; this plan adds none like them and removes only those that pin a rule a task removes.

## Owner map

| Question | Owner | Its own words | Status | Schedule today |
|---|---|---|---|---|
| O1: Which chord does each activation go on? | `Activation::timecode` and `Activation::chord` (`src/core/model.h:650-651`) | "The search sets these on every activation it makes, so they are plain values (docs/adr/0017)." | found | Reads it: `act.timecode.ticks()` (`tools/replay_schedule.cpp:159`). |
| O2: Which Star Power windows does the path hold, in order? | `Path::walk_activations` (`src/core/model.h:954`); `windows_for_path` (`src/core/replay.h:297`) | "The Star Power windows a stored path describes: one per activation, with its deactivation node read straight off the record (Activation::deact_tick, stamped by the search)" | found | Reads it: `schedule_for_windows` pins the dump's windows through `search_target` and walks `path.walk_activations()` (`:859-872`). |
| O3: Which gem of an activation chord is the one that turns Star Power on? | `Chord::activation_note` (`src/core/model.h:297`, body `src/core/model.cpp:327`) | "The note Clone Hero flags as the chord's activation note: the pad with the highest lane_bit, and the kick only when the chord has no pad." | found | Reads it: `flagged` (`:514-521`), `kept_gems` (`:88-95`), the skip pad (`:776`). |
| O4: When had the meter reached the activation level (Star Power ready)? | `Activation::sp_ready_tick()` (`src/core/model.h:700`), the free `sp_ready_tick(bank_ticks)` (`:645`) | "The one home of 'enough Star Power saved to activate' for a stored list." | found | Reads it and writes `sp_ready_tick` and `sp_ready_ms` (`:184, :240-241`). No press reads them. |
| O5: Does this activation carry an early fill (the E in the path text), and how early must the ready note be hit for the fill to appear? | `Activation::e_offset` (`src/core/model.h:655`), `Activation::is_e_critical` (`:773`), `early_fill_difficulty` (`:379`), `early_fill_row` (`src/core/note_window.h:214`) | "The e_offset is how long before the deadline SP became ready (negative: after it)." (`model.h:363`) and "E0: SP came ready less than the window before the deadline, and nothing was skipped." (`:372`) | found | Does nothing. Search of `tools/replay_schedule.cpp` and `.h` for `e_offset`, `is_e_critical`, `early_fill_row`, `is_E0`: only `skipped_fill_e_offsets` appears (`:105, :111-114, :233`). The ready note's chord gets a plain press (`:660`). |
| O6: When is a fill's deadline, the last moment Star Power can become ready for the fill to still appear? | `activation_fill_deadline_ms` (`src/search/graph.cpp:62`); its stored form is `skipped_fill_e_offsets` and `e_offset` (deadline minus ready time) | "The E threshold: a fixed lead in beats before the fill marker." (`graph.cpp:67`); "the fill's e_offset (fill_e_offset) as the search worked it out when it passed that fill over" (`model.h:709-710`) | found | Never asks for the deadline. Reads only the stored figure of passed-over fills (`:105, :233`). |
| O7: Which fills did the path pass over before each activation? | `Activation::skipped_fill_ticks` (`src/core/model.h:707`) | "The fills the path was shown and passed over before this activation, in chart order." | found | Reads it (`:229-235, :290-292`). |
| O8: For a passed-over fill, will the game offer it unless the player holds the activating gem back (Star Power was ready in time)? | `early_fill_needs_timing(e_offset)` (`src/core/model.h:401`) on `skipped_fill_e_offsets` (`:712`) | "Does an early fill need timing (timing_needs_hitting)? A fill with time to spare spawns however the player hits the activation." | found | Reads it: `fill_gem_left_out` is `!early_fill_needs_timing(...)` (`:104-106`). Leaves the activating gem out of the chord's presses (`:307-315`). |
| O9: For a passed-over fill the game would not offer if the ready note is judged late enough, how late is late enough? | The same stored figure: `skipped_fill_e_offsets` (`src/core/model.h:712`), with `fill_refuses` (`:370`) | "The fill refuses to spawn: SP became ready later than the window allows." (`model.h:369`) | found | Does nothing. A kept fill (`left_out` false) is pressed as a plain press over the whole window with aim 0 (`:660`). No front is set from the figure. |
| O10: Which squeezes does each activation have: in or out, which chord is squeezed, how many ms? | `Activation::sqinouts` (`SPSqueeze`, `src/core/model.h:654, 444-477`), `Activation::squeeze_chord_tick` (`:759`) | "A SqIn (+) or SqOut (-): which way the note is squeezed across the SP end, and by how many ms." | found | Reads it (`:191-197`). |
| O11: Does a squeeze need any timing from the player? | `SPSqueeze::needs_no_timing` (`src/core/model.h:464`) | "Whether the squeeze is already done with no frontend timing: its figure does not need hitting (timing_needs_hitting, D302)." and "Which side of the SP end the note sits on is core::paid_by_sp_walk's question, not this one." | found | Reads it (`:402, :423, :595`). A squeeze that needs none gets a plain press, rule `needs_no_timing`. |
| O12: Which note moves a squeeze's end (the anchor), and which end is it measured against? | `Activation::squeeze_anchor_tick` (`src/core/model.h:756`), `squeeze_end_tick` (`:751`), `end_anchor_tick` (`:752`), `deact_anchor_tick` (`:754`) | "The note whose timing moves the end squeeze k was measured from." (`:755`) | found | Reads them (`:193-195, :459`). |
| O13: How far does an early or a late press of the anchor move the end (the ratio, each side)? | `SPSqueeze::transfer`, `Activation::transfer_post` (`src/core/model.h:476, 769`); `stored_scale` (`src/core/squeeze_rating.h:198`); `step_transfer_scale` (`:65`) | "The step scale: the transfer scale of one step of act.sp_end_steps ... The one owner of a step's ratio" (`squeeze_rating.h:59-62`) | found | Reads it: `stored_scale` (`:201`), `step_transfer_scale` (`:463`). |
| O14: Which way is each of a squeeze's two notes pressed, early or late? | `squeeze_presses` (`src/core/note_window.h:123`) | "The squeezed note's way is the word the squeeze sentence prints for it, 'early' or 'late'. It follows the squeeze's kind and SPSqueeze::needs_no_timing together, never the kind alone." | found | Reads it through `squeeze_geometry` (`:424`; `g.anchor_press` at `:472`). |
| O15: At what time is each press of a squeeze judged (the anchor's lead and the squeezed note's time)? | `squeeze_judge_times` (`src/core/squeeze_split.h:179`), `split_at_lead` (`:163`), `equal_room_lead_ms` (`:110`) | "Where a squeeze's two hits are judged when `g` alone sets its anchor's lead: the lead is floored_lead_ms of equal_room_lead_ms, and the two judge times are split_at_lead's aims at that lead" (`squeeze_split.h:168-171`) | found | Reads it (`:434, :589`). See the Stop check: this is an engine value that is a press time. |
| O16: Does a squeeze fit inside the game's windows (safe sum, same-pad overlap, forced squeezed-out chord)? | `squeeze_window_ends` and `WindowEnds::is_short` (`src/core/note_window.h:199, 175`) | "A squeeze's row also keeps the answers of the two checks squeeze_window_ends asks when the sum is not short." (`:159-160`) | found | Reads it; throws when a squeeze is not feasible (`:398-422`). |
| O17: Which gems of a squeezed-out chord are paid outside Star Power (the late gems)? | `sqout_late_notes` (`src/core/scoring.h:75`) over `sqout_pays_outside` (`:70`) | "Every place in `chord`'s Chord::note_list(true) order that sqout_pays_outside names, in order: the gems a squeeze-out's late press holds (hydra_replay schedule)." | found | Reads it (`:606`). |
| O18: Where does Star Power end for an activation, as the game turns it off? | `Activation::deact_tick()` (`src/core/model.h:729`) and `Activation::window_end_tick()` (`:735`) | `deact_tick`: "the deactivation node D, the last stored step's end: the node every backend row's offset was measured against ... Where SP ends as played is window_end_tick()." `window_end_tick`: "Where this window's Star Power is over as played: the squeezed-out chord when core::after_sp_end says it is not after deact_tick() ... otherwise deact_tick()." | split | Reads both and keeps them apart: `final_ends` from `deact_tick` times every press (`:293`, comment `:276-280` "each read from its own owner and neither from the other"); `sp_ends` from `window_end_tick` only prints a chord's `ends_sp` (`:294, :349`). The user's filed ruling (`docs/agents/rulings/code-and-engine.md:12`, under Confirmed): "there should never be two different answers for where star power ends. ever." |
| O19: How far does the anchor's lead move the activation's final end? | `end_shift_ms` (`src/core/squeeze_split.h:77`), `end_at_lead_ms` (`src/core/squeeze_rating.h:175`) | "The one place the end's shift is worked out." (`squeeze_split.h:76`) | found | Reads it (`:473`). |
| O20: Which chords did Star Power pay, by which window, and so which must be judged by the end to be paid inside (including the backends within the 3 ms leeway)? | `ReplayChord::paid_by` (`src/core/replay.h:230`), over `core::paid_by_sp` and `core::counted_without_squeeze` (`src/core/backend_value.h:72, 43`) | "Every window whose core::paid_by_sp is true for this chord ... non-empty exactly when in_sp is true." (`replay.h:225-228`); "Counted under Star Power with no squeeze: at or before the SP end, or less than the leeway (Rules::backend_leeway_ms) after it." | found | Reads `paid_by` (`:336, :496`). The condition "this chord's last judge point is later than the end, so band it by the end" (`:499`, `end_of` `:493-510`) is the schedule's own composition of `last_judge_ms`, the end and `end_band`. A chord after the end and not in `paid_by` gets the whole window, aim at its time (`:660`); nothing makes it judged after the end. |
| O21: Which notes does the path hit? | `Path::chart_base_score` comment (`src/core/model.h:983-985`); `replay_path` (`src/core/replay.h:280`) | "Every path hits every note, so it is the same on every path." | found | Presses every chord, except a skipped fill with no gem left to send (`gets_no_press`, `:527-533`). |
| O22: Which chord awards each Star Power phrase (the chord that must be fully hit for the bar to arrive)? | `close_sp_phrase` (`src/parse/song.cpp:418`), `ReplayChord::is_sp_phrase_end` (`src/core/replay.h:193`), `Activation::bank_rise_ticks` (`model.h:693`) | "The one owner of 'which chord awards this SP phrase', for both formats." (`song.cpp:409`) | found | Does nothing. Search of `tools/replay_schedule.cpp` for `is_sp_phrase_end`, `flag_sp`, `bank_rise`, `phrase`: no hits. |
| O23: What multiplier is each gem paid at, and so in what order must a chord's gems that straddle a multiplier step go down? | `ReplayNote::multiplier` (`src/core/replay.h:158`) from `category_scores` per-note rows (`src/core/scoring.h:53-59`); the path text's "Hit X and Y last/first." is `MultSqueeze::howto` (`src/core/model.h:529`), which reads the same rows | "In the best order (cheapest first) the notes past the step are the ones paid at a higher multiplier than the first note." (`model.cpp:418-419`); "The combo multiplier this note was paid at, as category_scores applied it." (`replay.h:155`) | found | Reads the multiplier (`:582-583`) but orders by its own rule: `press_groups` "The activating gem goes first ... The rest go lower multiplier first ... gems that share one multiplier stay one group" (`:121-127, :128-145`), and "A later group goes down the frame after the group before it" (`add_groups`, `:555-558`). |
| O24: Does the activating gem go down before the other gems of its chord, and by how much? (This is a frontend squeeze. The user, 2026-11-28: "this is literally just describing front end squeezing. a very significant part of achieving the optimal score") | `Activation::frontend_sp_points` (`src/core/model.h:652`), set on the search's activation edge (`src/search/graph.cpp:393-397`, `src/search/engine.cpp:421`); the term is CONTEXT.md's **Frontend squeeze** | CONTEXT.md:574-576: "Hitting the activation chord's activation note first, so the chord's other notes score under Star Power." How far apart the presses go: SC-38 (one frame scores in the game's order) and SC-41 (separate frames may score in press order; not read in code), docs/clone-hero/06-scoring.md | found (the squeeze and its points); the gap between the presses is player-side (SC-41) | Own rule: `press_groups` puts the activating gem alone in group 0 on every activation (`:121-122`), and a later group goes down the next frame (`:555-558`); it never reads `frontend_sp_points`. |
| O25: Which pad is each gem on (tom, cymbal, kick)? | `lane_bit` (`src/core/model.h:77`) | "The game's lane bit is the note's pad, so this is also the one answer to whether two notes share a pad." | found | Reads it (`:332, :672-676, :776`). |
| O26: Must presses on one pad stay in chart order, each inside its own window? | `pad_press_order_failure`, `same_pad_walk`, `hit_before` (`src/core/pad_order.h:114, 105, 46`) | "The TM-50 guard on planned presses: ... returns the place of the first chord whose press is outside its own window ... or is not strictly after the press before it" | found | Reads it; throws on the first failure (`:663-709`). |
| O27: Where does each chord's hit window start and end, at the song speed? | `chord_sides_ms`, `first_judge_ms`, `last_judge_ms`, `chord_times` (`src/core/note_window.h:59, 64, 65, 81`) | "The earliest and latest song time a press of the chord at chord_ms with side side_ms may be judged at and still hit it (TM-27: equal is inside)." | found | Reads it (`:299, :824-825`, band builders `window_band`, `end_band`, `late_gem_band` in `src/core/squeeze_split.h:133-143`). |
| O28: At what speed is the chart timed? | `Song::speed_percent` (`src/core/song.h:218`) | "The one place the percent becomes the ratio." (`song.h:211`) | found | Reads it: writes `speed_percent` (`:869`); every time comes from `chord_times`. |
| O29: Where inside its band should a press be judged? | `band_middle_ms` (`src/core/squeeze_split.h:128`, body `squeeze_split.cpp:93`) and the schedule's `band_aim_ms` (`tools/replay_schedule.cpp:76`) | `band_middle_ms`: "The middle of band: where a banded press aims, the same room from each edge (the user's equal split)." `band_aim_ms`: "A chord time on the band's last point or after it ... has no aim: the press goes on the first read inside its band (the user's option 3). Any other chord time is the aim, so the aim is 0." (`replay_schedule.h:86-91`) | split | Own rule: `band_aim_ms` aims at the chord's own time, not the band's middle, for every plain, `sp_end`, `needs_no_timing` and `squeeze_*` press (`:589-660`). `band_middle_ms` is called only for the squeeze's own press (`squeeze_split.cpp:122`). |
| O30: Which gems are ghosts or accents? | `ReplayNote::dynamic` and `dynamics_bonus` (`src/core/replay.h:164, 162`) | "Ghost, accent or neither, copied from ChordNote::dynamictype." | found | Writes `dynamic` on each gem in the chord list (`replay_note_json`, `:149-156`). No press row carries it. |
| O31: How hard must a ghost or an accent be hit for the game to pay its double? | none | none | none | Does nothing. The game's rule is SC-12 and SC-13 (`docs/clone-hero/06-scoring.md`): the hit's velocity must fall on the ghost or accent side. Search: `velocity` in `src/` appears only in the chart readers (`src/parse/song.cpp`, `midi.cpp`, `midi.h`) and the display (`src/render/*`) and one comment (`src/core/song.h:147`); none gives a press a velocity. Search of `tools/replay_schedule.cpp` for `velocity|ghost|accent`: no hits. SC-12's Hydra line: "Hydra pays every accent and ghost as performed." |
| O32: How long after a press is sent does the game judge it, and so when must it be sent for a wanted judge time, and how far past a window edge does a late send still count? | none | none | none | Does nothing, on purpose: header `tools/replay_schedule.h:14-18` "when to send it so the game judges it then is the player's, from the frame step it measures". Search of `src/core`, `src/search`, `src/app`, `src/ui`: no frame model (page 05 SP-29's Hydra line: "no frame model"); `kTimingStepMs` is "one number for both sides" (TM-26's Hydra line). The only answer is the player's: `tools/ch_mcp/agent/press_schedule.ts` (its header, lines 9-14: it reads the clock at each pad read). Page 05 SP-47 names `JUDGE_FRAMES` at its line 227; that name is no longer in the file. |
| O33: When a fill's activating gem is left unpressed, how does the game treat the leftover, and which pad can take it without breaking the combo or taking another gem? | none | none | none | Own rule: the `skip_fill` press (`:711-809`): a pad no gem of an open window holds, built from `first_judge_ms`, `last_judge_ms`, `lane_bit`, `activation_note` into a `taken` set (`:775-787`), with the stops at `:761-769` and `:790-792`; "The left-out gem would sit unhit, and the next press on its pad would take it instead of its own note. So one more press goes at the fill chord's time on a pad no note in an open window has" (`:711-715`). Search: `overhit|wrong pad|wrong-pad|leftover press|let-off|letoff` (case-insensitive) in all of `src/`: no hits. Pages: FL-31 and FL-46 (grant, "Hydra: no owner"), SP-20 ("Hydra: no owner found"), TM-71 ("Hydra: no owner in `src/`"), SP-48 (a missed gem or an overhit strips a phrase's award; "Hydra: no owner"). |
| O34: How much clear room must a squeeze press keep from its limits? | `kSqueezeMarginMs` in `tools/replay_schedule.h:94` of the unmerged branch `claude/psb2-schedule` only; the user's number (`docs/agents/rulings/clone-hero.md:67-68`, under Confirmed) | "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin" and "5ms on top of whatever the squeeze already calls for." | none | On `main`: nothing. Search: `squeeze_margin` in `src/` and `tools/` of `main`: no hits. The run's build adds it plus its own passes: a `Margin` kind on each press, a `reach_from` front (the latest opening of any earlier chord's window plus the margin), `hold_front`, and a pass on each pad that drops the aim of a press out of chart order (branch `tools/replay_schedule.cpp`, "the margin" section). |
| O35: How early must the ready note be hit for an activation's own fill to appear, when the path passed over a fill before it? | The search works the own figure out at `src/search/engine.cpp:1290`: `const double e_offset = fill_e_offset(e.activation_fill_deadline_ms, p.sp_ready_ms);`. It keeps it nowhere an activation can be read from. Line 1321 stores `recorded_e_offset(p.skipped_e_offset, e_offset)`. The same drop is in the variant rebuild `Engine::own_early_fill` (`engine.cpp:2043-2049`). | `recorded_e_offset` (`engine.cpp:60-62`): "Which fill an activation's early-fill offset is measured at: the first fill the path passed over, or the activation's own fill when it passed none." `Activation::skipped_fill_e_offsets` (`src/core/model.h:708-711`): "the fill's e_offset ... as the search worked it out when it passed that fill over ... The first is e_offset." | `carry out` | Does nothing with it. It reads only the passed-over figures. |
| O36: Can a press reach its note before an earlier chord's window has opened? (TM-50) | none on `main` | The rule is on the page, not in code. TM-50 (`docs/clone-hero/03-timing.md:385`): "The walk also ends at the first chord whose window has not opened, so a chord past it is not in the array that update and no press can reach it." Page's Hydra line (`:389`) names only the same-pad checks. | `none` | The branch `claude/psb2-schedule` has `reach_from` (its `tools/replay_schedule.cpp:681-692`), which is not an owner. |
| O37: Must a chord that Hydra counts outside Star Power, whose window opens before the Star Power end, be judged after the end? | none on `main` | Nearest words, none claiming it: `after_sp_end` (`src/core/backend_value.h:30-34`): "is this chord after the SP end? A chord exactly on the end is not". `late_gem_band` (`squeeze_split.h:141`): "A squeeze-out's late gem: after its own end", which is the squeeze-out's late gem only. `end_band` (`squeeze_split.h:135`): "A press that must be judged by the Star Power end `end_ms` to be paid inside", the paid-inside side only. SP-29 (`docs/clone-hero/05-star-power.md:325`): "Hydra has no frames: it pays a note by its chart time against the one end." | `none` | Gives a chord that is after the end and not in `paid_by` its whole window with aim at its time (PS-OM1 O20). Nothing makes it judged after the end. |

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The schedule holds no band, aim or press-time rule of its own; the one frame rule it keeps is `press_groups`, moved unchanged | "The schedule becomes a writer", the pay-order paragraph | S1 | The reviewer's read of the calls, and the corpus test that every press belongs to an entry |
| A chord the engine gives no answer for stops the schedule, and is never a plain press | "It is never a plain press" | S1 | The corpus test: a stop exactly when a "no answer" entry exists, and `plain` only on a chord with nothing bounding it |
| Each entry is one owner's value, unchanged | "that owner's value, unchanged" | S1 | The corpus test that calls each owner directly |
| S1 changes no press | "It changes no press" | M0 | The file comparison on path 4 |
| Two bounding needs on one chord are not combined | "are not combined" | S1, M1 | S1's stop test; M1's count |
| The file carries the early-fill and frontend facts | E1 | E1 | The corpus test against each accessor |
| A ready note is judged before its fill's deadline when the path needs the fill | E2 | E2, LS1 | The corpus band test against `activation_fill_deadline_ms`; LS1's pass line |
| A ready note is judged at or after a passed-over fill's deadline when that fill must not appear | E2 | E2 | The corpus band test |
| A record lacking the own-fill figure or deadline stops the schedule | E2 | S1, E2 | S1's corpus stop test, which holds for the new entries; E2 adds no hand-made record |
| The file prints one Star Power end per activation | "Press timing reads `deact_tick` only" | B1 | The band test and the reviewer's read of `activation_json` |
| One owner answers where a press aims: `band_middle_ms` | "Where a banded press aims" | A1 | The Grep and the corpus aim test |
| The margin is the user's number, typed once, on the presses the user names | MG | MG | The corpus test reads the constant by name; the Grep |
| No pass moves one press to make room for another | MG | MG | The Grep for the branch's names; the reviewer's read |
| The wrong-pad press is unchanged | "moves there unchanged" | S1, M0 | The existing skip-fill tests; M0's comparison |
| Every new test runs on a real chart and asks the engine for its expected value | "The tasks" | S1, E1, E2, B1, A1, MG | The reviewer reads each new test for a hand-built chart, record or typed number |
| A test cannot pass because the corpus has no case | each "fails by name" line | S1, E1, E2 | The named failure in each test |
| The unmerged branch is never merged | "The branch is dropped" | F1 | `git branch --merged main` does not list it |
| A waiting task does not start before the task it waits for is done, so tasks that own the same file never run at once | each `Waits for:` line | E2, B1, A1, MG | Each `Waits for:` and `Owns` line; the main session's dispatch |
| The activation note goes first on every activation chord, and its entry holds `frontend_sp_points` | "The activation-note-first entry" | S1, E1 | The corpus test against `Activation::frontend_sp_points` |
| The game activates on every planned chord | LS1 | LS1 | The hit report |
| The recorded score equals Hydra's | LS2 | LS2 | `ch_compare`'s score line |
| A failed live run is not repeated | LS1 | LS1 | The cap of one run |
| Every known run risk is shown before the run | "Known causes" | LS1 | The go request holds the list |
| No step chains two never-tried calls | "The live steps" | LS1, LS2 | Each `Calls:` line |
| Two builds | "Builds" | M0, M1 | The main session's build count |
| The three plan files leave the repo, and FL-24 gets LS1's result | F1 | F1 | `git ls-files`; the block's Evidence line |
| This session's words sit in a file before they are cited | PRE0 | PRE0 | The quotes found in the card |
| The activation's own early-fill figure is carried out by the search's own line, and no existing figure changes | CO1 | CO1 | The corpus test against `Activation::e_offset` and `fill_refuses`; the reviewer's read |
| Every banded press aims at the middle of its band | "Settled" | A1 | The corpus aim test against `band_middle_ms` |
| Press timing reads `deact_tick` only | "Settled" | B1 | The Grep for `window_end_tick` |
| The margin covers squeeze presses and the ready note's early hit, and no other press | MG | MG | The corpus test, which also checks a plain press keeps its band's middle |
| The player-side section holds only O32, O36 and O37, each citing its block, and answers nothing Hydra knows | "The player-side section" | MG | The reviewer reads the section against the Owner map; for every corpus press the O36 and O37 bounds hold, asked of `first_judge_ms` and the payment's end |
| The display split gets no task here | "Known split" | F1 | The reviewer checks no file under `src/app` or `src/pathbuilder` is in any task's diff |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| C1: A chord no branch matches gets a plain press at its own time. | code | `tools/replay_schedule.cpp:660` `add_groups(i, groups, band_aim_ms(window, c.ms), window, "plain");` | checked 2026-11-28 |
| C2: The schedule reads the early-fill figure only for passed-over fills. | code | `tools/replay_schedule.cpp:104-106` `return !early_fill_needs_timing(act.skipped_fill_e_offsets.at(k));` | checked 2026-11-28; the whole file was read and holds no other read of an e_offset |
| C3: The schedule's own aim rule gives no aim to a chord on or after its band's last point. | code | `tools/replay_schedule.cpp:76-81` `if (chord_ms >= band.to_ms) return std::nullopt;` | checked 2026-11-28 |
| C4: The engine has its own answer for where a banded press aims. | code | `src/core/squeeze_split.h:128-130` `double band_middle_ms(const Band& band);` | checked 2026-11-28 |
| C5: `end_band` exists and takes the end as a time. | code | `src/core/squeeze_split.h:135-139` `Band end_band(double chord_ms, double side_ms, double end_ms);` | checked 2026-11-28 |
| C6: `deact_tick` is the last stored step's end. | code | `src/core/model.cpp:723-726` `return sp_end_steps.back().end_tick;` | checked 2026-11-28 |
| C7: `window_end_tick` returns the squeezed-out chord when it is not after the deactivation node. | code | `src/core/model.cpp:728-732` `if (d && sqout_tick && !core::after_sp_end(*sqout_tick, *d)) return sqout_tick;` | checked 2026-11-28 |
| C8: The early-fill figure is the deadline minus the ready time. | code | `src/core/model.h:368` `inline double fill_e_offset(double deadline_ms, double ready_ms) { return deadline_ms - ready_ms; }` | checked 2026-11-28 |
| C9: Whether an early fill needs timing is one engine function of that figure. | code | `src/core/model.h:401-403` `return timing_needs_hitting(early_fill_difficulty(e_offset));` | checked 2026-11-28 |
| C10: A figure of exactly 0 still needs hitting. | code | `src/core/model.h:384` `inline bool timing_needs_hitting(double difficulty_ms) { return difficulty_ms >= 0.0; }` | checked 2026-11-28 |
| C11: The record keeps one figure per passed-over fill. | code | `src/core/model.h:712` `std::vector<double> skipped_fill_e_offsets;` | checked 2026-11-28 |
| C12: The search works a fill's figure out when it tries to activate on it. | code | `src/search/engine.cpp:1290` `const double e_offset = fill_e_offset(e.activation_fill_deadline_ms, p.sp_ready_ms);` | checked 2026-11-28 |
| C13: The engine's early-fill row exists only on an E-critical activation. | code | `src/core/note_window.cpp:215-218` `if (!act.is_e_critical()) return std::nullopt;` | checked 2026-11-28 |
| C14: That row's safe sum is the ready note's side less the figure. | code | `src/core/note_window.cpp:205-213` `out.safe_ms = early_fill_safe_ms(*ready, *act.e_difficulty(/*verbose=*/true));` | checked 2026-11-28 |
| C15: The player already sends a press on the first read at or past its aim and inside its band, so a banded early press needs no player change. | code | `tools/ch_mcp/agent/press_schedule.ts:152` `return e.at_ms === null ? e.band.from_ms : Math.max(e.at_ms, e.band.from_ms);` | checked 2026-11-28 |
| C16: The schedule bands a paid chord by an end only under a test of its own. | code | `tools/replay_schedule.cpp:499` `if (!(last > end)) continue;` | checked 2026-11-28 |
| C17: The pad-order guard takes the planned presses of one pad. | code | `src/core/pad_order.h:114` `std::optional<int> pad_press_order_failure(const ChordTimes& chords, std::vector<PlacedHit> presses);` | checked 2026-11-28 |
| C18: A band has a strict flag for its front only. | code | `src/core/squeeze_split.h:122-126` `bool from_strict = false;` | checked 2026-11-28 |
| C19: Every stop in the schedule throws, so no file is written. | code | `tools/replay_schedule.cpp:269` `auto stop = [](const std::string& line) { throw std::runtime_error(line); };` | checked 2026-11-28 |
| C20: The unmerged branch adds the margin constant, 5.0, to the schedule's header. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\psb2-schedule\tools\replay_schedule.h:94` `inline constexpr double kSqueezeMarginMs = 5.0;` | checked 2026-11-28 |
| C21: The schedule's corpus tests already walk every stored path of every corpus chart. | code | `tests/test_schedule_from_engine.cpp:73` `for (const std::string& path : corpus::chart_paths()) {` | checked 2026-11-28 |
| C22: The schedule keeps the two ends in two sets. | code | `tools/replay_schedule.cpp:293-294` `if (const std::optional<int64_t> d = act.deact_tick()) final_ends.insert(*d);` | checked 2026-11-28 |
| C23: The deadline owner takes a fill's end tick and length. | code | `src/search/graph.h:106-109` `double activation_fill_deadline_ms(const SongTiming& timing,` | checked 2026-11-28 |
| C24: The record holds the frontend squeeze's points. | code | `src/core/model.h:652` `int frontend_sp_points = 0;` | checked 2026-11-28 |
| C25: The activation's file entry holds no early-fill figure of its own today. | code | `tools/replay_schedule.cpp:237-252` `{"sp_ready_ms", ms_of(*ready)},` | checked 2026-11-28 |
| D1: The game clears a fill when Star Power becomes ready with the fill's start at or before the current tick plus four beats. | data | `FL-19` | checked 2026-11-28 |
| D2: A fill that starts exactly on that sum is cleared. | data | `FL-23` | checked 2026-11-28 |
| D3: Hitting the ready note early moves the game's ready moment earlier by the same amount. | unchecked | `docs/clone-hero/04-fills.md`, block FL-24, labelled "Hydra assumes it, never checked" | LS1; blocks nothing |
| D4: The timing page has a block, proven in the game's code, headed "A press inside two unhit same-pad notes' windows goes to the earlier note". | data | `TM-50` | checked 2026-11-28 |
| D5: The game stamps a press a frame after the clock the player read. | data | `SP-47` | checked 2026-11-28 |
| R1: In LS2's schedule, the ready note of each of the seven activations has one `plain` press with aim 0.0 over its whole window, and none of the seven passed over a fill. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\schedule.json` | checked 2026-11-28, by script |
| R2: That schedule holds 306 activations, 12 with two different ends, and a `squeeze_margin_ms` of 5.0. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\schedule.json` | checked 2026-11-28, by script |
| G1: The user allowed one number, a 5 ms margin. | ruling | `docs/agents/rulings/clone-hero.md:67` `for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin` | checked 2026-11-28 |
| G2: The margin goes on top of what the squeeze calls for. | ruling | `docs/agents/rulings/clone-hero.md:68` `that means 5ms on top of whatever the squeeze already calls for` | checked 2026-11-28 |
| G3: A skipped fill is handled by a wrong note. | ruling | `docs/agents/rulings/clone-hero.md:65` `intentionally play the wrong note when you want to skip a fill` | checked 2026-11-28 |
| G4: Star Power has one end. | ruling | `docs/agents/rulings/code-and-engine.md:12` `there should never be two different answers for where star power ends. ever.` | checked 2026-11-28 |
| G5: A press need not sit right on an edge. | ruling | `docs/agents/rulings/clone-hero.md:66` `you can just... aim for a bigger window? you dont have to cut it so close` | checked 2026-11-28 |
| U1: In LS2 the game did not activate on the seven chords. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\hit_report.txt`, searched for the seven chord numbers only; the brief reports the loss | PRE1 |
| U2: On those seven, Star Power becomes ready 2.2 to 6.0 ms after the fill's deadline. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\dump.json`, whose activations hold no own-fill figure; the brief reports the range | M0 |
| U3: The user said the six lines quoted under "typed in this session". | unchecked | `docs/sessions/index.md`, searched for this session's id with no match; the brief quotes them | PRE0 |
| U4: Activation 5's two ends are chords 1343 and 1342, 1.54 ms apart, as the "Known split" note gives them. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\schedule.json`, where I counted the 12 but did not print these rows; the scout's map reports them | PRE1 |
| U5: The corpus holds an activation with no skips that needs an early hit. | unchecked | `tests/test_schedule_from_engine.cpp`, which walks the corpus but tests no such case | E1 |
| U6: LS2 made the calls `ch_start`, `ch_run_chart`, `ch_wait_stats` and `ch_stop` on this chart with a human player. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\launch-20261128-110742.jsonl`, seen in the folder listing and not opened | PRE1 |
| U7: Some corpus path stops the schedule today. | unchecked | `tests/test_schedule_from_engine.cpp`, whose case at line 1015 names such a stop but was not read | S1 |
| U8: A test can ask `activation_fill_deadline_ms` for one activation's fill from a `Song`. | unchecked | `src/search/graph.h`, where only the signature was read, not how the search finds the fill's end and length | E2 |
| G6: The user said a squeeze's timing can be split equally. | unchecked | `docs/sessions/2026-11-08-31e4f22f.md`, which the scout reports at line 31 and this planner did not open | PRE0 |
| U9: The user's answers A and B of 2026-11-28, the session f741bc1a quote, and the "how many times" answer are as the main session's message gives them. | unchecked | `docs/sessions/index.md`, which holds no card for this session yet | PRE0 |
| C26: `band_aim_ms`, the "no aim" rule, lives in the schedule tool, not the engine. | code | `tools/replay_schedule.cpp:76` `std::optional<double> band_aim_ms(const Band& band, double chord_ms) {` | checked 2026-11-28 |
| D6: The Star Power page has a block, proven in the game's code, headed "A queued end turns Star Power off before the frame's hits". | data | `SP-29` | checked 2026-11-28 |
| U10: The press-plan reader in `ch_host` reads `ends_sp` from every chord row. | code | `tools/ch_host/play_message.cpp:242` `for (const char* key : {"ms", "declined", "tick", "ends_sp"}) (void)row[key];` (the old reader, `tools/ch_probe/experiments/play_chart.py:355`, is removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`) | checked 2026-11-29 |
| U12: The search holds the deadline of each fill it passes over when it records that fill's figure. | unchecked | `src/search/engine.cpp:1290`, which holds the own fill's deadline only; a passed-over figure comes from `p.skipped_e_offset` | CO1 |
| U13: Nothing besides the schedule's own files reads `window_end_tick` or `window_end_ms`. | unchecked | `tools/ch_host/play_message.cpp:242`, which reads `ends_sp` and no window-end key; `tools/replay_ch_compare.cpp`, `src/app/preview_view.cpp` and `src/pathbuilder/pb_text.cpp` also name `window_end_tick` or `window_end_ms` and are not yet read for this row (the old reader `tools/ch_probe/experiments/play_chart.py` is removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`) | B1 |
| U11: Keeping the own-fill figure on the activation changes no stored layout or stamp. | unchecked | `src/store/stored_versions.h`, not opened | CO1 |
