# F4-main: whether a run matched Hydra (ref main, f70b623ac)

Task RTA-F4-main, agent aed8b3c5f468a74cd, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. All claims are "by reading" unless a line says otherwise. The tools files in the working tree equal f70b623ac (`git diff f70b623ac --stat -- tools/ch_mcp` was empty), so line numbers are the same on both.

Read: `tools/ch_mcp/compare_scorestats.py` (all), `tools/ch_mcp/game_tools.py` `ch_compare` (1096-1123), `tools/ch_mcp/sp_tools.py` `ch_sp_compare` (316-369) and `ready_lines` (524-553), `tools/ch_probe/experiments/sp_compare.py` (all), `tools/ch_probe/experiments/score_compare.py` (all), the Task S text of the removed overlay-spike plan (`git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md`, lines 138-249), D319 in `docs/audit/2026-10-03-fix-decisions.md` lines 1837-1841, and the engine side: `src/core/replay.h`, `src/core/replay.cpp` 120-192, `src/core/backend_value.h`, `src/core/song.cpp` 81-95, `src/core/timing.cpp` 29, `tools/replay.cpp` 457-490 (the score JSON writer).

Not read: `play_chart.stop` values beyond `STOP_DONE`, the `hydra_replay schedule` writer, the three test files named in the grep.

## The user's words that apply

D319 Q6 (fix-decisions.md:1839), chosen "Source facts (Recommended)", side (a): "a chord passes when the game's score step equals Hydra's points for it, and a run passes only when every chord passes and the game's `notes_hit`, `sp_phrases_earned` and score equal Hydra's, with the 98 % floor and the hit-by-any-rise gone, the ghost and accent forgiveness kept only on the keys route, and a stop before the song's end a failure".

D319 Q7 (fix-decisions.md:1840), chosen "Judge vs Hydra (Recommended)", side (a): "the end check fails when the last chord the game pays inside Star Power is not Hydra's deactivation chord, the flag check compares with Hydra's end, "0 of 0" fails, `sp_max` is checked against the game's value, and `total_notes` against the gem count only".

Neither names a millisecond tolerance, a window, or a "one chord of lag" allowance. Q7's side (b) ("print the end difference as a FAIL line past a fixed number of ms") was the side not chosen; the flag check below still uses a fixed 100 ms. I do not read the ruling as settling or forbidding that number.

Every tolerance below (100, 150, one chord of lag) comes from "Task S" of the removed overlay-spike plan (plan lines 146, 148, 249). I searched `docs/audit/2026-10-03-fix-decisions.md`, `docs/agents/rulings/` and `docs/sessions/*.md` for `EVENT_WINDOW_MS`, `LANDING_WINDOW_MS` and "within 100 ms" and found no line where the user approved these numbers. The adding commit is 90aad8088 ("ch_probe: compare the game's live Star Power fields with Hydra's path"). "No record found that you approved these numbers" is the most this scout can say.

The 3 ms backend leeway (`rules.backend_leeway_ms`) is not read by any of these files. It enters only through the engine's `in_sp` (candidate F4-main-03).

## Candidate F4-main-01: Hydra's counts are re-counted from the score JSON (ref main)

Kind: K1 (a value the engine answers is worked out again from rows). Marked "carry out" for the counts, "found" for the words.

Homes:
- `tools/ch_mcp/compare_scorestats.py:67-81` (`hydra_counts`): gem count = `sum(len(c["notes"]) for c in chords)`; SP phrase count = `sum(1 for c in chords if c["is_sp_phrase_end"])`; accent and ghost counts = `Counter` over each note's `dynamic` string; activations = `len(score["activations"])`.
- Engine: `Song::note_count()` (src/core/song.h, "How many notes the chart has ... every chord's Chord::count(), added up. The one answer to the chart's note total."), `Song::sp_phrase_count()` (src/core/song.cpp:83, counts `ts.flag_sp`). The score JSON row `is_sp_phrase_end` is `ts.flag_sp` (src/core/replay.cpp:124), so today the two agree.
- The score JSON (`tools/replay.cpp:457-490`) writes `chords`, `activations`, `final`, `sections`, `warnings`, `chartmode`, `speed_percent`. It writes neither `note_count` nor `sp_phrase_count`.

The question the file answers: "how many gems does Hydra's chart have, how many phrase ends, how many ghost and accent gems". The engine answers the first two directly and does not hand them out in the JSON, so the tool counts rows. Accent and ghost counts: no engine function found that counts them; I searched src/core for `note_count`, `gem_count`, `count_gems`, `total_notes`, `phrase_count`. The dynamic words are copied (comment at compare_scorestats.py:41-44 says `dynamic_str` in src/core/model.cpp owns them).

Table (all by reading):

| input | compare_scorestats answer | engine answer |
|---|---|---|
| chord with 0 notes | adds 0 | `Chord::count()` adds 0, same |
| two phrase ends on one chord | counted once (one chord row) | `sp_phrase_count` also counts `flag_sp` per timestamp, once; same |
| a phrase whose end has no chord | not counted | `flag_sp` is on a timestamp, so same |
| chart with no accent/ghost | `Counter` gives 0, run's 0 must equal 0 | n/a |
| score JSON for a different difficulty or speed than the run | no check; counts come from the JSON as is | JSON carries `chartmode` and `speed_percent`; compare_scorestats never reads either |

Split line F4-main-01-a (found by reading): the run's settings check (`_check_settings`, compare_scorestats.py:99-117) compares the game's `playback_speed` to the run's request, never to the JSON's `speed_percent`, and never reads the JSON's `chartmode`. So "was Hydra's score worked out for the speed and difficulty the game played" has no answer in the tool. A mismatch would show only as a different score or count.

## Candidate F4-main-02: score and counts are judged by exact equality (ref main)

Kind: K3 candidate (a pass line over engine rows). Marked "found"; this is what D319 Q6 chose.

Homes: `compare_scorestats.py:135-171` and 185-186: `total_notes == gems`, `notes_hit == gems`, `sp_phrases_total == phrase ends`, `sp_phrases_earned == phrase ends`, `score == final.total`, accent and ghost counts equal, `sp_activations == len(activations)`. Header comment (lines 7-27) names each line's source. `base_score` is "reported only" (181-184) and is not in the return value.

Q6 says "notes_hit, sp_phrases_earned and score equal Hydra's" and Q7 says "`total_notes` against the gem count only"; those lines match the ruling's words. The extra lines (accent and ghost counts, `sp_phrases_total`, `sp_activations`) are not named in D319 Q6 or Q7. I found no record naming them (searched fix-decisions.md for `sp_activations`, `accent_notes_hit`: not searched exhaustively; "not reached" for the cards).

| input | answer |
|---|---|
| `players` list empty or index out of range | `ValueError` (line 127-129). `game_tools.ch_compare` catches it and prints "compare failed: ..." with no final "pass" or "fail" line (game_tools.py:1119-1121). `compare_scorestats.main` does not catch it, so the command line prints a traceback. |
| missing key in stats file | `KeyError`; the same "compare failed" line, no verdict |
| `run` None (no settings) | one FAIL line, return False (104-107) |
| `modifiers` same names, different order | `tuple(p["modifiers"]) == tuple(run.modifiers)` (line 111) is order-sensitive, so two orders fail |
| `checksum` same digits, different letter case | `str == str`, fails |
| `score` off by 1 | FAIL |

Split F4-main-02-a: `final.total` (compare_scorestats.py:76) against the engine's `cum_onscreen_total`, which the JSON also writes per chord ("the running total as the game's counter shows it: a solo's bonus is withheld until the last chord of that solo run", replay.h). The tool uses the whole-chart total; both are engine values and agree at the song's end; I did not find a case where they differ at the end.

## Candidate F4-main-03: "Hydra's deactivation chord" is worked out again in sp_compare (ref main)

Kind: K1. Marked "carry out" (the engine keeps the answer in `paid_by` and does not put it in the score JSON).

Homes:
- `sp_compare.py:571-596` (`_check_end_chord`): `hydra = [c for c in chords if c["in_sp"] and want["act_tick"] <= c["tick"] <= want["deact_tick"]]`, then the last one is "Hydra's deactivation chord". Its docstring: "Hydra's is the last chord its score JSON marks `in_sp` from act_tick to deact_tick" (D319 item 2).
- Engine: `ReplayChord::paid_by` (replay.h, "Every window whose core::paid_by_sp is true for this chord ... the same loop that sets in_sp fills it"), filled at replay.cpp:178-182 with that window's `act_tick`, `deact_tick` and the chord's `offset_ms`. `core::paid_by_sp` (backend_value.h:60-67, "Did Star Power pay this row anything on this path? The one yes/no for 'inside SP'"). `Activation::deact_tick()` (model.h:707, "the last step's end"). `core::after_sp_end(tick, deact_tick)` is the engine's "is this chord after the end" test.
- The score JSON writes `in_sp` and per-activation `act_tick`, `deact_tick`, `deact_ms` (tools/replay.cpp:462-465, 491), and does not write `paid_by`.

The question: "which chord is the last one Star Power pays in this activation". The tool answers it from the tick range plus the `in_sp` flag, which is true if any window paid the chord.

Table:

| input | tool answer | engine answer |
|---|---|---|
| chord exactly at `deact_tick`, paid | included (`<=`) | `after_sp_end` false at the node; paid; same |
| chord after `deact_tick` that `paid_by_sp` counts as a backend row (offset 0 or inside the leeway) | excluded by `c["tick"] <= deact_tick`; "Hydra's deactivation chord" stays the earlier chord | `in_sp` true and `paid_by` names this window |
| chord inside the tick range paid only by another, overlapping window | included, since `in_sp` is true | `paid_by` names the other window, not this one |
| no chord in range with `in_sp` | FAIL "Hydra pays no chord inside Star Power" (line 581) | n/a |
| squeezed-out chord with 0 SP points | `in_sp` false, so skipped | same (replay.h comment) |

Split F4-main-03-a (by reading): a chord after the deactivation node that the engine pays as a counted backend row. The tool's end chord and the engine's last paid chord answer "last chord inside" differently. This is not a second Star Power end: the question the tool answers is which chord is last paid. The engine has the end as one point (deact node); the 3 ms leeway only decides whether such a row is counted (`counted_without_squeeze`, backend_value.h). Whether the tool's `<= deact_tick` cut is intended is not stated in its comment (the comment says "from act_tick to deact_tick" only).

Split F4-main-03-b (by reading): the overlap row. The engine's `paid_by` carries which window paid; the tool takes any `in_sp`.

## Candidate F4-main-04: the game's end chord is taken from planned or judged press times, not from the engine (ref main)

Kind: K3 (judging rule in the tool). Marked "found" for the game side (the game's own value, nothing in the engine to ask).

Homes: `sp_compare.py:589-596`: `end_ms = s_to_ms(rows[drop_row-1]["sp_end_s"])`; `paid = [c for c in chords if reach[c["index"]].earliest_ms <= end_ms]`; the game's chord is `paid[-1]`. `reach` is `run_reach` (125-150): judged times (`judged_ms`, a press-log column) for chords that have them, planned times (`press_reach` over `play_chart.press_plan`) for the rest, mixed per chord, and the report's line 2 says which.

The question: "which chord did the game pay last inside the Star Power". The game side has no engine answer (it reads the game). The pass is `game["index"] == deact["index"]`: exact chord, no ms tolerance. The line prints the difference `end_ms - deact['ms']` for information only.

Edge rows: a chord with two presses (split chord) uses its earliest press. A chord whose press the game judged before its plan is placed by the plan if no `judged_ms` row exists (`judged_ms` empty on keys-route logs, comment at line 142-143). With no press log at all, the header says "a press the game judged a little before its plan can read as missed" (line 120-122).

## Candidate F4-main-05: fixed time windows 100 ms and 150 ms (ref main)

Kind: K4 (a number with no recorded approval). Marked "found"; the only source is the removed plan.

Homes and what each answers, in the code's own words:
- `sp_compare.py:79-82` `EVENT_WINDOW_MS = 100.0`: "How far from an event a matching change in the watcher log may sit: a phrase end's rise, the multiplier doubling after an activation, the flag clearing at the end time. The plan's Task S names this window."
- `sp_compare.py:84-86` `LANDING_WINDOW_MS = 150.0`: "How far back from an activation's first flagged row the chord it landed on may sit."

Where each is used:
- 389: phrase-rise search ends at `max(chord ms, last press) + 100`.
- 513: the window after a flip in which the multiplier must double and the end time be set.
- 554: `abs(drop_ms - hydra_end_ms) <= EVENT_WINDOW_MS`: the flag must clear within 100 ms of Hydra's `deact_ms` (the flag check D319 Q7 names; the ruling names "compares with Hydra's end" and no number).
- 560: the multiplier must halve within 100 ms of the game's own end time.
- 440 (`_early_rise_hint`): hint text only.
- 501: `flip_ms - chord_ms[i] > LANDING_WINDOW_MS` means "not on the path's chord". This is the question "which chord did this activation land on".

Table for 554 (the flag against Hydra's end), edges:

| game flag cleared at (vs Hydra `deact_ms`) | answer |
|---|---|
| exactly 100.0 ms off | PASS (`<=`) |
| 100.1 ms off | FAIL |
| flag never clears | FAIL (540) |
| no path activation | FAIL (551) |

Split F4-main-05-a: one value (100 ms) is used for five different questions (phrase rise, doubling, end-time-ahead window, flag clear versus Hydra, halving). I did not find a per-question reason for 100 in the plan text; Task S states 100 for each in turn (plan lines 146 and 148). In the engine the end of Star Power is the deactivation node, one point (`Activation::deact_tick`); the flag-clear check compares the game's flag to it with a 100 ms tolerance, and the same file's `_check_end_chord` compares by chord with no tolerance. These answer different questions (when the flag dropped, which chord was last paid) and I do not call them two ends.

## Candidate F4-main-06: "one chord of lag allowed" and the neighbour set in the multiplier check (ref main)

Kind: K3/K4. Marked "found" (no engine owner for the game side; the engine side is `multiplier_shown`, see below).

Homes: `sp_compare.py:664-727` (`_check_multipliers`) and 647-649 (`_expected_multipliers`).
- The game's multiplier is read from the watcher row at the next chord's ms (or, for the last chord, the row `_points_landed_row` finds, else the last row before the final row).
- `accepted` is the union of `_expected_multipliers` over chords i-1, i, i+1 (697-700). So a game value that matches the neighbouring chord's expected value passes. Docstring: "One chord of lag either way is allowed, because a 4 ms poll can land on either side of a credit." Plan Task S line 249 has the same allowance.
- `_expected_multipliers` = `{multiplier * factor, multiplier_after * factor}` with `factor = kStarPowerMultiplier` (read by regex from src/core/timing.h at line 159-175) when `in_sp`, else 1.
- Engine: `shown_multiplier(combo_multiplier, in_sp)` (src/core/timing.cpp:29, `in_sp ? combo_multiplier * kStarPowerMultiplier : combo_multiplier`), stored per chord as `ReplayChord::multiplier_shown` (replay.cpp:189, "multiplier_after, doubled when in_sp ... It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends"). The score JSON writer (tools/replay.cpp:481-495) does not write `multiplier_shown`. So the tool multiplies by the constant itself.

Table:

| input | answer |
|---|---|
| game value equals this chord's `multiplier` times factor | match |
| equals this chord's `multiplier_after` times factor | match |
| equals the previous or next chord's | match (one chord of lag) |
| no chord compared (`compared == 0`) | FAIL (line 714, `compared > 0`) |
| 1 chord compared out of 500, 0 failures | PASS "1 of 1 chords match" |
| one or more mismatches | FAIL with only the first mismatch printed |
| game activations part from the path's | chords from that point on are not compared, and the line says so (719-727) |

Split F4-main-06-a (by reading): the in-SP factor. The engine says a chord's shown multiplier is `shown_multiplier(multiplier_after, in_sp)`; the tool accepts `multiplier * factor` as well as `multiplier_after * factor`, and the neighbours' values. So the tool's accepted set is wider than the engine's one shown value.

## Candidate F4-main-07: phrase-rise check works out a meter edge the engine keeps elsewhere (ref main)

Kind: K1 (the tool re-derives meter state). Marked "carry out": the engine keeps the SP meter on the path record.

Homes:
- `sp_compare.py:374-430` (`_check_phrase_rises`) and 449-472 (`_full_meter_note`): a phrase end with no rise in the window is a FAIL, except when the last row at or before the first press already shows `amount >= max`, and that full state began at the watch's first row or at a rise an earlier phrase end took. That case prints a Note, not PASS or FAIL. The note's words: "Not a PASS or FAIL: the score JSON has no per-chord meter, so this report cannot say whether Hydra's path also expects no gain here".
- Engine: replay.h:322-328, "Not offered: a simulated SP meter and skip count ... Read both off the record instead (Activation::sp_meter / ::skips), which is what `hydra_replay dump` does."

The question: "was the meter already full when this phrase was completed, so no rise should show". The engine keeps a meter on the path record (`Activation::sp_meter`); the score JSON does not carry it; the tool derives "full" from the game's own rows. Related: `ready_lines` (sp_tools.py:530-553) prints Hydra's `sp_ready_ms` from the schedule beside the game's first-ready row, with no PASS or FAIL.

Table:

| input | answer |
|---|---|
| phrase end, rise inside the window, not yet used | PASS with size |
| phrase end, no rise, meter full since an earlier phrase's rise | Note only, no verdict |
| phrase end, no rise, meter full from the watch's first row | Note only |
| phrase end, no rise, meter full from a rise no phrase end took | FAIL "missing" |
| phrase end with 0 rise rows at all | FAIL |
| `rows` empty | FAIL "the CSV has none" (778) and the rest is skipped |

Split F4-main-07-a: the same rise cannot pay two phrase ends (`used_steps`), but two phrase-end chords a few ms apart could take each other's rise in the order the loop walks the chords. The code comment at 91-93 names this risk for the reach, not for `used_steps`.

## Candidate F4-main-08: activations are paired by order, not by identity (ref main)

Kind: K3. Marked "found".

Homes: `sp_compare.py:599-644` (`_check_activations`). The k-th game activation is compared with the k-th path activation (`path[k]`, `game[k]`). `parted_ms` records the first point they part. If the game's first activation is one the path does not have, every later pair is shifted by one, and each later pair FAILs at the landing check with its own message ("not on the path's chord"). The report's `_slip_note` (730-744) tells the reader to count them as one cause.

Table:

| input | answer |
|---|---|
| game made fewer activations than the path | FAIL "the game made no activation" for each missing one |
| game made more | each extra: `want` None, deact end line FAILs "no path activation to compare with" (551) and the landing check FAILs |
| activation already on at the first watch row | FAIL, its start was not seen (515-518) |
| flag never clears | FAIL (538-543) and the end chord FAIL (585-588) |
| `sp_end_s` changes while active | Note only (546-548) |

## Candidate F4-main-09: the per-chord score step check reaches no tool a user calls (ref main)

Kind: K2 (a check written and not wired). Marked "found".

Homes: `score_compare.py:157-191` (`compare_scores`) and 225-276 (`report`): a chord passes when `step == points`; `ghost_accent` forgiveness only when `route == ROUTE_KEYS`; `FAIL` otherwise; "chords with no press-log row" FAIL; "Final" line prints the game's score beside `final.total` but does not compare them. D319 Q6 (a) chose this check.

Callers: `grep -rn score_compare tools` finds `score_compare.report` called only from `score_compare.main` (command line). `sp_compare.py:77` imports only `load_press_log` and `stop_check`. `game_tools.ch_compare` (1096-1123) and `sp_tools.ch_sp_compare` (316-369) do not call `compare_scores` or `report`. So a run judged through the MCP tools gets the run-end check (`stop_check`) and the SP checks but not the per-chord score step check. I searched `tools/ch_mcp/*.py` and `tools/ch_probe/experiments/*.py` for `score_compare.`, `compare_scores` and `report(`; tests also import it, and I did not trace those.

The Q6 text "a run passes only when every chord passes and the game's notes_hit, sp_phrases_earned and score equal Hydra's" has two halves. The half about the per-chord step lives in `score_compare.report`; the half about `notes_hit`, `sp_phrases_earned` and the score lives in `compare_scorestats.compare`. No single call gives one pass for both.

Table for `compare_scores`:

| input | answer |
|---|---|
| chord with several presses (split chord) | step = last row's `score_after` minus first row's `score_before` |
| press index not in the score JSON | `ValueError` |
| first chord (`i == 0`) | points = `cum.total` (no previous) |
| route neither keys nor kit | `ValueError` |
| keys route, ghost or accent chord, step differs | status `ghost_accent`, not a FAIL |
| empty press log | FAIL "the press log has no rows" and the function returns False before compare |
| stop reason `None` | FAIL "the run's stop reason was not given" |

## Candidate F4-main-10: sp_max against the game's full meter is a game constant copied into the tool (ref main)

Kind: K1 for the number. Marked "none" (no engine answer: it is a game fact, not a Hydra rule).

Homes: `sp_compare.py:177-180` `GAME_FULL_METER_PER_RESOLUTION = 30`, "SP-11 in docs/clone-hero/05-star-power.md"; `game_full_meter(resolution)` 234-236; `_check_sp_max` 475-488 requires every row's `sp_max` to equal `30 * resolution` and the set of distinct values to be exactly one value. I searched src/core for `kSpBarTicks`, `full_meter`, `sp_bar`, `2 * resolution`, `30 * res`; I found only `kMeasuresPerSpBar` and `sp_bars_to_measures` (timing.h:280), which count the meter in bars and measures, not in the game's ticks. So the tool's number has no Hydra owner; it is stated as the game's value, per D319 Q7 "`sp_max` is checked against the game's value".

The resolution comes from the caller (`ch_sp_compare` refuses without it, sp_tools.py:334-336), because "no file here holds" it. The score JSON has no `resolution` key (tools/replay.cpp:481-490 lists the keys). Edge: `resolution` given wrongly makes the check fail or pass on a wrong number; nothing cross-checks it with the chart.

## Candidate F4-main-11: the run-end check takes the player's own stop word (ref main)

Kind: K3. Marked "found".

Homes: `score_compare.py:194-204` `stop_check`: only `STOP_DONE` passes; `None` fails; any other stop fails with the message. `sp_tools.py:338-342` takes the stop from `game.play_snapshot()`, so it is the player's own claim (`RunResult.stop`); with no play session (`play is None`) `stop` is None and the line FAILs "the run's stop reason was not given". Q6 says "a stop before the song's end a failure"; D329 (fix-decisions.md:1886) records the run-end line as kept. The line judges what the player says, not the game's own end; whether the game itself reached the end is answered by `compare_scorestats` (`notes_hit == gems`) and not by this line.

| input | answer |
|---|---|
| `play` None | FAIL (stop not given) |
| play still running | `ch_sp_compare` refuses, no report (339-340) |
| `stop == STOP_DONE` | PASS |
| any other | FAIL with the message |

## Scout lines

- C22: found, as F4-main-05. `EVENT_WINDOW_MS = 100` and `LANDING_WINDOW_MS = 150` cite Task S of the removed plan. I opened Task S (plan lines 146, 148, 249 on `git show 6804353f:...`): it states 100 ms for the phrase rise, doubling, end-time and flag-clear checks, and 150 ms for the landing chord. I found no record of the user approving the numbers. Their use at five questions is in F4-main-05 and F4-main-06.
- C23: found, as F4-main-01 (counting over engine rows) and F4-main-02 (exact equality). Counting rows: `hydra_counts` in compare_scorestats.py:67-81. Exact equality: lines 135-171.

## Side notes

- `compare_scorestats.main` (compare_scorestats.py:189-206) does not catch the `ValueError` for a bad player index; `game_tools.ch_compare` does. `main`'s run settings are built only when `--checksum`, `--speed` and `--no-fail` are all given (line 202); `--modifier` alone does not count, and `ch_compare` requires all four arguments or none (game_tools.py:1108-1111), so the two entry points differ on "some but not all".
- `ch_compare` prints a final "pass" or "fail" line (game_tools.py:1122); on `OSError`, `ValueError`, `KeyError` or `TypeError` it prints "compare failed: ..." with no final verdict line (1119-1121). A reader scanning for "fail" sees only "compare failed".
- `sp_compare.sp_multiplier` reads `kStarPowerMultiplier` out of src/core/timing.h by regex (sp_compare.py:152-175), and the engine's `shown_multiplier` is the function that applies it. The header read raises if the line moves, so it is not a copy of the number; I note it as a second path to the same value.
- `sp_compare._points_landed_row` (652-661) uses `engine.pressed_input_hit(before, rows[k]["score"])` ("the score rose") for the song's last chord, after D332 recorded that the player no longer calls a press a hit on a score rise (fix-decisions.md:1898), which says "it stays for `watch_window.py`". The compare still reads it. Not a split by itself; I have not asked what `pressed_input_hit` answers beyond its name.
- `sp_compare._check_phrase_rises` (line 387) indexes `reach[chord["index"]]` directly: a phrase-end chord missing from the schedule raises `KeyError`, which `ch_sp_compare` catches into "compare failed: KeyError" (sp_tools.py:367).
- `sp_compare.compare` raises on `resolution is None` (758-760); `sp_compare.main` makes `--resolution` required.

## Homes not reached

- The "ready" lines of `ch_sp_compare` (sp_tools.py:530-553) are read; `ch_sp_between`, `ch_sp_phrases` and the other row questions in sp_tools.py (371-570) and `machine_report.gap_summary` use were not read for a verdict rule.
- `tools/ch_probe/experiments/edge_probe.py`, `watch_window.py` and `tools/ch_probe/engine.py` `pressed_input_hit`: named in the grep, not read.
- `tools/ch_mcp/tests/test_game_tools.py`, `test_sp_tools.py`, `tools/ch_probe/tests/test_score_compare.py`, `test_sp_compare.py`: not read.
- The session cards in `docs/sessions/` were grepped for the two window names only, not read for the other tolerances.
- `hydra_replay schedule` JSON writer (`tools/replay_schedule.cpp`) for `sp_ready_ms`: only the header line 277 was seen.
