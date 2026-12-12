# Stage Tour support: the mode, the analysis and the Preview

Written 2026-12-12 on branch `claude/stage-tour-plan`. Nothing here is built yet, and nothing starts without the user's yes (agent rule 3).

## The short version

When this is done, the toolbar has a two-button switch, **Clone Hero | Stage Tour**. In Stage Tour mode you click **Game folder...** and Hydra shows where it found your own Stage Tour install. You click **Scan library** and get the game's songs in the Library. You analyze a song and open its **Paths**, **Preview** and **Stars** tabs, and you can open it in the **Path Builder**. Stage Tour has its own **Analysis settings** popup and keeps its results in `hydra_stagetour.db`, apart from Clone Hero's `hydra.db`. Clone Hero mode looks and decides exactly as it does today.

The screens are the approved mockup, `docs/mockups/two-modes/Main.dc.html`. This plan builds to it and does not redesign it.

The work has five phases. Phase 0 finishes reading the game's code for the facts still marked unchecked below. Phase 1 teaches the engine to take a game's rules from one place. Phase 2 gets the songs out of your install. Phase 3 builds the mode, the screens, the Preview and the audio. Phase 4 checks Hydra's numbers against the game.

## What the user asked for

No single proposal with a "Plan it" answer exists for this plan. The request is the user's own typed words, copied here from the planner's brief.

From session 279f1780-5354-454e-bd01-912896598f3f:

- "i want to add support for stage tour pathing. the first step is to dig into the code and song data."
- "the way we would implement this is to detect the user's install and use their files. note that down."
- "commit it. so my idea is to have two modes for the app; hydra and stage tour. stage tour would have its own analysis settings and its own database. what would this look like? create a mock design"
- On the first mockup: "the path builder can just use the stage tour logic?"
- "you didnt even check to see how stage tour spawns fills? thats a pretty important thing to check. also, why would safe paths be gone? if anything its simpler because theres no dynamic hit window"
- "nothing in your mockup is clickable. its just a static page."
- After the fixed, clickable mockup: "alright that looks good. is there anything else that could affect score that hasnt been looked at yet?"

From session f41912df-a0e6-4df8-8d9b-52bdea2126f5:

- "continue the stage tour work. start planning the interface and analysis code"
- "the plan should also cover viewing stage tour songs in the preview"

## The central design: one table of game rules

This is the one idea the whole plan hangs on.

Today each Clone Hero rule sits inside its owner as a bare constant or a fixed branch. The star multipliers are an array in `src/core/stars.h`. The cymbal bonus is a constant in `src/core/model.h`. The fill deadline is a check in the engine. Stage Tour answers the same questions with different values.

The plan adds one new value, `GameRules`, in a new file `src/core/game_rules.h`. It is a plain struct with one field per rule that differs between the two games. It has exactly two instances: Clone Hero's and Stage Tour's. A `Song` carries the instance it was read under, and the reader sets it.

Every owner the maps mark "differs" keeps its name, its file and its job. It stops reading its own bare constant and reads its field of `GameRules` instead. So one owner still answers each question, for both games. No owner is copied, and no second function answers a question a first one already answers.

Three rules keep this honest.

1. **Clone Hero's instance is today's values, moved and not retyped.** It is filled from the existing named constants, such as `kCymbalBonusPoints`. Where today's rule is a branch and not a number, the field is a small enum, and Clone Hero's value picks today's branch. So in Clone Hero mode every owner returns what it returns today.
2. **Stage Tour's instance holds only values read from the game's code.** Each field's comment names the game method it was read from. A field whose premise row below is still `unchecked` is not filled until Phase 0 settles it. The plan makes up no Stage Tour rule.
3. **`GameRules` is not `core::Rules`.** `Rules` holds the user's own judgment calls from `hydra_rules.ini` (premise P1). `GameRules` holds facts about a game. The two stay apart.

The section "How each map row is used", after the owner map, ties every differing row to this design.

One part of Stage Tour is not a differing value: getting the songs. Finding the install, reading the package, decrypting and reading the chart are new code, because the maps found no owner (rows OA1, OA2, OI1:01, 03, 04, 05, 08, 13, 28). The brief says which of the user's words each answers; the tasks repeat it.

## Global Constraints

- **GC1.** Clone Hero mode shows and decides nothing different. "How the plan proves Clone Hero is unchanged" below says how this is checked.
- **GC2.** Stage Tour results live only in `hydra_stagetour.db`. Nothing Stage Tour is ever written to `hydra.db`.
- **GC3.** Stage Tour has its own analysis settings. Changing a setting in one mode never changes the other mode's settings.
- **GC4.** Hydra reads Stage Tour songs only from the user's own install. The repo, the installer and every test fixture hold no Stage Tour song, key asset or copy of `AssetLoading.dll`.
- **GC5.** Every Stage Tour screen shows the text and rows of the approved mockup.
- **GC6.** The Path Builder opens a Stage Tour song under Stage Tour's rules.
- **GC7.** Stage Tour mode keeps the Safe paths setting.
- **GC8.** The Preview plays a Stage Tour song: its notes, its Stage Power, its fills and its audio.

Standing rules this plan obeys get no promise row, because a rules page already says them. Decrypted songs stay out of the repo and are never shared (`docs/stage-tour/README.md`, line 221). Hydra checks the package's magic and version and stops with a plain message when they change (same page, line 425). A screen decides nothing and shows only engine values (`docs/agents/agent-rules.md`, line 23). Agents never build, and the main session builds once per join after review (same page, line 20). A step holds at most one never-tried call (`docs/agents/premise-map.md`, "The call list of a live step"). A GUI change is checked headless for behaviour and in the real app for looks (`docs/agents/ui-testing.md`, lines 9 and 10). No whole-library run happens without the user's yes in chat (agent rule 8).

## Builds

There are three builds, each of one join branch after its reviews (premise P40).

1. **Build 1** is the Phase 1 join. It changes shared engine code, so the main session runs the whole `hydra_tests` suite on it, and the Clone Hero comparison below.
2. **Build 2** is the Phase 2 join. It adds the readers and the command-line way in.
3. **Build 3** is the Phase 3 join. Every `src/ui` change in the plan is in this one join, so one real-app check covers them all (premise P41).

## How tests work with no Stage Tour data in the repo

Tests write their own input. A test builds a small made-up song package, a made-up Steam folder tree or a made-up compiled chart in its scratch folder, and the real code reads it. A file a test writes for the real code to read is input, not a fake (premise P42).

One piece cannot run in a test: the game's own `AssetLoading.dll`, which does the decrypting. So decrypting sits behind one small interface. The real one loads the user's DLL. Tests use a pass-through one, and write their package unencrypted. Everything after it (the package index, the chart reader, the engine, the screens) is the real code.

The real DLL path is checked only on this machine, by the main session, with a new small tool, `hydra_stcheck`. It reads the user's install, decrypts every chart in memory and reports that each one parses with no bytes left over. It writes no decrypted file.

## How the plan proves Clone Hero is unchanged

Three checks, all run by the main session on Build 1 and again on Build 3.

1. **Same stored results.** Before any change, the main session analyzes `testdata/input` with main's build and keeps the database. After the join it does the same with the join's build. `hydra_compare_db` must exit 0, which means every table is the same in both files (premises P38, P39).
2. **No existing test changes its expectation.** `git diff main..<join> -- tests` may add files and add cases. It may not change or remove an existing check. The reviewer reads that diff and says so in its sign-off.
3. **No Clone Hero record goes stale.** `git diff main..<join> -- src/store/stored_versions.h` shows the `kResultsStamp` and `kChartMetaStamp` lines untouched (premise P21). Stage Tour gets its own stamp beside them.

In the Build 3 real-app check, the main session also captures the Clone Hero Library, Paths tab, Stars tab and Analysis settings popup on a copy of the user's database, before and after, and shows the pairs to the user.

## Owner map

The two maps below are pasted unchanged from the scouts' hand-backs. The analysis map comes first, then the interface map.

## Owner map (analysis side)

Written by an owner-map scout on 2026-12-12, read-only, at main cb9754cc1. Pasted unchanged from its hand-back.

Stop check first. Nothing I found contradicts the user's words. Two rows have Status `none` (the user's install, decrypting the song package), so by the rules of docs/agents/owner-map.md the work stops there until the main session takes them to the user. The user already said in session 279f1780 "the way we would implement this is to detect the user's install and use their files", so the question is how, not whether. I did not propose how.

Quotes are the owners' own comments, trimmed. "Matches" means the owner's rule agrees with docs/stage-tour/README.md; "differs" says how. I read the code for every owner named. Where I only read a comment, or did not trace a path to its end, the row says "unchecked".

| Question | Owner | Its own words | Status |
|---|---|---|---|
| OA1: Where is the player's Stage Tour install on this PC (Steam library list, app 4452700)? | none | none | `none`. Searched src, tools and CMakeLists.txt, case-insensitive, for libraryfolders, appmanifest, steamapps, STpc, songs.pac, AssetLoading and "stage tour": zero hits. The nearest code is the chart-folder list the user types in (`Settings::chartfolders`, `src/app/config.h:154`), which answers "which folders hold charts", not "where is a game install". |
| OA2: How are a song's chart bytes got out of songs.pac (package header, index, key assets, the game's own DLL)? | none | none | `none`. Searched src, tools and CMakeLists.txt for decrypt, rijndael, md5, sha, AssetLoading and STpc. Only these hits: audio decoding (`src/audio/vorbis_reader.cpp`, `src/audio/stem_reader.cpp`, `src/core/audio_sniff.cpp`), update-file hashing (`src/app/update_verify.cpp`) and the chart-file md5 (`src/app/analysis.h:97-121`). None reads a package. |
| OA3: Which file or entry is a chart, and which reader opens it? | `ChartFormat` / `chart_extensions()` (`src/parse/chart_files.h:20-33`); dispatch `load_songpath_reading` (`src/parse/song.h`, near the end) | "Which file is a chart, decided once for the library scan and the parser." and "The one dispatch on the extension of `path`" | `found`. Differs: it dispatches on a file extension (Mid, Chart, Sng, Srb). Stage Tour songs sit inside one package, and the chart is a compiled `STct` track set with times in microseconds. No reader for it exists. |
| OA4: Which difficulties does a chart offer, and which notes does each play? | `enum class Difficulty { Expert, Hard, Medium, Easy }` (`src/parse/chart_reading.h:19`); `ChartReading` (`:32`) | "the four choices that pick which notes a chart is read as (the difficulty, Pro Drums, 2x Bass and Note Shuffle), and the song speed" | `found`. Differs: Stage Tour has Beginner (plays the Easy notes) and Expert+ (Expert notes with a different kick set). Hydra has neither. Pro Drums, 2x Bass and Note Shuffle have no Stage Tour counterpart in the README. |
| OA5: Which kicks does a difficulty play (Expert vs Expert+)? | `Chord::apply_2x_bass` (`src/core/model.h:295`), `Chord::add_kick`, `ChordNote::is2x` (`:202`) | "Clone Hero's 2x Bass setting: off removes every 2x kick" | `found`. Differs: Hydra's rule is a global 2x-kick on/off. Stage Tour keeps or drops individual kicks per difficulty by flag (35 of 128 charts), and a note left with no lanes is dropped. |
| OA6: How are cymbals and pads read, and how do four-lane drums fold them? | `convert_drum_pads` (`src/parse/song.cpp:472`); `cymbal_counts` (`src/core/song.h:286`); `ChartReading::prodrums` | "the one place a chart's raw pads become the chord's four lanes" | `found`. Differs and unchecked: Stage Tour folds a pad and the same colour's cymbal into one lane when four-lane. A Hydra chord holds one note per colour (`Chord::kLanes`, `model.h:239`), so it cannot hold both. |
| OA7: Which notes does a disco flip change, and when does it run? | `Chord::apply_disco_flip` (`src/core/model.cpp:226`); the call `if (pro && in_disco)` (`src/parse/song.cpp:530`) | "A disco section swaps red and yellow only under Pro Drums." | `found`. Differs: the README says flips run only in four-lane drums (marked inferred there). Hydra runs them only with Pro Drums on, the opposite. The README says the swap changes the activation lane on 16 Expert fills in 4 charts. |
| OA8: Which notes make up a Stage Power phrase, and which chord pays it? | `close_sp_phrase` (`src/parse/song.cpp:418`); `SongTimestamp::flag_sp` (`src/core/song.h:36`) | "A phrase covers the ticks start <= t < end... and the last chord inside it gets the phrase." | `found`. The span rule matches (start ≤ t < end). Differs: Stage Tour counts one hit per lane and a phrase pays only if every lane of every note is hit, on the press that hits the last lane. Hydra flags one chord and assumes every path hits every note (`Path::chart_base_score`, `model.h:996-1000`). |
| OA9: How much meter does a completed phrase add? | `kMeasuresPerSpBar = 2`, `sp_bars_to_measures` (`src/core/timing.h:284-287`) | "One bar of Star Power lasts two measures. Every 'how long does this much SP run' call to plusmeasure goes through this" | `found`. Matches: a phrase adds 2 measures (25 units). Hydra's "bar" is one phrase; Stage Tour's bar is 8 measures. |
| OA10: What is one measure, and how long is it in ticks and ms (meter unit, odd time signatures)? | `MeasureCount` (`src/core/timing.h:213`), `SongTiming::plusmeasure` (`:327`), `apply_timesig` (`src/core/song.h:266`) | "Clone Hero's continuous measure count (its Star Power drain)... a part measure before a mid-measure change counts as its share of the old measure." | `found`. Matches for a plain 4/4, 3/4, 6/8 or 7/8 chart (ticks per measure = resolution × 4 × numerator ÷ denominator). Differs: Stage Tour rounds a mid-measure signature change up to the next whole measure. Differs: `tick_after` floors to a whole tick; Stage Tour rounds time to ticks half-to-even and ticks to time by truncation. |
| OA11: What does the tempo map and time-signature list of a chart look like, and how do ticks become time? | `Song::bpm_changes` / `tpm_changes` / `timesig_changes` (`src/core/song.h:135-141`); `MsIndex` (`src/core/timing.h:83`) | "Built from a bpm map (tick -> BPM) and the working resolution... Every ms it gives is played time" | `found`. Differs: Hydra's `MsIndex::at` does not use Stage Tour's conversion (microseconds stored as differences, ticks derived at load from a fixed resolution of 480). |
| OA12: How much meter must be held to deploy? | `kSpActivationBars = 2` (`src/core/timing.h:59`); check `if (p.sp_bars < kSpActivationBars) return false;` (`src/search/engine.cpp:1325`) | "Clone Hero's rule: an activation needs two banked bars of Star Power." | `found`. Matches: 2 phrases = 4 measures = half a bar. |
| OA13: How much meter can be held, and what happens to meter past the cap (also during Stage Power)? | `kCloneHeroSpCap = 4` (`src/core/model.h:37`); `max_sp_bars` (`src/search/graph.cpp:308`); `ScoreGraph::extend_deacts` (`:317`) | `extend_deacts`: "min(ext, ceiling): ceiling only when it is strictly earlier... the meter was full to the cap on this phrase, and from here on the SP end is measured from this collecting note" | `found`. Matches in effect: 4 bars × 2 measures = 8 measures, and the clamp stops the end sitting more than 8 measures past the collecting phrase. Unchecked: whether the clamp's arithmetic equals Stage Tour's "cut the meter back, then move the end". |
| OA14: When does Stage Power end for a deployment, and what moves the end? | `ScoreGraphEdge::activation_initial_end_times` (`src/search/graph.cpp:407-410`); `Activation::sp_end_steps` (`src/core/model.h:692`) | "Every place this window's SP end moved, in order, as the search did it. The first step is the activation." | `found`. Matches: end = activation tick + meter in measures, extended 2 measures per phrase collected inside (`SpEndKind::Collected`), clamped at the cap. Differs: Hydra anchors the end on the activation note's charted tick; Stage Tour anchors it on the press (a late press moves the whole window). Hydra models that as a frontend timing error (OA17). |
| OA15: Is a press at or after the Stage Power end still doubled (the boundary)? | `paid_by_sp_walk` (`src/core/backend_value.h:28`), `after_sp_end` (`:34`), `counted_without_squeeze` (`:43`); `Rules::backend_leeway_ms` (`src/core/rules.h:32`) | "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)" and "A backend note less than this many ms after the SP end still scores under SP." | `found`. Differs: Stage Tour's end is exclusive (a press exactly on the end is not doubled; the cut-off falls half a measure tick before the end's time), and it has no 3 ms leeway. Hydra counts a chord at the end tick as inside and a chord up to 3 ms past as still inside. |
| OA16: On a chord at the end (or the activation chord), which lanes are doubled? | `sqout_pays_outside` (`src/core/scoring.cpp:63`); `Rules::sqout_rule` (`src/core/rules.h:19-22`, FirstNote or WholeChord); the activation chord is paid whole: `frontend_sp_points` (`src/search/graph.cpp:224`, `src/search/engine.cpp:1366`) | `sqout_pays_outside`: "which notes the game pays outside Star Power when a chord is squeezed out. FirstNote takes note 0 only; WholeChord takes every note." | `found`. Differs: Stage Tour scores each lane at the moment of its own press, so lanes hit before the activation lane are not doubled and lanes after it are. Lanes hit before the end are doubled and after are not, in the player's order. Hydra's rule is a chosen note or the whole chord, and it pays the whole activation chord doubled. |
| OA17: How does an early or late press on the activation note move where Stage Power ends? | `TransferScale` (`src/core/model.h:436`), `frontend_transfer_scales` (`src/core/squeeze_rating.h`), `Activation::transfer_post` (`model.h:775`) | "How frontend (activation-hit) timing error transfers to the SP end. SP length is measure-based, so hitting the frontend d ms off moves the SP end by r*d ms" | `found`. Matches in kind (the end moves with the press, by measure). Unchecked: Stage Tour rounds the press to a measure tick (half-to-even). |
| OA18: Which fill chord carries the activation, and where do fills come from? | Fill placement `place_authored_fills` (`src/parse/song.cpp:383`); `Song::check_activations` (`src/core/song.cpp:136`) generates fills when a chart has none | `place_authored_fills`: "The candidates are the last chord at or before the fill end... and the first chord after the end, which must be inside the landing window." | `found`. Differs: Stage Tour's fills come only from the chart and the activation is the last note inside [start, end] that has a non-kick lane (kick-only notes never carry it). Hydra lands the fill on the nearest chord with a slop (`Rules::fill_land_slop_beats`), and generates fills for a chart with none (Stage Tour has no generator). |
| OA19: Which lane of the activation note starts Stage Power? | `Chord::activation_note` (`src/core/model.cpp:330`); `activation_place` (`src/core/scoring.cpp:52`) | "the pad with the highest lane_bit, and the kick only when the chord has no pad." | `found`. Matches the pad order in the README (green cymbal, blue cymbal, yellow cymbal, green pad, blue pad, yellow pad, snare). Differs on a kick-only chord: Hydra returns the kick, Stage Tour never uses a kick-only note. |
| OA20: May a fill be taken right now (fill deadline, early fill window)? | `fill_refuses`, `fill_e_offset`, `is_e0` (`src/core/model.h:374-382`); `activation_fill_deadline_ms` (`src/search/graph.cpp:62`); `FillDeadlineRule` (`src/core/song.h:29`); check at `src/search/engine.cpp:1330-1331` | "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window." | `found`. Differs completely: Stage Tour has no fill deadline and no early fill window. The only test is meter ≥ half and Stage Power off at the press. |
| OA21: What happens to a fill the player skips? | Charge `charge_passed_fill` (`src/search/engine.cpp:1202`); `passed_fill_note_pays_plain` (`src/core/scoring.cpp:202`); `Activation::skipped_fill_ticks` (`src/core/model.h:713`) | `passed_fill_note_pays_plain`: "Clone Hero 1.1 hits that note without its ghost or accent mark" | `found`. Differs: Stage Tour hits the activation lane for the player (50 × the multiplier, streak +1, no deploy), only when Stage Power could deploy, and only that lane. Hydra's loss is a ghost/accent mark, which Stage Tour scoring does not have. A skipped chord's other lanes must still be hit. |
| OA22: Does the phrase on the activation note count toward the meter needed for that activation? | Graph build order: the phrase is put on the edge into the fill node before the activation edge is added (`src/search/graph.cpp:218-224`) | none claims it | `found`, with a likely difference to confirm: the README says the half-bar check runs before that same note's phrase credit, so that phrase does not count. By my read of `graph.cpp:165-236` Hydra counts it. I read the graph build, not the engine end to end, so this is unchecked. |
| OA23: How does the streak grow and what multiplier does it give? | `to_multiplier` (`src/core/timing.h:39`), `kX2StartCombo`/`kX3StartCombo`/`kX4StartCombo` = 10/20/30 (`:33-35`); `category_scores` (`src/core/scoring.cpp:75`) | "The combo multiplier at each end of a chord" / "x2 from the first, x3 from the second and x4 from the third, which is the top." | `found`. Matches: the combo rises per note (per lane) before the note is scored, and caps at 4x. |
| OA24: How much is Stage Power's multiplier? | `kStarPowerMultiplier = 2` (`src/core/timing.h:56`); `category_scores` (`src/core/scoring.cpp:98`) | "Star Power pays a chord's value once more (CategoryScores::sp), so the game shows the combo multiplier doubled while it runs." | `found`. Matches (2x, so 8x at the cap). |
| OA25: What is one lane worth before the multiplier? | `ChordNote::basescore` / `plain_basescore` (`src/core/model.cpp:84-91`); `kNoteBasePoints = 50`, `kCymbalBonusPoints = 15` (`model.h:176-177`) | "The cymbal's +15, the solo's 100 per note, and the multiplier steps... are Clone Hero's values" | `found`. Differs: Stage Tour pays a flat 50 per lane, with no cymbal bonus and no accent/ghost doubling (HOPO, cymbal, accent, ghost, grade pay nothing extra). |
| OA26: Which chords can gain by hitting their lanes in a different order (multiplier squeeze)? | `MultSqueeze::applies` (`src/core/model.cpp:391`) | "A chord whose notes are all worth the same has nothing to squeeze." | `found`. Differs: with every lane worth 50, the rule never applies for Stage Tour. The mockup's Stage Tour breakdown has no such row. |
| OA27: Which notes are in a solo and what does it pay? | `find_solo_sections` (`src/parse/song.cpp:76`); `solo_bonus` (`src/core/scoring.cpp:142`); `kSoloBonusPerNote = 100` (`model.h:179`) | "Solo bonus: this many points per note hit inside a solo section." | `found`. Matches: 100 per lane press, kicks included (`Chord::count` counts the kick), unmultiplied, left out of stars. Timing of payment differs but does not change a path's total. |
| OA28: What does a drum roll do to a path's score? | `Song::drum_lanes` (`src/core/song.h:188`), `light_drum_lanes` (`src/parse/song.cpp:205`) | "Display only: nothing in the search or the stored record reads it." | `found`, display only. Matches the README in effect: a roll changes no points on a path where every note is hit. |
| OA29: How does a flam score? | `Chord::apply_flam_conversion` (`src/core/model.cpp:243`); `emit_chord_timestamp` (`src/parse/song.cpp:526`, .mid only) | "MIDI charts carry a flam marker that converts the chord, while the .chart format has no such marker" | `found`. Differs: Hydra adds a second note; in Stage Tour the second press of a flam scores nothing and a flam is optional (flam flags are in Expert and Expert+ only). |
| OA30: How wide is the hit window for a drum press? | `window_side_ms`, `kWindowFrontMs = 37.5`, `kWindowBackMs = 85.0` (`src/core/note_window.h:35-54`); `kTimingStepMs = 85` (`model.h:116`) | "Clone Hero sizes each note's window from the gaps to its two neighbours." and, of `kTimingStepMs`, "It is not the game's hit window" | `found`. Differs: Stage Tour's window is fixed, 70 ms each side, scaled by max(1, speed ÷ 100) for song speed. |
| OA31: Which phrase can be squeezed in or out at a Stage Power end, and within what distance? | `squeeze_window_phrases`, `offered_phrase` (`src/core/sqout_chord.h`); `kSqueezeWindowMs = 500` (`src/core/model.h:141`) | "Every SP phrase chord strictly inside the squeeze window around `sp_end`" | `found`. Matches in kind. Unchecked: Stage Tour's phrase pays at the press of its last lane and extends the end at once (after that press is scored). |
| OA32: How tight is a squeeze or early press, in ms, and is it inside the user's limit? | `squeeze_difficulty` (`src/core/model.h:317`); `timing_within_limit` (`:349`); `EngineOptions::ms_filter` (`src/search/engine.h:30`) | "the user's Path limit in the search" | `found`. Matches in kind. Its numbers (window, 2.0 ms difficult floor, 85 ms steps) are Hydra's. |
| OA33: Is a squeeze or early press safe (inside the window)? | `squeeze_window_ends`, `early_fill_row`, `safe_is_short` (`src/core/note_window.h:199-214`); `EngineOptions::safe_paths` (`engine.h:48`); `Engine::judge_safe` (`engine.cpp:1609`) | "drop outright every path that holds a squeeze or early fill whose Dynamic Hit Window row reads short" | `found`. Differs: it reads the per-note dynamic window and the early-fill row, neither of which exist in Stage Tour. |
| OA34: Which paths does the search keep and in what order (score range)? | `DepthMode` (`src/search/engine.h:20`); `Engine::outside_depth_band` (`src/search/engine.cpp:1626`); `run_search` (`engine.h:78`); `analyze_chart` (`src/search/pather.h:248`) | "Scores keeps the top depth_value + 1 distinct scores, Points everything within depth_value points." | `found`. Matches (rule-independent). |
| OA35: What is the best path that skips nothing (the "all-0" path)? | `allzero_activation` (`src/core/model.h:426`); `search_allzero` (`src/search/pather.h:70`) | "It passed over no fill, or exactly one that was its early fill" | `found`. Differs: it is defined through skips and the early-fill (E1) rule. Stage Tour has no early fill, so its meaning would need a Stage Tour answer. |
| OA36: What is a path's score and its breakdown lines? | `Path` score fields (`src/core/model.h:944-949`); `score_total` (`:184`); `build_score_breakdown` (`src/app/path_view.cpp:528`) | "Each note is priced once, as ChordNote::basescore... and every share below is read off that one value." | `found`. Differs: Hydra's lines are Notes, Combo Bonus, Star Power, Solo Bonus, Accent Notes, Ghost Notes. The mockup's Stage Tour breakdown shows Notes, Streak Bonus, Stage Power, Solo Bonus, with no accent or ghost lines. |
| OA37: What is the chart's base score and how many stars does a score earn? | `Path::chart_base_score` (`src/core/model.h:1001`); `star_cutoff`, `kStarMultipliers`, `kMaxStars = 7` (`src/core/stars.h:20-25`) | "A star's cutoff is the chart's base score times a fixed multiplier, rounded up" | `found`. Differs: Stage Tour uses six thresholds at base × 0.5, 1, 1.75, 2.5, 3.4, 4.2 (rounded up), 0 to 6 stars, and its base is 50 per lane. Hydra's multipliers are 0.1, 0.5, 1.0, 2.0, 2.8, 3.6, 4.4. The rule "score minus solo" matches. |
| OA38: How fast can the song be played, and what does speed change? | `Song::set_speed_percent` (`src/core/song.h:212`); `kMinSpeedPercent = 10`, `kMaxSpeedPercent = 5000` (`model.h:134-135`) | "Clone Hero's song speed setting, a whole percent: its default and its two limits" | `found`. Differs: Stage Tour offers 75% to 125%, and only widens the hit window above 100%. |
| OA39: What per-activation facts does a path row show (start measure, bars spent, squeeze, skipped fills, meter left over)? | `Activation` (`src/core/model.h:653`), `Activation::sp_meter` (`:702`), `Path::leftover_sp` (`:932`); `format_measure` (`src/core/timing.h:369`); row builder in `src/app/path_view.cpp` | "Bars of SP this activation spends: one per stored arrival." | `found`. The row's data fits. Differs: bars and "squeeze in/out" are in Hydra's words; "m32.1.0" uses the Clone Hero beat-line grid (`MeasureIndex`, `timing.h:153`). |
| OA40: How full is the meter at a moment (gauge)? | `Activation::meter_bars_at` (`src/core/model.h:751`) | "Bars of SP left in the meter at `tick` while this window runs" | `found`. Matches in kind (counts in 2-measure bars). |
| OA41: Where are results stored and keyed (own database, own settings)? | `db_path()` (`src/app/config.cpp:100`); `store::Lens` (`src/store/record_store.h`); stamps (`src/store/stored_versions.h`); `kAnalysisFields` (`src/app/config.h:388-400`) | "`profiles` — one row per set of settings a record is filed under" | `found`. Differs: one fixed `hydra.db` next to the exe. The key holds Clone Hero-only parts (`legacy_fills`, early-fill window, Pro Drums, 2x Bass, Note Shuffle, SP cap). |
| OA42: What does the CLI answer for a path or chart? | `tools/replay.cpp` (modes score, dump, target, selfcheck); `src/cli/batch.cpp`; `src/cli/fillcompare.cpp` (CH 1.0 vs 1.1 only) | replay: "Walk a chart under a list of activation windows and dump every chord with its own score breakdown" | `found`. They sit on `core/replay.cpp`, `load_songpath` and `analyze_chart`, so they answer the same questions through the owners above and need a Stage Tour way in. `--legacy-fills` has no Stage Tour counterpart. |
| OA43: What does the Path Builder run on? | `OpenChart`, `best_finish`, `search_target` (`src/pathbuilder/pb_state.h`, `src/search/pather.h:237`) | "the engine's own pricing of one specific path" | `found`. It uses the same owners, so the user's "the path builder can just use the stage tour logic" fits. |
| OA44: What counts as the end of the song? | `song_length_ms` (`src/app/song_length.h:69`) | "The time Clone Hero adds after a song's end before its results screen" | `found`, timeline only. Differs: Stage Tour ends at the audio's length plus a fixed offset, not the chart's end. |

## Places where a Clone Hero rule is a hard-coded constant or assumption that Stage Tour contradicts (file:line)

- `src/core/model.h:116`, `:122`, `:125`: `kTimingStepMs` 85, early-fill window default 60 and cap 85. Stage Tour has no early fill and a 70 ms window.
- `src/core/model.h:127-135`: song speed default 100, limits 10 to 5000. Stage Tour is 75 to 125.
- `src/core/model.h:176-179` and `src/core/model.cpp:84-91`: 50 per lane, +15 per cymbal, double for ghost/accent. Stage Tour is a flat 50.
- `src/core/model.h:362-426` (fill deadline, early fill, E0, all-0 rule); `src/search/graph.h:35-102` and `src/search/graph.cpp:62-100` (`FillDeadlineRule`, `kCh11FillLeadBeats`, `kCh10FillLead*`); `src/search/engine.cpp:1330-1331`. Stage Tour has no deadline.
- `src/core/scoring.cpp:202-208` and `src/core/scoring.h:175-182`: a skipped fill's note "pays plain". Stage Tour gives a free hit.
- `src/core/song.h:29`, `src/core/song.cpp:136-215` (fill generators), `src/core/rules.h:46-52` (`fill_max_distance_beats`, `fill_land_slop_beats`). Stage Tour has no generator and no landing slop.
- `src/parse/song.cpp:383-407`: authored fills land on the nearest chord, with a coda skip. Stage Tour takes the last non-kick note in [start, end].
- `src/core/model.cpp:330-341`: a kick-only chord is an activation note. Stage Tour never uses a kick-only note.
- `src/parse/song.cpp:530` (`pro && in_disco`): disco flips only with Pro Drums. The README says four-lane only (marked inferred).
- `src/parse/song.cpp:418-426`: a phrase is paid on the last chord. Stage Tour counts lanes and kills a phrase on one miss.
- `src/parse/song.cpp:526-529` and `src/core/model.cpp:243-254`: flam turned into a second note. Stage Tour's second flam press scores nothing.
- `src/core/backend_value.h:28`, `:34`, `:43-46`; `src/core/rules.h:19-22` and `:32`: inclusive Stage Power end, 3 ms leeway, first-note or whole-chord squeeze-out. Stage Tour's end is exclusive and per-lane.
- `src/core/scoring.cpp:63-65` and `src/search/graph.cpp:224` / `src/search/engine.cpp:1366`: the whole activation chord is paid doubled. Stage Tour doubles only lanes hit after the activation lane.
- `src/core/note_window.h:35-54`: a per-note window made from neighbour gaps. Stage Tour is a fixed 70 ms.
- `src/core/timing.h:213-243` (`MeasureCount`) and `:237`: a part measure counts as a share, ticks floor. Stage Tour rounds a mid-measure signature up to a whole measure and rounds time to ticks half-to-even.
- `src/core/timing.h:129-203` (`MeasureIndex`): the measure label grid is Clone Hero's beat-line walk.
- `src/core/model.cpp:391-401`: multiplier squeezes need unequal note values. Stage Tour never has one.
- `src/core/stars.h:20-25`: seven star multipliers 0.1 to 4.4. Stage Tour has six thresholds, 0.5 to 4.2.
- `src/parse/chart_reading.h:19`: four difficulties. Stage Tour has Beginner and Expert+.
- `src/core/model.h:37` and `:41` (`kCloneHeroSpCap`, `is_clone_hero_cap`, used by the leaderboard gate in `src/app/dm_report.cpp`): numerically 4 bars = 8 measures matches, but the name and the dmleaderboards comparison are Clone Hero only.
- `src/app/path_view.cpp:538-547`: breakdown labels and the Accent and Ghost lines.
- `src/store/record_store.h` (`Lens`): Clone Hero-only key parts (`legacy_fills`, `efill_window_ms`).
- `src/app/song_length.h:35-36`: Clone Hero's added time after the song end.

## Not read or unchecked, so the planner must not rely on them

- How the engine pays the phrase that sits on an activation chord (OA22); I read only the graph build.
- Whether `extend_deacts`' cap clamp gives exactly Stage Tour's result in every case (OA13).
- Tick rounding of the press (OA17), and the pad-plus-cymbal fold (OA6).
- I did not open `src/core/replay.cpp`, `src/app/preview_source.cpp` or `src/pathbuilder/pb_window.cpp` beyond their headers.
- I did not look at the rest of `docs/clone-hero/` beyond a heading scan of `05-star-power.md`.

## Owner map (interface side, plus the Preview)

Written by an owner-map scout on 2026-12-12, read-only. Pasted unchanged from its hand-back.

Read-only run. I changed no repo file. The mockup is `git show claude/two-mode-mockup:docs/mockups/two-modes/Main.dc.html` and I read it whole. I found nothing in the code that contradicts the user's words, so no contradiction stop applies.

**Rows marked `none` stop the work (owner-map.md, "The stops").** They go to the user, not to a planner. They are OI1:01, 03, 04, 05, 08, 28, 29, 30, 31 and part of OI1:13.

How I searched for `none`:
- Case-insensitive search for `stage ?tour|stagetour` over src, tools, tests, CMakeLists.txt and CONTEXT.md: no hit.
- Search of src and tools for `libraryfolders|appmanifest|steamapps|songs\.pac|fsb5|vdf|HKEY.*Steam|AssetLoading`: no hit in any .cpp, .h or .ps1.
- Search of src and tools for `flam`, `fsb` and `decode_image` callers is described in the rows below.

"Assumes CH" in Status means the owner is hard-wired to Clone Hero.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| OI1:01 Which game mode is the app in (Clone Hero or Stage Tour), and which mode does it open in? | none | n/a. `Settings` (`src/app/config.h:153-231`) has no mode field. `AppState` (`src/ui/app_state.h:277-`) has one `settings`, one `store` and one `library`. | `none`. Searched all of src and tools for the Stage Tour words above, `Settings` fields, `AppState` members and `hydra_ui.ini` Layout keys (`src/ui/app_shell.cpp:286-309`: only LibraryShare and LibraryHidden). Everything today is Clone Hero. |
| OI1:02 Where is the list of song folders the library scans kept, and what edits it? | `Settings::chartfolders` (`src/app/config.h:154`), saved under INI key `chartfolder` (`src/app/config.cpp:214`). Edited by `render_folder_manager` (`src/ui/library_dialogs.cpp:178`). | Toolbar hint: "Add or remove the folders Hydra scans for charts" (`src/ui/library_toolbar.cpp:66`). Dialog: "Hydra scans these folders (and their subfolders) for charts:" (`library_dialogs.cpp:188`). | `found`. Assumes CH: a list of song folders the user picks. The mockup's Stage Tour toolbar has "Game folder..." instead. |
| OI1:03 Where is the Stage Tour install found (Steam library list, app 4452700, `steamapps/common/STAGE TOUR`)? | none | n/a | `none`. Searched src and tools for `libraryfolders`, `appmanifest`, `steamapps`, `vdf` and `HKEY.*Steam`: zero hits. The only install check in code is Hydra's own (`installed_by_setup`, `src/app/config.h:35`), which reads Hydra's own uninstall key. |
| OI1:04 How does the game package (`songs.pac`) become the library's song list (95 songs, tutorials and calibration left out)? | none | n/a | `none`. Searched src and tools for `songs.pac`, `AssetLoading`, `fsb5`, `STpc`. The scan today is `discover_charts` (`src/app/analysis.h:76-91`). |
| OI1:05 Is there a Scan library step that reads song names, artist, album and length for a Stage Tour library? | Clone Hero's only: `discover_charts` and `save_scan_as_library` (`src/app/analysis.h:89,147`). | "Recursively searches rootfolders for chart-bearing folders: a notes file (pick_notes_file says which) alongside a song.ini (find_song_ini), plus every .sng and .srb file." | `none` for Stage Tour (same search as OI1:03/04). For CH the owner is `found` but assumes CH: song folders on disk, .chart/.mid/.sng/.srb, song.ini. It also skips unchanged files by file size and mtime (`chart_files_sig`, `analysis.h:110`), which a package inside one file does not have. |
| OI1:06 What does the library list show per song, and in which columns? | `LibrarySort` and `kColumn*` (`src/ui/library_model.h:37,43-49`): Title, Artist, Album, Charter, Folder, Best path. Built from `store::ChartLibraryEntry` (`src/store/record_store.h:384-399`). | "The table's columns, by position, left to right." Entry: "One scanned chart file, as browsed in the library table." | `found`. Assumes CH: a Folder column, `notespath` (a file path), `rootfolder`, `md5`. The mockup's Stage Tour list shows Title, Artist and Best path, with length under the title. |
| OI1:07 What are the filter chips (All, Not analyzed, Stale, Analyzed, Can't analyze) and what decides which chip a row is in? | Chips: `StatusChip` (`src/ui/library_model.h:30`). Row status: `store::RecordStatus` (`src/store/record_store.h:204`). | "NotAnalyzed (no row at all), Stale (a row another Hydra version wrote, or one made under other rules...), Ready ..., or CantAnalyze (a stored failure...)". Model: "whether a row is Stale or Ready is the store's C++ winner rule". | `found`. Matches the mockup's five chips. Stale here is tied to Hydra's build stamp and `hydra_rules.ini` (OI1:11). |
| OI1:08 Where are a Stage Tour song's results kept (own database `hydra_stagetour.db`, apart from `hydra.db`)? | none for Stage Tour. CH owner: `app::db_path()` (`src/app/config.cpp:100-103`), returns `exe_dir()\hydra.db`, or `PathOverrides::db_path` (`config.h:111-116`). | `config.h:54`: "The user's database and settings file, next to the exe". | `none`. `AppState` opens that one path at startup: `src/ui/app_state.cpp:58-61`, `src/ui/library_jobs.h:142`. Assumes CH: hard-wired to `hydra.db` (see list below). |
| OI1:09 What do the database's tables hold, and what is a record keyed by? | `RecordStore` (`src/store/record_store.h:1-25`): `profiles`, `records`, `record_paths`, `charts`, `meta`. Key = chartmode + SP cap + `Lens` (`record_store.h:115,176`). | "hydra.db keeps the chart library, one record per chart and profile, and `meta`." | `found`. Assumes CH: the `Lens` holds `legacy_fills`, `efill_window_ms` and `safe_paths`. The chart id is Clone Hero's hyhash (`app::hash_chart_file`, `analysis.h:97-102`). The `charts` table has `md5`, `notespath` and `rootfolder`. |
| OI1:10 When is an old database file converted, set aside or refused? | `classify_library_file` and `OldFilePolicy` (`src/store/library_file.h:49,97`). | "The one owner of 'which generation is this library file'". | `found`. Per file; CH layout only (`LibraryFileKind` names CH columns). |
| OI1:11 What marks a saved result as stale (needs re-analysis)? | `kResultsStamp` (`src/store/stored_versions.h:55`), compared by `StampRule::is_current`. Also the `hydra_rules.ini` fingerprint (`core::RulesStamp`, `src/core/rules.h`). Also the chart scan's own stamp `kChartMetaStamp` (`stored_versions.h:68`). | "BUMP IT ... whenever analysis output changes ... A stale result reads Stale and asks for re-analysis." | `split`: the results stamp and the rules fingerprint both decide Ready versus Stale (`record_store.cpp:1534`, `ready_rules_fp`). Assumes CH: one stamp for both modes; `hydra_rules.ini` holds CH judgment calls (`rules.h:1`). |
| OI1:12 Where are the analysis settings stored and read? | `Settings` (`src/app/config.h:153`) in `hydra_settings.ini` (`kSettingsFileName`, `config.h:52`; `ini_path()`). The analysis set is `kAnalysisFields` (`config.h:390`). Reset: `Settings::with_analysis_defaults` (`config.h:319`). | "The analysis set, stated once: every field the Analysis settings panel sets, in the panel's order." | `found`. One settings struct, one INI. Assumes CH: `AnalysisSetting` (`config.h:132`) includes SpCap, Fills, EarlyFillWindow, Bass2x and NoteShuffle. Chart folders, volume and export folder are stored beside them. Retired keys are refused by name (`kRetiredSettingsKeys`). |
| OI1:13 What does the Analysis settings popup show, and which rows? | `render_panel` (`src/ui/settings_bar.cpp:263`) with `render_chart_group`, `render_rules_group` ("Clone Hero rules") and `render_paths_group` ("Paths kept"). | "every setting an analysis runs with, for every song. Locked while a batch runs". | `found` for the CH popup; `none` for a Stage Tour popup. Assumes CH: the group is titled "Clone Hero rules" (`settings_bar.cpp:142`). |
| OI1:14 What do the button label and the "Reset to defaults" tooltip say changed? | `Settings::analysis_changes` (`config.h:325`), `kResetToDefaultsLabel` (`config.h:373`), `describe_settings` (`config.h:425`). | "The panel settings with a field in kAnalysisFields that differs from a default-constructed Settings'". | `found`. Assumes CH (same field list). |
| OI1:15 What does the toolbar offer and when is each button off? | `render_actions_row` (`src/ui/library_toolbar.cpp:49`): "Manage folders... (N)", "Scan library", "Analyze library..." or "Analyze shown (N)...", Compare with dmleaderboards, "Open path report". Gates: `AppState::can_scan` (`app_state.cpp:561`) and `can_analyze`. | "The toolbar: library-wide actions on the left, the last report on the right." | `found` for the CH toolbar. Assumes CH: "Manage folders", the dmleaderboards Compare button (CH leaderboard, `app/dm_report.h`). `none` for a Game folder... button or mode switch. |
| OI1:16 Which tabs does the song panel show, and what decides that? | `render_song_panel` (`src/ui/details_panel.cpp:282-355`): a fixed list, `BeginTabItem` for Paths, Preview, Dynamics, Stars. | "The tabs. The Preview only renders while its tab is the active one; leaving it pauses playback." | `found`. The list is fixed in the function with no setting or mode input, so Stage Tour's Paths, Preview and Stars would have no existing switch. Assumes CH. |
| OI1:17 What does the Paths tab show (optimal and nearby paths, activations, squeezes, score breakdown) and how is a path copied? | `src/ui/paths_tab.cpp` (`render_path_panel`; "Copy path" at `:823`, `copy_selected_path` at `:855`). | `details_panel.cpp:238`: "The states a record-backed tab shows before its own content: the click's progress, its cancel line, its error and 'No paths found.'". | `found`. Assumes CH: the score breakdown and squeeze words are CH's (the mockup's Stage Tour breakdown has different row names). |
| OI1:18 What does the Stars tab show, and where do its star numbers come from? | Tab: `render_stars_panel` (`src/ui/stars_tab.cpp`). Numbers: `star_cutoffs` and `kStarMultipliers` (`src/core/stars.h:25-42`). | "Clone Hero's star cutoffs for this chart. Every number is star_cutoffs()'s ... this only draws them." Multipliers: `{0.1, 0.5, 1.0, 2.0, 2.8, 3.6, 4.4}`. | `found`. Assumes CH: the multiplier list and the "Solo bonus ... (not counted toward stars)" line are CH's. The mockup's table (0.5, 1, 1.75, 2.5, 3.4, 4.2) differs, so an engine question for the other scout. |
| OI1:19 What does "Open in Path Builder" do, and what does the Path Builder take as input? | UI: `open_in_path_builder` (`src/ui/details_panel.cpp:36`), `launch_sibling(kPathBuilderExe, {notespath})`. Program: `load_open_chart` (`src/pathbuilder/pb_state.cpp:13`). | `launch.h`: "Hydra's own sibling exes (the Path Builder)". `pb_state.h`: "everything a chart open loads (the settings, the parsed song, Hydra's record and the search graph)". | `found`. Assumes CH: input is a chart file path on the command line; it loads `Settings::load()` (`pb_state.cpp:110`) and `hydra_rules.ini`; it parses via `resolve_preview_song` and runs `analyze_chart` itself, so it does not read the database. Its file dialog accepts CH chart types (`pb_open.h`, `chart_file_types`). |
| OI1:20 What does the path report window show, and what is it built from? | `ReportJob` (`src/ui/library_jobs.h:550`), `app::report` (`src/app/report.h`), window `src/ui/path_report_window.cpp`. | "The path report: row collection, tiles and the subtitle and footer framing." One row is "one stored path of one chart's record under the page's profile." | `found`. Reads the store through one CH `Profile`. Columns include `charter`. |
| OI1:21 What exports exist? | `src/app/xlsx.h` (Excel writer), `report_files.h`, `export_name.h`, the `export_folder` setting (`config.h:231`). | `xlsx.h`: "Every colour in the workbook is one the caller put in a CellStyle." | `found`. Assumes CH for names and columns (Charter, Folder). The dmleaderboards comparison (`app/dm_report.h`) joins on "Clone Hero's song id", which is CH-only. |
| OI1:22 Where is the UI test harness's song source and database set? | `app::set_path_overrides` (`config.h:111-118`), used by `tests/ui/uitest_harness.cpp`, `tests/pb_ui/pbtest_harness.cpp`, `src/ui/preview_controller.cpp`. Harness doc `docs/agents/ui-testing.md`. | `config.h:107`: "Process-wide overrides ... Set once at startup by harnesses that must run the real app code on scratch files". | `found`. Assumes CH: each test starts from "a settings INI (song folder = `testdata/input`, 98 charts...) and an empty DB" (`ui-testing.md:48`). There is no fake Stage Tour install to point it at. |
| OI1:23 Where does the Preview get a song's notes, tempo map, time signatures and sections? | `resolve_preview_source` and `resolve_preview_song` (`src/app/preview_source.h:67`); the parsers `src/parse/song.cpp`, `midi.cpp`, `sng.cpp`, `srb.cpp` fill `Song`; the scene is `build_preview_base` (`src/app/preview_view.h:607`). Tempos and sections are `PreviewScene::tempos` and `sections`, copied from the `Song` (`preview_view.cpp:405`). | "A stored record keeps only timing and paths, not the note stream ..., so the Preview re-parses the chart file here." Scene: "Everything here derives from one SongTiming (the song's own)". | `found`. Assumes CH: input is `notespath`, a path to .chart/.mid/.sng/.srb; time is ticks plus a tempo and meter map in `Song`. Stage Tour stores microseconds with resolution 480, and the code has no reader for it (OI1:04). |
| OI1:24 How does the highway show lanes, cymbals versus pads, kicks (and 2x kick), accents and ghosts? | `PreviewNote` (`src/app/preview_view.h:48-57`): `lane`, `cymbal`, `ghost`, `accent`, `double_kick`. Drawing: `src/render/highway_draw.cpp`, `track_state.cpp`, textures `Box*`, `Cymbal*`, `LongKick`, `OverlayGhost`, `OverlayAccent`. | "pro-drums cymbal (Yellow/Blue/Green only)", "dynamics: quiet / loud", "the 2x-kick note". `highway_draw.h`: "the pure port of Onyx's drawDrumPlay". | `found`. Assumes CH's five lanes, in Kick, Red, Yellow, Blue, Green order (`PreviewLane`, `:38`). The lane-to-note fold is `lane_of(NoteColor)`. Flams are folded by the parser (`Chord::apply_flam_conversion`, `core/model.h:276`; only the .mid path, `parse/song.cpp:520`), so the Preview draws no flam mark. The renderer has no gamepad or four-lane mode; it reads the song's Pro Drums setting. |
| OI1:25 How does the highway show rolls (drum lanes), solos, Star Power phrases, fills and activation notes, and when is a fill shown? | `PreviewScene` (`preview_view.h:272-`): `drum_lanes` (rolls), `solos` and `solo_notes`, `sp_phrases`, `fills` with `PreviewFillState` Hidden, Offered or Taken. Fill window: `drawn_fill_start_tick` (`preview_view.cpp:77`). | Fill states: "Hidden — never shown: not enough SP banked, or SP was already running. Offered — shown and passed over ... Taken". Lane: "One Clone Hero drum lane (a roll or trill marker)". | `split` on the fills. `drawn_fill_start_tick` draws an authored fill from the chart's start, a CH 1.0 generated fill from where `place_fills_ch10` put it, and a CH 1.1 generated fill as half a measure before the chord. The Hidden/Offered/Taken state is set by `apply_preview_overlay` from the path's stored skipped fills. Stage Tour has "no fill deadline" and shows fills only while the meter is ready (docs/stage-tour/README.md, section 3). Assumes CH: fill rules `FillDeadlineRule`, `song.generated_fills`. |
| OI1:26 How does the Preview draw the Star Power gauge and the active-SP display, and how does it show a chosen path's activations and squeezes? | Gauge: `SpMeterCurve` and `SpMeterSegment` (`preview_view.h:210-224`), `sp_meter_readout` (`:535`), `PreviewController::sp_meter_bars` and `has_sp_gauge`. Activations: `PreviewActivation` (`:96-157`), with `sp_window`, `sp_running_at` and `sp_running_in` (the rule's "one home"), plus the next-activation box. Squeezes appear as the activation's notation and `sp_end_changes`. | `sp_running_in`: "The one home of that rule (M48): SP is entered when the window's chord is struck and left at the window's end." Meter: "SP drains at one bar per two measures — linear in MEASURES". | `found`. Assumes CH: meter cap `kCloneHeroSpCap` (4 bars), the drain rate, bank arrivals read off the record (`Path::bank_arrivals`). Reads a stored `Path`, so Stage Tour needs its own records first (OI1:08). |
| OI1:27 How is the running score and the solo box drawn? | `PreviewScore` and `build_score_box` (`preview_view.h:239-,400`), `build_solo_box`. | "Copied from core/replay.h, which is proven equal to the engine's own totals for every corpus path." Solo box: "the game's own code" (Clone Hero's solo percent, "Perfect Solo!"). | `found`. Assumes CH's score rules and solo box. |
| OI1:28 Where does the Preview find and decode the song's audio (file names, formats, stems, mixing, volume)? | Find: `find_loose_audio`, `sng_audio_from`, `srb_audio_from` (`src/app/preview_source.cpp`); filter `is_song_stem` and `kAudioExtensions` (`src/core/audio_sniff.h:54`): `.ogg .opus .mp3 .wav .flac`. Decode: `open_stem_reader` (`src/audio/stem_reader.h`). Mix: `stream_mix`, `mixer.cpp`. Volume: `Settings::preview_volume` (`config.h:191`) through `Settings::volume_gain` and `Player::set_gain` (`src/audio/player.h:55`). | `preview_source.h`: "A loose track names a file on disk ...; a container track carries its extracted, decompressed bytes". Reader: "open_stem_reader picks the decoder from the bytes' own magic (sniff_format)": Opus, Vorbis, MP3, WAV/FLAC. | `none` for Stage Tour's FSB5 stream (search for `fsb5` in src: zero hits). `found` for Ogg Vorbis decode (`vorbis_reader.cpp`) once bytes exist. The stem label is the file name; the mix sorts by label (`find_loose_audio`). Assumes CH: stems found as files, or inside .sng or .srb. One volume for the whole mix. Grep for `gain` in `stream_mix.h` and `mixer.h` found no per-stem volume. |
| OI1:29 Where does album art come from, and where is it shown? | none | n/a | `none`. `decode_image` (`src/image/decode.h:31`) exists, but a grep for `decode_image` and `image/decode` finds no caller outside its own files. The song panel (`render_panel_header`, `details_panel.cpp`) and `PreviewPanel` show no cover art. `preview_source.h:187` says container readers "skip album art". |
| OI1:30 Where does the song's length (timeline, scrubber, end of playback) come from? | `app::song_length_ms(meta, song)` (`src/app/song_length.h:30`); `PreviewScene::song_length_ms` and `has_song_length`. Stated length from `stated_length_ms` (song.ini, .sng or .srb). | "length comes from the chart's own metadata ... and from three facts the parsers store on the Song: the end event, the last note's end ... and the tempo map." Plus `kSongEndPadMs = 1000` "the time Clone Hero adds after a song's end". | `found`. Assumes CH: the 1,000 ms end pad and the chart-metadata rules, in milliseconds. Stage Tour's rule is "The song ends on the audio's length, not the chart's end time" (docs/stage-tour/README.md, "Differences"). That is an engine question. |
| OI1:31 Where does the Preview clock and transport live, and where does the audio offset come from? | `PreviewClock` (`src/app/preview_clock.h`), `PreviewTransport` (`src/ui/preview_transport.h`), `chart_audio_offset_ms` (`preview_source.h:112`), `audio_ms_of_chart_ms`. | Clock: "the song time is 'the time at which play started, plus how long ago that was' on a monotonic clock." Offset: "the chart's own delay, from its song.ini or .sng metadata". | `found`. Assumes CH: the offset comes from CH metadata (song.ini delay, .sng delay) and the CH chart-sync rule (`TM-05`, `docs/clone-hero/03-timing.md`). Stage Tour has no delay field in the parts read. |
| OI1:32 What reloads when the song or settings change in the Preview? | `PreviewSongKey` (`src/ui/preview_controller.h:50-69`): md5 + `ChartReading` + `FillDeadlineRule`. Jobs: `PreviewLoadJob`, notes, base and overlay jobs (`preview_load_job.cpp`). | "Another reading, or another fill rule ... is another song and loads its own notes. On a chart whose first load finished, only the notes reload: the audio and the playhead stay, and a new song speed only plays the same audio at the new speed". | `found`. Assumes CH: key uses CH's `ChartReading` (difficulty, Pro Drums, 2x bass, Note Shuffle, speed) and fill rule. Song speed is in the reading, so Stage Tour's 75% to 125% maps onto an existing field. |

## Places that assume one library, one database, one settings set or one kind of song source

- `src/app/config.cpp:100-103`: `db_path()` joins `exe_dir()` with the fixed name `hydra.db`; the only alternative is the test override `PathOverrides::db_path` (`config.h:111`).
- `src/app/config.cpp:106-109`: `ini_path()` is one `hydra_settings.ini` (`kSettingsFileName`, `config.h:52`). `Settings::load()` and `save()` use it (`config.cpp:127`).
- `src/app/config.h:153-231`: one `Settings` struct. It holds `chartfolders` (`:154`), the analysis fields, `preview_volume`, `export_folder` and `dm_last_user`, with no per-mode copy.
- `src/app/config.h:99-102` and `config.cpp:110-114`: `open_store(db, rules)` opens one store for one rules stamp.
- `src/ui/app_state.h:288-292`: `AppState` holds one `settings` and one `std::unique_ptr<store::RecordStore> store`. `:351` holds one `LibraryModel library`. `:390` holds one `selected`.
- `src/ui/app_state.cpp:36,58-61`: the startup path loads `Settings::load()` and then `StoreOpenJob(app::db_path(), ...)`. `src/ui/library_jobs.h:142` and `:182` pass the database path to the job.
- `src/ui/app_state.cpp:561,646`: `can_scan` and `start_scan` scan `settings.chartfolders` with one `ScanJob`.
- `src/ui/app_state.cpp:134`, `src/cli/batch.cpp:111,136`: `first_missing_chart_folder(settings.chartfolders)`, and `hydra_batch`'s whole-library scope reads `settings.chartfolders`.
- `src/app/analysis.h:76-95,147,162`: `discover_charts`, `save_scan_as_library` and `load_scan_cache` all take a list of root folders and write one `charts` table.
- `src/store/record_store.h:384-399`: `ChartLibraryEntry` is a file on disk (`notespath`, `rootfolder`, `sig`, `md5`).
- `src/store/stored_versions.h:55,68`: one `kResultsStamp` and one `kChartMetaStamp` for all results and scans.
- `src/store/library_file.h`: the file's generation (`LibraryFileKind`) names Clone Hero columns only.
- `src/core/rules.h` and `src/app/rules_file.h`: one `hydra_rules.ini` and one `RulesStamp` for the whole store.
- `src/ui/main.cpp:309-312`: one `AppState` is built for the process, and `src/ui/app_shell.cpp:286-309` saves one layout in `hydra_ui.ini` (`src/ui/imgui_setup.cpp:111`).
- `src/ui/details_panel.cpp:324-354`: the tab list is fixed (Paths, Preview, Dynamics, Stars).
- `src/ui/details_panel.cpp:36-38`, `src/pathbuilder/pb_state.cpp:13,110`, `src/pathbuilder/pb_window.cpp:201`: the Path Builder takes a chart file path, and loads `Settings::load()` and `hydra_rules.ini` itself. It never receives a mode or a database path.
- `src/ui/preview_controller.h:50-69` and `src/app/preview_source.h:38-67`: the Preview's identity is a chart `md5`, and its source is a file path, or a .sng or .srb container (`PreviewAudioStem::path` or `bytes`).
- `src/core/audio_sniff.h:54-60` and `src/audio/stem_reader.h`: audio is Ogg Vorbis, Opus, MP3, WAV or FLAC bytes, with no FSB5 container.
- `src/app/dm_report.h`, `src/net/dmbot_client.h`: the leaderboard comparison joins on Clone Hero's song id.
- `src/ui/library_dialogs.cpp:168-173`: the empty-library message names "song folders", "Manage folders..." and "Scan library".
- `tools/bench.cpp:1003`, `tools/replay.cpp`, `src/cli/batch.cpp`: command-line tools open the one `hydra.db` through `app::db_path()` and `load_tool_settings`.
- `tests/ui/uitest_harness.cpp` and `docs/agents/ui-testing.md:48`: the headless harness is built around one INI, with a song folder of `testdata/input` (98 CH charts), and one empty DB.

## How each map row is used

Rows the maps mark as matching are used as they are. Rows marked "differs" take a Stage Tour reading through `GameRules`, as "The central design" says. Rows marked `none` are new code the user asked for. The table gives each row its handling and its task. A premise id in brackets is the fact the handling stands on; an id from P50 up is still `unchecked`, and the task waits for it.

| Rows | Handling | Task |
|---|---|---|
| OA1, OI1:03 | New code: read Steam's library list and find the install. Answers "detect the user's install and use their files". [P61] | S1 |
| OA2, OI1:04 | New code: read the package index and key assets, and decrypt through the user's own DLL. Same user words. [P43, P44, P62] | S2, S3 |
| OA3 | `ChartFormat` gains a Stage Tour value, and the one dispatch gains its arm. The reader is new. [P14, P43] | S4 |
| OA4 | `Difficulty` gains Beginner and Expert+, offered only in Stage Tour mode, as the mockup's settings text says. [P13, P46] | S4, U3 |
| OA5, OA29 | The reader keeps or drops kicks by the chart's flags and leaves a flam as one note, as the game's loader does. `apply_2x_bass` and `apply_flam_conversion` are not called for a Stage Tour song. [P57] | S4 |
| OA6 | Four-lane: the reader folds each cymbal onto its pad before it builds the chord [P36]. Pro Drums: a chord cannot hold a pad and the same colour's cymbal [P12]; question 5. | S4 |
| OA7 | The reader applies the game's flip test as the game's code writes it. Whether flips ever run in Pro Drums is inferred, not read. [P56] | S4 |
| OA8, OA9, OA12, OA23, OA24, OA27, OA34, OA40 | Used as they are. The maps say they match. | none |
| OA10, OA11 | The measure count and the tick rounding read `GameRules`: Clone Hero counts a part measure as a share, Stage Tour rounds a mid-measure change up. The reader builds the tempo map from the chart's microseconds. [P31, P51, P55] | G3, S4 |
| OA13 | Used as it is. The clamp is the same formula as the game's cut: the end is the earlier of "old end plus 2 measures" and "collecting note plus the cap" [P8, P34]. Stage Tour's cap is fixed at 4 of Hydra's bars; its popup has no cap row [P46]. | G5 |
| OA14, OA17 | Used as they are for where the end sits. The press's rounding to a measure tick is a `GameRules` field. [P25, P51] | G4 |
| OA15 | `paid_by_sp_walk` and `after_sp_end` read whether the end is inclusive. Stage Tour has no leeway, so `counted_without_squeeze` reads none there. [P10, P51] | G4 |
| OA16 | The owner reads how a chord splits at the end and at the activation. Which lanes fall outside comes from R0a's read of the press order. G2 does not pick it. [P9, P33, P51] | G2 |
| OA18, OA19 | `place_authored_fills` reads the placement rule: Stage Tour takes the last note inside the fill, end included, that has a non-kick lane. `check_activations` generates nothing for Stage Tour. `activation_note`'s kick fallback is then never reached. [P23, P36] | G6, G3 |
| OA20 | The deadline check reads whether the game has a fill deadline. Stage Tour has none, so only the meter test remains. [P5, P32] | G5 |
| OA21, OA25, OA26 | `ChordNote::basescore` reads the cymbal bonus and the dynamics rule. Stage Tour's are none, so every lane is 50. A skipped fill's note then pays as any note, and no chord has a multiplier squeeze. [P2, P35, P54] | G2 |
| OA22 | A new field says whether the phrase on the activation chord counts toward that activation. Clone Hero's value is today's behaviour [P6, P7]. Stage Tour's is no [P33]. | G5 |
| OA28, OI1:24 | Display only. Used as they are. The Preview draws no flam mark, as today. | V2 |
| OA30, OA32, OA33 | `window_side_ms` reads the game's window. Safe paths keeps its owner and reads that window; Stage Tour has no early-fill row to read. Answers "why would safe paths be gone?". [P11, P28, P53] | G4, G5 |
| OA31 | Used as it is. | none |
| OA35 | Stage Tour runs no all-0 pass and shows no "Best all-0 path" block, because the mockup's Stage Tour Paths tab has none. [P46] | G5, U4 |
| OA36, OI1:17 | `build_score_breakdown` reads the row labels from the game: Notes, Streak Bonus, Stage Power, Solo Bonus, Total Score. [P46] | U4 |
| OA37, OI1:18 | `star_cutoff` reads the game's multipliers and star count. [P3, P52] | G2, U4 |
| OA38 | The speed limits read `GameRules`. [P22, P37] | G2, U3 |
| OA39 | The row shows the engine's own values. Its length is `Activation::sp_meter`, the count of phrases spent, with the mockup's word "phrases". | U4 |
| OA41, OI1:08, OI1:09, OI1:10, OI1:11, OI1:12 | A second database file and a second settings file, picked by mode through the existing path functions. Stage Tour gets its own results stamp. The Clone Hero-only key parts keep their defaults in the Stage Tour file. Answers "its own analysis settings and its own database". [P16, P17, P21, P24] | C1 |
| OA42 | `hydra_replay` and `hydra_batch` take a game and a song id. `hydra_fillcompare` stays Clone Hero only. | S6 |
| OA43, OI1:19 | The Path Builder is launched with the mode and the song. Answers "the path builder can just use the stage tour logic?". [P19] | U4, U5 |
| OA44, OI1:30 | `song_length_ms` reads the game's end rule: the manifest's stated length plus the game's own offset. [P27, P58] | V1 |
| OI1:01 | New code: the mode, saved in settings, and the switch in the toolbar. Answers "two modes for the app". Which mode opens first is question 1. | C1, U1, U2 |
| OI1:02, OI1:15 | Stage Tour's toolbar is the mockup's: Game folder..., Scan library, Analyze library..., Analysis settings, Open path report. [P20, P46] | U2 |
| OI1:05, OI1:06, OI1:07 | New scan: the manifest becomes library entries. The list and chips are the existing ones, with the mockup's three columns. [P59] | S5, U2 |
| OI1:13, OI1:14 | New popup group "Stage Tour rules" with the mockup's rows and notes. [P20, P46] | U3 |
| OI1:16 | The tab list reads the mode: Paths, Preview, Stars in Stage Tour. [P18, P46] | U4 |
| OI1:20, OI1:21 | Used as they are, reading the Stage Tour store. The dmleaderboards comparison is not offered in Stage Tour. | U2 |
| OI1:22 | The harness gains a made-up install and the pass-through decryptor. [P17, P29] | TG1 |
| OI1:23, OI1:31, OI1:32 | The Preview's source gains the Stage Tour reader. Its song key uses the Stage Tour chart id. [P63 for the audio offset] | V1 |
| OI1:25 | Fill state (Hidden, Offered, Taken) is used as it is. The moment a fill starts drawing has no owner row for Stage Tour; see task V2. [P67] | V2 |
| OI1:26, OI1:27 | Used as they are. They read the stored path and the replay, which read `GameRules`. | G7, V2 |
| OI1:28 | New code: read the FSB5 stream into stems. Part of "viewing stage tour songs in the preview". [P63] | A1, A2 |
| OI1:29 | Out of scope: album art is in neither the mockup nor the user's words. | none |

## The tasks

Each task is sized for one executor: at most 100 tool calls and 20 minutes. Executors run on Opus, reviewers on Sonnet, scouts on Sonnet (agent rule 2). No two tasks that run at the same time own the same file. Every executor writes its tests failing-first and hands its branch back unbuilt.

### Phase 0: finish the reading

Ends with: every `unchecked` rule row below is either `checked` with its game-code line, or reported as not readable.

### R0a: read the remaining game rules

A read-only scout opens the pseudo-C for premises P50 to P58 and writes each one's file, line and quoted text into `docs/stage-tour/README.md`, which it owns. It also reads the press order on a chord at the end of Stage Power for row OA16. It stops and reports any rule the code does not show. Nothing in Phase 1 that names one of these rows starts before R0a hands back.

### R0b: read the remaining data facts

A read-only scout reads the decrypted manifest and re-runs the counts with `ChartCheck.cs` in the work folder, for premises P59 and P60. It owns no repo file and reports in its hand-back. It copies no song data anywhere.

### B0: keep a Clone Hero baseline

The main session analyzes `testdata/input` with main's build, before any merge, and keeps the database in its scratch folder. `docs/development.md`, "Proving identical results", says how (premises P39, P66). Acceptance: the file exists and `hydra_compare_db` of it against itself exits 0.

### Phase 1: the engine takes a game's rules

Ends with: Build 1. The user can check that Clone Hero is unchanged from the comparison's one-line-per-table output.

### G1: the game rules table

Owns `src/core/game_rules.h`, `src/core/game_rules.cpp`, the new member in `src/core/song.h`, `CMakeLists.txt` and `tests/test_game_rules.cpp`. Adds `GameRules` with its two instances and puts the instance on `Song`. Acceptance: a test reads each Clone Hero field and checks it equals the named constant it was moved from, by name. A second test checks a default `Song` carries Clone Hero's instance. Rows: all "differs" rows. Blockers: none.

### G2: note values, stars, speed and the chord split

Owns `src/core/model.h`, `model.cpp`, `scoring.h`, `scoring.cpp`, `stars.h`, `stars.cpp`, and each caller its signature change touches, named in its hand-back. Rows OA16, OA19, OA21, OA25, OA26, OA37, OA38. Runs alone, after G1, because its change reaches files the next wave owns. Acceptance, each on a chart the test writes: under Stage Tour rules a cymbal, an accent and a ghost each pay what a plain pad pays; `MultSqueeze::applies` is false for every chord; `star_cutoff` gives six cutoffs, each the base score times the game's multiplier rounded up; under Clone Hero rules each of these returns what the existing tests already require. Waits for: R0a (P51, P52, P54).

### G3: measures and ticks

Owns `src/core/timing.h`, `timing.cpp`, `src/core/song.cpp`. Rows OA10, OA11, and the "no generated fills" half of OA18. Acceptance: on test-written charts in 4/4, 3/4, 6/8 and 7/8, eight measures last 32, 24, 24 and 28 quarter notes under Stage Tour rules; a signature change placed mid-measure starts its first measure at the next whole measure under Stage Tour rules and at the change under Clone Hero rules; `check_activations` adds no fill to a Stage Tour song with none. Blockers: G2 merged. Waits for: R0a (P51, P55).

### G4: the hit window and the Stage Power end

Owns `src/core/note_window.h`, `note_window.cpp`, `backend_value.h`, `squeeze_rating.h`, `squeeze_rating.cpp`, `sqout_chord.h`. Rows OA14, OA15, OA17, OA30, OA32, OA33. Acceptance: under Stage Tour rules `window_side_ms` returns the game's fixed side for any gaps, and that side times the speed ratio above 100% and unchanged below; a chord exactly on the end is outside, and a chord any time after it is outside whatever `backend_leeway_ms` holds; under Clone Hero rules the existing window and leeway tests pass untouched. Blockers: G2 merged. Waits for: R0a (P51, P53).

### G5: the search

Owns `src/search/graph.h`, `graph.cpp`, `engine.h`, `engine.cpp`, `pather.h`, `pather.cpp`. Rows OA13, OA20, OA22, OA33, OA35. Acceptance, on test-written charts: a Stage Tour path activates on a fill that Clone Hero's deadline refuses; a path whose second phrase ends on the fill's own chord cannot activate there under Stage Tour rules, and the same chart under Clone Hero rules gives what today's build gives (this test settles P7); `analyze_chart` returns no all-0 path for a Stage Tour song; Safe paths on drops a Stage Tour path whose squeeze does not fit the game's window and keeps one that does. Blockers: G2 merged. Waits for: R0a (P50).

### G6: fill placement

Owns `src/parse/song.cpp`, `src/parse/song.h`. Rows OA8, OA18. Acceptance: under Stage Tour rules a fill lands on the last chord inside it, end included, that has a pad or cymbal, and never on a kick-only chord; a fill with no such chord has no activation; under Clone Hero rules the existing placement tests pass untouched. Blockers: G2 merged.

### G7: the replay

Owns `src/core/replay.h`, `src/core/replay.cpp`. Rows OI1:27 and the base of OA42. Acceptance: the existing test that the replay equals the engine's totals for every corpus path also runs over the Stage Tour test charts of G2 to G6. Blockers: G2 merged.

### Phase 2: the songs

Ends with: Build 2. On this machine the main session runs `hydra_stcheck` and shows the user its report: where the install was found, the package version, the song count, and that every chart parsed.

### C1: paths and settings per mode

Owns `src/app/config.h`, `config.cpp`, `src/store/stored_versions.h`, `CMakeLists.txt` (it adds the `hydra_stagetour` library and every Phase 2 file named here) and its tests. Rows OA41, OI1:01, OI1:08, OI1:11, OI1:12. Acceptance: with the mode set to Stage Tour, `db_path()` ends in `hydra_stagetour.db` and saving settings leaves the Clone Hero settings file byte-for-byte as it was (GC2, GC3); a test saves a changed Stage Tour song speed and reads Clone Hero's back unchanged, and the other way round. Blockers: none; may start with Phase 1.

### S1: find the install

Owns `src/stagetour/install.h`, `install.cpp`, `tests/test_stagetour_install.cpp`. Rows OA1, OI1:03. Its first step reads this machine to settle P61: where Steam records its own folder, and the app manifest's fields. Acceptance: on a Steam folder tree the test writes, with two libraries, the finder returns the library that holds the app manifest joined with its install folder; with no manifest it returns "not found" and the reason. Blockers: none.

### S2: the package index and key assets

Owns `src/stagetour/package.h`, `package.cpp`, `key_assets.h`, `key_assets.cpp`, `tests/test_stagetour_package.cpp`, `tests/stagetour_bytes.h`. Rows OA2, OI1:04. Acceptance: a test-written package gives back each song's id, positions, lengths and salts; a package with another magic or version is refused with a message that names both versions; a test-written assets file gives back each key asset and the one whose MD5 a song names. Blockers: none.

### S3: decrypting through the user's DLL

Owns `src/stagetour/decryptor.h`, `decryptor.cpp`, `tools/stcheck.cpp`. Row OA2. It ports the calls `Program.cs` makes (P44). Acceptance: the pass-through decryptor returns a test-written blob unchanged through the same interface. The real one is checked by the main session on this machine: `hydra_stcheck` reports every chart in the install parsed with no bytes left over, and its scratch folder holds no file afterwards (this settles the chart half of P62). Blockers: S2 merged.

### S4: the chart reader

Owns `src/parse/stagetour_chart.h`, `stagetour_chart.cpp`, `src/parse/chart_reading.h`, `chart_files.h`, `tests/stagetour_chart_bytes.h`, `tests/test_stagetour_chart.cpp`. Rows OA3 to OA7, OA11, OA29. It ports the layout `ChartCheck.cs` reads (P43) and does what the game's loader does, in the game's order: kicks, flips, the four-lane fold, then the activation through G6. Acceptance, on test-written charts: Expert drops a kick flagged for Expert+ and drops a note left with no lanes, and Expert+ keeps both; four-lane reads a cymbal as its pad; Beginner reads the Easy notes; a flam note is one note. Blockers: Build 1. Waits for: R0a (P56, P57), question 5.

### S5: the manifest and the scan

Owns `src/app/stagetour_library.h`, `stagetour_library.cpp`, its tests. Rows OI1:05, OI1:06, OI1:09. The JSON reader is the one already in `third_party/json` (P30). Acceptance: a scan of a test-written package and manifest files one library entry per song with its title, artist, album, charters and length, and leaves out the entries the game's own marker names as tutorials and calibration (P59); a second scan of the unchanged package re-reads no chart. Blockers: S2, S3, S4, C1 merged. Waits for: R0b (P59).

### S6: the command-line way in

Owns `tools/replay.cpp`, `tools/replay_args.h`, `src/cli/batch.cpp`. Row OA42. Acceptance: `hydra_replay score` given the Stage Tour game and a song id from a test-written package prints the same total `analyze_chart` returns for that song. Blockers: S5 merged.

### Phase 3: the mode, the screens, the Preview and the audio

Ends with: Build 3 and the real-app check. The user sees captures of Stage Tour mode on their own install, and the before-and-after Clone Hero pairs.

### U1: two modes in the app's state

Owns `src/ui/app_state.h`, `app_state.cpp`, `app_shell.cpp`, `main.cpp`, `library_jobs.h`, `CMakeLists.txt`. Row OI1:01. On a switch it closes the open song, opens the other mode's store and loads the other mode's settings and library. The switch is locked while a batch runs, by the same lock the settings popup uses. Acceptance is in TG1. Blockers: Build 2.

### U2: the toolbar, the Game folder window and the library list

Owns `src/ui/library_toolbar.cpp`, `library_dialogs.cpp`, `library_model.h`, `library_model.cpp` and the library table's file. Rows OI1:02, 03, 06, 07, 15, 20. Every label and sentence is the mockup's (P46). The Game folder window's four rows read S1's and S2's results. Blockers: U1 merged.

### U3: the Stage Tour settings popup

Owns `src/ui/settings_bar.cpp`. Rows OI1:13, OI1:14, OA4, OA38. Blockers: U1 merged.

### U4: the song panel

Owns `src/ui/details_panel.cpp`, `paths_tab.cpp`, `stars_tab.cpp`, `src/app/path_view.h`, `path_view.cpp`. Rows OI1:16 to OI1:19, OA35, OA36, OA37, OA39. Every number it draws is a stored path field or `star_cutoffs()`'s. Waits for: questions 3 and 4. Blockers: U1 merged.

### U5: the Path Builder

Owns `src/pathbuilder/` and `src/app/launch.h`, `launch.cpp`. Rows OA43, OI1:19. Acceptance: a Path Builder harness test opens a song from a test-written package under the Stage Tour mode and reads back the same optimal score the main app stored. Blockers: Build 2.

### V1: the Preview's song source

Owns `src/app/preview_source.h`, `preview_source.cpp`, `src/app/song_length.h`, `song_length.cpp`, `src/ui/preview_controller.h`, `preview_controller.cpp`, `preview_load_job.cpp`. Rows OI1:23, 30, 31, 32, OA44. Waits for: R0a (P58). Blockers: Build 2.

### V2: the Preview's scene

Owns `src/app/preview_view.h`, `preview_view.cpp`. Rows OI1:24 to OI1:27, OA28, OA40. Fill state uses the existing owner. One piece is not planned: the moment a Stage Tour fill starts drawing. The game draws a fill from the moment the meter is ready, even partway through it (`docs/stage-tour/README.md`, line 235), and the map has no row for that moment (P67). By `docs/agents/owner-map.md`, the planner does not fill the row itself. That piece waits until the main session supplies the row. Blockers: Build 2.

### A1: read the audio stream's shape

A read-only scout reads the FSB5 header of the audio the work folder already holds and the stem names the game maps, and settles P63: whether the streams can be handed to Hydra's existing Vorbis reader, which stems play, and whether a song has a delay. It owns no repo file.

### A2: the audio reader

Owns `src/audio/fsb5_reader.h`, `fsb5_reader.cpp`, `src/app/stagetour_audio.h`, `stagetour_audio.cpp`, their tests. Row OI1:28. Acceptance: a test wraps an audio fixture already in the repo in the container's framing and gets the same samples back through the reader. On this machine the main session plays one song in the Preview and hears it in step with the notes. Waits for: A1 (P63).

### TG1: the one GUI test of the main task

Owns `tests/ui/uitest_stagetour.cpp`, `tests/ui/uitest_harness.h`, `uitest_harness.cpp`, one new file under `tests/pb_ui/`. Rows OI1:22. The harness writes a made-up Steam tree, package, manifest and two songs into its scratch folder. The test then does the whole task by clicking: click "Stage Tour"; click "Game folder..." and read the four rows; click "Close"; click "Scan library"; open a song; analyze it; open "Paths", "Preview" and "Stars"; click "Open in Path Builder". Each check compares what the screen shows with what the engine stored for that song. It also checks GC2, GC3 and GC5: the scratch `hydra.db` is unchanged after the run, the Clone Hero popup still shows its own rows after switching back, and each Stage Tour label equals the mockup's. How the test sees the Path Builder launch is P65. Blockers: U1 to U5, V1, V2 merged.

### Phase 4: checking against the game

Ends with: the user sees Hydra's score beside the game's results screen for the same run.

## The live steps

These two steps only read. Nothing in them moves or converts an engine value. Both need the user to play, so both wait for question 2. Each is tried at most three times (P68); after the third, the main session reports the three results and stops.

### LS1: a full combo with no Stage Power

Calls: `hydra_replay score` with the Stage Tour game (never tried)

Hydra prints one song's base score, star cutoffs and the score of hitting every note with no activation. The user plays that song, lets every fill pass and hits every note, then reads the results screen. Pass: the two scores and star counts are equal. The main session saves Hydra's output and the user's reading in a new folder under `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\`. This settles P64.

### LS2: Hydra's best path

Calls: `hydra_replay score` with the Stage Tour game (seen: LS1's passing run)

The user plays Hydra's optimal path for the same song and reads the results screen. Pass: the scores are equal. A mismatch is reported with the first activation where the two could differ, and goes to a fresh scout; it is never called expected.

## Questions

1. **Which mode does Hydra open in?** Today Hydra opens on the Clone Hero library, the only one. After: either it opens in the mode you last used, or it always opens in Clone Hero. You would see the toolbar's "Clone Hero | Stage Tour" switch set one way or the other at start.
2. **Will you play the check runs?** The game saves no replays and its bot cannot be turned on (`docs/stage-tour/README.md`, "What does not work"). So LS1 and LS2 need you to full-combo one song twice. Nothing on Hydra's screens changes either way. Without them, Hydra's Stage Tour numbers rest on tests written from the game's code alone.
3. **Stage Tour's Paths tab: only what the mockup shows?** The mockup's Stage Tour Paths tab has no timeline strip, no "Effective figures", no "Expand all", no "Copy path", no "Hide backend rows beyond" and no "Average Multiplier:" row. Clone Hero's has all six. Before: the mockup as you approved it. After, if you say keep them: the Stage Tour tab also shows those six, as Clone Hero's does.
4. **Should an activation row say which pad to hit first?** In Stage Tour each pad of a chord is its own press, and only pads hit after the activation pad are doubled. Hydra's score assumes the activation pad goes first. On Expert, 342 of the 1,330 activation notes are chords of two or more pads (P60). Before: the mockup's activation rows say nothing about order. After, if yes: a line under such a row, like Clone Hero's "Hit [Red snare] first.", naming the engine's activation pad.
5. **One chord Hydra cannot hold.** `zztop_sharpdressedman` on Hard has a yellow pad and a yellow cymbal at the same moment (P60). In four-lane drums the game folds them into one pad. In Pro Drums they are two presses, and Hydra's chord holds one note per colour (P12). Before: nothing. After, either that song on Hard with Pro Drums shows under "Can't analyze" with that reason, or the chord is widened first, which is a larger change to code Clone Hero also uses.

## Out of scope

For the user to approve.

- Album art (row OI1:29).
- Guitar, bass, vocals and gamepad. Hydra paths drums.
- Tour mode and its run modifiers, Judgements mode, Practice and the No Kicks modifier.
- A dmleaderboards-style comparison for Stage Tour, and reading the game's `progression.bin`.
- Drawing flams or the free presses of a drum roll in the Preview.
- Any platform but Windows x64, the only one the game's DLL runs on.

## Blind list

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| Clone Hero mode shows and decides nothing different | GC1 | "commit it. so my idea is to have two modes for the app; hydra and stage tour. stage tour would have its own analysis settings and its own database. what would this look like? create a mock design" (session 279f1780-5354-454e-bd01-912896598f3f) | B0, G1 to G7 | `hydra_compare_db` of B0's database against the join's exits 0 on Build 1 and Build 3; the `tests` diff changes no existing check; the stamp lines are untouched. A changed Clone Hero result makes the comparison exit 1. |
| Stage Tour results live only in `hydra_stagetour.db` | GC2 | "commit it. so my idea is to have two modes for the app; hydra and stage tour. stage tour would have its own analysis settings and its own database. what would this look like? create a mock design" (session 279f1780-5354-454e-bd01-912896598f3f) | C1, TG1 | C1's path test; TG1 checks the scratch `hydra.db` is unchanged after a Stage Tour scan and analysis. A write to it fails the test. |
| A setting changed in one mode never changes the other's | GC3 | "commit it. so my idea is to have two modes for the app; hydra and stage tour. stage tour would have its own analysis settings and its own database. what would this look like? create a mock design" (session 279f1780-5354-454e-bd01-912896598f3f) | C1, TG1 | C1's two-way settings test; TG1 reads the Clone Hero popup after switching back. |
| Songs come only from the user's install; the repo and fixtures hold none | GC4 | "the way we would implement this is to detect the user's install and use their files. note that down." (session 279f1780-5354-454e-bd01-912896598f3f) | S1, S2, S3, TG1 | Every test builds its own package (S2, TG1); the reviewer of each Phase 2 and 3 branch lists the files added and confirms none is game data; `hydra_stcheck` leaves no file behind. |
| Stage Tour screens show the mockup's text and rows | GC5 | "alright that looks good. is there anything else that could affect score that hasnt been looked at yet?" (session 279f1780-5354-454e-bd01-912896598f3f) | U2, U3, U4, TG1 | TG1 reads each Stage Tour label and compares it with the mockup's; the real-app captures are shown to the user. |
| The Path Builder opens a Stage Tour song under Stage Tour's rules | GC6 | "the path builder can just use the stage tour logic?" (session 279f1780-5354-454e-bd01-912896598f3f) | U5, TG1 | U5's harness test reads the same optimal score the main app stored. |
| Stage Tour keeps Safe paths | GC7 | "you didnt even check to see how stage tour spawns fills? thats a pretty important thing to check. also, why would safe paths be gone? if anything its simpler because theres no dynamic hit window" (session 279f1780-5354-454e-bd01-912896598f3f) | G4, G5, U3 | G5's Safe paths test drops the path that does not fit the window and keeps the one that does; TG1 finds the "Safe paths" box in the Stage Tour popup. |
| The Preview plays a Stage Tour song | GC8 | "the plan should also cover viewing stage tour songs in the preview" (session f41912df-a0e6-4df8-8d9b-52bdea2126f5) | V1, V2, A2, TG1 | TG1 opens the Preview tab and reads its note count and score box against the stored path; A2's sample test; the main session's listen on this machine. |
| Hydra's Stage Tour numbers are compared with the game's results screen | Phase 4 | question 2 | LS1, LS2 | The saved run folders hold Hydra's output and the user's reading, equal. |

## Premise map

Every `checked` row was opened by the planner on 2026-12-12. Rows from P50 up report what `docs/stage-tour/README.md` says the game's code does; the planner did not open that code for them, so they are `unchecked`.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: `core::Rules` holds the user's judgment calls, not facts about a game. | code | `src/core/rules.h:3` `call, not a fact about Clone Hero, so it is configurable through` | checked 2026-12-12 |
| P2: Clone Hero's note is 50 points and a cymbal adds 15. | code | `src/core/model.h:176-177` `inline constexpr int kCymbalBonusPoints = 15;` | checked 2026-12-12 |
| P3: Clone Hero's star multipliers are a fixed array of seven. | code | `src/core/stars.h:25-26` `0.1f, 0.5f, 1.0f, 2.0f, 2.8f, 3.6f, 4.4f};` | checked 2026-12-12 |
| P4: An activation needs two of Hydra's bars, and one bar lasts two measures. | code | `src/core/timing.h:59` `inline constexpr int kSpActivationBars = 2;` and `src/core/timing.h:286` `inline constexpr int64_t kMeasuresPerSpBar = 2;` | checked 2026-12-12 |
| P5: The engine refuses an activation by the fill deadline. | code | `src/search/engine.cpp:1330-1331` `if (fill_refuses(e_offset, early_fill_window_ms_)) return false;` | checked 2026-12-12 |
| P6: The graph puts a chord's own phrase on the edge into that chord before it adds the chord's activation edge. | code | `src/search/graph.cpp:218-224` `ScoreGraphEdge* act_edge = add_act_edge(sg.sp, *timestamp.activation_length);` | checked 2026-12-12 |
| P7: So in Clone Hero mode the phrase on an activation chord counts toward that activation. | unchecked | `src/search/engine.cpp:1293-1295` shows the engine adding an edge's fresh phrases to the meter; the path from there to the activation test was not traced end to end. | G5 |
| P8: At the cap, the new end is the earlier of the old end plus one bar and the collecting note plus the cap. | code | `src/search/graph.cpp:328-330` `Timecode ext = plusmeasure(tc, sp_bars_to_measures(1));` | checked 2026-12-12 |
| P9: One function says which notes of a squeezed-out chord pay outside Star Power. | code | `src/core/scoring.cpp:63` `bool sqout_pays_outside(size_t place, core::SqOutRule sqout_rule) {` | checked 2026-12-12 |
| P10: Clone Hero's end is inclusive, with a leeway after it. | code | `src/core/backend_value.h:28` `inline bool paid_by_sp_walk(double offset_ms) { return offset_ms <= 0.0; }` and `src/core/rules.h:32` `double backend_leeway_ms = 3.0;` | checked 2026-12-12 |
| P11: Clone Hero's window is clamped between two constants. | code | `src/core/note_window.h:35-36` `inline constexpr double kWindowBackMs = 85.0;` | checked 2026-12-12 |
| P12: A chord holds at most one note per lane colour, five in all. | code | `src/core/model.h:239` `static constexpr size_t kLanes = 5;` and `src/core/model.h:307` `std::array<std::optional<ChordNote>, kLanes> notemap_{};` | checked 2026-12-12 |
| P13: Hydra has four difficulties. | code | `src/parse/chart_reading.h:16` `enum class Difficulty { Expert, Hard, Medium, Easy };` | checked 2026-12-12 |
| P14: A chart's format is one of four file kinds. | code | `src/parse/chart_files.h:21` `enum class ChartFormat { None, Mid, Chart, Sng, Srb };` | checked 2026-12-12 |
| P15: Hydra flips disco sections only with Pro Drums on. | code | `src/parse/song.cpp:530` `if (pro && in_disco) chord.apply_disco_flip();` | checked 2026-12-12 |
| P16: The database path is one fixed name beside the exe. | code | `src/app/config.cpp:102` `return join_folder(exe_dir(), "hydra.db");` | checked 2026-12-12 |
| P17: A harness can point the app at scratch files. | code | `src/app/config.h:111-116` `std::string rules_path;` | checked 2026-12-12 |
| P18: The song panel's tab list is fixed in code. | code | `src/ui/details_panel.cpp:325-348` `if (ImGui::BeginTabItem("Dynamics")) {` | checked 2026-12-12 |
| P19: The Path Builder is launched with only a chart file path. | code | `src/ui/details_panel.cpp:38` `app::launch_sibling(app::kPathBuilderExe, {app.selected->notespath});` | checked 2026-12-12 |
| P20: The settings group and toolbar buttons are Clone Hero's. | code | `src/ui/settings_bar.cpp:142` `if (!begin_group("Clone Hero rules")) return;` and `src/ui/library_toolbar.cpp:111` `if (ImGui::Button("Compare with dmleaderboards...")) {` | checked 2026-12-12 |
| P21: One results stamp and one chart stamp mark stored rows. | code | `src/store/stored_versions.h:55` `inline constexpr StampRule<std::string_view, 1> kResultsStamp` and `src/store/stored_versions.h:68` `inline constexpr StampRule<int, 1> kChartMetaStamp{6, {6}};` | checked 2026-12-12 |
| P22: Clone Hero's song speed runs from 10 to 5000 percent. | code | `src/core/model.h:134-135` `inline constexpr int kMaxSpeedPercent = 5000;` | checked 2026-12-12 |
| P23: `activation_note` falls back to the kick only when a chord has no pad. | code | `src/core/model.cpp:338-339` `if (kick) return *kick;` | checked 2026-12-12 |
| P24: A record's key holds Clone Hero-only parts. | code | `src/store/record_store.h:125` `int legacy_fills = 0;` | checked 2026-12-12 |
| P25: An activation's first end is measured from the activation chord. | code | `src/search/graph.cpp:407-409` `plusmeasure(act_edge->dest->timecode, sp_bars_to_measures(sp));` | checked 2026-12-12 |
| P26: Hydra's audio formats are a fixed list. | code | `src/core/audio_sniff.h:54` `inline constexpr AudioExtension kAudioExtensions[] = {` | checked 2026-12-12 |
| P27: Hydra adds Clone Hero's 1,000 ms after a song's end. | code | `src/app/song_length.h:38` `inline constexpr double kSongEndPadMs = 1000.0;` | checked 2026-12-12 |
| P28: Safe paths is its own engine switch. | code | `src/search/engine.h:48` `bool safe_paths = false;` | checked 2026-12-12 |
| P29: Each headless GUI test starts from a scratch folder with an empty database. | code | `docs/agents/ui-testing.md:48` `and an empty DB. No sound card is touched.` | checked 2026-12-12 |
| P30: Hydra already carries a JSON reader. | code | `CMakeLists.txt:556` `# third_party/json parses assets/preview/3d-config.json (preview_config).` | checked 2026-12-12 |
| P31: In the game one measure is 4 times the chart's resolution. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Parsing\RebirthCommon.Parsing.TimeSig.w0.c:7` `return param_1 * 4;` | checked 2026-12-12 |
| P32: The game lets Stage Power start only when it is off and the meter is at or above a stored threshold. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Common\RebirthCommon.Engine.Common.StarPowerProvider.w0.c:834-838` `*(longlong *)(param_1 + 0xf8) <= *(longlong *)(param_1 + 0x18));` | checked 2026-12-12 |
| P33: On the activation lane the game makes that same test and starts Stage Power before it runs the ordinary hit. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Drums\RebirthCommon.Engine.Drums.DrumsHitLogic.w0.c:1279-1282` `RebirthCommon_Engine_Common_StarPowerProvider__ActivateStarPower` and `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Drums\RebirthCommon.Engine.Drums.DrumsHitLogic.w0.c:1351` `RebirthCommon_Engine_BaseHitLogic<DrumNoteGroup,_object,_object>__HitNote` | checked 2026-12-12 |
| P34: After adding to the meter the game cuts it back to its maximum. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Common\RebirthCommon.Engine.Common.StarPowerProvider.w0.c:1587-1592` `(double)*(int *)(param_1 + 0x10)) + *(longlong *)(param_1 + 0x20);` | checked 2026-12-12 |
| P35: The game's points per gem are 50, and a drum chart's base score adds 50 per lane. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine\RebirthCommon.Engine.EngineConfig.w0.c:859` `*(undefined4 *)(param_1 + 0x68) = 0x32;` and `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Parsing\RebirthCommon.Parsing.TrackExtensions.w0.c:794` `uVar8 = uVar8 + iVar7 * 0x32;` | checked 2026-12-12 |
| P36: The loader folds cymbals onto pads, and a note is in a fill up to and including the fill's end. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Drums\RebirthCommon.Engine.Drums.DrumTrack.w0.c:1432-1434` `bVar25 >> 3 & 0xfc;` and `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine.Drums\RebirthCommon.Engine.Drums.DrumTrack.w0.c:1885-1893` `RebirthCommon_Parsing_Microseconds__op_LessThanOrEqual(param_2,uVar5,0);` | checked 2026-12-12 |
| P37: The game's song speed runs from 75 to 125 percent. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\il2cppdumper\dump.cs:561658-561659` `public const int MAX_SONG_SPEED = 125;` | checked 2026-12-12 |
| P38: `hydra_compare_db` says whether two database files hold the same rows. | code | `tools/compare_db/compare_db_main.cpp:1-5` `Exit codes: 0 when every table is the same in both files, 1 when any table` | checked 2026-12-12 |
| P39: The development page has a section on proving identical results. | code | `docs/development.md:504-507` `must leave every stored result exactly as it` | checked 2026-12-12 |
| P40: Three builds: one per join, built by the main session after review. Builds 1, 2 and 3 are the Phase 1, 2 and 3 joins. | code | `docs/agents/agent-rules.md:20` `At most three builds run at once on this machine.` | checked 2026-12-12; the same line calls for each of the three |
| P41: A change under `src/ui` needs a real-app check, so Build 3 carries one. | code | `C:\Users\Patrick\.claude\gates\review_rules.py:31` `UI_CODE = re.compile(r"(?i)^src/ui/")` and `docs/agents/ui-testing.md:10` `Before merge the change is also seen in the real dev app` | checked 2026-12-12 |
| P42: A file a test writes for the real code to read is input, not a fake. | code | `docs/agents/brief-preamble.md:127` `A chart, ini or file the test writes for the real code to read is input, not a fake.` | checked 2026-12-12 |
| P43: A working reader for the decrypted chart layout exists in the work folder. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\tools\stdecrypt\ChartCheck.cs:35-40` `if (c.I32() != 0x74635453) return sb + " bad STct magic";` | checked 2026-12-12 |
| P44: The work folder's tool declares and makes the DLL calls for charts and audio. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\tools\stdecrypt\Program.cs:17` `public static extern int ReadReencryption(void* re, int* position, byte* buffer, int count);` and `C:\Users\Patrick\Downloads\StageTour-decomp\tools\stdecrypt\Program.cs:104` `p = Native.DecryptFresh(pkg, s.Chart.Position, s.Chart.CipherLength, out len, ps, pi, pi, pk, key.Length, Magic, Version, &cancel);` | checked 2026-12-12 |
| P45: The game's multiplier is a base plus the streak divided by a step, capped. | code | `C:\Users\Patrick\Downloads\StageTour-decomp\decomp\RebirthCommon.Engine\RebirthCommon.Engine.BaseHitLogic_DrumNoteGroup,_object,_object_.w0.c:5085-5088` `iVar6 = *(int *)(lVar1 + 0x70) + *(int *)(lVar2 + 0x44) / *(int *)(lVar1 + 0x6c);` | checked 2026-12-12 |
| P46: The mockup states the Stage Tour screens: three tabs, the breakdown rows, the settings rows and notes, the Game folder window, 95 songs and the database name. | code | `docs/mockups/two-modes/Main.dc.html:233` `hydra_stagetour.db, apart from Clone Hero's hydra.db` and `docs/mockups/two-modes/Main.dc.html:140` `95 songs from Stage Tour` and `docs/mockups/two-modes/Main.dc.html:108` `so there is no fill rule or early fill window to set.` | checked 2026-12-12 |
| P47: The findings page records that Hydra ships no Stage Tour data and reads the user's install. | code | `docs/stage-tour/README.md:421` `It finds the user's own install and reads from it.` | checked 2026-12-12 |
| P48: One store rule ranks a record's stamp and rules together, so Ready against Stale has one owner. | code | `src/store/record_store.cpp:1529-1531` `rank_row says which is readable.` | checked 2026-12-12 |
| P50: The threshold is half a bar, 4 measures; a full meter is 8 measures; and a finished phrase adds 2 measures. | unchecked | `docs/stage-tour/README.md` reports it; the constructor that sets the threshold and the maximum was not opened. | R0a |
| P51: A press is turned into a measure tick by rounding halves to even, a press on the end tick is outside, and each lane of a chord is its own press. | unchecked | `docs/stage-tour/README.md` reports it; the planner opened the conversion but not the rounding routine it calls. | R0a |
| P52: Stars use six multipliers, 0.5, 1, 1.75, 2.5, 3.4 and 4.2, rounded up. | unchecked | `docs/stage-tour/README.md` reports it; the table is in the game's data and was not read. | R0a |
| P53: The drum window is 70 ms each side, times the speed ratio above 100%. | unchecked | `docs/stage-tour/README.md` reports it; the planner saw the window read from a data address, not its value. | R0a |
| P54: A skipped fill's activation lane is hit for the player and pays as a normal press. | unchecked | `docs/stage-tour/README.md` reports it. | R0a |
| P55: A mid-measure time-signature change is rounded up to the next whole measure. | unchecked | `docs/stage-tour/README.md` reports it. | R0a |
| P56: Disco flips run only in four-lane drums. | unchecked | `docs/stage-tour/README.md` marks it inferred. | R0a |
| P57: Expert drops kicks flagged for Expert+, a flam's second press scores nothing, and a solo pays 100 per lane press. | unchecked | `docs/stage-tour/README.md` reports it. | R0a |
| P58: The song ends at the audio's length plus a fixed offset whose value is not recorded. | unchecked | `docs/stage-tour/README.md` reports the rule without the value. | R0a |
| P59: The package holds 128 songs, of which 32 tutorials and one calibration track are left out, leaving 95; a manifest field marks them. | unchecked | `docs/mockups/two-modes/Main.dc.html` states the counts; which field marks them was not read. | R0b |
| P60: 342 of 1,330 Expert activation notes are chords of two or more pads, and one Hard chart holds a pad and its cymbal together. | unchecked | `docs/stage-tour/README.md` reports both counts. | R0b |
| P61: Steam's app id for the game is 4452700, and Steam records its folder and library list where a program can read them. | unchecked | `docs/stage-tour/README.md` reports the id and the manifest; where Steam's own folder is recorded was not read. | S1 |
| P62: The user's DLL keeps working when called from outside the game, for every chart and for a whole audio stream. | unchecked | `docs/stage-tour/README.md` reports chart runs and the start of two audio streams. | S3 |
| P63: The audio stream's Vorbis data can be handed to Hydra's existing reader; which stems play; whether a song has a delay. | unchecked | `docs/stage-tour/README.md` reports the container and codec only. | A1 |
| P64: The results screen shows the engine's own score for the player at this PC. | unchecked | `docs/stage-tour/README.md` reports it. | LS1; blocks nothing |
| P65: A headless test can see what the main app launches the Path Builder with. | unchecked | `src/app/launch.h` was read for the launch call only. | TG1 |
| P66: Main's build can analyze `testdata/input` into a database file for the comparison. | unchecked | `docs/development.md` was read for the section's first lines only. | B0 |
| P67: The moment a Stage Tour fill starts drawing has no owner row. | unchecked | `docs/stage-tour/README.md` states the game's rule; the owner maps hold no row for it. | V2 |
| P68: Each live step is tried at most three times. | unchecked | `docs/agents/brief-preamble.md` asks for a cap; the number three was chosen by the planner. | question 2 |
