# Plan: the squeeze side repo in C++ (SR2)

Note (2026-12-03): `tools/replay_schedule.cpp` and `tools/replay_schedule.h`, cited below, were removed with the press scheduler (removed; `git show bac43e1d1:tools/replay_schedule.cpp`, `git show bac43e1d1:tools/replay_schedule.h`).

Cut 2026-11-28 by task FV-REMOVE, session 98915e19-c174-42c3-ab3c-b2b2b5441b0b, after the user typed: "im not convinced this is a useful tool. ditch the whole thing." The video tool, its `hydra_replay video-check` command and every row, task and question that existed only for them are gone. The full earlier plan is `docs/plans/2026-11-28-side-repos-in-cpp.md` at `git show 5e596f86a:docs/plans/2026-11-28-side-repos-in-cpp.md`, and the video tool's working plan is `docs/plans/2026-11-28-fcvideo-working.md` (removed; `git show 5e596f86a:docs/plans/2026-11-28-fcvideo-working.md`). VF1 and SQ1 are merged; PRE1 and CMP-S are what is left.

Written 2026-11-28 by a planning agent, task NP-SR2-plan, session 445c375e-faf9-42a2-96b8-c3ea08a99909. Every task waits for the user's yes.

Revised 2026-11-28 by a planning agent, task NP-SR2-novideo-plan, same session, after the user typed: "i cleaned out my videos folder a while ago, there shouldnt be any code that relies on a specific video existing". The revision removes the regression list, task V0 and every test or proof that needed a named video. The main session decided the proof standard written here.

This is task SR2 of the parent plan, `docs/plans/2026-11-28-no-python.md` (removed; `git show b205e16ed:docs/plans/2026-11-28-no-python.md`) on branch `claude/no-python-plan`. It is the C++ design that replaces the Python in `C:\Users\Patrick\Downloads\Hydra\squeeze-tools`.

## Read this first

Two things decide how much of this plan can start or how it is proved.

**The squeeze tool's whole job has no engine owner.** `squeeze_scout.py` exists to list Star Power phrases farther than 500 ms from a Star Power end. Hydra's engine stops at 500 ms on purpose (row P1). No engine code answers "which far phrases could still be squeezed, and how hard". The scout found none and the verifier confirmed it (row S-O24). So the squeeze tool's rebuild waits for question 1. Nothing is written to fill the gap.

**One scout row was out of date.** The scout marked "where does the Star Power end move to at each collected phrase" as `carry out`, because `hydra_replay dump` does not write the steps. `hydra_replay schedule` already writes them (row P6). So that carry-out task is not needed.

## The short version

One program replaces one Python file.

1. **New commands of `hydra_replay.exe`, on Hydra's side.** `find` says which chart a typed name means and which files in its folder are the notes and the stems. `far-squeezes` replaces `squeeze_scout.py`, if question 1 says the far list is kept.
2. **The existing `hydra_replay score`, `dump`, `target` and `schedule`**, used as they are.

## The user's answers that bind this plan

These are labels the user clicked in this session. They are not filed rulings, and no session card holds them yet (row U1, task PRE1).

1. "Allow hydra_platform". `hydra_platform` is the one Hydra library a walled tool may link, with its include path narrowed to its own headers. Every other Hydra library and any include path into `src/` is refused. TW1's wall case enforces it.
2. "Tools own them". An owner-map row that is not about the game is answered inside the rebuilt tool itself. That covers facts read raw from the running game, the machine, files, git, and a tool's own output format. Game facts are read raw and never worked out from a chart. Rows that are game or Hydra questions come back to the user one at a time.
3. "Hold for CH1". Not used by this plan; it concerns TS1b.
4. "keep it" (Question 1, typed). The far list stays, rebuilt as `hydra_replay far-squeezes`. SQ1 goes ahead.
5. "Keep 10,000 ms" (the reach). A squeeze-in lists every phrase whose last note falls after the Star Power end and no more than 10,000 ms after it, with a per-run option to change that. A squeeze-out lists every phrase collected during the window.
6. "Drop it (Recommended)" (Question 2). "Required frontend" is dropped. The far list prints only the engine's figures for each phrase: the gap, the effective size with its tier and verdict (`effective_backend_ms`, `tier_for`), and the even split (`equal_room_lead_ms`).

The parent plan's answers also hold: "Both go" (both side repos lose their Python), "Replace, then delete", and "Yes, refuse it" (agents cannot start Python).

## What I checked

I read the parent plan whole, both scout maps, both verifier files, both READMEs and `refs.json`. I opened the engine lines the Premise map cites. I read lines 540 to 639 of `squeeze_scout.py`, which hold its far-phrase rule. I changed no code, built nothing and ran no test.

The Owner map below is the scouts' work with the verifiers' verdicts. I opened the owners that the Premise map cites, not all 47. The plan's reviewer opens each one, as `docs/agents/owner-map.md` says under "Who checks it".

## Owner map

Rows S-O1 to S-O25 are the squeeze scout's. The last column is the verifier's verdict where a verifier read the row, and this plan's own finding where the code said otherwise.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| S-O1: Where does this activation's Star Power end (the deactivation node)? | `Activation::deact_tick()` (`src/core/model.h:729`) | "the deactivation node D, the last stored step's end" | found |
| S-O2: Where does it end as played, once a squeezed-out phrase is counted? | `Activation::window_end_tick()` (`src/core/model.h:735`) | "Where this window's Star Power is over as played" | found |
| S-O3: Where would it end if no phrase were collected? | `Activation::nominal_end()` (`src/core/model.h:749`) | "The plain end the activation's bars gave, read off the history." | found |
| S-O4: How long does one bar of Star Power last? | `kMeasuresPerSpBar`, `sp_bars_to_measures` (`src/core/timing.h:284-287`) | "One bar of Star Power lasts two measures." | found |
| S-O5: Which tick is a number of measures after another? | `MeasureCount::tick_after` (`src/core/timing.h:237`) | "walked span by span in exact fractions and floored to a whole tick once" | found |
| S-O6: At what time in ms does a chart tick fall? | `MsIndex` (`src/core/timing.h:83`) | "Every ms it gives is played time" | found |
| S-O7: How long is a measure in ms at a tick? | `SongTiming::ms_per_measure_at` (`src/core/timing.h:340`) | "A tick exactly on a meter or tempo change reads the NEW section" | found |
| S-O8: Which note gives an SP phrase its Star Power? | `close_sp_phrase` (`src/parse/song.cpp:418`) | "The one owner of \"which chord awards this SP phrase\", for both formats." | found |
| S-O9: When a phrase is collected while Star Power runs, where does the end move to? | `ScoreGraph::extend_deacts` (`src/search/graph.cpp:313`); stored as `Activation::sp_end_steps` (`src/core/model.h:686`) | "Every place this window's SP end moved, in order, as the search did it ... Nothing re-derives it." | Scout: carry out. This plan: found. `hydra_replay schedule` already writes every step (row P6). |
| S-O10: Which phrases does Hydra offer to squeeze at a Star Power end? | `core::squeeze_window_phrases`, `core::sqout_chords`, `core::offered_phrase` (`src/core/sqout_chord.h:28`) | "Every SP phrase chord strictly inside the squeeze window around `sp_end`, in chart order." | found |
| S-O11: How far from a Star Power end is a note, and is it close enough for Hydra to see the squeeze? | `offset_from_sp_end`, `within_squeeze_window`, `kSqueezeWindowMs` (`src/core/model.h:141-155`) | "Strictly inside kSqueezeWindowMs on either side; exactly 500 ms away is out." | found |
| S-O12: Is a note after the Star Power end or on it? | `after_sp_end` (`src/core/backend_value.h:34`) | "Is this chord after the SP end? A chord exactly on the end is not" | found |
| S-O13: How much does a millisecond of early or late activation move the Star Power end? | `transfer_scale_between` (`src/core/squeeze_rating.h:55`); stored for the final end as dump fields `end_scale_early` and `end_scale_late`; per step `step_transfer_scale` (`src/core/squeeze_rating.h:65`) | "the transfer_post the search stored, never worked out again here" | split in the scout's map: the function, the stored value, and the Python's own ratio. The Python copy is deleted; the stored value is read. |
| S-O14: What is a squeeze's combined ms budget at a scale? | `squeeze_budget_ms`, `nominal_budget_ms` (`src/core/squeeze_rating.h:119`) | "The two-hit budget at the identity scale" | found |
| S-O15: What is a squeeze's effective size in ms? | `effective_backend_ms` (`src/core/squeeze_rating.h:118`) | "A backend squeeze's raw ms mapped onto the nominal budget the ratings assume" | found |
| S-O16: How wide is the per-side timing step? | `kTimingStepMs` (`src/core/model.h:116`) | "It is not the game's hit window" | found |
| S-O17: Which difficulty tier does a squeeze's effective ms fall in? | `timing_tiers`, `tier_for` (`src/core/squeeze_rating.cpp:332`) | "Each edge belongs to the band below it (D48 Q3)." | found |
| S-O18: Is a squeeze impossible? | `tier_for` returning the Beyond tier | "A timing exactly on the two-hit budget is Insane+, not Beyond" | found |
| S-O19: How much frontend timing does a squeeze need, and how is the room split? | `squeeze_safe_ms` (`src/core/note_window.h:95`), `equal_room_lead_ms` (`src/core/squeeze_split.h:110`) | "The even split of a squeeze's two presses" | found, for a squeeze the engine stored |
| S-O20: Which notes of a drum chart are playable, by difficulty? | `midi_note_is_read`, `is_handled_note` (`src/parse/song.cpp:873-887`) | "The difficulty's own 2x kick, read whatever the 2x Bass setting" | found |
| S-O21: Which track of a notes file is the drums? | `kDrumsTrackNames`, `is_drums_track_name` (`src/parse/midi.h:94-104`) | "The names are spelled as Clone Hero 1.1 spells them." | found |
| S-O22: Which file in a song folder is the notes file when both are there? | `pick_notes_file` (`src/parse/chart_files.h:59`) | "the first notes.mid wins; with none, the last notes.chart does." | found |
| S-O23: Which library chart does a typed name, artist or hash mean? | `LibraryQuery` (`src/app/library_query.h`); hash lookup in `src/store/record_store.cpp` | "The library search box's rules, in one place" | found |
| S-O24: Is there a phrase beyond Hydra's 500 ms window that could still be squeezed, how far out is it, and how hard would it be? | None | None | none. Verifier: none-confirmed; "a game rule". Question 1. |
| S-O25: For such a far phrase, how much activation timing would it need, and what is the even split? | Scout: none. Verifier: `equal_room_lead_ms` over a `SqueezeGeometry` built on plain numbers (`src/core/squeeze_split.h:106-110`) owns the even split | "A geometry built on plain numbers leaves `timing` unset and stands for one steady tempo" | Verifier: owner-found for the even split. For "required frontend" the verifier left the reading open. This plan's reading is under question 2. |

## The design

### What sits where

**On Hydra's side, in `hydra_replay`.** Every row S-O1 to S-O23. The tool never holds one of those values as a number of its own. The second notes-file rule, the second stem rule, the Expert pitch numbers, the drum-track fallback and the second chart reader all go, with the Python that holds them.

### The new `hydra_replay` commands

`hydra_replay` is on TW1's exception list as "the path scorer" (row U2). Adding commands to it adds no row to that list. Each new command gets its own source file under `tools/`, added to the `hydra_replay` target.

**`find`** answers S-O23 and S-O22 for one chart, and names its stems and its `song.ini` facts. It calls each owner as it is. It is merged.

**`far-squeezes`** waits for question 1. If the far list is kept, it reads the chart through Hydra's own parser (S-O8, S-O20, S-O21, S-O22), the path from the search, the end steps from the stored record (S-O9), and measures with S-O11 to S-O18.

### What changes for the user's numbers

Every place where the Python held a second copy that differs from the engine is a place a result can move. The scouts found eight across both side repos. The three the video rows held (the flat 85 ms hit window, the crowd stem and the 25% to 95% speed list) went with the video tool. The other five follow; this cut did not check which side repo each came from. The Python falls back to any `.mid` or `.chart`; the engine does not. The Python's tier edges use "less than"; the engine gives each edge to the band below (row P8). The Python hard-codes Expert pitches. The Python falls back to the busiest track when no drums track is named. The Python refuses a folder holding both notes files.

None of these is settled by this plan. Each one that moves a number on a chart CMP-S runs is traced to its line and shown to the user before the switch.

## Relation to other plans

The parent plan's W2 lets the main session run a Python file git still lists in a side repo. CMP-S depends on that allowance. An agent cannot run it.

The owner-wall plan's task AL2 would refuse a commit that loosens the tool header list. If AL2 lands before this plan's Hydra-side commands, a new engine header included by `hydra_replay` may count as loosening. I did not read AL2's rule, because it is on an unmerged branch (row U3).

SR3 is the parent plan's task and stays there. Its callers are listed under "SR3's callers" below.

## Global Constraints

The parent plan's G1 to G8 hold. This plan adds two.

- S3. No rule is copied from the Python. A step that needs a rule with no owner row stops and goes to the user.
- S4. The Python is deleted only by SR3, after the comparison has been shown to the user.

## Builds

VF1 and SQ1 are merged and built. CMP-S needs no new build. No task changes `src/ui`, so no real-app GUI check is needed.

## The tasks

Executors are Opus agents, each in its own worktree cut from main. Scouts are read-only Sonnet agents. Agents build nothing and run no test that needs a build. Every executor's brief carries the status rule.

### PRE1: put the session's labels where a plan can cite them

The main session. Depends on nothing.

Acceptance: a fixed-string grep finds "Allow hydra_platform" and "Tools own them" in this session's card under `docs/sessions/`. Settles row U1.

### VF1: `hydra_replay find`

One executor. Depends on nothing. Owns `tools/replay_find.cpp` (new), the `hydra_replay` lines of `CMakeLists.txt` and `tests/test_replay_find.cpp` (new). Uses rows S-O22 and S-O23. Merged.

Acceptance, on the charts in `testdata/input`:

- For each corpus folder, the notes file `find` names equals what `pick_notes_file` returns for that folder's listing, called in the test.
- The stems `find` names are exactly the files `is_song_stem` accepts, called in the test.
- A search by name on a library scanned from `testdata/input` returns the rows `LibraryQuery` matches, called in the test. If no test helper scans the corpus into a library today, the executor stops and reports that.
- The reviewer says what would make each fail: a fallback to another `.mid`, or leaving out a second stem name.

### SQ1: `hydra_replay far-squeezes`

One executor. Waits for: question 1, and question 2 if question 1 keeps the list. Owns `tools/replay_far.cpp` (new) and `tests/test_replay_far.cpp` (new). Uses rows S-O1 to S-O23.

If question 1 drops the far list, SQ1 is not built, and SR3 deletes `squeeze_scout.py` with nothing in its place.

Acceptance, if built, on `testdata/input/test_folded_sqin` and the other corpus charts:

- Every in-window phrase the command lists is one `squeeze_window_phrases` returns for that end, called in the test.
- Each listed tier equals `tier_for` on the listed effective ms, called in the test. A squeeze exactly on an edge gets the band below.
- The command reads no chart file itself. The reviewer greps `tools/replay_far.cpp` for a file open and finds none outside Hydra's loader.

### CMP-S: the squeeze comparison

The main session. Waits for: SQ1's build. Skipped if SQ1 is not built.

It runs `squeeze_scout.py` and `hydra_replay far-squeezes` on each chart in `testdata/input` and compares the candidate lists.

Acceptance: every difference is traced to its line on each side and shown to the user before SR3. The known causes are the tier edge (row P8) and the Python's own chart reader.

## The live steps

None. No step of this plan touches the running game. CMP-S reads chart files.

## SR3's callers

These are the files SR3 must rewrite. I found them by grepping the hooks repo's `skills`, `agents` and `commands` folders, the memory folder and Hydra's tracked files.

The skill `C:\Users\Patrick\.claude\skills\analyzing-sp-squeezes\SKILL.md` runs `squeeze_scout.py` at line 15 (row P17).

The memory note `sp-squeeze-mechanics.md` names it at line 24.

In Hydra's repo, `docs/cap-clamped-squeeze-frontend-anchor.md` names the tool without running it (lines 56 and 85). No agent or command file names it.

## Questions for the user

Each is a game or Hydra question with no owner. The main session asks them one at a time.

**Question 1 (row S-O24). Should Hydra list Star Power phrases that sit farther than 500 ms from a Star Power end?**

Today the engine looks only inside 500 ms. Its rule is `std::fabs(offset_from_sp_end_ms) < kSqueezeWindowMs`, with `kSqueezeWindowMs` 500: strictly inside, so exactly 500 ms is out. Its comment says "The search graph only looks this far from the SP end for a reachable squeeze". `squeeze_scout.py` goes past that with a rule of its own: for a squeeze-in it lists every phrase whose last note falls after the Star Power end and no more than `--horizon` ms after it, default 10,000. For a squeeze-out it lists every phrase collected during the window. No engine code answers this, so there are two ends. Keep: the engine gets an owner for the far list, and its rule is yours to give. Drop: `squeeze_scout.py` is deleted with nothing in its place, and the skill reads the in-window squeezes `hydra_replay dump` already prints.

Before this is asked, the main session adds one far phrase from a real chart exactly as `squeeze_scout.py` prints it today, so the question shows what would be kept or lost. I could not run the tool, and I will not make an example up.

**Question 2 (row S-O25, asked only if question 1 keeps the list). What is "required frontend" for a far phrase?**

`squeeze_scout.py` prints three figures per phrase. Two have engine owners: the even split (`equal_room_lead_ms`) and the effective size with its tier (`effective_backend_ms`, `tier_for`). The third, "required frontend", is the Python's own: the gap minus 85 ms, divided by the scale, never below zero. The nearest engine code is `squeeze_safe_ms`, whose own words are "A squeeze's safe sum": what the game's windows give minus what the timing needs. That is how much room is left. It does not say how many ms of early or late activation are required. So this figure has no owner. Keep it, and its rule is yours to give. Or the far list prints only the two figures the engine owns.

## Out of scope

For the user to approve.

- A regression list. `refs.json` and `check_refs.py` go with the Python in SR3 and nothing replaces them.
- SR3 itself: rewriting the callers and deleting the Python. It is the parent plan's task.
- Removing either side repo's folder from the disk.
- Any change to what `hydra_replay score`, `dump`, `target` or `schedule` print today.
- Settling any of the differences under "What changes for the user's numbers" ahead of the comparison.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Every game answer comes from a Hydra-side command that calls the map's owner | "What sits where" | VF1, SQ1 | VF1's and SQ1's tests call the owner and compare |
| No rule is copied from the Python, and no gap is filled | S3 | SQ1 | SQ1 waits for question 1 |
| Every difference is traced and shown to the user | CMP-S | CMP-S | The file and line on each side, per difference; untraced ones named as such |
| The Python is deleted only after the comparison is shown | S4 | CMP-S | CMP-S ends before SR3; SR3 is the parent's task |
| `find` adds no second notes-file or stem rule | VF1 | VF1 | VF1's two tests against `pick_notes_file` and `is_song_stem` |
| A tier on an edge gets the band below | SQ1 | SQ1 | SQ1's test against `tier_for` |
| The far-squeeze command has no chart reader of its own | SQ1 | SQ1 | The reviewer's grep of `tools/replay_far.cpp` |
| The far list is built only if the user keeps it | Question 1 | SQ1 | SQ1's `Waits for: question 1` |
| The labels are citable | "The user's answers" | PRE1 | PRE1's fixed-string grep |
| No new build | "Builds" | CMP-S | VF1 and SQ1 are merged; CMP-S runs the built `hydra_replay` |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The engine's squeeze window is 500 ms, strictly inside. | code | `src/core/model.h:141` `constexpr double kSqueezeWindowMs = 500.0;` and `src/core/model.h:154` `return std::fabs(offset_from_sp_end_ms) < kSqueezeWindowMs;` | checked 2026-11-28 |
| P2: The engine's own comment says the search looks only that far. | code | `src/core/model.h:137` `// The squeeze horizon in ms. The search graph only looks this far from the SP` | checked 2026-11-28 |
| P3: The Python lists squeeze-in phrases out to a horizon of its own. | code | `C:\Users\Patrick\Downloads\Hydra\squeeze-tools\squeeze_scout.py:602` `if note_ms - final_ms > horizon:` | checked 2026-11-28 |
| P4: The Python's "required frontend" is its own formula. | code | `C:\Users\Patrick\Downloads\Hydra\squeeze-tools\squeeze_scout.py:627` `need = (abs(c.gap) - window) / c.r if c.r > 0 else float('inf')` | checked 2026-11-28 |
| P5: The engine's safe sum speaks of room, not of required timing. | code | `src/core/note_window.h:84` `// Each sum is "what the game's windows give, minus what the timing needs".` and `src/core/note_window.h:91` `// A squeeze's safe sum: the anchor's side moves the SP end by` | checked 2026-11-28 |
| P6: `hydra_replay schedule` already writes each activation's Star Power end steps. | code | `tools/replay_schedule.cpp:164` `for (size_t s = 0; s < act.sp_end_steps.size(); ++s) {` and `tools/replay_schedule.cpp:250` `{"sp_end_steps", steps},` | checked 2026-11-28 |
| P7: The dump writes the stored end and the stored scale for the final end. | code | `tools/replay_json.cpp:162` `{"window_end_tick", end ? *end : -1},` and `tools/replay_json.cpp:185` `{"end_scale_early", end_scale_early},` | checked 2026-11-28 |
| P8: The engine gives each tier edge to the band below. | code | `src/core/squeeze_rating.cpp:337` `// Each edge belongs to the band below it (D48 Q3). The table's first row` | checked 2026-11-28 |
| P9: `hydra_replay` has the commands score, dump, target and schedule, and links the app library. | code | `tools/replay.cpp:930` `if (a.command == "score") return cmd_score(a, s);` and `CMakeLists.txt:936` `target_link_libraries(hydra_replay PRIVATE hydra_app hydra_warnings)` | checked 2026-11-28 |
| P11: `hydra_replay` times a chart at a song speed, and its score output holds the section markers. | code | `tools/replay.cpp:170` `"Every command but selfcheck takes --speed N: time the chart at a song\n"` and `tools/replay.cpp:537` `{"sections", sections},` | checked 2026-11-28 |
| P17: The skill runs the squeeze scout by path. | code | `C:\Users\Patrick\.claude\skills\analyzing-sp-squeezes\SKILL.md:15` `py C:\Users\Patrick\Downloads\Hydra\squeeze-tools\squeeze_scout.py "<chart name>"` | checked 2026-11-28 |
| P23: The engine's notes-file rule, stem rule, speed limits and search rule are where the map says. | code | `src/parse/chart_files.h:56` `// the notes file, when a song has both: the first notes.mid wins; with none,` and `src/app/preview_source.h:178` `is a song stem: an audio file (is_audio_filename) whose` and `src/core/model.h:134` `inline constexpr int kMinSpeedPercent = 10;` and `src/app/library_query.h:1` `// The library search box's rules, in one place: how text is folded for` | checked 2026-11-28 |
| U1: The labels under "The user's answers that bind this plan" are the user's. | unchecked | Quoted in the brief only; `docs/sessions/index.md` holds no card for this session yet. | PRE1 |
| U2: TW1's wall lets a tool link `hydra_platform`, and `hydra_replay` is on its exception list. | unchecked | TW1 is not merged. Its case and list were read on its own branch, which names no place on this branch to cite; on main, `CMakeLists.txt` shows `hydra_mcp` linking `hydra_platform` already. | VF1 |
| U3: The owner-wall plan's AL2 does not refuse a new engine header in `hydra_replay`. | unchecked | AL2 is on an unmerged branch and was not read; `CMakeLists.txt` on this branch holds no such gate. | VF1 |
| U6: A test helper scans `testdata/input` into a library `LibraryQuery` can search. | unchecked | Not searched for; `src/app/library_query.h` was read at its first line only. | VF1 |
