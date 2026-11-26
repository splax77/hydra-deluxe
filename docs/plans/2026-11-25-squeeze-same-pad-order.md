# Plan: a squeeze-in pays the notes it has to be hit after

Status: draft for review. No work starts before the user's yes (agent rule 3).
Task id of this plan: SQ-SAMEPAD-PLAN. Written 2026-11-25. Revised 2026-11-26 (SQ-SAMEPAD-PLAN-2): the Stale answer, the screen's activation numbers, two more shapes of the gap, and T3 reworked around the run-tool audit.

## What the user asked for

Hydra should score a squeeze the way Clone Hero does when the squeeze press has to come before earlier notes on the same pad.

The user's words, all typed on 2026-11-25. None is filed under `docs/agents/rulings/` yet and no session card holds them yet, so they are session quotes, not rulings (Premise map row P23).

- Session local_5f228e90-7962-415d-a99e-b8b090878876: "you can't just hit notes out of order like that".
- The same session: "so this is just a weird quirk of 5000% speedups then, not something that would ever happen in a normal chart. for this run allow that kind of overage and create a handoff so another session can plan the fix. i want to do a real run."
- Session 20b4e679-ef09-4341-b3d4-be4a0b04d776, on whether to stop offering such squeezes instead: "the whole point of this session is that the squeeze is possible and hydra's score is wrong. why is this even a question?"

- The same session, 2026-11-26, on whether the fix marks every saved result Stale: "yes stale".
- The run session, 2026-11-26, on the live-run press schedule: "ill allow this for now because i want to get a run going but i really dont like that the run tool keeps piling up more and more hand written rules instead of using what hydra already has. create a handoff to audit this tool."

So the direction is settled. The squeeze stays offered. Hydra pays the earlier same-pad notes the way the game does. This plan never proposes dropping the squeeze.

### How activations are numbered here

Hydra's screen counts activations from 1 (row P39). The `hydra_replay` files count from 0: their `index` field is the activation's place in the path (row P39). So the same activation has two numbers. In this plan "activation N" always means the screen's number. A file's number is always written "file index N". The case below is activation 11 on screen, file index 10.

## What is wrong today, in plain words

A squeeze-in is a Star Power phrase whose last note sits just after Star Power would run out. The player hits that note early, while Star Power is still on, and the phrase's bar keeps Star Power going.

Hydra decides which notes Star Power doubles by one test: is the note's chart time at or before the Star Power end (`paid_by_sp_walk` in `src/core/backend_value.h`, row P7). After a squeeze-in, the end it tests against is the moved end, one bar's worth past the old end (row P8).

At a normal tempo the moved end lands far past the squeezed note, so every note between the old end and the squeezed note is doubled, and Hydra and the game agree. At a very high song speed one bar is only a few ms long. The moved end can then land before the squeezed note (row P9). Hydra then pays the squeezed note, and the notes just before it, single.

The game cannot do that. A press on a pad goes to the earliest unhit note on that pad whose window holds it (TM-50, row P1). And a chord whose window has not opened yet stops the game's walk before any later chord is even considered (row P2). So before the squeeze press can hit the squeezed note, every earlier note on the same pad is already hit. Those hits happen before the squeeze press, the squeeze press happens while Star Power is on, and the game doubles a hit by whether Star Power is on when it is judged (SP-29, row P5). So the game doubles all of them. Hydra's score is too low by exactly those notes.

One limit. A note less than the leeway after the end (3 ms by default) is already counted by `counted_without_squeeze` (row P36), so the fix adds only the notes that leeway does not already pay. Whether all five kicks sit past it is part of row P20.

The case that showed it, as reported and not yet remade (rows P20 to P22): Hail The Sun - Discography (2025), Pro Drums Expert, Song speed 5000% with Safe paths. Five kicks, chords 2617 to 2621, sit 1.6 ms apart. Activation 11 (file index 10) squeezes in on chord 2621. The moved end is reported to land before all five kicks, so Hydra pays all five single. Live steps LS-D1 and LS-D2 remake these numbers before anything is built on them.

## The fix, in plain words

Hydra gets one new rule, in `src/core`, taken from the game: **on one pad, notes are always hit in chart order.** From it, one new answer: for a squeeze-in whose note sits after the Star Power end, the squeezed note and every earlier note on its pads that also sits after that end are hit while Star Power is on, so Star Power pays them. The squeezed note itself is paid too: the squeeze press is a hit made while Star Power is on, so the game doubles it (SP-29, row P35), and the user's words ask Hydra to pay as the game does.

Three places pay notes today and all three call the same owner (`core::backend_row_value`): the path search, the replay that prices each chord, and the Backend timings table. All three get the new pay through one shared function, so no screen can disagree with the engine.

The pay is per note, not per chord. Chord 2618 is reported as a kick and a Blue note. Only its kick shares a pad with the squeezed kick, so only its kick is forced early. The game judges each note of a chord on its own pad (row P1), so Hydra pays only the notes on the squeezed note's pads.

Nothing about which squeezes are offered, how hard a squeeze is, or where Star Power ends changes. There is still one Star Power end.

## What changes at 100% speed

Read from the code, not measured. The new pay adds something only when a note the squeeze drags sits after the moved end. That needs the moved end to land at or before the squeezed note, which the graph already tests in one place (`sqin_end_by_phrase`, row P9). Its comment says that is "Only possible when 500 ms spans more than one SP bar". The 500 ms is the squeeze horizon (row P24).

So at 100% the score changes only on a chart whose tempo is fast enough to fit a whole Star Power bar inside 500 ms. The comment adds "no library chart is that fast"; a comment is not a source, so that half is row P21, `unchecked`. Task T2's test checks it on the checked-in corpus, and LS-D2 checks it on the Discography chart. This plan does not claim the user's whole library holds no such chart: only a whole-library run could, and nobody runs one without the user's yes in chat (agent rule 8).

## What the user will see (agent rule 11)

Every screen and tool that reads the changed value, with its text on the Discography chart at 5000%. Where the text needs a build to know, the plan says which live step reads it. No figure below is invented.

The path's score. The Paths tab's path list, the library's score column and the stored record all read the path's total. `hydra_replay dump` writes the same number as `total` (row P12). Before: read by LS-D1. After: read by LS-A1. The after number is higher than the before number by the Star Power points of the dragged notes, and LS-A1 checks that sum against the replay's own per-chord figures.

The Preview. Its score line and multiplier disc read each chord's running score and shown multiplier from the replay (rows P11 and P18b). Before, on chords 2617 to 2621: the disc shows the combo multiplier, not doubled. After: doubled on each. For chord 2618 the disc doubles although only its kick is paid, the same way a partly paid squeezed-out chord already reads (row P7). Exact disc text: LS-G3 before, LS-A2 after.

The Backend timings table on the Paths tab. Each row's Points cell is `core::backend_row_value` called by `src/app/path_view.cpp` (row P16). Before: the five kicks, if they are rows of activation 11, show 0 points. After: each shows what the engine paid it. Its Rating cell is the word `BackendSqueeze::summarystr` builds from `core::counted_without_squeeze`, so today a row past the leeway reads a timing tier and the tag "(uncounted)" (rows P37 and O13). After the fix a row the squeeze forces early reads as every other row the engine counts: it needs nothing, and carries no "(uncounted)" tag. That is the engine's own rule for a counted row (`backend_row_timing`, row P37), carried to these rows by task T2; it is not a choice. Exact text: LS-G3 before, LS-A2 after.

`hydra_replay score` and `hydra_replay schedule`. Both print each chord's `paid_by` list, the windows that paid it (row P11). Before: empty for the five kicks, as reported (row P20). After: each names activation 11's window (file index 10 in these files).

The stored record and the library. The fix moves the results stamp, as the user answered ("yes stale", see "Answered: saved results read Stale"). Before: a saved result reads as current. After: every saved result in the library, at every speed, reads Stale and asks for re-analysis, the file's own rule for a change in what the analysis computes (rows O14 and P15). A result at 5000% for this chart gets its higher total when it is re-analysed (LS-A1 reads it). At 100% a re-analysed result gets the same total unless a Star Power bar fits inside 500 ms on that chart (row P24).

Screens the scout left unread, now read. `app::fill_saved_hardest` (`src/app/saved_figure_fill.cpp`) fills the saved hardest timing of old rows by replaying their stored paths. The part read (row P18) touches no Star Power pay. Its helper `replayed_figures` was not opened, so that half is row P18a, settled by T0. `tools/replay_json.cpp` writes and reads the dump and adds no pay rule of its own (row P12). `tools/replay.cpp` owns only the commands (row P13). `src/ui/details_panel.cpp` and `src/ui/paths_tab.cpp` were not opened by this planner; they are row P18b, settled by T0 before any executor starts.

## Answered: saved results read Stale

This was the plan's one question, and the user answered it. The words, in session 20b4e679-ef09-4341-b3d4-be4a0b04d776 on 2026-11-26: "yes stale". Like the other quotes it is a session quote, not a filed ruling (row P42).

So T2 moves the results stamp. `src/store/stored_versions.h` says: "BUMP IT, to the version of the release that ships the change, whenever analysis output changes in a way the hydra_rules.ini fingerprint doesn't already catch ... Then shrink `accepted` to the new stamp alone. A stale result reads Stale and asks for re-analysis." The stamp is one string for every chart at every speed (rows O14 and P15). Every saved result in the library then reads Stale and asks for re-analysis, including every chart at 100%.

No question is open. The plan has no `## Questions` section because nothing is left to ask.

The two other questions an earlier draft asked are not questions. The squeezed note is paid because the game pays it (SP-29, row P35) and your words ask for the game's pay. The Backend row's Rating cell follows the engine's existing rule for a counted row (row O13).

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
| O11: Which pad is a drum note on, so two notes can be said to share one pad? | `lane_bit(const ChordNote&)` at `src/core/model.cpp:108` (declared `src/core/model.h:75`): 0x1 kick (2x or not), 0x2 red, 0x04/0x08/0x10 yellow/blue/green tom, 0x20/0x40/0x80 the same colours as cymbals. Pads are settled before it runs: `cymbal_counts(pad, pro)` (`src/core/song.h:286`) drops the cymbal flag when Pro Drums is off; the parsers apply it at `src/parse/song.cpp:479` and `:988`. | `model.h:69-75`: "Clone Hero 1.1's drum lane bit for a note: its colour, and for a pad that has both, its cymbal flag. The one home of the game's lane bit values and of their order". `song.h:282-285`: "Whether a cymbal marker on `pad` counts, with Pro Drums on (`pro`) or off. The one home of that rule". TM-50: the game tests a note's pads (`+0x80`) against the pressed pads. | found, with a gap: `lane_bit`'s comment names its users (shuffle, lane pads, activation note) and does not claim "two notes share a pad", though it is the game's own pad bit. The press schedule builds its own `{color, cymbal}` pair (`tools/replay_schedule.cpp:515`, compared at 333-335) and never calls `lane_bit`. Double kick and kick share 0x1. Disco flip and Note Shuffle are applied at parse, before it. |
| O12: How many points, and how many Star Power points, is one note of a chord worth on its own? | `category_scores(chord, combo, &per_note, sqout_rule)` at `src/core/scoring.cpp:42-104`; per-note list kept in `ChordScoreTable::notes[note_begin, note_end)` (`scoring.h:116-136`), already read by `replay.cpp:138-142` (`note.sp_points = own.sp`). 1x price is `ChordNote::basescore()` (`model.cpp:84`). Second owner for the squeeze-out case: `sqout_pays_outside` / `sqout_late_notes` (`scoring.cpp:30-40`). | `scoring.h:3-5`: "Each note is priced once, as ChordNote::basescore ... times its combo multiplier, and every share below is read off that one value." `scoring.h:53-56`: "filled with one CategoryScores per note ... holding each note's own share of the six totals below. This is only for display/tooling use — it does not change the aggregate that gets returned." `scoring.h:63-65`: sqout_pays_outside is "the squeeze-out rule's one body". | split: the per-note value is found, but the choice of which notes pay outside is claimed only for the squeeze-out case. Nothing in `src` sums per-note `sp` over an arbitrary note set. |
| O13: Is a Backend row counted without a squeeze, so the engine pays it and its Rating cell says nothing is needed? (Added by the plan's reviewer, not the scout.) | `core::counted_without_squeeze(offset_ms, leeway_ms)` (`src/core/backend_value.h` line 39). Its other readers: `backend_row_timing` (`src/core/model.h` lines 322-323), `BackendSqueeze::summarystr` (`src/core/model.cpp` line 374), `row_multiplier` (`src/core/squeeze_rating.cpp` line 105), `is_frontend_decided` (`src/core/squeeze_rating.cpp` lines 202-205) and the Points cell (`src/app/path_view.cpp` line 445); the search and the replay reach it through `backend_row_value`. | `model.h` lines 312-318: "A plain row the engine counts (core::counted_without_squeeze) needs nothing ... one it does not count needs its offset, the early hit that would win it." `model.cpp` lines 372-373: "A row the engine does not count says so ... the same test the engine prices with." | found, with a gap: it reads the row's offset only, so it cannot say a row is counted because the same-pad order forces it. T2 closes that gap in this one owner. |
| O14: Does a saved result still hold what this build would compute, or does it read Stale? (Added by the second planner, 2026-11-26, not the scout.) | `kResultsStamp` (`src/store/stored_versions.h` line 55), compared only by `StampRule::is_current` (line 29) | `stored_versions.h` lines 3-7: "Before this build shows it, it asks one question: would this build have computed the same thing? ... StampRule::is_current is the only place a stored stamp is compared." Lines 42-47: "The analysis version. BUMP IT ... whenever analysis output changes ... A stale result reads Stale and asks for re-analysis." | found |

### How this plan uses the rows

O14 is used as it is. T2 moves the stamp the way the file's own words say, and adds no second test of staleness.

O7 is `none` for the engine, and the user has settled that the fix itself fills it. The new owner states the game's rule from TM-50 and the game's listing (rows P1 and P2), never from `far_press_refusal`, because a tool is never a source (agent rule 15).

O3 is `split`, so the plan names both halves. The chord half (`core::backend_row_value`) stays the one pay owner. It gains one input, the Star Power points the same-pad order forces for the row from this window, and 0 means no change (task T2). O13's `counted_without_squeeze` gains the same input, so the pay and the Rating cell read one answer. Search, replay and table all keep calling `backend_row_value`; no caller adds a second term. The gem half (`sqout_pays_outside`) is not used: it answers which notes a squeezed-out chord loses, which is not this question.

O4 is used as it is. Hydra keeps one end and no judge clock. The new rule needs no press time: it follows from chart order alone (see "The rule the new owner states").

O1, O2, O5, O6, O8 and O9 are not changed. O10 is the list rule 11 above starts from.

### Rows O11 and O12, and their gaps

A second scout returned O11 and O12 after the first draft of this plan. Both are found, and each has a gap between what its owner's comment claims and what this plan uses it for. The plan closes each gap in a named task, so the comment and the use agree. It does not just call them.

O11, the pad. Two notes share a pad exactly when `lane_bit` gives them the same bit (row P30). That is the game's own pad bit, and TM-50's press handler tests a note's pads against the pressed pads (row P1). But `lane_bit`'s comment lists three users and does not claim the same-pad question. T1 adds `same_pad` in the new owner's header as `lane_bit` equality and nothing more, and rewrites `lane_bit`'s comment in `src/core/model.h` so it claims the question and names the new reader. With Pro Drums off the parsers drop the cymbal flag before `lane_bit` runs, so a yellow cymbal and a yellow tom then share a pad; the scout reports the parser lines and this planner did not open them (row P31), so T1's test checks it on a parsed chart.

O12, one note's Star Power points. The value is `CategoryScores::sp` in the per-note list `category_scores` fills (rows P14 and P32). Its comment says the list is "only for display/tooling use". After this fix the engine's pay reads it. T2 changes those words in `src/core/scoring.h` to say so, and adds the one function that sums `sp` over a set of a chord's notes, in `src/core/scoring.cpp`, because nothing in `src` does that today. The search builds its table without per-note rows for speed (row P32). T2 does not switch that on for every chord. It asks `category_scores` for the per-note list only for the chords of a late squeeze choice whose moved end lands at or before its chord (`sqin_end_by_phrase`, row P9), at the combo the table already holds for that chord.

### How the same-pad rule and the squeeze-out rule meet on one chord

Which notes of a chord the same-pad rule pays inside is the new owner's question (O7). Which notes a squeezed-out chord pays outside is `sqout_pays_outside`'s. The plan never asks one for the other's answer.

They cannot meet on one chord. Read from `core::offered_phrase` (row P33). A dragged note sits after the activation's final end and before a squeezed-in chord that also sits after that end. A squeezed-out chord is offered in one of two ways. On the early side it is the window's newest phrase, at or before the end, so it is not after the final end and is never dragged. On the late side it is the first phrase after the end that the window has not squeezed in. The squeezed-in chord was itself offered that way at an earlier end, so every phrase between that earlier end and it was already squeezed in. So a late squeezed-out chord comes after every squeezed-in chord, and after every dragged note.

So the squeezed-out chord is never the squeezed-in chord and never a dragged chord, and every dragged chord sits before a late squeezed-out chord, where `backend_row_value` prices it by the end and the leeway as usual. T2 does not rest on this argument alone. Its forced-points sum throws when a dragged note's chord is the window's squeezed-out chord, so a wrong argument fails loudly, and a test runs every corpus path and the written chart through it.

## The rule the new owner states

On one pad, the game never hits a later note while an earlier note is still unjudged. Two facts give it.

First, when the earlier note's window holds the press, the press goes to the earlier note (TM-50, row P1).

Second, when the earlier note's window has not opened yet, the later chord is not yet in the list the press handler walks. The base update walks the chart in order and leaves the walk at the first chord whose window has not opened (row P2). So the later note cannot be hit at all until the earlier note's window opens, and then the first fact applies.

One exception is not read. The walk carries on past an unopened chord when one of two flag bits is set on it and it is within a multiple of the window (rows P2 and P3). What those bits mean is row P4, `unchecked`. T0 reads it. If an ordinary drum note can carry either bit, the rule above has a hole, T1 does not start, and the hole goes to the user.

From the rule, the answer the engine needs. A squeeze-in on a note after the Star Power end is hit while Star Power is on; that is what a squeeze-in is. Every earlier note on its pads is hit before it. So each such note is hit while Star Power is on, and the game doubles it (SP-29, row P5). Notes at or before the end are doubled already. So the new pay covers exactly: the squeezed note's chord, and each earlier note on one of its pads, where the note sits after the activation's final Star Power end.

The final end is used, not the end the squeeze was offered at, because a later squeeze-in on the same activation can move the end past these notes. Then the existing pay covers them and the new pay must add nothing. The engine therefore settles the new pay where the activation ends (`Engine::create_deactivated_path`, row P10), not where the squeeze is taken.

## Two more shapes of the same gap, and why they change no pay

The run session reported two more places where chart order on a pad meets a timed press at 5000%. The reports and their counts are that session's and are not checked (rows P40 and P41); LS-S1 recounts them. What follows is worked out from the game's rules and the engine's code, not from the reports.

The test for each shape is the one that makes shape 1 a pay bug. In shape 1 the squeezed note must be judged before the Star Power end, because that is what a squeeze-in is, while earlier notes on its pad sit after that end by chart time. Chart order alone then puts those notes on the other side of the end from where Hydra pays them. So for each new shape the question is: does chart order alone put a note on the other side of an activation's start or end from the side Hydra pays it on?

**Shape 2: a late anchor with notes on its pad right after it.** For a squeeze-in that needs timing, the squeezed note is pressed early and the anchor late (`squeeze_presses`, row P28). The anchor is the note whose timing moves that Star Power end: the activation's own note, or the latest phrase note that filled the bar (row P43). Notes on the anchor's pad just after it cannot be hit until the anchor is (TM-50, row P1), so they are hit after it. If the anchor is the activation's note, those notes are then hit with Star Power on. Hydra already pays them inside: a window pays a chord from the activation's chord onward by tick, up to the end (row P44). If the anchor is a later phrase note, the notes after it are inside Star Power either way. So chart order puts no note across a start or an end. The pay does not change. Where Star Power ends does not change either: Hydra already moves the end by the anchor's timing (`scaled_anchor_ms`, row P45), and there is still one end (G1).

**Shape 3: a late squeezed note or end press with plain notes on its pad right after it.** `squeeze_presses` presses the squeezed note late in two cases: a squeeze-out that needs timing, and a squeeze-in that needs none (rows P49 and P50). The first is a squeezed-out note. It is judged after Star Power ends, so later notes on its pad are hit after the end too. Hydra already pays every row after the squeezed-out chord nothing from that window (`backend_row_value` returns 0 for `SqOutPosition::After`, row P46). So the two agree. The second is a squeeze-in that needs no timing. Its note need not be late at all, so order forces nothing across the end. The mirror cases agree as well. An anchor is pressed early in the two other cases: a squeeze-in that needs no timing and a squeeze-out that needs it (rows P49 and P50). Earlier notes on its pad are hit before it. If the anchor is the activation's note, they are hit before Star Power starts, and Hydra pays a chord before the activation's chord nothing from that window (row P44). If it is a later phrase note, they sit inside Star Power either way. The other two cases press the anchor late, which is shape 2.

So neither shape changes the pay, whether a squeeze is offered (`core::offered_phrase` reads ticks and squeezed-in phrases only, row P33), or where Star Power ends. T1's owner is not extended for them, and no task pays anything for them. T2's tests still guard the claim: its G3 test requires the search's score to equal the replay's total on every path, and LS-S1's pass line stops the work if the built schedule shows a note that chart order alone moves across an edge outside shape 1.

**What is left: how much room such a squeeze has. This is a stop for the user; the plan writes no rule for it.** One real activation shows both ends. It is the Discography chart at 5000% with Safe paths, the activation the screen calls 11 (file index 10), as an earlier build's schedule file holds it (row P51; LS-S1 remakes it).

The late end. The activation's note is chord 2556 (Red and a yellow cymbal) at 9330.14 ms, and the squeeze needs it pressed late. Chord 2557 (Red and a blue cymbal) sits 6.56 ms after it on the Red pad. Under TM-50 the game gives a press to the earlier unhit note on a pad, so chord 2557 cannot be hit until chord 2556 has been.

The early end. The squeezed note is chord 2621, a kick at 9505.46 ms, and the squeeze needs it pressed early. Kicks 2617 to 2620 sit about 6.59, 4.94, 3.29 and 1.65 ms before it, so each has to be hit before it, or at the same moment as it.

Each of these chords has a 48.1 ms window on a side. Hydra's safe figure for this squeeze is 38.8 ms in the file (row P51). It comes from chord 2556's window and chord 2621's window alone (`squeeze_safe_ms` through `squeeze_window_ends`, row P45). Chord 2557 and kicks 2617 to 2620 are not in it. Whether they take room from the two presses depends on whether two presses on one pad can be judged at one clock. TM-50's caveat 3 says that is not proven (row P48), and the engine holds no rule for it (row P45). So nobody knows how much room this squeeze really has. The schedule tool's `same_pad_floor` and `chain_judge_times` are hand-written tool rules, never a source (agent rule 15). The squeeze stays offered, as the user's words require. The plan changes neither the safe figure nor the offer, and it reports this gap to the main session as a fact the game pages and the engine do not hold.

## Global constraints

Each one has a home in a task and a row in the Promise map.

- G1: One Star Power end. No task adds a second end or a judge clock.
- G2: Each question keeps one owner. `paid_by_sp_walk`, `after_sp_end`, `offered_phrase` and `squeeze_presses` keep their bodies. `counted_without_squeeze`, `backend_row_value` and `paid_by_sp` gain one input, the row's forced Star Power points (0 where nothing is forced), and every reader of them passes it. No caller adds the parts itself.
- G3: The search's score for a path equals the replay's total for that path, on every path.
- G4: One window never pays one note twice. Where the offset already pays a chord from a window, the forced points add nothing for that chord from that window.
- G5: Which squeezes are offered does not change. Every path the search returned before, with the same activations and squeezes, is still a valid path after.
- G6: Agents build nothing and run no test that needs a build (agent rule 14).

## Tasks

Executors run on Opus. T0 is a read-only scout on Sonnet. Each executor works on its own branch in its own worktree, cut from main by hand.

### T0: scout the unread facts

Read-only. Owns no file; it returns a report. It fetches no owner row: O11 and O12 are in the map. It reads what sets the two flag bits of row P4 (note `+0x7c` bits 0x10 and 0x40) from the game's listings under `docs/clone-hero/code/` and `docs/audit/`, and says whether an ordinary drum note can carry either. It opens `replayed_figures` in `src/app/saved_figure_fill.cpp`, `src/ui/details_panel.cpp`, `src/ui/paths_tab.cpp` and `src/app/preview_view.cpp`, and lists each place that shows a chord's Star Power pay, a path's score or a backend row's points (rows P18a and P18b). It reads the third getter the walk calls first (`0x18214b6d0`, `docs/audit/drum-lanes/play/f20f5810_base_update.asm:235-237`) and says whether it too can hold for an ordinary drum note (row P2 names two getters; the listing shows three calls). It reads how a saved path's Backend rows are rebuilt when the Paths tab opens it, and whether any file or table stores them (row P38). It names the `hydra` MCP calls or the settings keys that set Song speed 5000% and Safe paths for a window run (row P29).

Acceptance: the report holds a yes or no on the flag bits and on the third getter, with the listing lines; the answer to row P38; the list of display places with file and line; and the calls for P29. A yes on the flag bits is reported as a stop.

Builds needed: none.

### T1: the chart-order owner in core

Waits for: T0 (row P4). Uses rows O7, O11 and O5's chord list.

Owns `src/core/pad_order.h`, `src/core/pad_order.cpp` (new), `tests/test_pad_order.cpp` (new), the two build lists that name sources and tests, and the comment above `lane_bit` in `src/core/model.h` (the comment only; the function's body in `model.cpp` is not touched). It adds no pay and touches no caller.

It adds `bool same_pad(const ChordNote& a, const ChordNote& b)`, which is `lane_bit(a) == lane_bit(b)` and nothing else. It rewrites `lane_bit`'s comment so it claims the same-pad question and names `same_pad` among its readers, without restating the bit values.

It adds the one statement of the rule, with a comment that points at TM-50 and says why the rule exists, without restating what TM-50 says. It adds one function that answers: for a chord and a tick, which earlier notes share a pad with one of the chord's notes and sit after that tick. Its inputs are the song's chords in chart order, which `chord_times` already builds (row P25). It asks `same_pad` whether two notes share a pad and writes no other pad test. The signature is fixed here so T2 can be written beside it:

`std::vector<PadOrderNote> hit_before(const ChordTimes& chords, int chord_place, int64_t after_tick);`

Each `PadOrderNote` names a chord's place in the list and one note's place in that chord. The squeezed chord's own notes are not in the list; the caller adds the chord itself.

Tests, each feeding a chart the test writes for the real parser and calling `hit_before`:
- A chart with five kicks in a row, one of them with a Blue note: for the last kick, every earlier kick after the tick is returned, and the Blue note is not.
- A yellow cymbal before a yellow tom, parsed with Pro Drums on: the cymbal is not returned for the tom. The same chart parsed with Pro Drums off: it is returned (row P31). Each expected answer is stated as behaviour and checked against `lane_bit` on the parsed notes, never against a typed table of bits.
- A double kick before a kick: returned, because the two share a pad (row P30).
- A note at or before `after_tick` is never returned, and a note after the chord is never returned.
- A chord with two pads returns earlier notes on either pad.

Acceptance: the four tests above; G2 for this task is met because no existing file's function body changes.

Builds needed: `hydra_tests`.

### T2: pay the dragged notes, once, in the search, the replay and the table

Waits for: T0 (rows P4, P18a and P18b). Uses rows O3, O4, O7, O10 and O12. Written beside T1 against the signature above; merged after it.

It changes the words above `category_scores` in `scoring.h` that call the per-note list "only for display/tooling use", so they say the engine's same-pad pay reads it too. It adds one function in `scoring.cpp` that sums `CategoryScores::sp` over given places of a chord's per-note list. The search asks for a per-note list only for the chords of a late squeeze choice whose moved end lands at or before its chord, as "Rows O11 and O12, and their gaps" says. The forced-points sum throws `std::logic_error` when a dragged note's chord is the window's squeezed-out chord.

Owns `src/core/scoring.h`, `src/core/scoring.cpp`, `src/core/backend_value.h`, `src/core/model.h` and `src/core/model.cpp` (the `BackendSqueeze` field, `backend_row_timing` and `summarystr`; T1 edits only the comment above `lane_bit` in the same header, so the two merge by hand), `src/core/squeeze_rating.h`, `src/core/squeeze_rating.cpp`, `src/search/graph.h`, `src/search/graph.cpp`, `src/search/engine.cpp`, `src/search/engine.h`, `src/core/replay.cpp`, `src/core/replay.h`, `src/app/path_view.cpp`, `src/store/stored_versions.h` (the results stamp, row O14) and `tests/test_squeeze_pad_order.cpp` (new).

What it does, in order. `backend_row_value`, `paid_by_sp` and `counted_without_squeeze` in `backend_value.h` gain one input, `forced_sp_points`: the Star Power points this window pays the row because the same-pad order forces its hit before the squeeze press. Where the offset already counts the row, the result is what it was (G4). Where it does not and `forced_sp_points` is above 0, the row counts and `backend_row_value` returns `forced_sp_points`. Every call passes 0 until the callers below pass the real value.

The forced notes come from T1's `hit_before`, asked with the activation's final end tick, for each squeezed-in chord of the activation that sits after that end (`core::after_sp_end`, called as it is), plus the squeezed-in chord's own notes. Each note's points are its `CategoryScores::sp`, summed by the new function in `scoring.cpp` (row O12). The search computes `forced_sp_points` per row where an activation ends (`create_deactivated_path`, row P10), reading the squeezed-in chords from the activation's own end steps. The replay computes it in its pay loop (row P11), reading them from `ReplayWindow::sqin_ticks`, which exists and is not read by `replay_path` today. `BackendSqueeze` gets a field `forced_sp_points`, set where the engine builds each activation's rows (`src/search/engine.cpp` lines 392-407) and included in `operator==` (`model.cpp` line 352); if T0 finds the rows are stored or rebuilt another way (row P38), the field is carried the same way. The table's Points cell, `backend_row_timing`, `summarystr`'s "(uncounted)" tag, `row_multiplier`'s press side and `is_frontend_decided` all pass the row's field (row O13). So the Points cell and the Rating cell can never disagree.

The user answered "yes stale", so the task moves `kResultsStamp` (row O14). Its `written` value becomes the stamp the main session names in the brief, which the file's rule ties to "the version of the release that ships the change" (row P15), and `accepted` shrinks to that stamp alone. The task changes nothing else in the file.

Tests, each on a chart the test writes at a tempo fast enough that a squeeze-in's moved end lands before its chord, run through the real parser, search and replay:
- The search returns a path with that squeeze-in, and the replay marks the squeezed chord and each earlier same-pad note after the end as paid by that activation's window (`paid_by` names it). A note on another pad in one of those chords is not paid. This fails if the pay is dropped, and fails if it is paid by chord instead of by note.
- G3: on every path the search returns for that chart, the path's total equals the replay's final total. Checked on the written chart and on every chart in `testdata/input` at 100%.
- G4: a dragged note that also sits inside the leeway of the final end is paid once. The test builds that case and checks the chord's Star Power points equal one doubling, by calling the scoring owner.
- A second squeeze-in that moves the end past the dragged notes: the new pay adds nothing, and G3 still holds.
- G5 and the 100% promise: for every chart in `testdata/input` at 100%, every path's activations, squeezes and total are what the search returns with the new pay switched off inside the test's own call (the test asks the new function for each path's added points and requires zero wherever no squeezed-in chord sits after its final end). No total is typed in.
- The squeeze-out rule and the same-pad rule never meet: on every path of the written chart and of every chart in `testdata/input`, the pay function runs without throwing, and no chord is both a window's squeezed-out chord and one of its dragged chords.
- The per-note sum: for a chord with two notes on different pads, the sum over one place equals that note's own `sp` from `category_scores`, and the sum over both equals the chord's `sp`. Both sides come from the production function.
- The Backend table: for the written chart, each row's Points text equals `backend_row_value` called with that row's own record fields, and a forced row's Rating word carries no "(uncounted)" tag and its `backend_row_timing` is 0. Both sides come from the production functions.
- The stamp: no new test, because a test that typed either stamp in would be a constant pin (`docs/agents/test-rubric.md`). The file's own `static_assert` requires the build to read back what it writes. The reviewer reads the diff and confirms `written` changed and `accepted` holds the new stamp alone.
- G1 and G2: the reviewer reads the diff and confirms the four unchanged owners kept their bodies, the three that gained the input gained only that, and no second end exists; the Promise map names this as a review check, because no test can show a function was not edited.

Builds needed: `hydra_tests`, `hydra_replay`, `hydra` (the GUI, for LS-A2).

### T3: the press schedule asks the new owner which notes share a pad

Waits for: T1 and T2 merged, and the run-tool audit's outcome for `claude/schedule-refusal-fixes` (rows P26 and P26a). That branch is at a1f07c97cc596ffb232a152bdd90465234e348c4, unmerged and unreviewed, and the user asked for the tool to be audited before it grows further. It is not this plan's branch and this plan changes nothing on it. T3 is cut from main only after the audit has settled what of that branch reaches main. If the audit removes or rewrites the code named below, T3's list is redone against what main then holds, and the main session is told before an executor starts.

Owns `tools/replay_schedule.cpp`, `tools/replay_schedule.h` and `tests/test_replay_schedule.cpp`.

The rule for this task comes from the user's words on the tool: it "keeps piling up more and more hand written rules instead of using what hydra already has". So T3 adds no rule to the tool. It does one thing: where the engine now answers a question the tool answers with its own copy, the tool calls the engine and the copy is deleted.

Two questions are in that position after T1 and T2.

"Do these two notes share a pad?" The engine's answer is `same_pad` (T1, rows O7 and O11). The tool's copy is its own pair of colour and cymbal for each note, compared by equality in `far_press_refusal`, and on the branch in `same_pad_floor` as well (rows P34 and P26a). T3 makes every such compare a call of `same_pad` on the chord's own notes and deletes the pair compares. The pair stays only where the tool names the pad a press is sent to and prints it, which is not the same-pad question.

"Which notes does a squeeze-in force inside Star Power, and what are they paid?" The engine's answer after T2 is the forced pay, shown per chord by the replay's `paid_by` (rows O3 and O10). On the branch the tool answers it again for the chords it moves, with its own test of whether a judge time is inside a window (`judged_inside` and `pay_changes`, written out as `overage`, row P26a). For the notes shape 1 forces, T3 makes the tool read the replay's `paid_by` and deletes whatever part of the tool's copy only served them. If no part served only them, T3 deletes nothing there and says so in its report.

What T3 leaves alone, and why. `far_press_refusal`'s test of a press's judge range, `same_pad_floor`, `chain_judge_times`, and `pay_changes` for other moves all ask about press times. The engine has no press times (O4, O9), so the new owner does not answer them. Whether they stay is the audit's call, not this plan's.

Tests, on the tree T3 is cut from:
- The schedule's existing same-pad tests pass unchanged.
- On T2's written chart, every note the schedule moves inside Star Power for a squeeze-in is a note the replay's `paid_by` already names for that window, so the schedule reports no extra pay for it.
- Every press goes to the note it is meant for. T3 edits the pad compare inside the tool's final same-pad check, and that check skips every press without its `checked` flag, which a plain press does not get (row P47). So this test does not trust the flag. On one chart from `testdata/input` that holds a squeeze, and on T2's written chart, it takes every press row the schedule wrote, plain ones included, and asks the production function `far_press_refusal` about that press at its own judge range, with every chord's sends in place. None may be refused. The test types in no time and no pad. If it is red on the merged tree, T3 stops and reports the presses it names. It adds no tool rule to turn it green; that fix is the audit's.

Builds needed: `hydra_tests`, `hydra_replay`.

### T4: the Clone Hero pages and the record of the user's words

Waits for: T2 merged.

Owns `docs/clone-hero/03-timing.md` and `docs/clone-hero/05-star-power.md`. It rewrites TM-50's `Hydra:` line to name the new owner in place of "no owner in `src/`", adds the base update's unopened-window exit to TM-50's rule text with the listing lines (row P2) and T0's finding on the flag bits, and adds one sentence to SP-29's `Hydra:` line naming the new pay. It changes no label. The main session writes this session's card with the quotes under "What the user asked for" before merge, so rows P23 and P42 have a file to cite; that is the main session's step, named here so it is not lost.

Acceptance: every backticked Hydra name on the two pages exists in the code (the pages' own check, `docs/clone-hero/README.md`, "How the pages are checked"). This plan file leaves the repo in the merge that finishes the work.

Builds needed: none.

## Waves and builds

Wave 0, no code: T0, and the live steps LS-B1 to LS-D2 and LS-G1 to LS-G3 on main as it is. One build of main's `hydra_replay` and GUI.

Wave 1: T1 and T2 in parallel, one reviewer each, then one build of the joined tree for `hydra_tests`, `hydra_replay` and the GUI. LS-A1 and LS-A2 run on that build.

Wave 2: T4 once T2 is merged, and T3 once the audit has settled the schedule branch. They do not wait for each other. One build for T3, and LS-S1 runs on it.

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

Pass line: the file holds a path whose activation at file index 10 (activation 11 on screen) lists a `sqin_ticks` entry after its `deact_tick`. Read from it and record: path 0's `total`; that activation's `deact_tick`, `sqinouts` and `sqin_ticks`. This settles rows P20 and P22 only together with LS-D1b. If that activation holds no such squeeze, stop and report: the reported case did not remake, and nothing is built on it.

### LS-D1b: price each chord of that path

Calls: `hydra_replay score` (never tried)

It reads the file LS-D1's passing run wrote, so it does not start before that folder exists. Command: `build-cpp\Release\hydra_replay.exe score --chart <the chart> --path <step folder of LS-D1>\dump-5000.json --index 0 --speed 5000 --safe-paths --pretty --out <step folder>\score-5000.json`.

Pass line: record chords 2617 to 2621's `ms`, notes and `paid_by`. Rows P20 and P22 are settled as true or false by these values. Stop: one run.

### LS-D2: the same path at 100%

Calls: `hydra_replay dump` (seen: LS-D1's passing run)

The LS-D1 command without `--speed 5000`, to `dump-100.json`. The call is the one LS-D1 makes, at another speed.

Pass line: on every path in the file, no activation has a `sqin_ticks` entry after its `deact_tick`. This settles row P21 for this chart only. A hit is reported, not hidden: it means the fix changes this chart at 100% too.

### LS-G1: today's screen text at 5000%

Waits for: T0 (row P29 names the calls that set the speed).

Calls: `hydra_start` in window mode (never tried)

This step only starts the window on the snapshot library with the settings row P29 names. The song opens in LS-G2 and the reads are LS-G3.

### LS-G2: open the song

Calls: `hydra_start` (seen: LS-G1's passing run), `hydra_open_song` (never tried)

Reach the song by its exact title, never by scrolling. Stop: one try; report the screen text if the song does not open.

### LS-G3: read the Paths tab and the Preview

Calls: `hydra_text` (never tried)

Record the Backend timings rows of activation 11, the screen's own number, and the Preview's disc text at chords 2617 to 2621. This is the "before" of rule 11.

### LS-A1: the 5000% path after the fix

Calls: `hydra_replay dump` (seen: LS-D1's passing run), `hydra_replay score` (seen: LS-D1b's passing run)

Run on Wave 1's build. Pass line: chords 2617 to 2621 each list the window of activation 11 (file index 10) in `paid_by`; the path's `total` minus LS-D1's `total` equals the sum, over the dragged notes, of the Star Power points the score file itself gives them. A path that differs from LS-D1's in its activations is reported: the search may now prefer another path, which is allowed, and the comparison then uses the new path's own chords.

### LS-A2: the screen text after the fix

Calls: `hydra_start` (seen: LS-G1's passing run), `hydra_open_song` (seen: LS-G2's passing run), `hydra_text` (seen: LS-G3's passing run)

The "after" of rule 11, read from the same places as LS-G3.

### LS-S1: recount the two other shapes at 5000%

Waits for: T3 merged and built (Wave 2's build), and LS-A1's passing run, whose dump it reads.

Calls: `hydra_replay schedule` (never tried)

Command: `build-cpp\Release\hydra_replay.exe schedule --chart <the chart> --path <step folder of LS-A1>\dump-5000.json --index 0 --speed 5000 --safe-paths --pretty --out <step folder>\schedule-5000.json`.

What it settles: rows P40 and P41, the run session's counts of shape 2 and shape 3. Record every line of the file's `refusals` that names an earlier note on the same pad, with the rule of the press it refuses and the screen number of its activation (the file's `index` plus 1, row P39). Report how many are a late anchor of a squeeze-in and how many are a late squeezed note or end press. No count is expected; the reported 23 and 38 are only compared.

Pass line: the file is written, and no refused or moved note outside shape 1 is one that chart order alone puts on the other side of an activation's start or end from where the replay's `paid_by` pays it. If one is, stop and report it with its chord and activation: the section "Two more shapes of the same gap" is then wrong for that note, and nothing more is built on it. Stop: one run.

## Out of scope, for the user to approve

- How much room a squeeze has when a late press is followed by notes on its pad (shapes 2 and 3), or an early press is preceded by them. A stop for the user, with the real chords in "What is left: how much room such a squeeze has". Hydra's safe figure reads only the two squeeze notes' windows. Saying how much the neighbours leave needs a rule neither the Clone Hero pages nor the engine holds (TM-50's caveat 3), so the plan writes none.
- The schedule tool's own press-time rules (`far_press_refusal`'s range test, `same_pad_floor`, `chain_judge_times`, `pay_changes`). They belong to the run-tool audit.
- The run tool's other problems from the 5000% run: the 1 s cap on the play request, presses written with no gems, the song starting before the kit is ready, and the launch and reload problems.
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
| Two notes share a pad exactly when `lane_bit` agrees; a cymbal and a tom differ with Pro Drums on and share with it off; kick and double kick share | "Rows O11 and O12, and their gaps" | T1 | T1's cymbal-and-tom test at both settings and its double-kick test |
| `lane_bit`'s comment claims the same-pad question | "Rows O11 and O12, and their gaps" | T1 | reviewer reads the comment in `model.h`; T1's diff leaves `model.cpp` untouched |
| The per-note list's comment says the engine's pay reads it | "Rows O11 and O12, and their gaps" | T2 | reviewer reads the comment in `scoring.h` |
| One function sums per-note Star Power points over a note set | "Rows O11 and O12, and their gaps" | T2 | T2's per-note sum test |
| The search asks for per-note values only for chords of a late squeeze choice whose moved end lands at or before its chord | "Rows O11 and O12, and their gaps" | T2 | reviewer reads the call site; T2's corpus test at 100% requires zero added points, so a wrong wider call shows as a changed total |
| A chord is never both squeezed out and dragged; if it ever is, the engine throws | "How the same-pad rule and the squeeze-out rule meet on one chord" | T2 | T2's never-meet test over the written chart and the corpus |
| The squeezed chord itself is paid, as the game pays it | "The fix, in plain words" | T2 | T2's first test requires the squeezed chord's `paid_by` to name the window; LS-A1 on the real chart |
| Notes at or before the tick, or after the chord, are never returned | T1 | T1 | T1's third test |
| One window never pays a note twice (G4) | "Global constraints", G4 | T2 | T2's leeway test |
| A later squeeze-in that moves the end past the notes adds nothing | "The rule the new owner states" | T2 | T2's second-squeeze test |
| The search's score equals the replay's total (G3) | "Global constraints", G3 | T2 | T2's G3 test on the written chart and the corpus |
| Search, replay and table call one function; no caller adds the parts | "The fix, in plain words" | T2 | T2's table test (Points text equals the function's answer); reviewer reads the three call sites |
| Nothing changes at 100% unless a moved end lands at or before its chord | "What changes at 100% speed" | T2 | T2's corpus test requires zero added points wherever no squeezed-in chord sits after its final end; LS-D2 for the named chart |
| One Star Power end, no judge clock (G1) | "Global constraints", G1 | T2 | review check: the diff adds no end and no clock; named as a reviewer read because no test shows an absence |
| Each question keeps one owner (G2) | "Global constraints", G2 | T1, T2 | review check: four named bodies unchanged; the three that gained `forced_sp_points` gained only that; no caller adds the parts |
| The rule is stated from TM-50 and the listing, never from the tool | "How this plan uses the rows" | T1 | reviewer reads `pad_order.h`'s comment and source |
| The flag-bit exception, and the walk's third getter, are settled before T1 starts | "The rule the new owner states" | T0 | T0's acceptance: a yes or no on each with listing lines; T1's `Waits for:` line |
| Rows O11 and O12 come from a scout, not the planner | "Owner map" | none: done before the plan | the two rows are the scout's text, copied unchanged; the reviewer opens each owner |
| A forced row's Rating cell and Points cell read one answer: counted, needs nothing, no "(uncounted)" tag | "What the user will see", row O13 | T2 | T2's table test (Points equals `backend_row_value`; `summarystr` has no tag; `backend_row_timing` is 0); LS-A2 for the screen text |
| The results stamp moves, so every saved result reads Stale ("yes stale") | "Answered: saved results read Stale" | T2 | review check: T2's diff changes `kResultsStamp`'s `written` and leaves `accepted` holding the new stamp alone, which makes `is_current` false for every stamp saved before; the file's own `static_assert` holds. No test types a stamp in |
| Every activation number is the screen's, and a file's number is written "file index" | "How activations are numbered here" | LS-G3, LS-S1 | LS-G3 records the rows under the screen's own number 11; LS-S1 reports each activation as the file's `index` plus 1; the plan's reviewer reads each number in the plan against this rule |
| Shapes 2 and 3 change no pay, no offer and no Star Power end | "Two more shapes of the same gap" | T2, LS-S1 | T2's G3 test (search total equals replay total on every path); LS-S1's pass line stops the work on any note outside shape 1 that chart order alone moves across an edge |
| The run session's counts for shapes 2 and 3 are recounted, never used as given | "Two more shapes of the same gap" | LS-S1 | LS-S1 records the lines and reports its own counts |
| The plan writes no rule for how much room a late or early press keeps beside notes on its pad | "What is left: how much room such a squeeze has" | none: out of scope | listed under "Out of scope, for the user to approve"; review check that no task edits `squeeze_safe_ms` or `squeeze_window_ends` |
| T3 does not start before the audit settles the schedule branch | T3 | T3 | T3's `Waits for:` line; the main session's dispatch |
| T3 adds no rule to the tool | T3 | T3 | review check: T3's diff adds no new function, constant or condition to `tools/replay_schedule.cpp`; it only swaps compares for `same_pad`, reads `paid_by`, and deletes |
| The tool's pad test becomes the core owner's, and the tool's copy is deleted | T3 | T3 | T3's existing same-pad tests pass unchanged; reviewer reads that no pair compare is left outside naming and printing a pad |
| Notes the schedule would move inside for a squeeze-in are notes the engine already pays | T3 | T3 | T3's second test on T2's chart |
| Every press goes to the note it is meant for, plain presses included | T3 | T3 | T3's third test, on a `testdata/input` chart and T2's chart; it fails if any press the schedule wrote is refused by `far_press_refusal`, whatever its `checked` flag |
| A red third test stops T3; no tool rule is added to pass it | T3 | T3 | T3's report; review check as for "adds no rule" |
| TM-50 and SP-29 name the new owner | T4 | T4 | the pages' name check |
| Every rule-11 text is read from a real run, never typed | "What the user will see" | LS-D1, LS-D1b, LS-G3, LS-A1, LS-A2 | each step's pass line |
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
| P14: `category_scores` works out each note's own Star Power share. | code | `src/core/scoring.cpp:55-99` | checked 2026-11-25 |
| P15: The results stamp is one string for all saved results, and its rule says to move it when the engine or scoring would compute a result differently. | code | `src/store/stored_versions.h:42-55` | checked 2026-11-25 |
| P16: The Backend table's Points cell is `backend_row_value` called from the path view. | code | `src/app/path_view.cpp:443-450` | checked 2026-11-25 |
| P17: The press schedule's same-pad check works on a press's judge range and the sends, and names a pad by colour and cymbal. | code | `tools/replay_schedule.cpp:314-357` | checked 2026-11-25 |
| P18: The part of the saved-figure fill that was read loads the song, builds the graph and writes hardest figures, with no Star Power pay in it. | code | `src/app/saved_figure_fill.cpp:96-145` | checked 2026-11-25 |
| P18a: `replayed_figures` reads no chord pay that the fix changes. | unchecked | `src/app/saved_figure_fill.cpp` calls it at a line read; its body was not opened | T0 |
| P18b: The Preview, the details panel and the Paths tab show pay only through the replay's chords and the path view's rows. | unchecked | `src/app/path_view.cpp` was read in part; the three files were only searched, not opened | T0 |
| P19: The chart file's path on this machine. | code | `docs/audit/drum-lanes/play/library_all_charts_with_lanes.csv:9` | checked 2026-11-25; that the file is still there is LS-D1's first read |
| P20: At 5000% with Safe paths, chords 2617 to 2621 are five kicks about 1.6 ms apart, activation 11 on screen (file index 10) squeezes in on chord 2621, and Hydra pays the four earlier kicks single (the leeway of row P36 may already pay the first of them). | unchecked | `tools/replay.cpp` gives the commands (lines 100 to 123 read 2026-11-26); an earlier build's schedule file agrees (row P51), and the commands' own output is not yet remade | LS-D1b, blocks nothing (the tests write their own chart); gates the rule-11 texts shown to the user |
| P21: At 100% this chart has no squeeze-in whose chord sits after its activation's final end, and no checked-in corpus chart has one. | unchecked | `src/search/graph.cpp` holds the comment "no library chart is that fast", which is not a source | LS-D2 for this chart, blocks nothing; T2's corpus test for `testdata/input` |
| P22: Hydra pays the squeezed chord 2621 itself single today. | unchecked | `src/search/engine.cpp` shows the mechanism; no dump was opened | LS-D1b, blocks nothing |
| P23: The three quotes under "What the user asked for" are the user's words. | unchecked | `docs/agents/premise-map.md` says a quote held only in a brief has no file to cite | T4 (the main session writes the card; the row is then revised) |
| P24: The squeeze horizon is 500 ms, and a record names each squeeze's chord tick. | code | `src/core/model.h:135-153`, `src/core/model.h:733-735` | checked 2026-11-25 |
| P25: `chord_times` builds the song's chords in chart order with each one's tick, time, side and chord. | code | `src/core/note_window.h:62-74`, `src/core/note_window.cpp:51-63` | checked 2026-11-25 |
| P26: `claude/schedule-refusal-fixes` at a1f07c97cc596ffb232a152bdd90465234e348c4 is unmerged and unreviewed, and waits on the run-tool audit. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.cpp` is that branch's file, read in part; that the tip is not on main was seen by a git command on 2026-11-26 (not an ancestor of main, 25 commits ahead), which is not a Read, and the audit's state is only reported | T3 (its first step checks the branch against main and reads the audit's outcome) |
| P26a: On that branch the tool compares pads as its own pairs in `far_press_refusal` and `same_pad_floor`, prices the chords it moves with its own `judged_inside` and `pay_changes`, and writes them as `overage`. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.cpp:379-447`, `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.cpp:504-520`, `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.cpp:1529-1554`, `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.h:366-388` | checked 2026-11-26, at the branch tip named in P26; T3 reads again whatever main holds when it starts |
| P27: A path is offered at most one phrase per Star Power end. | code | `src/search/engine.cpp:1218-1255` | checked 2026-11-25 |
| P28: A squeeze-in's squeezed note is pressed early and its anchor late, by the squeeze's kind and whether it needs timing. | code | `src/core/note_window.cpp:82-87` | checked 2026-11-25 |
| P29: Which `hydra` MCP calls or settings keys set Song speed 5000% and Safe paths for a window run. | unchecked | `docs/agents/premise-map.md` was read for the call-list shape; `docs/agents/ui-testing.md` was not opened | T0; LS-G1 to LS-G3 wait on it |
| P30: `lane_bit` gives kick and double kick one bit, red one, and each of yellow, blue and green one bit as a tom and another as a cymbal; its comment names three readers and not the same-pad question. | code | `src/core/model.cpp:108-117`, `src/core/model.h:69-75` | checked 2026-11-25 |
| P31: With Pro Drums off the parsers drop the cymbal flag before `lane_bit` runs. | unchecked | `src/core/song.h` holds `cymbal_counts`, "the one home of that rule" (lines 282 to 286 read); the parser lines that apply it were not opened | T1 (its cymbal-and-tom test at both settings) |
| P32: The per-note list's comment calls it "only for display/tooling use"; the chord-score table keeps per-note rows only under WithNotes and the default is ChordsOnly; a row holds the combo before its chord. | code | `src/core/scoring.h:50-56`, `src/core/scoring.h:114-137` | checked 2026-11-25 |
| P33: A squeezed-out chord is offered either as the window's newest phrase when it has not been squeezed in, or as the first phrase after the end that the window has not squeezed in. | code | `src/core/sqout_chord.h:55-94` | checked 2026-11-25 |
| P34: The press schedule builds each note's pad as its own pair of colour and cymbal and compares pairs. | code | `tools/replay_schedule.cpp:513-516`, `tools/replay_schedule.cpp:333-335`, `tools/replay_schedule.cpp:347` | checked 2026-11-25 |
| P36: A row less than the leeway after the end counts without a squeeze (strict edge), and the default leeway is 3.0 ms. | code | `src/core/backend_value.h:37-41`, `src/core/rules.h:32` | checked 2026-11-25 |
| P37: The Rating word, its "(uncounted)" tag, a row's press side, `is_frontend_decided` and the Points cell all ask `counted_without_squeeze`; a row it counts needs nothing. | code | `src/core/model.h:312-323`, `src/core/model.cpp:362-376`, `src/core/squeeze_rating.cpp:105`, `src/core/squeeze_rating.cpp:202-205`, `src/app/path_view.cpp:443-450` | checked 2026-11-25 |
| P38: How a saved path's Backend rows reach the Paths tab, and whether a file or table stores them. | unchecked | `src/store/record_store.cpp` holds no `sp_points`; `src/search/engine.cpp:392-407` builds rows for a fresh search; the saved-path route was not traced | T0 |
| P35: The game doubles the squeezed note of a squeeze-in because it is judged while Star Power is on. | data | `SP-29` | checked 2026-11-25; the plan pays it (SP-29) |
| P39: Hydra's screen numbers activations from 1 (the Paths tab's row number and the Preview's "Next: activation" line), and the schedule file's `index` is the activation's place counted from 0. | code | `src/app/path_view.cpp:292`, `src/app/preview_view.cpp:801-803`, `tools/replay_schedule.cpp:485-488` | checked 2026-11-26 |
| P40: At 5000% the schedule holds 23 squeeze-ins of shape 2, at screen activations 15, 74, 90, 91, 99, 102, 110, 120, 134, 135, 187, 205, 210, 212, 213, 217, 218, 231, 282, 287, 296, 297 and 299, each placeable in chart order with 5.6 to 39.3 ms to spare, some notes moving across a Star Power edge. | unchecked | `tools/replay_schedule.cpp` holds the check that would list them (lines 300 to 361 and 1030 to 1069 read); the figures are the run session's report and no schedule file was opened | LS-S1, blocks nothing |
| P41: At 5000% the schedule holds 38 late squeeze or Star Power end presses followed by plain notes on the same pad (shape 3). | unchecked | `tools/replay_schedule.cpp` holds the check that would list them; the figure is the run session's report and no schedule file was opened | LS-S1, blocks nothing |
| P42: "yes stale" and the run-tool quote under "What the user asked for" are the user's words. | unchecked | `docs/agents/premise-map.md` says a quote held only in a brief has no file to cite | T4 (the main session writes the card; the row is then revised) |
| P43: A squeeze's anchor is the note whose timing moves the Star Power end the squeeze was measured from: the latest Clamped step, else the activation. | code | `src/core/model.cpp:800-817`, `src/core/note_window.h:104-107` | checked 2026-11-26 |
| P44: The replay opens a window for a chord whose tick is at or after the activation's tick, and pays it through `paid_by_sp` against that window's end, so a chord before the activation's chord gets nothing from the window. | code | `src/core/replay.cpp:150-151`, `src/core/replay.cpp:161-182` | checked 2026-11-26 |
| P45: A squeeze's safe sum is the anchor's side times the ratio, plus the squeezed note's side, less what the timing needs; it reads those two sides and no neighbour's. | code | `src/core/note_window.cpp:67-71`, `src/core/note_window.cpp:116-133`, `src/core/note_window.h:79-88` | checked 2026-11-26 |
| P46: A row after the activation's squeezed-out chord is paid 0 from that window. | code | `src/core/backend_value.h:45-50` | checked 2026-11-26, whole file read |
| P47: On main the tool's final same-pad check skips a press whose `checked` flag is false, and a press gets the flag only when its caller passes it or it is a later group of its chord; the branch's check has the same skip. | code | `tools/replay_schedule.cpp:822`, `tools/replay_schedule.cpp:833-851`, `tools/replay_schedule.cpp:1045-1046`, `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\schedule-refusal-fixes\tools\replay_schedule.cpp:1482-1483` | checked 2026-11-26; which callers pass the flag for a plain press was not read, so "a plain press never gets it" is the run session's report, and T3's third test does not rest on it |
| P48: TM-50 leaves unproven whether two presses on one pad in one update count once (its caveat 3), and that caveat is why the schedule takes the safe side on the same-clock case. | data | `TM-50` | checked 2026-11-26, block read whole |
| P49: `squeeze_presses` presses the squeezed note late and the anchor early when (the squeeze is a squeeze-out) differs from (it needs no timing); otherwise the squeezed note early and the anchor late. So a squeeze-out that needs timing and a squeeze-in that needs none press the squeezed note late; a squeeze-in that needs timing and a squeeze-out that needs none press it early. | code | `src/core/note_window.cpp:82-87` | checked 2026-11-26 |
| P50: A squeeze needs no timing when its difficulty is below 0 ms: a squeeze-in's offset, or a squeeze-out's offset negated, so a squeeze-in note already at or before the end, or a squeeze-out note already after it. | code | `src/core/model.h:302-304`, `src/core/model.h:371`, `src/core/model.h:451` | checked 2026-11-26 |
| P51: The earlier build's schedule file for this chart at 5000% holds, for the activation at file index 10: the activation chord 2556 at 9330.14 ms (Red, yellow cymbal), chord 2557 6.56 ms later (Red, blue cymbal), kicks 2617 to 2621 at 9498.87, 9500.52, 9502.17, 9503.81 and 9505.46 ms, a squeeze-in on chord 2621 that needs timing, a moved end at 9487.33 ms, a safe figure of 38.82 ms, a 48.1 ms side on each of these chords, and an empty `paid_by` on chords 2617 to 2621. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\schedule-hydra.json` (its `hydra_replay_build` reads Nov 25 2026 22:23:16) | checked 2026-11-26, read with a script; an earlier build, so LS-D1b and LS-S1 remake it before any screen text is quoted |
