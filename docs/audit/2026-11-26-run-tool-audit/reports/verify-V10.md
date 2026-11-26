# Verification V10 (task RTA-V10, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6)

Batch: F4-main-11; F4-wave2-01 to -05; F5-main-01, -02; the side notes of F4-wave2 (6) and F5-main (7). Ref: main f70b623ac, read with `git show f70b623ac:<path>` and `git grep f70b623ac`. Every claim below is "by reading" unless a line says "proven by". I ran nothing that builds. The only thing I executed was a few lines of Python arithmetic (the engine's window formula, and float products of the typed constants). Scope from the user: launch tools and red or kick pads carrying a cymbal flag (the lefty flip case) are out of scope; one side note touches that case and is marked out of scope.

Note on paths: the player files the finders name by bare file name live at `tools/ch_probe/experiments/` (`score_compare.py`, `sp_compare.py`, `play_chart.py`, `live.py`, `edge_probe.py`, `watch_window.py`), `tools/ch_probe/` (`engine.py`, `constants.py`, `process.py`) and `tools/ch_mcp/` (`sp_tools.py`, `game_tools.py`, `kit_tools.py`, `agent/press_schedule.ts`). The line numbers the finders give match those files at f70b623ac.

## F4-main-11: the run-end check takes the player's own stop word (ref main)

Verdict: holds.

Homes found, all read: `tools/ch_probe/experiments/score_compare.py:194-204` (`stop_check`: `None` gives "FAIL run end: the run's stop reason was not given"; `STOP_DONE` gives PASS "the run reached the song's end"; any other word gives FAIL with the message). `tools/ch_mcp/sp_tools.py:338-342` (`stop` and `stop_message` come from `self._game.play_snapshot()`; `play is None` gives `stop = None`; a play with `stop is None` is refused at 339-340 before any report). `sp_compare.py:775` calls `stop_check(stop, stop_message)`. `STOP_DONE = "done"` is `play_chart.py:677`; its docstring (696) defines it as "every chord pressed".

Table rows recomputed from the code: play None gives FAIL (not given); play still running gives "compare refused", no report; `stop == "done"` gives PASS; any other word gives FAIL with the message. All four hold.

The input where the claim "the line judges the player's own word, not the game's end" shows: `STOP_DONE` is set by the player when every press was sent (`play_chart.py:1245-1254` maps the kit agent's own done reason to it; 1271-1272 turns it into "reply" when the agent reports a cause or a failed lift). The PASS text says "reached the song's end", while the word's own definition says "every chord pressed". That wording gap is real and by reading only. The finder's second claim, that the game's own end is answered by `compare_scorestats` (notes_hit against Hydra's gem count), is true for notes_hit: `tools/ch_mcp/compare_scorestats.py` lines 12 and 51-72 compare against Hydra's gem count.

Splits: none between two homes. Both ends read the same word.

Quote check: "a stop before the song's end a failure" is in D319 Q6, `docs/audit/2026-10-03-fix-decisions.md:1839`, word for word, as part of side (a); the user chose "Source facts (Recommended)", which is (a). D329 (same file, line 1886) says `ch_sp_compare` "prints a run-end FAIL line that ends with the run's stop message when the run stopped before the song's end"; the user chose "Keep them (Recommended)". Both quotes cover the run-end line existing. Neither says the word must come from the game rather than the player.

Open: none.

## F4-wave2-01: the "ready" and "between" lines print two answers and judge none (ref main)

Verdict: holds.

Homes found, all read: `sp_tools.py:46-55` (`HALF_COL`, `game_ready`, with the comments the finder quotes, including "D323 item 1: whether the meter is ready comes from this field, and when it should be from Hydra's schedule"); `sp_tools.py:524-527` (`_first_ready`); `530-553` (`ready_lines`); `371-402` (`ch_sp_between`). Engine side: `src/core/model.cpp:708-714` (`sp_ready_tick` reads `kSpActivationBars`, `timing.h:59` = 2); `tools/replay_schedule.cpp:397,441-442` writes `sp_ready_tick` and `sp_ready_ms`; `play_chart.py:383` reads `sp_ready_ms`. `SP-16` on `docs/clone-hero/05-star-power.md:165-169` says "at least half the full bar (two quarters). Hydra's 2 bars out of 4 is the same ratio", and its evidence line says "No listing of the test was made." All as the finder wrote.

Table rows: all nine rows recomputed. The one the finder marked "by reading, needs a row on the same float ms" (a row at exactly the earlier activation's chord ms falling in both windows) holds: line 546 uses `since_ms <= clock <= until_ms` and line 552 sets `since_ms = until_ms`, so both ends are inclusive. Open: needs a real watch log with a row on exactly that ms; I did not look for one.

Splits: none found by me. The finder is right that the question "was the meter ready when Hydra says it should be" has no answer in `sp_compare.py` (grep of `sp_ready`, `half`, `ready` there finds only unrelated "already full" text).

Quote check: D323 item 1 (`fix-decisions.md:1864`) is the design this follows: option (a) "the watch takes when the meter should reach the activation level from Hydra (`kSpActivationBars`, the path's `sp_ready_ms`) through `hydra_replay`, and whether it has from the game's own stored half `+0x1B8` (SP-16)"; the user chose "Hydra + game (Recommended)". The finder said it did not open D323; the comment's paraphrase is accurate. D328 (line 1884) records the printed ready line as kept ("Keep it (Recommended)").

Small extra: SP-16's `Hydra:` line says `kSpActivationBars` is at `timing.h` line 51; at f70b623ac it is line 59 (a drifted page line, not part of the candidate).

## F4-wave2-02: the window probe holds the game's cap and floor as numbers, where the engine holds the formula (ref main)

Verdict: holds with changes.

Homes found, all read: `constants.py:226-263` (`EXPECT_NORMAL_BACK_S`, `EXPECT_NORMAL_FRONT_S`, `CONST_MATCH_TOLERANCE_MS = 0.5`, `WINDOW_CAP_MS = 171.4313`, `WINDOW_FLOOR_MS = 96.2932`, `CAP_FROM_GAP_MS`, `FLOOR_UP_TO_GAP_MS`, `WINDOW_MATCH_TOLERANCE_MS = 0.01`, both tolerance comments as quoted); `watch_window.py:142-145, 177-196, 211-237`; engine `note_window.h:34-35, 39-42`, `note_window.cpp:11-25` (`half_gap_ms`, `whole_window_ms`), TM-21 on `03-timing.md:289` names `whole_window_ms`.

Recomputed: the engine formula `(x*kFormulaLinear - x*x*kFormulaSquare)*kFormulaScale - kFormulaOffsetMs` gives 171.4313075014281 at 170 and 96.29316724107123 at 75 (I ran it). The typed 171.4313 and 96.2932 are those values shortened to four decimals, as the finder said. `s_to_ms(0.085)` is exactly 85.0 and `2 * s_to_ms(0.0375)` is exactly 75.0 in float, so the gap-block edges 170 and 75 do hold as closed ends.

Changes to the candidate:
1. The finder left "who calls `window_verdict`" open. I searched `tools`, `src`, `tests` at f70b623ac: `window_verdict` is called only from `tools/ch_probe/tests/test_s2_window_constants.py` (lines 129, 139, 149). The live script calls `window_report` (`watch_window.py:321`), which does not call it. So the "windows empty raises ValueError" row cannot be reached from the live run; `window_verdict` is test-only code.
2. The finder says the tool "holds typed numbers" and does not read the schedule's constants. That is true of the tool, but a test does tie part of it to the engine: `test_s2_window_constants.py:84-97` checks `CAP_FROM_GAP_MS == 2 * engine["window_back_ms"]`, `FLOOR_UP_TO_GAP_MS == 2 * engine["window_front_ms"]`, `EXPECT_NORMAL_BACK_MS` and the front against the schedule's `constants` object. No test I found ties `WINDOW_CAP_MS` or `WINDOW_FLOOR_MS` to `whole_window_ms` or the schedule's `formula_*` constants; they are tied to the measured `poll_windows.csv` rows (same test file, lines 73-79). So the copy of the cap and floor is the one part with no cross-check to the engine (by reading; I grepped `formula_linear`, `whole_window` in `tools` and `tests`).
3. The live path (`window_report`) judges with `_verdict`, which uses strict `<` against 0.01; `window_verdict` uses `<=`/`>`. Two edge conventions for the same tolerance in one file. By reading; the live one is the one that runs.

Splits: none between two homes answering one question. Two edge conventions at the tolerance (item 3) are one file's two functions; only one is reachable live. I list it here as a line for the main session to see, not as a split I can call (both answer "does the stored window equal the measured one" and the code gives no reason for the difference).

Quote check: the two tolerance comments are word for word in `constants.py:234-236` and `260-263` ("An engineering choice: no rule or ruling names it."; "no rule or ruling names it"). The finder's "no card holds the user's words on these numbers" claim I did not re-search (see side notes).

## F4-wave2-03: D332's "it stays for watch_window.py" names a caller that does not call it (ref main)

Verdict: holds with changes.

Homes found, all read: `tools/ch_probe/engine.py:46-50` (docstring as quoted); `tests/single_owner/rules/probe.json:271-296` (rule "Did the score rise between two reads?", owner `pressed_input_hit`); D332 (`fix-decisions.md:1898`) says "`play_chords` no longer calls `engine.pressed_input_hit` (it stays for `watch_window.py`, which counts score rises with it)"; callers at f70b623ac: `sp_compare.py:73` (import), `sp_compare.py:661` (`_points_landed_row`), `tools/ch_probe/tests/test_engine.py:134-140`. `watch_window.py` has no import or call; its only score test is `cur.score != last.score` at line 303.

Change to the candidate: the finder presents D332's statement as naming a caller "the code does not have" without saying it was true when written. History from `git log -S"pressed_input_hit" -- watch_window.py`: commit 51b39ed69 (2026-11-21, "ch_probe: drop the +0x2E0 hit-time check TM-14 refutes, with its tests") removed `from tools.ch_probe.engine import EngineModel, pressed_input_hit` and the use of it from `watch_window.py`. D332 is dated 2026-11-11. So the record was accurate on 11-11 and went stale ten days later when watch_window dropped the call; no one updated D332 (by reading the commit diff).

Table rows: all four hold by reading. The "earlier chord's late credit taken as this chord's landing" row: `_points_landed_row` compares every later row's score with the fixed score of the row before the chord (`before = rows[start-1]["score"]`), so any score above that value counts. Holds, by reading only; no real log searched.

The "one function, two meanings of a rise" half: the name says "pressed_input_hit"; the docstring says a rise is no verdict on a press; its only live caller asks "which watch row did this chord's points land on". Both facts are in the code. I do not call that a split: only one live caller exists.

Splits: none.

## F4-wave2-04: the probe's word for a zero lead is "early"; the anchor line's word for a zero aim is "late" (ref main)

Verdict: holds.

Homes found, all read: `edge_probe.py:177` (`'early' if p.lead_ms >= 0 else 'late'`, "0 ms early" because of `:g`), `edge_probe.py:202` (`_lead_words`, "0.00 ms early"), header line 23 ("A positive lead presses early, a negative one late"); `tools/ch_mcp/game_tools.py:279-280` (`'early' if aim < 0 else 'late'` with `:.1f`, so "0.0 ms late"); `play_chart.py:202-206` (`lead_ms = -aim_ms`). Engine: `enum class Press { Early, Late }` (`squeeze_rating.h:154`), `squeeze_presses` (`note_window.h:104-116`), which has no "on time" value.

The input where they differ: lead 0 / aim 0. Edge probe says "early", anchor line says "late". Table rows hold. Float detail the finder did not give: an aim of `-0.0` also reads "late" (`-0.0 < 0` is false), while a lead of `-0.0` reads "early".

Does the engine give the word? No. `replay_schedule.cpp:685` writes only the signed `anchor_aim_ms` (line 145 sets it `early ? -lead_ms : lead_ms` from the engine's own `anchor_goes_early`), and the schedule carries no early/late word for the anchor, so `anchor_lines` re-derives the word from the sign. So the "neither home asks the engine" claim is true. Reachability: the probe's zero lead is a typed input and reachable. The anchor's zero requires the engine's `lead_ms` (`equal_room_lead_ms`, `replay_schedule.cpp:~117-120`, `(side_a - side_s + gap)/(1+r)`) to be exactly 0; the finder did not look for one and neither did I. Open: needs a real schedule with a timed anchor at aim exactly 0.

Split line: K2 on the zero edge, "0 early" (probe) against "0 late" (anchor line). Both answer "which word names a press offset of zero ms"; the one-end ruling does not apply (this is not a Star Power end). The code's comments give no reason for the difference.

## F4-wave2-05: edge_probe holds one tolerance and refuses squeezes; it judges nothing (ref main)

Verdict: holds.

Homes found, all read: `edge_probe.py` `_SAME_MS = 1e-6` with the comment "How close press_plan's moved press must land to the asked time. The move is one subtraction, so anything past float rounding means another rule timed the chord."; used at the "wrong" check and the "changed" check in `probe_chords` (the same one constant for both); the refusal on `press.timed_from_end is not None` and `_timed_by_another_rule` with the quoted text; `probe_row_lines` docstring "The line gives no hit or miss verdict: score_compare judges a chord by its score step against Hydra's points (D319 item 1)"; `_moved` sets `band=None`, `window_from_ms=None`, `window_to_ms=None`. `timed_from_end` is carried out by `tools/replay_schedule.cpp:1071` (`p.act`), read at `play_chart.py:362`. The probe asks it; it does not recompute it.

Splits: none. The finder correctly says the "may a probe press be judged" answer is the window removal, whose consumer (`play_chords`, F2's home) was not read by the finder; I did not read it either. `_moved`'s docstring ties a probe to the kit agent's "frame whose predicted judge time is nearest it", so a probe press depends on the pick in F5-main-02.

Quote check: "(D319 item 1)" is the D319 Q6 line (`fix-decisions.md:1839`), whose words are about the judge reading the score step; accurate.

## F5-main-01: `JUDGE_FRAMES = 2` (C24, ref main)

Verdict: holds.

Homes found, all read: `tools/ch_mcp/agent/press_schedule.ts:224` (`export const JUDGE_FRAMES = 2`) with the comment at 221-223 as quoted; its only other uses are 747 (`nowMs = clockMs + JUDGE_FRAMES * stepMs`), 755 (the clock read `JUDGE_FRAMES` frames after a down frame is recorded as the judged time) and comments (13, 34, 39, 96, 750). No other home anywhere in `tools`, `src`, `tests`, `docs/clone-hero` (git grep, case-insensitive, three spellings). The step: `RunningMedian` (228-252), fed only when `clockMs > this.frameClock` (741-743). Keys route: `play_chart.py:804-805` "the keys route adds no judge delay of its own, because nobody has measured when the game judges a key press".

Engine owner: none. IN-93 (`docs/clone-hero/07-internals.md:863-`) says "Hydra: no owner: Hydra never reads the running game" and "Ruling: none needed: no Hydra rule reads it." Its evidence (LS-G1, "Proven in a live run") shows a press written on a frame reads pressed on the next and the engine clock equals the previous frame's `songTime`; that supports clock plus two steps. SP-29 (`05-star-power.md`) says hits are "judged at the frame clock" (the line where the real frame runs its press route). The finder's claim that the 2 has no ruling is true by reading: I searched `fix-decisions.md` and `docs/agents/rulings/` for `JUDGE_FRAMES`, "IN-93", "predicted judge", "nearest"; no ruling names it.

Table rows (all five) hold. One more by reading: a later group whose head was lost (`headLost`) is dropped before the "no step measured" skip (821-824 comes after the 804 test only when `!headLost`), so the first-frame skip applies to heads and to later groups with a live head only.

Splits: the finder's own line stands: "how long after a write is a press judged" is 2 steps on the kit route and 0 on the keys route. Both homes answer the same question; the keys-route 0 is stated in the code as "nobody has measured".

Open: needs a live run on the keys route to settle whether a key press is judged one frame late (code says unmeasured).

## F5-main-02: which frame a press goes into (C25, ref main)

Verdict: holds with changes.

Homes found, all read: `press_schedule.ts:38-48` (the contract text the finder quotes, verbatim), `294-334` (`inWindow`, `beforeBand`, `inBand`, `bandOf`, `distance`, `allowed`), `746-748`, `838-853` (the fire rule: `fire = allowed(e, fb, now) && !(allowed(e, fb, next) && distance(e, fb, next) < distance(e, fb, now))`). Commit `aa21971da` (Sun 2026-11-22, task SQT-T2, session 7ff4eef0) introduced it; its message says "predicts a press's judge time as the clock plus two steps (IN-93) ... goes down on the frame nearest at_ms inside both."

Table: all ten rows recomputed from the code and hold, including the strict `<` tie (fires now), the strict `from_strict` edge (`ms <= from_ms` counts as before the band), the inclusive `window.to_ms` edge (`now > to_ms` drops), and the null band and window case (always allowed, fires on the frame nearest `at_ms`).

Change to the candidate: the finder set the rule against D339 item 5 only. A filed ruling says the same thing in the user's words and is the stronger source: `docs/agents/rulings/clone-hero.md:21`, under `## Confirmed`, dated 2026-11-12: chose "Fire at the schedule time (Recommended)" to a question that reads "In the new design a press goes down on the first frame whose clock is at or past its time. At about 330 frames a second that is up to 3 ms later, about 1.5 ms on average. Nothing on a screen changes." (session 07d9b035). The words "with no offset added back" are D339's (`fix-decisions.md:1967`), not the user's question; the ruling's own words are "on the first frame whose clock is at or past its time". D341 and D342 (lines 1981-1983) do not touch which frame.

The contradiction, by reading: the code does not pick "the first frame whose clock is at or past `at_ms`". It predicts `clock + 2 steps` as the judge time and picks the frame whose prediction is nearest `at_ms`. At a frame whose clock is one step before `at_ms`, `now = at_ms + step` and `next = at_ms + 2 steps`; `now` is nearer, so the press goes down while the clock is still before `at_ms`. A press can therefore go down up to about two steps before the ruling's frame. The ruling's text says "up to 3 ms later", never earlier. This was introduced 2026-11-22, ten days after the ruling, with no ruling or card covering it: I searched `fix-decisions.md`, `docs/agents/rulings/` and the cards `2026-11-22-7ff4eef0.md` and `2026-11-22-1390758e.md` "The user's words" sections. The cards hold nothing on the pick (7ff4eef0: "the plan is not the source of truth. the code and the chart is"; 1390758e: chose "Probe, move if it works" on where in the frame the kit write happens, plus "none of those numbers mean anything to me ... not the arbitrary number you invented" on a pass-line question). No record found that the user approved the nearest-frame rule.

Splits, listed as lines: (1) ruling words against code on the pick: the ruling says first frame at or past the time, the code picks the nearest predicted judge time (by reading; whether the ruling's "clock" meant the clock read or the judge time is not stated in the ruling, so which side is meant is for the user). (2) keys route against kit route: the keys route fires on "the first clock read at or past its judge target" (`play_chart.py:803-804`), which matches the ruling's wording; the kit route does not. Same question, two answers.

Open: whether a press ever actually goes down before the clock reaches `at_ms` in a real run needs a live press log; the press events carry `predicted_ms` and the real judged time (`press_schedule.ts:96`), so a log would show it. I did not look at any.

## Side notes: F4-wave2 (6)

1. `frida_tools.py:601-616` and `trace_hits.py:265-267` count hits within `EXPECT_NORMAL_BACK_MS` and print "(EXPECT_NORMAL_BACK_MS): N of M": holds. Both read as the finder says (`frida_tools.py:614-616`, `trace_hits.py:265-267`); a count line with no verdict, a second typed 85 beside `kWindowBackMs`. Tests pin the same name (`test_frida_tools.py:1088-1099`, `test_trace_hits.py:176-185`).
2. `sp_tools.py:57-62` `GAP_MS = 50`, shared with `machine_report.py:33,286-288`: holds, and the open part is settled. The plan `docs/superpowers/plans/2026-11-07-ch-run-timing.md` Question 7 reads "The gap line's threshold. Recommended: `GAP_MS` 50, the number LS-O2's hand count used ... The other side: 30 ms"; line 210 of that plan records the user's answer to "Take all eleven recommendations and start the build?" as "yes all. stop and create a handoff". So the 50 has the user's bulk yes on that question; the user's words do not name 50 on their own. `machine_report.py:33` imports it and `286-288` applies it to recorder samples ("the recorder's own stalls"); the plan's line says the number was reused on purpose "so the two are comparable".
3. `sp_tools.py:508-521` `_gap_line` says "(song length not known: every row counted)": holds, text at 519-520.
4. `watch_window.py:175` prints "Marker notes (100 ms gaps)" as a fixed string: holds. Line 175 is a literal; `probe_songs.py:77` holds `MARKER_GAP_MS = 100`, which the string does not read.
5. `watch_window.py:301` and 271-272, "compares them only to the typed 85 ms in `window_verdict`": holds with changes. Line 301 builds each `Sample` from `model.snapshot()`'s `window_ms` (snapshot at 285); 271-272 read `back_window()` and `front_window()` and print them. The comparison to 85 is `window_verdict` (`watch_window.py:220`), and that function has no caller outside tests, so the live run does not compare them there. The live guard is `process.check_normal_constants` (`process.py:92-114`, tolerance 0.5 ms), called at `process.py:227`.
6. `docs/clone-hero/03-timing.md` TM-23 line 309, "Hydra: no owner in `src/`": holds. Line 309 says exactly that with the tool names `OFF_TOTAL_WINDOW`, `OFF_BACK_WINDOW`, `OFF_FRONT_WINDOW`; TM-21 line 289 names `whole_window_ms`. TM-23's own ruling line is "open split: see questions page Q-32". Whether a reader is meant to see both lines together is the finder's own open question and I cannot settle it from the code.

## Side notes: F5-main (7)

1. `play_chart.py:128-130` says "no ruling sets it" about the 240 s cap, but D272 item 3 does: holds. The comment is at 127-130 ("The 240 s is an engineering choice; no ruling sets it."). D272 item 3 (`fix-decisions.md:1241` and again at ~1256) says the user chose "Use them (Recommended)" for "a run cap of the song length plus 60 s (else 240 s)"; `game_tools.cap_for_end` (165-169) returns `play_chart.RUN_CAP_S` when the end is unknown. So the 240 as the no-folder fallback is in D272's words; the comment is wrong for that use (K6). The score delay and keys-route wait numbers in the same file keep their "no ruling" comments, which I did not check beyond F5-main-08's scope.
2. `play_chart.py:15-16` names `kept_gems` for the press, but the code reads `entry["gems"]`: holds. Header 15-16 says "its press sends the gems the schedule's `kept_gems` names"; `load_schedule` reads `entry["gems"]` (line 350, 353). `kept_gems` is read only at `game_tools.py:226` (`declined_line`). The engine's `press_groups` is built from `kept_gems`, so the two are related in the C++ (finder's claim, not re-read by me); the header's wording is still not what this file reads.
3. `game_tools.py:477-497`, the speed default: holds. `UNRECORDED_SCHEDULE_SPEED = 100` and `doc.get(SCHEDULE_SPEED_KEY, UNRECORDED_SCHEDULE_SPEED)` at 497; commit 610f8d60b is dated 2026-11-25. D318 item 2 (`fix-decisions.md:1833`): "refuse a score file that lacks a key the play depends on"; the user chose "Stop the run (Recommended)". `_Fields.__getitem__` refuses a missing key with the "never read with a default" behavior (`play_chart.py:275-279`). Other missing-key reads exist as `.get` returning None for genuinely optional keys (`play_chart.py:364` `entry.get("fallback")`; `game_tools.py:463` `path_source`); the speed default is the only one I found that supplies a number.
4. `play_chart.py:293-304`, the `load_schedule` docstring says ValueError for every refusal, but a pad with no `_KEY_FOR_PAD` row raises KeyError: out of scope. The pad with no row is a red or kick pad carrying a cymbal flag (the lefty flip case); the user put that case out of scope, so I did not verify it.
5. "N1 checks out: `press_schedule.ts` holds no `kFrameMs`": holds. `git grep -i "kFrameMs|frame_ms|FRAME_MS"` over `tools/ch_mcp/agent` at f70b623ac finds nothing.
6. The kit route's drop events carry `no_frame_in_band`, and `play_in_game` adds the note to a dropped row: holds. `press_schedule.ts:1061` sets `no_frame_in_band: s.noFrameInBand` in `event()`, which every outcome uses (the drop path at 809-819 builds its event the same way); `play_chart.py:1299-1300` computes `no_frame` for every row, dropped or not.
7. LS-S1 and LS-S2 frame steps in card 7ff4eef0 already marked write-back to `live-checks.md`: holds. Card `docs/sessions/2026-11-22-7ff4eef0.md:34` records the 1.52 ms and 0.76 ms steps and line 43 is `write-back: docs/clone-hero/live-checks.md (LS-S1 and LS-S2 ...)`; `docs/sessions/index.md:582` shows `[stale] [write-back]`. Extra: the same two measurements are already on `docs/clone-hero/03-timing.md` TM-55 (1.5166 ms at multiplier 2, 0.7576 ms at 4, "Proven in a live run"), and a grep of `live-checks.md` for LS-S1 and LS-S2 finds nothing, so the card's write-back flag is still open for that one page.

## Verdict count

8 candidates: F4-main-11 holds; F4-wave2-01 holds; F4-wave2-02 holds with changes; F4-wave2-03 holds with changes; F4-wave2-04 holds; F4-wave2-05 holds; F5-main-01 holds; F5-main-02 holds with changes.
6 F4-wave2 side notes: 6 verdict lines (5 holds, 1 holds with changes).
7 F5-main side notes: 7 verdict lines (6 holds, 1 out of scope).

Total verdicts: 21 (8 candidates plus 13 side notes).
