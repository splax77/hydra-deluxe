# Plan: a squeeze-in pays the notes it has to be hit after

Status: draft for review. No work starts before the user's yes (agent rule 3).
Task id of this plan: SQ-SAMEPAD-PLAN. Written 2026-11-25.

## What the user asked for

Hydra should score a squeeze the way Clone Hero does when the squeeze press has to come before earlier notes on the same pad.

The user's words, all typed on 2026-11-25. None is filed under `docs/agents/rulings/` yet and no session card holds them yet, so they are session quotes, not rulings (Premise map row P23).

- Session local_5f228e90-7962-415d-a99e-b8b090878876: "you can't just hit notes out of order like that".
- The same session: "so this is just a weird quirk of 5000% speedups then, not something that would ever happen in a normal chart. for this run allow that kind of overage and create a handoff so another session can plan the fix. i want to do a real run."
- Session 20b4e679-ef09-4341-b3d4-be4a0b04d776, on whether to stop offering such squeezes instead: "the whole point of this session is that the squeeze is possible and hydra's score is wrong. why is this even a question?"

So the direction is settled. The squeeze stays offered. Hydra pays the earlier same-pad notes the way the game does. This plan never proposes dropping the squeeze.

## What is wrong today, in plain words

A squeeze-in is a Star Power phrase whose last note sits just after Star Power would run out. The player hits that note early, while Star Power is still on, and the phrase's bar keeps Star Power going.

Hydra decides which notes Star Power doubles by one test: is the note's chart time at or before the Star Power end (`paid_by_sp_walk` in `src/core/backend_value.h`, row P7). After a squeeze-in, the end it tests against is the moved end, one bar's worth past the old end (row P8).

At a normal tempo the moved end lands far past the squeezed note, so every note between the old end and the squeezed note is doubled, and Hydra and the game agree. At a very high song speed one bar is only a few ms long. The moved end can then land before the squeezed note (row P9). Hydra then pays the squeezed note, and the notes just before it, single.

The game cannot do that. A press on a pad goes to the earliest unhit note on that pad whose window holds it (TM-50, row P1). And a chord whose window has not opened yet stops the game's walk before any later chord is even considered (row P2). So before the squeeze press can hit the squeezed note, every earlier note on the same pad is already hit. Those hits happen before the squeeze press, the squeeze press happens while Star Power is on, and the game doubles a hit by whether Star Power is on when it is judged (SP-29, row P5). So the game doubles all of them. Hydra's score is too low by exactly those notes.

The case that showed it, as reported and not yet remade (rows P20 to P22): Hail The Sun - Discography (2025), Pro Drums Expert, Song speed 5000% with Safe paths. Five kicks, chords 2617 to 2621, sit 1.6 ms apart. Activation 10 squeezes in on chord 2621. The moved end is reported to land before all five kicks, so Hydra pays all five single. Live steps LS-D1 and LS-D2 remake these numbers before anything is built on them.

## The fix, in plain words

Hydra gets one new rule, in `src/core`, taken from the game: **on one pad, notes are always hit in chart order.** From it, one new answer: for a squeeze-in whose note sits after the Star Power end, the squeezed note and every earlier note on its pads that also sits after that end are hit while Star Power is on, so Star Power pays them.

Three places pay notes today and all three call the same owner (`core::backend_row_value`): the path search, the replay that prices each chord, and the Backend timings table. All three get the new pay through one shared function, so no screen can disagree with the engine.

The pay is per note, not per chord. Chord 2618 is reported as a kick and a Blue note. Only its kick shares a pad with the squeezed kick, so only its kick is forced early. The game judges each note of a chord on its own pad (row P1), so Hydra pays only the notes on the squeezed note's pads.

Nothing about which squeezes are offered, how hard a squeeze is, or where Star Power ends changes. There is still one Star Power end.

## What changes at 100% speed

Read from the code, not measured. The new pay adds something only when a note the squeeze drags sits after the moved end. That needs the moved end to land at or before the squeezed note, which the graph already tests in one place (`sqin_end_by_phrase`, row P9). Its comment says that is "Only possible when 500 ms spans more than one SP bar". The 500 ms is the squeeze horizon (row P24).

So at 100% the score changes only on a chart whose tempo is fast enough to fit a whole Star Power bar inside 500 ms. The comment adds "no library chart is that fast"; a comment is not a source, so that half is row P21, `unchecked`. Task T2's test checks it on the checked-in corpus, and LS-D2 checks it on the Discography chart. This plan does not claim the user's whole library holds no such chart: only a whole-library run could, and nobody runs one without the user's yes in chat (agent rule 8).

## What the user will see (agent rule 11)

Every screen and tool that reads the changed value, with its text on the Discography chart at 5000%. Where the text needs a build to know, the plan says which live step reads it. No figure below is invented.

The path's score. The Paths tab's path list, the library's score column and the stored record all read the path's total. `hydra_replay dump` writes the same number as `total` (row P12). Before: read by LS-D1. After: read by LS-A1. The after number is higher than the before number by the Star Power points of the dragged notes, and LS-A1 checks that sum against the replay's own per-chord figures.

The Preview. Its score line and multiplier disc read each chord's running score and shown multiplier from the replay (rows P11 and P18b). Before, on chords 2617 to 2621: the disc shows the combo multiplier, not doubled. After: doubled on each. For chord 2618 the disc doubles although only its kick is paid, the same way a partly paid squeezed-out chord already reads (row P7). Exact disc text: LS-G1 before, LS-A2 after.

The Backend timings table on the Paths tab. Each row's Points cell is `core::backend_row_value` called by `src/app/path_view.cpp` (row P16). Before: the five kicks, if they are rows of activation 10, show 0 points. After: each shows what the engine paid it. The row's Rating cell is Question 2 below. Exact text: LS-G1 before, LS-A2 after.

`hydra_replay score` and `hydra_replay schedule`. Both print each chord's `paid_by` list, the windows that paid it (row P11). Before: empty for the five kicks, as reported (row P20). After: each names activation 10's window.

The stored record. A saved result at this speed holds the old total until it is re-analysed. That is the version stamp, Question 1 below.

Screens the scout left unread, now read. `app::fill_saved_hardest` (`src/app/saved_figure_fill.cpp`) fills the saved hardest timing of old rows by replaying their stored paths. The part read (row P18) touches no Star Power pay. Its helper `replayed_figures` was not opened, so that half is row P18a, settled by T0. `tools/replay_json.cpp` writes and reads the dump and adds no pay rule of its own (row P12). `tools/replay.cpp` owns only the commands (row P13). `src/ui/details_panel.cpp` and `src/ui/paths_tab.cpp` were not opened by this planner; they are row P18b, settled by T0 before any executor starts.

## Questions for the user

### 1. Saved results: mark every saved result stale, or leave them

The fix changes what a fresh analysis computes, so `src/store/stored_versions.h` says the results stamp must move (row P15). The stamp is one string for every chart at every speed. Moving it marks every saved result in the library Stale and asks for re-analysis, including every chart at 100%, where the code says the score does not change unless a Star Power bar fits inside 500 ms.

Real example: Hail The Sun - Discography (2025) at 5000% needs re-analysis, because its total goes up. A chart analysed at 100% would be marked Stale too, with the same score after re-analysis.

The two sides are the file's own rule ("BUMP IT ... whenever analysis output changes") and the cost of a whole-library re-analysis. The plan follows the file's rule unless you say otherwise. This is asked because the re-analysis is a visible effect your words did not ask for (agent rule 12).

### 2. The Backend timings row of a note the squeeze already pays

After the fix, a kick such as chord 2620 is a row of the Backend timings table that the engine pays in full, because the squeeze-in on chord 2621 forces it early. Today that row's Rating cell reads the timing the player would need to win it by hitting it early. After the fix the points are already won. No engine value says what that cell should read for such a row.

What should that row's Rating cell say? LS-G1 captures today's exact text for chords 2617 to 2621 so you see the real row before answering. Until you answer, T2 leaves the Rating cell as it is and changes only the Points cell.

## Owner map

Copied unchanged from the scout.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: How hard is a squeeze, meaning how many ms its note sits from the Star Power end (its offset and difficulty)? | `SqueezeChoice::timing`, set by `offset_from_sp_end(c->timecode.ms(), end.ms())` in `ScoreGraph::add_deact_edge` (`src/search/graph.cpp` line 443). Then `SPSqueeze::offset_ms` and `SPSqueeze::difficulty()` (`src/core/model.h` lines 431-437), through `squeeze_difficulty` (line 302) | `graph.h` line 130: "The chord's ms minus the SP end's ms: what the search ranks by and the record shows." `model.h` line 299: "How hard a squeeze is, in ms: a SqIn's offset, or a SqOut's offset negated." | found |
| O2: Which way is each squeeze note pressed, early or late, and how far does its anchor move the end? | `squeeze_presses(const SPSqueeze&)` (`src/core/note_window.cpp` line 82, declared `note_window.h` line 116). The multiplier comes from `squeeze_multiplier` (`src/core/squeeze_rating.h` line 175) | `note_window.h` line 99: "A squeeze's two notes are each pressed off their chart time, one early and one late. This is the one owner of which way each goes." | found |
| O3: Which notes does a squeeze or an activation pay inside Star Power, and which outside? | Two halves. By chord position against the end: `core::backend_row_value`, `core::paid_by_sp` and `core::sqout_position` (`src/core/backend_value.h` lines 18, 45, 63). By gem within the squeezed-out chord: `sqout_pays_outside` and `sqout_late_notes` (`src/core/scoring.cpp` lines 30-40). The search (`src/search/engine.cpp` lines 1300-1311) and the replay (`src/core/replay.cpp` lines 171-181) both call the first half. | `backend_value.h` line 26: "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node), before any backend pricing happens." `scoring.cpp` line 27: "which notes the game pays outside Star Power when a chord is squeezed out. FirstNote takes note 0 only; WholeChord takes every note." | split (one is chord-level, one is gem-level; neither claims the other's half) |
| O4: Is a hit judged against the Star Power end by its judge time or by its chart time? | `core::paid_by_sp_walk(offset_ms)` (ms, `backend_value.h` line 28) and `core::after_sp_end(tick, end_tick)` (tick, line 34). No judge-time model exists. | SP-29's Hydra line: "no frame model: Hydra pays a note by its chart time against one end (`paid_by_sp_walk`...)". `backend_value.h` line 31: after_sp_end "agrees with paid_by_sp_walk wherever time runs forwards". | split (same question asked in ms and in ticks; the file says they agree). It is chart time only, never judge time, so the question has no judge-time answer in the engine. |
| O5: What is a note's hit window at a given song speed? | `window_side_ms` (`src/core/note_window.h` line 51), `chord_sides_ms` (line 58) and `chord_times` (line 74, `note_window.cpp`). They hold no speed term, and the chord times they read are already played time. | `note_window.h` line 1: "The game's own per-note hit window, at 100% speed in normal mode". Line 6: the rule "is worked out here only". TM-43's Hydra line: `window_side_ms` "holds no speed term" and `chord_times` reads "played time at the song speed". | found. The header words "at 100% speed" do not say how the window behaves at another speed. TM-43's Hydra line says it runs in real time at every speed. |
| O6: Where is song speed applied to chart times, in the engine and the path search? | `Song::set_speed_percent` (`src/core/song.h` line 212), which sets `speed_ratio_`. `SongTiming::working_resolution` (`src/core/timing.h` line 300) feeds `MsIndex` (`timing.cpp` line 56). The search graph reads chord ms through `song_.timing()` (`graph.cpp` lines 57, 70). | `timing.h` line 80: "Every ms it gives is played time". `song.h` line 207 points at TM-56. TM-56's Hydra line: "so every tick-to-time and time-to-tick answer divides by the speed." | found |
| O7: Does anything account for earlier unhit notes on the same pad when a press is early (chart order on a pad)? | In `src/`, `tools/` core and the UI: no engine owner. The only code is the live-run press schedule's `far_press_refusal` (`tools/replay_schedule.cpp` line 320, declared `replay_schedule.h` line 257). It is a tool, so it is not an owner. What it does: it refuses a press whose judge range `[from_ms, to_ms]` leaves its own window, or falls inside the window of an earlier chord on one of its pads. That earlier chord must be one that still may be unhit then, either because no press is sent on that pad or because its press may be judged no earlier than this one. A refused press is written as a refusal with `refused: true`, not as a press. It walks back only while `from_ms - before.ms <= widest_side`, and a later chord's window is no reason to refuse. | `replay_schedule.cpp` line 314: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note." TM-50's Hydra line: "no owner in `src/`". | none (engine). The tool's answer is listed as the place that answers it. |
| O8: Does the path search offer a squeeze at all? | Offered phrase: `core::offered_phrase` (`src/core/sqout_chord.h` line 78), called by `Engine::deactivation_type` (`src/search/engine.cpp` line 1218). The candidates are the phrase chords within 500 ms of the end: `squeeze_window_phrases` (`sqout_chord.h` line 28) and `within_squeeze_window` / `kSqueezeWindowMs` (`src/core/model.h` lines 139-153). The user's limit is applied by `Engine::act_within_limit` (`engine.cpp` line 1376) through `SPSqueeze::within_limit` (`model.h` line 445). The safe-paths option drops a path through `Engine::judge_safe`, `act_is_unsafe` and `has_short_row` (`engine.cpp` lines 482, 1400, 1418), which ask `squeeze_window_ends` (`note_window.cpp` line 116). | `sqout_chord.h` line 55: "The phrase the SP end `sp_end` offers the running window to squeeze in or out (D36)". `model.h` line 135: "The squeeze horizon in ms. The search graph only looks this far from the SP end for a reachable squeeze". `engine.cpp` line 479: "Whether a built activation holds a row that reads short". | found, with three layers (what can be offered, the limit, the safe-paths cut). These are three different questions in one row. |
| O9: Where does a squeeze's press timing get chosen for a live run (how early or late the squeeze press goes)? | Tool only: `equal_room_lead_ms` (`tools/replay_schedule.cpp` line 118). It splits the room between the anchor press and the squeeze press with the stored ratio (`anchor_end_shift_ms`, line 104). The engine owns only the squeeze's size (O1) and the safe sum (`squeeze_safe_ms`, `note_window.h` line 88). | `replay_schedule.cpp` line 109: "Equal room: both presses of a squeeze keep the same room, the user's 'it can be split equally'." `replay_schedule.h` line 141: "Whether the squeeze fits is not the split's question: the file's 'feasible' is Hydra's safe sum (`squeeze_window_ends` in core/note_window.h)." | found (tool answers it; engine's safe sum answers whether it fits) |
| O10: Which screens and tools read a squeeze's result (score, paid notes, squeeze labels)? | Engine record: `Activation::sqinouts` (`model.h` line 635). Screens: `src/app/path_view.cpp` (`squeeze_sentences`, `squeeze_windows`, and `core::backend_row_value` at line 446), shown in `src/ui/paths_tab.cpp` lines 547-683. `src/ui/details_panel.cpp` and `src/ui/library_jobs.cpp` match my pattern, and `library_jobs.cpp` line 210 calls `app::fill_saved_hardest`, which I did not read. Badge and label text in `src/core/model.cpp` lines 512-568. Stored: `src/store/record_store.cpp` line 642. Tools: `tools/replay.cpp`, `tools/replay_json.cpp`, `tools/replay_schedule.cpp`, `tools/replay_schedule.h`. Paid-note replay: `src/core/replay.cpp` lines 150-189. | `replay.cpp` line 153: "How many activations pay this chord's doubling, asked of the shared rule core::paid_by_sp (decision D2)." | found |

### How this plan uses the rows

O7 is `none` for the engine, and the user has settled that the fix itself fills it. The new owner states the game's rule from TM-50 and the game's listing (rows P1 and P2), never from `far_press_refusal`, because a tool is never a source (agent rule 15).

O3 is `split`, so the plan names both halves. The chord half (`core::backend_row_value`) is called as it is; no condition is added to it. The new pay sits beside it, in one function all three callers use (task T2). The gem half (`sqout_pays_outside`) is not used: it answers which notes a squeezed-out chord loses, which is not this question.

O4 is used as it is. Hydra keeps one end and no judge clock. The new rule needs no press time: it follows from chart order alone (see "The rule the new owner states").

O1, O2, O5, O6, O8 and O9 are not changed. O10 is the list rule 11 above starts from.

### Rows this plan needs and the map lacks

The planner may not fill a row itself (`docs/agents/owner-map.md`, "What the planner may do with the map"). Two questions the fix needs have no row. Task T0 is the scout run that returns them. A row that comes back `none` stops the work and goes to the user.

- O11: Which pad is a note on, so that two notes can be said to share a pad? In Pro Drums a cymbal and a tom of one colour are different pads in the game. The tool keeps its own pair of colour and cymbal (row P17), and a tool is not an owner.
- O12: How many Star Power points is one note of a chord worth? `category_scores` in `src/core/scoring.cpp` works a per-note share out (row P14), but O3's words claim only the squeeze-out rule for that file.

## The rule the new owner states

On one pad, the game never hits a later note while an earlier note is still unjudged. Two facts give it.

First, when the earlier note's window holds the press, the press goes to the earlier note (TM-50, row P1).

Second, when the earlier note's window has not opened yet, the later chord is not yet in the list the press handler walks. The base update walks the chart in order and leaves the walk at the first chord whose window has not opened (row P2). So the later note cannot be hit at all until the earlier note's window opens, and then the first fact applies.

One exception is not read. The walk carries on past an unopened chord when one of two flag bits is set on it and it is within a multiple of the window (rows P2 and P3). What those bits mean is row P4, `unchecked`. T0 reads it. If an ordinary drum note can carry either bit, the rule above has a hole, T1 does not start, and the hole goes to the user.

From the rule, the answer the engine needs. A squeeze-in on a note after the Star Power end is hit while Star Power is on; that is what a squeeze-in is. Every earlier note on its pads is hit before it. So each such note is hit while Star Power is on, and the game doubles it (SP-29, row P5). Notes at or before the end are doubled already. So the new pay covers exactly: the squeezed note's chord, and each earlier note on one of its pads, where the note sits after the activation's final Star Power end.

The final end is used, not the end the squeeze was offered at, because a later squeeze-in on the same activation can move the end past these notes. Then the existing pay covers them and the new pay must add nothing. The engine therefore settles the new pay where the activation ends (`Engine::create_deactivated_path`, row P10), not where the squeeze is taken.

## Global constraints

Each one has a home in a task and a row in the Promise map.

- G1: One Star Power end. No task adds a second end or a judge clock.
- G2: No existing owner gains a condition. `backend_row_value`, `paid_by_sp`, `paid_by_sp_walk`, `after_sp_end`, `offered_phrase` and `squeeze_presses` keep their bodies.
- G3: The search's score for a path equals the replay's total for that path, on every path.
- G4: One window never pays one note twice. Where `core::paid_by_sp` already pays a chord from a window, the new pay adds nothing for that chord from that window.
- G5: Which squeezes are offered does not change. Every path the search returned before, with the same activations and squeezes, is still a valid path after.
- G6: Agents build nothing and run no test that needs a build (agent rule 14).

## Tasks

Executors run on Opus. T0 is a read-only scout on Sonnet. Each executor works on its own branch in its own worktree, cut from main by hand.

### T0: scout the two missing rows and the unread facts

Read-only. Owns no file; it returns a report. It returns owner-map rows O11 and O12 in the map's four columns. It reads what sets the two flag bits of row P4 (note `+0x7c` bits 0x10 and 0x40) from the game's listings under `docs/clone-hero/code/` and `docs/audit/`, and says whether an ordinary drum note can carry either. It opens `replayed_figures` in `src/app/saved_figure_fill.cpp`, `src/ui/details_panel.cpp`, `src/ui/paths_tab.cpp` and `src/app/preview_view.cpp`, and lists each place that shows a chord's Star Power pay, a path's score or a backend row's points (rows P18a and P18b). It names the `hydra` MCP calls or the settings keys that set Song speed 5000% and Safe paths for a window run (row P29).

Acceptance: the report holds O11 and O12 with each owner's own words quoted; a yes or no on the flag bits with the listing lines; the list of display places with file and line; and the calls for P29. A `none` row, or a yes on the flag bits, is reported as a stop.

Builds needed: none.

### T1: the chart-order owner in core

Waits for: T0 (rows O11, O12 and P4).

Owns `src/core/pad_order.h`, `src/core/pad_order.cpp` (new), `tests/test_pad_order.cpp` (new) and the two build lists that name sources and tests. It adds no pay and touches no caller.

It adds the one statement of the rule, with a comment that points at TM-50 and says why the rule exists, without restating what TM-50 says. It adds one function that answers: for a chord and a tick, which earlier notes share a pad with one of the chord's notes and sit after that tick. Its inputs are the song's chords in chart order, which `chord_times` already builds (row P25). It asks O11's owner whether two notes share a pad and writes no pad test of its own. The signature is fixed here so T2 can be written beside it:

`std::vector<PadOrderNote> hit_before(const ChordTimes& chords, int chord_place, int64_t after_tick);`

Each `PadOrderNote` names a chord's place in the list and one note's place in that chord. The squeezed chord's own notes are not in the list; the caller adds the chord itself.

Tests, each feeding a chart the test writes for the real parser and calling `hit_before`:
- A chart with five kicks in a row, one of them with a Blue note: for the last kick, every earlier kick after the tick is returned, and the Blue note is not.
- A yellow cymbal before a yellow tom in Pro Drums: answered as O11's owner answers it, checked by calling that owner, never by a typed table.
- A note at or before `after_tick` is never returned, and a note after the chord is never returned.
- A chord with two pads returns earlier notes on either pad.

Acceptance: the four tests above; G2 for this task is met because no existing file's function body changes.

Builds needed: `hydra_tests`.

### T2: pay the dragged notes, once, in the search, the replay and the table

Waits for: T0 (rows O11 and O12). Written beside T1 against the signature above; merged after it.

Owns `src/core/backend_value.h`, `src/search/graph.h`, `src/search/graph.cpp`, `src/search/engine.cpp`, `src/search/engine.h`, `src/core/replay.cpp`, `src/core/replay.h`, `src/app/path_view.cpp`, `src/store/stored_versions.h` (only if Question 1 says move the stamp) and `tests/test_squeeze_pad_order.cpp` (new).

What it does, in order. It adds one function in `backend_value.h` that says what a window pays a chord in all: what `backend_row_value` says, plus the dragged notes' Star Power points when `paid_by_sp` pays the chord nothing from that window (G4). The dragged notes come from T1's `hit_before`, asked with the activation's final end tick, for each squeezed-in chord of the activation that sits after that end (`core::after_sp_end`, called as it is). Each note's points come from O12's owner. The search calls the new function where an activation ends (`create_deactivated_path`, row P10), reading the squeezed-in chords from the activation's own end steps. The replay calls it in its pay loop (row P11) and reads the squeezed-in chords from `ReplayWindow::sqin_ticks`, which exists and is not read by `replay_path` today (row P11). The Backend table's Points cell calls it in place of its direct `backend_row_value` call (row P16). No caller adds the two parts itself.

The Rating cell is not changed (Question 2). If Question 1 says move the stamp, the task moves `kResultsStamp` to the value the main session names in the brief, and shrinks `accepted` to it.

Tests, each on a chart the test writes at a tempo fast enough that a squeeze-in's moved end lands before its chord, run through the real parser, search and replay:
- The search returns a path with that squeeze-in, and the replay marks the squeezed chord and each earlier same-pad note after the end as paid by that activation's window (`paid_by` names it). A note on another pad in one of those chords is not paid. This fails if the pay is dropped, and fails if it is paid by chord instead of by note.
- G3: on every path the search returns for that chart, the path's total equals the replay's final total. Checked on the written chart and on every chart in `testdata/input` at 100%.
- G4: a dragged note that also sits inside the leeway of the final end is paid once. The test builds that case and checks the chord's Star Power points equal one doubling, by calling the scoring owner.
- A second squeeze-in that moves the end past the dragged notes: the new pay adds nothing, and G3 still holds.
- G5 and the 100% promise: for every chart in `testdata/input` at 100%, every path's activations, squeezes and total are what the search returns with the new pay switched off inside the test's own call (the test asks the new function for each path's added points and requires zero wherever no squeezed-in chord sits after its final end). No total is typed in.
- The Backend table: for the written chart, each row's Points text equals the new function's answer for that row, read from the engine's record.
- G1 and G2: the reviewer reads the diff and confirms no body of the six named owners changed and no second end exists; the Promise map names this as a review check, because no test can show a function was not edited.

Builds needed: `hydra_tests`, `hydra_replay`, `hydra` (the GUI, for LS-A2).

### T3: the press schedule asks the new owner which notes share a pad

Waits for: T1 merged, and `claude/schedule-refusal-fixes` merged to main (row P26). It is not this plan's branch and this plan changes nothing on it.

Owns `tools/replay_schedule.cpp`, `tools/replay_schedule.h` and `tests/test_replay_schedule.cpp`.

How the two pieces of work meet. The schedule work makes the live run's presses legal: it sends the earlier same-pad notes early and lists each note it moves inside Star Power, so the run's score may beat Hydra's by those notes. After T2, the engine pays those same notes itself, so on a path searched with the fix that list should be empty for this kind of case. `far_press_refusal` stays in the tool, because it answers a different question: whether one press, with a judge range the schedule chose, is safe. The engine has no press times (O4, O9). What moves is its copy of "these two notes share a pad": after T3 it asks O11's owner through `pad_order.h`.

Tests: the schedule's existing same-pad tests still pass unchanged; one new test checks, on T2's written chart, that every note the schedule would move inside Star Power for a squeeze-in is a note the replay's `paid_by` already names.

Builds needed: `hydra_tests`, `hydra_replay`.

### T4: the Clone Hero pages and the record of the user's words

Waits for: T2 merged.

Owns `docs/clone-hero/03-timing.md` and `docs/clone-hero/05-star-power.md`. It rewrites TM-50's `Hydra:` line to name the new owner in place of "no owner in `src/`", adds the base update's unopened-window exit to TM-50's rule text with the listing lines (row P2) and T0's finding on the flag bits, and adds one sentence to SP-29's `Hydra:` line naming the new pay. It changes no label. The main session writes this session's card with the three quotes before merge, so row P23 has a file to cite; that is the main session's step, named here so it is not lost.

Acceptance: every backticked Hydra name on the two pages exists in the code (the pages' own check, `docs/clone-hero/README.md`, "How the pages are checked"). This plan file leaves the repo in the merge that finishes the work.

Builds needed: none.

## Waves and builds

Wave 0, no code: T0, and the live steps LS-B1 to LS-D2 and LS-G1 on main as it is. One build of main's `hydra_replay` and GUI.

Wave 1: T1 and T2 in parallel, one reviewer each, then one build of the joined tree for `hydra_tests`, `hydra_replay` and the GUI. LS-A1 and LS-A2 run on that build.

Wave 2: T3 and T4 in parallel, once their waits clear. One build for T3.

Three builds in all.

## The live steps

The main session runs these. None starts the game. Each result is saved under `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-25\squeeze-same-pad\<step id>\`.

The chart is `C:\Clone Hero\songs\Misc Downloads\Hail The Sun - Discography (2025)\notes.mid` (row P19).

### LS-B1: get a build pass

Calls: `hydra_build_pass` (never tried)

Stop: one try. If the pass is refused, report the refusal text.

### LS-B2: build main's replay tool and GUI

Calls: `build_cpp.ps1` (never tried)

The command is `.\build_cpp.ps1 -Target hydra_replay`, then the GUI target, under LS-B1's pass. Stop: one build; on failure report the first error.

### LS-D1: remake the 5000% path

Calls: `hydra_replay dump` (never tried)

Command: `build-cpp\Release\hydra_replay.exe dump --chart "C:\Clone Hero\songs\Misc Downloads\Hail The Sun - Discography (2025)\notes.mid" --speed 5000 --safe-paths --pretty --out <step folder>\dump-5000.json`. The dump's other settings are the tool's defaults.

Pass line: the file holds a path whose activation at index 10 lists a `sqin_ticks` entry after its `deact_tick`. Read from it and record: path 0's `total`; activation 10's `deact_tick`, `sqinouts` and `sqin_ticks`. This settles rows P20 and P22 only together with LS-D1b. If activation 10 holds no such squeeze, stop and report: the reported case did not remake, and nothing is built on it.

### LS-D1b: price each chord of that path

Calls: `hydra_replay score` (never tried), with `--path` LS-D1's file (seen: LS-D1's passing run)

Command: `build-cpp\Release\hydra_replay.exe score --chart <the chart> --path <step folder of LS-D1>\dump-5000.json --index 0 --speed 5000 --safe-paths --pretty --out <step folder>\score-5000.json`.

Pass line: record chords 2617 to 2621's `ms`, notes and `paid_by`. Rows P20 and P22 are settled as true or false by these values. Stop: one run.

### LS-D2: the same path at 100%

Calls: `hydra_replay dump` at 100% (never tried)

The LS-D1 command without `--speed 5000`, to `dump-100.json`.

Pass line: on every path in the file, no activation has a `sqin_ticks` entry after its `deact_tick`. This settles row P21 for this chart only. A hit is reported, not hidden: it means the fix changes this chart at 100% too.

### LS-G1: today's screen text at 5000%

Waits for: T0 (row P29 names the calls that set the speed).

Calls: `hydra_start` in window mode (never tried)

This step only starts the window on the snapshot library with the settings row P29 names. The reads are LS-G2.

### LS-G2: read the Paths tab and the Preview

Calls: `hydra_start` (seen: LS-G1's passing run), `hydra_open_song` (never tried), `hydra_text` (seen: T0 names a prior run, else this step is split again before it runs)

Reach the song by its exact title, never by scrolling. Record the Backend timings rows of activation 10 and the Preview's disc text at chords 2617 to 2621. This is the "before" of rule 11.

### LS-A1: the 5000% path after the fix

Calls: `hydra_replay dump` (seen: LS-D1's passing run), `hydra_replay score` (seen: LS-D1b's passing run)

Run on Wave 1's build. Pass line: chords 2617 to 2621 each list activation 10's window in `paid_by`; the path's `total` minus LS-D1's `total` equals the sum, over the dragged notes, of the Star Power points the score file itself gives them. A path that differs from LS-D1's in its activations is reported: the search may now prefer another path, which is allowed, and the comparison then uses the new path's own chords.

### LS-A2: the screen text after the fix

Calls: `hydra_start` (seen: LS-G1's passing run), `hydra_open_song` (seen: LS-G2's passing run), `hydra_text` (seen: LS-G2's passing run)

The "after" of rule 11, read from the same places as LS-G2.

## Out of scope, for the user to approve

- Whether a squeeze is possible at all when an earlier chord's window has not opened by the Star Power end. Row P2's fact bears on it. The user's words keep the squeeze offered, so this plan does not touch the safe sum or the offer.
- The frame-rate difference SP-29 records. Unchanged.
- Hitting a dragged chord's other notes early by choice (chord 2618's Blue note). The plan pays only what the game forces.
- A whole-library check that no chart changes at 100%.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The squeeze stays offered (G5) | "Global constraints", G5 | T2 | T2's corpus test: every path's activations and squeezes are unchanged at 100%; the written-chart test requires the squeeze-in path to be returned |
| The squeezed chord and each earlier same-pad note after the final end are paid inside | "The rule the new owner states" | T2 | T2's first test (`paid_by` names the window for each); LS-A1's pass line on the real chart |
| Pay is per note, not per chord | "The fix, in plain words" | T1, T2 | T1's Blue-note test; T2's first test fails if a note on another pad is paid |
| A cymbal and a tom are told apart as O11's owner says | T1 | T1 | T1's second test, which calls that owner |
| Notes at or before the tick, or after the chord, are never returned | T1 | T1 | T1's third test |
| One window never pays a note twice (G4) | "Global constraints", G4 | T2 | T2's leeway test |
| A later squeeze-in that moves the end past the notes adds nothing | "The rule the new owner states" | T2 | T2's second-squeeze test |
| The search's score equals the replay's total (G3) | "Global constraints", G3 | T2 | T2's G3 test on the written chart and the corpus |
| Search, replay and table call one function; no caller adds the parts | "The fix, in plain words" | T2 | T2's table test (Points text equals the function's answer); reviewer reads the three call sites |
| Nothing changes at 100% unless a moved end lands at or before its chord | "What changes at 100% speed" | T2 | T2's corpus test requires zero added points wherever no squeezed-in chord sits after its final end; LS-D2 for the named chart |
| One Star Power end, no judge clock (G1) | "Global constraints", G1 | T2 | review check: the diff adds no end and no clock; named as a reviewer read because no test shows an absence |
| No existing owner gains a condition (G2) | "Global constraints", G2 | T1, T2 | review check: the six named bodies are unchanged in the diff |
| The rule is stated from TM-50 and the listing, never from the tool | "How this plan uses the rows" | T1 | reviewer reads `pad_order.h`'s comment and source |
| The flag-bit exception is settled before T1 starts | "The rule the new owner states" | T0 | T0's acceptance: a yes or no with listing lines; T1's `Waits for:` line |
| Rows O11 and O12 come from a scout, not the planner | "Rows this plan needs" | T0 | T0's acceptance; T1 and T2's `Waits for:` lines |
| The Rating cell is unchanged until Question 2 is answered | Question 2 | T2 | T2's diff leaves `backend_row_timing` and the rating code untouched (reviewer read) |
| The results stamp moves only as Question 1 is answered | Question 1 | T2 | T2's diff of `stored_versions.h` matches the answer; the file's own `static_assert` holds |
| The tool's pad test becomes the core owner's | T3 | T3 | T3's existing same-pad tests pass unchanged; reviewer reads that the tool's own pad compare is gone |
| Notes the schedule would move inside are notes the engine already pays | T3 | T3 | T3's new test on T2's chart |
| TM-50 and SP-29 name the new owner | T4 | T4 | the pages' name check |
| Every rule-11 text is read from a real run, never typed | "What the user will see" | LS-D1, LS-D1b, LS-G2, LS-A1, LS-A2 | each step's pass line |
| The reported numbers are remade before use | "What is wrong today" | LS-D1, LS-D1b, LS-D2 | their pass lines; a miss stops the work |
| Agents build nothing (G6) | "Global constraints", G6 | every task | each task's "Builds needed" names the main session's targets; the build hook refuses agents |
| The plan leaves the repo when the work is finished | T4 | T4 | the finishing merge removes this file |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: A press inside the windows of two unhit notes on one pad goes to the earlier note; the handler walks each chord's notes in turn and a note takes the press when one of its pads is pressed. | data | `TM-50` | checked 2026-11-25, block read whole |
| P2: In the base update's walk, a chord whose time minus the clock is above the front side jumps out of the append path; from there the walk is left unless one of two getters is true and the chord is within a multiple of the side, and the loop's own exit goes to the same place. | code | `docs/audit/drum-lanes/play/f20f5810_base_update.asm:88-89`, `docs/audit/drum-lanes/play/f20f5810_base_update.asm:235-259`, `docs/audit/drum-lanes/play/f20f5810_base_update.asm:147-147` | checked 2026-11-25, lines 86 to 153 and 228 to 261 read |
| P3: The two getters test note `+0x7c` bit 0x40 and bit 0x10. | code | `docs/audit/note-shuffle/scout-flag/note_getters.txt:20`, `docs/audit/note-shuffle/scout-flag/note_getters.txt:33` | checked 2026-11-25 |
| P4: No ordinary drum note carries either bit, so chart order on a pad has no exception for them. | unchecked | `docs/audit/note-shuffle/scout-flag/note_getters.txt` gives the bits and no meaning | T0 |
| P5: The game doubles a hit by whether Star Power is on at the clock it is judged at. | data | `SP-29` | checked 2026-11-25 |
| P6: The hit window is real time at every speed and chart times are the file's times divided by the speed. | data | `TM-43`, `TM-56` | checked 2026-11-25 |
| P7: Hydra pays a chord inside by chart time against one end, with a leeway; a partly paid chord reads as inside. | code | `src/core/backend_value.h:26-28`, `src/core/backend_value.h:34`, `src/core/backend_value.h:39-41`, `src/core/backend_value.h:45-50`, `src/core/backend_value.h:59-66` | checked 2026-11-25, whole file read |
| P8: A late squeeze-in's timing is its chord's ms minus the end's ms, and its moved end is stamped on the choice. | code | `src/search/graph.cpp:439-458`, `src/search/graph.h:128-143` | checked 2026-11-25 |
| P9: The graph tests in one place whether a squeeze-in's moved end lands at or before its phrase, and its comment ties that to 500 ms spanning more than one SP bar. | code | `src/search/graph.cpp:27-37` | checked 2026-11-25 |
| P10: Taking a late squeeze-in sets the path's end to the moved end, and an activation's end adds each row's `backend_row_value`. | code | `src/search/engine.cpp:1351-1353`, `src/search/engine.cpp:1295-1313` | checked 2026-11-25 |
| P11: The replay pays a chord through `paid_by_sp` against the window's end and lists the paying windows; `ReplayWindow` already holds the squeezed-in ticks and `replay_path` does not read them. | code | `src/core/replay.cpp:171-189`, `src/core/replay.h:59-64` | checked 2026-11-25 |
| P12: The dump writes each activation's `deact_tick`, `sqinouts` and `sqin_ticks`, and each path's `total`; reading a dump adds no pay rule. | code | `tools/replay_json.cpp:154-172`, `tools/replay_json.cpp:182-187`, `tools/replay_json.cpp:44-61` | checked 2026-11-25 |
| P13: `hydra_replay` has `dump`, `score` and `schedule`, each taking `--speed N` and `--safe-paths`, and `score` and `schedule` take `--path` and `--index`. | code | `tools/replay.cpp:102-121` | checked 2026-11-25 |
| P14: `category_scores` works out each note's own Star Power share. | code | `src/core/scoring.cpp:55-99` | checked 2026-11-25; whether it is the owner of that question is row O12, T0 |
| P15: The results stamp is one string for all saved results, and its rule says to move it when the engine or scoring would compute a result differently. | code | `src/store/stored_versions.h:42-55` | checked 2026-11-25 |
| P16: The Backend table's Points cell is `backend_row_value` called from the path view. | code | `src/app/path_view.cpp:443-450` | checked 2026-11-25 |
| P17: The press schedule's same-pad check works on a press's judge range and the sends, and names a pad by colour and cymbal. | code | `tools/replay_schedule.cpp:314-357` | checked 2026-11-25 |
| P18: The part of the saved-figure fill that was read loads the song, builds the graph and writes hardest figures, with no Star Power pay in it. | code | `src/app/saved_figure_fill.cpp:96-145` | checked 2026-11-25 |
| P18a: `replayed_figures` reads no chord pay that the fix changes. | unchecked | `src/app/saved_figure_fill.cpp` calls it at a line read; its body was not opened | T0 |
| P18b: The Preview, the details panel and the Paths tab show pay only through the replay's chords and the path view's rows. | unchecked | `src/app/path_view.cpp` was read in part; the three files were only searched, not opened | T0 |
| P19: The chart file's path on this machine. | code | `docs/audit/drum-lanes/play/library_all_charts_with_lanes.csv:9` | checked 2026-11-25; that the file is still there is LS-D1's first read |
| P20: At 5000% with Safe paths, chords 2617 to 2621 are five kicks about 1.6 ms apart, activation 10 squeezes in on chord 2621, and Hydra pays the four earlier kicks single. | unchecked | `tools/replay.cpp` gives the commands; no dump was opened | LS-D1b, blocks nothing (the tests write their own chart); gates the rule-11 texts shown to the user |
| P21: At 100% this chart has no squeeze-in whose chord sits after its activation's final end, and no checked-in corpus chart has one. | unchecked | `src/search/graph.cpp` holds the comment "no library chart is that fast", which is not a source | LS-D2 for this chart, blocks nothing; T2's corpus test for `testdata/input` |
| P22: Hydra pays the squeezed chord 2621 itself single today. | unchecked | `src/search/engine.cpp` shows the mechanism; no dump was opened | LS-D1b, blocks nothing |
| P23: The three quotes under "What the user asked for" are the user's words. | unchecked | `docs/agents/premise-map.md` says a quote held only in a brief has no file to cite | T4 (the main session writes the card; the row is then revised) |
| P24: The squeeze horizon is 500 ms, and a record names each squeeze's chord tick. | code | `src/core/model.h:135-153`, `src/core/model.h:733-735` | checked 2026-11-25 |
| P25: `chord_times` builds the song's chords in chart order with each one's tick, time, side and chord. | code | `src/core/note_window.h:62-74`, `src/core/note_window.cpp:51-63` | checked 2026-11-25 |
| P26: `claude/schedule-refusal-fixes` is unmerged and holds the schedule's work for the run. | unchecked | `tools/replay_schedule.cpp` on main was read; the branch was not opened by this planner | T3 (its first step reads the branch) |
| P27: A path is offered at most one phrase per Star Power end. | code | `src/search/engine.cpp:1218-1255` | checked 2026-11-25 |
| P28: A squeeze-in's squeezed note is pressed early and its anchor late, by the squeeze's kind and whether it needs timing. | code | `src/core/note_window.cpp:82-87` | checked 2026-11-25 |
| P29: Which `hydra` MCP calls or settings keys set Song speed 5000% and Safe paths for a window run. | unchecked | `docs/agents/premise-map.md` was read for the call-list shape; `docs/agents/ui-testing.md` was not opened | T0; LS-G1 and LS-G2 wait on it |
