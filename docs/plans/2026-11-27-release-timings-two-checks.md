# Release timings with two extra checks

Task PL-RT, session 63d89b5e. Base: branch `claude/revert-t2`, commit 53e8a8e3f (main with the T2 merge reverted). This plan changes no code itself. It waits for the user's yes before any task starts (agent rule 3).

## The rule

The user's words, session a08f8813. The first quote was typed as two messages (the first cut off after "at 5000% speed"; the second began at "at 5000% speed it needs"); it is joined here once:

> "i think we're losing sight of the bigger picture here. the current release version of hydra only works in timings, not individual notes. that works just fine at normal speed, but at 5000% speed it needs two extra checks - the hit window overlaps don't make a subsequent note impossible, and note order is followed to ensure scoring is correct. whatever we're doing now is way overcomplicating it, we don't need to dig into precisely what the boundary between safe and unsafe is at a microsecond scale. if our definitions are slightly imperfect, well nobody is actually playing a song at 5000% anyway and i don't want our app to be insanely slow."

> "note order is for correct scoring. it must be followed. there is no failure option."

> "why are you treating this as a conflicting rule? thats literally how starpower works. its just a consequence of the rules we already know"

The last line is about this fact: a note scores inside an activation only if it is hit while Star Power is on, between the activation hit and the end in force. The game's side of it is SP-29 and SP-33 on `docs/clone-hero/05-star-power.md`.

In session 63d89b5e the user answered the owner map's three stops by choosing:

1. Where the two hits are assumed for the overlap check: "Split room evenly". Each of the two hits uses the same share of its own window's spare room, which is what the press schedule already plays.
2. Which notes the check must prove can still be hit: "Same pad only". Only notes on the same pad whose windows reach the moved hit (TM-50).
3. The schedule's existing refusal (D322 Q16) and the engine's `logic_error` in `forced_sp_points`: "Keep as a guard". The overlap check marks those squeezes short, so a safe path never reaches the refusal. The refusal stays only as a guard, and the engine's error becomes a short reading.

None of these words is in a rulings file or a session card yet. Question 1 below covers that.

## What gets built, in plain words

A squeeze has two hits that are pressed off their chart time. One is the anchor (the note whose timing moves the Star Power end). The other is the squeezed note (the phrase's last note). Today Hydra only adds up window sizes for them. That sum is the release figure, and it stays exactly as it is, at every speed.

At 5000% the notes sit so close in real time that a moved hit can land inside the windows of other notes on its pad. The game gives a press to the earliest unhit note on a pad (TM-50). So two things are added.

**Check 1, the overlap check.** Hydra places the two hits once, at the even split the press schedule already plays. It then looks at the other notes on the same pads whose windows reach a moved hit. Each of them must still have a moment inside its own window, with the presses in chart order. If one does not, the squeeze reads short, and Safe paths drops the path. There is one placement per squeeze and one pass over the nearby notes. Nothing is searched.

**Check 2, note order.** The engine's own pay already follows chart order for a late squeeze-in (`forced_sp_points`). The one place it gives up is a `logic_error`. That error goes away: the squeeze reads short instead. The press schedule keeps its refusal as a guard only.

The even split lives in a tool today (`tools/replay_schedule.cpp`). A tool is not an engine owner (agent rule 15). So the first task moves that one rule into core, and the tool calls it. No second copy is written.

## Global constraints

- G1. The figure is the release sum, unchanged. `squeeze_safe_ms` and the `safe_ms` a row carries give the same number as on the base, for every squeeze, at every speed.
- G2. No search over timings. Check 1 uses one placement per squeeze and one pass over the nearby chords. The only halving is the one the even split already has (`equal_room_lead_ms`), moved as it is.
- G3. No exact-edge work. Same-pad presses must be strictly in order, which is the side the schedule already takes (TM-50's Hydra line: "judged strictly after the one before it"). A window's own edges count as inside (TM-25).
- G4. Same pad only. A chord that shares no pad with the moved hit is never read by check 1.
- G5. One owner each. The even split, the window's edges, the same-pad walk and "does this squeeze-in force the squeezed-out chord" each live in one core function. The tool, the engine and the Paths tab call them.
- G6. No failure branch for note order in the engine. `forced_sp_points` no longer throws for a chord that is both squeezed out and forced inside.
- G7. Speed. The 5000% Safe paths run over `testdata/input` is timed on the base and the branch in the same sitting (step M2), and both times go to the user before merge. There is no fixed pass line: the user chose, in session 63d89b5e, "show me the times before the merge".
- G8. Nothing merges until the user has seen the before and after text of step M3 and said yes (agent rules 11 and 12).
- G9. Agents never build and never run `hydra_tests`, `hydra_uitest` or `hydra_replay`. The main session builds and measures.

## The exact rules the tasks build

**The placement (owner: the even split, moved from the tool).** For squeeze `k` of an activation that needs timing, the lead is the equal-room lead, floored at zero. The anchor is judged that lead off its chord's time, early or late as `squeeze_presses` says. The squeezed note is judged at the middle of its band, as `split_at_lead` gives it. A squeeze that needs no timing (`SPSqueeze::needs_no_timing`) has no moved hit, so check 1 has nothing to read for it.

**The walk (new, in `core/pad_order`, the home of TM-50).** It is asked once per moved hit: "with chord `c` judged at time `T`, can every nearby same-pad chord still be hit in order?"

- A hit moved early: read the earlier chords that share a pad with `c` and whose window has not closed before `T`. Walk them in chart order. Keep the latest window start seen so far. Each chord fits when that start is strictly before both `T` and the chord's own window end.
- A hit moved late: the mirror. Read the later chords that share a pad with `c` and whose window has opened by `T`. Start from `T`. Each chord fits when the latest of `T` and the window starts seen so far is strictly before the chord's own window end.
- The squeeze's other hit, when the walk meets it, is not free: it sits at its own placed time. So an anchor placed at or after the squeezed note's early press on a shared pad fails.
- A hit that is not moved off its chord's time is not walked.
- The walk stops at the first chord further from `T` than the widest window side (`window_side_ms` with no neighbours), the same bound `far_press_refusal` uses.

**The squeezed-out chord.** A squeeze-in whose chord sits after the final end forces every earlier same-pad note after that end to be hit first (`hit_before`). When one of those notes belongs to the activation's squeezed-out chord, that chord would have to be hit both inside and outside Star Power. One new core function answers "does this squeeze-in force the squeezed-out chord". `forced_sp_points` asks it and leaves that chord to the squeeze-out rule's pay, where its own comment already says the pay belongs. The squeeze's row asks it too and reads short.

**Short.** `WindowEnds::is_short()` stays the one owner. It is true when the sum is below zero, as today, or when check 1 or the squeezed-out test fails. The checks are asked only when the sum is not already short, because the answer is short either way.

## Tasks

Each task is one Opus executor, inside 100 calls and 20 minutes. Each brief carries the status rule. Tests follow `docs/agents/test-rubric.md`: they call the production function, state the behaviour, and use real charts from `testdata/input` or charts the test writes.

### T1: Move the even split into core

Depends on: nothing. earlyStart: yes. Uses rows O1, O4. Uses premises P4, P5, P6, P7, P17, P24, P25.

Owned files: `src/core/squeeze_split.h` and `src/core/squeeze_split.cpp` (new), `src/core/note_window.h`, `src/core/note_window.cpp`, `tools/replay_schedule.h`, `tools/replay_schedule.cpp`, `CMakeLists.txt`, `tests/test_squeeze_split.cpp` (new).

What moves, as it is: `SqueezeGeometry`, `SqueezeSplit`, `Band`, `end_shift_ms`, `squeeze_end_at_lead_ms`, `moving_side`, `moving_ratio`, `equal_room_lead_ms`, `split_at_lead`, `split_squeeze`, `press_room_ms`, `band_middle_ms`, `window_band`, `end_band`, `late_gem_band`. `first_judge_ms` and `last_judge_ms` move into `core/note_window`, beside the window's sides. The tool's header keeps the old names as using-declarations, so `tests/test_replay_schedule.cpp` compiles untouched.

Two rules that sit inside tool code become core functions the tool calls. The floor at zero (`std::max(0.0, lead)` in `anchor_lead_ms`) becomes one function. The geometry builder (lines 925 to 939 of the tool) becomes `squeeze_geometry(act, k, chords, timing)`, unset in the cases the tool skips today. A third small function gives the two judge times at the floored equal-room lead, with each chord's place.

Acceptance criteria:
- A1.1 `tests/test_replay_schedule.cpp` is not edited and still passes (main session). This proves the tool's output did not change.
- A1.2 New test: for every timed squeeze of the best path of two real charts, at 100% and at 5000%, the lead is never below zero, and each judge time is inside its own chord's window. Fails if the floor or a band is dropped.
- A1.3 New test: where the floored lead is above zero, the anchor's room and the squeezed press's room are equal. Fails if the split is no longer even.
- A1.4 A grep of `tools/` finds no second body of any moved function (reviewer's check).

### T4: The engine's error becomes a short reading (engine side)

Depends on: nothing. earlyStart: yes. Uses rows O2, O6, O7. Uses premises P8, P19, P23.

Owned files: `src/core/scoring.h`, `src/core/scoring.cpp`, `tests/test_squeeze_pad_order.cpp`.

Add the one function that says whether a squeeze-in chord forces the squeezed-out chord (it reads `hit_before` and `after_sp_end`, the owners in O2 and O6, as `forced_sp_points` already does). `forced_sp_points` calls it, skips that chord, and no longer throws for it. The other throw (a squeezed-in tick that names no chord) stays, because it is not about order.

Acceptance criteria:
- A4.1 The test at `tests/test_squeeze_pad_order.cpp` line 374 that expects the throw is replaced: the same call returns, and its rows hold no row for the squeezed-out chord's tick. Fails if the throw comes back or the chord is paid as forced.
- A4.2 New test: the new function is true for that same case and false when the squeezed-out chord shares no pad with the squeeze-in, and false when it sits at or before the end.
- A4.3 The task reports whether it could reach the case from a real chart's search, or only by the direct call (settles P23).

### T2: The same-pad walk

Depends on: T1. earlyStart: no. Uses rows O1, O2, O3, O5. Uses premises P9, P11, P12, P17.

Owned files: `src/core/pad_order.h`, `src/core/pad_order.cpp`, `tests/test_pad_order.cpp`.

Add the walk described under "The exact rules". It takes the chord list, the moved chord's place, its judge time, and the optional other hit (place and time). It reads window edges through `first_judge_ms` and `last_judge_ms` and pads through `same_pad`.

Acceptance criteria, each on a small chart the test writes and loads at a named speed:
- A2.1 A late hit placed past the window end of the next same-pad note fails. The same chart with that next note on another pad passes (G4).
- A2.2 An early hit placed before an earlier same-pad note's window opens fails.
- A2.3 Two hits of one squeeze on a shared pad, the earlier chord placed at or after the later chord's press, fails. Placed strictly before, with room between, it passes (G3).
- A2.4 A hit left on its own chord's time passes whatever surrounds it.
- A2.5 A chain: three same-pad chords inside reach, the last one's window too short to follow the first two in order, fails. This is the "presses in note order" half; a walk that tests each chord alone would pass it.
- A2.5 is dropped, because no chart can fail it: a chord's window start is never past its own window end, so a chain fails only where one hit's placed time meets one chord's window (A2.1, A2.2, A2.3), and the squeeze's other hit is walked on its own turn.

### T3: The row reads short

Depends on: T1, T2, T4. earlyStart: no. Uses rows O8, O9. Uses premises P1, P2, P3, P10, P18, P22, P26.

Owned files: `src/core/note_window.h`, `src/core/note_window.cpp`, `src/search/engine.cpp`, `src/app/path_view.cpp`, `tools/replay_schedule.cpp` (the one call at line 963), `tests/test_note_window.cpp`, `tests/test_activation_rows.cpp`, `tests/test_engine_sweeps.cpp`, `tests/test_replay_schedule.cpp` (only its three `squeeze_window_ends` calls, lines 843, 874 and 2568, which gain the new argument; T1's "not edited" holds for T1 only).

`squeeze_window_ends` takes the song's timing as a fourth argument. After it has the sum, and only when the sum is not short, it asks the placement (T1), the walk for each moved hit (T2) and the squeezed-out test (T4). `WindowEnds` records a failed answer, and `is_short()` reads it. Before the placement it applies the cheap bound: if no chord sharing a pad lies within reach of either chord's own window, the checks are skipped, because no placement inside the window could meet one. `safe_ms`, the ends and the Effective figure are not touched. The argument is `const SongTiming*`, the type the Paths tab already holds (`build_activations`' `timing`, which tests may leave null). A null timing means the steady tempo the tool's `SqueezeGeometry` already defines for an unset `timing`; it is passed on to the placement as it is, with no second rule. The engine passes `graph_.timing()` (P22).

Acceptance criteria:
- A3.1 Over the best paths of the charts the existing tests in `tests/test_activation_rows.cpp` already load, `safe_ms` of every squeeze row equals `squeeze_safe_ms` of its own ends, at 100% and at 5000% (G1). Fails if the checks leak into the figure.
- A3.2 New test: a chart the test writes, loaded at 5000%, with a squeeze whose sum is zero or more and whose anchor and squeezed chord share a pad and collide. Its row's `is_short()` is true, and the same chart with Safe paths on returns no path holding that squeeze. With Safe paths off the path is still returned (the check drops nothing by itself).
- A3.3 New test: the same chart at 100% has the row not short. This is "works just fine at normal speed".
- A3.4 New test: a squeeze with no same-pad chord in reach gives the same `is_short()` as the sum alone.
- A3.5 New test: a squeeze-in that forces the squeezed-out chord (T4's case, through a built activation) reads short.
- A3.6 The reviewer confirms `has_short_row` and `window_row_view` still read only `is_short()`, with no test of their own.
- A3.7 The note (answer 4). `WindowEnds` carries the overlap check's own result: whether it failed and which same-pad chord could not be hit. `squeeze_window_view` (`src/app/path_view.cpp`, already owned) adds one note to the "Dynamic Hit Window:" row when, and only when, that result says the check failed. It says the squeeze is short because of the overlap failure and names the chord the check found. If drawing it needs `src/ui/paths_tab.cpp` (the row is drawn at line 505), that file is owned too. New test in `tests/test_activation_rows.cpp`: A3.2's chart at 5000% shows the note on that row, and A3.3's chart at 100% shows none. The test checks the note against the check's recorded chord, never a chord the display works out. The exact text goes to the user at M3.

### T5: The Clone Hero pages and comments

Depends on: T3. earlyStart: no.

Owned files: `docs/clone-hero/03-timing.md` (TM-50's and TM-43's Hydra lines), `docs/clone-hero/05-star-power.md` (SP-29's Hydra line).

Each Hydra line names the new owners and drops the tool as the home of the even split. No game rule changes. Acceptance: A5.1 every backticked Hydra name on the changed lines exists in the code (the pages' own check).

### M1: Build and tests (main session)

After T3's review. One build of the branch through `hydra_build_pass`. Run the tests `hydra_precheck.exe --tests` lists for the branch.

### M2: The times (main session)

Uses premises P16, P21, P27, P28. Release builds of the base and of the branch. App defaults: depth 4 scores, Path limit 10 ms, SP cap 4 bars, early fill 60 ms. For each of the 98 charts under `testdata/input`, run `hydra_replay dump --speed 5000 --safe-paths` on it, the same loop the 2.3 s figure came from. Time the whole loop three times for each build, back to back, and take the middle time of each. Log line: both middle times and the ratio. There is no pass line; both times go to the user before merge, and the user decides (G7).

### M3: What the user will see (main session, before merge)

Rule 11. With both builds, run `hydra_replay schedule --speed 5000 --safe-paths` and the same without `--safe-paths` over the 98 charts, and diff each squeeze's `safe_ms` and `feasible`. Expected: `safe_ms` equal everywhere (G1); `feasible` differs only where check 1 or the squeezed-out test fails. Pick one real chart and squeeze where it differs. Then open that chart in `hydra_uitest` or the `hydra` MCP server at 5000% on each build and copy the texts below. Repeat the diff at 100%. If nothing differs at 100%, say so in one line. If no chart differs at 5000% either, report that to the user instead of a before and after.

The same run settles the guard promise: with `--safe-paths` at 5000%, count the chords the schedule writes `refused: true` for a same-pad reason on the branch. Pass: none. Any that remain are reported to the user with the chart, the chord and the refusal's text, before merge.

Every screen and output that reads the row (owner map row O9):

| Where | Before | After, for a squeeze that fails a check |
|---|---|---|
| Paths tab, the pill under a squeeze badge | "NN ms safe" | "NN ms short", same NN |
| Paths tab, "Dynamic Hit Window:" row in an opened activation | windows, tag "NN ms safe" | same windows and Effective line, tag "NN ms short", plus a note saying the squeeze is short because of the overlap failure (answer 4) |
| Safe paths checkbox, and the Pather, which reads the same setting | the path is listed | the path is dropped |
| `hydra_replay schedule` | `feasible: true` | `feasible: false`, `safe_ms` unchanged |
| `hydra_replay` commands with `--safe-paths` | the path comes out | the path does not |
| A chart that used to stop with the `forced_sp_points` error | an error, no result | a result, that squeeze short |

Rows whose squeezes pass both checks read the same before and after.

## Questions

1. The rule's words and the three answers are in the two sessions' transcripts only. A premise that rests on the user's words needs them in a rulings file or a session card. Will the main session put the lines to the user to file, or cite the cards once they are written? Rows P20 wait on this.
2. The user's words on the tag, 2026-11-13 (`docs/agents/rulings/ui-and-display.md:109`, under `## Unconfirmed`): "xx ms safe >=0 ms, xx ms short <0ms". After this plan a row can read "NN ms short" while its sum NN is zero or more, because a check failed. Settled by the user in session 63d89b5e (answer 4), asked whether such a badge reads short with the sum kept or gets its own word, in their words: "short by the overlap failure. add a note for it." So a failed overlap check reads "NN ms short" with the release sum as NN, and T3 adds a note beside that row saying the squeeze is short because of the overlap failure. T3 writes the note from the check's own result (which same-pad note cannot be hit), never from a figure the display works out. The note's exact text is shown to the user from a real chart at M3, before merge.

## Out of scope, for the user to approve

- Two squeezes that share one anchor: the schedule plays the larger lead for both. Check 1 places each squeeze by its own lead.
- A chain that runs through a third pad (a note pushed by the anchor on one pad and by the squeezed note on another) is not followed.
- Notes on other pads. The game's walk also stops at any earlier chord whose window has not opened (TM-50), whatever its pad. The user chose same pad only.
- Whether a pushed note changes side of an activation's start or end. The engine's existing pay for a late squeeze-in is kept; nothing new is priced.
- The early fill row. It is not a squeeze and gets no check.

This plan has no live step. Nothing runs the game.

## STOPS the scout raised (answered by the user, see "The rule")

S1. The release figure plans no press; the only code that places the two presses is the schedule tool. Answer 1: split room evenly.

S2. Three places have a failure branch for note order: `forced_sp_points`' `logic_error`, the schedule's `far_press_refusal`, and `anchor_lead_ms`' early-and-late refusal. Answer 3: keep as a guard.

S3. Rows O3 and O5 have no owner in src. Answer 2: same pad only.

## Owner map

Copied from the scout's file (OM-RT, read from `worktrees/revert-t2`).

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: Where does the game's hit window for one note start and end (at any speed, including 5000%)? | `window_side_ms`, `chord_sides_ms`, `chord_times` (`src/core/note_window.cpp:23,29,51`); edges `first_judge_ms` / `last_judge_ms` (`tools/replay_schedule.h:110`) | `src/core/note_window.h:1-12`: "Clone Hero sizes each note's window from the gaps to its two neighbours. The rule is TM-17 to TM-22 and TM-51 ... it is worked out here only." `note_window.cpp:27`: "TM-51: the neighbours are the nearest notes at another tick, so the chords either side." Speed: `src/core/song.h:206-211`: "Every tick-to-time answer follows it, through SongTiming::speed_ratio (TM-56)"; TM-43's Hydra line says `window_side_ms` "holds no speed term" and `chord_times` takes played time. | found for the side (src). `first_judge_ms`/`last_judge_ms` are tool-only; the window edge as a time inside src is `chord ms +/- sides_ms` (no src function names it). Note `kTimingStepMs` (`src/core/model.h:116`, 85 ms) is a second, different window used by ratings and the search (TM-22, Q-32); the release figure does not use it. |
| O2: Which earlier same-pad gems must be hit before this press? | `hit_before` (`src/core/pad_order.cpp:12`), `same_pad` (`:10`) | `pad_order.h:4-7`: "the one home of TM-50 ... a press made early, such as a squeeze-in's, is known to hit the earlier same-pad notes before the chord it is made for." `pad_order.h:33-36`: "every note of an earlier chord that shares a pad ... and sits after `after_tick`". Note: it lists notes after the SP end only (`pad_order.cpp:21`, `core::after_sp_end`), not notes inside the press's window. | found, but only for "after the end" notes. It does not say which earlier notes the press's own window overlaps. |
| O3: Which notes are "nearby" a squeeze, meaning notes whose windows a squeeze's two presses could overlap or make unhittable? | none in src/. Closest: the chords either side (`chord_sides_ms`, `note_window.cpp:29`); in tools only, `far_press_refusal` walks back by the widest side (`tools/replay_schedule.cpp:432-443`). | `kSqueezeWindowMs` (`src/core/model.h:137-141`) is a search horizon for backend rows ("The search graph only looks this far from the SP end for a reachable squeeze"); its own words do not claim window overlap. | none. Searched `src/core`, `src/search`, `src/app`, `src/ui` for words nearby/neighbour/overlap/widest_side/within_squeeze; found only `within_squeeze_window` (500 ms of the SP end, a different question) and the tool's walk. STOP. |
| O4: Where does the release figure plan the anchor press and the squeezed press? | none (see S1). The figure holds no press time. The schedule tool places them: `split_at_lead` / `anchor_lead_ms` (`tools/replay_schedule.cpp:217,237`), aims in the file as `anchor_aim_ms`, `squeeze_aim_ms`. Which way each goes (early/late) is `squeeze_presses` (`src/core/note_window.cpp:82`), `src/core/note_window.h:98-107`: "the one owner of which way each goes." | `note_window.h:84-88`: "A squeeze's safe sum: the anchor's side moves the SP end by `ratio` per ms ..., and the squeezed note's side covers the rest of the `needed_ms` it must cross." | The way (early/late): found. The press time: none in src (tool only). STOP (S1). |
| O5: At a given press plan, does every nearby note still have a moment inside its own window, with presses in note order? | none. Tool-only answer for a finished schedule: `far_press_refusal` (`tools/replay_schedule.cpp:418`) and `chain_judge_times` / `span_judge_times` (`:512,560`). Its own words (`:412-417`): "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note. So a press is safe from an earlier chord only when that chord's own press on the pad is judged before it can be." | The tool needs a press time for every note; the engine has none. | none in src; tool-only. Under agent rule 15 a rule in a tool is not an engine owner. STOP. |
| O6: Is this note inside Star Power? | `core::paid_by_sp_walk(offset_ms)` (`src/core/backend_value.h:28`) and `core::after_sp_end(tick, end_tick)` (`:34`); the end in force is `Activation::window_end_tick()` (`src/core/model.h:735`) and `deact_tick()` (`:729`); the start side is `core::activation_can_squeeze` (`src/core/sqout_chord.h:51`). | `backend_value.h:26-27`: "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)". `:30`: "A chord exactly on the end is not [after it]". `model.h:731-735`: window_end_tick is "Where this window's Star Power is over as played". `sqout_chord.h:45-49`: "A phrase at or before the activation chord was banked before Star Power started". | found. The two answers cover the end and the start separately; no single function says "inside" (arguably `split`: `paid_by_sp_walk` by ms and `after_sp_end` by tick, which `backend_value.h:30-33` says agree). |
| O7: Does the engine's reading follow note order? | `forced_sp_points` (`src/core/scoring.cpp:192`) called by `window_forced_sp` (`src/search/engine.cpp:380`, used `:505`, `:1431`) and `src/core/replay.cpp:95`. | `scoring.h:154-163`: "What one Star Power window pays because the game hits a pad's notes in chart order (core/pad_order.h). Every squeezed-in chord ... that sits after the window's final end ... is hit while Star Power is on, and so is every earlier note on its pads that sits after that end (hit_before)." | found, partly. See below. |
| O8: Where does a squeeze's row read short? | `squeeze_window_ends` -> `WindowEnds::is_short` -> `safe_is_short(safe_ms)` (`src/core/note_window.cpp:75,116`; `note_window.h:94-96`); the Safe-paths drop is `has_short_row` (`src/search/engine.cpp:530`) via `Engine::act_is_unsafe` / `judge_safe` (`:1545,1565`), the removal at `:1781`. | `note_window.h:94-95`: "Whether a safe sum reads 'short' rather than 'safe'. The user's ruling of 2026-11-13 sets the edge: 'xx ms safe >=0 ms, xx ms short <0ms'." `engine.cpp:527-529`: "Whether a built activation holds a row that reads short: any squeeze's row (squeeze_window_ends) or its early fill row (early_fill_row)." | found (one owner for short). Early-fill rows also feed `has_short_row` and the same screens. |
| O9: Which screens and tool outputs show a squeeze's short/safe row? | see list below | | found |
| O10: Where does the press schedule place same-pad presses, and does it follow chart order? | `far_press_refusal`, `same_pad_floor`, `chain_judge_times`, `span_judge_times`, `move_later_in_order`, `early_move_refusal` in `tools/replay_schedule.cpp` (`:418,461,512,560,1615,589`); same-pad test `same_pad_as` -> core `same_pad` (`:156-163`). | `:412-417` quoted in O5; TM-50 Hydra line on `03-timing.md`. | found (tool). Follows order by moving earlier/later same-pad chords or by refusing (S2). See below. |

Note order, engine: `hit_before` is read in one place only, `add_hit_before` in `src/core/scoring.cpp:184-188`, called only for a squeeze-in chord that sits after the final end. The engine does not model an anchor pressed late leaving later same-pad notes unhit, a squeeze-out's press order, or earlier same-pad notes before the end. It throws in one case (S2).

Note order, schedule: it reads `same_pad` through `same_pad_as`, delays a band (`same_pad_floor`), moves chords in chart order (`chain_judge_times`, `move_later_in_order`) and runs a final check. When the order cannot be fitted the chord is refused (S2). The schedule never reads `hit_before`.

Screens and outputs that read the short/safe row, all through `squeeze_window_ends`:

1. Paths tab, each squeeze badge's pill, "NN ms short" or "NN ms safe": `window_row_view` `src/app/path_view.cpp:237-250`, drawn `src/ui/paths_tab.cpp:454-457`, colours `src/ui/badge_pill.h:103-117`.
2. Paths tab, the "Dynamic Hit Window:" row inside an opened activation (`kDynamicHitWindowLabel`, drawn `src/ui/paths_tab.cpp:505`), with its Effective line.
3. The Safe paths checkbox (`src/ui/settings_bar.cpp:239-242`), via `has_short_row`. Also read by the Pather (`src/search/pather.cpp:20,28`) and printed in `tools/bench.cpp:102`.
4. `hydra_replay schedule`: per squeeze `safe_ms` and `feasible` (`tools/replay_schedule.cpp:963-985`); `tools/ch_probe/experiments/play_chart.py:316-355` refuses a run on `not q["feasible"]`.
5. `hydra_replay`, every command with `--safe-paths` (`tools/replay.cpp:85,258,533`).

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The figure is the release sum, unchanged, at every speed | G1 | T3, M3 | A3.1; M3's diff shows `safe_ms` equal on all 98 charts |
| No search; one placement per squeeze | G2 | T1, T2, T3 | A1.4 and A3.6 (reviewer reads for a loop over leads); M2's time |
| Strict order, edges inside | G3 | T2 | A2.3 |
| Same pad only | G4 | T2 | A2.1's other-pad half |
| One owner each; the tool calls core | G5 | T1 | A1.1, A1.4 |
| Check 1: a same-pad note left with no moment makes the squeeze short | "The exact rules" | T2, T3 | A2.1, A2.2, A2.5, A3.2 |
| Presses in note order | "The exact rules" | T2 | A2.3, A2.5 |
| A short squeeze is dropped by Safe paths, and only by Safe paths | "What gets built" | T3 | A3.2 |
| Normal speed still works | The rule | T3, M3 | A3.3; M3's 100% diff |
| The checks are skipped when no same-pad chord is in reach, with the same answer | T3 | T3 | A3.4 |
| No failure branch: `forced_sp_points` no longer throws for order | G6 | T4 | A4.1 |
| The engine's error becomes a short reading | The rule, answer 3 | T4, T3 | A4.2, A3.5 |
| The schedule's refusal stays as a guard, and a safe path does not reach it | The rule, answer 3 | M3 | M3's count of same-pad refusals with `--safe-paths` at 5000%: none, or reported |
| Speed: both times shown to the user before merge | G7 | M2 | M2's log line |
| The user sees before and after text before merge | G8 | M3 | M3's table filled from a real chart, and the user's yes |
| Agents never build or run the built tests | G9 | all | each brief; M1 and M2 are the main session's |
| The Clone Hero pages name the new owners | T5 | T5 | A5.1 |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The release figure is a sum of three numbers and holds no press time. | code | `src/core/note_window.cpp:69-71` `return scaled_anchor_ms(anchor_side_ms, ratio) + squeeze_side_ms - needed_ms;` | checked 2026-11-27 |
| P2: Short means the sum is below zero. | code | `src/core/note_window.cpp:75` `bool safe_is_short(double safe_ms) { return safe_ms < 0.0; }` | checked 2026-11-27 |
| P3: Safe paths drops an activation through `is_short()` and nothing else. | code | `src/search/engine.cpp:530-537` `if (row && row->is_short()) return true;` | checked 2026-11-27 |
| P4: The even split's lead is worked out in the tool. | code | `tools/replay_schedule.cpp:191-198` `double equal_room_lead_ms(const SqueezeGeometry& g) {` | checked 2026-11-27 |
| P5: The tool places the squeezed press at the middle of its band. | code | `tools/replay_schedule.cpp:217-233` `s.squeeze_aim_ms = band_middle_ms(s.squeeze_band) - g.squeeze_ms;` | checked 2026-11-27 |
| P6: The schedule floors the lead at zero. | code | `tools/replay_schedule.cpp:274` `const double chosen = std::max(0.0, lead);` | checked 2026-11-27 |
| P7: The tool builds a squeeze's geometry from the engine's record and the chord list. | code | `tools/replay_schedule.cpp:925-939` `g.anchor_tick = act.end_anchor_tick(*own_step);` | checked 2026-11-27 |
| P8: `forced_sp_points` throws when a forced chord is the squeezed-out chord. | code | `src/core/scoring.cpp:223-226` `throw std::logic_error("forced_sp_points: the chord at tick " +` | checked 2026-11-27 |
| P9: One core function says whether two notes share a pad. | code | `src/core/pad_order.cpp:10` `bool same_pad(const ChordNote& a, const ChordNote& b) { return lane_bit(a) == lane_bit(b); }` | checked 2026-11-27 |
| P10: The tag prints the sum's size and the word from `is_short`. | code | `src/app/path_view.cpp:249` `v.tag = format_ms(std::fabs(row.safe_ms)) + (v.is_short ? " short" : " safe");` | checked 2026-11-27 |
| P11: On one pad a later note cannot be hit while an earlier one is unhit. | data | `TM-50` `So on one pad a later note cannot be hit while an earlier note is still unhit` | checked 2026-11-27 |
| P12: A press is valid up to and including the window end. | data | `TM-25` `a press is valid up to and including the window end` | checked 2026-11-27 |
| P13: The window runs in real time at every speed, so at 5000% windows overlap many notes. | data | `TM-43` `At any playback speed the hit window runs in real time.` | checked 2026-11-27 |
| P14: A hit judged past the end is paid without Star Power. | data | `SP-29` `So a hit judged in a frame past the end is paid without Star Power.` | checked 2026-11-27 |
| P15: The user's words on the tag are safe at zero or more and short below zero. The line sits under `## Unconfirmed` (heading at line 104), so it is the user's typed words but not a filed ruling. | code | `docs/agents/rulings/ui-and-display.md:109` `xx ms safe >=0 ms, xx ms short <0ms` | checked 2026-11-27 (reviewer read the heading) |
| P16: `hydra_replay` takes `--speed` and `--safe-paths`. | code | `tools/replay.cpp:895-896` `else if (k == "--safe-paths") a.safe_paths = true;` | checked 2026-11-27 |
| P17: The tool's walk back stops at the widest window side. | code | `tools/replay_schedule.cpp:432-442` `const double widest_side = window_side_ms(std::nullopt, std::nullopt);` | checked 2026-11-27 |
| P18: The engine builds its chord list from the song only when Safe paths is on. | code | `src/search/engine.cpp:626` `if (safe_paths_) chords_ = chord_times(graph_.song());` | checked 2026-11-27 |
| P19: A test expects the throw today. | code | `tests/test_squeeze_pad_order.cpp:374-377` `CHECK_THROWS_AS(` | checked 2026-11-27 |
| P20: The rule's words and the three answers are the user's. They were found in the two sessions' transcripts by search, and in no rulings file or card. | unchecked | `docs/agents/rulings/ui-and-display.md` was read while searching; the two transcripts only report the words | question 1 |
| P21: The base does the 98-chart 5000% Safe paths run in about 2.3 s. The brief reports it; no file holds it. | unchecked | `tools/replay.cpp` was read while searching for a record of the timing | M2 |
| P22: Every production caller of `squeeze_window_ends` has the song's timing in reach: the engine (`graph_.timing()`, `src/search/engine.cpp:1556`), the tool (`tools/replay_schedule.cpp:862` `const SongTiming& timing = song.timing();`) and the Paths tab (`src/app/path_view.cpp:278` `const SongTiming* timing`, which may be null, as `:299` tests it). | code | the three lines named | checked 2026-11-27 (reviewer) |
| P26: Tests call `squeeze_window_ends` with three arguments: `tests/test_replay_schedule.cpp:843,874,2568`, and the calls in `test_note_window.cpp`, `test_activation_rows.cpp`, `test_engine_sweeps.cpp`. | code | `grep -rn "squeeze_window_ends(" tests` | checked 2026-11-27 (reviewer) |
| P27: `testdata/input` holds 98 charts. | code | 98 `song.ini` files under `testdata/input` | checked 2026-11-27 (reviewer) |
| P28: `hydra_replay` has the `dump` and `schedule` commands. | code | `tools/replay.cpp:931,933` `if (a.command == "dump")` / `"schedule"` | checked 2026-11-27 (reviewer) |
| P29: A squeeze that needs no timing is told by `SPSqueeze::needs_no_timing`. | code | `src/core/model.h:464` `bool needs_no_timing() const { return !timing_needs_hitting(difficulty()); }` | checked 2026-11-27 (reviewer) |
| P23: The case `forced_sp_points` throws on cannot come out of a real search. Only a comment says so. | unchecked | `src/core/scoring.cpp:220-222` holds the comment | T4 |
| P24: Core already moves an end for a lead on the anchor. | code | `src/core/squeeze_rating.h:175-176` `double end_at_lead_ms(int64_t anchor_tick, int64_t end_tick, Press press, double lead_ms,` | checked 2026-11-27 |
| P25: Core sources are listed by name in the build file. | code | `CMakeLists.txt:332-333` `src/core/pad_order.cpp` | checked 2026-11-27 |
