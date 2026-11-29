# Plan: the two side repos in C++ (SR2)

Written 2026-11-28 by a planning agent, task NP-SR2-plan, session 445c375e-faf9-42a2-96b8-c3ea08a99909. Nothing here has started. Every task waits for the user's yes.

Revised 2026-11-28 by a planning agent, task NP-SR2-novideo-plan, same session, after the user typed: "i cleaned out my videos folder a while ago, there shouldnt be any code that relies on a specific video existing". The revision removes the regression list, task V0 and every test or proof that needed a named video. The main session decided the proof standard written here.

This is task SR2 of the parent plan, `docs/plans/2026-11-28-no-python.md` (removed; `git show b205e16ed:docs/plans/2026-11-28-no-python.md`) on branch `claude/no-python-plan`. It is the C++ design that replaces the Python in `C:\Users\Patrick\Downloads\Hydra\video-tools` and `C:\Users\Patrick\Downloads\Hydra\squeeze-tools`.

## Read this first

Four things decide how much of this plan can start or how it is proved.

**The squeeze tool's whole job has no engine owner.** `squeeze_scout.py` exists to list Star Power phrases farther than 500 ms from a Star Power end. Hydra's engine stops at 500 ms on purpose (row P1). No engine code answers "which far phrases could still be squeezed, and how hard". The scout found none and the verifier confirmed it (row S-O24). So the squeeze tool's rebuild waits for question 1. Nothing is written to fill the gap.

**The video tool splits cleanly in two, but its middle is missing from the map.** Reading pixels and audio is one half, and it goes behind the wall. The other half decides game things: which activations the player used, where each Star Power window ended, what each lost point was. The scout's map has rows for the engine values that half reads, but no rows for the questions it answers with them. The scout said so in its notes. A planner may not fill those rows, so task SM0 sends a scout for them, and the Hydra-side check command waits.

**Nothing relies on a specific video existing.** The user cleaned out the videos folder, and the plan no longer asks whether any video the Python's regression list `refs.json` names is still on the machine. So `hydra_fcvideo` has no `refs` command. Nothing in Hydra reads `refs.json`, and no code, test or data file names a video path or a video id. `refs.json` is not copied into Hydra; it goes with the Python in SR3. The video tool's tests use only real inputs that live in the repo, and no test opens a video file. The comparison with the Python, CMP-V, is a one-off check the main session runs before SR3 on whatever videos are in `C:\ytdl\videos` that day.

**One scout row was out of date.** The scout marked "where does the Star Power end move to at each collected phrase" as `carry out`, because `hydra_replay dump` does not write the steps. `hydra_replay schedule` already writes them (row P6). So that carry-out task is not needed.

## The short version

Three programs replace 21 Python files.

1. **`hydra_fcvideo.exe`, a new tool behind the wall.** It decodes the video, lines its audio up with the song, finds the score and the multiplier disc on screen, reads them frame by frame, and reads the end-of-song screen. It writes what it read, raw, into one readings file. It links `hydra_platform` and nothing else of Hydra's. It cannot open a chart.
2. **New commands of `hydra_replay.exe`, on Hydra's side.** `find` says which chart a typed name means and which files in its folder are the notes and the stems. `video-check` reads the readings file and the chart and answers every game question by calling the engine's owners. `far-squeezes` replaces `squeeze_scout.py`, if question 1 says the far list is kept.
3. **The existing `hydra_replay score`, `dump`, `target` and `schedule`**, used as they are.

`hydra_fcvideo` starts `hydra_replay` as a child program and carries its files. That is how the Python works today (the Python README's own words are in row P14), and it is the parent plan's rule for every walled tool.

## The user's answers that bind this plan

These are labels the user clicked in this session. They are not filed rulings, and no session card holds them yet (row U1, task PRE1).

1. "Allow hydra_platform". `hydra_platform` is the one Hydra library a walled tool may link, with its include path narrowed to its own headers. Every other Hydra library and any include path into `src/` is refused. TW1's wall case enforces it.
2. "Tools own them". An owner-map row that is not about the game is answered inside the rebuilt tool itself. That covers facts read raw from the running game, the machine, files, git, and a tool's own output format. Game facts are read raw and never worked out from a chart. Rows that are game or Hydra questions come back to the user one at a time.
3. "Hold for CH1". Not used by this plan; it concerns TS1b.
4. "keep it" (Question 1, typed). The far list stays, rebuilt as `hydra_replay far-squeezes`. SQ1 goes ahead.
5. "Keep 10,000 ms" (the reach). A squeeze-in lists every phrase whose last note falls after the Star Power end and no more than 10,000 ms after it, with a per-run option to change that. A squeeze-out lists every phrase collected during the window.
6. "Drop it (Recommended)" (Question 2). "Required frontend" is dropped. The far list prints only the engine's figures for each phrase: the gap, the effective size with its tier and verdict (`effective_backend_ms`, `tier_for`), and the even split (`equal_room_lead_ms`).

Question 3 is still open. SM0's rows are under "Rows the video map lacks": M1 to M5, and the comparison halves of M6 and M7, have no owner and go to the user one at a time. M8 is tool-owned under answer 2.

The parent plan's answers also hold: "Both go" (both side repos lose their Python), "Replace, then delete", and "Yes, refuse it" (agents cannot start Python).

## What I checked

I read the parent plan whole, both scout maps, both verifier files, both READMEs and `refs.json`. I opened the engine lines the Premise map cites. I read lines 540 to 639 of `squeeze_scout.py`, which hold its far-phrase rule. I did not read the 12,000 lines of video Python; I read the README's account of what it computes and the function list of `analyze.py`. I changed no code, built nothing and ran no test.

The Owner map below is the scouts' work with the verifiers' verdicts. I opened the owners that the Premise map cites, not all 47. The plan's reviewer opens each one, as `docs/agents/owner-map.md` says under "Who checks it".

## Owner map

Rows V-O1 to V-O22 are the video scout's. Rows S-O1 to S-O25 are the squeeze scout's. The last column is the verifier's verdict where a verifier read the row, and this plan's own finding where the code said otherwise.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| V-O1: At which chords can Star Power be switched on (where does an activation fill sit)? | `ReplayChord::is_fill` (`src/core/replay.h:191`); fills from `Song::check_activations` (`src/core/song.h:248`) | "the chord carries an activation fill" | found |
| V-O2: Which Clone Hero version's fill rule (1.1 or 1.0) is a run priced under? | `FillDeadlineRule` (`src/core/song.h:29`), `fill_rule_for` (`src/search/graph.h`), `kLegacyFillsFlag` (`src/app/config.h:69`) | "Which Clone Hero version's fill rule a run follows." | found |
| V-O3: Is this chord paid double by this Star Power window? | `core::paid_by_sp_walk` (`src/core/backend_value.h:28`), `core::paid_by_sp` (`src/core/backend_value.h:72`), carried out as `ReplayChord::in_sp` and `paid_by` | "The SP walk pays every chord at or before the SP end" | found |
| V-O4: Where does Star Power end for a played set of activation points, including a squeeze-out? | Engine: `Activation::window_end_tick()`, printed by `paths_json` (`tools/replay_json.cpp:107-139`). Python copy: `analyze.fit_deactivations` | Engine: "Where Star Power ends as played, from its one owner". Python: "Settle where each Star Power window really ended, using the score." | split. The Python copy answers a different question, "where did the window end in this video"; that question is row M2 below. |
| V-O5: How is a squeeze-out priced? | `SPSqueeze` (`src/core/model.h:444`), `core::backend_row_value` (`src/core/backend_value.h:53`) | "What one backend row is worth on one path: the single answer the search, the replay and the details table all read." | found |
| V-O6: How wide is the game's window in which a note can be hit? | `window_side_ms`, `first_judge_ms`, `last_judge_ms`, `kWindowBackMs` (`src/core/note_window.h:29-65`). Python copy: a flat 85 ms in `analyze.py` | "Clone Hero sizes each note's window from the gaps to its two neighbours." | split |
| V-O7: What does one note pay with and without Star Power, and what did a ghost or accent add? | `ReplayNote::sp_points`, `dynamics_bonus`, `dynamic` (`src/core/replay.h:151-165`) | "What this note's ghost or accent earned, multiplier included" | found |
| V-O8: At which combo does the score multiplier step up, and which multiplier does a chord end on? | `to_multiplier`, `kX2StartCombo` and its two siblings (`src/core/timing.h:30-48`), carried out as `ReplayChord::multiplier_after` | "The combos at which the score multiplier steps up by one" | found |
| V-O9: What number does the multiplier disc show while Star Power pays a chord? | `shown_multiplier` (`src/core/timing.h:54-63`), carried out as `ReplayChord::multiplier_shown` (`src/core/replay.h:209`) | "It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends." | found. Its own words disown the reverse question, "was Star Power on when the disc read this"; that is row M1 below. |
| V-O10: Which note of a chord that crosses a multiplier step is hit last, and what does the other order cost? | `multsqueeze_gain` (`src/core/scoring.h:194`), `crosses_multiplier_step` (`src/core/timing.h:52`) | "What hitting a chord in the right order gains over the wrong order, in points" | found. The game's own order rule is Unknown (SC-41). |
| V-O11: What does the solo bonus pay, and when does the game's score counter show it? | `solo_bonus` (`src/core/scoring.h:83`), `ReplayChord::cum_onscreen_total` (`src/core/replay.h:223`) | "The running total as the game's counter shows it" | found |
| V-O12: What would the run score with no Star Power, and what is the best path worth? | `hydra_replay score` with no `--acts`, and `hydra_replay dump` path 0 | "analyze the chart and give the paths the engine finds, best one first." | found |
| V-O13: Where do the chart's section markers sit? | `Song::practice_sections`, `SongSection` (`src/core/song.h:71`); `hydra_replay score` prints them (`tools/replay.cpp:537`) | "A practice section (Verse 2B, Chorus 1), from the chart's own section markers. Display only" | found |
| V-O14: What are a song's name, album and stated length in its song.ini? | `src/app/analysis.cpp:127-165` | "The name, artist, charter, album, song_length and delay keys" | found. The track number is not among them. |
| V-O15: Which file in a song folder is the chart's notes file? | `pick_notes_file` (`src/parse/chart_files.h:59`). Python copy: `chartdb.find_notes` | "the first notes.mid wins; with none, the last notes.chart does." | split |
| V-O16: Which audio files in a song folder are the song's own stems? | `is_song_stem`, `find_loose_audio` (`src/app/preview_source.h:178-194`). Python copy leaves out crowd as well as preview | "an audio file (is_audio_filename) whose base name is not preview in any case" | split |
| V-O17: Which song speeds does the game allow, and how is a song timed at one? | `kMinSpeedPercent`, `kMaxSpeedPercent` (`src/core/model.h:127-135`), `Song::set_speed_percent`. Python copy: 25% to 95% in steps of 5 | "Clone Hero's song speed setting, a whole percent: its default and its two limits" | split |
| V-O18: Is the played path one of the paths Hydra found for the chart? | None. Python: `analyze.match_stored_path` | None | none. Verifier: none-confirmed; "an engine question, not a Clone Hero fact". Question 3. |
| V-O19: Where does each song of an album chart begin? | None. Python: `album.song_starts` | None | none. Verifier: none-confirmed; kind "a fact about files". Tool-owned under answer 2. |
| V-O20: What colour is the multiplier disc's number at each multiplier? | None. Python: `spdisc.tiers` | None | none. Verifier: none-confirmed; "a Clone Hero fact read from the game's screen". Tool-owned under answer 2, read raw. |
| V-O21: How far is the game's drawn picture shifted from the music? | None. Python: `ocr.measure_display_lag` | None | none. Verifier: none-confirmed; "a game setting, plus a measurement taken from a video". Tool-owned under answer 2, measured raw. |
| V-O22: What does the game's end-of-song screen say? | None. Python: `resultscreen.py` | None | none. Verifier: none-confirmed; "a Clone Hero fact read from the game's screen". Tool-owned under answer 2, read raw. |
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

### Rows the video map lacks

The scout's own note names the first of these: "The rule that an activation must land on a fill chord within a hit window plus a frame composes O1, O6 and the frame length, so it has no row." The rest are the questions `analyze.py` and `fcvideo.py` answer with the engine values of rows V-O1 to V-O12. No scout searched for their owners. I did not search either, because a planner may not fill a row. Task SM0 gets them.

- M1: Which chords did the player activate Star Power on, judged from what the disc showed? The Python's answer is `analyze.executed_path` (row P16).
- M2: Where did each Star Power window end in the played run, judged from the score? The Python's answer is `analyze.fit_deactivations` (row P16).
- M3: Which chord lost points, how many, and is the loss frontend, backend, dynamics or declared? The Python's answer is `analyze.attribute` and `loss_events` (row P16).
- M4: Is the run a full combo? The Python's answer is `analyze.full_combo_check` (row P16).
- M5: Do the squeeze points on the game's end screen agree with Hydra's losses? The Python compares them and warns (row P15).
- M6: Does the score read off the screen follow the score the engine says the chords total at that time? The Python's answer is the score-curve gate (row P14's README).
- M7: Does the multiplier disc ramp where the engine says it should? The Python's answer is the disc-ramp gate (row P14's README).
- M8: Which digits of the on-screen score must have changed between two quiet stretches of the song, so the score box can be found? The Python's answer is in `hud.py` (unread; row P14 cites the README only). This is a question about a chart's numbers asked inside the walled tool, so SM0 says whether an owner exists, or the row is `none` and goes to the user.

M6 to M8 were added by the plan's reviewer: the steps below answer these questions and the first five rows did not cover them.

SM0's rows, from four read-only scouts in session 98915e19-c174-42c3-ab3c-b2b2b5441b0b, each row then re-read by a second scout that tried to refute it. The second scout corrected M6's status to `split`; it confirmed the other seven.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| M1: Which chords did the player activate Star Power on, judged from what the disc showed? | None | None. Two of the walled tool's files disown it: `tools/fcvideo/hud.h:123-124` "whether Star Power was on, or whether the score is right, is decided on Hydra's side", and `tools/fcvideo/disc.h:3-5` "What a colour means (which multiplier, Star Power or not) is not this file's question". `ReplayChord::is_fill` (`src/core/replay.h:191`) says only where an activation may land. | none. Searched `src/` and `tools/` for activated on, played path, executed, readings, from the screen, disc, and Star Power on or lit. A game or Hydra question. |
| M2: Where did each Star Power window end in the played run, judged from the score? | None. The nearest owner, `Activation::window_end_tick()` (`src/core/model.h:730-736`), answers row V-O4 and does not claim this question. | None. The nearest owner's words say nothing of the screen, the video or the score: "Where this window's Star Power is over as played: the squeezed-out chord when core::after_sp_end says it is not after deact_tick() ... otherwise deact_tick()." | none. Searched `src/` and `tools/` for onscreen, from the screen, window end, fit, score gap and deact. A game or Hydra question. |
| M3: Which chord lost points, how many, and is the loss frontend, backend, dynamics or declared? | None. Parts exist only as separate engine values: `ReplayNote::dynamics_bonus` (`src/core/replay.h:159-163`), `ReplayChord::in_sp` and `paid_by`, and `core::EndRole` (`src/core/note_window.h:139`). | None. The nearest, which does not claim it: `src/core/scoring.h:47-49` "A mis-hit dynamic note loses exactly this, twice over inside Star Power." | none. Searched `src/` and `tools/` for lost, loss, shortfall, forfeit, attribute, declared, known loss, which chord and per chord. Not `carry out`: the engine never works out a played run's loss. A game or Hydra question. |
| M4: Is the run a full combo? | None | None. The only near hit, `src/app/dm_report_view.cpp:138`, shows a leaderboard server's flag and reads no video run. | none. Searched `src/` and `tools/` for full combo, is_fc, pfc, combo break, streak, every note and missed. A game or Hydra question. |
| M5: Do the squeeze points on the game's end screen agree with Hydra's losses? | None | None. The near name, the multiplier squeeze total (`src/app/path_view.cpp:212`), is a chart's gain, not a played run's loss. | none. Searched for sqout reduction, squeeze points, cost, gain, agree, mismatch and end screen. Reading the end screen's number is tool-owned; what "Hydra's losses" are and whether the two must agree is a game or Hydra question. |
| M6: Does the score read off the screen follow the score the engine says the chords total at that time? | The total at a time: `build_score_box` (`src/app/preview_view.cpp:606`) with `struck_at` (`src/app/preview_view.h:400`), fed by `ReplayChord::cum_onscreen_total` (`src/core/replay.h:223`). A second lookup by time: `QuietStretch::shown` and `quiet_stretches` (`tools/fcvideo/hud.h:69-74`, `:88`). The comparison has no owner. | `src/core/replay.h:221-222` "The running total as the game's counter shows it"; `src/app/preview_view.h:395-397` "Is a note at `note_ms` struck with the playhead at `now_ms`? Yes when it is at or before the playhead"; `tools/fcvideo/hud.h:69-70` "the total on screen throughout it (the last chord's total before it, 0 before the first chord)"; `tools/fcvideo/hud.h:10-12` "Whether a box's readings follow Hydra's curve is Hydra's question, asked by `hydra_replay video-check`, not here." | split, for the lookup. none, for the comparison: what "follows" means, and the slack allowed, go to the user. |
| M7: Does the multiplier disc ramp where the engine says it should? | Where each step lands: `to_multiplier` with `kX2StartCombo` and its siblings (`src/core/timing.h:30-48`), carried out as `ReplayChord::multiplier_after` (`src/core/replay.h:201`) and `multiplier_shown` (`src/core/replay.h:209`). The comparison has no owner. | `src/core/timing.h:30-31` "The combos at which the score multiplier steps up by one"; `src/core/replay.h:206-208` "It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends." | found, for the engine side. none, for the comparison with a disc reading: it goes to the user. |
| M8: Which digits of the on-screen score must have changed between two quiet stretches of the song, so the score box can be found? | `changed_places` (`tools/fcvideo/hud.h:95`, defined at `tools/fcvideo/hud.cpp:90`), called by `score_activity` (`tools/fcvideo/hud.cpp:117`) | `tools/fcvideo/hud.h:91-94` "The decimal places (bit 0 = ones) whose cell looks different between two shown totals: the digit differs, or the place is drawn in one and blank in the other." | found, inside the walled tool. Tool-owned under answer 2: arithmetic on Hydra's shown totals to find pixels, stating no game fact. |

## The design

### What sits where

The split follows one test: could this code be written by someone who has never seen a chart?

**Behind the wall, in `hydra_fcvideo`.** Decoding frames. Lining the video's audio up with the song's audio files, which gives an offset, a speed and a drift. Finding the score box and the disc box. Reading the score's digits. Reading the disc's number and its colour. Reading the end-of-song screen. The cache. The timings table. The report's layout. The album split by section names and `song.ini` files (row V-O19, tool-owned). The disc colours, the picture's shift from the music, and the end screen's text (rows V-O20, V-O21, V-O22) are read raw off the video and written down as read.

**On Hydra's side, in `hydra_replay`.** Every row V-O1 to V-O17 and S-O1 to S-O23. The tool never holds one of those values as a number of its own. The flat 85 ms, the 25% to 95% speed list, the second notes-file rule, the second stem rule, the Expert pitch numbers, the drum-track fallback and the second chart reader all go, with the Python that holds them.

**What crosses the wall, and in which direction.** Two files go from Hydra to the tool. The first is `hydra_replay find`'s answer: the chart's folder, its notes file, its stems, its `song.ini` facts. The second is `hydra_replay score`'s existing output: each chord's time, its running on-screen total and its shown multiplier, plus the section markers. One file comes back: the readings file. The tool uses Hydra's two files to know where and when to look, the way the Python does today (row P14). It decides nothing with them.

This is the thinnest part of the wall, so I state it plainly. The Python finds the score box by asking which decimal digits of the engine's total must have changed between two quiet stretches. The C++ tool may do the same from `score`'s file only once SM0's row M8 names who owns that question. That is arithmetic on a number Hydra wrote, used to find pixels. It is not a game answer the tool gives anyone. The two gates that follow, "does the score reader reproduce the engine's curve" and "does the disc ramp land where the engine says", are comparisons of the game with Hydra, so they run on Hydra's side inside `video-check`.

### `hydra_fcvideo`, the walled tool

It lives in `tools/fcvideo/`. It links `hydra_platform`, `third_party/json` and the PNG reader in `third_party/stb`. Its include path holds its own folder and `hydra_platform`'s headers. It starts `ffmpeg` and `hydra_replay` through `hydra_platform`'s program starter (row P10), which is the one place Hydra starts a program. `ffmpeg` is the same outside program the Python starts today (row P13). The end-screen text is read by `winocr.ps1`, a PowerShell file that moves over as it is; it is not Python.

It has two commands. `read` takes a video and a chart search and writes the readings file. `report` takes `video-check`'s JSON and writes the Markdown report, copying each value as given. It has no `refs` command and no regression runner. The only video it ever opens is the one typed on its command line.

The data files move into `tools/fcvideo/data/`: `layouts.json`, the ten digit pictures with `digits.json`, and the two bar pictures. `refs.json` does not move. The pictures and `layouts.json` are copied byte for byte; the pictures are real crops of the game's screen. `digits.json` is the one file that cannot be copied byte for byte, because its `source_video` and `source_cache` keys name one video by file name and id, and its `source_md5` key is that video's hash (row P25). It moves with those three keys removed and every other key unchanged. The Python reads the three only to print them in messages (row P26), so the C++ tool loses nothing it needs.

The cache is the tool's own format. The Python's `.fcvideo.npz` caches are not read by the C++ tool. So the first C++ run of every video is a cold run.

### The new `hydra_replay` commands

`hydra_replay` is on TW1's exception list as "the path scorer" (row U2). Adding commands to it adds no row to that list. Each new command gets its own source file under `tools/`, added to the `hydra_replay` target.

**`find`** answers S-O23, V-O15 (the same owner as S-O22), V-O16 and V-O14 for one chart. It calls each owner as it is. It can start now.

**`video-check`** takes the readings file and the chart. It answers rows M1 to M7 and question 3, each from the owner SM0 or the user names. It waits for both.

**`far-squeezes`** waits for question 1. If the far list is kept, it reads the chart through Hydra's own parser (S-O8, S-O20, S-O21, S-O22), the path from the search, the end steps from the stored record (S-O9), and measures with S-O11 to S-O18.

### What changes for the user's numbers

Every place where the Python held a second copy that differs from the engine is a place a result can move. The scouts found eight. The hit window is a flat 85 ms in the Python and per note in the engine. The Python falls back to any `.mid` or `.chart`; the engine does not. The Python skips the crowd stem; the engine skips only preview. The Python tries speeds 25% to 95%; the engine allows 10% to 5000%. The Python's tier edges use "less than"; the engine gives each edge to the band below (row P8). The Python hard-codes Expert pitches. The Python falls back to the busiest track when no drums track is named. The Python refuses a folder holding both notes files.

None of these is settled by this plan. Each one that moves a number on a video CMP-V runs, or on a chart CMP-S runs, is traced to its line and shown to the user before the switch. CMP-V runs only the videos on the machine that day, so a difference none of them reaches is not seen by it.

## Relation to other plans

The parent plan's TW1 must be merged before any walled target here is built. Its case is what proves G4 for `hydra_fcvideo`.

The parent plan's W2 lets the main session run a Python file git still lists in the two side repos. CMP-V and CMP-S depend on that allowance. An agent cannot run either comparison.

The owner-wall plan's task AL2 would refuse a commit that loosens the tool header list. If AL2 lands before this plan's Hydra-side commands, a new engine header included by `hydra_replay` may count as loosening. I did not read AL2's rule, because it is on an unmerged branch (row U3).

SR3 is the parent plan's task and stays there. Its callers are listed under "SR3's callers" below.

## Global Constraints

The parent plan's G1 to G8 hold, with G3 as the parent plan now words it: a video tool's tests run only on real inputs that live in the repo. This plan adds five.

- S1. `hydra_fcvideo` links no Hydra library but `hydra_platform`, and has no include path into `src/` beyond `hydra_platform`'s own headers.
- S2. No number is changed to make the C++ tool and the Python tool agree in CMP-V. Not in either tool's code, and not in a data file.
- S3. No rule is copied from the Python. A step that needs a rule with no owner row stops and goes to the user.
- S4. The Python in each side repo is deleted only by SR3, after that repo's comparison has been shown to the user.
- S5. No code, test or data file in Hydra names a video path or a video id, and nothing in Hydra reads `refs.json`. No test opens a video file.

## Builds

Two builds, both the main session's. The first joins VF1, VR1, VR2 and VR3. The second joins VC1 and SQ1. If question 1 and SM0's rows are settled far apart, the second build splits in two, which makes three. No task changes `src/ui`, so no real-app GUI check is needed.

## The tasks

Executors are Opus agents, each in its own worktree cut from main. Scouts are read-only Sonnet agents. Agents build nothing and run no test that needs a build. Every executor's brief carries the status rule.

### PRE1: put the session's labels where a plan can cite them

The main session. Depends on nothing.

Acceptance: a fixed-string grep finds "Allow hydra_platform" and "Tools own them" in this session's card under `docs/sessions/`. Settles row U1.

### SM0: the rows the video map lacks

One read-only scout. Depends on nothing. Owns no file. Cap: 30 minutes.

It is briefed with questions M1 to M8 in the words above and nothing about how to build them. It returns rows in the shape `docs/agents/owner-map.md` gives.

Acceptance: each of M1 to M8 has a row with an owner in `src/` and its own words quoted, or Status `none` with the search that found nothing. Every `none` row that is a game or Hydra question goes to the user before VC1 starts (S3).

### VF1: `hydra_replay find`

One executor. Depends on nothing. Owns `tools/replay_find.cpp` (new), the `hydra_replay` lines of `CMakeLists.txt` and `tests/test_replay_find.cpp` (new). Uses rows S-O23, V-O14, V-O15, V-O16.

Acceptance, on the charts in `testdata/input`:

- For each corpus folder, the notes file `find` names equals what `pick_notes_file` returns for that folder's listing, called in the test.
- The stems `find` names are exactly the files `is_song_stem` accepts, called in the test.
- A search by name on a library scanned from `testdata/input` returns the rows `LibraryQuery` matches, called in the test. If no test helper scans the corpus into a library today, the executor stops and reports that.
- The reviewer says what would make each fail: a fallback to another `.mid`, or leaving out a second stem name.

### VR1: decode and audio alignment

One executor. Waits for: TW1 merged. Owns `tools/fcvideo/main.cpp`, `tools/fcvideo/decode.*`, `tools/fcvideo/align.*` and the `CMakeLists.txt` lines for the new target, which is left out of the default build.

It is built from the README sections "Line the video up with the song", "Decoder" and "Runs played below full speed" as requirements, not from the Python's lines (S3). The speed the probes trace is written to the readings file as measured. Whether the game allows that speed is not the tool's question (V-O17); `video-check` asks the engine.

Acceptance:

- TW1's case passes on `hydra_fcvideo` with no exception row (S1). The main session runs it red once with `hydra_core` added to the tool's link line and passes the red line to the reviewer.
- A missing `ffmpeg` or a missing video ends the run with a message naming the file. It never skips.
- The missing-video case is a test: `read` is given a path the test builds under its own temporary folder, where no file exists. It needs no video and names none (S5).
- Decoding and audio alignment have no test, because each needs a video, and no test opens one (S5) or makes one up (G3). Their one check on real data is CMP-V. That gap is listed under "Out of scope" for the user to approve.

### VR2: find the HUD, read the score and the disc

One executor. Waits for: TW1 merged, and SM0's row M8 (an owner, or the user's answer if it is `none`). Runs beside VR1. Owns `tools/fcvideo/hud.*`, `tools/fcvideo/digits.*`, `tools/fcvideo/disc.*` and `tools/fcvideo/data/`.

The readings file holds, per frame read: the video time, the song time from VR1's alignment, the score as read, the disc's number as read and its colour as read. It holds no "Star Power on" field. That is row M1 and belongs to Hydra's side.

Acceptance:

- The reviewer reads the readings file's field list and confirms no field states a game answer.
- The ten digit pictures, the two bar pictures and `layouts.json` are byte-identical to the side repo's. The reviewer compares hashes. `digits.json` differs from the side repo's by exactly the three removed keys; the reviewer reads the diff.
- A test in `hydra_tests`, compiled with the tool's reader source the way `hydra_tests` already compiles a tool's file (row P27; whether TW1's wall allows it for this tool is row U7, and if it refuses, the executor stops and reports that), gives the digit reader each of the ten pictures in `tools/fcvideo/data/`. Each must be read as the digit its file name gives. It fails if a picture is swapped or damaged in the copy, or if the reader cannot tell two digits apart. It does not prove the reader on a moving frame; only CMP-V does.
- The same test checks that each picture's width and height are the ones `digits.json` states, read from the file by key.
- The two bar pictures (`bar_classic.png` and `bar_current.png`, in the side repo's `refs` folder) get the hash check and no reader test. They are read: `resultscreen.py` lists every file in that folder as a reference tile for the end screen (row P29). They move into `tools/fcvideo/data/` for VR3's `results.*` to read as its reference tiles. That `refs` folder holds only these two pictures; it is not the regression list, which is `refs.json`.
- Any test of how the score box is found reads `hydra_replay score` output made in the test from a `testdata/input` chart. Its expected values come from the owner SM0's row M8 names, called in the test.
- No test of this task opens a video file, and no file it owns names a video path or id (S5). The reviewer greps the task's files for `refs.json`, `ytdl`, `source_video`, `.mkv`, `.webm` and `.mp4`. Every hit is read, and none may name one particular video.
- Reading a real frame has no test. Its one check on real data is CMP-V.

### VR3: the end screen and the report text

One executor. Waits for: TW1 merged. Runs beside VR1. Owns `tools/fcvideo/results.*`, `tools/fcvideo/report.*`, `tools/fcvideo/album.*` and `tools/fcvideo/winocr.ps1`. It owns no `refs.*` file: the tool has no regression runner.

Its reference tiles are the two bar pictures VR2 moved into `tools/fcvideo/data/` (row P29). The end screen's fields are written as read. A field that cannot be read is written as unread. The album split uses the section markers from `score`'s file and the sibling `song.ini` files (V-O19, tool-owned).

Acceptance:

- The tool has no `refs` command. The reviewer runs VR2's grep over this task's files and `tools/fcvideo/main.cpp`, and finds no `refs` command, no read of `refs.json` and no video path or id (S5).
- `report` prints each value of `video-check`'s JSON as given. The reviewer reads it for any sum, difference or comparison and finds none.

### VC1: `hydra_replay video-check`

One executor. Waits for: SM0, question 3, and every `none` row SM0 returns being answered. Owns `tools/replay_video.cpp` (new) and `tests/test_replay_video.cpp` (new). Uses rows V-O1 to V-O17 and SM0's rows.

Each of M1 to M7 and V-O18 is answered by the owner its row names, called as it is. The two reader gates (score curve, disc ramp; rows M6 and M7) run here.

Acceptance:

- For each row it uses, the reviewer names the call in the source and confirms no second copy of the rule beside it.
- A row with no owner is not built. The command prints that the answer is not available and names the row.
- Its one check on real data is CMP-V. `video-check` needs a readings file, a readings file comes from a video, and no test opens a video (S5). So CI cannot run it; see "Out of scope".
- The reviewer runs VR2's grep over this task's two files and finds no video path or id (S5).

### SQ1: `hydra_replay far-squeezes`

One executor. Waits for: question 1, and question 2 if question 1 keeps the list. Owns `tools/replay_far.cpp` (new) and `tests/test_replay_far.cpp` (new). Uses rows S-O1 to S-O23.

If question 1 drops the far list, SQ1 is not built, and SR3 deletes `squeeze_scout.py` with nothing in its place.

Acceptance, if built, on `testdata/input/test_folded_sqin` and the other corpus charts:

- Every in-window phrase the command lists is one `squeeze_window_phrases` returns for that end, called in the test.
- Each listed tier equals `tier_for` on the listed effective ms, called in the test. A squeeze exactly on an edge gets the band below.
- The command reads no chart file itself. The reviewer greps `tools/replay_far.cpp` for a file open and finds none outside Hydra's loader.

### CMP-V: the one-off video comparison

The main session, once, before SR3. Waits for: the first build, VC1's build. It is not a test, it is not repeated, and nothing in the repo records which videos it used.

It lists the video files in `C:\ytdl\videos` at that time and picks from them when it runs. Five full videos were listed there on 2026-11-28, each with a cut clip and a project file beside it. The check does not depend on that number or on any one of them. For each video it picks, it finds the chart with `hydra_replay find`, then runs the Python tool (`py fcvideo.py --no-cache`, row P28) and the C++ tool (`hydra_fcvideo read`, `hydra_replay video-check`, `hydra_fcvideo report`) on that same file. It compares the loss count, the loss total, the list of losses and the alignment offset. The videos are named only in its report to the user. The Python runs need nothing this plan builds, so they may be made early, for question 3's example. The C++ runs wait for the two builds.

Cap: one run of each tool per video, and 30 minutes of tracing per difference. A difference not traced by then is reported as untraced.

Acceptance:

- A table in the report to the user with one line per video run: both tools' loss count and total, and whether they agree.
- Every difference has its cause named as a file and line on each side. The table is shown to the user before SR3.
- No number is changed to make the two tools agree (S2). The report gives the commit each tool ran from, and `git status --short` shows no changed tracked file in Hydra or in `video-tools` when the check ends.
- A video neither tool can run on, for example one with no matching chart in the library, is listed as not compared, with the reason.
- If neither tool can run on any video there, or the folder holds none, the main session tells the user that before SR3. SR3 then waits for the user.
- No path, name or id of a video it used is written into any tracked file (S5). The same `git status --short` shows it.
- Its report repeats the grep of the hooks repo's `skills`, `agents` and `commands` folders and the memory folder for the three script names, and compares the hits with "SR3's callers". A hit that list lacks is added before SR3 starts.

### CMP-S: the squeeze comparison

The main session. Waits for: SQ1's build. Skipped if SQ1 is not built.

It runs `squeeze_scout.py` and `hydra_replay far-squeezes` on each chart in `testdata/input` and compares the candidate lists.

Acceptance: every difference is traced to its line on each side and shown to the user before SR3. The known causes are the tier edge (row P8) and the Python's own chart reader.

## The live steps

None. No step of this plan touches the running game. CMP-V reads video files and chart files, and CMP-S reads chart files.

## SR3's callers

These are the files SR3 must rewrite. I found them by grepping the hooks repo's `skills`, `agents` and `commands` folders, the memory folder and Hydra's tracked files.

The skill `C:\Users\Patrick\.claude\skills\analyzing-sp-squeezes\SKILL.md` runs `squeeze_scout.py` at line 15, `fcvideo.py` at lines 42 and 53, and `check_refs.py` at line 61 (row P17). Line 62 tells sessions how to share `fcvideo.py`. SR3 removes the `check_refs.py` line and puts nothing in its place, because no C++ command replaces it.

Three memory notes name the scripts: `fc-video-workflow.md` (lines 3, 11 and 13), `sp-squeeze-mechanics.md` (line 24) and `video-decode-ceilings.md`. `MEMORY.md` line 48 names `fcvideo.py` and `check_refs.py` (row P18). Six files under the memory `archive` folder also name them; they are not indexed and I did not open them.

In Hydra's repo, these name the tools without running them: `docs/cap-clamped-squeeze-frontend-anchor.md` (lines 56 and 85), `tests/test_replay.cpp` (lines 907 and 934), `tools/replay_json.h` (line 46), `tools/ch_probe/SPEC.md`, `docs/superpowers/plans/2026-11-08-clone-hero-unknowns.md`, and the Clone Hero pages `04-fills.md`, `05-star-power.md`, `06-scoring.md` and `README.md` (row P19). No agent or command file names them.

## Questions for the user

Each is a game or Hydra question with no owner. The main session asks them one at a time.

**Question 1 (row S-O24). Should Hydra list Star Power phrases that sit farther than 500 ms from a Star Power end?**

Today the engine looks only inside 500 ms. Its rule is `std::fabs(offset_from_sp_end_ms) < kSqueezeWindowMs`, with `kSqueezeWindowMs` 500: strictly inside, so exactly 500 ms is out. Its comment says "The search graph only looks this far from the SP end for a reachable squeeze". `squeeze_scout.py` goes past that with a rule of its own: for a squeeze-in it lists every phrase whose last note falls after the Star Power end and no more than `--horizon` ms after it, default 10,000. For a squeeze-out it lists every phrase collected during the window. No engine code answers this, so there are two ends. Keep: the engine gets an owner for the far list, and its rule is yours to give. Drop: `squeeze_scout.py` is deleted with nothing in its place, and the skill reads the in-window squeezes `hydra_replay dump` already prints.

Before this is asked, the main session adds one far phrase from a real chart exactly as `squeeze_scout.py` prints it today, so the question shows what would be kept or lost. I could not run the tool, and I will not make an example up.

**Question 2 (row S-O25, asked only if question 1 keeps the list). What is "required frontend" for a far phrase?**

`squeeze_scout.py` prints three figures per phrase. Two have engine owners: the even split (`equal_room_lead_ms`) and the effective size with its tier (`effective_backend_ms`, `tier_for`). The third, "required frontend", is the Python's own: the gap minus 85 ms, divided by the scale, never below zero. The nearest engine code is `squeeze_safe_ms`, whose own words are "A squeeze's safe sum": what the game's windows give minus what the timing needs. That is how much room is left. It does not say how many ms of early or late activation are required. So this figure has no owner. Keep it, and its rule is yours to give. Or the far list prints only the two figures the engine owns.

**Question 3 (row V-O18). Should the video report say whether the played path is one Hydra found?**

Today `fcvideo.py` compares the player's activation points with each path in `hydra_replay dump` by its own rule: an exact match on activation ticks, and failing that the closest path. No engine code answers "is this path one of the found paths". The nearest, `keep_target_paths`, filters a target search and does not claim this question. Keep: the engine gets an owner, and what counts as "the same path" is yours to say. Drop: the report names the played activations and the best path's score and does not say whether they match.

Before this is asked, the main session adds the line a real report prints today for one video the CMP-V run used. CMP-V's Python runs need no C++, so the main session may make them first, to get this line before VC1 starts.

**SM0's rows.** M1 to M5, and the comparison halves of M6 and M7, are `none` rows that are game or Hydra questions. Each is asked the same way, one at a time, before VC1 starts.

## Out of scope

For the user to approve.

- Any test of decoding, of audio alignment, of reading a real frame, of the end screen or of `video-check`. Each needs a video, and no test opens one. Their only check is CMP-V, once, on this machine, on the videos there that day. After SR3 nothing checks them again. Checking a recorded frame into `testdata` is the user's call.
- A regression list. `refs.json` and `check_refs.py` go with the Python in SR3 and nothing replaces them.
- Reading the Python's `.fcvideo.npz` caches from C++. The C++ tool keeps its own cache.
- SR3 itself: rewriting the callers and deleting the Python. It is the parent plan's task.
- Removing either side repo's folder from the disk.
- Any change to what `hydra_replay score`, `dump`, `target` or `schedule` print today.
- Settling any of the eight differences under "What changes for the user's numbers" ahead of the comparison.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The video tool links only `hydra_platform` and sees no engine header | S1; answer 1 | VR1 | TW1's case on `hydra_fcvideo` with no exception row, and its red run with `hydra_core` added |
| Every game answer comes from a Hydra-side command that calls the map's owner | "What sits where" | VF1, VC1, SQ1 | VF1's and SQ1's tests call the owner and compare; VC1's reviewer names each call |
| The readings file states no game answer | VR2 | VR2 | The reviewer's read of the field list; no "Star Power on" field |
| The report text computes nothing | VR3 | VR3 | The reviewer's read of `report` for any sum, difference or comparison |
| No rule is copied from the Python, and no gap is filled | S3 | SM0, VC1, SQ1 | SM0's `none` rows go to the user; VC1 prints "not available" for a row with no owner; SQ1 waits for question 1 |
| The rows the map lacks get a scout, not a planner's guess | "Rows the video map lacks" | SM0 | SM0's eight rows, each with an owner quoted or a search named |
| No test uses a made-up frame or chart | G3 | VF1, SQ1, VR1, VR2 | VF1 and SQ1 name `testdata/input`; VR2's tests name the copied pictures, `digits.json` and `score` output on corpus charts; VR1's missing-file test builds no video |
| No code, test or data file names a video path or id; nothing reads `refs.json`; no test opens a video | S5; "Read this first" | VR1, VR2, VR3, VC1, CMP-V | The reviewer's grep in VR2, VR3 and VC1; VR1's missing-video test names no video; CMP-V's clean `git status --short` |
| `hydra_fcvideo` has no `refs` command | "`hydra_fcvideo`, the walled tool" | VR3 | VR3's grep of its files and `main.cpp` |
| `refs.json` is not copied, and `digits.json` moves without its three video keys | "`hydra_fcvideo`, the walled tool" | VR2 | VR2's hash compare, its grep for `refs.json` and its read of the `digits.json` diff |
| The digit reader reads each copied picture as its digit | VR2 | VR2 | VR2's ten-picture test and its size check against `digits.json` |
| The two bar pictures move, because the end-screen reader uses them as reference tiles (row P29) | VR2 | VR2, VR3 | VR2's hash compare; VR3's reviewer names the line where `results.*` reads them |
| A test of the score-box step reads real `score` output | VR2 | VR2 | VR2's test makes the output from a `testdata/input` chart and calls M8's owner |
| A missing video or program fails and never skips | VR1 | VR1 | VR1's missing-file test on a path where no file exists |
| The two tools are compared once, before SR3, on videos that are on the machine that day | CMP-V | CMP-V | CMP-V's table, one line per video run, in its report to the user |
| Every difference is traced and shown to the user | CMP-V, CMP-S | CMP-V, CMP-S | The file and line on each side, per difference; untraced ones named as such |
| No number is changed to make the two tools agree | S2 | CMP-V | CMP-V's report names each tool's commit, and `git status --short` is clean in both repos |
| A video that cannot be compared is listed, and having none compared holds the switch | CMP-V | CMP-V | CMP-V lists it as not compared with the reason; with none compared, the user is told and SR3 waits for the user |
| Question 3's example comes from a video CMP-V used | Question 3 | CMP-V | The question's text holds a line from one of CMP-V's Python reports |
| The Python is deleted only after the comparison is shown | S4 | CMP-V, CMP-S | Both tasks end before SR3; SR3 is the parent's task |
| `find` adds no second notes-file or stem rule | VF1 | VF1 | VF1's two tests against `pick_notes_file` and `is_song_stem` |
| A tier on an edge gets the band below | SQ1 | SQ1 | SQ1's test against `tier_for` |
| The far-squeeze command has no chart reader of its own | SQ1 | SQ1 | The reviewer's grep of `tools/replay_far.cpp` |
| The far list is built only if the user keeps it | Question 1 | SQ1 | SQ1's `Waits for: question 1` |
| The labels are citable | "The user's answers" | PRE1 | PRE1's fixed-string grep |
| Two builds, three at most | "Builds" | VF1 to SQ1 | The main session's build log |
| SR3's callers are all listed | "SR3's callers" | CMP-V | CMP-V's report repeats the grep of skills, agents, commands and memory and compares it with the list |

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
| P10: `hydra_platform` holds the one place a program is started. | code | `src/app/launch_program.h:1` `// Starting a program with CreateProcessW: the one place a command line is` and `CMakeLists.txt:337` `src/app/launch_program.cpp` | checked 2026-11-28 |
| P11: `hydra_replay` times a chart at a song speed, and its score output holds the section markers. | code | `tools/replay.cpp:170` `"Every command but selfcheck takes --speed N: time the chart at a song\n"` and `tools/replay.cpp:537` `{"sections", sections},` | checked 2026-11-28 |
| P12: The replay record holds the fill flag and the on-screen running total, and disowns the disc just after Star Power ends. | code | `src/core/replay.h:191` `bool is_fill = false;` and `src/core/replay.h:223` `int64_t cum_onscreen_total = 0;` and `src/core/replay.h:207` `It is Hydra's figure, not a` | checked 2026-11-28 |
| P13: The Python decodes by starting ffmpeg as a child program. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\frames.py:728` `cmd = [ffmpeg, "-v", "error"] + head` | checked 2026-11-28; only this line and the grep hits around it were read |
| P14: The Python finds the score box from the engine's predicted digit changes. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:239` `stretch and the next, the engine says exactly which decimal places of the` | checked 2026-11-28; the README, not `hud.py`, was read |
| P15: The Python compares the end screen's squeeze points with its loss table and only warns. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:703` `disagreement is a warning in the report, never a failure and never a changed` | checked 2026-11-28 |
| P16: `analyze.py` holds the functions that answer rows M1 to M4, and the stored-path match. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\analyze.py:96` `def executed_path(curve, sp_windows, fps):` and `C:\Users\Patrick\Downloads\Hydra\video-tools\analyze.py:325` `def match_stored_path(acts, dumped):` and `C:\Users\Patrick\Downloads\Hydra\video-tools\analyze.py:520` `def attribute(chord, increments):` and `C:\Users\Patrick\Downloads\Hydra\video-tools\analyze.py:798` `def full_combo_check(samples, plain_onscreen, drops, fps):` | checked 2026-11-28; the definition lines were read, not the bodies |
| P17: The skill runs the squeeze scout and the video tool by path. | code | `C:\Users\Patrick\.claude\skills\analyzing-sp-squeezes\SKILL.md:15` `py C:\Users\Patrick\Downloads\Hydra\squeeze-tools\squeeze_scout.py "<chart name>"` | checked 2026-11-28 |
| P18: The memory index names the video scripts. | code | `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\memory\MEMORY.md:48` `fcvideo.py + hydra_replay, check_refs.py, --legacy-fills for CH 1.0.` | checked 2026-11-28 |
| P19: Hydra files name the tools without running them. | code | `tools/replay_json.h:46` `// reads one element of it back, and fcvideo reads the rest.` and `tests/test_replay.cpp:934` `// fcvideo, which lives outside this repo, reads these activation` | checked 2026-11-28 |
| P22: The repo already holds a PNG reader. | code | `CMakeLists.txt:311` `# ---- hydra_image: the single stb_image TU (shared PNG/JPEG decode) --------` | checked 2026-11-28 |
| P23: The engine's notes-file rule, stem rule, speed limits and search rule are where the map says. | code | `src/parse/chart_files.h:56` `// the notes file, when a song has both: the first notes.mid wins; with none,` and `src/app/preview_source.h:178` `is a song stem: an audio file (is_audio_filename) whose` and `src/core/model.h:134` `inline constexpr int kMinSpeedPercent = 10;` and `src/app/library_query.h:1` `// The library search box's rules, in one place: how text is folded for` | checked 2026-11-28 |
| P24: The Python's flat hit window is 85 ms, and the engine says its 85 is not the game's hit window. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\analyze.py:35` `HIT_WINDOW_MS = 85.0` and `src/core/model.h:116` `constexpr double kTimingStepMs = 85.0;` and `src/core/note_window.h:4` `// Clone Hero sizes each note's window from the gaps to its two neighbours.` | checked 2026-11-28 |
| P25: The side repo's `digits.json` names one video by file name and id, and holds its hash. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\digits\digits.json:2` `"source_video": "Swim to the Moon Pro Drums FC [OoE7PMv-ekk].mkv",` and `C:\Users\Patrick\Downloads\Hydra\video-tools\digits\digits.json:3` `"source_md5": "2125e2d16d115bf2f621038af79cce50",` | checked 2026-11-28; the keys were grepped, the rest of the file was not read |
| P26: The Python reads `source_video` only to print it. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\ocr.py:256` `where = digitset.meta().get("source_video", "?")` | checked 2026-11-28; a grep of the repo's Python for the three key names hit only `digitset.py`, `digitset_test.py` and `ocr.py`, each inside a message; the lines around them were not read |
| P27: `hydra_tests` already compiles a source file of a tool under `tools/`. | code | `CMakeLists.txt:1025` `target_sources(hydra_tests PRIVATE tools/hydra_mcp/win_process.cpp)` | checked 2026-11-28 |
| P28: The Python tool can be told to ignore its cache. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\fcvideo.py:2979` `p.add_argument("--no-cache", action="store_true",` | checked 2026-11-28 |
| P29: The end-screen reader uses the two bar pictures, by listing the side repo's `refs` folder. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\resultscreen.py:38` `REFS = os.path.join(HERE, "refs")` and `resultscreen.py:128` `for name in sorted(os.listdir(REFS)):` | checked 2026-11-28; the folder holds `bar_classic.png` and `bar_current.png` only |
| U1: The labels under "The user's answers that bind this plan" are the user's. | unchecked | Quoted in the brief only; `docs/sessions/index.md` holds no card for this session yet. | PRE1 |
| U2: TW1's wall lets a tool link `hydra_platform`, and `hydra_replay` is on its exception list. | unchecked | TW1 is not merged. Its case and list were read on its own branch, which names no place on this branch to cite; on main, `CMakeLists.txt` shows `hydra_mcp` linking `hydra_platform` already. | VR1 |
| U3: The owner-wall plan's AL2 does not refuse a new engine header in `hydra_replay`. | unchecked | AL2 is on an unmerged branch and was not read; `CMakeLists.txt` on this branch holds no such gate. | VF1 |
| U5: A walled tool may compile `third_party/stb` and `third_party/json` under TW1's case. | unchecked | TW1's rule for third-party folders was not read; `CMakeLists.txt` shows other targets including the JSON folder. | VR1 |
| U6: A test helper scans `testdata/input` into a library `LibraryQuery` can search. | unchecked | Not searched for; `src/app/library_query.h` was read at its first line only. | VF1 |
| U7: TW1's wall lets `hydra_tests` compile a source file of the walled `hydra_fcvideo`. | unchecked | TW1's case was not read for test targets; `CMakeLists.txt` shows `hydra_tests` compiling a `hydra_mcp` file today (row P27). | VR2 |
