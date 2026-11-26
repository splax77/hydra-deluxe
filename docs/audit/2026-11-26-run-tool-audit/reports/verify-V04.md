# Verify V04 (task RTA-V04, agent a21fc76aaea03e97b, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6)

Batch V04: F1-wave2-04 to -09, F2-main-01, F2-main-02, and the four side notes of F2-main. Read-only; nothing was run, so every claim is "by reading" unless it says "open". Refs: main f70b623ac and branch a1f07c97, read with `git show` and `git grep` only. Blame and commit subjects come from `git blame` and `git log -1` on those refs.

Short result: seven hold and five hold with changes; none fails. Three changes matter: F1-wave2-08 says the engine has no ms form of the pay test, and it has one (`core::paid_by_sp_walk`); F2-main-02 cites only TM-27 and misses that TM-25 states the inclusive edge, and its equal-edge row is pinned by a test and a commit; F1-wave2-05 says `tick_at_ms` has no test, and it has several.

## F1-wave2-04 (ref branch): `step_end_at_lead_ms` has no caller

Verdict: holds.

Homes found: `src/core/squeeze_rating.cpp:44` (definition, body calls `end_at_lead_ms(act.end_anchor_tick(step_index), act.sp_end_steps[step_index].end_tick, ...)`) and `src/core/squeeze_rating.h:180` (declaration). `git grep -n step_end_at_lead_ms a1f07c97` over the whole tree (src, tools, tests, docs) returns exactly those two lines and nothing else. The schedule calls `hydra::end_at_lead_ms` directly (`tools/replay_schedule.cpp:115` and `:256-257` on the branch). In `docs`, `end_at_lead_ms` appears only at `docs/development.md:558`; the step form appears nowhere in `docs`. The finder's "K6-adjacent" label is a reading of the result; the code facts are right.

Table: not needed; no input changes the answer. No split.

Open: none.

## F1-wave2-05 (ref branch): the test of "end_at_lead_ms has transfer_scale_between's slope"

Verdict: holds with changes.

Homes found: the test case "schedule: inside a steady span the engine's end at a lead is the ratio times the lead" in `tests/test_replay_schedule.cpp`; the claim's source comment in `src/core/squeeze_rating.h` ("transfer_scale_between is this rule's slope at a lead of zero, so inside the steady spans the end moves exactly the ratio times the lead"), quoted correctly.

What holds by reading: the test uses one hand-built map from `two_tempo_timing(std::nullopt)` (120 BPM to 240 BPM at tick 769, meter 4/4 only, `{{0, {4, 4}}}`), one lead of 20 ms, anchor tick 384, end tick 3072. It checks the Late result is `ratio->late * lead`, the Early result is `-ratio->early * lead`, and lead 0 equals `timing.timecode(3072).ms()` exactly. No time-signature change is in that timing, no small lead, no anchor on a change tick in this test case. All three "no" rows of the finder's table hold. The `steady_spans_at_ms` row holds: its only test use is the read-range check at `test_replay_schedule.cpp:2319-2320`.

What is wrong or overstated:
- The finder's row "`MsIndex::tick_at_ms` on its own: no test found" is false. `tests/test_timing.cpp` tests it directly: line 333 (round trip with `at`), lines 524-541 ("tick_at_ms reads each back"), lines 583-594. The finder searched `ticks_at` and `end_at_lead` (the tick_at_ms hits are in test_timing.cpp, outside the finder's grep). `MeasureCount::ticks_at` itself has no direct test: `git grep -E "ticks_at\b" a1f07c97 -- tests` finds only the end-at-lead test and the scan list. `measures_at_tick_f` has direct tests (`test_timing.cpp:353-364`).
- The cited line range 2593-2653 starts inside a helper (`plan_equal_split`); the test case itself starts at about 2617.
- The test's "every span exceeds the lead" check passes an unset span as fitting (`fits` is `!span || *span > lead`), and the test says so: before tick 384 and after tick 3072 there is no change. The finder wrote "checks that every steady span exceeds a 20 ms lead", which leaves out that two sides are unset.
- Other tests in the file cross a change with the engine's end (`test_replay_schedule.cpp:2662`, `:2706`, `:2728`, all built on `two_tempo_timing`). The finder read only the first. I did not read those bodies.

Splits: none. Quote check: the `squeeze_rating.h` comment is word for word. Open: none.

## F1-wave2-06 (ref branch): a time before the song's first tick

Verdict: holds.

Homes found (all `src/core/timing.cpp` on the branch): `index_at` (line 35-39), comment "or 0 before the first entry: a key before the first one reads the opening entry"; `MsIndex::ms_at_tick_f` and `MsIndex::tick_at_ms` (both use the first section for a key before it); `MeasureCount::span_at` (223) and `measures_at` (225-233), `ticks_at` (235-239) (span 0 for negative input, linear extension); `SongTiming::display_tick_at_ms` (351-354, `return tick < 0 ? 0 : tick`). `end_at_lead_ms` (`squeeze_rating.cpp:33-42`) has no clamp: for `lead_ms == 0.0` it returns `ms.at(end_tick)`; otherwise it runs press time through `tick_at_ms`, `measures_at_tick_f`, `ticks_at`, `ms_at_tick_f` without a floor.

Table (recomputed by reading):

| Input | `end_at_lead_ms` | `display_tick_at_ms` |
|---|---|---|
| press time below 0 ms | negative tick, first section's tempo and meter run backwards | clamps to 0 |
| press exactly 0 ms | tick 0 | tick 0 |

Splits: none shown. The two functions answer different questions (where an end lands, against which tick to draw); the finder says so, and the header comment of `ticks_at` and `measures_at_tick_f` ("display-layer only", "off the scoring surface") agrees.

Quote check: "D325, TM-11" holds. D325 is at `docs/audit/2026-10-03-fix-decisions.md:1875` and says the engine's clock is below zero through every song's lead-in; TM-11 is `docs/clone-hero/03-timing.md:111`, "The raw clock starts at least one second before chart time 0".

Open: needs a live read. Whether the game's own timeline before time 0 runs the opening tempo and meter backwards, as `end_at_lead_ms` does. TM-11 shows the clock is below 0, not what tempo the game uses there. No chart is shown with an anchor close enough to the start.

## F1-wave2-07 (ref branch): only `end_at_lead_ms` gives a sub-tick end

Verdict: holds with changes.

Homes found and confirmed: `src/search/graph.cpp:53-58` (`ScoreGraph::plusmeasure`, a cached call to `SongTiming::plusmeasure`) used at 317, 321, 323, 402, 409; `SongTiming::plusmeasure` (`timing.cpp:333`) calls `tick_after` which returns whole ticks; `src/search/engine.cpp:1092-1093` (`sp_end_time = mit->second.to_tick`) and `:1353` (`sqin_time`), both ticks; `src/core/sqout_chord.h:108` comment about one tick of slack and "plusmeasure's rounding (decision D40, recorded in ADR 0014)" (ADR 0014 line 300 is "### Three numbers the extreme-tempo rules use (D40)"; D40 is in the decision log at line 97); `src/app/preview_view.cpp:393-399` (reads `measure_count()` spans, places nothing) and `:436` (reads `window_end_tick()` into the screen); `src/core/model.cpp:746-747` (measures between a tick and an end). My own search of `src` and `tools` on the branch for `ticks_at(`, `tick_at_ms(` and `tick_after(` found as sub-tick uses outside `timing.cpp` only `squeeze_rating.cpp:40-41` and `src/core/song.cpp:186` (a time to a tick for a song second, not an end).

What is overstated: the headline "only `end_at_lead_ms` gives a sub-tick end" is true only inside `src`. In `tools` two other pieces of code place an end in ms by a straight-line rule: `tools/replay_schedule.cpp:302` `read_at_own_ms` (own end for a given read end, using the stored conversion; used at `:1130` and `:1150`) with the Python mirror `tools/ch_probe/experiments/play_chart.py:458` `own_end_now_ms`; and `end_shift_ms` (`replay_schedule.cpp:112-116`), whose branch for a geometry with no timing returns `ratio * lead_ms` ("stands for one steady tempo", its comment). These answer a different question (where the end sits for a read end, and the steady-tempo stand-in), so I do not call them a split. They are not placed by the engine's measure rule, which the finder's wording would hide. The finder searched `src/search`, `src/app`, `src/render`, `src/ui`, `src/store` and did not search `tools` for this.

Splits: none shown. Quote check: the `squeeze_rating.h` words "off the scoring surface, like measures_at_tick_f: it never feeds the graph or a record" are word for word. Open: none.

## F1-wave2-08 (ref main): a chord past a moved end is tested in ms, the engine's pay test is by tick

Verdict: holds with changes.

Homes found: `tools/replay_schedule.cpp:1005-1022` (the comment "A chord paid inside, before an end a lead moved earlier, is judged by that end when its own time is after it: SP-29 would pay a hit at its own time without Star Power"; `:1012` `acts[a]->deact_tick()`, `:1014` `moved_end = ms_of(*d) + final_shift[a]`, `:1015` `if (c.ms <= moved_end) continue;`, `:1019` the "inside_moved_end" band). Engine `src/core/backend_value.h:28` `paid_by_sp_walk(double offset_ms)` is `offset_ms <= 0.0`, comment "the window is inclusive at the deactivation node"; `:34` `after_sp_end(chord_tick, end_tick)` is `chord_tick > end_tick`.

Table, recomputed:

| Chord against the moved end | Tool (line 1015) | Engine's pay rule |
|---|---|---|
| chord ms below the moved end | `continue`, no end band | paid |
| chord ms exactly the moved end | `continue`, no end band | paid (inclusive) |
| chord ms above the moved end | gets the "inside_moved_end" band (when a link exists) | not paid at the moved end |

The two agree at the edge. No chart is shown where they differ.

What is wrong: "The engine has no function for a moved, sub-tick end, so the tool compares ms" overstates. The engine does have an ms-form of the same pay test, `core::paid_by_sp_walk(offset_ms)`, and the tool does not call it: `git grep -E "paid_by_sp_walk|after_sp_end" f70b623ac -- tools` finds nothing. `c.ms <= moved_end` gives the same truth value as `paid_by_sp_walk(c.ms - moved_end)` (a subtraction in IEEE doubles keeps the sign, and zero stays zero). Its callers inside the engine are `core::paid_by_sp` (backend_value.h:40), `src/search/engine.cpp:1306` and the `model.h` row at `:322`. By the common brief's "reading an engine value is not asking the engine" check, this file reads `deact_tick()` and decides the side of the end itself; the engine's own ms-form is not used. That is a K1 candidate in the finder's own table, even though it agrees. The engine has no function that gives the moved end itself (the tool gets that from `ms_of` plus `final_shift`), which is the part of the finder's sentence that is true.

Also not in the finder's table: lines 1010-1011 skip an anchor shifted later (`final_shift[a] >= 0.0`) and the activating chord's own row (`chords.at(pay.act_tick) == ci`); the rule only runs for an earlier-moved end.

Splits: none (agree at the edge). Quote check: the quoted comment is word for word. Open: none.

## F1-wave2-09 (ref main): the equal-room formula, history only

Verdict: holds.

Homes found and history checked: main `tools/replay_schedule.cpp:109-122` (`equal_room_lead_ms`). `git blame` at f70b623ac: lines 109-117 and 120-122 are `9e9ffd33c` (2026-11-21, "Schedule speaks in judge times: drop the seven fixed ms constants, give each press a band"); lines 118-119 are `b60fd96dd` (2026-11-08). Branch `equal_room_lead_ms` at `:152` (comment from `:136`), `last_lead_that_fits` at `:122` (halving, 200 rounds), the `at_zero <= 0.0` steady-form line at `:155`. `git blame` on the branch for the halving block (lines 118-130) shows `5444ea52b` ("Schedule: every end a lead moves comes from the engine's end at that lead, so an anchor's lead may cross a tempo change", 2026-11-25) with a few lines from `05d243ae5`; lines 140-160 are mostly `5444ea52b` with three `9e9ffd33c` lines and one `b60fd96dd` line. The finder's dates and commits hold. The finder's line numbers for the comment (146-151) are a few lines early: the branch comment starts at 136 and the steady-tempo sentence is at about 146-150; I did not count it to the line.

Not in the finder's note: `last_lead_that_fits` is also used at `tools/replay_schedule.cpp:479` on the branch (a second halving, for a different room search), so "200-round halving" is two users, not one.

Quote check: D320 item 1 is at `docs/audit/2026-10-03-fix-decisions.md:1845` and the sentence "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally" is there word for word, and "it can be split equally" is quoted in the code comment at `replay_schedule.cpp:110`. What it covers: that Hydra's rated need is split equally between the two presses; it says nothing about tempo changes or the halving. The finder's "no user's words for the 200-round halving were found" I could not contradict (I searched only the log text I opened, not every card).

Splits: none. Open: none.

## F2-main-01 (ref main): the schedule recomputes each chord's window side

Verdict: holds (the finder's open item is settled by reading).

Homes found: `tools/replay_schedule.cpp:465` `const ChordTimes chords = chord_times(song);`; `:496-499` builds `chord_ms` from `replay.chords[].ms` and then `const std::vector<double> sides = chord_sides_ms(chord_ms);`; `src/core/note_window.cpp:61` `out.sides_ms = chord_sides_ms(out.ms);` inside `chord_times`; `src/core/note_window.h:62-69` ("Built once from the song by chord_times, so every reader sees the same list"). The tool uses `sides[i]` at lines 512, 545, 630, 633, 843, 871, 1061, and uses `chords` (the engine's list) only through `chords.at(tick)`; I found no use of `chords.sides_ms` or `chords.ms` anywhere in the tool (`git grep` of `chords\.sides_ms|chords\.ms` in the tool returns nothing).

Settled by reading: the finder did not check whether `ReplayChord::ms` can differ from `timecode.ms()`. It cannot: `src/core/replay.cpp:116` sets `row.ms = ts.timecode.ms()` over `song.sequence[i]` for every `i` with `row.index = i`, and `chord_times` (note_window.cpp:50-61) pushes `ts.timecode.ms()` over the same `song.sequence` in the same order. The row is pushed at `replay.cpp:219` with no `continue` in between (the only `continue`s are at 250, 400, 415, outside the loop at 113-219). So the two lists are the same numbers in the same order and the tool's `sides` equals `chords.sides_ms`. It is a copy of the input, not of the rule, as the finder says.

Edge rows: empty chord list gives an empty `sides` in both. Splits: none. Open: none.

## F2-main-02 (ref main): the window and band edge rule has no engine home

Verdict: holds with changes.

Homes found (all at f70b623ac):
- C++: `tools/replay_schedule.cpp:248-250` `first_judge_ms` / `last_judge_ms`, comment "TM-27: a judge time equal to either edge is inside." (blame: `9e9ffd33c`, 2026-11-21); `.h:106-109` "(TM-27: equal is inside)". `far_press_refusal` `in_own` and `meets` (`:327-332`) use those two functions with `>=` and `<=`; the comment says a `|t - chord| <= side` test "rounds an edge one bit past it". `window_band`, `end_band`, `late_gem_band` (`:128-139`); `.h` Band comment "`to_ms` is always inside ... its `from_ms` is strict".
- Python `play_chart.py`: `_in_read_range` (439-448, ends included); `_ending_at` (576-588, empty only when `own_now_ms < window_from_ms`); `moved_band` (591-607; empty when `own_now_ms >= window_to_ms`, only on the strict, late-gem branch); `end_band` (395-397) just builds the dict; `_window_band` (571-573).
- TypeScript `press_schedule.ts`: `inWindow` (294-296, `>=` and `<=`), `beforeBand` (298-300, `<=` when strict), `inBand` (302-304), header lines 56-60 ("both inside (TM-27)").
- Engine: `src/core/note_window.h` gives the side (`window_side_ms`, `chord_sides_ms`) and no in-window test. My searches of `src` for `TM-27`, `in_window`, `inside the window`, `window edge`, `HitWindow` find no judge-time-in-window function.

Table rows recomputed: the first four rows of the finder's table hold (window edge inside in C++ and TS; non-strict from-edge inside; strict from-edge outside; to-edge inside). Row 5 (squeeze-in, own end exactly on the front edge) holds: C++ writes `if_end_before_ms` and Python fires the fallback on `read_end_ms < threshold` (`play_chart.py:546`) and `_ending_at` is empty only on `<`, so both keep the band `[front, front]` at equality. Row 6 holds, and it is a split at one input:

Split at one point (own end exactly on the late gem's window back edge): the C++ comment at `replay_schedule.cpp:252-253` ("is empty once the end reaches that edge") and the fallback comment at `:957-961` ("once the own end reaches the window's back edge ... paid inside") say the gem is paid inside at equality. The data it writes is `{"if_end_after_ms", read_at_own_ms(*link, sqout_fallback_after_ms(...))}` (`:963`, the back edge converted to read units). The Python fallback test is `if read_end_ms > block["if_end_after_ms"]` (`play_chart.py:538`, strictly after), so at equality the fallback does not fire and the gem goes out with `retimed = RETIMED_LATE` (line 545) and, from `moved_band` (line 599, `>=`), no band and `no_frame_in_band`. Inside Python, `moved_band` uses `>=` and the fallback uses `>`. The C++ comment's "reaches" agrees with `moved_band`, not with the fallback test. The input is "own end now equals the back edge", which is `read_end == if_end_after_ms` before rounding.

What the finder missed, which changes how row 6 reads:
- The equality case is a pinned case. Commit `198171f45` (2026-11-22, session b76a5e05, agent a080650d4, task sqt-t3-review) "play_chart: a late gem read exactly at its threshold has no band and says no_frame_in_band" added `moved_band`'s `>=` branch and a test, `test_a_read_at_the_threshold_leaves_the_gem_no_band_and_says_so` (`tools/ch_probe/tests/test_play_chart.py`, in `LateGemBandTest`), that reads at exactly `if_end_after_ms` and requires `retimed == RETIMED_LATE`, `band is None`, `no_frame_in_band`. So the behaviour at equality was chosen and tested in that session. The fallback's `>` is older (`ea4d247e3`, 2026-11-08, "TP2"); the C++ comments that say "reaches" are from `9e9ffd33c` (2026-11-21). I found no user words for either side in the commit messages.
- Whether a real run reaches exact equality: both sides go through a floating conversion (`read_at_own_ms` in C++ and `own_end_now_ms` in Python), so exact equality of the read end and of the own end may not coincide; the finder says "not worked through" and I did not either. Open: needs a run that puts the own end on the back edge to one bit.

What is wrong or overstated in the finder's text:
- It says "TM-27 only fits an early press ... and does not state that rule". That is true of TM-27 (`docs/clone-hero/03-timing.md:353-361`; the "Not proven" text quoted is there, but the finder quotes two of its three items and drops "the lag itself"). But the page does state the rule on the previous block: TM-25, line 335, "A note counts as missed only when the clock is strictly later than its window end, and a press is valid up to and including the window end." Label "Proven in the game's code", with "Hydra: not compared: nobody has read how `timing_tiers` ... treats a hit exactly on the edge" and "Ruling: none found". The tool's comments cite TM-27, which does not hold the "equal is inside" rule; TM-25 does for the back edge. TM-26 evidence (line 347) says the game admits a note "only when that difference is not above `+0x10` and not below `+0x18`", which reads as inclusive on both sides. So the candidate's "the cited page does not state the rule" is partly wrong, and the K6 reading (a cite to the wrong block) is a better fit than "no page states it".
- "Searched `src` for `in_window`, `window_side`, `edge` and `TM-27` and found none" cannot be right for `window_side`: `window_side_ms` is in `note_window.h:51` and the tool calls it at `replay_schedule.cpp:338`. The finder's other claim (no in-window test in the engine) holds.
- Other homes of an edge rule that the finder did not list, each answering a different question, so not splits: `src/core/squeeze_rating.cpp:277-307` (`timing_tiers`, `tier_for`: each tier edge is inclusive, "Each edge belongs to the band below it (D48 Q3)"; this answers "which tier does a needed timing fall in", and TM-25 names it as the place to compare); `src/core/note_window.cpp` `safe_is_short(safe_ms)` is `safe_ms < 0.0`, so a room of exactly zero is not short; `tools/ch_probe/experiments/sp_compare.py:332` `_inside` ("both ends included", a recorder row inside a compare window, not a hit window).
- `moved_band`'s `>=` applies only to a strict band (a late gem); the finder's list reads as if it were general.

Edge-rule checks (common.md items): the one-end ruling is not touched. The late-gem fallback compares the own SP end with a window edge; it does not give a second place where Star Power ends, and the 3 ms backend leeway is not read here. The question each side answers: C++ `first_judge_ms`/`last_judge_ms` and TS `inWindow`: "may a press be judged here", from the window; C++ fallback and Python `moved_band`/fallback: "has the late gem's band become empty (or the squeeze-in's)". The two Python tests answer that one question, and they differ at one point.

Quote check: "TM-27: a judge time equal to either edge is inside." is at `replay_schedule.cpp:248` word for word; `.h` comment at 106-107 word for word; TM-27 "open split: see questions page Q-32" is at line 360 word for word.

## Side notes from F2-main

### Side note 1: `play_chart.py:127-131` `RUN_CAP_S = 240.0` "an engineering choice; no ruling sets it"

Verdict: holds. The comment at `play_chart.py:127-131` reads "A run stops after this much wall time ... when its caller gives no cap ... The 240 s is an engineering choice; no ruling sets it." Not in the finder's note: there are other run-cap homes: `bot_run.py:432` `run_cap_s(length_ms)` (song length plus `POLL_CAP_EXTRA_S`) and `sp_watch.py:62` `RUN_CAP_S = play_chart.RUN_CAP_S`; `game_tools.py:169-171` picks between them. That is for F5.

### Side note 2: `press_schedule.ts:72-73`, `:832-834`, `:846-848` drop a press past its window's back edge

Verdict: holds. Header lines 72-73 say a later group "is dropped once its prediction is past its window's back edge". Code at `:832` (later group) and `:846` (head press) both use `now > e.window.to_ms`, so a prediction exactly on the back edge is kept: inclusive, the same edge as F2-main-02. The head press branch also sets "no_frame_in_band" through a separate test at `:839-845`.

### Side note 3: `play_chart.py:571-573` `_window_band` and C++ `window_band` are two homes for a plain press's band

Verdict: holds with changes. `_window_band` (`play_chart.py:571-573`) builds `end_band(p.window_from_ms, p.window_to_ms, False)` from the file's window fields; C++ `window_band` (`replay_schedule.cpp:128-130`) builds the same three fields from chord and side, and is used at `:843` when a chord has no band. There is a third home the finder did not list: `press_schedule.ts:306-312` `bandOf` builds the window as a band when an entry has none (`from_strict: false`). The three give the same numbers by reading. Python's and the TS band edges come from the file's window fields, which C++ writes at `:1068-1069` from the same `first_judge_ms`/`last_judge_ms`. `band_middle_ms` is also duplicated (C++ `:123`, Python `play_chart.py:400`).

### Side note 4: `kit_tools.py:852-858` only copies `band` and `window_*`

Verdict: holds. Lines 848-858 copy `press.band` into the entry, copy `no_frame_aim_ms` only when a band exists, and copy `window_from_ms`/`window_to_ms` when set. It tests nothing about their values.

## Count

Candidates: 8 (F1-wave2-04, -05, -06, -07, -08, -09; F2-main-01, -02). Side notes: 4. Verdicts given: 12, equal to the 12 ids and side notes in the batch. Holds: F1-wave2-04, -06, -09, F2-main-01, side notes 1, 2, 4 (7). Holds with changes: F1-wave2-05, -07, -08, F2-main-02, side note 3 (5). Does not hold: 0.

Splits listed: one, the late-gem back edge at equality (F2-main-02, row 6). No other candidate in this batch shows two homes giving different answers at a tested input.

Outside my job: none beyond what is above.
