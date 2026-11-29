# Planner's brief: presses from Hydra's bands, pressed by the kit agent, proved by the dry run

Session 39b8f4a1-c2d8-4077-8702-485c969b4fe4, 2026-11-27. Task id PSB-P.

Read `docs/agents/brief-preamble.md` first and follow it. It holds the status rule: a status line every 5 minutes with the `status_append.ps1` call it gives. Then read `docs/clone-hero/README.md`, `docs/agents/premise-map.md` and `docs/agents/owner-map.md`.

Write the plan at `docs/plans/2026-11-27-press-schedule-bands.md` on this branch, `claude/plan-press-schedule-bands`, in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\plan-press-schedule-bands`. Commit it there. You change no code.

## The goal

Prove an optimal score in Clone Hero on Hail The Sun - Discography (2025), Expert Pro Drums 2x Bass, at 5000% speed. The path is Hydra's best at a 10 ms path limit: index 4 of `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-27\ms10-path\dump.json`, whose `paths[4].total` is 38,880,215. The game's recorded score must equal that total.

## The user's words

These are from session a495479b-676a-4f94-8bb6-90a835b09cc1. Its transcript is `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\a495479b-676a-4f94-8bb6-90a835b09cc1.jsonl`. They are the user's words in chat, not filed rulings.

- "hydra at its core is a pathing program, not a program that plays the game for you. so it's not going to be able to own every rule about input presses. what we need is a general rule that will allow our presses to achieve hydra's score without re-deriving anything hydra already knows. that's what i thought we were doing this whole time."
- "my goal is to achieve the optimal score, and to create a rule set that can generate inputs to achieve that score. that rule set shouldn't require any arbitrary numbers"
- "why is the schedule inventing its own rules for placement when hydra already knows what order notes need to played in to get the correct score?"
- "okay and why are the kick and red getting played before the green? why would i ever want you to play a combination that loses points for no reason?"
- "3 ms is an arbitrary number i chose to keep that doesn't have any source in the game. the game doesn't care what timing you use, it only knows whether you hit a note under star power or not. it's exceedingly rare for the 3ms rule to make a difference at normal speed, we're just in uncharted territory here at 5000% speed"
- "so let's say i want to explore the 1+3+4 combo. what would that look like? how can we help the planner get a head start?"
- "good create a handoff to plan this. include all the places you silently drifted from the previous plan without telling me"

## The design the user asked to plan

The main session offered four options. The user asked to explore options 1, 3 and 4 together. Here they are, as the main session wrote them to the user:

> **1. Chart time, unless Hydra says that time doesn't pay.** Press every note at its chart time, which is exactly what Hydra's score assumes. Move a note only when Hydra's own facts say chart time won't earn what Hydra counted: a squeeze hit, or a note on or just after an end. Move it to the nearest time that does earn it, and push a same-pad neighbour only when it would otherwise come out of order. The unit of "nearest" is one pad read, which is the game's own step, not a number we pick.
>
> **3. Let the kit agent use the band, not just the aim.** Today the agent presses on the first read at or past the aim. It could instead get each note's band from Hydra and press on the first read that is inside the band. That's pure game mechanics: it reacts to the frames it actually sees. It doesn't re-aim to a new target, so it isn't the live re-aim you turned down.
>
> **4. Check the result instead of deriving margins.** Whatever placement is used, prove it before the run. The dry run plays the presses on a real frame log, and Hydra's own pay rule checks that every note pays exactly as Hydra counted it. Any note that doesn't is named, and nothing is guessed.

Then, asked what that would look like, the main session described three parts:

> 1. **The schedule copies Hydra's facts and decides nothing.** For each gem it writes: its chart time; its band, where pressing earns what Hydra counted: the window for a plain note, the end band for a note Hydra pays inside near an end, and the split band for a squeeze; its order: per pad in chart order, with the activating gem first in its chord. The aim is the chart time, clamped into the band when the chart time falls outside it. No walk, no middle-of-band, no overlap.
> 2. **The kit agent turns those facts into presses on the frames it actually sees.** It already presses on the first pad read at or past the aim, and already holds a same-pad press until the read after the one before it. [...] The new part is the band. A press waits for its order and its aim, but must go out on a read inside its band. "Move to the nearest time that pays" stops being a number we pick. It becomes "the agent uses the next read that still lands in the band."
> 3. **The dry run proves it before going live.** It plays the schedule through the agent's own logic on a recorded frame log. Then it checks each gem's judged clock against the band Hydra gave it and names every gem that lands outside. Nothing gets adjusted to make the numbers fit; a named gem goes to you.

On the 3 ms, the main session answered: the game has no leeway, and a note Hydra counts inside must be judged by the end. That is all the press tool needs. The plan treats no leeway as a game fact.

## Corrections to the text above, checked against the code

The three parts above name some owners. Three of those names are not exactly right, so plan from the code, not from the names.

1. "Paid inside" has no engine function called `paid_by`. `paid_by` is a list on each chord in the replay tool (`ReplayPayment`, read in `tools/replay_schedule.cpp` on `claude/sfe-t2`). The engine's owners are `paid_by_sp` and `paid_by_sp_walk` in `src/core/backend_value.h`. The owner map below says which one answers which question.
2. "Pushes a neighbour along by exactly one read" holds only on one pad path. The scheduler's header on `claude/sfe-t4` (`tools/ch_mcp/agent/press_schedule.ts`, citing IN-119) says a pad may go down on back-to-back reads on the GetButtonDown path. On the GetButton path, a pad that went up on a read may go down again only on the read after that. The kick is read with GetButtonDown on both paths (IN-118).
3. Two dry-run gaps were named earlier. One is closed on `claude/sfe-t4`: `--pad-path` is a required argument of `tools/ch_mcp/agent/frame_dry_run.py` (removed; `git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py`), and the command in `docs/agents/clone-hero-mcp.md` carries it. The other still looks open: the dry run prints each press's band beside its read clock, but the main session found nothing that names a press read outside its band. That was found by searching only, so check it.

## The one question settled before you start

Part 2 needs to press a note whose chart time lies past its band's end on the last read still inside the band. That needs the agent to know a read is the last one before the next read arrives. A read-only scout (PSB-S1) answered that question. Its answer is below, unchanged except that the path of its scratch scripts is left out. The main session checked its citations of `press_schedule.ts` line 468 and 504 and `kit.ts` `onPlayRead` against `claude/sfe-t4`, and they hold. Design around what it found. The answer is no: the agent knows only the current read's clock. So no task may depend on knowing a read is the last one inside a band. If the design needs that, the plan's first task is the measurement the scout names, and the plan says so to the user.

> **Plain answer.** No. From what exists, the agent cannot know, while answering a read, what the next read's clock will be, so it cannot know a read is the last one before the band's end. The scheduler is handed only the current read's clock, and nothing in it looks ahead. No doc row says the next clock is knowable. The live-6 log shows the step between reads is not fixed at that run's settings. About 22% of steps sit on the target step, a third of steps differ from the step before by more than 0.05 ms, and the biggest step is 16 ms. I found no doc row, code or log showing any advance-knowledge route works. Every route is "not settled" or "fails", each with its row below.
>
> **Run settings (live-6, from the run folder's own files).** Song speed 5000 (percent), from launch-20261126-134431.jsonl and state-1.jsonl. Framerate 330, vsync 0, simulated_frame_multiplier 16 before and after the run, from frame-settings.json. Song is Hail The Sun - Discography (2025), per the scorestats file name.
>
> **What the agent knows at each read.**
> - Slot 53 never reads the time it is handed. A pad answered inside slot 53 is judged in that same engine update, at the engine clock at +0x100 (IN-114, `docs/clone-hero/07-internals.md` line 687). That clock was set by the clock mover before the input update ran. IN-114 says "No run has yet answered a pad inside slot 53, so the same-update judge is shown by the code only."
> - `kit.ts` (branch `claude/sfe-t4`), `onPlayRead`, lines 1442-1460, reads wall time, `frameCount()` and the clock at one address, logs them, then calls `p.schedule.step(frame, clockMs, wall)`. That is one clock per read. It reads nothing about a later read.
> - `press_schedule.ts` (same branch): `step(frame, clockMs, wallMs)` at line 468. The header (lines 36-40): "kit.ts reads that clock as slot 53 is entered and hands it to step() ... Nothing is predicted, and how long a frame takes changes nothing." Lines 42-45: a head goes down on the first read whose clock is at or past its `at_ms`, and "the scheduler tests no band or window against a read". Line 504: `const now = clockMs;`. Lines 90-91 and 705-707: `step_ms` and `predicted_judge_ms` are always null. The only history it keeps is `lastClock` and `lastWall`, for the stall, jump-back and cap stops (`stopFor`, lines 609-626). The scheduler holds no band end.
>
> **Each way the next clock might be known in advance.**
> 1. The game's own fixed step. TM-55 (`docs/clone-hero/03-timing.md` line 181) shows the step equals 1 / (framerate × multiplier) only as a median or target. At multiplier 16 "the game did not keep its target of 5,280 frames a second: it ran 3,581.8, with a median step of 0.2466 ms against the target's 0.1894 ms". Fails as an exact rule. Whether it works as a bound is not settled.
> 2. The frame multiplier. TM-55 and TM-12 (line 121): the clock moves by deltaTime × practice speed / ratio each frame. The multiplier sets only the target rate. TM-54 (line 171): when frames run long, "each frame's clock step grows instead". IN-96 shows the agent's own work lengthens the step. Fails as an exact rule.
> 3. A value in game memory that already holds the next clock. Nothing in the docs names one. IN-93 (line 1013) and IN-95 (line 1033) show the engine clock at a read equals the previous frame's songTime. Whether Unity's deltaTime for the next frame exists at the time of the read is not read anywhere. Not settled. One measurement would settle it: in a live run, log at each read the engine clock plus every candidate memory value (for example GameManager.songTime and Unity's Time.deltaTime), then check whether any value logged at read n equals the clock step to read n+1, at speed 5000, multiplier 16.
> 4. The previous step as a guess for the next. No doc row. In the live-6 log the previous step is a poor guide (numbers below).
> 5. Nested updates and queued times (IN-115, line 697). They concern extra updates inside one read, not the next read's clock. Not settled.
> 6. A press written one frame early (IN-93, IN-95, IN-117). This is about when a press lands, not about knowing the next clock.
> 7. Speed 5000: TM-57 says the raw clock runs at wall-clock pace at every speed. TM-69 (line 745) records one leap of about 1,002 ms in one frame after a Resume, at -2 s in live-5. The same leap shows as the 1002.07 ms maximum in the live-6 log, before the song starts.
>
> **Log numbers** (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\live-6\frame_clock-1.csv`). Each row is one pad read. Step = clock_ms[i] − clock_ms[i−1]. Percentiles take the sorted value at index floor(p × n). Play part only (clock at 0 or later). Target step is 1000 / (330 × 16) = 0.18939 ms.
> - 1,450,604 rows, frames 5185 to 1455788, no gap. The play part has 1,446,075 steps.
> - Smallest step 0.1782 ms. 1st percentile 0.1893, 10th 0.1894, median 0.2344, 90th 0.4834, 99th 0.7475. Largest 16.415 ms.
> - Steps within 0.001 ms of the target: 22.4%. Within 0.05 ms: 52.6%. Over 2× target: 14.2%.
> - 89.4% of consecutive step pairs differ by more than 1e-9 ms; 34.5% by more than 0.05 ms. The difference between a step and the one before has median 0.0263 ms, 99th 0.4636, largest 15.99.
> - Mean step 0.2830 ms, well above the target, so the game ran below its 5,280 target, as TM-55 found at 16.

## The owner map

A read-only scout wrote this from the user's words alone. Copy it into the plan under `## Owner map`, unchanged, and build only from its rows (`docs/agents/owner-map.md`, "What the planner may do with the map"). A row with status `none`, or a step that needs a question the map lacks, stops you: report it to the main session.

The scout (PSB-S2) read the main checkout's `tools/replay_schedule.cpp`, not `claude/sfe-t2`'s. On `claude/sfe-t2`, `far_press_refusal`, `same_pad_floor`, `chain_judge_times`, `anchor_lead_ms`, `kPlanSlopeStepMs` and the overage keys are gone (a `git grep` there finds none of them), so the tool halves of rows O4, O15 and O17 describe code the plan may already have dropped. Read each split row against both trees.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: When may this note be hit and still count? | `window_side_ms`, `first_judge_ms`, `last_judge_ms`, `src/core/note_window.h:54,64-65` | "The earliest and latest song time a press of the chord at `chord_ms` with side `side_ms` may be judged at and still hit it (TM-27: equal is inside)." | found |
| O2: How wide is that window at 5000% speed? | `chord_times`, `src/core/note_window.h:81`, together with `window_side_ms` | TM-43's Hydra line (`docs/clone-hero/03-timing.md:555`): "`window_side_ms` ... holds no speed term, and `chord_times` ... takes each chord's time from the song's timing, which is played time at the song speed". The header says "at 100% speed", but the page says the window runs in real time at every speed. | found |
| O3: Are two gems on one pad? | `same_pad`, `src/core/pad_order.h:25` | "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test." | found |
| O4: Which earlier notes on the same pad must be hit before this press can hit this chord? | Engine: `hit_before` (`pad_order.h:46`), `same_pad_walk` (`:105`), `pad_press_order_failure` (`:114`). Tool: `far_press_refusal` (`tools/replay_schedule.cpp:312`), `same_pad_floor` (`:355`). | Engine: "The TM-50 guard on planned presses: `presses` holds the planned judge time of every press on one pad." Tool: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note." | split |
| O5: Which gem of an activation chord goes down first? | `Chord::activation_note`, `src/core/model.h:295-297` | "The note Clone Hero flags to activate Star Power on this chord; the rank and its sources are in model.cpp." The user's "Match the game" ruling is quoted at FL-09 (`docs/clone-hero/04-fills.md:97`). | found |
| O6: In what order must a chord's other gems go down so each is paid the multiplier Hydra counted? | Engine: `Chord::note_list(basesorted)` (`model.h:254-257`) and `multsqueeze_gain` (`scoring.h:189-194`). Tool: `press_groups` (`tools/replay_schedule.cpp:252-274`). | Engine: "The one owner of a chord's note order"; "The best order is Chord::notes(true), cheapest first". Tool: "_order_groups in `tools/ch_probe/experiments/play_chart.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/play_chart.py`), moved: ... the lower multiplier first." | split |
| O7: Where does this activation's Star Power end? | `Activation::deact_tick` and `Activation::window_end_tick`, `src/core/model.h:718-735` | The model.h comment on `deact_tick` says it is "the deactivation node D ... the node every backend row's offset was measured against ... Where SP ends as played is window_end_tick()". `window_end_tick` is "the squeezed-out chord when core::after_sp_end says it is not after deact_tick()". The tool keeps both: `final_ends` and `sp_ends` ("each read from its own owner and neither from the other", `replay_schedule.cpp:665-672`). | split |
| O8: Is a note hit inside Star Power, by which side of the end it sits on? | `paid_by_sp_walk`, `src/core/backend_value.h:28`. The tool reuses it at the judged time in `judged_inside` (`replay_schedule.cpp:502`). | "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)." The game decides by the judged clock, not chart time (SP-29, SP-33); Hydra "pays a note by its chart time against the one end". | found |
| O9: Must this note be hit inside Star Power to earn Hydra's total? | `ReplayChord::paid_by` and `in_sp`, `src/core/replay.h:201-205,225-230`, filled from `core::paid_by_sp` (`replay.cpp:205-211`) | "Every window whose core::paid_by_sp is true for this chord ... non-empty exactly when in_sp is true." | found |
| O10: Does a note just past the end (under 3 ms) need a press before the end to be paid? | None. The engine's answer is "counted": `counted_without_squeeze`, `backend_value.h:43`. No code says what press makes the game pay it. | Engine: "Counted under Star Power with no squeeze: at or before the SP end, or less than the leeway (Rules::backend_leeway_ms) after it." SP-42: "The game has no such rule: its end check pays by clock at or past the end only". | none (see Contradictions) |
| O11: Which gems of a squeezed-out chord must go after the end? | `sqout_late_notes`, `src/core/scoring.h:72-75` | "Every place in `chord`'s Chord::note_list(true) order that sqout_pays_outside names, in order: the gems a squeeze-out's late press holds (hydra_replay schedule)." | found |
| O12: Which way is each of a squeeze's two presses pressed? | `squeeze_presses`, `src/core/note_window.h:115-123` | "This is the one owner of which way each goes." The anchor "is always pressed the other way from the squeezed note." | found |
| O13: How far does an early or late anchor press move the end? | `end_at_lead_ms`, `src/core/squeeze_rating.h:165-176` | "Where the end at `end_tick` lands, in ms, once the note at `anchor_tick` that moves it is judged `lead_ms` off its own time, early or late as `press` says." | found |
| O14: Where must a press land to be paid by the end, or to fall after it? | `end_band` and `late_gem_band`, `src/core/squeeze_split.h:135-143` | "A press that must be judged by the Star Power end `end_ms` to be paid inside: from the window's front edge to that end"; "A squeeze-out's late gem: after its own end `end_ms`, up to its window's back edge." | found |
| O15: How is room shared between a squeeze's two presses, and which lead does an anchor take when several squeezes ride on it? | Engine: `equal_room_lead_ms`, `split_squeeze` (`squeeze_split.h:106-110,164`), for one squeeze. Tool: `anchor_lead_ms` (`replay_schedule.cpp:136`), for several. | Engine: "The lead the equal-room split gives the anchor of `g` alone". Tool: "The one lead an anchor takes for every timed squeeze it moves: the largest any of them needs." | split |
| O16: Which same-pad notes does a squeeze-in force inside Star Power, and does it force the squeezed-out chord? | `forced_sp_points`, `sqin_forces_sqout`, `src/core/scoring.h:156-183` | "What one Star Power window pays because the game hits a pad's notes in chart order." | found |
| O17: Where in its band does one press aim, and where do a run of same-pad presses go? | Engine: `band_middle_ms` (`squeeze_split.h:128-130`), for one press. Tool: `chain_judge_times` (`replay_schedule.cpp:406`) and `span_judge_times` (`:454`), for runs. | Engine: "where a banded press aims, the same room from each edge (the user's equal split)". Tool: "each is judged strictly after the one before it and the last before `target_to_ms`." | split (runs exist only in the tool) |
| O18: Which fills did the path pass over without activating? | `Activation::skipped_fill_ticks` and `skipped_fill_e_offsets`, `src/core/model.h:702-712` | "The fills the path was shown and passed over before this activation". | found |
| O19: Is the activating gem of a passed-over fill left unhit? | Only in the tool: `kept_gems` and `fill_gem_left_out`, `tools/replay_schedule.cpp:81-102`. It reads the engine's `early_fill_needs_timing` (`model.h:401`). | Tool: "Whether the schedule leaves out the gem of the k-th fill `act` passed over." FL-46 says "Hydra: no owner in `src/`: ... The schedule's `declined` chords come from tools/replay_schedule.cpp." | found, tool only |
| O20: By when must the note that makes Star Power ready be hit so the fill spawns? | `fill_e_offset`, `fill_refuses`, `is_e0` (`model.h:360-376`); `early_fill_window_end` (`note_window.h:207`) | "A fill spawns only when SP was ready by the fill's deadline, or late by no more than the window." The schedule does not use it: "The schedule times no early hit" (`replay_schedule.cpp:97`). | found (see Contradictions) |
| O21: Does moving a press across a Star Power start or end change whether a phrase is collected? | Only in the tool: `early_move_refusal` and `changes_side` (`replay_schedule.cpp:483,1299-1303`). It reads the engine's `ReplayChord::is_sp_phrase_end`. | Tool: "it ends a Star Power phrase, and the move takes it across an activation's start or end, so it changes whether Star Power collects that phrase". | found, tool only |
| O22: Which notes count as hit after Star Power started? | Engine: `replay_path` opens a window at `row.tick >= wins[...].act_tick` (`replay.cpp:179`), by tick, with no comment. Tool: `judged_inside` (`replay_schedule.cpp:502`), by judged time. | Tool: "after the activation's own press, and at or before its end". The engine line has no comment of its own. | split |
| O23: When does the game judge a press I send? | Only in the tool: the kit agent, `tools/ch_mcp/agent/press_schedule.ts` (sfe-t4). The engine has no frames. | "A head goes down on the first pad read whose clock is at or past its at_ms"; `judged_ms` is "the clock of its down read, the time the game judged it at". SP-29: "Hydra has no frames". | found, tool only |
| O24: What happens when a press lands outside its band? | Kit agent versus `play_chart.py`. | Kit agent (sfe-t4): "the scheduler tests no band or window against a read: every head is sent, however late its first read at or past at_ms comes." `kit_tools.play_entry`: "the agent decides nothing from them". A grep of `play_chart.py` shows it still handles the schedule's `fallback` block (`FALLBACK_JOIN`, `FALLBACK_END_BAND`, `FALLBACK_PLAIN`). | split |
| O25: What is the path's total, and does the replay stand for the path? | `replay_path` and `PathReplay::faithful`, `src/core/replay.h:280,318` | "The replay's six totals equal the stored ones." "Both: the replay provably stands for the path." | found |

The scout's note on the split rows: O7 touches the user's filed ruling, D269 call 4 (`docs/clone-hero/05-star-power.md` line 512): "there should never be two different answers for where star power ends. ever." The engine's own comment says `window_end_tick` differs from `deact_tick` on a squeeze-out. The plan does not settle that by itself.

**Row O10, and what the scout's answer means for the design.** The main session read row O10 as two questions the map already answers. O9 (`ReplayChord::paid_by`) says the note must be paid inside Star Power, and that list includes the notes Hydra counts under the 3 ms leeway. O14 (`end_band`) is "A press that must be judged by the Star Power end `end_ms` to be paid inside: from the window's front edge to that end." So no new owner is written for O10. The fact the scout found is real: the game pays by the clock of the read a press is judged on, and has no leeway (SP-29, SP-42). On this path, the old 10 ms schedule's `paid_by` lists put 251 chords at offset 0 from an end and 112 just after one. None of those is paid by a press at chart time.

The user's option 3 settles where they go: "press on the first read that is inside the band". When asked whether the bot should instead find the last read before the end, the user answered: "hydra already knows how long star power lasts. why does the bot need to reinvent what hydra already knows?" So the bot takes its band from Hydra and presses on the first read inside it. Nothing in the design may depend on knowing a read is the last one before an end (PSB-S1 above). A note whose chart time lies inside its band keeps its chart time as its aim (option 1). Work out in the plan exactly how "first read at or past the aim" and "first read inside the band" combine for each kind of note, from the rows above. Show the 9957 activation (chords 9957 to 9983) under that rule, and say what the dry run must check for it.

## What already exists

The work so far is on three branches. None is merged to main.

- `claude/plan-schedule-from-engine` holds the earlier approved plan, `docs/plans/2026-11-27-schedule-from-engine.md`, with its rules 1 to 9 and its run causes 1 to 17. Its worktree is `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\plan-schedule-from-engine`.
- `claude/sfe-t2` holds that plan's T2, built and not reviewed, ending at `15f3948bd76fbdf38901e33b783414bb06dd0d78`. Its worktree is `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\sfe-t2`. Its 81 schedule test cases pass. Its 10 ms schedule stops at chord 9957 and writes no file. The main session ran both on 2026-11-27.
- `claude/sfe-t4` holds T4, reviewed and not merged, ending at `f5a6c96812846310eae6246231fdd81d0b3845d7`. The kit agent there presses on the first pad read whose clock is at or past the aim.

The plan decides what of `claude/sfe-t2` to keep, commit by commit, and says why for each one. T2a is 814e483df, 8a3eb541d and 887c31238. T2b1 is 52d2d6b90. T2c is 71da00c41. T2d is b77011566. T2e is d07140caf. T2f is 8f330a3f5, with its tests in 15f3948bd. Read each one with `git show`.

## Drifts that need the user's yes

The last two sessions changed the earlier plan in these places without asking the user. The plan must not keep any of them unless it puts the change to the user as a question, with what the user will see. Check each against the commit and the transcripts before you rely on it. Session a0c7f524-83b2-4eae-8828-42145c9cf63d's transcript is in the same folder as a495479b's.

1. **Rule 8 widened.** In session a0c7f524 the user chose "Middle of the span that counts (Recommended)" for a question about "23 notes on this path" that "sit exactly on a Star Power end". Plan commits 267a9cb2d and 76e5a3cb7 then widened rule 8 to every note on an end, and then to notes up to 3 ms past an end. The question never showed that moving a note early drags its same-pad neighbours.
2. **T2 split into passes.** T2a, T2b1, T2b2 and T2b3 are not in the plan.
3. **The overage list and its pricing removed, and new stops added** (52d2d6b90). It also added the band key `to_strict`, replaced `anchor_lead_ms` with `squeeze_judge_times`, and turned every remaining refusal into a stop.
4. **Rule 8 presses walked as moved hits** (71da00c41). This drags whole runs early, and it is what stops the 10 ms schedule at chord 9957.
5. **Each gem takes the overlap of its bands** (b77011566). To the question about chord 4912 the user answered "is this covered by my existing answers?". That was a question, not a yes.
6. **Squeeze presses a walk meets held at their time** (8f330a3f5). The user's answer, "Stays at chart time (Recommended)", was about the activating gem only.
7. **A squeeze Hydra marks not feasible stops the schedule** (8f330a3f5). The earlier plan left that to the Python player.
8. **A derive-once break.** For a squeeze that needs no timing, the schedule's `feasible` key reads only `forces_sqout` (b8340f0c6, on main). The engine's one answer to "is this squeeze short" is `WindowEnds::is_short()` in `src/core/note_window.h`, which `has_short_row()` in `src/search/engine.cpp` asks. The user: "the engine short can be folded into the next task." So this plan carries that fix as a task.
9. **More builds than counted.** The earlier plan counted two builds, four at most. Five were run.

## Test cases with known outcomes

On the 10 ms path, the rebuilt schedule stopped at these chords: 257, 4912, 90532, 6542 and 9957. Chord 9957 starts activation 28 in the file, which is 29 on Hydra's screen. There, chord 9981 sits exactly on the Star Power end and chord 9982 sits after it. Rebuild the numbers you need from the chart and the dump; the plan states each one with where it came from.

On `testdata/input` at default settings, three paths have squeezes Hydra's engine marks not feasible: "Mike Orlando - Tapped Out" path 0, "The Faceless - The Spiraling Void" path 0, and "Venetian Snares - Epidermis" path 0.

The plan's acceptance tests say what each case must do under the new design, stated as behaviour, not as numbers copied from a run (`docs/agents/test-rubric.md`).

## What the plan must hold

- A Premise map (`docs/agents/premise-map.md`). Every fact the plan stands on gets a row naming where it was read, or `unchecked`.
- The owner map above, unchanged.
- Tasks for executors, each with its owned files, the tests it may run and its earlyStart blockers, if any. Each task fits one executor in 100 tool calls and 20 minutes.
- The build count, up front, and which tasks share a build (memory note: one build per wave).
- Every live step with its tool calls. Before any live run, the plan lists every known miss cause: the earlier plan's causes 1 to 17 and any new one, in plain words.
- No number the user has not chosen. A value the game or Hydra already owns is named by its owner. If the design seems to need any other number, stop and report it.
- Every visible change the user's words did not ask for, as a question for the user, with what the user will see (agent rules 11 and 12).

## The stops

Stop and return a report, not a plan, when:
- the owner map has a `none` row, or a step needs a question the map lacks;
- anything you find contradicts the user's words above. Quote the words, name what contradicts them, and give the file and line;
- the design seems to need a number nobody chose.

## Your report

Return the branch, the commit, the plan's path, the build count, and a plain list of the questions the plan puts to the user. Name anything you stopped on.
