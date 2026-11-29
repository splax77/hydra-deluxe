# Plan: the press schedule presses early fills early, and the squeeze margin becomes a setting

Task PSB2-PLAN, session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8, written 2026-11-29 on branch `claude/psb-new-plan` (cut from main at 74ac6ce6f).

## The short version

The press schedule is the file `hydra_replay schedule` writes for the auto-player. Today it never presses a note early so that an activation's fill appears, and it has no safety margin at all. This plan adds both.

1. **Early fills.** When an activation's own fill only appears if Star Power became ready early, every gem of the chord that makes Star Power ready is aimed early enough, by the engine's own figure for that fill.
2. **The margin as a setting.** A new flag, `hydra_replay schedule --margin N`, 5 ms when not given. Each squeeze press aims that far past each real limit it depends on, and the early-fill press aims that far before the fill's deadline. The file records the margin it was made with.

Nothing a Hydra screen shows changes, and no search result changes. The margin lives only in `tools/`.

The work is four code tasks (two start together, two follow), one build on the join, and three live steps on the probe chart Trippin SP Spike. The plan asks the user nothing.

## What the user asked for

Session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8, 2026-11-29. The user typed:

> does the press schedule generator account for early fills? that was a pretty important feature it was lacking before

and then:

> the margin should be a setting that can be changed, not a fixed number. make it 5ms by default. write the plan with that and early fills

The main session then asked two questions in one box. The user's answers, read from the session's transcript:

- "Should the margin be a press-schedule setting only: a hydra_replay flag, 5 ms by default, applied when the schedule aims the auto-player's presses, so no Hydra screen changes?" The user chose "Schedule only (Recommended)". That option read: "A hydra_replay flag, default 5 ms. Squeeze presses aim 5 ms inside their real limit. Hydra's window, path screen and search stay as they are."
- "Should the same margin setting also apply to the note that makes Star Power ready, when it must be hit early for the activation fill to appear?" The user chose "Yes, same margin (Recommended)". That option read: "The ready chord's presses aim the margin earlier than the engine's early-fill deadline, the same way squeeze presses get it."

The margin itself is the user's filed ruling of 2026-11-28 (session f9168c5d), `docs/agents/rulings/clone-hero.md` lines 67 and 68: "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin" and "i asked for a safety margin of 5ms. that means 5ms on top of whatever the squeeze already calls for. i don't know why you chose to interpret it as aim for a fixed 5ms on everything. that doesnt even make sense."

The scope is exactly these two needs, in the press schedule and its readers. The older plan `docs/plans/2026-11-28-press-schedule-from-hydra.md` is not this plan; none of its other rows are built here.

## What the code does today

**The schedule presses no note early for a fill.** Its own comment says so: "The schedule times no early hit" (row C1). The chord that makes Star Power ready goes through the plain branch, which aims it at its chart time inside its whole window (row C2). So a fill that needs an early hit does not appear in a run, and the path's activation on it is lost.

**The engine knows how early, but drops the number in one case.** When the search activates on a fill, it works out that fill's early-fill figure: the fill's deadline minus the time Star Power became ready (rows C4, C9). A figure at or below zero means the note must be hit that many ms early (row C8). The engine then stores the figure of the *first fill the path passed over* instead, whenever it passed one (rows C3, C5). So for an activation that passed over fills, `Activation::e_offset` is not its own fill's figure, and no field holds the own figure. The second place that builds an activation, the tied-variant rebuild, does the same (row C6).

**Main has no margin.** The only code that places a margin is on the unmerged branch `claude/psb2-schedule` (row C23). There it is a fixed constant, `kSqueezeMarginMs = 5.0`. The user now wants a setting.

**The player needs no new rule.** The host reads each press's aim, band and rule name from the file as written. It treats one rule name specially, `skip_fill`, and passes every other through (row C12). A press with an aim before its chord's time is already normal: every squeeze anchor has one. The kit agent presses a gem on the first pad read inside its band at or past its aim (row C24).

## The design

### Early fills

**Which activations.** An activation needs an early hit when the engine's own rule says so about its own fill's figure: `early_fill_needs_timing` (owner row O3) asked of the new carried-out figure (owner row O4, task T1). The schedule does not work the figure out again. Carrying a value out of the engine rather than recomputing it is agent rule 15 (`CLAUDE.md` line 81: "each value it shows is an engine value, carried out if the engine does not expose it yet").

**Which chord.** The chord on `Activation::sp_ready_tick()` (owner row O6). The schedule already reads that tick and maps ticks to chords.

**Which gems.** Every gem of that chord. The game credits a phrase only once every gem of its last chord is hit, and the credit lands on the gem hit last (row D1). Any gem can be the one hit last, so all of them share the early aim. The chord's existing press groups (`press_groups`) are kept, and every group gets the same aim and band, as `add_groups` already does for every chord.

**Where the press goes.** The figure is how many ms before the fill's deadline Star Power became ready, and it is zero or negative here. So the deadline sits at the chord's time plus the figure. The press's band runs from its window's front edge to that deadline. Its aim is the margin before the deadline: the figure minus the margin, off the chord's time. That is what the user was shown and chose (question 2's option text above). The press's rule name in the file is `early_fill`.

**An activation whose fill appears anyway is left alone.** When the figure is above zero, `early_fill_needs_timing` says no early hit is needed, and the ready chord is pressed as it is today.

**Cases with no engine owner stop the schedule.** The schedule's standing rule is that a case no engine owner answers throws, names the chord, and writes no file (`tools/replay_schedule.h` lines 9 to 11; row C21). This plan adds four stops under that rule and invents no way around them:

1. The ready tick has no chord on it (the bar arrived at the previous Star Power end, owner row O6's words). No press can be moved.
2. The ready chord is also a squeeze anchor, a squeeze chord, an end-judged chord or a skipped fill. The loop picks one branch per chord and already stops with "no rule times both" when two meet (row C21).
3. A fill the path passed over, whose gem is not left out because it needs an early hit to appear, has its own deadline inside the ready press's band. An early ready hit could then make that fill appear too, and the path counts on it not appearing. The deadline of passed fill k is the ready chord's time plus `skipped_fill_e_offsets[k]`.
4. The press cannot be the margin clear of both its limits: the deadline behind it and the point it can first reach its note in front. This is the branch's `MarginStop` (below), unchanged.

### The margin

**What it is.** One number of milliseconds, passed to `schedule_json` as an argument. `tools/replay_schedule.h` holds its default by name, `kDefaultMarginMs = 5.0`, with the user's ruling beside it. `schedule_json` takes the margin as a required argument with no default argument, so no caller gets a margin it did not name.

**The flag.** `hydra_replay schedule --margin N`. It follows `--efill` (row C15): a whole number of ms. Text that is not a whole number is refused. A number below 0 is refused, the way `--speed` refuses 0 and below, because a negative margin is not a margin. There is no top edge: the margin is not a field of `Settings`, so `Settings::clamp` has no range for it, and a margin too big for a press already ends in stop 4. The flag is read by `schedule` only and its usage line and help text say so.

**Where it is applied.** In `schedule_json`'s aim step only (owner row O8). It never enters `split_at_lead`, `squeeze_judge_times`, the bands or the safe sum. Those feed `WindowEnds::is_short()`, which the path screen and the search read (row C19), and the user ruled those stay as they are ("Schedule only").

**Which of the squeeze's two limit owners it goes past (owner row O9, a split).** The margin goes past the limits of the press's band: the end from `end_band` or `late_gem_band`, the window's edges from `first_judge_ms` and `last_judge_ms`, and the opening of every earlier chord's window. It is never added to the safe sum (`squeeze_safe_ms`), which answers a different question, whether the squeeze fits. So the two owners keep their own questions and nothing is merged.

**The placement is the branch's, reused.** Commit d66995d2d on `claude/psb2-schedule` holds the placement the user's ruling of 2026-11-28 led to (row C23). T2 takes these pieces from it, read with `git show`, never by checking the branch out or merging it:

- the `Margin` mark on each press (`None`, `ByEnd`, `LateGem`) and its use in `add_groups`;
- `reach_from`, the latest of a chord's own front edge and every earlier chord's window opening;
- the three placements: a late gem aims the margin after its earliest point, an end-judged press with an aim moves to the margin before its end when it is closer than that, and an end-judged press with no aim keeps no aim and has its band front held at the margin after `reach_from` (`hold_front`);
- `MarginStop`, the stop thrown when a press cannot be the margin clear of both limits;
- the one-pad pass, where the press that does not carry the margin gives up its aim so chart order on a pad holds;
- its tests in `tests/schedule_charts.h`, `tests/test_replay_schedule.cpp` and `tests/test_schedule_from_engine.cpp` (commits 9f13804c9 to b16a6a615).

One thing changes: every read of the fixed `kSqueezeMarginMs` becomes the margin argument, and the constant is not brought over. The tests read the margin from the schedule they made, never a typed 5.

**The early-fill press under the margin.** It is a press that must be judged by a point behind it, the deadline. So it carries the branch's `ByEnd` mark in the one-pad pass. Its aim is always set (the margin before the deadline), unlike an end-judged press whose chart time is past its end.

### The file

- Top level: `"margin_ms"`, the margin the schedule applied, beside `"speed_percent"` and `"safe_paths"`, the two settings the file already records (row C17).
- Each activation: `"early_fill"`, an object with `"e_offset_ms"` (the carried-out own figure), `"needs_early_hit"` (`early_fill_needs_timing` of it) and `"ready_chord"` (the chord on the ready tick, or null).
- Each press of a ready chord that needs the early hit: `"rule": "early_fill"`, its aim and its band.

### The readers

The host's `press_plan` requires three keys of each activation and reads the rule as text (rows C12, C13), so the new keys and the new rule name pass through with no code change. T4 proves that with a test and changes one reader: the ready line of `hydra_replay ch-sp-compare` (row C14) also prints the planned judge time of the early-fill press when the activation has one, read from the file, so the live check can be read off its report. The dry run names any read outside a band already and needs no change. `docs/agents/clone-hero-mcp.md` line 65 says the schedule times no early hit (row C25); T4 rewrites that sentence.

## Builds

One build. The main session builds once, on the join, after every branch is reviewed (`CLAUDE.md` line 80, agent rule 14: "It builds once, after review"). No task changes a file under `src/ui/`, so no real-app check is called for (`C:\Users\Patrick\.claude\gates\review_rules.py` line 31 says which paths are UI code). T1 changes `src/core/model.h` and `src/search/engine.cpp`, so the one build compiles every target.

## The tasks

T1 and T2 start together; they share no file. T3 and T4 start together from the tip that joins T1 and T2. Each task goes on its own branch in its own worktree and gets one review. Agents never build or run a test that needs a build (agent rules 1 and 14); the reviewer reads each new test and says what would make it fail.

### T1: the engine carries out the activation's own early-fill figure

Uses owner rows O4, O5 and premises C3 to C7, C10, C11.

Owned files: `src/core/model.h`, `src/search/engine.cpp`, `tests/test_fills_and_skips.cpp`.

Add one field to `Activation`, `own_fill_e_offset`, beside `skipped_fill_e_offsets`: the early-fill figure at the fill this activation activates on. It is filled by the same two engine lines that work the figure out today and nowhere else. In `branch_activate` the local `e_offset` (line 1290) is passed into `new_act` beside the recorded one. In `own_early_fill` the local `own` (line 2047) is written when it has a value; when it has none the leader's stays, exactly as the function already does for `e_offset`. The value rides `Act`, then `OutAct` in `emit_act`, then `build_activation`, the same route `e_offset` takes. `recorded_e_offset` and `Activation::e_offset` do not change, so every screen and every limit check reads what it read before. The field is stamped at copy-out and not stored, like `skipped_fill_e_offsets` (row C11), so no stored version changes.

Acceptance criteria:

- New test in `tests/test_fills_and_skips.cpp`, beside the existing passed-fill figure test and over the same paths (every corpus path, all-0 paths and tied variants, at both settings that test uses). For every activation: `own_fill_e_offset` equals `fill_e_offset` of the activation fill's deadline from the rule's owner (the file's `corpus_fill_deadline_ms`, which calls `activation_fill_deadline_ms`) and the time of the activation's own `sp_ready_tick()`. With no fill passed over it equals `e_offset`. It is never refused: `fill_refuses(own_fill_e_offset, e_window_ms)` is false. The test requires that at least one activation it walked passed over a fill, so the interesting case is not empty.
- What makes it fail: storing the recorded figure in the new field (wrong on every activation that passed a fill); filling it from the leader's ready time in a tied variant (D38); leaving it unset in either writer.
- The existing tests in that file pass unchanged, which shows `e_offset` and `skipped_fill_e_offsets` did not move.

### T2: the margin, as a setting, in the schedule

Uses owner rows O8, O9, O13, O14 and premises C15 to C23.

Owned files: `tools/replay_schedule.h`, `tools/replay_schedule.cpp`, `tools/replay.cpp`, `tests/schedule_charts.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`.

Bring over the branch's placement as "The margin" above lists it, with the margin as an argument of `schedule_json` and `schedule_for_windows`. Add `kDefaultMarginMs` with the ruling's words. Add `--margin` to `tools/replay.cpp`: the `Args` field, the parse line beside `--efill`, the usage line under `schedule` and a help paragraph. The flag's text becomes a number in one new function in `tools/replay_schedule.h`, `margin_from_flag`, beside the command's other refusals (`path_flag_refusal`), so a test can call it. No flag gives `kDefaultMarginMs`. A whole number of 0 or more, read with `app::parse_whole_number` (the reader `--cap` uses), gives that number. Anything else throws a line naming the flag. `cmd_schedule` passes its answer on. `schedule_json` writes `"margin_ms"`. Main's `replay_schedule.cpp` has moved a little since the branch's merge base (97fe5c326), so the executor fits the pieces into main's file by hand and says in its hand-back which lines it took.

Existing tests that change: every caller of `schedule_json` and `schedule_for_windows` in the two schedule test files now names a margin (35 lines in those two files hold one of the two names, row C26; the executor recounts). Tests that today require an end-judged or late-gem press to aim at its chart time or on its end are replaced by the branch's margin versions.

Acceptance criteria:

- The branch's margin tests, brought over and passing with the margin read from each schedule's `"margin_ms"`: late gems and end-judged presses keep the margin past each limit (the shared `margin_past_limits` helper in `tests/schedule_charts.h`); plain, anchor and needs-no-timing presses keep their band and aim; the two `MarginStop` cases on written charts; the two one-pad cases on written charts. What makes them fail: a margin trimmed off an edge the squeeze does not depend on, a press closer than the margin to a limit, a second fixed 5 anywhere.
- New test: the same corpus charts scheduled at two margins, the default and a larger one named in the test. Every press that carries the margin sits at least that schedule's own margin from each of its limits, and `"margin_ms"` in each file is the margin that was passed. What makes it fail: a constant still used in place of the argument, or a file that records a different number than it applied.
- New test: at margin 0, every late-gem and end-judged press has the aim and band `end_band`, `late_gem_band` and `band_aim_ms` give on their own. What makes it fail: a margin applied when the setting is 0.
- New test in `tests/test_replay_schedule.cpp`, calling `margin_from_flag`: no flag gives `kDefaultMarginMs`, read by name; a whole number gives that number; a negative number and text that is not a number each throw a line that names `--margin`. What makes it fail: a default typed as a second number, or a bad value passed through.
- Reviewer's check, not a test: no file under `src/` changes in this task, and nothing under `src/` includes `tools/replay_schedule.h` (row C20).

### T3: the ready chord's presses aim early for the activation's fill

Waits for T1 and T2 on one tip. Uses owner rows O3, O4, O6, O8, O10 and premises C1, C2, C8, C21, D1, D2.

Owned files: `tools/replay_schedule.h`, `tools/replay_schedule.cpp`, `tests/schedule_charts.h`, `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`.

In `activation_json`, write `"early_fill"` from `Activation::own_fill_e_offset`, `early_fill_needs_timing` and the chord on `sp_ready_tick()`. In `schedule_json`, before the press loop, collect each activation that needs the early hit with its ready chord, and apply stops 1 and 3. In the press loop, a ready chord that would take the plain branch takes the early-fill branch instead: band from `first_judge_ms` of the chord to the chord's time plus the figure, aim the figure minus the margin, rule `early_fill`, mark `ByEnd`, groups from `press_groups` as the plain branch makes them. A ready chord that reaches any other branch is stop 2. The margin pass then applies stop 4 with `reach_from`, as it does for every `ByEnd` press. Rewrite the comment above `fill_gem_left_out` and the header's file description, which both say the schedule times no early hit.

Acceptance criteria:

- New test on a written chart, run through the real search and `schedule_for_windows`: a phrase whose last chord sits on the fill's deadline, the shape of Trippin SP Spike's fill at tick 34944 (row D3), and the path that activates on that fill. Every gem of the ready chord is in a press with rule `early_fill`. Each such press's band ends on the fill's deadline, read from `activation_fill_deadline_ms`, and its judge target is the file's `"margin_ms"` before that point. What makes it fail: any gem of the chord left on a plain press; a band that ends on the chord's time; an aim on the deadline itself.
- New test on a written chart where the path passes over one fill and activates on a later fill that needs the early hit: the press's band ends on the later fill's deadline, not the passed fill's. What makes it fail: reading `Activation::e_offset`, which holds the passed fill's figure.
- New corpus test: for every activation of every corpus path whose schedule builds, the activation's `"early_fill"."needs_early_hit"` is `early_fill_needs_timing(own_fill_e_offset)`, and its ready chord has `early_fill` presses exactly when that is true. An activation whose fill appears anyway keeps a plain ready chord with the aim and band it has on main. What makes it fail: an early aim on a fill that needs none, or a missed one.
- Four new tests, one per stop, each on a written chart, each requiring the thrown line to name the chord: no chord on the ready tick; a ready chord that is also an end-judged chord; a passed-over fill whose deadline lies inside the ready press's band; a ready chord whose deadline is closer than twice the margin to the point it can first reach its note (a `MarginStop`, told by its type). What makes each fail: a file written instead of a stop.
- The pad-order guard (`pad_press_order_failure`) runs over every schedule these tests make and finds nothing, which the existing guard test pattern already checks.

### T4: the readers and the pages

Waits for T1 and T2 on one tip; runs beside T3. It uses the file shape under "The file" above. Uses owner row O16 and premises C12, C13, C14, C24, C25.

Owned files: `tools/replay_ch_compare.cpp`, `tests/test_ch_compare.cpp`, `tools/ch_host/tests/test_play_message.cpp`, `docs/agents/clone-hero-mcp.md`, `docs/development.md`.

In `ch-sp-compare`'s ready lines, when the activation's `"early_fill"."needs_early_hit"` is true, add the planned judge time of the ready chord's first `early_fill` press, read from the file's press row (the chord's `ms` plus the press's `aim_ms`). The tool works nothing out: both numbers are the file's. A schedule made before this plan has no `"early_fill"` key; the line then says the file records none, and no default is printed. In `docs/agents/clone-hero-mcp.md`, replace the sentence that the schedule times no early hit with what it does now, add `--margin` and `"margin_ms"`, and name `tools/replay_schedule.h` as the owner without copying the rule. Update the schedule file's description in `docs/development.md`, "Developer tools", the same way.

Acceptance criteria:

- New test in `tools/ch_host/tests/test_play_message.cpp`: `press_plan` over a schedule file that holds an `early_fill` press (a file saved from T3's written chart, real output, not a hand-built one) gives that press an entry whose `at_ms` is its chord's time plus its aim and whose band is the file's. What makes it fail: a host that drops or re-times a rule it does not know.
- New test in `tests/test_ch_compare.cpp`: the ready line of an activation with an early fill holds the judge time of that activation's `early_fill` press from the same file; the line of one without holds none. What makes it fail: a time worked out in the tool instead of read.
- Reviewer's check: every label and number the two pages state matches the code (flag name, key names, default read as `kDefaultMarginMs`).

### M1: join, review, one build, tests, make the schedule

The main session's own step. Waits for T1 to T4, each signed by its reviewer.

1. Merge the four branches into one join branch and build it once through `hydra_build_pass`.
2. Run the merge's test list from `hydra_precheck.exe --tests` on the join. A failure goes to a fresh executor on the join (agent rule 14).
3. Make the files for the live steps from `C:\Clone Hero\songs\Hydra Probe\Trippin SP Spike\notes.chart`: `hydra_replay dump`, then find the path whose activation sits at tick 34944 and note its index, then `hydra_replay score` and `hydra_replay schedule` on that index with no `--margin` (so the default applies), then `ch_host dry-run` on the schedule with an even step. This settles premises U2 and U4. Pass: the schedule is written, its `"margin_ms"` is the default, the activation at tick 34944 has `"needs_early_hit": true`, its ready chord's presses have rule `early_fill`, and the dry run names no gem read outside its band. If the schedule stops, the stop's line is the report and the live steps do not start.
4. Open the stats copy and the `rewired.reg.after-run` file in the psb2-ls2 run folder. This settles premise U3, which the `seen` marks of `ch_wait_stats` and `ch_stop` below rest on.
5. After the join merges to main: delete the local branch `claude/psb2-schedule`. Its placement code and tests are on main by then, and its fixed constant is what the user replaced. Remove this plan file in the merge that finishes the live steps (`CLAUDE.md`, "A finished plan or handoff leaves the repo in the same merge that finishes its work").

## Known causes of a miss or a wrong result on the live run

The main session shows this list in each go request, before the run.

1. **The early hit may not make the fill appear at all.** Hydra's early-fill window is its own model of an early hit moving the game's ready moment; the page labels it "Hydra assumes it, never checked" (premise U1). On this chart the game did not offer this fill in three bot runs with on-time hits (row D3). LS2 is the first run that hits the ready note early on purpose. If the fill still does not appear, the game activates on the next fill at tick 38016 instead, as it did then.
2. **The deadline is a tick compare, and equal is too late.** The game clears a fill whose start is at or before the clock tick plus four beats (row D2). The press is aimed the margin before the deadline's time. How many ticks that margin spans at this point of the chart was not read; M1 reads the tempo there and the go request says it (premise U5).
3. **A press goes down at or after its aim, never before.** The kit agent presses on the first pad read at or past the aim (row C24). A long frame carries the press later. The margin is the only room. Past runs logged clock leaps of over 5 ms, the largest 61.84 ms, after some agent messages (`docs/agents/clone-hero-mcp.md` line 68).
4. **Which frame judges the press is described two ways.** IN-114 says a pad answered in the pad read is judged in the same engine update at that clock (row D4). SP-47 measured the game stamping an activation one frame, about 3 ms, after the clock the player read (row D5). If the ready hit is credited a frame late, 3 of the 5 ms are gone.
5. **A chord of several gems is credited on the gem hit last** (row D1). If the ready chord has more than one press group, the later group goes down a pad read after the first, and the credit waits for it.
6. **A missed gem earlier in the phrase strips the phrase's award** (SP-48 on `docs/clone-hero/05-star-power.md`), so the ready chord then credits nothing and Star Power is not ready at all.
7. **The first press may come too early in the song.** At the release of a held song the clock leaps about a second (`docs/agents/clone-hero-mcp.md` line 57); a press whose aim the leap passed goes down on the release read.
8. **Accents and ghosts.** The schedule gives no hit velocity; a chart with dynamics scores differently from Hydra's total. This affects the score, not the fill.
9. **Not covered by this plan:** a fill whose figure is above zero but smaller than one frame step still needs the ready note hit no later than its chart time, and a plain press can land one read late. See "Out of scope".

## The live steps

No step is timed from chat. The game holds the song, the agent gets the whole schedule, and every press goes on the game's own clock (`docs/agents/clone-hero-mcp.md`, "The shape of a live run"). A step holds at most one call never tried on its target (`docs/agents/premise-map.md`, "The call list of a live step"). Each step runs once; a failed run is not repeated, and its report leads with the misses and each one's traced cause.

### LS1: start Trippin SP Spike held, with a human player, and stop

Waits for: M1. Uses premises U3, U4.

Calls: `ch_start` (never tried), `ch_stop` (seen: psb2-ls2 run 1)

`ch_start` gets the folder `C:\Clone Hero\songs\Hydra Probe\Trippin SP Spike`, `human=True` and the player M1 named. It is never tried because no kit run has started this chart. Pass: `ch_start` returns with the agent patched and `ch_status` shows the hold as held; `ch_stop` prints every check "ok" and the registry line "restored" or "unchanged". Cap: one run. On a fail, report `ch_start`'s refusal line and stop; LS2 does not start.

### LS2: play the schedule with the early-fill press

Waits for: M1, and LS1's run folder. Uses premises U1, U2, U3, U4.

Calls: `ch_start` (seen: LS1's passing run), `ch_run_chart` (never tried), `ch_wait_stats` (seen: psb2-ls2 run 1), `ch_stop` (seen: psb2-ls2 run 1)

`ch_run_chart` gets the song folder, M1's `score.json` and `schedule.json`, the path index M1 noted, `kit_player="System"` and `hit_trace=True`. It is never tried because no schedule with an `early_fill` press or a margin has been played. Pass: the hit trace's activation rows hold an activation on the chord at tick 34944, and the press log's `judged_ms` for every gem of the ready chord is inside that press's band. Fail: the game activates on another chord, or any ready-chord gem is judged outside its band or missed. Cap: one run. The report gives, for the ready chord, each gem's aim, its `judged_ms` and the deadline, and the first Star Power watch row at half.

### LS3: compare the run with the schedule

Waits for: LS2's run folder.

Calls: `ch_sp_compare` (never tried)

It gets LS2's watch CSV, M1's score and schedule files, the chart's Resolution and LS2's press log. It is never tried because the ready line's new part is T4's. Pass: its activation lines put every game activation on the path's chord, and the ready line for the activation at tick 34944 shows the game ready before that fill's deadline. Cap: one call. Nobody adjusts either side. Whatever LS2 and LS3 show about the game's ready moment goes on FL-24 and FL-25 in `docs/clone-hero/04-fills.md` in the same commit as the run's write-up.

## Questions

None. The user's two answers settle the margin's scope and its use on the ready note. Every other choice here is an engine owner's answer or a stop.

## Out of scope

For the user to approve as left out:

- A fill whose figure is above zero by less than a frame. The engine says it needs no early hit, so the schedule leaves the ready chord plain. A plain press can land one pad read after its chart time. Giving such a fill a margin would be a new rule; the user's answer covers the note "when it must be hit early".
- An Analysis settings row for the margin, and any change to the path screen's safe or short tag, its "cannot be hit" note or the Safe paths search. The user chose "Schedule only".
- A margin on a plain press, an anchor or a squeeze that needs no timing. The ruling puts it "on top of whatever the squeeze already calls for".
- The older plan's other rows: one Star Power end, the aim owner, the hit needs list. The brief rules them out.
- Timing an early hit for a fill the path *passed over*. Today such a fill is pressed in full and does not appear; that stays.
- The other parts of `docs/plans/2026-11-28-press-schedule-skip-and-margin.md` (its wrong-pad press and hit trace). This plan finishes that plan's Part B only; whether that plan file leaves the repo is the main session's call when it checks its other parts.

## How the plan settles the owner map's stops

The map below is the scout's, copied unchanged. It ends with four items it could not answer. The main session settled each before this plan was written:

- O4, `carry out`: task T1 carries the value out, filled by the two engine lines the row names.
- O7, `none`: SP-35 answers it (row D1). The phrase is credited only once every gem of its last chord is hit, so every gem of the ready chord shares the early aim.
- O15, open: the user answered it today, "Yes, same margin (Recommended)".
- O9, `split`: the margin goes past the band limits and never into the safe sum, so each owner keeps its own question ("The margin" above).
- O14 also left the branch's reuse open. T2 reuses its placement and M1 deletes the branch.

## Owner map

Task PSB-OWNER-MAP, session 8a0e7d9b. Read on branch `claude/ch1-join` (main's code at 3e998fa82). Searched: src/core, src/search, src/app, src/ui, src/store, tools (replay*, ch_host, ch_mcp/agent), tests.

The user's words: "does the press schedule generator account for early fills? that was a pretty important feature it was lacking before"; "the margin should be a setting that can be changed, not a fixed number. make it 5ms by default. write the plan with that and early fills". Filed ruling (`docs/agents/rulings/clone-hero.md` lines 67-68): "for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin"; "i asked for a safety margin of 5ms. that means 5ms on top of whatever the squeeze already calls for. i don't know why you chose to interpret it as aim for a fixed 5ms on everything."

Nothing found contradicts these words. One row is `none` and one is `carry out`; both are marked below and both are stops under owner-map.md.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: Does the press schedule today press the note that makes Star Power ready early, so the activation's fill appears? | No. `tools/replay_schedule.cpp` reads `skipped_fill_e_offsets` only (lines 105-107, 237, 299). The ready chord goes through the plain branch (line 667, `band_aim_ms(window, c.ms)`, aim 0 inside its window). Searched `tools/replay_schedule.*`, `tools/ch_host/*`, `tools/ch_mcp/agent/press_schedule.ts`, `tools/replay_ch_compare.cpp`: no reader of `Activation::e_offset`, `sp_ready_tick` as a press, or `early_fill_needs_timing` for an activation's own fill. Main holds no margin at all (grep `squeeze_margin`, `kSqueezeMarginMs`, `safety margin` in src, tools, tests, docs/clone-hero finds nothing). | `replay_schedule.cpp:100-104`: "The schedule times no early hit, so whether the fill appears in the run is that function's answer too." | `found` (the answer to the user's question is no) |
| O2: When does a fill appear in the game only if Star Power became ready early, and how late may it be and still appear? | `fill_e_offset(deadline_ms, ready_ms)`, `fill_refuses`, `is_e0` in `src/core/model.h:369-377`. The reach is the window, `kDefaultEarlyFillWindowMs = 60` (`model.h:123`, D250 note on the setting). Game side: FL-24 in `docs/clone-hero/04-fills.md` says the game's ready moment is "the engine's clock when the credited hit is processed, not the note's chart time" and Hydra's window is "Hydra's own model", label "Hydra assumes it, never checked". | `model.h:362-368`: "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window. The e_offset is how long before the deadline SP became ready (negative: after it)." | `found` |
| O3: Does this activation's fill need the ready note hit early, and by how many ms? | `early_fill_needs_timing(e_offset)` (`model.h:402`) and `early_fill_difficulty(e_offset)` (`model.h:380`, = -e_offset), read off `Activation::e_offset` (`model.h:656`) through `Activation::e_difficulty` (`model.cpp:498`) and `Activation::is_e_critical` (`model.cpp:494`). Valid for the activation's OWN fill only when it passed no fill (see O4). | `model.h:399-401`: "Does an early fill need timing (timing_needs_hitting)? A fill with time to spare spawns however the player hits the activation." `model.h:379`: "How hard an E0 activation's early fill is, in ms." | `found`, but see O4 |
| O4: When an activation passed over earlier fills, what is the early-fill figure of the fill it actually activates on? | The engine works it out and drops it. `branch_activate` computes the own figure at `src/search/engine.cpp:1290` (`fill_e_offset(e.activation_fill_deadline_ms, p.sp_ready_ms)`), then stores `recorded_e_offset(p.skipped_e_offset, e_offset)` (line 1321), and `recorded_e_offset` (`engine.cpp:60-65`) returns the first passed fill's figure whenever one was passed. The D38 variant rebuild does the same in `Engine::own_early_fill` (`engine.cpp:2037-2049`, own figure in `own`, line 2047). `Activation::e_offset` is therefore the first passed fill's figure when `skips() > 0`; `skipped_fill_e_offsets` (`model.h:713`) holds only the passed fills. No field holds the own figure in that case. | `engine.cpp:60-62`: "Which fill an activation's early-fill offset is measured at: the first fill the path passed over, or the activation's own fill when it passed none." `model.h:417-418`: "with one fill passed over, it was measured at that fill." | `carry out`: engine code `engine.cpp:1290` (branch_activate local `e_offset`) and `engine.cpp:2047` (`own`). A stop under owner-map.md: the plan adds a task that carries that value out, filled by that code. |
| O5: Where is the deadline the ready time is compared with (the fill's own deadline for the activation)? | `activation_fill_deadline_ms` (`src/search/graph.cpp:62`, declared `graph.h:104-109`), stored on the activation edge `activation_fill_deadline_ms` (`graph.h:187`, set `graph.cpp:399`). Used by the engine at `engine.cpp:1290`, `2047`. Not stored on `Activation`. | `graph.h:104`: "The latest a player's SP may become ready and still have this fill spawn." Under 1.1 it is `fill start - 4 beats` (`graph.cpp:66-71`); 1.0 uses a clamped lead (`graph.cpp:73-87`). | `found` (the deadline itself is only needed if O4's carry-out carries the deadline rather than the figure; that is the plan's choice, not mine) |
| O6: Which chord is the "ready chord", the note that makes Star Power ready? | `Activation::sp_ready_tick()` (`model.h:701`, `model.cpp:715`) over the free `sp_ready_tick(bank_ticks)` (`model.cpp:709-713`, the bar number `kSpActivationBars`). The schedule already writes it as `sp_ready_tick` / `sp_ready_ms` (`replay_schedule.cpp:185, 244-245`), and maps a tick to a chord with `ChordTimes::at` (`note_window.h:79`). `early_fill_window_end` (`note_window.cpp:205-213`) names that chord's tick and window side. | `model.h:641-645`: "Where the meter reached the activation level (kSpActivationBars) ... that bar's arrival. Unset when fewer bars are stored, never a guess. The one home of 'enough Star Power saved to activate' for a stored list." `note_window.h:202-208`: "The early fill of act: the note that made Star Power ready ... Unset when ... no chord sits on its tick (a bar that arrived at the previous SP end)." | `found` (chord level) |
| O7: Do all gems of the ready chord share the need to be hit early, or does only one gem make Star Power ready? | Nothing in Hydra answers this per gem. Hydra's ready time is a chord's chart time (`eo->sp_times[k].first.ms()`, `engine.cpp:1272`). The game flags EVERY gem of a phrase's last chord with the award (SP-04, `docs/clone-hero/05-star-power.md` lines 41-46: "Every note of the phrase's last chord also gets flag 0x100, which is the award"). FL-24 says the ready moment is "the engine's clock when the credited hit is processed". Searched `docs/clone-hero/05-star-power.md`, `04-fills.md`, `src/core`, `src/search`, `tools`: no page says whether the first gem hit alone credits the phrase, or each gem credits it. `press_groups` (`replay_schedule.cpp:129`) orders gems by multiplier and puts the activation gem first, which is a different question. | none claims it | `none`. A stop: the user's call (or a live check), not an agent's. Searched where stated. |
| O8: Where does the schedule decide each press's aim and band today? | `schedule_json` press loop, `tools/replay_schedule.cpp:581-668`, with `band_aim_ms` (`:78-82`), `window_band` / `end_band` / `late_gem_band` (`src/core/squeeze_split.cpp:101-112`), and the squeeze split `split_at_lead` (`squeeze_split.cpp:118-134`) / `squeeze_judge_times` (`:140`). Branches in order: anchor (`:592`), squeeze chord (`:600`, needs_no_timing / SqOut / SqIn), end-judged `sp_end` (`:662`), plain (`:667`); plus the wrong-pad `skip_fill` press (`:728-816`). One chord can already be a squeeze anchor, a squeeze chord or an end chord AND the ready chord; the loop picks one branch per chord and stops with "no rule times both" (`:593`). | `replay_schedule.cpp:543-549`: "Each press holds gems of one chord that share one band, from one engine owner ... Its aim is band_aim_ms of that band, or the split's judge target for an anchor ... The schedule places nothing: it moves no press for another and takes no point of a band but its chord's time or its front." | `found` (single owner of aim and band; a ready chord that is also an anchor or squeeze chord is a collision the plan must settle, not a new row) |
| O9: What is a squeeze's real limit, the edge the 5 ms goes past? | Two owners that agree on the sum. (a) The ms the squeeze needs: `SPSqueeze::difficulty()` (`model.h:451`, from `squeeze_difficulty`, `model.h:312`) and `needs_no_timing` (`model.h:465`). (b) The windows it must fit: `squeeze_safe_ms` / `squeeze_window_ends` (`note_window.h:95`, `note_window.cpp:181-203`), "short" when `safe_ms < 0` (`safe_is_short`, `note_window.cpp:84`). (c) The press bands themselves: `late_gem_band`, `end_band`, `window_band` (`squeeze_split.h:122-150`), and the even split `equal_room_lead_ms` (`squeeze_split.cpp:80-87`) whose `gap` is the squeeze's own distance to the end. | `note_window.h:91-94`: "A squeeze's safe sum: the anchor's side moves the SP end by ratio per ms (scaled_anchor_ms), and the squeezed note's side covers the rest of the needed_ms it must cross (SPSqueeze::difficulty)." `squeeze_split.h:119-121`: "`to_ms` is always inside. A late gem must be judged after its end, not on it (SP-29), so its `from_ms` is strict." | `split` (`squeeze_safe_ms` in note_window decides whether it fits; `squeeze_split` bands decide where the press goes; the first uses `difficulty()`, the second uses the end and the gap; they give the same limits only through the stored end). The plan must say which of these the 5 ms is added to. |
| O10: What is an early fill's real limit (how early can the ready note be hit and still be hit)? | `early_fill_safe_ms(ready_side_ms, early_fill_ms)` = the ready note's window side less the figure (`note_window.cpp:82`, declared `note_window.h:99`), used by `early_fill_window_end` (`note_window.cpp:211`) and shown by `early_fill_row` (`note_window.cpp:215`). Short when `safe_ms < 0`. The schedule runs no feasibility check for early fills: its `"feasible"` field (`replay_schedule.cpp:419`) is squeezes only. | `note_window.h:97-98`: "An early fill's safe sum: the side of the note that makes Star Power ready, less the early fill figure (early_fill_difficulty)." | `found` |
| O11: Where do Hydra's analysis settings live, and how is one added with a default? | `Settings` struct (`src/app/config.h:153`), its key table `keys()` (`src/app/config.cpp:185-217`, `number("early_fill_window_ms", &Settings::early_fill_window_ms, 0, kMaxEarlyFillWindowMs)` at `:206`), the INI default being the field's initializer (`config.cpp:183-184`: "Each key's default is its field's initializer in config.h; the boxes and clamp take their ranges from here"). Analysis-panel fields (a result's key) are the rows of `kAnalysisFields` (`config.h:390-404`); `Settings::with_analysis_defaults` and `analysis_changes` read it, and the Reset test in `tests/test_config.cpp` walks it. A setting that never reaches the search is the other kind: `backendlimit_value` (`config.h:182-187`) is "Display-layer only: it never reaches the search, so changing it never invalidates stored records." `Rules` (`src/core/rules.h:28`, `hydra_rules.ini`) holds values that change a run's answer; its `fingerprint()` covers "everything that can change a run's answer". | `config.h:384-389`: "The analysis set, stated once: every field the Analysis settings panel sets ... a new analysis setting is a new row here." | `found` (two homes exist, keyed analysis field and un-keyed Settings field; which one the margin belongs to is the plan's question for the user, not mine; the margin does not reach the search, so it would not belong in the stored-result key) |
| O12: Is there an existing setting the margin should sit beside? | The Early fill window is the nearest: `kEarlyFillWindowName` (`src/ui/library_parts.h:50`), drawn in `render_rules_group` (`src/ui/settings_bar.cpp:141-189`, the row at `:164-175`, its help text `early_fill_window_help_text()`), summarised by `SettingsText::early_fill` (`config.cpp:484`) in the settings button and batch confirm (`library_dialogs.cpp:107, 378`). It is a ms number that IS keyed, so a margin that is not keyed would differ from it in kind. The SP cap box is the other ms-less number row. No setting exists for any press or schedule value. | `settings_bar.cpp:139-140`: "The Clone Hero rules a result is keyed by: the SP cap, when fills spawn, the early-fill window and the song speed." | `found` (no setting for the schedule exists; nearest neighbours named, no proposal) |
| O13: How does `hydra_replay` take a setting as a flag, and does `schedule` already receive settings? | `tools/replay.cpp`: flags parsed at `:986-1007` (`--efill`, `--speed`, `--ms`, `--cap`, `--depth`, `--safe-paths`), turned into `Settings` at `:259` (`if (a.efill) s.early_fill_window_ms = setting_flag_number("--efill", *a.efill)`), pulled into range at `:278-283` ("Settings::clamp owns the ranges"). `cmd_schedule(a, s)` (`:694`, called `:1032`) already passes `s.to_analysis_settings()` into `schedule::schedule_for_windows` (`:721`), whose `SearchSettings` carries `early_fill_window_ms` (`search/pather.h:48`) and `rules`. Usage text lists the flags (`:113-186`). | `replay.cpp:278-279`: "Every number lands in its range the way the app's own settings do ... Settings::clamp owns the ranges." | `found` |
| O14: What does the unmerged branch `claude/psb2-schedule` hold for the margin, and is any of it an owner today's main lacks? | Branch holds (read with `git show` / `git diff main...`; merge base 97fe5c3; NOT an ancestor of main; 13 commits): `kSqueezeMarginMs = 5.0` as an `inline constexpr` in `tools/replay_schedule.h:94`, written to the file as `"squeeze_margin_ms"` in "constants" (`replay_schedule.cpp:37`); a `MarginStop : std::runtime_error` (`replay_schedule.h:102`) thrown when a press cannot keep the margin clear of both limits; the margin code in `schedule_json` (`replay_schedule.cpp` ~675-780: `reach_from`, `hold_front`, `Margin::{None,ByEnd,LateGem}`, one-pad aim giving-up); tests in `tests/schedule_charts.h`, `test_replay_schedule.cpp`, `test_schedule_from_engine.cpp`; one line in `docs/agents/clone-hero-mcp.md`. It places the margin "past each real limit it depends on: its Star Power end, its own window's edges, and the opening of every earlier chord's window (first_judge_ms)". It is a FIXED constant ("the schedule is its only reader"), reads no setting, and does nothing for early fills (grep `early_fill`, `e_offset` there finds only the passed-fill code already on main). | `replay_schedule.h` (branch) 85-92: "The margin a squeeze press keeps past each real limit it depends on ... It is added past those limits only, never trimmed off every band edge." | `found`, as a fact about the branch: it owns "where the 5 ms goes past each limit" and main has no such owner (main has no margin). Its fixed constant contradicts today's "should be a setting" and is stale on that point. The session card (`docs/sessions/2026-11-28-f9168c5d.md`, "open") records the main session said it was to be dropped and the user did not answer. Whether to reuse it is a question for the user, not decided here. |
| O15: Does the 5 ms margin also cover the early-fill ready note? | Nobody. The ruling (lines 67-68) says "for the squeeze window" and "5ms on top of whatever the squeeze already calls for". The card (`docs/sessions/2026-11-28-f9168c5d.md`): "Whether the 5 ms margin also covers the early-fill ready note: the user's typed answer did not say yes or no, and the main session read it as yes." Today's words say "write the plan with that and early fills". | n/a | `open question for the user`, listed, not decided |
| O16: Who reads the schedule file's fields this work would add or change? | `tools/ch_host/play_message.cpp`: `press_plan` (`:212-349`) checks every activation key `chord`, `sp_ready_ms`, `clamp_tick`, `squeezes[].feasible`, `safe_ms`, `number` (`:225-237`) and every press key `chord, gems, aim_ms, band{from_ms,to_ms,from_strict}, window_from_ms, window_to_ms, group, follows, timed_from_end, room_ms, rule, pad` (`:260-303`); `at_ms` = chord ms + aim (`:351-354`); `squeeze_in_kind` (`:582-585`); `speed_percent` (`:203`). `tools/ch_host/dry_run.cpp` (`named_lines`, `:293`, reads `activations`, `chords`, bands from the file). `tools/ch_host/play_tools.cpp` (`past_band_note` `:209`, read_plan `:978`). `tools/ch_mcp/agent/press_schedule.ts` (reads the host's entries: `at_ms`, `band`, `window_*`, `after_seq`; header says it "works out no band of its own"). `tools/replay_ch_compare.cpp`: `planned_first_presses` (`:240-258`: chords' `index`, `ms`; presses' `chord`, `aim_ms`, `band.from_ms`), `ch-sp-compare` (`:514-650`: `activations`, `chords`, `index`, `tick`, `ms`, `sp_ready_ms` at `:645`, `window_end_ms` at `:619`). `tools/ch_host/sp_watch.cpp` and `tests/` name `schedule_json` as an argument name only. Tests that build or read the file: `tests/test_replay_schedule.cpp`, `tests/test_schedule_from_engine.cpp`, `tests/test_ch_scheduler.cpp`, `tests/test_ch_compare.cpp`, `tests/test_replay.cpp`, `tools/ch_host/tests/test_play_message.cpp`, `tools/ch_host/tests/test_sp_tools.cpp`. Also `tools/replay_json.cpp:171-179` writes `sp_ready_ms` and `skipped_fill_e_offsets` for `dump`/`score` (the path JSON `schedule` is fed); it is a second writer of the same ready time, from the same `Activation::sp_ready_tick`, not a second rule. | `play_message.cpp:225`: reads `{"chord", "sp_ready_ms", "clamp_tick"}` as required keys of each activation; a new activation key is not required by the host until it adds it. `press_schedule.ts` header: "works out no band of its own." | `found` (a list of readers; whether each needs a change is the plan's job) |

### Questions the map could not answer, as stops

1. O4 `carry out`: the own-fill early-fill figure when an activation passed over fills. Engine code `src/search/engine.cpp:1290` and `:2047`.
2. O7 `none`: whether every gem of the ready chord shares the early-hit need. Searched Hydra's code and docs (listed in the row); the game's flag is on every gem (SP-04) but no page says what credits the ready moment per gem.
3. O15 open: whether the margin covers the ready note. The user did not answer.
4. O9 `split`: the squeeze's limit has two owners that give the same limit through the stored end. The plan merges or names which one the margin goes past (agent rule 15).

### Facts worth the planner's eye, from reading (not rows)

- `Activation::e_window_ms` (`model.h:660`) already carries the early-fill window the run was priced under, and `SearchSettings::early_fill_window_ms` reaches `schedule_for_windows` (`replay_schedule.cpp:869`), so the schedule has the window without a new input.
- The schedule's `activation_json` already throws when `sp_ready_tick()` is unset (`replay_schedule.cpp:186-189`).
- `docs/plans/2026-11-28-press-schedule-from-hydra.md` was not used as a source.
- No contradiction with the user's words was found.

## Promise map

Standing rules this plan obeys get no row; each is named where the plan uses it. They are: a value a tool needs is carried out of the engine, not worked out again (`CLAUDE.md` line 81, agent rule 15), which covers T1; a case with no engine owner stops the schedule (`tools/replay_schedule.h` lines 9 to 11), which covers the four stops, each still tested in T3; one build on the join (`CLAUDE.md` line 80, agent rule 14); one never-tried call per live step (`docs/agents/premise-map.md`, "The call list of a live step"); and each live run names its pass and fail lines and has a cap (`docs/agents/clone-hero-mcp.md` line 51).

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| Every gem of the ready chord is pressed early when the activation's own fill needs an early hit, in a band that ends on that fill's deadline | "Early fills" | "the margin should be a setting that can be changed, not a fixed number. make it 5ms by default. write the plan with that and early fills" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T3 | T3's two written-chart tests (every gem in an `early_fill` press; band ends on `activation_fill_deadline_ms` of the fill activated on, also when a fill was passed over) and its corpus test |
| The early-fill press aims the margin before the fill's deadline | "Early fills", "The margin" | chose "Yes, same margin (Recommended)" to "Should the same margin setting also apply to the note that makes Star Power ready, when it must be hit early for the activation fill to appear?" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T3 | T3's first written-chart test: the judge target is the file's `"margin_ms"` before the deadline; fails on an aim on the deadline |
| An activation whose fill appears without an early hit keeps the ready chord's press as it is today | "Early fills" | chose "Yes, same margin (Recommended)" to "Should the same margin setting also apply to the note that makes Star Power ready, when it must be hit early for the activation fill to appear?" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T3 | T3's corpus test: `early_fill` presses exactly when `early_fill_needs_timing(own_fill_e_offset)` |
| The margin is a setting, `hydra_replay schedule --margin N`, 5 ms when not given, and no fixed number places a press | "The margin" | "the margin should be a setting that can be changed, not a fixed number. make it 5ms by default. write the plan with that and early fills" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T2 | T2's `margin_from_flag` test and its two-margins test; fails on a constant used in place of the argument |
| The schedule file records the margin it applied | "The file" | "the margin should be a setting that can be changed, not a fixed number. make it 5ms by default. write the plan with that and early fills" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T2 | T2's two-margins test reads `"margin_ms"` from each file against the margin passed |
| Each squeeze press keeps the margin past each real limit it depends on, and an edge it does not depend on gets none | "The margin" | "i asked for a safety margin of 5ms. that means 5ms on top of whatever the squeeze already calls for. i don't know why you chose to interpret it as aim for a fixed 5ms on everything. that doesnt even make sense." (session f9168c5d) | T2 | The branch's margin tests brought over (`margin_past_limits`; plain, anchor and needs-no-timing presses keep band and aim; the `MarginStop` and one-pad charts) and the margin-0 test |
| No Hydra screen, path screen tag or search result changes | "The margin", T1 | chose "Schedule only (Recommended)" to "Should the margin be a press-schedule setting only: a hydra_replay flag, 5 ms by default, applied when the schedule aims the auto-player's presses, so no Hydra screen changes?" (session 8a0e7d9b-2fb5-4f56-88e7-b45b0166fff8) | T1, T2, M1 | M1 step 2: the merge's test list passes with no existing test of a screen or the search edited; the join's diff under `src/` holds only `src/core/model.h` and `src/search/engine.cpp`; T1's existing-tests line shows `e_offset` did not move |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| C1: The schedule today times no early hit, by its own comment. | code | `tools/replay_schedule.cpp:102` `schedule times no early hit, so whether the fill appears in the run is` | checked 2026-11-29 |
| C2: A chord that is no anchor, squeeze or end chord is pressed plain: aim from its whole window. | code | `tools/replay_schedule.cpp:667` `add_groups(i, groups, band_aim_ms(window, c.ms), window, "plain");` | checked 2026-11-29 |
| C3: The engine records the first passed-over fill's figure in place of the activation's own whenever a fill was passed. | code | `src/search/engine.cpp:63-65` `return has_value(first_passed) ? first_passed : own;` | checked 2026-11-29 |
| C4: `branch_activate` works out the own fill's figure from that fill's deadline and the path's ready time. | code | `src/search/engine.cpp:1290` `const double e_offset = fill_e_offset(e.activation_fill_deadline_ms, p.sp_ready_ms);` | checked 2026-11-29 |
| C5: `branch_activate` stores the recorded figure, not the own one, on the new activation. | code | `src/search/engine.cpp:1320-1321` `recorded_e_offset(p.skipped_e_offset, e_offset));` | checked 2026-11-29 |
| C6: The tied-variant rebuild works out the own figure in a local named own and stores the recorded one. | code | `src/search/engine.cpp:2047` `const double own = at_ready(edge(node(next->act_node).branch_edge).activation_fill_deadline_ms);` and `src/search/engine.cpp:2049` `next->e_offset = recorded_e_offset(first_passed, own);` | checked 2026-11-29 |
| C7: The engine never activates on a fill its own figure refuses. | code | `src/search/engine.cpp:1291` `if (fill_refuses(e_offset, early_fill_window_ms_)) return false;` | checked 2026-11-29 |
| C8: A figure whose difficulty is 0 ms or more needs the early hit; 0 counts. | code | `src/core/model.h:385` `inline bool timing_needs_hitting(double difficulty_ms) { return difficulty_ms >= 0.0; }` and `src/core/model.h:402-404` `return timing_needs_hitting(early_fill_difficulty(e_offset));` | checked 2026-11-29 |
| C9: The figure is the deadline minus the ready time, so the deadline is the ready time plus the figure. | code | `src/core/model.h:369` `inline double fill_e_offset(double deadline_ms, double ready_ms) { return deadline_ms - ready_ms; }` | checked 2026-11-29 |
| C10: The engine's ready time is the chart time of the bar that reached the activation level, the same bar `sp_ready_tick` names. | code | `src/search/engine.cpp:1272` `p.sp_ready_ms = eo->sp_times[(size_t)k].first.ms();` and `src/core/model.cpp:712` `return bank_ticks[ready - 1];` | checked 2026-11-29; that the two name one bar on every path is also what T1's new test requires |
| C11: The passed-fill figures are stamped when an activation is copied out, beside `e_offset`; a search of every .cpp and .h file found the field only in `src/core/model.h`, `src/search/engine.cpp`, `tools/replay_json.cpp`, `tools/replay_schedule.cpp` and tests, so nothing under `src/store` holds it. | code | `src/search/engine.cpp:419-422` `act.e_offset = oa.e_offset;` and `src/core/model.h:713` `std::vector<double> skipped_fill_e_offsets;` | checked 2026-11-29 |
| C12: The host reads a press's rule as text and builds its send time from the chord's time plus the aim. | code | `tools/ch_host/play_message.cpp:289` `p.rule = e["rule"].get<std::string>();` and `tools/ch_host/play_message.cpp:353` `return p.chord_ms.get<double>() + p.aim_ms.get<double>();` | checked 2026-11-29 |
| C13: The host requires three keys of each activation; a new key is not refused. | code | `tools/ch_host/play_message.cpp:225` `for (const char* key : {"chord", "sp_ready_ms", "clamp_tick"}) (void)act[key];` | checked 2026-11-29 |
| C14: `ch-sp-compare` prints one ready line per activation from the schedule's ready time. | code | `tools/replay_ch_compare.cpp:645` `const json& ready = field(act, "sp_ready_ms", schedule_path);` | checked 2026-11-29 |
| C15: `--efill` is one Args field, one parse line and one settings line. | code | `tools/replay.cpp:259` `if (a.efill) s.early_fill_window_ms = setting_flag_number("--efill", *a.efill);` and `tools/replay.cpp:993` `else if (k == "--efill") a.efill = next();` | checked 2026-11-29 |
| C16: `cmd_schedule` makes the file through `schedule_for_windows`, so one call carries a new argument. | code | `tools/replay.cpp:721` `json out = schedule::schedule_for_windows(song, s.to_analysis_settings(), windows);` | checked 2026-11-29 |
| C17: The file already records two settings it was made under, at its top level. | code | `tools/replay_schedule.cpp:879-880` `out["safe_paths"] = settings.safe_paths;` | checked 2026-11-29 |
| C18: A band has a front that can be strict and a back edge that is always inside. | code | `src/core/squeeze_split.h:119-126` `bool from_strict = false;` | checked 2026-11-29 |
| C19: The squeeze row's short answer is read by the path screen and by the search, so a margin inside it would change both. | code | `src/core/note_window.h:175` `bool is_short() const { return safe_is_short(safe_ms)` and `src/app/path_view.cpp:262` `v.is_short = row.is_short();` and `src/search/engine.cpp:535` `if (row && row->is_short()) return true;` | checked 2026-11-29 |
| C20: Nothing under `src/` includes the schedule's header, by its own words. | code | `tools/replay_schedule.h:20` `Only hydra_replay and its tests read this. Nothing under src/ includes it,` | checked 2026-11-29 |
| C21: A case with no engine owner stops the schedule, and a chord that meets two timing rules already stops. | code | `tools/replay_schedule.cpp:271` `Every case with no engine owner stops the schedule: it throws, so` and `tools/replay_schedule.cpp:594` `stop(chord_name(i) + " leads a squeeze and is also a squeeze or an end; no rule times both");` | checked 2026-11-29 |
| C22: Main's schedule holds no margin and no millisecond value of its own. | code | `tools/replay_schedule.cpp:24` `millisecond value of its own: every press time is a judge time worked out` | checked 2026-11-29; the file was read whole, lines 1 to 884 |
| C23: Branch `claude/psb2-schedule` (tip b16a6a615, 13 commits past its merge base 97fe5c326, not merged) holds a fixed 5 ms margin, `MarginStop`, `reach_from`, `hold_front`, the three placements and the one-pad pass. | code | `b16a6a615:tools/replay_schedule.cpp` lines 675 to 785 and `b16a6a615:tools/replay_schedule.h` lines 85 to 108, read with git show | checked 2026-11-29 |
| C24: The kit agent presses a gem on the first pad read inside its band at or past its aim. | code | `docs/agents/clone-hero-mcp.md:65` `The kit agent presses a gem on the first pad read inside its band, at or past its aim when it has one` | checked 2026-11-29 |
| C25: The Clone Hero MCP page says the schedule times no early hit; T4 rewrites that sentence. | code | `docs/agents/clone-hero-mcp.md:65` `the schedule times no early hit, so a fill that needs one does not appear in the run` | checked 2026-11-29 |
| C26: 35 lines of the two schedule test files name `schedule_json` or `schedule_for_windows` (29 and 6). | code | `tests/test_replay_schedule.cpp` and `tests/test_schedule_from_engine.cpp`, counted with a search for the two names followed by an opening bracket | checked 2026-11-29 |
| C27: The build count is 1: no task owns a file under the UI path, so only the join's one build is called for. | code | `C:\Users\Patrick\.claude\gates\review_rules.py:31` `UI_CODE = re.compile(r"(?i)^src/ui/")` and `CLAUDE.md:80` `It builds once, after review` | checked 2026-11-29 |
| C28: The user's two filed margin rulings. | ruling | `docs/agents/rulings/clone-hero.md:67` `for the squeeze window, i will allow one arbitrary number - aim for a 5ms safety margin` and `docs/agents/rulings/clone-hero.md:68` `that means 5ms on top of whatever the squeeze already calls for` | checked 2026-11-29 |
| C29: The default margin is 5 ms. | ruling | `docs/agents/rulings/clone-hero.md:67` `aim for a 5ms safety margin` | checked 2026-11-29; today's "make it 5ms by default" is in this session's transcript and not yet on a card |
| D1: The game credits a phrase only once every gem of its last chord is hit, on the gem hit last. | data | `SP-35` `only once every gem of that chord is hit` | checked 2026-11-29 |
| D2: The game clears a fill whose start is at or before the clock tick plus four beats, so a ready hit on the deadline tick is too late. | data | `FL-19` `every recorded fill whose start tick is at or before (current tick + 4 quarter notes) loses its record's active byte` | checked 2026-11-29 |
| D3: On Trippin SP Spike the path's fill at tick 34944 needs an early hit: its ready note sits on the deadline tick, and the game did not offer the fill in three on-time bot runs; it activated at tick 38016 each time. | data | `FL-25` `the note that fills the meter to half sits on the deadline tick itself` | checked 2026-11-29 |
| D4: A pad answered inside the kit agent's pad read is judged in the same engine update at that clock. | data | `IN-114` | checked 2026-11-29; the heading and its label were read, the rule line was not |
| D5: A live run measured the game judging a press one frame, 2.98 to 3.03 ms, after the clock the player read. | data | `SP-47` `So the game judges a press in the frame after the one whose clock the player read` | checked 2026-11-29 |
| D6: A missed gem inside a phrase strips the award from the phrase's last chord. | data | `SP-48` `That chord loses its award flag 0x100 (SP-04), so hitting it later credits nothing` | checked 2026-11-29 |
| C30: A past run logged a 61.84 ms clock leap after an agent message, and leaps of over 5 ms more than once. | code | `docs/agents/clone-hero-mcp.md:68` `61.84 ms at frame 24524` | checked 2026-11-29; the page reports the run, whose logs were not opened |
| C31: At the release of a held song the clock leapt about a second in one frame in one run. | code | `docs/agents/clone-hero-mcp.md:57` `went from -2000 ms to -997.98 ms` | checked 2026-11-29; the page reports the run, whose log was not opened |
| R1: The last kit run, psb2-ls2, was a held launch (its launch log shows the hold armed) that wrote a builds record. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\launch-20261128-110742.jsonl` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\builds-1.json` | checked 2026-11-29; the first three lines of the launch log and the start of the builds record were opened |
| U1: An early hit of the ready note makes the game's ready moment early enough for the fill to appear. The page's block is labelled "Hydra assumes it, never checked". | unchecked | `docs/clone-hero/04-fills.md` reports it under FL-24 | LS2; blocks nothing |
| U2: The Trippin SP Spike path that activates at tick 34944 comes back from a dump today and its schedule builds with no stop. No C++ schedule of this chart was found. | unchecked | `docs/clone-hero/04-fills.md` names the chart and the path under FL-25 | M1 |
| U3: `ch_wait_stats` and `ch_stop` ran and passed on psb2-ls2. Its stats copy and its after-run registry file were listed, not opened. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-28\psb2-ls2\backup-20261128-110742\backup.json` was opened; it lists the key backed up and says nothing of the stop | M1 |
| U4: Which player (instrument and difficulty) Trippin SP Spike is started with, and that its early-fill schedule passes a dry run. | unchecked | `docs/agents/clone-hero-mcp.md` gives the default player's owner and the dry run's command | M1 |
| U5: How many ticks the margin spans at the deadline of the fill at tick 34944. | unchecked | `docs/clone-hero/04-fills.md` gives the deadline's tick and time under FL-25, not the tempo there | M1 |
