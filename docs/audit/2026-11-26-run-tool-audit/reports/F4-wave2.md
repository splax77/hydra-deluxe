# F4-wave2: whether a run matched Hydra, second wave (ref main, f70b623ac)

Task RTA-F4-wave2, agent add70d9d8e8ae509a, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. Every claim is "by reading" unless a line names a run. I ran nothing that builds. The only thing I executed was a two-line Python sum of the engine's window formula (named under F4-wave2-02).

Read, on f70b623ac (`git show`): `tools/ch_mcp/sp_tools.py` lines 371-570 and the constants it uses (lines 42-65); `tools/ch_probe/experiments/edge_probe.py` (all); `tools/ch_probe/experiments/watch_window.py` (all); `tools/ch_probe/engine.py` `pressed_input_hit` (46-50) and every caller; `tools/ch_probe/constants.py` 210-270; the F4-main report; `sp_compare.py` 274-352 and 646-662; `src/core/note_window.h` and `.cpp`; D319, D329 and D332 in the decision log; the session cards named below. I read the first-wave report `reports/F4-main.md`. There is no F4-branch report, so there was nothing on the branch side to read for this family.

Nothing I found changes a first-wave candidate. F4-main-01 to -11 stand as written. F4-wave2-03 adds a second-wave fact to F4-main side note 5 (the `pressed_input_hit` note).

## The user's words that apply

I searched `docs/sessions/*.md` for `EVENT_WINDOW`, `LANDING_WINDOW`, "100 ms", "150 ms", "one chord of lag" and "one chord". No card holds the user's words on 100 ms, 150 ms or "one chord of lag". The hits were unrelated: a 100 ms cancel in session 4df66a99, a 100 ms squeeze notation in c3924630, a 150 ms stray figure in 00f515c4 (about planned hits outside the plus or minus 85 ms window, not a tolerance), and the 25 ms/100 ms search time in b2623752. The overlay-spike session card (2026-10-28-f756d547, line 32) records a result, "activation end times matched Hydra's within about 3 ms", which is a measurement, not the user's choice of a tolerance. I also grepped the decision log for `sp_compare`, `EVENT_WINDOW`, `LANDING_WINDOW`, `edge_probe`, `watch_window`, `pressed_input_hit`, `ch_sp_between`, `game_ready`: the only records are D306 item 5 (+0x2E0 is not a hit time), D319, D329 and D332. None names a number. "No record found that you approved these numbers" is still the most I can say.

## Candidate F4-wave2-01: the "ready" and "between" lines print two answers and judge none (ref main)

Kind: K1 for the Hydra side (found), none for the game side. No split.

Homes and the question each answers, in the code's words:
- `sp_tools.py:46-55`, `HALF_COL` and `game_ready`: "The game's own half of the meter, the level its can-activate test reads (SP-16 ...). D323 item 1: whether the meter is ready comes from this field, and when it should be from Hydra's schedule." and "Whether a watch row's meter has reached the game's own half".
- `sp_tools.py:524-527`, `_first_ready`: "The first row with the flag clear whose amount has reached the game's half".
- `sp_tools.py:530-553`, `ready_lines`: "when Hydra has the meter ready (the schedule's sp_ready_ms), and the first row the game was ready".
- `sp_tools.py:371-402`, `ch_sp_between`: reports the activations whose flip is in a window, the highest amount, and `_first_ready`.
- Engine: `Activation::sp_ready_tick` (src/core/model.cpp:714) over `sp_ready_tick(bank_ticks)` (model.cpp:708), which reads `kSpActivationBars = 2` (src/core/timing.h:59). `tools/replay_schedule.cpp:397,441-442` writes it as `sp_ready_tick` and `sp_ready_ms`; `play_chart.py:383` reads `sp_ready_ms`; `ready_lines` prints it. So Hydra's value is carried out and not recomputed here.

The page for the game's side is SP-16, docs/clone-hero/05-star-power.md line 165-169: "the meter holds at least half the full bar (two quarters). Hydra's 2 bars out of 4 is the same ratio." The "found" for the game's half: the tool reads `sp_half_u64` from the game and tests `half <= amount`, which matches SP-16's "+0x1B8 is not above the meter". SP-16's evidence line says "No listing of the test was made."

Neither line gives a PASS or FAIL. No tolerance is held. This matches D323 item 1 as the code's own comment cites it (I did not open D323 itself; I only read what the comment says).

Table (by reading):

| input | answer |
|---|---|
| activation whose chord is not in the schedule | line says its chord is not in the schedule, so no game row was read (543-544) |
| `sp_ready_ms` is None | "no ready point in the schedule" |
| no row with flag clear and amount at or above half | "the game was not ready before its chord" |
| amount exactly equal to the half | ready (`half <= amount`) |
| flag set while amount is at or above half | not ready for this line (flag must be clear) |
| a row whose clock is exactly the previous activation's chord ms | in both lines: each line's window includes both ends (`since_ms <= clock <= until_ms`, line 546, and `since_ms = until_ms`, line 552). A first-ready row on that exact ms could be reported for two activations. By reading; it needs a row on the same float ms as the chord. |
| first activation | `since_ms` starts at 0.0 (line 537), so rows before the song's start count |
| `ch_sp_between` window with no rows | "no rows inside the window", returns before the ready line (390-392) |
| `ch_sp_between` start after end | no check; reports "no activation inside" and "no rows inside the window" |

Split lines: none found. Both homes in the pair (the game row and the schedule's `sp_ready_ms`) are printed side by side, so a reader compares them by eye. The question "was the meter ready when Hydra says it should be" has no answer in the tool.

## Candidate F4-wave2-02: the window probe holds the game's cap and floor as numbers, where the engine holds the formula (ref main)

Kind: K1 for the cap and floor values, and K3 for two tolerances that name themselves as nobody's choice.

Homes:
- `tools/ch_probe/constants.py:251-252`: `WINDOW_CAP_MS = 171.4313`, `WINDOW_FLOOR_MS = 96.2932`. Its comment (240-249): the formula's input runs from 75 to 170 ms and its output from 96.2932 to 171.4313 ms; "The formula with the DLL's constants gives 171.4313075 at 170 and 96.2931672 at 75".
- `constants.py:257-258`: `CAP_FROM_GAP_MS = 2 * EXPECT_NORMAL_BACK_MS` (170), `FLOOR_UP_TO_GAP_MS = 2 * s_to_ms(EXPECT_NORMAL_FRONT_S)` (75). `constants.py:227-232`: `EXPECT_NORMAL_BACK_S = 0.085`, `EXPECT_NORMAL_FRONT_S = 0.0375`.
- `watch_window.py:142-145` (`_verdict`): "'  matches the cap' when the run held one value at expect_ms"; `watch_window.py:211-237` (`window_verdict`): judges the run's stored windows against the cap and floor and says "*** Window EXCEEDED the measured cap ... NO CLAMP. ***" past the cap plus tolerance; `watch_window.py:177-196` (steps 1 and 2): which gap blocks are judged against the cap (gap at or above 170) and the floor (gap at or below 75).
- Engine: `kWindowFrontMs = 37.5`, `kWindowBackMs = 85.0` (src/core/note_window.h:34-35) with the comment "The game's normal-mode clamps on one half-gap: TM-18"; `kFormulaLinear`, `kFormulaSquare`, `kFormulaScale`, `kFormulaOffsetMs` (note_window.h:39-42); `whole_window_ms(x)` (note_window.cpp, "TM-21"); the header says the rule "is worked out here only". Page 03 TM-21 line 289 names `whole_window_ms` as Hydra's owner.

I summed the engine's formula by hand in a two-line Python run: with the engine's four constants, `whole_window_ms(170.0)` is 171.4313075014281 and `whole_window_ms(75.0)` is 96.29316724107123. So the tool's two numbers are the engine's formula at its two clamp ends, shortened to four decimals. They agree today to well inside the probe's own tolerance (0.01). The tool does not call the engine function or read the schedule's "constants" object (`note_window.h:29-30` says `hydra_replay schedule` writes its constants there); it holds typed numbers.

Both sides answer "how wide is a note's window when both gaps are at least 170 ms / at most 75 ms". One side is the game as read live, the other is Hydra's formula, and a probe's whole purpose is to compare them, so this is a copy and not a split.

Two tolerances, in the code's own words:
- `constants.py:234-236`, `CONST_MATCH_TOLERANCE_MS = 0.5`: "An engineering choice: no rule or ruling names it." Used by `watch_window.window_verdict` (line 220) to decide normal versus precision mode (back window off 85 by more than 0.5 ms) and by `process.check_normal_constants`.
- `constants.py:260-263`, `WINDOW_MATCH_TOLERANCE_MS = 0.01`: "The 0.01 is an engineering choice, wide enough for that gap; no rule or ruling names it." Used at `watch_window.py:144, 218, 225, 227, 234`.

Table for `window_verdict` (back_ms normal):

| input | answer |
|---|---|
| `windows` empty | `min()` and `max()` raise ValueError (lines 219); no verdict line. The run path at line 321 calls `window_report`, which returns early on `len(chg) <= 1`, so `window_verdict` is reached only from callers I did not trace. |
| max exactly cap + 0.01 | not "EXCEEDED" (`>` not `>=`), falls to "reached the measured cap" |
| max 0.0101 over the cap | "EXCEEDED ... NO CLAMP" |
| back window 85.5 ms (0.5 off) | normal (`>` not `>=`) |
| back window 85.51 ms | "precision mode, which has no measured cap yet" |
| a gap block exactly at 170 ms or 75 ms | judged (`>=` 170, `<=` 75), matching the game clamp's closed ends |
| gap block between 75 and 170 | printed with no verdict |

No split between two answers. The first-wave F4 family has no candidate on these; F2's TM-18 to TM-22 owner map concerns the engine side.

## Candidate F4-wave2-03: D332's "it stays for watch_window.py" names a caller that does not call it; one function, two meanings of "a rise" (ref main)

Kind: K6 (a record naming a caller the code does not have), with a K2 edge in the name.

Homes:
- `tools/ch_probe/engine.py:46-50`: `pressed_input_hit(score_before, score_after)` returns `score_after > score_before`. Docstring: "Whether the score rose ... A rise is no verdict on a press: score_compare judges a chord by its score step against Hydra's points (D319 item 1)."
- `tests/single_owner/rules/probe.json:271-296`: the rule's question is "Did the score rise between two reads?" and its owner is `pressed_input_hit`.
- D332 (docs/audit/2026-10-03-fix-decisions.md:1898): "`play_chords` no longer calls `engine.pressed_input_hit` (it stays for `watch_window.py`, which counts score rises with it)".
- Callers at f70b623ac (`git grep pressed_input_hit f70b623ac`): `sp_compare.py:73` (import) and `sp_compare.py:661` (`_points_landed_row`), and `tools/ch_probe/tests/test_engine.py:134-140`. `watch_window.py` does not import or call it. Its only score test is `cur.score != last.score` at line 303 (a change test for writing a sample), and it counts no rises. `git log -S"pressed_input_hit" -- tools/ch_probe/experiments/watch_window.py` finds two commits that touched the name (51b39ed69 "drop the +0x2E0 hit-time check TM-14 refutes", 53d17f93d "J3-8: probe songs and runners, one owner each"), neither of which is on a line present today.

So the one caller the decision record names has none, and the one caller that exists is `sp_compare._points_landed_row`, which uses it to answer "which watch row did the last chord's points land on", not "was this press a hit". The function's name says a hit; its docstring says a rise is no verdict on a press. The engine side of "when did the chord's points land" is the replay's per-chord score (`ReplayChord`, carried in the score JSON); the tool finds it again from the game's score column, which is the game side and has no engine owner. No split found in the values.

Table:

| input | answer |
|---|---|
| `score_after == score_before` | False |
| score falls (a drop) | False, so a drop is "no rise" and reads as "no hit" |
| first row of the run (`start == 0` in `_points_landed_row`) | returns None, no landing row (line 657-658) |
| score rises on a row that is not the chord's own (an earlier chord's late credit) | taken as this chord's landing (the first rise at or after the chord's ms) |

The last row is by reading only; I did not search a real log for it.

## Candidate F4-wave2-04: the probe's word for a zero lead is "early"; the anchor line's word for a zero aim is "late" (ref main)

Kind: K2 (two places answer one question differently on the zero edge). By reading, on the edge value only.

Homes:
- `edge_probe.py:177` (`probe_lines`) and `edge_probe.py:201-202` (`_lead_words`): `'early' if lead_ms >= 0 else 'late'`, with the module's header (line 23) "A positive lead presses early, a negative one late, as play_chart's leads do." A lead of exactly 0 is words "0 ms early" (`probe_lines`) and "0.00 ms early" (`_lead_words`).
- `tools/ch_mcp/game_tools.py:279-280` (`anchor_lines`): `'early' if aim < 0 else 'late'`, where `aim` is the schedule's `anchor_aim_ms` (negative for early). An aim of exactly 0 reads "0.0 ms late". `play_chart.py:202-206`: `lead_ms` is `-aim_ms`, so the same press has lead 0 and aim 0.
- Engine: `Press` (src/core/squeeze_rating.h) has two values, early and late; `squeeze_presses` (note_window.h:104-116) is "the one owner of which way each goes". It has no "on time" value, so for a value of exactly 0 the engine's word comes from whichever of the squeeze's two notes it is.

Table:

| lead / aim | edge_probe | anchor_lines |
|---|---|---|
| lead +5 / aim -5 | "5 ms early" | "5.0 ms early" |
| lead -5 / aim +5 | "5 ms late" | "5.0 ms late" |
| lead 0 / aim 0 | "0 ms early" | "0.0 ms late" |

The probe at exactly lead 0 is a natural input (a probe asks to press at the chord's own time). `anchor_lines` at aim 0 skips `needs_no_timing` squeezes, but a timed anchor whose aim comes out 0 is possible by reading; I did not look for one in a real schedule. Neither home asks the engine.

## Candidate F4-wave2-05: edge_probe holds one tolerance and refuses squeezes; it judges nothing (ref main)

Kind: K3 for the tolerance only. Nothing here is a pass line.

Homes:
- `edge_probe.py:38-41`, `_SAME_MS = 1e-6`: "How close press_plan's moved press must land to the asked time. The move is one subtraction, so anything past float rounding means another rule timed the chord." It is a rounding guard.
- `edge_probe.py:125-129`: a probe on a chord with a press timed from a Star Power end (`Press.timed_from_end`) is refused with "timed by another rule" (`_timed_by_another_rule`, 169-172). The question "which presses are timed from an SP end" is the schedule's `timed_from_end`, carried out of `hydra_replay schedule`; the probe asks it, and does not recompute it.
- `edge_probe.py:182-198` (`probe_row_lines`): prints the asked lead, the lead read off the row (`chart_ms - clock_ms_at_press`) and the game's score step. Its docstring: "The line gives no hit or miss verdict: score_compare judges a chord by its score step against Hydra's points (D319 item 1)."
- `_moved` (156-166) sets `band=None` and the window ends to None on probe presses, so no judge window is applied to them; its comment says "play_chords never drops it", which `play_chart.play_chords` (not read this round) owns.

No table beyond the above: the probe has no pass line, no band and no window of its own. "Whether a press may be judged" for a probe press is answered by removing the window, which is F2's home (`play_chart.play_chords`) and was not read here.

## Scout lines

- C22 (the 100 and 150 ms windows): the first-wave answer stands (F4-main-05). New this round: I searched `docs/sessions/*.md` for the two names and the numbers and found no card with the user's words on either number (see "The user's words that apply"). I also confirmed `game_ready`, `_first_ready` and `ready_lines` in `sp_tools.py` hold no tolerance of their own (F4-wave2-01).
- C23 (counting over engine rows, exact equality): the first-wave answer stands (F4-main-01 and -02). I did not re-read `compare_scorestats.py`.
- No other scout candidate id was given to me beyond these two; if the main session's dispatch lists others for F4, I did not receive them.

## Side notes

- `tools/ch_mcp/frida_tools.py:601-616` and `tools/ch_mcp/trace_hits.py:265-267` count hits "within EXPECT_NORMAL_BACK_MS" (85 ms) and print "(EXPECT_NORMAL_BACK_MS): N of M". It is a count line with no verdict. It is another Python copy of `kWindowBackMs`. I did not read either file past those lines.
- `sp_tools.py:57-62` `GAP_MS = 50`: comment says "question 7 of the run timing plan (docs/superpowers/plans/2026-11-07-ch-run-timing.md), answered by the user" and "the number LS-O2's hand count used". I did not open that plan, so I did not check the user's words. `machine_report.py:33,286-288` imports the same number for its own machine-gap count, so one threshold serves the Star Power watch's row gaps and the machine recorder's samples.
- `sp_tools.py:508-521` (`_gap_line`) says "song length not known: every row counted" when the song's end is unknown; the first-wave report did not read it.
- `watch_window.py:175` prints "Marker notes (100 ms gaps)" as a fixed string, not a computed value; it is the probe song's design and no code checks it.
- `watch_window.py:301` reads the game's `window_ms` through `EngineModel.snapshot()`; it takes `back_window()` and `front_window()` from the live game (lines 271-272) and prints them, and compares them only to the typed 85 ms in `window_verdict`. `process.check_normal_constants` (process.py:95-114) does the same with 0.5 ms tolerance.
- `docs/clone-hero/03-timing.md` TM-23 line 309, "Hydra: no owner in `src/`", is true for the game's stored fields, but the whole-window values it describes are `whole_window_ms`'s outputs (TM-21 line 289 names it); I did not check whether the reader is meant to see both lines together.

## Homes not reached

- `sp_tools.py` 316-370 was read in the first wave and not re-read; lines 1-370 are not part of F4-wave2's list, apart from the constants at 42-65.
- Callers of `window_verdict` outside `watch_window.py`: not traced.
- `play_chart.play_chords`, for the drop rule that edge_probe leans on: F2's home, not read.
- D323 itself (the comment at `sp_tools.py:47` cites it): not opened.
- `docs/superpowers/plans/2026-11-07-ch-run-timing.md` question 7 (GAP_MS): not opened.
- The tests for `edge_probe`, `watch_window`, `sp_tools`: not read.
