# F5-wave2: what the player and the frame picker decide while the game runs, second wave

Task RTA-F5-wave2, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, agent aef651027d18da40d. Refs: main f70b623ac and branch a1f07c97. Every claim is "by reading" unless it says otherwise. I ran nothing. Main files were read from `git show f70b623ac:<path>`; branch files from `git show a1f07c97:<path>`. Line numbers are in those files. The working tree had no diff against f70b623ac under `tools/` when I started.

## What I read

- Main: `tools/ch_mcp/kit_tools.py` 400-1752 (all of it: the setup and teardown text, the play and retime messages, the frame probe and its pass line, `KitTools.press_items`, `ch_kit_watch`, `ch_kit_frame_probe`); `tools/ch_mcp/game_tools.py` 160-540 and 905-1230 and 1297-1953 (`cap_for_end`, the declined, dropped, squeeze, order and scored-between lines, the frame-multiplier checks, `press_lanes`, `press_keys`, `ch_run_chart`, `ch_edge_probe`, `_play_body`, `_play_lines`); `tools/ch_mcp/bot_run.py` 112-150 and 412-500 (song speed refusal, `song_length_ms`, `run_cap_s`, the stats poll); `tools/ch_mcp/agent/kit.ts` 60-125, 702-790 and 1294-1340 (watch, status, the stall timer, retime and stop handlers); `tools/ch_mcp/agent/press_schedule.ts` 85-110, 486-500, 738-760 and 900-970; `tools/ch_probe/experiments/edge_probe.py` whole; `stall_harness.py` and `overlay_logs.py` where they call `play_chords` (grep of `play_chords`, `START_LEAD`, `window`, `band`, `hold`); `play_chart.py` 690-740, 1110-1360; `live.py` 56-160.
- Branch: `tools/replay_schedule.cpp` 186-255, 405-465, 860-930, 1000-1170, 1224-1470; `tools/ch_probe/experiments/play_chart.py` 440-700 (`retime_from_end`, `_floored`, `_after_floor`, `_plain_at`, `_ending_at`, `moved_band`).
- History and rulings: `git log -S` on `START_LEAD_MS`, `STALL_S`, `JUMP_BACK_S`; commit ae03930c1's message; `docs/audit/2026-10-03-fix-decisions.md` lines 205-217; the 2026-11-08 player audit's `ledger.md` rows L05, L06, L09, L10, L13, L14, L15, L18, L48, L50 and `questions.md` lines 255-272 (the answers) and `exits.md` lines 19-133; the two first-wave F5 reports.
- Not read: the replay-press-schedule plan line 33 and the player-limits plan's design point 5 were not opened directly. The exits file quotes line 33 ("Yes, start it"), and I used that quote.

## Rulings and earlier row ids that apply

- **Earlier player audit, same questions.** F5-main-02 is L05 and L06 (the frame the drop check and the pick use). The user's answer to Q8 (`questions.md:264`) is `"One frame (Recommended)"`, recorded as D319 item 3. F5-main-04 is L48 ("Three different answers to how late may a press be sent and still be judged inside") and L05. F5-main-05 is L09 and L10 (order groups, the group gap). F5-main-07 is L13 (start cursor); its row says "Ruling quotes found: none found" and "Open: none". F5-main-11 is L15 and L50 ("a declined chord leaves a press row with no gems"); its open line is "whether the player stops on a non-empty `refusals`".
- **The user's words on order groups, `questions.md:259` (Q4).** "that was about multiplier squeezes. hydra's engine already knows how to handle activations. you keep trying to reinvent new rules instead of reading what we already have." The ruling that followed (line 260) names `Chord::activation_note()` as the one rule for which gem goes first, and the user said "Yes, that rule". Neither says how a later group is timed in frames. So F5-main-05's three timing homes have no user words on the frame rule.
- **Q12, `questions.md:266`:** `"Flag and test all (Recommended)"`, for the schedule's silent skips (L49 to L55, L66). It applies to F5-main-11's empty press only if the empty press counts as one of those skips. I did not check that.
- **Q2, `questions.md:257`:** "Stop the run (Recommended)": refuse a score file missing a key the play depends on. This is D318 item 2, as the first wave quoted.

## History of 150 ms, 5 s and 1 s (for F5-main-07)

- `START_LEAD_MS = 150`, `JUMP_BACK_S = 1.0` and `STALL_S = 5.0` first appear in `live.py` in commit ae03930c1 (2026-10-04, task PR1, session 6c7ec44b). Its message: "wait_until (with StoppedCheck, ClockFrozen and ClockJumpedBack, STALL_S 5 s), first_note_index (START_LEAD_MS 150) ... watch_window's stall limit goes from 8 s to 5 s per D51."
- Before that commit, the tree under `tools` held one stall number: `watch_window.py` `STALL_S = 8.0` ("clock frozen this long = song quit, paused or restarted"). No 150 and no 1.0 existed. So 5 s replaced 8 s; 150 and 1.0 were new.
- The only user-side text I found is a block copied into the decision log, `docs/audit/2026-10-03-fix-decisions.md:206-215`, from the phase 7 plan's "Test limits": "The probe's 5 s stall, 150 ms start lead, 2 ms play_chart lead, and the 1e-6 ms window tolerance." It sits under "These numbers are already decided" and is a plan's list, not typed words. The D51 addendum (line 217) records the user's words as "go with recommended answers to everything", about the wave 1 launch questions. Nothing found names 1.0 s. No typed user words give 150, 5 or 1.
- This changes F5-main-07: the first wave said "none for 150, 5 or 1" and named ae03930c1. It is still true that no typed words give them. The new fact is that 5 s and 150 ms are in a plan's "already decided" list, and 1.0 s is not.

## Candidates

### F5-wave2-01 (main, K2): how many presses were dropped, two answers

Homes.
- Count: `play_chart.py:1324-1333` (kit route; the same shape on the keys route near 995-1000). `result.dropped += 1` only on a row with `part.follows is None`, that is, a head. The comment at 1325: "The first row of a message, as play_chords counts it." `RunResult` docstring (690-692): `sent` "counts the messages play_chords sends (press_messages: a chord's order groups are one)".
- List: `game_tools.py:233-238` `dropped_line`: "Which chords play_chart dropped (a row saying DROPPED in the send column), each once". It reads every row, heads and later groups.
- Shown: `game_tools.py:1935-1936` prints `sent N, declined M`, then `dropped_line(rows)`; the count `result.dropped` is not printed there. `play_chart.py:1653` (the command line) prints `Dropped:` from `result.dropped`.

The kit picker can drop a later group alone: `press_schedule.ts:832-835`, "drop when the predicted judge time is greater than window.to_ms", checked on the later group's own window (first wave, F5-main-04).

| Case | `result.dropped` | `dropped_line` |
|---|---|---|
| Head dropped (kit route: its later groups too; keys route: the whole message) | +1 for the message | chord listed once |
| Head sent, one later group dropped alone (kit route only) | 0 | chord listed |
| Same chord | counted in `sent` through its head | listed as dropped |
| Clock jumps back after a drop | the count restarts (`RunResult()` at 1242 and 918) | rows keep the drop, so still listed |

One chord can read "sent" in one line and "dropped" in the next. The command line and the MCP text answer from different homes (the same shape as audit row L29, which noted that the two texts differ). Whether a later-only drop has ever happened in a run: not known.

### F5-wave2-02 (main, K1): "did the song clock jump back" is worked out from row counts

Homes.
- Where it happens: kit route `play_chart.py:1238-1244` (stop reason `jumped_back`: sends the plan again, `RunResult()` fresh) and keys route `play_chart.py:1239`/`918` ("Song clock jumped back. Re-syncing."). Both print only to `out`. `game_tools.py:1820` and `1827` pass `out=io.StringIO()`, so the words go nowhere.
- Where it is asked: `game_tools.py:1915-1922`, comment: "the rows it logged this run, not the counts, say whether the song clock jumped back and the earlier rows are not in the counts." The code is `jumped = logged != len(rows)`, with `logged = len(result.rows) if result.rows else result.sent + result.declined + result.dropped`.
- `RunResult` (719-729) has no jump field. `frame_plays` (kit route only) counts every agent play that ended in a stop, the jumped-back ones too, so a kit run with `frame_plays` of 2 or more had a jump; nothing reads it for this.

By the brief's rule on values the engine works out and keeps nowhere a screen can read: this is a `carry out` case for the player, not the engine. The player knows exactly when it restarts. The status text guesses from a count difference.

| Case | Answer |
|---|---|
| Jump before any row is logged | `logged == len(rows) == 0`: not flagged (nothing lost) |
| Jump after rows, later rows logged | `logged < len(rows)`: flagged |
| Jump after rows, nothing logged after it | `result.rows` empty, so `logged` is `sent+declined+dropped` of the new `RunResult`, 0, against `len(rows) > 0`: flagged |
| No jump | equal: not flagged |
| Result with rows but a count mismatch for another reason (a retime failure that drops rows from `result.rows` only) | not found; I did not look for one |

Both ways agree on ordinary cases. The split is where the question is answered, not what it says today.

### F5-wave2-03 (main, K3, no owner found): who the points scored between two presses belong to

Home: `game_tools.py:327-349` `scored_between_lines`. Its docstring: "Who the points scored between presses go to (`scored_between`, which play_chart writes on the row after them): each amount to the latest declined chord before it not yet credited ... or 'unexplained' when no declined chord waits." The code pops the last pending chord (`pending.pop()`, 342).

The amount (`scored_between`) is `score_before` of a message's first row minus the last row's `score_after` (`play_chart.py:1326-1327`, keys route 1026). It is every point scored in that gap, from any chord, including a sent chord's points that arrived after its own score read.

Searched for another answer to "which chord earned these points": `tools/replay_schedule.cpp` (no field for points granted to a declined chord), `tools/ch_probe/experiments/score_compare.py` (holds the column, line 83, and never reads it), `docs/clone-hero/06-scoring.md` (no "granted" hit), and `grep scored_between|granted` over `tools`. Found none. The earlier audit's L59 says a skipped fill's end note is granted without activating; no code states how many points that is.

| Case | Answer |
|---|---|
| Amount 0, empty or not a number | skipped |
| Amount, no declined chord waiting | "N unexplained before chord X" |
| Amount, one declined chord waiting | credited to it |
| Amount, two declined chords waiting | credited to the later one (last in, first out); the earlier one waits for the next amount |
| A split declined chord (several rows) | waits once (`declined` set, 335) |
| A declined chord's own first row | its amount is handled before the row adds it to `pending`, so it cannot credit itself |

The line is printed text for a person. It names a chord as the cause of points with no engine value behind it.

### F5-wave2-04 (main, K1): the probe row says "pressed N ms early" from the write frame, not the judge time

Homes.
- `edge_probe.py:182-198` `probe_row_lines`: `read = chart_ms - clock_ms_at_press`, printed as "asked X, pressed Y". `clock_ms_at_press` is "the clock of its down frame" (`press_schedule.ts:88`).
- The same row carries `judged_ms`, written by `play_chart.py:1313`; the agent's own words (`press_schedule.ts:96-98`): "the clock read JUDGE_FRAMES frames after its down frame, the song time the game judged it at (IN-93)". `predicted_judge_ms` is the time it was timed for.
- The probe's job (edge_probe.py:1-4): "find where the game's hit window really ends". The probe moves a chord so the press is judged at the asked lead (`probe_chords` checks the moved judge time to 1e-6 ms, `_SAME_MS`), but the line it prints reads the write frame.

The two numbers differ by JUDGE_FRAMES steps (2 frame steps; the step is measured per run, about 3 ms at the default frame rate and about 0.76 ms at multiplier 4 per card 7ff4eef0, as the first wave quoted). A probe line for a press asked 85 ms late can say "pressed" a few ms from what the game judged. I did not run a probe, so I cannot say how large the gap is on a real row.

| Input | Answer |
|---|---|
| Row with `judged_ms` | line uses `clock_ms_at_press`; `judged_ms` unused |
| Row whose play stopped before the judge (`judged_ms` null) | line still prints, from the write frame |
| Lead exactly 0 | "0.00 ms early" (`>= 0` reads early) |

### F5-wave2-05 (main, K3): a wait cap with no decision

Home: `kit_tools.py:757-764` `FRAME_CLOCK_WAIT_S = 10.0`. Its own comment: "No user decision names this value; the agent that wrote it picked it." It caps how long `play_chart.live_in_game` waits for the frame clock logs after the last stop. By the comment it only stops an endless wait, and does not decide a press. Listed because the brief asks for numbers without a decision; the code states it itself.

### F5-wave2-06 (branch, K2): two chords can be timed from one end read, and the floor is a plan-time number

This answers the open point in F5-branch-01's second edge ("whether an earlier chord can be timed from the same read as the later one") and changes that candidate.

Yes, they can. In `replay_schedule.cpp` at a1f07c97:
- `anchor_lead_ms` (198-253) takes every squeeze on one anchor chord and gives them one lead ("`on_one_anchor`"); the comment at 221-223: "any lead from zero up that leaves both presses room is a split the player can time. So the lead is the one closest to equal room."
- Each squeeze chord on that anchor gets `end_link(a, anchor, ...)` and `read_after = anchor` (1070 and 1121, 1143-1144). The read list for an activation holds each timed squeeze's anchor chord (876-877).
- The player's `retime_from_end` (play_chart.py:531-553) moves every press whose `end_read_after == read_after` in one pass, each by its own link.

So two squeeze chords on one anchor are both retimed by one read.

The floor for the later one is worked out at plan time from the earlier one's planned send: `same_pad_floor` reads `before.sends`, and `fill_sends`/`place_chord` (1274-1281, 1409) set a send's `to_ms` from the earlier chord's planned band (`:441`, the band's `to_ms`). For a squeeze chord with an end-band that `to_ms` is the planned end. The player then moves the earlier chord's band with the read (own end now), and leaves the later chord's `judge_after_ms` at the plan's number (`_floored` reads `p.judge_after_ms`, 605-614). The player never recomputes a floor from the earlier chord's moved band.

| Case | Answer |
|---|---|
| Read equals the plan's end | both bands as planned; floor equals the earlier chord's band end: consistent |
| Read later than planned, two chords on a shared pad in each other's window | the earlier chord's band end moves later; the later chord's floor stays at the planned end. The later press may be aimed to judge before the earlier press's moved end |
| Read earlier than planned | the earlier chord's band end moves earlier; the later chord's floor is later than it needs to be; its band is cut at a time the earlier press no longer reaches |
| Chords on different pads | no floor between them |

I did not construct a chart that does this. What I can say by reading: both moves come from one read, the floor is not part of the move, and the player has no check that the later press is judged after the earlier one's moved press. The same-pad rule it protects is the C++ comment at 1404: "the game gives a press inside both windows to the earlier note".

### F5-wave2-07 (main, K2, changes F5-main-11): the kit route has no filter for a press with no gems

The first wave read this by reading. I checked the two ends. `kept_gems` (`replay_schedule.cpp:76-87` at main) keeps every note except the one `Chord::activation_note()` names, so a declined chord that has one note, the activation note, keeps nothing. `play_chart.py:937` (keys) filters it with `sends = not (chord.declined and not chord.lanes)`. On the kit route, `play_in_game` has no such line (`play_chart.py:1144-1156`, `entries_for`): `K.play_entry` (`kit_tools.py:841-859`) builds `elements` from `press.lanes`, and `press_schedule.ts:376-378` refuses `elements.length === 0` with "needs a list of elements". The refusal comes back as the reply to the `play` post. I did not trace what `player.post` does with that reply in `play_in_game`; by the first wave it stops the whole play.

The earlier audit's L50 left this open ("whether the player stops on a non-empty `refusals`"), and L15 noted "an empty chord is pressed as a miss". Q12's answer is "Flag and test all (Recommended)". Not shown here: whether a real chart gives such a chord at default settings; the first wave found LS-G4 had 9 declined chords and none dropped, with no record of whether any kept no gem.

### F5-wave2-08 (main, K3): the jump-back and stall checks are written three times

Changes F5-main-07 only by adding the third home. The first wave named two: `live.StoppedCheck` (`live.py:76-99`) and the TS `stopFor` (`press_schedule.ts:953-969`). The third is the stall timer in the kit agent, `kit.ts:1294-1312`: `quiet >= p.stallMs` where `quiet = Date.now() - p.lastFrameWall`, which asks "has any frame come in `stall_ms` of wall time", not "has the song clock moved". Both end as stop reason "frozen" (`applyStep(..., "frozen")`). `stopFor` asks "has the clock held the same value for more than `stallMs`" (`>`). A game that sends frames with a stuck clock is the second question's; a game that sends no frames is the first's. Python's `StoppedCheck` has only the second. Edges: exactly `stall_ms` of no frame stops; exactly `stall_ms` of a held clock does not. This is the first wave's `>`/`>=` note with the reason each uses it.

## Answers to the brief's branch questions

- **Whether two chords can be timed from one end read.** Yes. See F5-wave2-06.
- **`kit_tools.py` `entries_for` and the kit agent's `retime_message` path.** `entries_for` is in `play_chart.py:1150-1156` (not in `kit_tools.py`); it builds each entry with `K.play_entry`, and a later group's `after_seq` from `press_messages([*context, *presses])`. `retime_message` (`kit_tools.py:876-880`) sends "every entry not yet reported" and the TS `retime` (`press_schedule.ts:907-948`) replaces every pending slot not listed and ignores fired ones. Nothing in this path reads the floor; it carries `band`, `at_ms` and `no_frame_aim_ms`.
- **Do later groups keep their order once their aims all move to the floor.** Yes, by reading, in each place that holds order. In the file, the groups of one chord share one band and so one aim (`add_groups`, 1005-1020; the comment at 1230: "every group of a chord shares its aim"), except a squeeze-out's late gem, whose band is the strict band after the end. The floor is one number for the whole chord (1380-1382), so floored groups still share one aim. `retime_from_end` ends with `sorted(out, key=at_ms)` (602); Python's sort is stable, so equal aims keep their input order. The late gem's band is cut at the same floor and starts at the end or later, so its aim is the same or later (`moved_band`, 687-690; `_after_floor`, 626-627). In the picker, a later group waits for its head's down frame whatever its `at_ms` (`press_schedule.ts:797-803`), so a later group whose aim equals or precedes its head's still goes after it. I found no case where a later group is placed before its head. `byPlan`'s comment (489), "so a head always comes before its later groups", relies on the aims being equal or later; the floor keeps that true.

## Scout lines

The dispatch named no scout ids beyond the first wave's. Where the first wave's ids touch what I read:
- C24 (`JUDGE_FRAMES`): found in F5-main-01. New use: F5-wave2-04 (the probe line ignores `judged_ms`, the value built from `JUDGE_FRAMES`).
- C25 (the nearest-frame pick): found in F5-main-02. Earlier rows L05 and L06; the user's Q8 answer is "One frame". No new words on the pick found.
- C26 (`no_frame_in_band`): found in F5-main-03. Nothing new on main.
- C27 (drop past the back edge): found in F5-main-04, earlier row L48. New: F5-wave2-01 (how drops are counted and listed).
- C28 (group order): found in F5-main-05, earlier rows L09 and L10. The user's Q4 words are quoted above; they name which gem goes first, not the frame rule.
- C29 (same-pad hold): found in F5-main-06. `ch_kit_press` accepts any `hold_frames` of 1 or more (`kit_tools.py:1493-1496`), with `KIT_HOLD_FRAMES` as the default; the play path always passes 2. Noted only.
- C30 (150, 5, 1): found in F5-main-07; history in this report, plus F5-wave2-08.
- C31 (cap, score delay, keys waits): found in F5-main-08. Checked that the run cap does not need the song speed: `song_length_ms` is "in the chart time of the speed `song` was timed at" (`src/app/song_length.h:48-68`), and the cap is wall time against the song clock, which the game divides by speed the same way. No gap found.
- C32 (pad maps): found in F5-main-09. `_LANE_WORDS` (`game_tools.py:205-210`) is a fifth spelling of the same eight pads and has no entry for an unknown lane (`_gem_words`, 213-214, would raise `KeyError`). Not new in substance.
- C33 (load refusals): found in F5-main-10. No new reads.
- N3 (`sends = not (chord.declined and not chord.lanes)`): found in F5-main-11; see F5-wave2-07.

## Side notes

- `game_tools.py:1935`: `sent N` is printed in three bases depending on equality (messages, presses, chords) and `jumped` forces the plainest one. Each form names its own base in words. No disagreement found.
- `game_tools.py:382-402` (`order_lines`, line 398): the text "the frame after" is a copy of the picker's rule in prose (`press_schedule.ts:829-831`). It is printed for every split chord whether or not the chord is on the kit route; the keys route times a later group on the next clock read, not a frame. `ch_play_chart` with `route` keys prints the same line, by reading of `chords_to_play` (`game_tools.py:418-439`) and `order_lines`; I did not trace which route's call reaches it.
- `game_tools.py:323` (`activation_end_lines`) prints "0.0 later" for a gap of exactly 0 (`gap >= 0`); `game_tools.py:374` (`squeeze_lines`) prints "0 ms before" the same way (`gap_ms >= 0`). Cosmetic.
- `kit_tools.py:816-818` `FRAME_PROBE_SECONDS = 5.0`: "the 5 s the user accepted for LS-G1 (D339 item 3)". The first wave quoted D339.
- `kit_tools.py:1298-1308`: the frame probe's PASS line is "every frame stepped by 1, every frame held its marks in one order, the press was written only at ..." with the frame rate "printed for information and never decides PASS or FAIL (D341)". It holds no press-timing rule. F4's ground if anyone's.
- `game_files.py:76-78`: `FRAME_MULTIPLIER_MAX = 25`, cited to TM-54 and TM-55 on page 03. I did not find "25" in the text of TM-54 or in the lines grep returned; I did not read TM-55 to the end. The launch tools are out of scope; noted only.
- `play_chart.py:15-16` header still names `kept_gems` for the press while `load_schedule` reads `entry["gems"]` (first wave, K6); unchanged.

## Homes not reached

- `kit.ts` 366-700 (setup, `press` body below the handlers the first wave read, teardown) and 1358-1538 (`frameProbe`): read only the parts above. They hold kit setup and the frame probe, which the first wave and I treated as not deciding a press.
- `game_tools.py` 540-905 and 991-1127 (`ch_start`, `ch_stop`, `ch_status`, `ch_install_chart`, `ch_compare`): launch and menu tools, out of scope.
- `stall_harness.py` beyond its `play_chords` and `kit_press` calls and the `START_LEAD_MS` use at 598-599 ("Twice the skip window, so play_chords never skips the first press"). The harness uses `live.START_LEAD_MS` by name and does not restate the rule.
- `overlay_logs.py` beyond its column lists; it reads rows and times nothing.
- The replay-press-schedule plan line 33 and the player-limits plan's design point 5, read only through the exits file's quotes.
- The branch's C++ tests and their check on `end_at_lead_ms`: F1's.
