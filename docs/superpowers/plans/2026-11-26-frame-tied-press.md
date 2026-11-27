# Plan: presses tied to the game's own pad read (2026-11-26)

## The plain version

Today the kit agent writes a press one frame before the game reads it. The game judges that press at a song time that does not exist yet, so the agent guesses it. When frames run slow the guess is wrong, and run 3 missed four notes because of it and because of one fill rule.

The game's code shows a better place. Once per frame the drum engine asks the drums player which pads are down (the pad read, slot 53). The engine clock already holds the time that read is judged at. So the agent can decide each press inside the pad read, from the exact time, and answer the game's question there. Nothing is guessed, and a frame's length stops mattering.

The plan has five parts. It settles the two game facts the code could not. It measures whether the agent's own work made run 3's slow frames. It moves the press into the pad read. It stops leaving out a fill's gem when that fill needs an early hit to appear. Then it plays the same cut again and counts the misses.

## Two rows the main session settled

The planner asked for two rows. A second scout run wrote three: O16, a corrected O6 and a new O17. They are in the owner map below as the scout wrote them.

1. **O16, on which pad read a press goes down, is `split`.** The kit route picks the frame whose predicted judge time is nearest its target. The keys route sends on the first clock read at or past its target. Merging them into one rule is FT3's job (agent rule 15). The main session settled which side the merge keeps: the keys route's rule. The kit route's rule needs a prediction of the next frame's time. The user's words rule that out: "i don't accept guesses" and "it doesnt matter how long the frame takes".
2. **BG2's owner is O17, not O6.** O6 asks whether an activation passed over a fill under D102. Its owner is `allzero_activation`, Status `found`. BG2 asks a different question: does a passed-over fill appear when every note is hit on time? That is O17. Its owner is `early_fill_needs_timing`, applied to that fill's own figure. The engine works out each fill's figure but keeps only the first one, so O17 is `carry out` for the rest. BG1 does that carrying out.

## What the user asked for

The user's words, from session 7903d0ec-717c-4c8c-b80c-74216fed9fac. That session has no card yet, so these are the requirement and not Premise map rows.

- "this hwole fuckintg time i have been trying to get a run with no misses."
- "WHY ARE YOU STILL TRYING TO HIDE THIS??? NO!! MISSES ARE NOT INTENTIONAL!!"
- "why is the schedule always guessing when to make an input? why cant we just tie inputs directly to the game's frames?"
- "why do we need to know the wall clock? if you tie the press into the frame logic then it doesnt matter how long the frame takes."
- "i don't accept guesses. answer from the code how we can make this reliable."

Ruling D102, filed: "allow E1 paths. if you dont get the early fill you arent skipping anything, you still activate immediately".

In session 9da321d5 the user chose "Read the game code first". On the order of gems hit in one frame the user said: "I know you love inventing insane edge cases but this one doesnt even make sense. the frame is the smallest unit of time. there is no division within a frame." So owner-map row O13 is dropped. This plan neither uses it nor asks about it.

## What run 3 showed

Run 3 sent 23,200 presses and left out 61 fill gems. It dropped none. The game counted 4 missed notes. All four are fill gems the schedule left out and the game did not hand to the player. Their rows are lines 12, 13, 15 and 63 of `misses-1.csv`, and they match chords 4678, 4789, 5828 and 20795 in `press-1.csv` by note time. The numbers are from the run's files in `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\`, counted in this session with a short script that was not kept.

Two things made them.

**Slow frames broke the guess.** Over the whole run the song clock moved 0.253 ms per frame (median). Between game frames 56000 and 56320 it moved 0.539 ms per frame, and up to 1.11 ms. The squeeze-in at chord 4437 could find no frame inside its band and its row says `no_frame_in_band`. The same happened at chord 20561. I did not re-trace the chain from those two late presses to misses 4678, 4789 and 20795 through the Star Power log; row P34 marks that as unchecked, and LS4's report must trace it for any miss it sees.

**A fill that needs an early hit is left out anyway.** The schedule leaves out the gem of every fill the path passed over (`tools/replay_schedule.cpp` line 712). The search records a fill as passed over even when it only appears if an earlier note is hit early. The schedule presses that note on time, so the fill never appears, and the left-out gem is a missed note. Chord 5828 is that case by the earlier session's trace; row P35 marks it unchecked, and BG2's test finds the case from the engine's own numbers.

## Owner map

This is the scout's map. O13 is dropped as the user ruled. O3 and O4 had Status `none`; the game-code read of this session now answers them, so their Owner and Status cells name the new blocks IN-114 to IN-119. No other cell is changed.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: At what song time does the game judge a pad press? | Game: SP-30 and IN-95 (a press is judged at the engine clock `#8288+0x100` of the frame that first reads it). Kit agent's side: `JUDGE_FRAMES = 2` (`tools/ch_mcp/agent/press_schedule.ts:228`). It predicts `clockMs + JUDGE_FRAMES * stepMs` (line 827), with `stepMs` the running median of past clock steps (lines 819-825). It records the real value afterwards as `judgedMs` (lines 832-838). | SP-30: "A press through the frame's press route (slot 21) is judged at the frame clock." IN-95: "A press written as `GameManager.Update` returns is first read at the next frame's first engine call, and so is judged against that next frame's `songTime`." `press_schedule.ts:225-227`: "A press written on a frame is judged this many frame steps after the clock read on that frame: the clock is a frame old, and the write is read a frame later (IN-93...)". | `split`. The game's time is the next frame's `songTime`. The agent writes before that value exists and aims at a median guess. The real value only arrives later as `judged_ms` (SP-49). SP-30 also says "Whether a real press ever takes the slot 18 route is not known." |
| O2: When in a frame does the game read the pads, and which code reads them? | IN-113 (drums input update `0x100DE20`; drums player's input pick `0x1167F90`; the one slot that reads Rewired is slot 53, `0x33A880`). Frame order is IN-95. Where the kit agent writes is `placeHook`, `tools/ch_mcp/agent/kit.ts:1090-1113`, on `GameManager.Update`'s return. | IN-113: "the drums input update loads the engine clock and calls an interface method on the object at engine +0x2B0, handing it that clock ..." IN-95: "In one frame the game first raises Rewired's InputSourceUpdateEvent (IN-94), then runs `GameManager.Update`, which stores the new `GameManager.songTime`, then calls the drum engine's frame update one or more times." | `found`. Hydra has no owner for it ("Hydra never reads the running game", IN-113). |
| O3: Can a press written during a frame be read by the game in that same frame, so its judged time is known when the press is written? | IN-114, with IN-115 for how often the read runs. (Was: nothing answers it.) | IN-114: "So if code inside slot 53's Rewired read changes the answer for a pad, that pad is judged in that same engine update, at whatever the engine holds in +0x100 when the handler runs." | `found`, by the game's code. No run has done it; LS3 is the first. IN-117 (a press written at Rewired's input event) stays Unknown and this plan does not use it. |
| O4: How soon can one pad be pressed again and still count as a new hit (the game's rule)? | IN-119, with IN-118 for which of the two pad paths applies. (Was: none.) | IN-119: "two slot-53 calls that both get true from GetButtonDown give two presses" and, with the byte set, "a new press needs a slot-53 call that saw the pad not held". | `found`, by the game's code, for both paths. Which path the virtual kit takes is not settled by code; LS1 reads it. |
| O5: Does a given fill appear in the game (is its end gem flagged when the player reaches it), given the Star Power meter at that moment? | Game: FL-19 (`0x20DDB70`). When the meter reaches half, every fill whose start tick is within 4 beats of the current tick loses its flag. FL-32 draws the flagged gem while Star Power can activate (`0x20F57F0`). Hydra: `fill_e_offset` and `fill_refuses` (`src/core/model.h:368-370`); `activation_fill_deadline_ms` (`src/search/graph.cpp:62`); `kSpActivationBars = 2` (`src/core/timing.h:59`); `sp_ready_tick` (`src/core/model.h:640-645`). | FL-19: "every recorded fill whose start tick is at or before (current tick + 4 quarter notes) loses its record's active byte and its chord's 0x800 flag." `model.h:362-364`: "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window." `timing.h:58`: "an activation needs two banked bars of Star Power." | `split`. The game compares exact ticks at the moment the ready-making hit is credited. Hydra uses its own window setting, default 60 ms (FL-24: "Hydra assumes it, never checked"). FL-23 and FL-24 record the difference under D250 and D344. FL-25 shows a live case where the game did not offer a fill that Hydra's path expected. |
| O6: Does a fill the path passes over need an early hit on an earlier note to be passed over? | `allzero_activation(e_offset, skips, window_ms)` (`src/core/model.h:420`). It is built on `is_e0` (`model.h:374`) and fed by `Activation::e_offset` (`model.h:655`). The value is stamped by `recorded_e_offset` (`engine.cpp:63`), which `next->e_offset` at `engine.cpp:1959` uses. The engine's own passed-over fill is `p.skipped_e_offset`, set at `engine.cpp:1250`. | "Does an activation fit the all-0 rule (D102)? It passed over no fill, or exactly one that was its early fill (is_e0 holds for it: an E1). A player whose SP comes ready a little later never sees that early fill and activates on the next fill, so they skipped nothing." (`model.h:413-417`). `recorded_e_offset`: "Which fill an activation's early-fill offset is measured at: the first fill the path passed over, or the activation's own fill when it passed none." (`engine.cpp:60-62`). | `found` for the rule. Corrected from `carry out` by the second scout run: `Activation::e_offset` is already a stored field. `early_fill_needs_timing` answers a different question (O17), not this one. |
| O16: When a press's window holds several of the game's pad reads (frames), on which read does the press go down? | (a) `PressScheduler`'s per-frame loop in `tools/ch_mcp/agent/press_schedule.ts`: the contract block at lines 29-50, `distance`/`allowed` at 320-338, and the fire rule at 907-933. This is the kit route. (b) `play_chords` in `tools/ch_probe/experiments/play_chart.py:877`, docstring at 903-907. This is the keys route. | (a) "An entry goes down on the frame whose prediction is nearest its at_ms among the frames inside its band and its window: it fires now unless the next frame is also inside and nearer." (lines 42-44). Code: `fire = allowed(e, fb, now) && !(allowed(e, fb, next) && distance(e, fb, next) < distance(e, fb, now))`. (b) "Each press is sent on the first clock read at or past its judge target (Press.at_ms); the keys route adds no judge delay of its own, because nobody has measured when the game judges a key press." | `split`. FT3 merges them into one rule and keeps (b), because (a) needs a prediction of the next frame's time and the user's words rule that out ("i don't accept guesses"; "it doesnt matter how long the frame takes"). `src` has no owner. The comments at `tools/replay_schedule.cpp:1033-1036` and `tools/ch_probe/experiments/edge_probe.py:160` only describe (a). |
| O17: Does a fill the path passes over appear in the game when the player hits every note on time, or only if an earlier note is hit early? Asked per fill, against that fill's own deadline and the moment Star Power comes ready. | Rule: `early_fill_needs_timing(e_offset)` (`src/core/model.h:401`), which calls `timing_needs_hitting` (`:384`) on `early_fill_difficulty` (`:379`), with the figure `fill_e_offset(deadline_ms, ready_ms)` (`:368`). Gone-for-good side: `fill_refuses` (`:370`). Per-fill figure: `ready_class` (`src/search/engine.cpp:1056`) works it out for every upcoming fill, but only as a throwaway count. `engine.cpp:1248-1250` stores only the first passed-over fill's figure (`p.skipped_e_offset`) and, for the rest, ticks alone. | `early_fill_needs_timing` (`model.h:398-400`): "Does an early fill need timing (timing_needs_hitting)? A fill with time to spare spawns however the player hits the activation." `timing_needs_hitting` (`:381-383`): "A figure of 0.0 ms is still a timing to hit, not 'no timing' (D302)." Early-fill block (`:360-364`): "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window. The e_offset is how long before the deadline SP became ready (negative: after it)." `fill_refuses` (`:369`): "The fill refuses to spawn: SP became ready later than the window allows." | `found` for the rule, `carry out` for the figure of every passed-over fill after the first. The owner's words speak of "an early fill" and "the activation", so it answers O17 only when its argument is that fill's own figure. Its window is Hydra's own model of an early hit (FL-24, "Hydra assumes it, never checked"). The game's rule is FL-19 (O5). |
| O7: When does the game give a left-out fill gem to the player anyway? | Game: FL-31 (miss handler `0x20DCAD0`), SP-20, FL-46 (live evidence). Hydra has no code for it. | FL-31: "When Star Power can be activated, a missed fill-end note is granted as a hit (the first branch of the miss handler)." FL-46: when SP cannot activate at that gem (already on, or meter under half), "the same unhit gem is a missed note." | `found` (game side). Hydra side: "no owner: a grep of `src/` for a fill-end grant finds nothing; Hydra's paths hit every note" (FL-31). The grant needs the 0x800 flag still set, so it also depends on O5. |
| O8: When does Star Power end? | Game: SP-27 (`0x20F37E0`), SP-28 (`0x20F63B0`); the live end is `#8288+0x120` (`OFF_SP_END_TIME`, `tools/ch_probe/constants.py:140`). Hydra: `Activation::window_end_tick` (`model.h:725-730`), `Activation::deact_tick` (`model.h:724`). The schedule keeps two sets, `final_ends` and `sp_ends` (`tools/replay_schedule.cpp:700-714`). | `model.h:725-727`: "Where this window's Star Power is over as played." `replay_schedule.cpp:700-703`: "Two sets, each read from its own owner and neither from the other." SP-28: "if Star Power is on and the clock is at or past the stored end time, it calls the deactivation." SP-39: an early or late activation moves the end by r times the error. | `split`. The planned end (`window_end_tick`) and the game's stored end differ by the activation press's error (SP-39, SP-47). Whole tick against decimal time is open question Q-108. The schedule's `end_read_after` retimes the later presses from the live read, and the agent flags `retime_missed` when the retime has not arrived (`press_schedule.ts:115-116`). |
| O9: By when must a squeeze-in land? | Game: SP-29, SP-33. Hydra: `end_band` (`tools/replay_schedule.cpp:186-189`), `squeeze_end_at_lead_ms` (`:149`), `paid_by_sp_walk` and `after_sp_end` (`src/core/backend_value.h:28,34`). | SP-29: "a hit judged in a frame past the end is paid without Star Power"; a hit is paid inside only if its judged clock is below the end, or equal (SP-33). `backend_value.h:26-27`: "The SP walk pays every chord at or before the SP end." `replay_schedule.cpp:187`: "An end past the window's back edge leaves the whole window inside it." | `found`. The game decides by the frame clock, which O1 cannot predict. Hydra's band is in judge-time terms. |
| O10: Which fills does the schedule leave out, and which gems does a left-out chord still send? | `Activation::skipped_fill_ticks` (`model.h:702-707`), used at `replay_schedule.cpp:699,712,740`. `kept_gems` (`replay_schedule.cpp:84`) over `Chord::activation_note` (`src/core/model.cpp:327`). A left-out chord with no gem left gets no press (`:1102-1107`, D354 item 1). | `model.h:702-704`: "The fills the path was shown and passed over before this activation ... The search charges a skip only on a fill it could have taken (enough SP, deadline open)". `replay_schedule.cpp:81-83`: "Chord::activation_note owns the pad order." | `found`. `Path::trailing_skipped_fill_ticks` (`model.h:918`) is not read by the schedule, so fills passed over after the last activation are pressed in full. |
| O11: How far apart may two presses on one pad be in the schedule? | Schedule: only ordering ("strictly after"). `chain_judge_times` (`replay_schedule.cpp:478-499`) and `same_pad_floor` (`:440-461`) set no minimum gap in ms. Kit agent: `hold_frames` = `KIT_HOLD_FRAMES = 2` (`tools/ch_mcp/kit_tools.py:98`), plus `busy` (`press_schedule.ts:841-843,934`). | `replay_schedule.cpp:474-476`: "at any room above zero each press is checked to land strictly after the one before it". `press_schedule.ts:841-842`: "a pad lifted on this frame takes no new press until the next one." | `split`. The schedule allows any positive gap. The agent needs at least hold_frames + 1 frames (3 at the default). An entry the agent cannot place is dropped (O14). The game's own rule is O4. |
| O12: How wide is the game's hit window around a chord? | `window_side_ms` (`src/core/note_window.h:51-53`), `ChordTimes::sides_ms`. The schedule uses `first_judge_ms` and `last_judge_ms` (`replay_schedule.cpp:325-326`), one side for both ends. | `note_window.h:51`: "How far the window reaches on each side of a note, given the gaps to the notes before and after it." TM-26: "the early side reaches further than the late side." | `found`. The two-sided difference is recorded as an open split, Q-32 (TM-27). |
| O14: When does the kit agent give up on a press? | `drop()` (`press_schedule.ts:889-904`), the window tests (`:912-914`, `:926-929`), and `skipAtLoad`. Stop reasons are at `:118-127`. | `press_schedule.ts:47-50`: "An entry left with no frame inside its window is not sent: it is dropped, and its event says no_frame_in_band." | `found`. |
| O15: Which clock does the agent read each frame, and how old is it? | `onPlayFrame` (`kit.ts:1212-1230`) reads the engine clock `+0x100` through `clock_addr`. IN-93. | IN-93: "the engine clock read on a frame equals the `songTime` read on the frame before." `press_schedule.ts:33`: "The clock this hook reads is one frame old." | `found`. |

How the plan uses the three split rows. For O1 the plan keeps the game's owner and removes the agent's guess. For O11 the plan makes the agent's pad gap the game's own rule (O4) and keeps the schedule's "strictly after" as it is. For O5 the schedule keeps reading Hydra's one owner, `fill_e_offset`; no third rule is added, and the difference from the game stays a named miss cause before LS4.

## Global constraints

- No agent builds or runs a test that needs a build. The main session builds once per wave and runs the C++ tests. Agents run only the Python tests their task names, with `py -I`.
- Nobody runs a full-library test. C++ tests use `testdata/input`. Live runs use the run-3 cut.
- No agent runs the game. The live steps are the main session's, each after the user's go.
- Every executor reads `docs/agents/brief-preamble.md` first and writes a status line every 5 minutes with `status_append.ps1`.
- A new game address goes in `tools/ch_mcp/pad_read.json`, the way the miss trace keeps its own in `tools/ch_mcp/miss_trace.json`. It does not go in `tools/ch_probe/constants.py`, because every address there needs a facts-table row and the table cannot be rebuilt today (P40).
- A live step's result is written to its page in `docs/clone-hero/` in the same commit that records the run.
- Every run report leads with the miss count and each miss's traced cause. A missed note is never called "declined" or intended, whatever the press log's `send` column says.

## Tasks

FT1, M1, BG1 and DOC1 are independent and start together. FT2 follows FT1's merge and LS1. BG2 follows BG1 and PF3. FT3 follows LS1 and LS3. SC1 follows FT3. Each task is sized for one executor: about 100 tool calls and 20 minutes. A task has no earlyStart unless it says so.

### DOC1: bring the reference's counts and live-check list up to date

This plan's first commit added six blocks to page 07 (IN-114 to IN-119) and corrected IN-113 and IN-95. Two pages I did not own still need to match. DOC1 updates the block counts in `docs/clone-hero/README.md` with `docs/audit/2026-11-08-clone-hero-unknowns/main/recount_labels.py`, and adds IN-117 to `docs/clone-hero/live-checks.md` and to page 07's "Rows waiting on a live run". It also runs `py -I tools/ch_mcp/dump_facts.py --check` for build 6142 once and puts the exact output in its report. It does not edit `docs/clone-hero/code/facts-6142.tsv` by hand. This settles P40.

Owned files: `docs/clone-hero/README.md`, `docs/clone-hero/live-checks.md`, `docs/clone-hero/07-internals.md` (the "Rows waiting" line only).
Tests it may run: `py -I tools/ch_mcp/tests/test_dump_facts.py`.
Acceptance Criteria:
- The README's row for page 07 equals what `recount_labels.py` prints for it. The executor's report quotes the script's line.
- The report holds the `--check` output word for word, and the facts table has no diff.

### FT1: the run says which pad path the kit is on

Uses O4 (IN-118) and O3 (IN-115). The kit agent reads two fields of the song's drums player and `ch_run_chart` prints them on a new "pad read" line: the byte at +0x218 (clear means the GetButtonDown path, set means the GetButton path) and whether the pointer at +0x1F0 is null. The player comes from the path the agent already walks (`engineByPath`, P24). The two offsets, slot 53's address and its first bytes go in a new `tools/ch_mcp/pad_read.json`, each with the listing line it was read from. The line is also kept in `kit-<n>.jsonl`. The agent changes nothing in the game for this.

Owned files: `tools/ch_mcp/pad_read.json` (new), `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/game_tools.py`, `tools/ch_mcp/tests/test_kit_tools.py`, `tools/ch_mcp/tests/test_game_tools.py`, `docs/agents/clone-hero-mcp.md`.
Tests it may run: `py -I tools/ch_mcp/tests/test_kit_tools.py`, `py -I tools/ch_mcp/tests/test_game_tools.py`.
Acceptance Criteria:
- A test feeds the reply builder each of the four field combinations and checks the line names the path and the list in words. It fails if a set byte is reported as the GetButtonDown path.
- A test checks the run stops at "pad read", before the play, when the agent's reply lacks either field. It fails if a missing field is printed as a default.
- The main session rebuilds the kit agent (`npm run build:kit`) and calls `ch_reload` before LS1.

### M1: measure the agent's own time in each frame

This is scope item 5. IN-96 shows the agent's work can lengthen frames, but "rests on these two runs, not on a timing of the agent itself". So M1 measures and assumes nothing. It has two halves.

The first half needs no run. A new script `tools/ch_mcp/slow_frames.py` reads a run's `frame_clock-<n>.csv` and `press-<n>.csv`. It sorts the frames by clock step into ten equal groups and prints, for each group, the median step and how many presses went down and came up per frame. Run on run 3's files it says whether the slow frames were the busy ones. It uses no threshold.

The second half adds the timing itself. The kit agent's play hook reads a high-resolution counter when it starts and when it ends, and the frame clock log gains a third column, `hook_us`. `slow_frames.py` prints the median `hook_us` per group when the column is there.

Owned files: `tools/ch_mcp/slow_frames.py` (new), `tools/ch_mcp/tests/test_slow_frames.py` (new), `tools/ch_mcp/agent/kit.ts` (the frame log and the play hook's two counter reads only), `tools/ch_mcp/kit_tools.py` (the frame clock layout), `tools/ch_probe/experiments/play_chart.py` (`FRAME_CLOCK_COLUMNS`), `tools/ch_mcp/agent/frame_dry_run.py` (reads the old two-column log and the new one).
Tests it may run: `py -I tools/ch_mcp/tests/test_slow_frames.py`, `py -I tools/ch_mcp/tests/test_frame_dry_run.py`, `py -I tools/ch_mcp/tests/test_kit_tools.py`.
Acceptance Criteria:
- A test runs the script on a saved piece of run 3's two files (frames 56000 to 56320 and the press rows that fall in them, copied into the test's data folder). It checks every frame lands in exactly one group and the groups' press counts add up to the rows fed. It fails if a frame is counted twice or dropped.
- A test checks a two-column log still reads, and that the script then prints "no hook time in this log" and no number. It fails if a missing column reads as zero.
- The executor's report holds the script's output on run 3's full files. It says in one sentence whether the slowest group had more presses per frame than the middle group, and that this alone does not show cause.

FT1 and M1 both edit `kit.ts` and `kit_tools.py`, in different functions. They run in parallel on their own branches and the main session merges FT1 first.

### FT2: a one-pad probe that answers the game inside the pad read

Uses O2, O3 (IN-114, IN-115), O4 (IN-118, IN-119) and O15. This is the smallest piece that tries the new press. A new tool, `ch_kit_read_probe(pad, at_ms, reads)`, hooks slot 53 at the address in `pad_read.json` and refuses unless its first bytes match. While slot 53 runs, it answers Rewired's button read for the one action the kit's map binds that pad to (P23), on `reads` pad reads in a row, starting at the first read whose engine clock is at or past `at_ms`. On the GetButton path it answers the held read instead, as IN-118 says that path asks. It answers the strength read too, with the value `kit_tools.pad_axis` gives, because on the GetButtonDown path the game reads a hit's strength during the same pad read (P22). The Rewired methods are found by name, as `kit.ts` already finds Rewired's methods, so no Rewired address is stored.

For each pad read from 50 before the first answer to 50 after the last, the probe logs the game frame, how many pad reads that frame has had, the engine clock (O15's `clock_addr`) and the engine's score. Every hook comes out when it ends, through the one `unhook` path. Like `ch_kit_frame_probe` it takes a `seconds` argument that bounds the run. `FRAME_PROBE_SECONDS` is 5, so the main session passes a `seconds` that covers the wait from the call to `at_ms`.

Waits for: LS1 (P13 decides which Rewired read it answers).
Owned files: `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/agent/padread.ts` (new), `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/server.py` and `tools/ch_mcp/front.py` only if a new tool must be listed there, `tools/ch_mcp/tests/test_kit_tools.py`, `tools/ch_mcp/tests/test_server.py`, `docs/agents/clone-hero-mcp.md`.
Tests it may run: `py -I tools/ch_mcp/tests/test_kit_tools.py`, `py -I tools/ch_mcp/tests/test_server.py`.
Acceptance Criteria:
- A test feeds the probe's reply reader a log where the score rises between the answered read and the next one, and checks the verdict is PASS; then a log where it rises one read later, and checks FAIL. It fails if a one-read-late judge passes.
- A test feeds a log where one frame holds two pad reads and checks the reply says so and ends FAIL (P14).
- A test checks the reply for two answered reads states the hits counted and the number IN-119 gives for the path in `pad_read.json`'s reply, and ends FAIL when they differ.
- A test checks the tool refuses, with nothing hooked, when the entry bytes differ.

### FT3: the play decides each press inside the pad read

Uses O1, O3, O4, O11, O14, O15 and O16. O16 is `split`, so FT3 is also its merge: after FT3, both routes go down on the first read at or past the target. The pick is coded once in each process (`PressSchedule.step` for the kit route; `play_chords` for the keys route, which is already this pick and is not edited).

The play's hook moves from `GameManager.Update`'s return to slot 53. On each pad read the agent reads the engine clock, which is the exact time this read is judged at (IN-114). `PressSchedule.step` takes that time as the judge time of a press sent now. `JUDGE_FRAMES`, the median step and the two-frames-later bookkeeping leave the kit route's pick. Each press event reports the read's clock as `judged_ms`; `predicted_judge_ms` stays in the log and is empty on these rows.

A press goes down on the first pad read whose time is at or past its judge target (`at_ms`) and, on the kit route, inside its band and window. The pick is the keys route's rule (P21), now the one pick for both routes (row O16). The band, the window, the drop, the later groups and the retime are the owners they are today (O14). One part of the fallback does change, because it reads a prediction today: the kit route marks `no_frame_in_band` when this frame is past the band, or when this frame is before the band and the predicted next frame is past it (`press_schedule.ts:918-921`, the `next > band.to_ms` test). With no prediction, FT3 keeps only the first half: a read past the band's back edge marks `no_frame_in_band` and falls back as today. A read before the band does not fire the press and marks nothing. The keys route has no band today and FT3 adds none to it; the pick the two routes share is only "first read at or past the target".

How soon a pad repeats is the game's rule and no longer the agent's hold (O4, O11). On the GetButtonDown path a pad may be answered on back-to-back reads. On the GetButton path a pad answered on one read is answered not-held on the next before it may go again. The kick is read with GetButtonDown on both paths. The path comes from FT1's read at the start of the play. `KIT_HOLD_FRAMES` stays for `ch_kit_press` and the menus.

The agent no longer writes the kit's elements during a play. It answers the game's reads inside slot 53, as FT2's probe does, for the actions of each press's elements, with each press's strength.

`frame_dry_run.py` plays the same `step`, so it follows the change: each logged frame is one pad read at the clock the log holds.

Waits for: LS1 (P13, P14), LS3 (P12, P39).
Owned files: `tools/ch_mcp/agent/press_schedule.ts`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/agent/padread.ts`, `tools/ch_mcp/agent/frame_dry_run.py`, `tools/ch_mcp/kit_tools.py`, `tools/ch_probe/experiments/play_chart.py` (the kit route's message and its docstring), `tools/ch_probe/experiments/edge_probe.py` (the `_moved` docstring, which describes the nearest-frame pick), `tools/replay_schedule.cpp` (only the comment at lines 1033-1036 that says "the frame pick takes the frame nearest the aim"; BG2 edits other parts of the file), `tools/ch_mcp/tests/test_press_schedule.py`, `tools/ch_mcp/tests/test_frame_dry_run.py`, `docs/agents/clone-hero-mcp.md` ("The shape of a live run", the kit route's paragraph).
Tests it may run: `py -I tools/ch_mcp/tests/test_press_schedule.py`, `py -I tools/ch_mcp/tests/test_frame_dry_run.py`, `py -I tools/ch_mcp/tests/test_kit_tools.py`.
Acceptance Criteria:
- A test plays a schedule over run 3's slow stretch (the saved clocks of frames 56000 to 56320) and checks every sent press reports a `judged_ms` equal to the clock of the read it went down on. It fails if any press is timed from a predicted step.
- A test doubles and halves the clock steps between two runs of one schedule and checks each press goes down on the first read at or past its target in both. It fails if frame length changes which side of the target a press lands.
- A test checks no sent press has a `judged_ms` outside its band unless its event says `no_frame_in_band`, and none outside its window at all.
- A test feeds a press whose band lies between two reads and checks it is marked `no_frame_in_band` only on the first read past the band's back edge, and not on the read before the band. It fails if the old `next > band.to_ms` test is still used.
- Three tests cover the pad gap: two presses on one pad go down on back-to-back reads on the GetButtonDown path; on the GetButton path the second waits one read; two kicks go down on back-to-back reads on both paths. Each fails if the other path's rule is applied.
- A test checks a play started without the pad path refuses to start. It fails if a path is assumed.
- `py -I tools/ch_mcp/tests/test_press_schedule.py` passes, and the report says how many of its tests were rewritten because they pinned the old prediction.

### SC1: the dry run lists every press the real frames could not fit

This is scope item 3. Uses O11 and O14. The check that packed presses fit the game's frames is the dry run, because it plays the agent's own pick over the read times a real run logged (P20). SC1 makes its report name each press that was dropped or went down outside its band: the chord, the pad, the band and the two reads either side of it. It adds no gap rule of its own, and the schedule gets no fixed pad gap: the `--pad-gap-ms` pass on `scratch/pad-timing` stays unmerged.

SC1's executor also reads `schedule-cut.json` and `builds-1.json` from the run-3 folder and says in its report which build wrote the cut (P47). The cut holds a `pad_gap_ms` key (P36).

Waits for: LS1 (P13), LS3 (P12).
earlyStart: yes. It may be cut from FT3's branch once FT3's executor has committed, before FT3's review, because both edit `frame_dry_run.py`.
Owned files: `tools/ch_mcp/agent/frame_dry_run.py`, `tools/ch_mcp/tests/test_frame_dry_run.py`, `docs/agents/clone-hero-mcp.md` ("A dry run of the frame picker, with no game").
Tests it may run: `py -I tools/ch_mcp/tests/test_frame_dry_run.py`.
Acceptance Criteria:
- A test plays a small schedule with two same-pad presses closer than the logged reads allow on the GetButton path, and checks the report names the second press, its band and the reads beside it. It fails if the report only counts.
- A test checks the same schedule on the GetButtonDown path reports nothing.
- The executor's report holds the dry run's output for the cut schedule on run 3's frame clock, for the pad path LS1 found. The main session quotes that list before LS4.

### BG1: the search keeps the early-hit figure of every fill it passes over

Uses O17 (`carry out` for the per-fill figure). Today `Engine::branch_activate` works out `fill_e_offset` for each fill a path passes over and keeps only the first (P27). BG1 keeps each one, beside the tick the same lines already keep: `Activation` gains a list parallel to `skipped_fill_ticks`, filled by `branch_activate`'s own `e_offset` and copied out where `skipped_fill_ticks` is. No new rule is written and `Activation::e_offset` is unchanged. The executor carries the list through every place that rebuilds or copies an activation's `skipped_fill_ticks` on the way to `hydra_replay schedule`, and names each place in its report. No screen reads the new list, so nothing the user sees changes.

The saved record keeps a path's string and sums computed from it, not its passed-over list (P37), so no stored version changes. The executor confirms that `path_row_of` reads nothing from the new list and says so in its report.

Owned files: `src/core/model.h`, `src/search/engine.cpp`, `tools/replay_json.cpp`, `tests/test_fills_and_skips.cpp`.
Tests it may run: none (they need a build). The main session runs `hydra_tests` for `tests/test_fills_and_skips.cpp`.
Acceptance Criteria:
- A test over `testdata/input` checks that on every activation of every path the new list is as long as `skipped_fill_ticks`. It fails if one fill's figure is not kept.
- The same test checks that whenever an activation passed over at least one fill, the list's first figure equals `Activation::e_offset`, the value the engine already records. It fails if the list is filled from anything but `branch_activate`'s own figure.
- A test on a chart written for it, with two fills passed over before one activation and Star Power coming ready after the second fill's deadline, checks the second figure is below zero and the first is not. It fails if every entry repeats the first.

### BG2: a fill's gem is left out only when the fill appears with on-time presses

This is scope item 4. Uses O17 (on BG1's per-fill figure) and O10, under D102. It does not call O6's `allzero_activation` and adds no condition of its own to either owner. O5 stays a named miss cause.

The schedule's left-out set is built from each activation's `skipped_fill_ticks` (P25). BG2 keeps that owner and asks one more owner about each fill: `early_fill_needs_timing`, on that fill's own figure from BG1. When the fill needs an early hit, the schedule sends every press on time, so the player does not get that fill, and under D102 they "arent skipping anything". The chord is then pressed in full. When the fill has time to spare it "spawns however the player hits the activation", and its gem is left out as today. The schedule times no early hit for anyone.

The schedule also writes each passed-over fill's tick, figure and whether its gem is left out into its activation's entry, so a run report can read them. `docs/development.md`'s description of the schedule file gains those keys.

Blocked by: BG1 and PF3's merge (see "How this plan sits beside PF3").
earlyStart: yes. Once PF3 is on main, BG2 may be cut from BG1's branch as soon as BG1's executor has committed, before BG1's review.
Owned files: `tools/replay_schedule.cpp` (the left-out set and the activation's entry only), `tests/test_replay_schedule.cpp`, `docs/development.md`, `docs/agents/clone-hero-mcp.md` (the one sentence on what the schedule leaves out).
Tests it may run: none (they need a build). The main session runs `hydra_tests` for `tests/test_replay_schedule.cpp`.
Acceptance Criteria:
- A test over `testdata/input` checks, for every chord of every schedule, that it is left out exactly when its tick is in an activation's `skipped_fill_ticks` and `early_fill_needs_timing` is false for that fill's figure. It fails if a fill that needs an early hit is still left out. It also fails, by name, if the corpus holds no fill of either kind, so the test never passes on nothing.
- A test on BG1's written chart checks the second fill's chord sends all its gems and carries no `kept_gems`.
- A test checks each activation's entry lists every passed-over fill with its figure, and that the count equals `skipped_fill_ticks`' size.

### FIN: remove the plan and close the handoff

When LS4 has passed and its results are on the pages, the last merge removes `docs/superpowers/plans/2026-11-26-frame-tied-press.md`. Any line that still names it gets the `(removed; git show <commit>:<path>)` form. The handoff on branch `claude/handoff-frame-tied-press-plan` is never merged and never cited; that branch and its worktree are deleted in the same merge, by the main session.

Owned files: this plan file; any doc line that names it.
Tests it may run: none.
Acceptance Criteria:
- `git grep 2026-11-26-frame-tied-press` finds only lines in the removed form.
- `git branch --list claude/handoff-frame-tied-press-plan` prints nothing.

## How this plan sits beside PF3

PF3 is on `claude/rt-pf3`, reviewed and not merged. Its diff changes how `tools/replay_schedule.cpp` places a chain of moved presses: each press gets room inside its window and aims at the middle of its stretch, and a press with no room refuses its chord. It also changes `tools/ch_mcp/game_tools.py` and adds tests to `tests/test_replay_schedule.cpp`.

This plan does not touch chain placement. BG2 edits a different part of `replay_schedule.cpp` (the left-out set) and adds tests to the same test file, so BG2 is cut from a tip that already holds PF3. PF3's room is also what makes "first read at or past the target" land inside the band: a target in the middle of its stretch has half the stretch after it. Getting PF3 merged is the main session's work and not a task here. If PF3 cannot merge, BG2 is cut from main and PF3 takes the conflict.

## The live steps

Every step uses the run-3 target: the cut schedule `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\schedule-cut.json`, its song folder, a human start with the kit on the System Player, and run 3's `frame-settings.json` values. The main session waits for a run's `misses-<n>.csv` to appear before `ch_stop`, for at most 2 minutes; if it has not appeared, the step stops and reports that.

### LS1: read which pad path the kit is on

Calls: `ch_start` (seen: pad-timing live-3), `ch_run_chart` (never tried), `ch_stop` (seen: pad-timing live-3)

Settles P13 and P14. `ch_run_chart` is marked never tried because FT1 changes it. The run plays the cut with today's agent.

Known unfixed miss causes for this run: all of run 3's. The agent still guesses each judge time, so a slow stretch can push a squeeze-in out of its band. The schedule still leaves out the gem of a fill that needs an early hit. Run 3 missed 4 notes this way, and this run is expected to miss about as many. It is a fact-finding run and not a no-miss attempt.

Pass: the "pad read" line names one path and says whether the timed list is null. Fail: the line is missing or the run stops at "pad read".
Cap: one run. The result goes to IN-118 and IN-115 in the same commit.

### LS2: time the agent's hook on the cut

Calls: `ch_start` (seen: pad-timing live-3), `ch_run_chart` (never tried), `ch_stop` (seen: pad-timing live-3)

Settles P38. `ch_run_chart` is marked never tried because M1 changes its frame log.

Known unfixed miss causes for this run: the same as LS1, about 4 misses expected.

Pass: `frame_clock-<n>.csv` has a `hook_us` value on every row, and `slow_frames.py` prints ten groups. The report then says, with the numbers, whether the slowest group's hook time is longer than the middle group's. Either answer is a result. Fail: the column is missing or empty.
Cap: one run. The result goes to IN-96.

### LS3: answer one pad inside the pad read

Calls: `ch_start` (seen: pad-timing live-3), `ch_attach` (seen: LS-D1b run 1), `ch_kit_setup` (seen: LS-D1b run 1), `ch_kit_read_probe` (never tried), `ch_stop` (seen: pad-timing live-3)

Settles P12 and P39. The main session picks `pad` and `at_ms` from the cut schedule: the earliest chord with one pad gem that has the same pad again inside its window. It starts the probe just before the song's clock reaches `at_ms` and passes `seconds` to cover the wait. `reads` is 2.

Known unfixed miss causes for this run: the probe presses one pad twice and nothing else. Every other note the song reaches before `ch_stop` goes unpressed and the game counts it missed. The report gives that count from the game's own stats and does not call it anything else.

Pass: every logged frame holds exactly one pad read; the score rises between the first answered read and the next read; and the hits counted on the two answered reads equal what IN-119 says for the path LS1 found. The report also gives the median clock step with the hooks in, beside LS2's. Fail: any of the three is false. A fail means the code reading is wrong somewhere, and FT3 does not start.
Cap: two runs, the second only for a different `at_ms` if the first found no note under the pad. The result goes to IN-114, IN-115 and IN-119.

### LS4: play the cut with presses decided at the pad read

Calls: `ch_start` (seen: pad-timing live-3), `ch_run_chart` (never tried), `ch_stop` (seen: pad-timing live-3)

Uses the schedule the main session makes again with the merged `hydra_replay` (BG1, BG2, PF3) and cuts with the same `cut_schedule.py`. `ch_run_chart` is marked never tried because FT3 changes how it presses.

Known unfixed miss causes, which the go request states with this run's own counts:
- A passed-over fill whose Star Power comes ready within one frame of its deadline. Hydra decides it by chart time (O5) and the game by the tick of the frame the hit is credited on (FL-19). The count is the fills in the cut schedule whose figure from BG2 is within one largest logged clock step of zero.
- Every press SC1's dry run lists as not fitting run 3's frames.
- A frame so long that no pad read falls inside a band. No press rule can fix that; the row will say `no_frame_in_band`.
- A press that waits on a Star Power end whose retime has not arrived; its row says `retime_missed` (O8).

Pass: `misses-<n>.csv` has no row whose outcome is `missed`; `press-<n>.csv` has no dropped row and no `no_frame_in_band` or `retime_missed` note; every `judged_ms` is inside its press's band; and the Star Power watch shows the schedule's activations and no other. Fail: anything else.
The report leads with the miss count. For each miss it gives the chord, the row, and the cause traced through the press log, the Star Power log and the schedule's fill figures.
Cap: two runs. After a second fail the main session stops and puts the design to the user before any third run.

## Questions

None. The two rows asked for at the top go to the main session, not to the user.

## Out of scope, for the user to approve

- Changing how the schedule packs presses on one pad. SC1 reports what does not fit; what to change, if anything, is decided after that report and LS1's pad path.
- Fills passed over after the last activation (`Path::trailing_skipped_fill_ticks`, O10). The schedule presses them in full today and this plan leaves that.
- The window's two sides (Q-32, O12) and whole tick against decimal time at the Star Power end (Q-108, O8).
- IN-117, a press written at Rewired's input event. The plan answers the game inside the pad read and does not need it.
- Rebuilding `docs/clone-hero/code/facts-6142.tsv`. `dump_facts.py --tsv` is reported to reject page addresses the dump lists only under a generic instance (P40); fixing the tool is its own work.
- Session cards for the sessions that have none.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The run says which pad path the kit is on, and never assumes one | FT1; FT3 "refuses to start" | FT1, FT3 | FT1's four-combination test and its missing-field test; FT3's refuse-without-path test; LS1's pass line |
| Scope item 5 measures before it assumes | M1 | M1 | M1's group test and missing-column test; LS2's pass line |
| A pad answered inside the pad read is judged in that same update, at the clock the agent read | FT2; LS3 | FT2 | FT2's one-read-late test; LS3's score-rise pass line |
| One pad read per frame | FT2; LS3 | FT2 | FT2's two-reads-in-a-frame test; LS3's first pass line |
| Each press reports the real time it was judged at | FT3 | FT3 | FT3's slow-stretch test (`judged_ms` equals the read's clock) |
| Frame length never changes which read takes a press | FT3 | FT3 | FT3's doubled-and-halved-steps test |
| No press is judged outside its window, or outside its band without saying so | FT3 | FT3 | FT3's band-and-window test; LS4's pass line |
| A pad repeats by the game's rule for its path, and the kick by its own | FT3 | FT3 | FT3's three pad-gap tests |
| The probe and the play refuse to hook when slot 53's first bytes differ | FT2 | FT2 | FT2's entry-bytes test |
| The fit check uses real read times and names each press that does not fit | SC1 | SC1 | SC1's two tests; its report on run 3's frame clock |
| No fixed pad gap is added to the schedule | SC1 | SC1 | SC1's reviewer checks the diff holds no gap constant; `--pad-gap-ms` is absent from main's `replay_schedule.cpp` |
| The search keeps every passed-over fill's figure, from its own code | BG1 | BG1 | BG1's length test, first-equals-`e_offset` test and written-chart test |
| A fill that needs an early hit is pressed in full; one with time to spare is left out | BG2 | BG2 | BG2's corpus test and written-chart test |
| BG2's corpus test never passes on nothing | BG2 | BG2 | The test's own named failure when a kind is absent |
| The schedule file lists each passed-over fill with its figure | BG2 | BG2 | BG2's entry test |
| No screen changes | BG1 | BG1 | BG1's report names every reader of the new list; the reviewer checks none is under `src/app`, `src/ui` or `src/pathbuilder` |
| No full-library run; tests use `testdata/input` and the run-3 cut | Global constraints | BG1, BG2, all live steps | Each test's input is named in its Acceptance Criteria; each live step names the cut |
| No agent builds or runs a built test | Global constraints | BG1, BG2 | Their "Tests it may run: none" lines |
| Each live run names its known unfixed miss causes first | The live steps | LS1 to LS4 | Each step's "Known unfixed miss causes" paragraph, shown in the go request |
| Every run report leads with the miss count and each miss's traced cause | Global constraints; LS4 | LS1 to LS4 | The main session's report; LS4's report line |
| A miss is never called declined or intended | Global constraints | LS1 to LS4 | The main session's report, read by the user |
| A live result reaches its page in the run's commit | Global constraints | LS1 to LS4 | Each step's last line names the blocks |
| The reference's counts and live-check list match the six new blocks | DOC1 | DOC1 | DOC1's quoted `recount_labels.py` line |
| The facts table is not edited by hand | DOC1 | DOC1 | DOC1's "no diff" criterion |
| A run stops after two failed tries and the design goes to the user | LS4 | LS4 | LS4's cap line |
| The plan file and the handoff branch leave with the last merge | FIN | FIN | FIN's two commands |
| O13 is neither used nor asked | "What the user asked for" | all | The reviewer finds no task or question on order inside one frame |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Slot 53 tests a byte of the drums player at +0x218 to pick its pad path. | code | `docs/clone-hero/code/6142/drums_input_source.asm:55` `cmp byte ptr [r13 + 0x218], 0` | checked 2026-11-26 |
| P2: With that byte clear, slot 53 reads the pads with GetButtonDown. | code | `docs/clone-hero/code/6142/drums_input_source.asm:66` `Rewired.Player$$GetButtonDown` | checked 2026-11-26 |
| P3: With that byte set, slot 53 reads the pads with GetButton and compares each with a copy at +0x21C that it stores at the end. | code | `docs/clone-hero/code/6142/drums_input_source.asm:221` `Rewired.Player$$GetButton` and `docs/clone-hero/code/6142/drums_input_source.asm:400` `lea rcx, [r13 + 0x21c]` and `docs/clone-hero/code/6142/drums_input_source.asm:494` `movsd qword ptr [r13 + 0x21c], xmm0` | checked 2026-11-26 |
| P4: Slot 53 never reads the time it is handed; no line of it uses the register that carries it. | code | `docs/clone-hero/code/6142/drums_input_source.asm:1-501` `mov r11, rsp` | checked 2026-11-26, the whole listing read |
| P5: The drums input update loads the engine clock from +0x100 and hands slot 53 the record at +0x2A4. | code | `docs/clone-hero/code/6142/drums_input_update_100DE20.asm:20` `movsd xmm6, qword ptr [rcx + 0x100]` and `docs/clone-hero/code/6142/drums_input_update_100DE20.asm:46` `lea r8, [rbx + 0x2a4]` | checked 2026-11-26 |
| P6: The engine's frame update stores its bool at +0x290, runs the clock mover first, and skips the input update when the byte is clear. | code | `docs/clone-hero/code/6142/base_frame_update_20F4550.asm:14` `mov byte ptr [rbx + 0x290], dil` and `docs/clone-hero/code/6142/base_frame_update_20F4550.asm:17` `call 0x1820f4950` and `docs/clone-hero/code/6142/base_frame_update_20F4550.asm:22` `cmp byte ptr [rbx + 0x290], 0` | checked 2026-11-26 |
| P7: BasePlayer.Update calls the frame update once with the bool set when neither of its two loops ran. | code | `docs/clone-hero/code/6142/baseplayer_update_20A1B0.asm:144` `test dil, dil` and `docs/clone-hero/code/6142/baseplayer_update_20A1B0.asm:154` `mov r8b, 1` | checked 2026-11-26 |
| P8: The drums player's slot 36 returns false when its pointer at +0x1F0 is null. | code | `docs/clone-hero/code/6142/drums_player_slot36_339E00.asm:13` `cmp qword ptr [rbx + 0x1f0], 0` | checked 2026-11-26 |
| P9: The nested frame updates carry the bool clear, and the clock mover puts the outer byte back. | code | `docs/audit/drum-lanes/play/f20f6ff0_next_event.asm:100` `xor r8d, r8d` and `docs/clone-hero/code/6142/engine_clock_update_20F4950.asm:68` `mov byte ptr [rbx + 0x290], sil` | checked 2026-11-26 |
| P10: The byte at +0x218 is stored once, from a slot test that asks Rewired for joystick-type maps (type 2). | code | `docs/clone-hero/code/6142/drums_player_init_33C380.asm:11` `mov byte ptr [rbx + 0x218], al` and `docs/clone-hero/code/6142/slot_mode_test_337920.asm:31` `mov edx, 2` | checked 2026-11-26 |
| P11: A pad answer changed inside slot 53 is judged in the same engine update, at the engine clock, and nothing on the direct path moves that clock in between. | data | `IN-114` | checked 2026-11-26; I read slot 53, the input update and the frame update myself, and took the poll, the press handler and the scan for clock stores from the block |
| P12: Answering Rewired's button read from a hook while slot 53 runs works in the live game, and the press is judged in that update. | unchecked | `IN-114` says no run has answered a pad inside slot 53 | LS3; blocks FT3, SC1 |
| P13: Which pad path the virtual kit is on in a kit run. | unchecked | `IN-118` says the code does not settle it | LS1; blocks FT2, FT3, SC1 |
| P14: The drums player's +0x1F0 is null in a human kit run, so slot 53 runs once per frame. | unchecked | `IN-115` says what +0x1F0 holds in a human run was not read | LS1; blocks FT2, FT3 |
| P15: Two newly-down reads in a row are two presses on the GetButtonDown path; on the GetButton path a new press needs a read that saw the pad not held; the kick is GetButtonDown on both. | data | `IN-119` and `IN-118` | checked 2026-11-26 |
| P16: Rewired's GetButtonDown ends by jumping to a stored-state reader and calls no controller on the way. | code | `docs/clone-hero/code/6142/rewired_getbuttondown_1F39540.asm:36` `jmp 0x181ecff20` | checked 2026-11-26; the state reader itself I took from IN-116 |
| P17: The kit agent predicts a press's judge time as the clock plus two median steps. | code | `tools/ch_mcp/agent/press_schedule.ts:228` `export const JUDGE_FRAMES = 2;` and `tools/ch_mcp/agent/press_schedule.ts:827` `const nowMs = stepMs === null ? null : clockMs + JUDGE_FRAMES * stepMs;` | checked 2026-11-26 |
| P18: The kit route picks the frame nearest the target and compares this frame with a predicted next one. | code | `tools/ch_mcp/agent/press_schedule.ts:42` `An entry goes down on the frame whose prediction is` and `tools/ch_mcp/agent/press_schedule.ts:931` `fire = allowed(e, fb, now)` | checked 2026-11-26 |
| P19: A pad the agent lifts on a frame takes no new press on that frame, and the kit's hold is 2 frames. | code | `tools/ch_mcp/agent/press_schedule.ts:841` `a pad lifted on this frame takes no new press` and `tools/ch_mcp/kit_tools.py:98` `KIT_HOLD_FRAMES = 2` | checked 2026-11-26 |
| P20: The dry run already plays a real run's frame clock log through the agent's own step. | code | `tools/ch_mcp/agent/frame_dry_run.py:18` `a frame clock log a run wrote` | checked 2026-11-26 |
| P21: The keys route sends each press on the first clock read at or past its judge target. | code | `tools/ch_probe/experiments/play_chart.py:904` `press is sent on the first clock read at or past its judge target` | checked 2026-11-26 |
| P22: On the GetButtonDown path the game takes a hit's strength from GetAxis during the same pad read. | code | `docs/clone-hero/code/6142/lane_velocity_337E10.md:5` `the value is round((GetAxis - 0.5) * 2 * 127)` | checked 2026-11-26 |
| P23: The kit's map read-back gives the Rewired action id each kit element is bound to. | code | `tools/ch_mcp/agent/kit.ts:329` `action_id: a.method<number>("get_actionId").invoke(),` | checked 2026-11-26 |
| P24: The agent's pointer path already returns the song's one live player, and the play hook sits on GameManager.Update's return and reads the engine clock there. | code | `tools/ch_mcp/agent/kit.ts:1605` `return { engine: hex(engine.handle), game_manager: hex(self),` and `tools/ch_mcp/agent/kit.ts:1111` `each(this.self as NativePointer);` and `tools/ch_mcp/agent/kit.ts:1222` `const clockMs = p.clock.readDouble() * MS_PER_S;` | checked 2026-11-26 |
| P25: The schedule leaves out the gem of every fill in every activation's passed-over list. | code | `tools/replay_schedule.cpp:712` `declined.insert(act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());` | checked 2026-11-26 |
| P26: On main the chain placement checks only that each press lands strictly after the one before it. | code | `tools/replay_schedule.cpp:475` `each press is checked to land strictly after the` | checked 2026-11-26 |
| P27: branch_activate works out a figure for each fill it passes over, keeps the fill's tick, and keeps the figure only for the first. | code | `src/search/engine.cpp:1201` `const double e_offset = fill_e_offset(e.activation_fill_deadline_ms, p.sp_ready_ms);` and `src/search/engine.cpp:1248` `p.skip_tail = push_tick(fills_, p.skip_tail, n.tick);` and `src/search/engine.cpp:1250` `if (!has_value(p.skipped_e_offset)) p.skipped_e_offset = e_offset;` | checked 2026-11-26 |
| P28: The passed-over ticks are copied out to the activation in one place in the search. | code | `src/search/engine.cpp:409` `act.skipped_fill_ticks.assign(out_ticks.begin() + oa.skip_begin,` | checked 2026-11-26 |
| P29: The code that says whether an early fill needs timing is early_fill_needs_timing, and its words say a fill with time to spare spawns however the player hits. | code | `src/core/model.h:401` `inline bool early_fill_needs_timing(double e_offset) {` and `src/core/model.h:399` `spare spawns however the player hits the activation.` | checked 2026-11-26 |
| P30: Hydra's fill rule: a fill spawns only when Star Power was ready by its deadline, or late by no more than the window. | code | `src/core/model.h:362` `A fill spawns only when SP was` | checked 2026-11-26 |
| P31: D102, the user's words. | ruling | `docs/sessions/2026-10-08-1e3b55fb.md:17` `allow E1 paths. if you dont get the early fill you arent skipping anything, you still activate immediately` | checked 2026-11-26 |
| P32: Run 3's miss trace holds four rows marked missed. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\misses-1.csv:12` `17668.622997125003,green cymbal,0x80,1,missed,0x0,0x2,17716.76958074554,64490` | checked 2026-11-26; lines 13, 15 and 63 found by a search of the same file |
| P33: In run 3 the fill gem at chord 4678 was left out, and the squeeze-in at chord 4437 found no frame in its band; the clock log's frame 56000 is its line 52163. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\press-1.csv:5227` `4678,17668.622997125025` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\press-1.csv:4983` `no_frame_in_band` and `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\frame_clock-1.csv:52163` `56000,15364.076742146608` | checked 2026-11-26; the medians 0.253 and 0.539 ms came from a script over the whole file, not kept |
| P34: Misses 4678, 4789 and 20795 follow from the two late squeeze-ins through the Star Power meter. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\press-1.csv` shows the late presses and the left-out gems, not the meter between them; the Star Power log was not opened | LS4; blocks nothing |
| P35: The fill at chord 5828 needed an early hit on chord 5816 to appear. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\press-1.csv` shows 5828 left out and 5816 sent; the engine's figure for that fill is kept nowhere yet | BG2 |
| P36: The run-3 cut schedule holds a pad gap key that main's `tools/replay_schedule.cpp` never writes. | data | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\schedule-cut.json` `"pad_gap_ms": 0.81`; a search of `tools/replay_schedule.cpp` for pad_gap finds no line | checked 2026-11-26 (reviewer) |
| P47: Which build wrote the run-3 cut schedule. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pad-timing\live-3\builds-1.json` lists the agent files' digests, and the opened part names no schedule writer | SC1 |
| P37: No saved library record holds an activation's passed-over list, so BG1's new list changes no stored version. | code | `src/store/record_store.cpp:633-653` `PathRow path_row_of(const Path& path, int rank) {`; the function builds the path row from the path string, the total score, the activation count, the squeezes and the early-fill difficulty, and the passed-over list is not among them; a search of the store folder for skipped_fill_ticks found no line | checked 2026-11-26 (reviewer) |
| P38: Whether the agent's own per-frame work made run 3's slow frames. | unchecked | `IN-96` says its cause rests on two runs, not on a timing of the agent | LS2; blocks nothing |
| P39: What the pad-read hooks cost each frame. | unchecked | `IN-96` shows agent work can lengthen frames; nothing has timed these hooks | LS3; blocks FT3 |
| P40: The facts table for build 6142 cannot be rebuilt today. | unchecked | `docs/clone-hero/README.md:94` `The tool tools/ch_mcp/dump_facts.py writes them with` describes the tool; I did not run it | DOC1 |
| P41: PF3 changes chain placement and chord refusal in the schedule, its Python reader and the schedule's test file, and nothing in the left-out set or the activation's entry. | code | BG2's lines on main: `tools/replay_schedule.cpp:669` `{"skipped_fill_ticks", act.skipped_fill_ticks},` and `tools/replay_schedule.cpp:712` `declined.insert(act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());`. PF3's four hunks, read with the diff of main against the branch claude/rt-pf3 for `tools/replay_schedule.cpp`, start at `tools/replay_schedule.cpp:463` `Band floored_band(const Band& band, double after_ms) {`, `tools/replay_schedule.cpp:478` `std::optional<std::vector<double>> chain_judge_times(const std::vector<ChainSlot>& slots, double target_to_ms,`, `tools/replay_schedule.cpp:1622` `auto room_of = [](const Span& s, const std::vector<double>& t, double before_ms) {` and `tools/replay_schedule.cpp:1832` `return replay.chords[x.chord].ms + x.aim_ms < replay.chords[y.chord].ms + y.aim_ms;`; none reaches line 669 or 712 | checked 2026-11-26 (reviewer) |
| P42: The miss trace keeps its game address and entry bytes in its own JSON, and the agent refuses to hook when the bytes differ. | code | `tools/ch_mcp/miss_trace.json:8` `"entry_expect": "48 89 5C 24 08 57 48 83 EC 20",` | checked 2026-11-26 |
| P43: ch_run_chart writes the miss trace file when the play ends, and a go request shows the step's Calls line. | code | `docs/agents/clone-hero-mcp.md:70` `also traces every note the game marks missed` and `docs/agents/clone-hero-mcp.md:76` `The user's go answers that message, not a bare step name.` | checked 2026-11-26 |
| P44: For a human launch the kit goes to the System Player, and kit setup and attach ran that way in LS-D1b to LS-D1d. | data | `IN-77` | checked 2026-11-26 |
| P45: A fill-end gem left unhit is handed to the player only while Star Power can activate, and is a missed note otherwise; the game drops a fill's flag by a tick compare when the meter reaches half. | data | `FL-31` and `FL-46` and `FL-19` | checked 2026-11-26 |
| P46: The frame probe's engine hook already reads a double argument from the second float register. | code | `tools/ch_mcp/agent/kit.ts:1126` `engine(args[0], new Float64Array(ctx.xmm1)[0]);` | checked 2026-11-26 |
