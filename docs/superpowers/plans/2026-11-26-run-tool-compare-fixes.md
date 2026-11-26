# Run-tool audit: the compare tools' fixes

Task id RTA-T9-PLAN-COMPARE. Written 2026-11-26 from `docs/audit/2026-11-26-run-tool-audit/owner-map-F4.md`. It was written at main `f53a515472b8cee336af0e5201a43e1afa9e4e9b`. Task J1 joined it with the schedule plan (`2026-11-26-run-tool-schedule-fixes.md`) and the player plan (`2026-11-26-run-tool-player-fixes.md`) and reread it at `ebc354cd59348991418285a3f3bb5f865c398cf6`, whose `src` and `tools` match main `58811e1b98dcc89ed582f36ef97867b6b9b41035`. No row here has ref `branch`, so nothing in this plan waits for `claude/schedule-refusal-fixes`.

What moved on main since the draft: of the files this plan cites, only `tools/ch_mcp/game_tools.py` changed. `ch_compare` and `anchor_lines` are the same code, eight and three lines lower. No change on main makes a task wrong or unneeded. The order of every task across the three plans, and which task owns which file when, is the table in the schedule plan's "Other plans" section.

## The plain version

Today four tools each decide for themselves whether a run passed, and each decides on more than the final score. The user's rule (D354 item 6) is simpler. A run passes when its final score equals Hydra's and it was played on the same song checksum, speed, no-fail and modifiers. Everything else still prints, as a clue to where a run went off, and decides nothing.

So one place says pass or fail: `compare_scorestats.compare`, which `ch_compare` prints. `sp_compare` and `score_compare` stop printing PASS and FAIL, and stop setting an exit code from their lines. `sp_compare`'s two typed windows, 100 ms and 150 ms, are removed (D354 item 4). In their place every game event belongs to one chord: the latest chord pressed at or before the event.

Several clue lines today rebuild a number the engine already works out. Once the schedule plan writes those engine values into the score JSON, the compare tools read them and drop their own arithmetic. Those tasks wait for the schedule plan. The tasks that only change who decides do not wait.

Five small fixes ride along: one builder for the run's settings, one wording for "could not compare", one word for a press exactly on time, the probe's "pressed" time read from the game's judged time, and the marker label built from its constant.

## Global constraints

- G1. Only `compare_scorestats.compare` returns a pass. No other compare tool prints the words PASS, FAIL, pass or fail as a verdict, and none sets its exit code from its lines.
- G2. No task adds a typed number. `EVENT_WINDOW_MS` and `LANDING_WINDOW_MS` are deleted, not renamed or replaced by another number. `sp_tools.GAP_MS = 50` stays ("50 - this is fine").
- G3. No task adds a deciding check. A new line may only be a clue.
- G4. A value the engine works out is read from the score JSON field the schedule plan carries out. No task recomputes it, and no task plans the carry-out.
- G5. Each test calls the real function on a score JSON that `hydra_replay score` wrote from a chart in `testdata/input` (the fixture CF0 saves), and on the tests' existing game-side files. No test types an expected count or score taken from one run.
- G6. Executors run only their own Python test file. They build nothing.

## Owner map

The full rows, with each owner's own words, are in `docs/audit/2026-11-26-run-tool-audit/owner-map-F4.md`. This table names the rows this plan builds from and how. Rows from other maps are named by map.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: What decides that a run passed? | The score line of `compare_scorestats.compare` (`tools/ch_mcp/compare_scorestats.py:157-160`), with the settings guard the user added in D354 item 6 (`_check_settings`, `:99-117`) | "score pass or fail. The game's score against Hydra's final.total." | `split` across three tools; merged by CF1, CF2, CF3 |
| O2: What settings does a run carry, and what if only some are given? | `RunSettings` (`compare_scorestats.py:89-96`); `ch_compare`'s all-or-none rule (`tools/ch_mcp/game_tools.py:1157-1160`) | "some but not all of them is refused before anything is read." | `split`; merged by CF1 |
| O3: What does a compare tool say when it could not compare? | No single owner: `game_tools.py:1168-1170`, `tools/ch_mcp/sp_tools.py:350-351`, `:356-357`, `:360-361`, `:367-368` | none claims it | `split`; merged by CF1 (the one line) and CF6 (its callers) |
| O4: Which chords have a press time? | `sp_compare.press_reach` and `run_reach` (`tools/ch_probe/experiments/sp_compare.py:107-150`) | "Each chord's PressReach by its `index`" | `found`; CF3 |
| O5: Gem, phrase-end, accent and ghost counts | `Song::note_count`, `Song::sp_phrase_count`, `count_dynamics` | see the F4 map | `carry out` by the schedule plan; read by CF5 |
| O6: The chart's base score | `Path::chart_base_score` | "The chart's base score: every note at 1x with no Star Power" | `carry out` by the schedule plan; read by CF5 |
| O7: What speed and difficulty Hydra's score is for | The score JSON's `speed_percent` and `chartmode` (`tools/replay.cpp:511-512`) | see the F4 map | `found`; printed as a clue by CF1 |
| O8: Which window paid this chord | `ReplayChord::paid_by` (`src/core/replay.h:214-219`) | "Every window whose core::paid_by_sp is true for this chord" | `carry out` by the schedule plan; read by CF4 |
| O9: The last chord an activation pays | none in the engine; `log.md` settles it: "read from the carried-out paid_by (F4 O8); the line no longer decides a pass" | n/a | read by CF4 |
| O10: Where an activation's Star Power ends as played | `Activation::window_end_tick` against the JSON's `deact_ms` | see the F4 map | `split`; see Stops S1 |
| O11: The multiplier Hydra shows on a chord | `ReplayChord::multiplier_shown` (`src/core/replay.h:202-205`) | "It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends." | `carry out` by the schedule plan; read by CF4 |
| O12: The game's running score after a chord, as Hydra works it out | `ReplayChord::cum_onscreen_total`, already in the JSON (`tools/replay.cpp:494`) | "The running total as the game's counter shows it" | `found`; CF2 |
| O13: Does this phrase end add a bar on Hydra's path | `Activation::bank_rise_ticks`, `Path::bank_arrivals` | "A phrase hit at the cap gains nothing and is not here." | `carry out` by the schedule plan, into the path dump only; not read here, see Stops S4 |
| O14: The game's full meter, and the chart's resolution | SP-11 for the 30 (`log.md`); `Song::tick_resolution` for the resolution | see the F4 map | resolution `carry out` by the schedule plan; read by CF4 |
| O15: When the meter is ready, Hydra's time and the game's | `sp_ready_ms` in the schedule; `sp_tools._first_ready` | see the F4 map | `found`; no verdict today, none added |
| O16: Which chord a game event belongs to | `PressReach`, `run_reach`, `_landed_chord` (`sp_compare.py:96-150`, `:491-503`) | "The latest chord whose first press (press_reach) is at or before the flip" | `found`; CF3 removes the two numbers |
| O19: The probe chart's marker gap | `probe_songs.MARKER_GAP_MS` (`tools/ch_probe/probe_songs.py:77`) | "A short run at a fixed gap placed before each test run." | `found`; CF9 |
| O21: The word for a press exactly on its chart time | none; `log.md`: "reply wording; taken as recommended" | n/a | CF7 gives it one home |
| F1 O12: The last chord Star Power pays, as the compare reports it | Hydra's side `paid_by`; the game's side `_check_end_chord` | see the F1 map | Hydra's side read by CF4 |
| F3 O1: The number an activation carries in text | three screen sites, `split` | see the F3 map | `split`, with no merge task in either plan; CF8 and Stops S3 |
| F3 O3 | the same question as O11 | | CF4 |
| F5 O25: When the game judged a probe press | `judged_ms` on the press row | "the song time the game judged it at (IN-93)" | `found`; CF7 |

## What changes on screen and in replies

Every change below is a tool's printed text or exit code. No Hydra screen, score or schedule file changes.

**`ch_compare` and `compare_scorestats`.** The pass word now follows the score and the four settings only.

- Before: `total_notes: pass; game 512 (...); Hydra gems 512 (...)`. After: `total_notes (clue): same; game 512 (...); Hydra gems 512 (...)`, or `differs` in place of `same`. The same for `notes_hit`, `sp_phrases_total`, `sp_phrases_earned`, `accent_notes_hit, ghost_notes_hit` and `sp_activations`.
- `score:` and the four settings lines keep `pass` or `FAIL`, unchanged.
- New clue line: `speed (clue): same; game playback_speed 100 (...); Hydra's score is for speed_percent 100, chart mode "Expert Pro Drums, 2x Bass" (...)`.
- Last line. Before: `pass` or `fail`, or nothing after `compare failed: KeyError: ...`. After: `pass`, `fail`, or `not compared: KeyError: ...` as the last line.
- Command line, some settings given. Before: with `--checksum` but no `--speed`, one FAIL settings line and exit 1. After: `refused: give all of the run's settings, or none; missing: playback_speed`, exit 2. A bad `--player-index` prints the `not compared:` line and exits 2, where today it ends in a traceback.

**`sp_compare` and `ch_sp_compare`.**

- First line. Before: `Summary: 31 PASS, 3 FAIL`. After: `Clues: 31 on the path, 3 off it; these lines decide nothing (ch_compare gives the pass)`.
- Each line. Before: `PASS phrase rise after chord 40 ...` or `FAIL ...`. After: `on   phrase rise after chord 40 ...` or `OFF  ...`.
- Exit code. Before: 1 when any line said FAIL. After: 0 whenever the report printed; 2 when it could not compare.
- Landing chord. Before: `game no chord within 150 ms`. After: `game no chord pressed at or before the flag turned on`.
- Doubling. Before: `[4] within 100 ms, expected 8`. After: `[4] before chord 41's press, expected 8`.
- Multiplier line. Before: `multiplier at each chord: 480 of 480 chords match (one chord of lag allowed)`. After (CF4): `multiplier at each chord: 471 of 480 chords equal Hydra's shown multiplier; first difference at chord 12 ...`.
- Resolution. Before: `compare refused: give resolution, ...`. After (CF4): the argument is gone; a score JSON without the resolution gives `not compared: ...`.
- Full meter note. Before: "Not a PASS or FAIL: the score JSON has no per-chord meter ...". After (CF3): "No mark: the score JSON has no per-chord meter ...". The note's facts do not change (Stops S4).
- A chord with no press time. Before: `compare failed: KeyError: 512`. After: `not compared: the schedule has no press for chord 512 (and 2 more)`.
- Ready lines (CF8). Before: `ready for activation 0: ...` for the first activation. After: `ready for activation 1: ...`.

**`score_compare`.** Before: `PASS run end: ...`, `FAIL score step at chord index 7: ...`, exit 1 on any FAIL. After: the same facts with no PASS or FAIL word, a first line saying they decide nothing, and exit 0 whenever the report printed. Hydra's points for a chord come from the on-screen running total, so a solo's bonus shows on the solo's last chord.

**Probe lines and the anchor line.** A press of exactly 0 ms reads `0 ms early` in the probe and `0.0 ms late` on the anchor line today. After: both say `on time`. The probe row's "pressed" figure is the game's judged time when the row has one, and says so when it has none.

**Watch window.** `Marker notes (100 ms gaps):` reads the same today and after; the 100 comes from `MARKER_GAP_MS`.

## Tasks

Order: CF1, CF2, CF7, CF9 and CF11 start together. CF3 follows CF2. CF0 waits for the schedule plan's R1 to merge, and R1 waits for that plan's E1. CF4 and CF5 follow CF0. CF6 follows CF1, CF4, CF7 and the player plan's PL2, which owns `game_tools.py` before it. CF8 follows CF6 and the player plan's PL5. CF10 follows CF6 and CF8. The table of every task across the three plans is in the schedule plan's "Other plans" section.

### CF0: Save one real score JSON and write down the carried field names

Who: the main session, because it needs a built `hydra_replay`.

Blocked by: task R1 of `docs/superpowers/plans/2026-11-26-run-tool-schedule-fixes.md`, merged to main (R1 itself waits for that plan's E1). R1 says it writes, per chord, `multiplier_shown` and `paid_by` (a list of objects with `act_tick`, `deact_tick` and `offset_ms`), and at the top level `base_score`, `resolution` and `counts` with `notes`, `sp_phrases`, `accents` and `ghosts`. A plan is not proof of what the built tool writes, so premise row U1 holds these names until CF0 reads them from a real file.

What: run `hydra_replay score` on one chart in `testdata/input` that has Star Power, an accent or ghost, and a solo. Save the JSON as `tools/ch_probe/tests/data/score_carried.json`. If a key's name differs from the list above, correct it in CF4 and CF5 before they are dispatched.

Owns: `tools/ch_probe/tests/data/score_carried.json`.

Acceptance: the saved file holds every key in the list above, and at least one chord's `paid_by` is not empty. If one is missing, CF0 stops and reports which, and CF4 and CF5 do not start.

Closes: nothing by itself. Settles U1.

### CF1: One pass rule, one settings builder, one "not compared" line

Owns: `tools/ch_mcp/compare_scorestats.py`, `tools/ch_mcp/tests/test_compare_scorestats.py`.

Uses: O1, O2, O3, O7.

`compare` returns true when the score line and the four settings lines pass, and for no other reason. The six count lines print `same` or `differs` under a `(clue)` label and feed nothing into the return. With no settings given, the settings line still fails the run, as today. The header comment is rewritten to point at D354 item 6 instead of listing what is checked.

One new function builds the run's settings from the four values. It returns the settings when all are given, nothing when none are, and raises a refusal naming the missing ones when only some are. This is `ch_compare`'s rule, moved to where both callers reach it. The command line passes its modifier list as given; an absent `--modifier` is an empty list, as today.

One new function writes the `not compared: <type>: <text>` line. `main` uses it for a bad player index and exits 2.

One new clue line prints the game's `playback_speed` beside the score JSON's `speed_percent` and `chartmode`. It decides nothing (G3). The game's `difficulty` is not compared: the F4 map says its source is not traced.

Acceptance, each a test in the task's test file:
- A stats copy whose score and settings match but whose `notes_hit` differs returns true, and its `notes_hit` line says `differs`.
- The same with each of the other five count lines changed in turn returns true.
- A stats copy whose score differs returns false. So does each of the four settings changed in turn, and so does no settings given.
- No count line holds the word `pass` or `FAIL`.
- The settings builder returns settings for all four, nothing for none, and refuses each case of one, two or three given, naming exactly the missing ones.
- `main` with some settings exits 2 with the refusal; with a bad player index it exits 2 and its last line starts `not compared:`.
- The speed line prints the JSON's own `speed_percent` and `chartmode`, and a stats copy at another speed still returns what the score and settings give.

Closes: L-F4-018 (this tool's half), L-F4-027, L-F4-002, L-F4-028 (the line; CF6 wires it).

### CF2: `score_compare` stops deciding and reads the on-screen total

Owns: `tools/ch_probe/experiments/score_compare.py`, `tools/ch_probe/tests/test_score_compare.py`.

Uses: O1, O12.

`report` prints every line without a PASS or FAIL word, under a first line that says the lines decide nothing. It returns nothing, and `main` exits 0 once the report printed. `stop_check` returns the run-end line without the verdict word; its true or false stays, because `sp_compare` counts it as a clue.

Hydra's points for a chord become the step in `cum_onscreen_total`, which the score JSON already holds. `HydraChord.total` reads that field.

Acceptance:
- `main` exits 0 on a press log with a wrong step, on one with a chord missing, and on a run that stopped early. Each of the three still prints its line.
- No printed line starts with `PASS` or `FAIL`.
- On the fixture chart with a solo, the step at a chord inside the solo equals the change in that chord's `cum_onscreen_total`, read from the JSON, and the solo's last chord carries the bonus.

Closes: L-F4-017, L-F4-018 (this tool's half).

### CF3: `sp_compare` stops deciding and drops the 100 and 150 ms windows

Blocked by: CF2 (it changes `stop_check`'s line).

Owns: `tools/ch_probe/experiments/sp_compare.py`, `tools/ch_probe/tests/test_sp_compare.py`.

Uses: O1, O4, O16.

`Report.check` writes `on` or `OFF` in place of PASS or FAIL. The first line becomes the "Clues" line. `main` returns 0 once the report printed. The header's exit-code sentence is rewritten.

`EVENT_WINDOW_MS` and `LANDING_WINDOW_MS` are deleted. One rule replaces every use: a game event belongs to the latest chord whose first press is at or before it. That rule is `_landed_chord` with its cut-off removed. Each search then runs from a chord's first press up to the next chord's first press; the song's last chord runs to the last row, as `_check_multipliers` already treats it.

- Phrase rise: the rise for a phrase-end chord is the first rise that belongs to that chord. Each rise belongs to one chord, so two close phrase ends can no longer take each other's rise.
- The early-rise hint looks in the chord before, not 100 ms back.
- Doubling and "end time ahead": rows from the flip up to the next chord's first press.
- Halving: rows from the last active row up to the next chord's first press after the game's end time.
- Flag clears: the line prints Hydra's `deact_ms`, the game's time and the difference, with no on or off mark. `deact_ms` is the deactivation node, not the end as played, so the line says so. Before: `activation 1 flag clears at Hydra's end: Hydra ..., flag 0 at ...` (P32). After: `activation 1 flag clears, against Hydra's deactivation node: Hydra ..., flag 0 at ...`. The end as played is on the open list (S1): the line cannot print it until the score JSON carries it.
- Landing chord: no cut-off; the text no longer names 150 ms.
- Full meter note: its "Not a PASS or FAIL" opening becomes "No mark". What it reports stays.

Before any check, `compare` confirms every chord of the score JSON has a press time, and raises a `ValueError` naming the first missing chord and how many more.

Acceptance:
- The names `EVENT_WINDOW_MS` and `LANDING_WINDOW_MS` are gone from the module, and the test file's own import of the module holds no numeric window constant beyond the ones it had (`GAME_FULL_METER_PER_RESOLUTION`, `PHRASES_PER_FULL_METER`, `DEFAULT_WIDTH`).
- `main` exits 0 on a watch file that has each kind of OFF line in turn: a missing rise, a wrong `sp_max`, an activation off the path's chord, a wrong end chord, a multiplier difference, a run that stopped early.
- No line starts with `PASS` or `FAIL`; the first line is the "Clues" line.
- A flip 400 ms after its chord's press, with no later chord pressed before it, lands on that chord. Under the old 150 ms rule it landed on none.
- A rise 300 ms after a phrase-end chord's press and before the next chord's press is that chord's rise. A rise at or after the next chord's first press is not.
- Two phrase-end chords pressed a few ms apart each get their own rise whichever comes first in the loop.
- A score JSON with a chord the schedule does not press raises the `ValueError` that names the chord.
- No flag-clear line holds the words "Hydra's end", on a watch file with an activation the path has and on one with an activation it lacks.

Closes: L-F4-009, L-F4-010, L-F4-014, L-F4-031, L-F4-013 (the verdict half), L-F4-018 (this tool's half).

### CF4: `sp_compare` reads the engine's carried values

Blocked by: CF0, CF3. Uses premise row U1.

Owns: `tools/ch_probe/experiments/sp_compare.py`, `tools/ch_probe/tests/test_sp_compare.py` (after CF3).

Uses: O8, O9, O11, O14, F1 O12, F3 O3.

- End chord: Hydra's last chord is the last chord whose carried `paid_by` names this activation's window. The `in_sp` and tick-range scan goes.
- Multipliers: each chord is compared with its one carried `multiplier_shown`. `_expected_multipliers`, the two neighbours and "one chord of lag allowed" go. The line counts how many chords equal it and names the first that differs. `sp_multiplier()` stays for the doubling and halving lines (L-F4-029, no change).
- `sp_max`: the resolution is read from the score JSON. `compare`'s `resolution` argument and `main`'s `--resolution` go. The 30 stays, pointing at SP-11.

Acceptance, on the CF0 fixture:
- The end chord the line names for each activation is a chord whose `paid_by` in the JSON holds that window, and no later chord's does.
- The multiplier line's count of equal chords, on game rows built to show each chord's `multiplier_shown`, is every compared chord; changing one row's multiplier to the neighbour chord's different value makes that chord the named first difference.
- `compare` takes no resolution, and a score JSON with the resolution removed raises an error that names it.

Closes: L-F4-005, L-F4-006, L-F4-007, L-F1-017 (Hydra's side), L-F4-011, L-F4-012, L-F3-006, L-F3-007, L-F3-008, L-F3-030, L-F4-019. L-F4-013's meter half is not closed: see Stops S4.

### CF5: `compare_scorestats` reads the engine's counts and base score

Blocked by: CF0, CF1. Uses premise row U1.

Owns: `tools/ch_mcp/compare_scorestats.py`, `tools/ch_mcp/tests/test_compare_scorestats.py` (after CF1).

Uses: O5, O6.

`hydra_counts` reads the gem count, the phrase-end count, the accent and ghost counts and the base score from the carried fields. Its own sums over the chord rows go, and so does `final.notes + accent + ghost`. The `base_score (reported)` line prints the carried base score by its engine name.

Acceptance, on the CF0 fixture: each clue line prints the number the JSON's carried field holds; a fixture copy with the carried gem count changed prints the changed number, which shows the tool no longer counts rows; a JSON without the fields raises an error naming the missing one.

Closes: L-F4-001, L-F3-041.

### CF6: The MCP callers

Blocked by: CF1, CF4, CF7, and PL2 of the player plan, which owns `game_tools.py` and `test_game_tools.py` before this task.

Owns: `tools/ch_mcp/game_tools.py` (only `ch_compare` and `anchor_lines`), `tools/ch_mcp/sp_tools.py` (only `ch_sp_compare`), `tools/ch_mcp/server.py` (only the `ch_compare` and `ch_sp_compare` wrappers), `tools/ch_mcp/tests/test_game_tools.py`, `tools/ch_mcp/tests/test_sp_tools.py`.

Uses: O2, O3, O21.

`ch_compare` builds its settings with CF1's builder and ends with CF1's `not compared:` line when it could not compare. `ch_sp_compare` drops its `resolution` argument and its refusal for it, and uses the same `not compared:` line at all four of its failure sites. The two `server.py` wrappers follow: the argument goes, and their text stops saying "one PASS or FAIL line per check". `anchor_lines` takes its early, late or on-time word from CF7's function.

Acceptance:
- `ch_compare`'s last line is `pass`, `fail` or starts `not compared:`, one test each, the third on a missing stats file.
- `ch_compare` with two of four settings returns the builder's refusal.
- `ch_sp_compare` on an unreadable watch file, schedule, press log and score JSON each ends with a line that starts `not compared:`.
- `ch_sp_compare` and its server wrapper take no `resolution`.
- `anchor_lines` on an aim of exactly 0 says `on time`; on -1 `early`; on +1 `late`.

Closes: L-F4-028, L-F4-027 (`ch_compare`'s side), L-F4-024 and L-F4-025 (the anchor side).

Across the three plans, `game_tools.py` is owned by PL2 and then by this task; `sp_tools.py` by this task and then CF8; `server.py` by this task alone. `edge_probe.py` is CF7's alone: the player plan's draft changed the same probe line, and J1 gave that fix to CF7.

### CF7: The probe's judged time and the on-time word

Owns: `tools/ch_probe/experiments/edge_probe.py`, `tools/ch_probe/tests/test_edge_probe.py`.

Uses: O21, F5 O25.

One function gives the word for a lead: `early` above zero, `late` below, `on time` at exactly zero. `probe_lines` and `_lead_words` call it. `probe_row_lines` takes "pressed" from the row's `judged_ms`. A row with no `judged_ms` prints the clock at the write and says it is the write clock, not a judged time.

Acceptance: a lead of 0 reads `on time` in both probe lines; a row with `judged_ms` prints chart time minus `judged_ms`; changing only that row's `clock_ms_at_press` leaves the line unchanged; a row with a blank `judged_ms` says no judged time was recorded.

Closes: L-F5-043, L-F5-044, L-F4-024 and L-F4-025 (the probe side).

### CF8: The ready lines number activations from 1

Blocked by: CF6 (same file), and PL5 of the player plan (it calls PL5's function). Uses premise row U3.

Owns: `tools/ch_mcp/sp_tools.py` (only `ready_lines`), `tools/ch_mcp/tests/test_sp_tools.py`.

Uses: F3 O1.

`ready_lines` prints the activation's place in path order counted from 1, so the first activation reads 1 (D354 item 5: "run-tool text numbers activations and paths from 1, as the screens do"). The schedule file's `index` field is not changed. It does not add one itself. The player plan's PL5 puts one function in `play_chart.py` that gives the number text shows for a place counted from 0, and `ready_lines` calls it, as PL5's refusal and PL2's path refusal do. So the Python tools count for text in one place.

Acceptance: on a schedule with two activations the lines read `ready for activation 1` and `ready for activation 2`, in path order, and no line reads `activation 0`. The test calls PL5's function for the two expected numbers. The reviewer confirms `ready_lines` holds no `+ 1` of its own.

Closes: L-F3-027, L-F3-034, L-F3-035, L-F3-036, L-F3-002, and the `sp_tools.py` part of L-F3-001.

### CF9: The marker label reads its constant

Owns: `tools/ch_probe/experiments/watch_window.py`, `tools/ch_probe/tests/test_watch_window.py` (new).

Uses: O19.

The label is built from `probe_songs.MARKER_GAP_MS`.

Acceptance: the test patches `MARKER_GAP_MS` to another value and the label shows that value.

Closes: L-F4-036.

### CF10: The MCP page says what the tools now print

Blocked by: CF6, CF8.

Owns: `docs/agents/clone-hero-mcp.md` (steps 4 and the `ch_compare` paragraph).

The page's step 4 stops saying `ch_sp_compare` needs `resolution`, gives FAIL lines and "changes no PASS or FAIL". The `ch_compare` paragraph says a run passes on its score and settings and points at `compare_scorestats.compare` for the rest.

Acceptance: a search of the page for `resolution` near `ch_sp_compare`, and for "PASS or FAIL" in step 4, finds nothing; the `frame_probe_lines` sentence, which is another tool's, is untouched.

Closes: nothing in the ledger; it keeps the page true.

### CF11: D332 points at the function's one caller

Who: the main session, because the decision log is its file. Blocked by: nothing.

Owns: `docs/audit/2026-10-03-fix-decisions.md` (one pointer sentence on D332). No other task in the three plans owns that file.

D332 says `engine.pressed_input_hit` "stays for `watch_window.py`, which counts score rises with it" (P33). The audit's ledger says `watch_window.py` stopped calling it at commit 51b39ed69, ten days after D332 was written, and that its one live caller is `sp_compare._points_landed_row` (P34; U2 for the `watch_window.py` half). The code is right and does not change. D332's recorded choice does not change either. D332 gains one pointer sentence, in the log's own style, saying which function calls it now and since which commit.

The first step searches `tools` for every caller of `pressed_input_hit`, widening past the two files named here. If it finds a live caller other than `_points_landed_row`, the sentence names that one too.

Acceptance: D332's paragraph names `sp_compare._points_landed_row` as the caller; the reviewer runs the first step's search and confirms the callers the sentence names are the callers the search finds. A sentence that still reads as if `watch_window.py` calls the function fails it.

Closes: L-F4-023, L-F4-030.

## The live steps

None. No task starts the game.

## Stops

None left. Task J1 settled S1 and S3 from the user's recorded words; `docs/audit/2026-11-26-run-tool-audit/log.md`, section "J1", holds each. S4 was never a question for the user and is on the open list. The ids are kept so other lines that name them still read.

- S3, F3 O1. Settled: the file's fields stay counted from 0 and only text counts from 1 (D354 item 5 says "text"). CF8 goes, and it calls the player plan's one number function instead of adding one itself. The three C++ screen sites stay three; no run-tool row needs them merged, and J1's report names it for the main session.

## Open list

Clue lines the compare cannot fill yet. Neither decides a pass (D354 item 6), so neither changes a run's outcome or a Hydra screen, and neither is a question.

- S1, O10. The flag-clear line prints the score JSON's `deact_ms`, which is the deactivation node. The engine's end as played is `Activation::window_end_tick`, and the one-end ruling says there is one answer to where Star Power ends (P35). So the line must not call the node "Hydra's end": CF3 rewords it to say "deactivation node". The schedule plan's R1 now writes `window_end_tick` into the path dump, where an `Activation` is in hand. The score JSON does not carry it, because `hydra_replay score` replays typed windows and holds no `Activation`. The line stays a clue about the node until a row says where `sp_compare` reads the end as played from.
- S4, O13. The schedule plan's R1 writes `bank_rise_ticks` into the path dump, not the score JSON, and only per activation. `sp_compare` reads no dump, and the bars that arrive after the last activation (the engine's trailing bars) are not carried at all. So a phrase end missing from the carried lists could be at the cap or could be a trailing bar, and this plan cannot say which without inventing a rule. CF3 keeps the full-meter note's facts as they are. The meter half of L-F4-013 stays open until a row says where `sp_compare` reads the whole record from.

## Questions

None. Every visible change above is a tool message or exit code, which the user's words let through as recommended ("the wording of a message can go through as recommended"), or is what D354 items 4 and 6 ask for.

## Rows this plan leaves

- L-F4-003, -008, -015, -016, -020, -026, -029, -032, -034, -035, -037: `exits.md` says `no change`. L-F4-032's `--resolution` goes away in CF4 as a side of L-F4-019; its "single home" stays true.
- L-F4-004: exit 4, does not hold.
- L-F4-021: the ready line gives no verdict today, and D354 item 6 says clue lines decide nothing, so there is nothing to change.
- L-F4-022 and L-F4-033: no task. Their files are `tools/ch_probe/constants.py`, `tools/ch_mcp/frida_tools.py` and `tools/ch_mcp/trace_hits.py`, which no task in the three plans owns. `exits.md` asks them to read the engine's `whole_window_ms` values and `kWindowBackMs` instead of typed copies. Python cannot call either, and the F4 map has no row saying where the engine would write them for Python to read. Neither changes a value a user sees or a run's outcome: the ledger shows no input where they differ, the window probe's 0.01 ms tolerance covers the typed cap and floor, and the 85 ms count line gives no verdict (P36). J1 recorded that reason in `log.md`. They stay open until a map row names the carry-out.
- L-F4-023 and L-F4-030: CF11.
- L-F4-038: task DOC1 of the schedule plan, which owns `docs/clone-hero/03-timing.md`.
- L-F1-017, the game's side: no engine function answers what the game pays (the F1 map). The line no longer decides.
- L-F3-003, -004, -025, -026 and the rest of L-F3-001: their text is in `play_chart.py`, the schedule file and the branch. The schedule plan gives the `play_chart.py` lines to the player-and-kit plan.
- L-F4-013, the meter half: Stops S4.

## Out of scope, for the user to approve

- Whether the game's multiplier really lags one chord behind Hydra's shown value. The line is now a clue, so nothing waits on it; a run with a one-chord-late multiplier would settle it.
- Whether the game withholds a solo's bonus the way `cum_onscreen_total` does. The same: a clue line, and a run on a chart with a solo would settle it.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| A run passes on its final score and the four settings, nothing else | Plain version; G1 | CF1 | Tests: each of six count lines changed in turn still returns true; score or any one setting changed returns false |
| With no settings given the run fails | CF1 | CF1 | Test: no settings returns false |
| Count lines carry no verdict word | G1 | CF1 | Test: no count line holds `pass` or `FAIL` |
| `score_compare` decides nothing | G1 | CF2 | Tests: exit 0 on a wrong step, a missing chord, an early stop; no line starts PASS or FAIL |
| `sp_compare` decides nothing | G1; D354 item 4 | CF3 | Tests: exit 0 on each of six OFF kinds; no line starts PASS or FAIL |
| The 100 and 150 ms windows are gone and no number replaces them | G2 | CF3 | Tests: the two names are gone; a flip 400 ms after its chord still lands; a rise 300 ms after its chord is still its rise |
| An event belongs to the latest chord pressed at or before it | CF3 | CF3 | Tests: the rise before and at the next chord's press; two close phrase ends each keep their own rise |
| `GAP_MS = 50` stays | G2 | CF6 | CF6 owns only `ch_sp_compare` in `sp_tools.py`; the reviewer reads the diff for `GAP_MS` |
| No task adds a deciding check | G3 | CF1 | Test: a stats copy at another speed returns what score and settings give |
| Engine values are read, not recomputed | G4 | CF4, CF5 | Tests: a changed carried gem count prints changed; end chord and multiplier follow the JSON's fields |
| Hydra's chord points come from the on-screen total | CF2 | CF2 | Test: the step inside a solo equals the change in `cum_onscreen_total` |
| One settings rule for both entry points | CF1 | CF1, CF6 | Tests: the builder's all, none and each partial case; `main` and `ch_compare` both return its refusal |
| A compare that could not run says `not compared:` last | CF1, CF6 | CF1, CF6 | Tests: `main` on a bad player index; `ch_compare` on a missing file; `ch_sp_compare` on each of four unreadable inputs |
| A chord with no press time is named, not a KeyError | CF3 | CF3 | Test: the `ValueError` names the chord |
| The resolution comes from the score JSON, not the caller | CF4 | CF4, CF6 | Tests: `compare` and `ch_sp_compare` take no resolution; a JSON without it raises |
| A zero lead reads `on time` in both tools | CF7 | CF7, CF6 | Tests: probe lines at 0; `anchor_lines` at -1, 0, +1 |
| The probe's "pressed" is the judged time | CF7 | CF7 | Tests: follows `judged_ms`; ignores a changed write clock; says so when blank |
| Ready lines count from 1 | CF8 | CF8 | Test: two activations read 1 and 2 in path order, none reads 0 |
| The marker label follows its constant | CF9 | CF9 | Test: a patched constant shows in the label |
| Tests use a real score JSON | G5 | CF0 | CF0's acceptance: the saved file holds all six carried values, written by `hydra_replay score` |
| Executors build nothing and run only their own test file | G6 | every task | Each task's Owns line names one Python test file; CF0, the one step that needs a build, is the main session's |
| CF4 and CF5 do not start on a missing field | CF0 | CF0 | CF0's acceptance stops and reports the missing value |
| The MCP page matches the tools | CF10 | CF10 | The search named in CF10's acceptance |
| The flag-clear clue never calls the deactivation node "Hydra's end" | CF3; open list S1 | CF3 | Test: no flag-clear line holds "Hydra's end", with and without a path activation |
| `ready_lines` adds no one of its own; the number comes from the player plan's one function | CF8 | CF8 | Test calls that function for the expected numbers; the reviewer reads `ready_lines` for a `+ 1` |
| CF6 does not start while PL2 owns `game_tools.py`; CF8 does not start before PL5 | CF6, CF8 | CF6, CF8 | Each task's "Blocked by" line; the table in the schedule plan |
| D332 names the function's real caller, and every caller is searched for first | CF11 | CF11 | CF11's acceptance: the reviewer reruns the search and matches it to the sentence |
| L-F4-022 and -033 stay open and are in no task | Rows this plan leaves | none (left, with the reason in `log.md`) | The reviewer checks no task here owns `constants.py`, `frida_tools.py` or `trace_hits.py` |

## Premise map

Reread by task J1 at `ebc354cd59348991418285a3f3bb5f865c398cf6`. Of the files these rows cite, only `tools/ch_mcp/game_tools.py` changed between `f53a5154` and that tip. Rows P7 and P19 cite it; J1 opened their lines at that tip, in the plan's own worktree, and fixed the numbers. Rows P32 to P36, U2 and U3 are J1's. The other rows stand as their writer left them; several cite the earlier plan worktree by absolute path, and P30 and P31 describe the schedule plan as a draft, which it was when they were written.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The user's pass rule is the final score plus the same checksum, speed, no-fail and modifiers; counts, chord steps and Star Power lines decide nothing. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-10-03-fix-decisions.md:2052` | checked 2026-11-26; read D354 item 6 in the decision log. It is a decision-log line, not a filed ruling. |
| P2: `sp_compare`'s event lines stop being PASS or FAIL, its 100 and 150 ms go, searches are bounded by chords, and 50 stays. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-10-03-fix-decisions.md:2050` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\log.md:93-98` | checked 2026-11-26 |
| P3: Message wording goes through as recommended; only screen and run-outcome rows reach a question. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\log.md:65-73` | checked 2026-11-26 |
| P4: O9 is read from the carried `paid_by`; O14's 30 stays with SP-11; O21 is wording; L-F4-009 and -010 join this plan. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\log.md:100-113` | checked 2026-11-26 |
| P5: `compare_scorestats.compare` returns true only when eight checks pass, and `main` builds settings from three of four values and does not catch the player-index error. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\compare_scorestats.py:120-206` | checked 2026-11-26 |
| P6: `compare_scorestats` recounts gems, phrase ends and dynamics from chord rows and sums notes, accent and ghost itself. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\compare_scorestats.py:67-81` | checked 2026-11-26 |
| P7: `ch_compare` refuses some-but-not-all settings, prints `compare failed:` with no verdict, and adds pass or fail only on success. | code | `tools/ch_mcp/game_tools.py:1145-1172` | checked 2026-11-26 at ebc354cd, in the plan's own worktree; the refusal's text reads "give all four of the run's settings, or none" |
| P8: `ch_sp_compare` refuses without a resolution and has four failure sites in two wordings. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\sp_tools.py:334-369` | checked 2026-11-26 |
| P9: `ready_lines` prints `act.index` with no verdict. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\sp_tools.py:530-553` | checked 2026-11-26; that the index is 0-based is P29 |
| P10: `sp_compare` counts PASS and FAIL lines, prints the Summary line and exits 1 on any FAIL. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:243-260` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:761-823` | checked 2026-11-26 |
| P11: `EVENT_WINDOW_MS` is used in the rise search, the early-rise hint, the doubling window, the flag-clear test and the halving window; `LANDING_WINDOW_MS` in `_landed_chord` and its text. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:79-86` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:374-568` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:627-638` | checked 2026-11-26 |
| P12: `_landed_chord` is already "the latest chord whose first press is at or before the flip", plus the 150 ms cut-off. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:491-503` | checked 2026-11-26 |
| P13: `_check_phrase_rises` indexes `reach` by chord index with no check. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:384-389` | checked 2026-11-26 |
| P14: The end-chord line takes Hydra's chord from `in_sp` and a tick range; the multiplier line accepts the chord and both neighbours. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:571-596` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:647-715` | checked 2026-11-26 |
| P15: `sp_compare` slices the verdict word off `stop_check`'s line, so the two tools change together. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\sp_compare.py:775-776` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\score_compare.py:194-204` | checked 2026-11-26 |
| P16: `score_compare` takes a chord's points from `cum.total` and returns a pass from the stop, the steps and the unplayed chords. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\score_compare.py:134-138` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\score_compare.py:225-297` | checked 2026-11-26 |
| P17: The score JSON already writes `cum_onscreen_total`, `chartmode` and `speed_percent`, and does not write `multiplier_shown`, `paid_by`, a base score, counts, a resolution or a meter record. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay.cpp:458-518` | checked 2026-11-26 |
| P18: The engine keeps `multiplier_shown`, `cum_onscreen_total` and `paid_by` on each replay chord. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\replay.h:198-219` | checked 2026-11-26 |
| P19: The probe says `early` at a lead of 0 and reads "pressed" from `clock_ms_at_press`; the anchor line says `late` at an aim of 0. | code | `tools/ch_probe/experiments/edge_probe.py:175-202` and `tools/ch_mcp/game_tools.py:309-324` | checked 2026-11-26 at ebc354cd, in the plan's own worktree |
| P20: A press row carries `judged_ms`. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\score_compare.py:63-98` | checked 2026-11-26 |
| P21: The marker label types 100 and the constant is `MARKER_GAP_MS = 100`. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\experiments\watch_window.py:171-175` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_probe\probe_songs.py:74-77` | checked 2026-11-26 |
| P22: The server wrappers carry `resolution` and say "one PASS or FAIL line per check" and "then pass or fail". | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\server.py:249-258` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\ch_mcp\server.py:573-594` | checked 2026-11-26 |
| P23: The MCP page describes `ch_sp_compare`'s resolution and FAIL lines, and `ch_compare`'s settings. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\clone-hero-mcp.md:60` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\clone-hero-mcp.md:78` | checked 2026-11-26 |
| P24: Each F4 row's exit is as this plan lists it. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\exits.md:165-202` | checked 2026-11-26 |
| P25: The F4 owner map's rows and stops are as copied above. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\owner-map-F4.md:1-93` | checked 2026-11-26; read the map whole. Of the engine owners it names, this planner opened only the ones in P17, P18, P27, P28 and P29; the rest belong to rows this plan leaves or to the schedule plan's carry-out. |
| P26: F1 O12, F3 O1, F3 O3 and F5 O25 say what the Owner map table above says. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\owner-map-F1.md:24` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\owner-map-F3.md:11-29` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\audit\2026-11-26-run-tool-audit\owner-map-F5.md:36` | checked 2026-11-26 |
| P30: The schedule plan's draft says its task R1 writes `multiplier_shown` and `paid_by` per chord and `base_score`, `resolution` and `counts` at the top of the score JSON, and writes `bank_rise_ticks` per activation into the path dump only. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\superpowers\plans\2026-11-26-run-tool-schedule-fixes.md:64-82` | checked 2026-11-26; read as an uncommitted draft, which may change before its review |
| P31: The schedule plan's draft has no task for activation numbering and hands the `sp_tools.py` and `sp_compare.py` numbering lines to this plan. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan\docs\superpowers\plans\2026-11-26-run-tool-schedule-fixes.md:159-173` | checked 2026-11-26; its task headings were found by a search, and only these lines were opened |
| U1: The built `hydra_replay score` writes the keys P30 lists, under those names. | unchecked | Nothing built writes them yet: the writer today is `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay.cpp:458-518`, and P30 is only a plan's text. | CF0 |
| P27: The engine's meter record lists the tick each bar arrived at, per activation and for the trailing bars, and a phrase hit at the cap is not in it. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:681-686` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:920-924` | checked 2026-11-26 |
| P28: The engine owns the chart's note count, phrase count, per-dynamic counts and base score, each claimed in its own comment. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\song.h:235-244` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\core\model.h:971-975` and `C:\Users\Patrick\Downloads\Hydra\hydra-test\src\app\dynamics_breakdown.h:1-5` | checked 2026-11-26 |
| P29: The schedule file's activation `index` is the 0-based place in path order. | code | `C:\Users\Patrick\Downloads\Hydra\hydra-test\tools\replay_schedule.cpp:476-490` | checked 2026-11-26 |
| P32: The flag-clear line's text is "flag clears at Hydra's end", and it compares the game's time with Hydra's `deact_ms` inside `EVENT_WINDOW_MS`. | code | `tools/ch_probe/experiments/sp_compare.py:549-556` | checked 2026-11-26 at ebc354cd |
| P33: D332 says `pressed_input_hit` "stays for `watch_window.py`, which counts score rises with it". | code | `docs/audit/2026-10-03-fix-decisions.md:1898` | checked 2026-11-26 at ebc354cd |
| P34: `sp_compare._points_landed_row` calls `pressed_input_hit`. | code | `tools/ch_probe/experiments/sp_compare.py:652-661` | checked 2026-11-26 at ebc354cd |
| U2: `watch_window.py` no longer calls `pressed_input_hit`, and `_points_landed_row` is its one live caller. | unchecked | reported by `docs/audit/2026-11-26-run-tool-audit/ledger-F4.md` (row L-F4-023); J1's own search of the two tool folders is a search, not a read of every file | CF11 (its first step searches for every caller) |
| P35: The user ruled "there should never be two different answers for where star power ends. ever." | ruling | `docs/agents/rulings/code-and-engine.md` (line 12, under Confirmed) | checked 2026-11-26 |
| U3: The player plan's PL5 leaves one function in `play_chart.py` that `sp_tools.py` can import and call. | unchecked | it is only a plan's text so far, `docs/superpowers/plans/2026-11-26-run-tool-player-fixes.md` | CF8 (blocked by PL5; its first step reads the function's name in the merged code) |
| P36: The ledger shows no input where the window probe's typed cap and floor, or the 85 ms count, differ from the engine's values; the probe's 0.01 ms tolerance covers the gap, and the count line gives no verdict. | code | `docs/audit/2026-11-26-run-tool-audit/ledger-F4.md:276-287`, `docs/audit/2026-11-26-run-tool-audit/ledger-F4.md:419-430` | checked 2026-11-26; these are the ledger's rows, read as the audit's record, not a reread of the three tool files |