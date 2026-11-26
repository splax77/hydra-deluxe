69 rows (23 candidate rows, 29 split rows, 17 side-note rows) covering the 23 candidate ids of family F5 (F5-main-01..11, F5-branch-01..04, F5-wave2-01..08).

### L-F5-001
- Source: F5-main-01, verifier V10
- Ref: main
- Kind: K4, or K3 for the number itself (the finder's wording; the verifier did not change it)
- Verdict: holds
- What: The kit route judges each press two frame steps after its write (JUDGE_FRAMES = 2), the keys route adds no judge delay, and no engine owner or ruling sets the 2.
- Homes: tools/ch_mcp/agent/press_schedule.ts:224 (the constant), used at :747 and :755; tools/ch_mcp/agent/press_schedule.ts:228-252 (the step median, fed at :741-743); tools/ch_probe/experiments/play_chart.py:804-805 (keys route, no judge delay). Engine owner: none (V10 says so, citing docs/clone-hero/07-internals.md:863, IN-93).
- Differ at: The keys route's judge delay is 0 steps; the kit route's is two measured frame steps.
- Changes: none. The verifier adds that the finder's "no ruling" claim is true by its own search.
- Words: none found. V10 searched docs/audit/2026-10-03-fix-decisions.md and docs/agents/rulings/ for JUDGE_FRAMES, IN-93, predicted judge and nearest; no ruling names it. docs/clone-hero/07-internals.md:863 (IN-93) is a Clone Hero page entry with "Ruling: none needed", not a user ruling.
- Open: needs a live run on the keys route to settle whether a key press is judged one frame late.
- Engine pay home: no

### L-F5-002
- Source: F5-main-01 split 1, verifier V10
- Ref: main
- Kind: K4, or K3 for the number itself
- Verdict: holds
- What: Both routes answer "how long after a write is a press judged", and they give different answers: two frame steps on the kit route, zero on the keys route.
- Homes: tools/ch_mcp/agent/press_schedule.ts:747 and :755 (kit route); tools/ch_probe/experiments/play_chart.py:804-805 (keys route: "nobody has measured when the game judges a key press").
- Differ at: A kit-route press written on a frame is judged two steps later; on the keys route the judge delay is 0.
- Changes: none (V10 gives no separate verdict; it says the finder's own line stands).
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-003
- Source: F5-main-02, verifier V10
- Ref: main
- Kind: K3 (the finder: "a possible conflict with a ruling's words; the finder does not decide which")
- Verdict: holds with changes
- What: The kit route sends a press on the frame whose predicted judge time (clock plus two steps) is nearest its at_ms, so a press can go down while the clock is still before at_ms; the keys route fires on the first clock read at or past its judge target.
- Homes: tools/ch_mcp/agent/press_schedule.ts:38-48 (contract text), :294-334 (inWindow, beforeBand, inBand, bandOf, distance, allowed), :746-748 (prediction), :838-853 (fire rule); commit aa21971da (2026-11-22, task SQT-T2, session 7ff4eef0) introduced the nearest-frame rule; tools/ch_probe/experiments/play_chart.py:803-804 (keys route).
- Differ at: At a frame whose clock is one step before at_ms, the kit route fires now (the predicted judge time at at_ms + one step is nearer than at_ms + two steps), while the filed ruling's first-frame rule waits for the next frame. The keys route waits.
- Changes: The finder set the rule against D339 item 5 only. V10 found the filed ruling at docs/agents/rulings/clone-hero.md:21 is the stronger source and says the same thing in the user's words. V10 notes that "with no offset added back" is D339's wording, not the user's question.
- Words: docs/agents/rulings/clone-hero.md:21, under "## Confirmed": yes. Covers the first-frame rule: chose "Fire at the schedule time (Recommended)" to "In the new design a press goes down on the first frame whose clock is at or past its time. At about 330 frames a second that is up to 3 ms later, about 1.5 ms on average. Nothing on a screen changes." (session 07d9b035, dated 2026-11-12). Also docs/audit/2026-10-03-fix-decisions.md:1967 (D339 item 5, the finder's quote): decision log, not under Confirmed. D341 and D342 (lines 1981 and 1983) do not touch which frame. Cards 2026-11-22-7ff4eef0 and 2026-11-22-1390758e, "The user's words" sections: nothing on the pick (card quotes, not rulings). No record that the user approved the nearest-frame rule.
- Open: needs a live press log to show whether a press goes down before the clock reaches at_ms in a real run (V10 did not look at one).
- Engine pay home: no

### L-F5-004
- Source: F5-main-02 split 1, verifier V10
- Ref: main
- Kind: K3
- Verdict: holds
- What: The filed ruling and the code disagree on which frame a press goes down on: the ruling says the first frame whose clock is at or past the time, and the code picks the frame whose predicted judge time is nearest at_ms.
- Homes: docs/agents/rulings/clone-hero.md:21 (the ruling); tools/ch_mcp/agent/press_schedule.ts:838-853 (the fire rule).
- Differ at: One step before at_ms: the ruling waits, the code fires.
- Changes: No separate verdict is given. V10 says which side is meant is for the user, because the ruling does not say whether its "clock" means the clock read or the judge time.
- Words: docs/agents/rulings/clone-hero.md:21, under "## Confirmed": yes. Covers "on the first frame whose clock is at or past its time" (see L-F5-003).
- Open: none.
- Engine pay home: no

### L-F5-005
- Source: F5-main-02 split 2, verifier V10
- Ref: main
- Kind: K3
- Verdict: holds
- What: The keys route and the kit route answer the same question (which read or frame a press goes down on) in two ways: the keys route fires on the first clock read at or past its judge target, and the kit route fires on the nearest predicted frame.
- Homes: tools/ch_probe/experiments/play_chart.py:803-804 (keys route); tools/ch_mcp/agent/press_schedule.ts:838-853 (kit route).
- Differ at: The same as L-F5-003: one step before at_ms, the keys route waits and the kit route fires.
- Changes: No separate verdict is given. V10 says the keys route's wording matches the ruling's.
- Words: docs/agents/rulings/clone-hero.md:21 (see L-F5-003).
- Open: none.
- Engine pay home: no

### L-F5-006
- Source: F5-main-03, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds with changes
- What: One row-note word, no_frame_in_band, is written for two different events: the picker found no frame in the press's band, or the player sent the press with no band because a read end left its band empty.
- Homes: tools/ch_mcp/agent/press_schedule.ts:839-845 (picker flag and its comment), :1061 (event field), header 43-48 and 103-104; tools/ch_probe/experiments/play_chart.py:187 (Press flag), 167-172 (docstring), 475, 584-585, 602-604 (setters), 548 and 588 (clears), 1299 (join); tools/ch_mcp/kit_tools.py:810-813 (comment and NOTE_NO_FRAME_IN_BAND). Engine owner: none.
- Differ at: A press the player sent with no band, whose window the frames do reach, shows the word with the picker's flag false. A press with a band the grid straddles shows the word with the player's flag false.
- Changes: (1) The finder's row 2 says the picker's flag is "false" when no band is sent; V11 says that is usually false. With no band the picker uses the window as the band and sets its own flag if frames straddle it or land past it, so "both" is a real case. (2) The player also sets the flag in moved_band (play_chart.py:598-604), when a strict band would start at or past the window's back edge; the docstring at 169-172 names only one cause. (3) play_chart.py:475 says the flag also marks a note "hit and paid without Star Power". (4) The picker puts a dropped head's flag on its drop event (set at 843, before the drop at 846-849); a later group dropped for its head or window carries false.
- Words: none. V11 checked code comments and a docstring only (play_chart.py:169-171, press_schedule.ts:839-845, kit_tools.py:810-812, quoted word for word); no user quote or ruling.
- Open: needs a live kit run to show whether both causes can be true in one real run.
- Engine pay home: no

### L-F5-007
- Source: F5-main-03 split 1, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: The one word covers two meanings: the picker's flag says the frame grid skipped the band, and the player's flag says the read end left the band empty.
- Homes: the same as L-F5-006.
- Differ at: The same two cases as L-F5-006.
- Changes: No separate verdict is given; V11 lists it as its own split line.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-008
- Source: F5-main-04, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: A press is dropped for arriving past its window's back edge: the kit route tests a predicted judge time (clock plus two steps) against the window of the head and of each later group, and the keys route tests the raw clock read against the head's window only.
- Homes: tools/ch_mcp/agent/press_schedule.ts:846-849 (head), 832-835 (later group), 821-824 (later groups dropped with their head), 797-803 (held back); tools/ch_probe/experiments/play_chart.py:937-940 (keys route drop test), 825-829 and 933-936 (comments citing "design point 5" of the player-freak-fixes plan); tools/ch_probe/experiments/live.py:179 (the raw read); tools/replay_schedule.cpp:248-250 (window edge, "TM-27: a judge time equal to either edge is inside"). No third home (V11 grepped window_to_ms and window).
- Differ at: See splits 1 and 2 (L-F5-009 and L-F5-010). A time exactly on the back edge is inside on both routes.
- Changes: none.
- Words: docs/audit/2026-10-03-fix-decisions.md:1841 (D319 item 3): the finder's quotes "One frame (Recommended)" and "as one constant the schedule and the player both read" are word for word. Decision log, not under Confirmed. V11 found the finder's "no one-frame constant" holds (none in src/core, tools/replay_schedule.cpp or tools/replay_schedule.h). The plan that "design point 5" cites was not checked by the verifier.
- Open: none.
- Engine pay home: no

### L-F5-009
- Source: F5-main-04 split 1, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: The late-edge test on later groups differs: the kit route tests each later group against its own window, and the keys route tests no later group.
- Homes: tools/ch_mcp/agent/press_schedule.ts:832-835; tools/ch_probe/experiments/play_chart.py:956-962.
- Differ at: A later group read after the window's back edge while its head was sent in time: the kit route drops it, the keys route sends it.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-010
- Source: F5-main-04 split 2, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: The time each route tests differs: the kit route tests clock plus two steps, and the keys route tests the raw clock read.
- Homes: tools/ch_mcp/agent/press_schedule.ts:846-849 (with the prediction at :747); tools/ch_probe/experiments/play_chart.py:937-940.
- Differ at: A clock read at the back edge minus one step: the kit route predicts past the edge and drops the press; the keys route sends it.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-011
- Source: F5-main-05, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds with changes
- What: Three places time a later group in a chord (the kit route, the older kit handler, and the keys route), and each uses its own frame rule: the frame after the head, the frame after the group before it, or the next clock read.
- Homes: tools/ch_mcp/agent/press_schedule.ts:797-803, 828-836 (comment 829-831), 490-492 (byPlan order); tools/ch_mcp/agent/kit.ts:545-643 (older handler, test at 623-624; comments 520-523 and 545-548); tools/ch_probe/experiments/play_chart.py:956-962 (keys route), 610-631 (press_messages matching); tools/replay_schedule.cpp:829-832 (comment), 845-846 (add_groups writes group and follows), 1065-1066 (emitted). No frame rule is in src/core.
- Differ at: Two groups of one chord: the kit route puts the later group down a frame after its head, and the keys route's second send can land in the same game frame as the first. See L-F5-012 and L-F5-013.
- Changes: (1) docs/clone-hero/06-scoring.md:113 (SC-38) does not say a later group goes down the frame after the group before it. It says gems pressed in one frame are scored in the game's order, and its Ruling line says "the open point is the auto-player's press order". The frame-after rule sits in three code comments (tools/replay_schedule.cpp:831, press_schedule.ts:829-831, kit.ts:522-523) that cite SC-38. (2) "Three homes" is four places counting the C++ that writes group and follows. (3) The older handler does not "wait a tick": it writes the next group on the first tick whose frame is past the previous group's down frame, pad held or not.
- Words: docs/clone-hero/06-scoring.md:113 (SC-38): a Clone Hero page entry, not a user quote and not a ruling. No user quote in this candidate.
- Open: open: needs a trace of the ch_kit_press tool's callers (whether any live run reaches the older handler).
- Engine pay home: no

### L-F5-012
- Source: F5-main-05 split 1, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: The kit route puts a later group down a frame after the previous group, and the keys route sends it on the next clock read with no frame at all.
- Homes: tools/ch_mcp/agent/press_schedule.ts:797-836; tools/ch_probe/experiments/play_chart.py:956-962.
- Differ at: Two groups of one chord: the keys route's second send can land in the same game frame as the first.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-013
- Source: F5-main-05 split 2, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: A later group on a pad that an earlier press still holds is handled differently: the kit route waits for a free pad and drops the group past its window, while the older kit handler and the keys route do not check the pad.
- Homes: tools/ch_mcp/agent/press_schedule.ts:797-803 and 854 (kit route); tools/ch_mcp/agent/kit.ts:545-643 (older handler); tools/ch_probe/experiments/play_chart.py:956-962 (keys route).
- Differ at: A later group on a pad that an earlier still-held press has not lifted.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-014
- Source: F5-main-06, verifier V11
- Ref: main
- Kind: K4 or K3
- Verdict: holds with changes
- What: The kit route keeps a pad busy for two game frames after each press (KIT_HOLD_FRAMES = 2), and the engine's schedule has no hold rule, so it can ask for two presses on one pad closer together than the pad can be pressed again.
- Homes: tools/ch_mcp/agent/press_schedule.ts:761-776 (the lift), :854 (the stop), :873 (busy); tools/ch_mcp/agent/press_schedule.ts:767 (lift at frame >= downFrame + holdFrames); tools/ch_mcp/kit_tools.py:97 (KIT_HOLD_FRAMES, comment "the user's answer to the plan's question 2, 2026-10-30"); src/core/pad_order.h (same_pad and hit_before: a different question, same pad partition). No hold rule in tools/replay_schedule.cpp (V11 grepped hold_frames, KIT_HOLD and busy).
- Differ at: none shown (V11 found no split by reading).
- Changes: (1) The finder's "no D-number found" is incomplete: card docs/sessions/2026-10-31-a5f17ca5.md:20 records the user choosing "2 frames (Recommended)" for "How many game frames is each pad held down? ...". That is a card quote, not a filed ruling. (2) Otherwise the table holds.
- Words: docs/sessions/2026-10-31-a5f17ca5.md:20 (card, not a filed ruling, not under Confirmed): chose "2 frames (Recommended)" to "How many game frames is each pad held down? ...". The plan question cited in kit_tools.py:97 was not checked by V11.
- Open: needs a real chart and a run to show whether any real chart has same-pad chords closer than the hold.
- Engine pay home: no

### L-F5-015
- Source: F5-main-07, verifier V11
- Ref: main
- Kind: K1 and K3
- Verdict: holds with changes
- What: The start lead (150 ms), the stall limit (5 s) and the jump-back limit (1 s) are set in live.py and passed to the kit agent, and the two stop checks are written once in Python and once in TypeScript with the same comparisons.
- Homes: tools/ch_probe/experiments/live.py:188 (START_LEAD_MS 150.0), 191-199 (first_note_index), 61 (STALL_S 5.0), 65 (JUMP_BACK_S 1.0), 76-99 (StoppedCheck); tools/ch_mcp/agent/press_schedule.ts:978-1005 (skipAtLoad), 953-969 (stopFor); tools/ch_probe/experiments/play_chart.py:1161-1163 (the values sent in the play message); tools/ch_mcp/agent/kit.ts:1294-1312 (stall timer, quiet >= p.stallMs). Engine owner: none.
- Differ at: none shown. Boundary values agree today (see L-F5-016).
- Changes: (1) The finder's "Rulings: none for 150, 5 or 1" is wrong in part. docs/audit/2026-10-03-fix-decisions.md:206-213 (the phase 7 plan's Test limits block), line 213, sits under "These numbers are already decided" and names the 5 s stall and the 150 ms start lead. It is a plan's list, not a question to the user and not a filed ruling, and it does not name the 1 s jump-back. (2) The history checks out: git log -S finds all three constants added in commit ae03930c1 (2026-10-04).
- Words: docs/audit/2026-10-03-fix-decisions.md:213 (the phase 7 plan's Test limits block, copied into the decision log): "The probe's 5 s stall, 150 ms start lead, 2 ms play_chart lead, and the 1e-6 ms window tolerance." Not under Confirmed. No user quote is in it.
- Open: none.
- Engine pay home: no

### L-F5-016
- Source: F5-main-07 split 1, verifier V11
- Ref: main
- Kind: K1 and K3
- Verdict: holds
- What: The same stop checks are written twice, once in Python and once in TypeScript, with the numbers shared.
- Homes: tools/ch_probe/experiments/live.py:76-99 (StoppedCheck); tools/ch_mcp/agent/press_schedule.ts:953-969 (stopFor).
- Differ at: none found; the boundary values agree today.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-017
- Source: F5-main-07 split 2, verifier V11
- Ref: main
- Kind: K1 and K3
- Verdict: holds
- What: The stall limit uses a strict test for a held clock and a non-strict test for a silent game, and these answer two different questions (the clock held still while frames came, and no frame came).
- Homes: tools/ch_probe/experiments/live.py:95 (strict > for a held clock); tools/ch_mcp/agent/press_schedule.ts:965 (stopFor, >); tools/ch_mcp/agent/kit.ts:1303 (quiet >= p.stallMs, no frame).
- Differ at: No frame for exactly stall_ms: the kit timer stops. A clock held for exactly 5.000 s with frames coming: no stop.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-018
- Source: F5-main-07 split 3, verifier V11
- Ref: main
- Kind: K1 and K3
- Verdict: holds
- What: The start skip reads the clock differently on the two routes: the keys route uses the first raw clock read, and the kit route uses the first frame's clock.
- Homes: tools/ch_probe/experiments/play_chart.py (keys route first raw read); tools/ch_mcp/agent/press_schedule.ts:978-1005 (kit route skipAtLoad).
- Differ at: The two reads differ by up to a frame; the only input where it matters is a press within one frame of the 150 ms edge.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-019
- Source: F5-main-08, verifier V11
- Ref: main
- Kind: K3, and one K6
- Verdict: holds with changes
- What: The run cap is the song length plus 60 s when the song folder is known and 240 s otherwise, and the code comment says no ruling sets the 240 s, but a decision-log line does.
- Homes: tools/ch_probe/experiments/play_chart.py:131 (RUN_CAP_S = 240.0), 128-130 (the comment), 1529 and 1585 (the main run passes no cap and takes the default); tools/ch_mcp/bot_run.py:432-436 (run_cap_s), bot_run.py:67 (POLL_CAP_EXTRA_S 60.0); tools/ch_mcp/game_tools.py:167-171 (cap_for_end), 1290 (prints RUN_CAP_S); sp_watch.py:62 (alias); sp_tools.py:207-208 (second user of the alias). Score delay: tools/ch_probe/experiments/play_chart.py:126 (SCORE_READ_DELAY_S 0.005, comment "no rule or ruling names it"), 991 (keys sleep), tools/ch_mcp/agent/press_schedule.ts:882 (kit read at the first frame past the delay). Keys waits: tools/ch_probe/experiments/live.py:149-151.
- Differ at: none shown.
- Changes: (1) The comment at play_chart.py:128-130 says no ruling sets the cap, but D272 item 3 at docs/audit/2026-10-03-fix-decisions.md:1256 does. K6 fits loosely, since the comment denies a ruling. (2) sp_tools.py:207-208 is a second user of the alias the finder named, an extra home for the 240 s.
- Words: docs/audit/2026-10-03-fix-decisions.md:1256 (D272 item 3; V10 also cites line 1241): "On the four menu numbers and the run cap, the user chose "Use them (Recommended)": ... and the run cap of song length plus bot_run.POLL_CAP_EXTRA_S (60 s) when the folder is known, else 240 s." Decision log, not under Confirmed. Covers the cap only, not the score delay or the keys waits. V11 found no ruling for the keys waits or the score delay (grepped the decision log and the rulings folder).
- Open: none.
- Engine pay home: no

### L-F5-020
- Source: F5-main-09, verifier V11
- Ref: main
- Kind: K1 for the maps; K4 for the strengths (SC-13)
- Verdict: holds with changes
- What: Five separate tables map each pad to a lane or key name, and a separate function sets pad strengths from values copied from the game's bot and MIDI handler, because Hydra's engine has no velocity or threshold.
- Homes: tools/ch_probe/experiments/play_chart.py:137-146 (_KEY_FOR_PAD; used at 356 and 379); tools/ch_probe/input_driver.py:47-59 (Lane), 81-85 (LANE_NAMES), DEFAULT_BINDINGS; tools/ch_mcp/kit_tools.py:154-165 (KIT_ELEMENTS), 171-182 (KIT_BINDINGS), 203-205 (lane_element), 268-296 (pad_axis); tools/ch_mcp/game_tools.py:205-210 (_LANE_WORDS); src/core/model.h:56 (NoteColor); src/core/model.cpp:18-21 (allows_cymbals), 108-117 (lane_bit), 23 (color_str); tools/replay_schedule.cpp:365-372 (writes the color words); replay.cpp:141 (the cymbal flag, bare name as the verifier wrote it); tools/ch_probe/engine.py:205 (dyn_threshold); tools/ch_probe/experiments/play_chart.py:642-657 (with_axes).
- Differ at: none shown for in-scope pads (see L-F5-021).
- Changes: The pad pairs ("Red", True) and ("Kick", True) are out of scope (red or kick pads with a cymbal flag, the lefty flip case). V11 did not verify the finder's KeyError claim for them.
- Words: docs/clone-hero/06-scoring.md:155 (SC-13): "Hydra: no owner: Hydra has no velocity or threshold." SC-14 on the same page: "Ruling: open split: see questions page Q-51". Clone Hero page entries, not user quotes and not under Confirmed.
- Open: none.
- Engine pay home: yes

### L-F5-021
- Source: F5-main-09 split 1, verifier V11
- Ref: main
- Kind: K1
- Verdict: holds
- What: The lane numbers differ between the two tables: Lane has Green 0 and Kick 4, while NoteColor has Kick 1 and Green 5; both say which pad, joined only through _KEY_FOR_PAD and by spelling in lane_element.
- Homes: tools/ch_probe/input_driver.py:47-59 (Lane); src/core/model.h:56 (NoteColor); tools/ch_probe/experiments/play_chart.py:137-146 (_KEY_FOR_PAD); tools/ch_mcp/kit_tools.py:203-205 (lane_element).
- Differ at: none found for in-scope pads.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F5-022
- Source: F5-main-09 split 2, verifier V11
- Ref: main
- Kind: K4
- Verdict: holds
- What: Hydra's engine pays no dynamics difference from a press (SC-14), while pad_axis copies the game's bot and MIDI handler strengths; V11 says this is an open split recorded in SC-14, not a pad-map split.
- Homes: tools/ch_mcp/kit_tools.py:268-296 (pad_axis, "the one home of the strengths"); docs/clone-hero/06-scoring.md SC-14.
- Differ at: none shown.
- Changes: No separate verdict is given.
- Words: docs/clone-hero/06-scoring.md SC-14: "Ruling: open split: see questions page Q-51". A Clone Hero page entry, not a user ruling.
- Open: none.
- Engine pay home: no

### L-F5-023
- Source: F5-main-10, verifier V11
- Ref: main
- Kind: K2 for the reads refusal; K3 for the speed default
- Verdict: holds with changes
- What: The player refuses a chord that is the read chord for two activations, while the engine writes such a chord as a list and does not refuse it; separately, the player reads a missing song-speed key as 100 in one place and refuses it in another.
- Homes: tools/ch_probe/experiments/play_chart.py:291-384 (load_schedule), 369-371 (reads refusal), 275-279 (_Fields.__getitem__), 330 (doc["speed_percent"], no default); tools/ch_mcp/game_tools.py:418-439 (chords_to_play), 455-508 (path_index_refusal, song_speed_refusal), 477-497 (UNRECORDED_SCHEDULE_SPEED = 100 at 482; doc.get default at 497), 486 (GAME_DEFAULT_SONG_SPEED); tools/ch_mcp/agent/press_schedule.ts:344-462 (readEntry); tools/ch_mcp/kit_tools.py (play_entry); tools/replay_schedule.cpp:754 (one read per activation and chord into a list); src/core/model.h:133 (kNormalSpeedPercent = 100). Engine owner: src/core/model.h:133 for the 100.
- Differ at: A chord read for two activations: the engine writes two reads and Python refuses. A schedule with no speed_percent: the first plays at 100, and the second refuses when a squeeze is infeasible.
- Changes: (1) The reads refusal is a mechanism by reading. Whether a real chart gives one chord two reads is not shown. (2) V11 found an opposite reading of the same key that the finder missed: play_chart.py:330 reads doc["speed_percent"] with no default inside the infeasible-squeeze message, so a file with an infeasible squeeze and no speed_percent is refused, while game_tools.py:497 defaults it to 100. (3) The 100 default copies kNormalSpeedPercent (src/core/model.h:133), and GAME_DEFAULT_SONG_SPEED (game_tools.py:486) is a second copy. (4) Commit 610f8d60b (2026-11-25, task speed-run-T3): its body says a schedule with none "counts as 100"; V11 confirmed it. No user words about the default appear in the commit.
- Words: docs/audit/2026-10-03-fix-decisions.md:1833 (D318 item 2): "(a) stop the run on a reply that lacks what was asked for, and refuse a score file that lacks a key the play depends on", and "The user chose "Stop the run (Recommended)", which is (a)." Decision log, not under Confirmed. It covers a reply or score file missing a key; V11 says it does not say a missing speed_percent is refused or defaulted, because that key did not exist when the answer was given.
- Open: open: needs a chart where one chord is the read chord of two activations.
- Engine pay home: yes

### L-F5-024
- Source: F5-main-10 split 1, verifier V11
- Ref: main
- Kind: K2
- Verdict: holds
- What: The engine writes a list of reads per chord, which can hold two, while the player refuses any chord with two reads.
- Homes: tools/replay_schedule.cpp:754 (one read per activation and chord into chord_list[x]["reads"]); tools/ch_probe/experiments/play_chart.py:369-371 (the refusal); tools/ch_mcp/agent/press_schedule.ts:907 and :946 (the keys retime by chord id).
- Differ at: A chord that is the read chord for two activations: the engine gives it two reads, and Python refuses.
- Changes: No separate verdict is given.
- Words: none.
- Open: open: needs a chart where one chord is the read chord of two activations.
- Engine pay home: no

### L-F5-025
- Source: F5-main-10 split 2, verifier V11
- Ref: main
- Kind: K3
- Verdict: holds
- What: For a file with no speed_percent, song_speed_refusal reads the key with a default of 100, and load_schedule reads it with no default.
- Homes: tools/ch_mcp/game_tools.py:497 (doc.get with default 100); tools/ch_probe/experiments/play_chart.py:330 (no default).
- Differ at: A schedule with no speed_percent: the first plays at 100; the second refuses when a squeeze is infeasible.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-026
- Source: F5-main-10 split 3, verifier V11
- Ref: main
- Kind: K3
- Verdict: holds
- What: The 100 default is a second copy of the engine's kNormalSpeedPercent, and the same file holds a third copy as GAME_DEFAULT_SONG_SPEED (the verifier labels this line "Duplicate").
- Homes: tools/ch_mcp/game_tools.py:482 and 486; src/core/model.h:133 (kNormalSpeedPercent).
- Differ at: none found.
- Changes: No separate verdict is given.
- Words: none.
- Open: none.
- Engine pay home: yes

### L-F5-027
- Source: F5-main-11, verifier V12
- Ref: main
- Kind: K2
- Verdict: holds with changes
- What: For a declined chord that keeps no gem, the keys route sends nothing, while the kit route sends a press with no elements that the agent refuses, which by reading makes the whole play refuse.
- Homes: tools/replay_schedule.cpp:76-87 (kept_gems; the comment names Chord::activation_note); 264-268 (press_groups gives one empty group); 1063 (the press row with gems); tools/ch_probe/experiments/play_chart.py:340-362 (load_schedule checks only gem indexes), 937 (sends filter), 946 (comment), 1148 (press_plan), 1150-1156 (entries_for), 1166 (start(), no try); tools/ch_mcp/kit_tools.py:841-859 (play_entry), 950-955 (GamePlayer.post); tools/ch_mcp/agent/press_schedule.ts:376-378 (refusal); tools/ch_mcp/agent/kit.ts:1185 (PressSchedule built and rejected).
- Differ at: A declined chord whose only note is the activation note: the keys route presses nothing, and the kit route makes one entry with elements [] that the agent refuses. A declined chord that keeps a gem: both routes press it. A non-declined chord with empty lanes: not reachable.
- Changes: (1) The finder's "top pad's" note is the chord's activation note (Chord::activation_note). (2) "Refuses the whole play" is by reading only; V12 did not trace the caller of play_in_game. V13 later traced it (L-F5-048). (3) No kit test of an empty-lane press exists (V12 grepped "nothing sent", "keeps no gem" and "needs a list of elements"). (4) The "9 declined and none dropped" figure is at docs/audit/2026-10-03-fix-decisions.md:1956 (the D339 paragraph), not D342 at line 1983. (5) The module header at play_chart.py:15-16 names kept_gems, but the code reads entry["gems"].
- Words: docs/audit/2026-10-03-fix-decisions.md:1956 (the D339 paragraph): holds the figure "9 declined and none dropped" (LS-G4). Decision log, not under Confirmed; it does not say whether any of the 9 kept no gem. The test citations (tests/test_game_tools.py 1199-1206; tests/test_play_chart.py about 868-871) are tests, not user words. No user words are quoted in this candidate.
- Open: open: needs a kit play of a schedule with a declined chord that keeps no gem.
- Engine pay home: no

### L-F5-028
- Source: F5-main-11 split 1, verifier V12
- Ref: main
- Kind: K2
- Verdict: holds
- What: The keys route filters out a declined chord that keeps no gem, and the kit route does not; the kit route's answer is a refused play, by reading.
- Homes: tools/ch_probe/experiments/play_chart.py:937 (keys filter); tools/ch_probe/experiments/play_chart.py:1150-1156 and tools/ch_mcp/kit_tools.py:841-859 and tools/ch_mcp/agent/press_schedule.ts:376-378 (kit route, no filter).
- Differ at: A declined chord whose only note is the activation note: the keys route sends nothing; the kit route refuses.
- Changes: No separate verdict is given.
- Words: none.
- Open: open: needs a kit play of a schedule with a declined chord that keeps no gem.
- Engine pay home: no

### L-F5-029
- Source: F5-branch-01, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds with changes
- What: The file refuses a chord whose floor (the latest time an earlier same-pad press may be judged) is at or past the end of its band, while the player plays the same press strictly after the floor instead.
- Homes: tools/replay_schedule.cpp:449-452 (floored_band), 454 (band_empty), 424-447 (same_pad_floor; skip at 442), 1380-1460 (chord-wide floor loop; comment at 1380), 1442-1447 (refusal), 1456-1459 (judge_after_ms written), 1523 (JSON), 1197-1207 (rule comment); tools/ch_probe/experiments/play_chart.py:375 (load), 605-614 (_floored), 617-627 (_after_floor), 630-639 (_plain_at), 647-664 (_ending_at), 667-691 (moved_band), 564-582 (retime_from_end).
- Differ at: Floor equal to the band end with the band not strict: the file refuses the chord and writes no press; the player gives a band strictly after the floor, aimed at the floor, with no_frame_in_band True. A floor at or past the window's back edge: the player raises ValueError in _after_floor (623-625); no file row can carry it.
- Changes: The file refuses on the planned band, while the player's band is rebuilt from the live read, so these cases arise when the read moves the band. V12 cites test_play_chart.py 1889-1897 (the read puts the own end at 970 ms, the floored band is empty, and the test expects at_ms == FLOOR with no_frame_in_band True). The file asks "can this chord be timed at all given the earlier press" (refusal text 1443-1445); the player's _after_floor says it "still may not go at or before its floor, so it goes in the rest of its window after the floor". V12 notes the two answer at plan time and run time. The second edge (two chords timed from one read) is answered yes by F5-wave2-06.
- Words: none from the user. The quoted text is code comments, refusal text and a test.
- Open: open: needs a chart with two squeeze chords on one anchor sharing a pad (see F5-wave2-06).
- Engine pay home: no

### L-F5-030
- Source: F5-branch-01 split 1, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: The file refuses a chord whose floor is at or past its band's end, and the player plays the same band strictly after the floor.
- Homes: tools/replay_schedule.cpp:1442-1447 (refusal); tools/ch_probe/experiments/play_chart.py:612 (floor test gives None), 617-627 (_after_floor).
- Differ at: Floor at or past the band's end with the band not strict: the file refuses; the player plays after the floor.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-031
- Source: F5-branch-01 split 2, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: Inside the player, a floor at or past the back edge raises in _after_floor, but the strict branch of moved_band builds an empty band with no raise.
- Homes: tools/ch_probe/experiments/play_chart.py:623-625 (raise in _after_floor); 679-686 (strict branch of moved_band).
- Differ at: The same floor at or past the back edge, reached through an own end at or past the back edge: _after_floor raises; the moved_band strict branch does not.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-032
- Source: F5-branch-02, verifier V12
- Ref: branch
- Kind: K1 and K2
- Verdict: holds with changes
- What: The conversion from read time to planned end is summed in the engine file and again in the player, and the player keeps two bases, the plan base and the stored base, chosen by a key the file writes.
- Homes: tools/replay_schedule.cpp:295-298 (own_at_read_ms), 302-305 (read_at_own_ms, used at 1130 and 1150), 1511-1512 (aim_end_ms and own_end_ms), 1518 (conversion_from "plan"); tools/replay_schedule.h:182-184 and 225-228 (header); tools/ch_probe/experiments/play_chart.py:458-467 (own_end_now_ms), 448-455 (_conversion_base), 437-443 (loader refusals), 536-540 (retime check), 552-553 (writes).
- Differ at: Stored read 1000, aim 990, stored own end 2000, own end 1985, slope c: at read 1000 the stored base gives 2000 and the plan base gives 1985 + 10c. Within one file only one base applies.
- Changes: (1) own_at_read_ms has no production caller; git grep finds it only in tests/test_replay_schedule.cpp (2749, 2756). The production sum is the player's. read_at_own_ms is called by the file (1130, 1150). (2) The finder's "older file" reading holds: the C++ writes only "plan" for a press with a link, so the stored-pair rule is reachable only for a file made by an earlier build. (3) The loader already refuses a plan file whose stored fields are null (428-431); the check at 536-540 is a second check, reachable only by a hand-built Press. (4) A second retime of one press is open: V12 did not prove it cannot happen.
- Words: none from the user.
- Open: none marked "needs a run"; V12 leaves whether a press can be retimed twice open.
- Engine pay home: no

### L-F5-033
- Source: F5-branch-02 split 1, verifier V12
- Ref: branch
- Kind: K1 and K2
- Verdict: holds
- What: The player holds two conversion bases (plan and stored), and a file key selects one; the file writes only the plan base.
- Homes: tools/ch_probe/experiments/play_chart.py:448-455 (_conversion_base), 458-467 (own_end_now_ms); tools/replay_schedule.cpp:1518 (conversion_from "plan").
- Differ at: A file with no conversion_from key uses the stored base; a plan file uses the plan base. Within one file no input has both applying.
- Changes: V12 says whether this is a split or only an old-file fallback is not its to judge.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-034
- Source: F5-branch-03, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: The file writes fallback blocks without the floor, and the player floors them itself, so a plain fallback is pressed at its own time in the file but moved to the floor by the player when the floor reaches the chord time.
- Homes: tools/replay_schedule.cpp:1129-1153 (fallback blocks), 1145-1147 (comment "the chord is pressed plain at its own time, so it scores and the combo holds"), 1457-1459 (floor applied to p.band, p.aim_ms and p.judge_after_ms only), 1442 (refusal reads p.band); tools/ch_probe/experiments/play_chart.py:565-570 and 581 (retime_from_end), 567-568 (end-band aim), 630-641 (_plain_at), 226-233 (Press.no_frame_aim_ms); tools/ch_mcp/kit_tools.py:854-855 (sends no_frame_aim_ms with the band); tools/ch_mcp/agent/press_schedule.ts:316-325 (distance uses no_frame_aim_ms), 329-334 (allowed), 839-845 (picker flag).
- Differ at: A plain block with a floor at or past the chord time: the file says aim 0.0; the player moves the aim to the floor. A plain block whose floor leaves the window empty: the player goes to _after_floor with no_frame_in_band True.
- Changes: none. V12 did not test the late-gem join end to end; the finder's remark on join_group is by reading only.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-035
- Source: F5-branch-03 split 1, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: For a plain fallback, the file says "at its own time" (aim 0.0), and the player says after the floor when the floor is at or past the chord time.
- Homes: tools/replay_schedule.cpp:1145-1147 (file comment); tools/ch_probe/experiments/play_chart.py:637-641 (_plain_at).
- Differ at: A floor at or past the chord time.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-036
- Source: F5-branch-03 split 2, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: The picker's no-frame pick for a plain-fallback press aims at the unfloored chord time and allows any frame in the window, while the entry's band carries the floor.
- Homes: tools/ch_mcp/agent/press_schedule.ts:316-321 (distance uses no_frame_aim_ms), 329-334 (allowed); tools/ch_mcp/kit_tools.py:854-855; tools/ch_probe/experiments/play_chart.py:226-233 (Press.no_frame_aim_ms).
- Differ at: When no frame lands in the floored band, the pick can land at or before the floor.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: open: needs a kit run on a floored plain-fallback press whose floored band is narrower than a frame step.
- Engine pay home: no

### L-F5-037
- Source: F5-branch-04, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds with changes
- What: The row note says no_frame_in_band for a press the player sent with a floored band, even when the picker put the agent's pick inside that band.
- Homes: tools/ch_probe/experiments/play_chart.py:626-627 (_after_floor sets the flag with a band), 683-686 (moved_band strict branch), 1383 (no_frame = bool(event["no_frame_in_band"]) or part.no_frame_in_band); tools/ch_mcp/agent/press_schedule.ts:839-843 (picker flag), 1061 (event field); tools/ch_mcp/kit_tools.py:813 (NOTE_NO_FRAME_IN_BAND), 844-856 (play_entry sends no flag). On main, the flag is set only with band None (play_chart.py:582-585 and 602-604).
- Differ at: The player's flag is True and a frame lies inside the floored band: the note says no_frame_in_band for a press that landed in its band.
- Changes: (1) The Press docstring at branch lines 175-178 still says the flag marks a press with no band; it is stale. (2) The two meanings already exist on main (the window stands in as the band); what is new is the flag with a band present. (3) The finder's test line "~1869-1873" is wrong: the assertions are at tests/test_play_chart.py 1889-1897, with assertTrue(moved.no_frame_in_band) at 1897. That test checks the returned press, not the row.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-038
- Source: F5-branch-04 split 1, verifier V12
- Ref: branch
- Kind: K2
- Verdict: holds
- What: The player's flag says "no frame" for a press it sent with a band the picker may fill normally, while the picker's flag comes from the frames; the report ORs the two.
- Homes: tools/ch_probe/experiments/play_chart.py:1383 (the OR); tools/ch_mcp/agent/press_schedule.ts:839-843 (picker flag).
- Differ at: The player's flag is True and the picker finds a frame in the floored band: the note still shows the word.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-039
- Source: F5-wave2-01, verifier V12
- Ref: main
- Kind: K2
- Verdict: holds
- What: The run's dropped count skips a dropped later group, while the printed dropped list includes it, so one chord can read as sent in one line and dropped in another.
- Homes: tools/ch_probe/experiments/play_chart.py:1324-1333 (count, comment at 1325), 690-692 (RunResult docstring), 995-1003 (keys route count), 1653-1654 (command line prints Dropped); tools/ch_mcp/game_tools.py:233-238 (dropped_line), 1935-1936 (sent line; the count is not printed); tools/ch_mcp/agent/press_schedule.ts (the after_seq drop); tools/ch_probe/experiments/play_chart.py:1295 (DROPPED stamp), 1242 and 918 (fresh RunResult).
- Differ at: A later group dropped alone on the kit route: the chord counts as sent in the sent line, is listed as dropped, and the command line's Dropped: count is 0 for it.
- Changes: The earlier audit row L29 (docs/audit/2026-11-08-player-audit ledger) that the finder cited exists; V12 confirmed it.
- Words: none from the user. L29 is an audit row, not a ruling.
- Open: none marked "needs a run". V12 found no record of a later-only drop in any run.
- Engine pay home: no

### L-F5-040
- Source: F5-wave2-01 split 1, verifier V12
- Ref: main
- Kind: K2
- Verdict: holds
- What: A chord whose head was sent and whose later group was dropped reads "sent" in the sent line and "dropped" in the dropped list, while the command line's Dropped: count is 0 for it.
- Homes: the same as L-F5-039.
- Differ at: The same as L-F5-039.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-041
- Source: F5-wave2-02, verifier V12
- Ref: main
- Kind: K1
- Verdict: holds
- What: The status text decides whether the song clock jumped back by comparing row counts, while the play itself knows the moment it restarts, and its own jump message goes to a text stream nothing reads.
- Homes: tools/ch_probe/experiments/play_chart.py:1238-1243 (kit route: STOP_REASON_JUMPED_BACK, fresh RunResult), 907-918 (keys route), 719-729 (RunResult has no jump field), 705 (frame_plays docstring); tools/ch_mcp/game_tools.py:1915-1922 (jumped = logged != len(rows)), 1820 and 1827 (out=io.StringIO()).
- Differ at: none shown; the two ways agree on ordinary cases.
- Changes: V12 calls this a "carry out" shape: the player knows the moment it restarts, and the status text infers it from a count difference.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-042
- Source: F5-wave2-03, verifier V12
- Ref: main
- Kind: K3 (the finder's label; the verifier did not change it, but records a mismatch with the plan's meaning of K3)
- Verdict: holds with changes
- What: The line that names which chord earned the points between two presses credits the latest declined chord still waiting, with no engine value behind that choice, and the amount is every point scored in that gap.
- Homes: tools/ch_mcp/game_tools.py:327-349 (scored_between_lines; pending.pop() at 342; 344-347); tools/ch_probe/experiments/play_chart.py:1326-1327 (kit amount), 1334 (last_score), 1026 (keys amount). Searched with no other home: git grep for granted, scored_between and declin over src and tools; docs/clone-hero/06-scoring.md; docs/clone-hero/04-fills.md; tools/replay_schedule.cpp (no field for points granted to a declined chord).
- Differ at: none shown; no other home was found.
- Changes: (1) The plan's K3 means "a number nobody chose". This is a text rule that names a chord as the cause of points with no engine value behind them, which the plan's list would call K4 or K1, depending on whether Clone Hero grants points for a skipped fill-end note. V12 records the mismatch and does not pick. (2) Whether Clone Hero grants points for the declined chord's unpressed note is a game fact V12 did not find on the page.
- Words: none from the user. The earlier audit row L59 (docs/audit/2026-11-08-player-audit ledger), "Declining works because a missed fill-end note is granted without activating", exists per V12; it is not a ruling.
- Open: open: needs a live run, or evidence on docs/clone-hero/06-scoring.md, for whether Clone Hero grants points for the declined chord's unpressed note.
- Engine pay home: no

### L-F5-043
- Source: F5-wave2-04, verifier V13
- Ref: main
- Kind: K1
- Verdict: holds
- What: The probe line says "pressed N ms early" using the clock on the frame the press was written, while the game judges the press about two frame steps later.
- Homes: tools/ch_probe/experiments/edge_probe.py:182-198 (probe_row_lines; judged_ms is never read), 1-4 and 14-20 (purpose), 41 and 139-144 (_SAME_MS tolerance); tools/ch_mcp/game_tools.py:1943 (caller); tools/ch_mcp/agent/press_schedule.ts:88 (clock_ms_at_press), 96-98 (judged_ms), 30-36 and 224 (JUDGE_FRAMES = 2); tools/ch_probe/experiments/play_chart.py:1302-1313 (judged_ms copied only when set; score_after fallback).
- Differ at: A row that has judged_ms: the line uses the write-frame clock, while the probe's move was sized for the judge time (predicted_judge_ms). The two times differ by about two steps.
- Changes: (1) A row whose play stopped before the judge has no judged_ms key at all, not a null cell; V13 corrected the wording. (2) The step sizes at tools/ch_mcp/tests/test_press_schedule.py:216 and 220 (3.0 and 0.75) support "about 3 ms" and "about 0.76 ms" in kind. V13 did not check card 7ff4eef0.
- Words: docs/audit/2026-11-08-player-audit/reports/player-audit-S3-V5.md:23 wrote "That is the point of the line". V13 says that is a claim, not evidence, and the code's docstring at edge_probe.py:182-188 does not say so. Not a ruling; not under Confirmed.
- Open: needs a probe run to show how big the gap is on a real probe row.
- Engine pay home: no

### L-F5-044
- Source: F5-wave2-04 split 1, verifier V13
- Ref: main
- Kind: K1
- Verdict: holds
- What: The probe line's "pressed" is the write-frame clock, and judged_ms on the same row is the time the game judged the press.
- Homes: tools/ch_probe/experiments/edge_probe.py:182-198; tools/ch_probe/experiments/play_chart.py:1313; tools/ch_mcp/agent/press_schedule.ts:88 and 96-98.
- Differ at: The same row carries both times, about two steps apart.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none (see L-F5-043).
- Engine pay home: no

### L-F5-045
- Source: F5-wave2-05, verifier V13
- Ref: main
- Kind: K3
- Verdict: holds
- What: A 10-second cap on waiting for the frame clock log decides only whether a frame clock counts as missing, and no user decision names the value.
- Homes: tools/ch_mcp/kit_tools.py:757-764 (FRAME_CLOCK_WAIT_S = 10.0; comment at 763); tools/ch_probe/experiments/play_chart.py:1389-1409 (collect_frame_clock); tools/ch_mcp/game_tools.py:1847-1852 (reports the miss and writes no frame clock file).
- Differ at: none shown; one home. Cap 0 takes only logs already queued. A log arriving exactly at the deadline is a race that reading does not settle.
- Changes: The finder's "only stops an endless wait" repeats the comment; the code also turns a slow log into a recorded "missing" result.
- Words: none from the user. The code comment at kit_tools.py:763 reads "No user decision names this value; the agent that wrote it picked it." It is a code comment, not a ruling.
- Open: none.
- Engine pay home: no

### L-F5-046
- Source: F5-wave2-06, verifier V13
- Ref: branch
- Kind: K2
- Verdict: holds with changes
- What: Two squeeze chords on one anchor are both moved by one end read, but the later chord's floor was worked out at plan time from the earlier chord's planned band, so the player moves the earlier band and keeps the later chord's plan-time floor.
- Homes: tools/replay_schedule.cpp:198-253 (anchor_lead_ms; comment 221-223), 876-877 (read chords), 1070 (end_link), 1121 (late.read_after), 1143-1144 (add_groups on a squeeze-in), 424-447 (same_pad_floor), 1209-1218 (fill_sends), 1386-1409 and 1454-1460 (floor and judge_after_ms), 1404 (comment), 373-376 (TM-50 text); tools/ch_probe/experiments/play_chart.py:488-553 (retime_from_end, one loop for every press with the same read), 605-614 (_floored reads judge_after_ms only).
- Differ at: A read later than planned, with two chords sharing a pad in each other's windows: the earlier band's end moves later, the later chord's floor stays at the planned end, so the later press can be aimed at or before the earlier press's moved latest time.
- Changes: (1) The mechanism holds at a1f07c97. The floor and judge_after_ms exist on the branch only: main's replay_schedule.cpp has anchor_lead_ms at 162 and no same_pad_floor or judge_after_ms. (2) The finder's "1409" is the floor line at 1407-1408. (3) A case the finder's table lacks: a read outside read_range_ms, or past a fallback threshold, sends the press to its fallback; _plain_at moves the aim up to the floor but never recomputes the floor. (4) The earlier press is aimed at the middle of its band, so "judged before" is possible, not certain.
- Words: none from the user. The C++ comment quotes (1404 and 373-376) are exact.
- Open: open: needs a real chart and a hydra_replay schedule run (two squeeze chords on one anchor, on one shared pad, in each other's windows).
- Engine pay home: no

### L-F5-047
- Source: F5-wave2-06 split 1, verifier V13
- Ref: branch
- Kind: K2
- Verdict: holds
- What: When the later press may be judged is answered at plan time from the earlier press's planned band, and the earlier press's judge range is answered again at play time from its moved band.
- Homes: tools/replay_schedule.cpp:441 (the earlier band's to_ms in same_pad_floor); tools/ch_probe/experiments/play_chart.py:552 (the moved band).
- Differ at: A read moves the earlier band, and the floor still uses the plan's number.
- Changes: No separate verdict is given. V13 says both sides answer the same-pad order question (TM-50), not where Star Power ends.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-048
- Source: F5-wave2-07, verifier V13
- Ref: main
- Kind: K2
- Verdict: holds
- What: A declined chord whose only note is the activation note is skipped on the keys route, but on the kit route it reaches the agent with no elements, and by reading the agent's refusal stops the whole play before its first press.
- Homes: tools/replay_schedule.cpp:76-87 (kept_gems), 517-518 (sent[i]), 268 (press_groups), 520 (a non-declined chord is never empty), 1062-1063 (press row gems); tools/ch_probe/experiments/play_chart.py:350 (loader rejects out-of-range gems only), 356 (lanes = []), 336-338 (loader refusal on the chord's gem list), 937 (keys filter), 1150-1156 (entries_for), 1166 (start(), no try); tools/ch_mcp/kit_tools.py:841-859 (play_entry), 950-955 (GamePlayer.post); frida_attach.py:473 (raises ReadFailed); tools/ch_mcp/game_tools.py:1814-1829 (catches it into play.error); tools/ch_mcp/agent/press_schedule.ts:376-378 (refusal).
- Differ at: A declined chord with one note (the activation note): the keys route skips it, the kit route refuses. A declined chord with two notes of different colours: both routes press the one kept gem.
- Changes: The finder's "I did not trace what player.post does" is now traced by reading: the whole play fails before the first press. V13 did not read frida_attach.py 440-480 beyond the raise at 473, and did not open startPlay or the TS parse of play entries, so whether one bad entry refuses the whole message is not confirmed.
- Words: The finder cites Q12, "Flag and test all (Recommended)" (docs/audit/2026-11-08-player-audit), and the L15 and L50 quotes. V13 did not open those files; left unchecked. The finder's "9 declined chords" figure is also unchecked.
- Open: open: needs a hydra_replay schedule run on a real chart (whether a real chart at default settings gives such a chord).
- Engine pay home: no

### L-F5-049
- Source: F5-wave2-07 split 1, verifier V13
- Ref: main
- Kind: K2
- Verdict: holds
- What: Whether a press with no gems is sent is answered on the keys route (it is not sent) and not answered on the kit route (it is refused).
- Homes: tools/ch_probe/experiments/play_chart.py:937 (keys); tools/ch_probe/experiments/play_chart.py:1150-1156, tools/ch_mcp/kit_tools.py:841-859 and tools/ch_mcp/agent/press_schedule.ts:376-378 (kit).
- Differ at: A declined chord whose only note is the activation note.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none (see L-F5-048).
- Engine pay home: no

### L-F5-050
- Source: F5-wave2-08, verifier V13
- Ref: main
- Kind: K3
- Verdict: holds with changes
- What: The jump-back and stall checks are written in Python and in two TypeScript places, and the kit's no-frame timer uses >= at the stall limit while the clock-held checks use >.
- Homes: tools/ch_probe/experiments/live.py:76-99 (StoppedCheck.check), 61 (STALL_S 5.0), 65 (JUMP_BACK_S 1.0); tools/ch_mcp/agent/press_schedule.ts:953-969 (stopFor); tools/ch_mcp/agent/kit.ts:1294-1312 (armStallTimer; lastFrameWall set at 1207); tools/ch_probe/experiments/play_chart.py:1162-1163 (sends STALL_S and JUMP_BACK_S). Other Python callers: play_chart.py:874 and 912, live.py:174 (wait_until), sp_watch.py:123, watch_window.py:281.
- Differ at: No frame arrives for exactly stall_ms of wall time: kit.ts stops (>=). A clock held at exactly 5000 ms while frames keep coming: neither StoppedCheck nor stopFor stops (>).
- Changes: "Written three times" counts Python's StoppedCheck once, but it is one shared owner used by more than the play route. V13 says the three homes for the play route are right.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-051
- Source: F5-wave2-08 split 1, verifier V13
- Ref: main
- Kind: K3
- Verdict: holds
- What: The stall edge differs: a held clock stops only past the limit (>), while a silent game stops at the limit (>=), and the two answer different questions by their own comments.
- Homes: tools/ch_probe/experiments/live.py:95 (StoppedCheck, >); tools/ch_mcp/agent/press_schedule.ts:965 (stopFor, >); tools/ch_mcp/agent/kit.ts:1303 (quiet >= p.stallMs).
- Differ at: Exactly stall_ms: a held clock does not stop; a game with no frames does stop.
- Changes: No separate verdict is given.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-052
- Source: F5-wave2-08 split 2, verifier V13
- Ref: main
- Kind: K3
- Verdict: holds
- What: The 5 s stall and 1.0 s jump-back numbers have one home, and the TypeScript side reads them from the play message.
- Homes: tools/ch_probe/experiments/live.py:61 and 65; tools/ch_probe/experiments/play_chart.py:1162-1163.
- Differ at: none shown.
- Changes: The verifier lists this under its splits, but its text says the numbers have one home and no second number, so the split may not exist.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-053
- Source: F5-main side note 1, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: A comment says no ruling sets the 240-second run cap, but a decision-log line does.
- Homes: tools/ch_probe/experiments/play_chart.py:127-130 (the comment, "The 240 s is an engineering choice; no ruling sets it."); docs/audit/2026-10-03-fix-decisions.md:1241 and about 1256 (D272 item 3).
- Differ at: none shown.
- Changes: none.
- Words: D272 item 3 (docs/audit/2026-10-03-fix-decisions.md:1241 and 1256): the user chose "Use them (Recommended)" for "a run cap of the song length plus 60 s (else 240 s)". Decision log, not under Confirmed. Covers the cap only, not the score delay or the keys-route waits.
- Open: none.
- Engine pay home: no

### L-F5-054
- Source: F5-main side note 2, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: The play file's header says the press sends the gems named by kept_gems, but the loader reads entry["gems"].
- Homes: tools/ch_probe/experiments/play_chart.py:15-16 (header), 350 and 353 (reads entry["gems"]); tools/ch_mcp/game_tools.py:226 (the only reader of kept_gems).
- Differ at: none shown.
- Changes: none. V10 did not re-read the C++ link the finder described between press_groups and kept_gems.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-055
- Source: F5-main side note 3, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: A schedule file with no speed_percent is played at 100, while the loader refuses a missing key everywhere else.
- Homes: tools/ch_mcp/game_tools.py:477-497 (UNRECORDED_SCHEDULE_SPEED; doc.get at 497); commit 610f8d60b (2026-11-25); tools/ch_probe/experiments/play_chart.py:275-279 (_Fields refuses a missing key); 364 and tools/ch_mcp/game_tools.py:463 (genuinely optional keys read with .get).
- Differ at: none shown.
- Changes: none.
- Words: docs/audit/2026-10-03-fix-decisions.md:1833 (D318 item 2): the user chose "Stop the run (Recommended)" to refuse a score file that lacks a key the play depends on. Decision log, not under Confirmed.
- Open: none.
- Engine pay home: no

### L-F5-056
- Source: F5-main side note 4, verifier V10
- Ref: main
- Kind: none given
- Verdict: out of scope
- What: The load_schedule docstring says every refusal is a ValueError, but a pad with no _KEY_FOR_PAD row raises KeyError.
- Homes: tools/ch_probe/experiments/play_chart.py:293-304 (docstring); 137-146 (_KEY_FOR_PAD).
- Differ at: none shown; the case is a red or kick pad carrying a cymbal flag.
- Changes: V10 says the user put that case out of scope, and V10 did not verify it.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-057
- Source: F5-main side note 5, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: The agent's TypeScript holds no frame-length constant (kFrameMs), so no frame length is written there.
- Homes: tools/ch_mcp/agent/press_schedule.ts (a git grep for kFrameMs, frame_ms and FRAME_MS over tools/ch_mcp/agent at f70b623ac finds nothing).
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-058
- Source: F5-main side note 6, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: The kit route's drop events carry no_frame_in_band, and play_in_game adds that note to a dropped row.
- Homes: tools/ch_mcp/agent/press_schedule.ts:1061 (event field; the drop path at 809-819 builds its event the same way); tools/ch_probe/experiments/play_chart.py:1299-1300.
- Differ at: none shown.
- Changes: none.
- Words: none.
- Open: none.
- Engine pay home: no

### L-F5-059
- Source: F5-main side note 7, verifier V10
- Ref: main
- Kind: none given
- Verdict: holds
- What: Two frame-step measurements from card 7ff4eef0 are marked for write-back to live-checks.md, but the same measurements already sit on the TM-55 page, and live-checks.md has no LS-S1 or LS-S2 entry.
- Homes: docs/sessions/2026-11-22-7ff4eef0.md:34 (steps 1.52 ms and 0.76 ms) and :43 (write-back line); docs/sessions/index.md:582 ([stale] [write-back]); docs/clone-hero/03-timing.md TM-55 (1.5166 ms at multiplier 2, 0.7576 ms at multiplier 4, "Proven in a live run").
- Differ at: none shown.
- Changes: The write-back to live-checks.md is still open for that one page.
- Words: card 2026-11-22-7ff4eef0 (a session card, not a ruling; not under Confirmed).
- Open: none.
- Engine pay home: no

### L-F5-060
- Source: F5-branch side note 1, verifier V12
- Ref: branch
- Kind: none given
- Verdict: holds
- What: A plan file must still carry the stored end fields for retime_from_end to run, although the plan-base sum does not read them.
- Homes: tools/ch_probe/experiments/play_chart.py:120-121 (END_FIELDS), 428-431 (loader refusal), 536-540 (retime check), 454 (the plan-base sum does not read them).
- Differ at: none shown.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-061
- Source: F5-branch side note 2, verifier V12
- Ref: branch
- Kind: none given
- Verdict: holds
- What: The retime_from_end docstring still describes the old move (own_end_now_ms of the game's stored end, minus the press's own_end_ms) and says nothing about the floor or the plan base.
- Homes: tools/ch_probe/experiments/play_chart.py:488-530 (docstring); 175-178 (the Press docstring, see L-F5-037).
- Differ at: none shown.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-062
- Source: F5-branch side note 3, verifier V12
- Ref: branch
- Kind: none given
- Verdict: holds
- What: replay_schedule.cpp still writes the stored end pair for every press with a link, and the loader reads that pair for every file.
- Homes: tools/replay_schedule.cpp:1513-1516; tools/ch_probe/experiments/play_chart.py:428-431 (loader); 455 (the no-key sum reads the pair).
- Differ at: none shown.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-063
- Source: F5-wave2 side note 1, verifier V12 (the verifier numbers it side note 4)
- Ref: main
- Kind: none given
- Verdict: holds
- What: The "sent" line prints its count in three different bases (messages, presses, or chords), and each form names its base in words.
- Homes: tools/ch_mcp/game_tools.py:1927-1935.
- Differ at: none shown.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-064
- Source: F5-wave2 side note 2, verifier V12 (the verifier numbers it side note 5)
- Ref: main
- Kind: none given
- Verdict: holds with changes
- What: The order_lines text "the frame after" repeats the picker's rule in prose, and it prints for every split chord whether or not the chord is on the kit route.
- Homes: tools/ch_mcp/game_tools.py:382-402 (order_lines; text at 398), 436 (chords_to_play caller); tools/ch_mcp/agent/press_schedule.ts:829-831 (the picker's rule).
- Differ at: The keys route times a later group on the next clock read, not a frame, yet the same line prints.
- Changes: order_lines has no route check. V12 did not trace which route's call reaches it for ch_play_chart with route keys.
- Words: none from the user.
- Open: none marked "needs a run" (V12 left the route callers untraced).
- Engine pay home: no

### L-F5-065
- Source: F5-wave2 side note 3, verifier V12 (the verifier numbers it side note 6)
- Ref: main
- Kind: none given
- Verdict: holds
- What: Two gap lines print "0.0 later" and "0 ms before" for a gap of exactly zero.
- Homes: tools/ch_mcp/game_tools.py:323 (activation_end_lines, gap >= 0), 374 (squeeze_lines, gap_ms >= 0).
- Differ at: none shown; V12 calls this cosmetic.
- Changes: none.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-066
- Source: F5-wave2 side note 4, verifier V12 (the verifier numbers it side note 7)
- Ref: main
- Kind: none given
- Verdict: holds
- What: The frame probe's 5-second limit is the one the user accepted under D339 item 3.
- Homes: tools/ch_mcp/kit_tools.py:816-818 (FRAME_PROBE_SECONDS = 5.0, comment "the 5 s the user accepted for LS-G1 (D339 item 3)").
- Differ at: none shown.
- Changes: none.
- Words: docs/audit/2026-10-03-fix-decisions.md:1960 (D339 item 3): "Accept all four (Recommended)", with "the frame probe runs 5 s". Decision log, not under Confirmed; a user answer to a bundled question.
- Open: none.
- Engine pay home: no

### L-F5-067
- Source: F5-wave2 side note 5, verifier V12 (the verifier numbers it side note 8)
- Ref: main
- Kind: none given
- Verdict: holds
- What: The frame probe's PASS line never uses the frame rate to decide pass or fail; the rate is printed for information only.
- Homes: tools/ch_mcp/kit_tools.py:1298-1308 (PASS line, 1303-1307).
- Differ at: none shown.
- Changes: none.
- Words: docs/audit/2026-10-03-fix-decisions.md:1981 (D341): the rate is printed and never decides. Decision log, not under Confirmed.
- Open: none.
- Engine pay home: no

### L-F5-068
- Source: F5-wave2 side note 6, verifier V12 (the verifier numbers it side note 9)
- Ref: main
- Kind: none given
- Verdict: out of scope
- What: The frame-multiplier maximum of 25 is cited to TM-54 and TM-55 on the Clone Hero page.
- Homes: game_files.py:76-78 (FRAME_MULTIPLIER_MAX = 25).
- Differ at: none shown.
- Changes: V12 marks it out of scope (a launch tool) and did not verify it.
- Words: none from the user.
- Open: none.
- Engine pay home: no

### L-F5-069
- Source: F5-wave2 side note 7, verifier V12 (the verifier numbers it side note 10)
- Ref: both
- Kind: none given
- Verdict: holds
- What: The play file's header names kept_gems for the press, but load_schedule reads entry["gems"]; the header is the same on both refs.
- Homes: tools/ch_probe/experiments/play_chart.py:15-16 (header), 340-350 (load reads entry["gems"]); tools/ch_mcp/game_tools.py:226 (the only reader of kept_gems in the player and its tools).
- Differ at: none shown.
- Changes: none; the branch does not change it.
- Words: none from the user.
- Open: none.
- Engine pay home: no
