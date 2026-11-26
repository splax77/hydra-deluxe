# Verify V11: F5-main-03 to F5-main-10

Task RTA-V11, session 75aa6e2a, agent ad034e609a9b16275. Ref: main, f70b623ac, read only with `git show` and `git grep`. Every claim below is "by reading" unless it says otherwise. Nothing was run.

Paths. The finder wrote bare names. At f70b623ac the files are `tools/ch_probe/experiments/play_chart.py`, `tools/ch_probe/experiments/live.py`, `tools/ch_probe/input_driver.py`, `tools/ch_mcp/agent/press_schedule.ts`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/bot_run.py` and `tools/replay_schedule.cpp`. There is no `tools/ch_mcp/play_chart.py` or `tools/ch_mcp/live.py`. Every line number the finder gave for these files matched, unless a block says otherwise.

Scope. Launch tools are out of scope. The one row about a red or kick pad carrying a cymbal flag (the lefty flip case) is marked out of scope below and not verified. No side notes in this batch.

## F5-main-03 (C26): `no_frame_in_band` has two meanings

Verdict: **holds with changes.**

Homes, all found.
- The picker sets the flag at `press_schedule.ts:839-845`. The comment there reads "This frame is past the band, or before it with the next one past it: no frame lands inside." The event carries it at `:1061`. The file header says at 103-104 that it is "true when no frame could land in its band and it took the fallback frame".
- The player's `Press.no_frame_in_band` is at `play_chart.py:187`. It is set at 475 (docstring), 584-585 and 602-604, and cleared at 548 and 588.
- The join is at `play_chart.py:1299`: `no_frame = bool(event["no_frame_in_band"]) or part.no_frame_in_band`. It writes the one word `NOTE_NO_FRAME_IN_BAND` (`kit_tools.py:813`) into the row note.
- The code says so itself. `kit_tools.py:810-812` reads "the event's no_frame_in_band, or the player's own when a read end left the band empty (play_chart.retime_from_end)". So the two meanings sharing one word is stated in the code, not found by inference.

What each answers, from the code's own comments.
- The picker's flag answers "did the frame grid skip this press's band, so it took the fallback frame". That is the TS header, lines 43-48.
- The player's flag answers "did the read end leave this press's band empty, so it went out with no band aimed at a window edge". That is the docstring at `play_chart.py:169-172`.
- The two are different questions feeding one word.

Where the finder's table is wrong or overstated.
1. Row 2 says that when the player sends no band, the picker's flag is "false". That is only the usual case. With no band, `bandOf` (`press_schedule.ts:307-312`) uses the window as the band. The picker then sets its own flag at 839-845 if the frames straddle that window or land past it. The two flags are independent, so row 2 should read "usually false", and row 3 ("Both") is a real case.
2. The finder quotes the player's docstring as covering one cause: the press's own end lies before the window's front edge. The player sets the flag from two places. `moved_band` (`play_chart.py:598-604`) also sets it when a strict band would start at or past the window's back edge. The docstring (169-172) names only the first cause. The finder lists lines 602-604 as a setter but not the second cause.
3. `play_chart.py:475` says a third thing about the flag: "the note is hit and paid without Star Power". The flag is also used as a consequence note, beyond "no band".
4. The picker also puts a dropped head's flag on its drop event, because the flag is set at 843 before the drop at 846-849. Header 46-48 says "dropped ... and its event says no_frame_in_band". A later group dropped for its head or window carries `false`, because that branch (828-836) never sets it.

Splits, each its own line.
- Split A: one row-note word, `no_frame_in_band`, is written for two different events (picker found no frame in the band; player sent no band). Input where they differ: a press the player sent with no band whose window the frames do reach (word shown, picker flag false), against a press with a band the grid straddles (word shown, player flag false).

Open: none. Whether the two can both be true in a real run needs a run, so it is "open: needs a live kit run" and is not claimed.

Quote check. The docstring quote at `play_chart.py:169-171` is word for word. The comment quotes at `press_schedule.ts:839-845` and `kit_tools.py:810-812` are word for word.

## F5-main-04 (C27): when a press is dropped for being past its window

Verdict: **holds.**

Homes, all found.
- Kit route head: `press_schedule.ts:846-849` (`now > e.window.to_ms`). Later group: `832-835`, the same test on its own window. A head's later groups are dropped with it at `821-824`, and held back while the head is unsettled at `797-803`.
- Keys route: `play_chart.py:937-940`, `dropped = (sends and chord.window_to_ms is not None and raw_ms > chord.window_to_ms)`. The comment at 825-829 and 933-936 cites "design point 5" of the player-freak-fixes plan. `raw_ms` is the raw clock read that sent the message (`live.wait_until` returns `C.s_to_ms(raw)`, `live.py:179`).
- Window edge owner: `tools/replay_schedule.cpp:248-250`. The comment is "TM-27: a judge time equal to either edge is inside." The window is written at 1068-1069.
- No third home found. I grepped `window_to_ms` and `window` across `kit.ts`, `kit_tools.py`, `game_tools.py` and `play_chart.py`. The old `kit.ts` press handler has no window check.

What each asks. The kit route asks about a predicted judge time (clock plus two median steps, `press_schedule.ts:747`). The keys route asks about the clock it already read, because the keys route adds no judge delay (`play_chart.py:804-805`: "nobody has measured when the game judges a key press"). Both answer "is this press already too late for its chord's window".

Table rows recomputed, all hold. A time exactly on the back edge: kit `>` is false, keys `>` is false, so inside on both. No window (a probe): kit tests `e.window !== null`, keys tests `is not None`, so never dropped on both. A later group: kit checks its own window at 832; keys judges the whole message on the head's window and sends later groups on later reads with no check (`play_chart.py:956-962`). A dropped head: kit drops its later groups; keys drops the whole message (947-948). The keys route never checks the front edge; the kit's `allowed` does (`press_schedule.ts:294-296, 328-334`).

Splits, each its own line.
- Split A: the late-edge test on later groups. Kit route tests each later group's own window; keys route tests none. Input where they differ: a later group read after the window's back edge while its head was sent in time (kit drops it, keys sends it).
- Split B: what the time is. Kit route tests clock plus two steps; keys route tests the raw clock. Input where they differ: a clock read at `to_ms` minus one step (kit predicts past the edge and drops, keys sends).

D319 Q8 quote check. The finder quotes "One frame (Recommended)" and "as one constant the schedule and the player both read". Both are in `docs/audit/2026-10-03-fix-decisions.md:1841`, word for word, and the entry is item 3 of D319. The finder's "no one-frame constant found" holds: I grepped `kFrame`, `frame_ms`, `kLateFrames`, `one frame` and `frame` in `src/core`, `tools/replay_schedule.cpp` and `tools/replay_schedule.h`. The only frame text in the C++ schedule is `replay_schedule.cpp:23-24`, "to be judged then is the player's question, from the frame step it measures, because the frame length is a game setting", and `replay_schedule.h:12`. The kit route's lateness is two measured steps, the keys route's is none. Neither is "one frame".

## F5-main-05 (C28): order inside a chord, and who puts a later group down

Verdict: **holds with changes.**

Homes, all found.
- Kit route: `press_schedule.ts:797-803, 828-836`. A later group waits while `head.outcome === null` or `frame <= head.downFrame`; the comment at 829-831 is quoted word for word. Order inside one frame is `byPlan` (`:490-492`, `at_ms` then `seq`).
- Older kit handler: `kit.ts:545-643`. A later group goes down when `f > before.downFrame` (623-624). It checks no pad and no window. The comment at 520-523 and 545-548 says the same rule.
- Keys route: `play_chart.py:956-962`, each later group "on the first clock read after the group before it was sent, never in the same read". No frame, no window check, no pad tracking.
- Matching: `press_messages`, `play_chart.py:610-631`, matches a later press to its head by chord index and `follows`.
- Engine: `replay_schedule.cpp:829-832` ("A later group goes down the frame after the group before it, so the game scores the gems in the groups' order (SC-38 ...)"); `add_groups` writes `group` and `follows` (845-846), and they are emitted at 1065-1066. No frame rule is in `src/core`.

Where the finder is overstated.
1. The finder says "SC-38 holds the rule in the docs." SC-38 (`docs/clone-hero/06-scoring.md:113`, "Gems pressed in one frame are scored in the game's order, not Hydra's") records that gems pressed in one frame are scored in the game's own order. I read the whole entry. Nothing in it says a later group goes down the frame after the group before it. Its Ruling line says "the open point is the auto-player's press order". The C++ comment (831), the TS comment (829-831) and the `kit.ts` comment (522-523) each cite SC-38 for the frame-after rule, so the rule is written in three code comments and not on the page they cite.
2. "Three homes of one timing rule" is four places that act on it: the TS step, the older kit handler, the keys route, and the C++ that writes `group`/`follows`. The finder's table lists the first three and names the C++ as the engine's part, so this is a count, not a wrong row.
3. The table's row "Old press handler: a later group's pad still held, not checked (waits a tick)" is right that no pad is checked. "Waits a tick" does not describe it; the handler writes the next group on the first tick whose frame is past the previous group's down frame, pad held or not.

Table rows recomputed. Kit later group earliest: the first frame after the head's down frame (`frame <= head.downFrame` continues). Old handler: the frame after the group before it (by chain, not the head). Keys: the next clock read. Pad still held: kit continues at 854 and the group is dropped if its prediction passes its window; the old handler and keys do not look. Head dropped: kit drops later groups (821-824). Head skipped at start: kit skips them (`skipAtLoad`, 995-1002); keys skips the whole message because `first_note_index` works on the head's time (`play_chart.py:875`).

Splits, each its own line.
- Split A: kit route puts a later group down a frame after the previous group; keys route sends it on the next clock read, with no frame at all. Input where they differ: two groups of one chord (the keys route's second send can come inside the same game frame as the first).
- Split B: pad-held handling of a later group. Kit route (new scheduler) waits for a free pad and drops past the window; the older kit handler and the keys route do not check. Input where they differ: a later group on a pad a still-held earlier press has not lifted.
- Reachability of the older handler: `play_chart.py:809-812` says only the stall harness loop case hands in the kit press; the older handler is also reachable through `kit_tools.py` `press_items` (1473-1496). I did not trace whether any live run reaches it with a `then` list; that is "open: needs a trace of the ch_kit_press tool's callers".

SC-38 text itself: not a user quote. No user quote in this candidate.

## F5-main-06 (C29): a pad that is still down (same-pad busy rule)

Verdict: **holds with changes.**

Homes, all found.
- `press_schedule.ts:761-776` (a pad lifted on this frame is added to `busy`) and `:854` (`this.held.has(el.id) || busy.has(el.id)` stops the press). Also `873` adds each pad written this frame to `busy`.
- `kit_tools.py:97`, `KIT_HOLD_FRAMES = 2`, comment "the user's answer to the plan's question 2, 2026-10-30". It reaches the TS as `hold_frames` (`play_message`, `:870`), and the TS lifts at `frame >= downFrame + holdFrames` (767).
- Engine neighbour: `src/core/pad_order.h`, `same_pad` and `hit_before`. The header says it answers "which earlier notes a press on a chord's pads has to hit first" and that "the game's lane bit is its pad, so lane_bit (core/model.h) answers this". That is a different question from the hold, with the same pad partition. Not a split.
- I grepped `hold_frames`, `KIT_HOLD`, `busy` in `tools/replay_schedule.cpp`: no match. The C++ schedule knows nothing of hold frames, as the finder says.

Where the finder is wrong or missed something.
1. The finder says "No D-number found" and treats the 2 as having no recorded user answer. Session card `docs/sessions/2026-10-31-a5f17ca5.md:20` records the user's choice: `chose "2 frames (Recommended)" to "How many game frames is each pad held down? ..."`. That is the user's own chosen label (a card quote, not a filed ruling). The finder did not search the cards for it.
2. Otherwise the table is right. Recomputed: a press on frame f holds through f and f+1, lifts on f+2 (`frame >= f+2`), and a new press on that pad can go on f+3, because the lifted pad is `busy` for frame f+2. The 0.76 ms at multiplier 4 figure is in card `docs/sessions/2026-11-22-7ff4eef0.md:34`.

Splits. None found by reading. The schedule can ask for two presses on one pad closer than 3 frames; the kit route then waits and may drop at the window. The schedule's `far_press_refusal` and `pad_order.h` use chart order on a pad, not frames. Whether any real chart has same-pad chords closer than the hold is not shown by reading ("open: needs a chart and a run").

K3 note: the number has a user choice on a card (a5f17ca5) and no filed ruling.

## F5-main-07 (C30): start lead, stall, jump back

Verdict: **holds with changes.**

Homes, all found.
- `live.py:188` `START_LEAD_MS = 150.0`; `first_note_index` (191-199) uses `notes_ms[i] < clock_ms + START_LEAD_MS`. The TS `skipAtLoad` (`press_schedule.ts:978-1005`) breaks on `!(at_ms < clockMs + startLeadMs)`. Both use `<`.
- `live.py:61` `STALL_S = 5.0`, `:65` `JUMP_BACK_S = 1.0`, `StoppedCheck` (76-99) with `raw_s < last - JUMP_BACK_S` and `now - last_move > STALL_S`. The TS `stopFor` (953-969) has `clockMs < lastClock - jumpBackMs` and `wallMs - lastMove > stallMs`, and its comment says "in live.StoppedCheck's order".
- Values reach the TS in the play message at `play_chart.py:1161-1163` from `live.START_LEAD_MS`, `live.STALL_S`, `live.JUMP_BACK_S`. So the numbers are one copy; the tests are two copies.
- `kit.ts:1294-1312` is the stall timer for a game that stops sending frames; the test is `quiet >= p.stallMs` (1303). The cap is `>=` in both (`press_schedule.ts:954`, `play_chart.py:867`).
- I grepped `STALL_S`, `stall_ms`, `JUMP_BACK`, `jump_back`, `START_LEAD` and `start_lead` across `tools/`. The other users are `stall_harness.py` and test files.

Where the finder is wrong.
1. "Rulings: none for 150, 5 or 1." The decision log has a line that names two of them. `docs/audit/2026-10-03-fix-decisions.md:206-213` is the phase 7 plan's "Test limits" block, copied word for word. Line 213 reads "The probe's 5 s stall, 150 ms start lead, 2 ms play_chart lead, and the 1e-6 ms window tolerance", under "These numbers are already decided". It is a list of limits a test may use, not a question to the user and not a filed ruling. It does not mention the 1 s jump back. The finder's grep missed it. Whether it counts as the user's decision is not mine to say. No user quote is in it.
2. History checks out: `git log -S` finds all three constants first added in commit `ae03930c1` (2026-10-04, "Probe helpers: one wait loop, start cursor, hit offset and window tolerance in live.py; six old diagnostics deleted").

Table rows recomputed, all hold. Press exactly 150 ms ahead: kept by both (`<`). Clock stalled exactly 5.000 s: not frozen (`>`) on both. Clock falls back exactly 1.000 s: not a jump (`<` against `last - 1.0`) on both. No frame at all for exactly `stall_ms`: stopped by the timer (`>=`); this is a different situation (no frames, against frames with a held clock), and the finder lists it as a row, not as a split.

Splits, each its own line.
- Split A: the same stop checks written twice (`live.StoppedCheck` in Python; `stopFor` in TS) with the numbers shared. Boundary values agree today; no input found where they differ.
- Split B (edge): the stall limit gives `>` for a held clock and `>=` for a silent game. They answer two different questions ("the clock held still while frames came" and "no frame came"), so they are not shown to be one question.
- Sampling: the first press skip is computed from the first raw clock read on the keys route and from the first frame's clock on the kit route. The two reads differ by up to a frame; I found no input beyond "a press within one frame of the 150 ms edge" where it matters.

## F5-main-08 (C31): run cap, score read delay, keys-route waits

Verdict: **holds with changes.**

Homes, all found.
- Cap: `play_chart.py:131` `RUN_CAP_S = 240.0`, comment 128-130 "The 240 s is an engineering choice; no ruling sets it." `bot_run.py:432-436` `run_cap_s` is the song plus `POLL_CAP_EXTRA_S` (`bot_run.py:67`, 60.0). `game_tools.py:167-171` `cap_for_end` ("Every run cap the server picks comes through here"). `game_tools.py:1290` prints `RUN_CAP_S` when no cap is given.
- Aliases: `sp_watch.py:62` `RUN_CAP_S = play_chart.RUN_CAP_S`. `sp_tools.py:207-208` also reads `sp_watch.RUN_CAP_S` when no song folder is given. The finder named the alias but not this second user (an extra home for the 240 s).
- Score delay: `play_chart.py:126` `SCORE_READ_DELAY_S = 0.005`, comment "an engineering choice; no rule or ruling names it". Keys route sleeps it at 991. Kit route sends `score_delay_ms` (`play_chart.py:1161`); the TS reads on the first frame at least that long after the release (`press_schedule.ts:882`: `wallMs >= upMs + scoreDelayMs`), and only after the judge time is read (`s.judgedMs !== null`).
- Keys waits: `live.py:149-151`, `_SPIN_WITHIN_S 0.04`, `_WAKE_BEFORE_S 0.03`, `_MAX_SLEEP_S 0.5`. I grepped the decision log and the rulings folder for them and for the score delay: no ruling found.
- The `play_chart.main` run passes no cap (`play_chart.py:1529, 1585` default `RUN_CAP_S`), so it runs on 240 s.

K6 (the finder's one K6). Confirmed: D272 item 3 is at `docs/audit/2026-10-03-fix-decisions.md:1256`, and reads "On the four menu numbers and the run cap, the user chose "Use them (Recommended)": ... and the run cap of song length plus `bot_run.POLL_CAP_EXTRA_S` (60 s) when the folder is known, else 240 s." So the comment at `play_chart.py:128-130` ("no ruling sets it") is contradicted by a decision-log line that names the 240 s. The quoted words are word for word in the file. They cover the cap only (the 60 s and the 240 s). They do not cover the score delay or the keys waits. Two corrections: the finder's kind label K6 fits loosely (the comment denies a ruling; K6 in the plan is a comment naming an owner that is gone), and D272 is a decision-log line, not a line under `## Confirmed`.

Table rows recomputed, all hold. Folder known: song length + 60 s. No folder: 240 s whatever the song length. A song over 240 s with no folder stops at "cap". A kit-route delay shorter than one frame reads on the first frame at or after the delay.

Splits. None. There is one cap rule with two branches, both chosen by D272 item 3. The kit route's score read waits for a frame while the keys route sleeps 5 ms; that is a different mechanism, not a different answer to one question, and the finder lists it as a row.

## F5-main-09 (C32): pad maps and pad strengths

Verdict: **holds with changes.**

Homes, all found (five tables).
1. `play_chart.py:137-146` `_KEY_FOR_PAD`, keyed by (color word, cymbal). Used at 356 and 379.
2. `input_driver.py` `Lane` (47-59), `DEFAULT_BINDINGS`, `LANE_NAMES` (81-85). Green is 0, kick is 4.
3. `kit_tools.py:154-165` `KIT_ELEMENTS`, `lane_element` (203-205) finds the element with `Lane(lane).name.lower()`, so the two tables agree only by spelling.
4. `game_tools.py:205-210` `_LANE_WORDS`.
5. Engine: `src/core/model.h:56` `NoteColor` (Kick 1 to Green 5), `model.cpp:18-21` `allows_cymbals` (yellow, blue, green), `model.cpp:108-117` `lane_bit`, `color_str` (model.cpp:23). The player reads the words the engine writes (`replay_schedule.cpp:365-372`, with `cymbal` from `replay.cpp:141`, `ordering[k].is_cymbal()`).
- I grepped `GREEN_CYMBAL`, `green_cymbal`, `Tom3` and `Cymbal3` across `tools` and `src`: no sixth table found.

Table rows.
- (Yellow, Blue, Green) with cymbal true or false give one Lane each, and match `allows_cymbals`. Holds.
- ("Red", True) or ("Kick", True): **out of scope** (red or kick pad carrying a cymbal flag, the lefty flip case). Not verified.
- 2x kick: `lane_bit` gives 0x1 for any kick note; `_KEY_FOR_PAD` has only ("Kick", False), and the comment at 133-136 says a 2x kick is the kick pad. Holds. (The finder's note that the schedule writes `cymbal` from `is_cymbal()` for a kick is part of the out-of-scope row.)

Strengths. `kit_tools.py:268-296` `pad_axis`, whose docstring says "the one home of the strengths". Recomputed: none or accent gives 0.5 + 127/254 = 1.0; a ghost gives 0.5 + (threshold-1)/254 for threshold 1 to 127; a missing, 0 or over-127 threshold raises `ValueError`; an unknown word raises `ValueError`. All hold. `engine.py:205` `dyn_threshold` reads the game's threshold, and `with_axes` (`play_chart.py:642-657`) reads it only when a pressed gem is a ghost. SC-13 (`06-scoring.md:155`) says "Hydra: no owner: Hydra has no velocity or threshold". SC-14 says "Ruling: open split: see questions page Q-51". Both quotes are in the file word for word.

Splits.
- Split A: the lane numbering. `Lane` has Green 0 and Kick 4; `NoteColor` has Kick 1 and Green 5. Both are "which pad", with different numbers, joined only through `_KEY_FOR_PAD` and spelling in `lane_element`. No input found where the answers differ for in-scope pads.
- Split B (strengths): Hydra's engine pays no dynamics difference from a press (SC-14), while `pad_axis` copies the game's bot and MIDI handler strengths. The finder only noted this, correctly, as an open split in SC-14, and it is not a pad-map split.

## F5-main-10 (C33): refusals the player makes at load

Verdict: **holds with changes.**

Homes, all found.
- `play_chart.py:291-384` `load_schedule`. The reads refusal is at 369-371: "chord N reads the end of N activations; play_chords reads one". Missing-key refusal: `_Fields.__getitem__` (275-279), class text 262-267 "never read with a default (D318 item 2)".
- `game_tools.py:418-439` `chords_to_play`, `455-508` `path_index_refusal` and `song_speed_refusal`.
- `press_schedule.ts:344-462` `readEntry`; `kit_tools.py` `play_entry`.
- C++: `replay_schedule.cpp:754` pushes one read per (activation, chord) into `chord_list[x]["reads"]`. The set `read_chords` (718-722) is per activation, so one activation never gives one chord two reads. A chord that is the read chord of two activations gets two entries. I grepped `reads` and `more than one` in the file: nothing in `replay_schedule.cpp` refuses it. The TS keys retimes by chord id (`retimedReads`, 946; `retime(readAfter)`, 907).

Where the finder is overstated or incomplete.
1. The reads-refusal claim is a mechanism, true by reading. Whether a real chart gives one chord two reads is not shown: "open: needs a chart where one chord is the read chord of two activations". The finder does not claim it happens, but nothing in the report shows it can.
2. The speed default has a second, opposite reading of the same key that the finder did not list. `load_schedule` reads `doc["speed_percent"]` with no default at `play_chart.py:330`, inside the infeasible-squeeze message, so a file with an infeasible squeeze and no `speed_percent` is refused for the missing key. `song_speed_refusal` (`game_tools.py:497`) reads `doc.get(SCHEDULE_SPEED_KEY, UNRECORDED_SCHEDULE_SPEED)` with a default of 100.
3. The engine already has the number: `UNRECORDED_SCHEDULE_SPEED = 100` (`game_tools.py:482`) copies `kNormalSpeedPercent = 100` (`src/core/model.h:133`), which the code's own comment (479-481) names. `GAME_DEFAULT_SONG_SPEED = 100` (486) is a second copy of it in the same file.
4. Commit: `610f8d60b`, 2026-11-25, "ch_run_chart and ch_play_chart refuse a schedule made at another song speed than the game's", task speed-run-T3. Its body says a schedule with none "counts as 100, the speed hydra_replay made it at". Confirmed. No user words about the default appear in the commit.

D318 item 2 quote check. The finder's "Stop the run" and "refuse a score file that lacks a key the play depends on" are in `docs/audit/2026-10-03-fix-decisions.md:1833` word for word: "(a) stop the run on a reply that lacks what was asked for, and refuse a score file that lacks a key the play depends on", and "The user chose "Stop the run (Recommended)", which is (a)." The choice covers a reply or a score file lacking a key. It does not say a missing `speed_percent` is refused or defaulted; that key did not exist when the answer was given.

Table rows recomputed, all hold. `refusals` not empty, an infeasible squeeze, a null `song_length_ms`, empty `chords`, a chord with no gems, and a press naming a missing chord or gem each raise `ValueError` (`play_chart.py:300-352`). A chord with two reads raises (369-371), Python only. A press with an empty `gems` list passes (`any(...)` over an empty list is false).

Splits, each its own line.
- Split A: reads per chord. C++ writes a list (`reads` can hold two); Python refuses a list of two. Input where they differ: a chord read for two activations.
- Split B: missing `speed_percent`. `song_speed_refusal` reads it with a default of 100; `load_schedule` line 330 reads it with no default. Input where they differ: a schedule file with no `speed_percent` (the first plays at 100; the second refuses when a squeeze is infeasible).
- Duplicate: the 100 default is a second copy of `kNormalSpeedPercent`, and the same file holds a third (`GAME_DEFAULT_SONG_SPEED`). No input found where they differ.

## Count

Verdicts: 8 (F5-main-03, -04, -05, -06, -07, -08, -09, -10). No side notes in this batch.
