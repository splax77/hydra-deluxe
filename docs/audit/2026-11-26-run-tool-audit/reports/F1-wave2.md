# F1, second wave (main f70b623ac, branch a1f07c97)

Task RTA-F1-wave2, agent a79373295f1baa283, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. Read-only; nothing was run. Every claim is "by reading" unless it says otherwise. Candidate ids are `F1-wave2-NN`.

Read for this wave: the brief preamble, `second-wave.md`, `finder.md`, `common.md`, both first-wave F1 reports; the decision log D318 to D353 (headings of all, full text of D318 to D323, D335 item 4, D353); ADR 0011, 0013, 0014, 0021, 0023 (searched for tempo, steady, equal, conversion, read end, lead; ADR 0021 and 0013 read in part, the others only through those hits); `tools/replay_schedule.cpp` on main lines 236-370, 386-460, 454-560, 650-720, 985-1126, and on the branch lines 98-310; `src/core/model.cpp` 700-835 on main; `src/core/squeeze_rating.cpp` 1-52, `src/core/timing.cpp` 30-120, 195-260, 347-354 on the branch; the branch test `tests/test_replay_schedule.cpp` 2570-2660; `git blame` and `git log` for the lines named below; the removed plan `2026-11-13-schedule-reads-hydra-ratios.md` (via `git show 9f6ad74b5^:`).

## The rulings that apply to F1

These are quoted from `docs/audit/2026-10-03-fix-decisions.md` at f70b623ac. None is a filed ruling in `docs/agents/rulings/`; the log records the user's answers in chat.

- D320 item 1 (Q9, line 1845), the equal-room split. The user: "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". The log's reading: "Hydra's rated need is split equally between the two presses, as TC2 built it". This is the only ruling on the equal split. It says nothing about a tempo change inside the span.
- D322 item 2 (Q17, line 1859). The user asked why the real window differed from the plan and then wrote "Yes, settle it" to: plan the end with the frame, no early-edge rule. This is the ruling behind "the end is planned with the game's frame".
- D319 item 2 (Q7, line 1840). "The end check fails when the last chord the game pays inside Star Power is not Hydra's deactivation chord". This is the compare-side end check (first-wave F1-main-09).
- D335 item 4 (line 1918). For chord 1426 the user chose "Trace it first": before any rule is chosen for a press retimed past its own chord's window, a read-only trace finds why the schedule's `aim_end_ms` was 3,546.47 ms earlier than the end the game read.
- ADR 0021 ("Transfer scales read the history"): "SP length is counted in measures, so a tempo or meter change between two notes makes the error grow or shrink." This says the ratio depends on tempo; it does not say what a tool does when a lead crosses a change.
- No ruling, ADR or card I could find covers: refusing a lead that crosses a tempo change, or no longer refusing it; the read conversion (own end against read end); the 200-round halving; the 1e-3 ms slope step. Where I looked: the log D318 to D353 (searched for steady, equal, tempo change, read end, conversion, shift, ratios, anchor_lead, retime), the five ADRs (same words), `docs/sessions/index.md` (grep for the session id `aa0ce9ac`, which signed the branch commits: no card and no log entry), and card `2026-11-13-e14f7e34` (the ratios session: it has the user's go-aheads for T2/T3 and the live runs, and no words on a tempo change). The one ruling the common brief quotes (`code-and-engine.md` line 12) is not touched by any row below.

## F1-wave2-01 (ref main): the schedule names two ends for one activation

Kind K1 (one question, two answers inside the tool) or not a split, depending on what each end is for. Not graded here.

Homes, in the engine's and the tool's own words:
- `tools/replay_schedule.cpp:480-493` (main): "final_ends holds each window's deactivation node, the node the press timing below measures from (on_end). sp_ends holds where each window's Star Power is over as played, which the chord row's "ends_sp" prints." Line 492 fills `final_ends` from `act.deact_tick()`; line 493 fills `sp_ends` from `act.window_end_tick()`.
- Engine `src/core/model.cpp` (main, "the SP-end history's readers"): `deact_tick()` is the last stored step's `end_tick`; `window_end_tick()` is `sqout_tick` when that squeeze-out chord is not after the deact node, else the deact node.
- The scan note in `tests/single_owner/rules/core.json` (main, about line 2770): "D is the deactivation node: the last stored SP-end step, where Star Power would end with nothing squeezed out. Where Star Power ends as played is Activation::window_end_tick, so a screen, or any file not listed here, that calls deact_tick() is asking the wrong question or is a new reader of D that needs its own Owner map row."
- The tool then uses D for who is judged by the end: line 873 `on_end = final_ends.count(c.tick)`, line 993 (`on_end` and the activation has no `sqout_tick`), line 1012 (`deact_tick()` for the "inside_moved_end" case). It uses `window_end_tick` only for the printed `ends_sp` flag (line 547).

Inputs and answers:

| Activation | `deact_tick()` | `window_end_tick()` | Chord row's `ends_sp` | Chord judged by the end (line 993) |
|---|---|---|---|---|
| no squeeze-out | D | D | true on D's chord | yes |
| squeeze-out chord X before D | D | X | true on X, false on D's chord | no: line 993 skips it because `sqout_tick` is set |
| squeeze-out chord equal to D | D | D (`after_sp_end(X, D)` is false at equal) | true | no (line 993 skips) |
| `sqout_tick` after D | D | D | true on D | yes |
| activation with no SP-end steps | unset | unset | none | refusal at line 396 |

Split lines: row 2 is a place where the file's `ends_sp` says the end is on chord X while the press timing and the "no band" decision for the last chord measure from D. The engine's own comment separates the two questions ("would end with nothing squeezed out" against "as played"); the one-end ruling says there is one end. Whether row 2 is one question or two is for the main session; the code's words say two. Not shown on a chart.
This is new: first-wave F1-main-10 and -09 do not mention `window_end_tick`.

## F1-wave2-02 (refs main and branch): one lead used for several squeezes, rooms not checked (changes F1-main-04)

Homes: main `anchor_lead_ms` (replay_schedule.cpp:162-235) and branch `anchor_lead_ms` (:198-253). Both take the largest equal-room lead among the squeezes on one anchor (main :177-183 as first-wave says; branch :213-219) and every squeeze is split at that one lead (main :662).

What the branch adds to first-wave F1-main-04 and F1-branch-06: the room check on the branch (lines 242-251) runs only when the lead was clamped (`chosen != lead`, line 236 returns `lead` first). For a lead of zero or more, no squeeze's two rooms are checked. On main no room is checked either (the refusals there are the spans); rooms only reach the file as `anchor_room_ms` and `squeeze_room_ms` (main :687-688) and `feasible` is the engine's safe sum (main :691), not the rooms.

Inputs and answers:

| Squeezes on the anchor | Lead used | Check on each squeeze's own rooms |
|---|---|---|
| one squeeze, equal-room lead above 0 | its own lead | none (both refs); rooms equal by construction |
| two squeezes, leads 20 and 35 | 35 for both | none (both refs). The first squeeze is split at 35, not at its own equal room, so its two rooms differ; whether its squeeze press room stays at or above 0 is not checked |
| one squeeze, equal-room lead below 0 | main: refusal. Branch: 0 | main n/a; branch: both rooms checked at 0, accepted at exactly 0 |
| two squeezes, one lead below 0 and one above | the larger | none |

No chart shown where a room goes below zero. By reading.

## F1-wave2-03 (ref branch; changes F1-branch-06): who put the refusal in, who took it out, and what is on record

Homes and history:
- Main's refusal of a lead that crosses a steady span came in with `b60fd96dd`, 2026-11-08, "hydra_replay schedule plans every press: the equal-room split, one lead per anchor, rooms, latest sends, fallbacks, feasibility and refusals (TC2)" (session 6341c618, no body). Its comment at that commit (replay_schedule.cpp:298) says "The ratio holds only while the tempo stays steady (steady_spans)".
- The read end's span was added by `c1053c6ce`, 2026-11-13, "Schedule checks the read end's steady span and writes read_range_ms", following the removed plan's design point 5: "A ratio is true only while the end stays between two tempo or time signature changes. The schedule already refuses a lead that moves the anchor or the own end past such a change". The plan's own words treat the refusal as already settled; the plan's questions (its Question 1) are about where a middle step's ratio lives, not about the refusal.
- The branch took the refusals out in three commits, all session aa0ce9ac: `32d83694d` (2026-11-25, "takes the closest lead that fits": clamp to the steady spans), `5444ea52b` ("every end a lead moves comes from the engine's end at that lead, so an anchor's lead may cross a tempo change"), `ceb3bfb32` ("convert a read from the planned ends, so a lead no longer stops at a steady span"). The first-wave report describes the final state; `32d83694d`'s message describes a middle state that later commits replaced.
- On record from the user for crossing a tempo change: none found (see the list above). The only words behind the old refusal are the plan's, and the only words behind its removal are the commit messages.

Table (main refusal against branch, restating F1-branch-06 with the commit that moved each row): lead crossing a change: main refusal (b60fd96dd) / branch accepted (5444ea52b, ceb3bfb32); lead below 0: main refusal ("Below zero the split would judge the anchor past its own time the other way, where the ratio it rests on does not hold", b60fd96dd and fe7f4bd29 for the exactly-zero case) / branch clamps to 0 (32d83694d); lead exactly 0: main refused until `fe7f4bd29` (2026-11-22, "a zero equal-room lead is the anchor on its own time, not a press the other way", Mouths Like Sidewinder Missiles chords 740 and 1240), then allowed / branch allowed.

## F1-wave2-04 (ref branch; resolves F1-branch-10): `step_end_at_lead_ms` has no caller

`git grep -n step_end_at_lead_ms a1f07c97 -- tools tests src` finds the definition (`src/core/squeeze_rating.cpp:44`) and the declaration (`squeeze_rating.h:180`) and nothing else. The schedule calls `hydra::end_at_lead_ms` directly with `end_anchor_tick` and `end_tick` (replay_schedule.cpp:114-115, 256-257). A search of `docs` for `end_at_lead_ms` finds `docs/development.md:558` only. So the step form is an engine function nothing reads, beside the tick form every reader uses. K6-adjacent, by reading.

## F1-wave2-05 (ref branch; resolves F1-branch-01 row 3): the test of "end_at_lead_ms has transfer_scale_between's slope"

Home: `tests/test_replay_schedule.cpp:2593-2653`, "inside a steady span the engine's end at a lead is the ratio times the lead". It builds one two-tempo timing (120 BPM to 240 BPM), takes `transfer_scale_between(384, 3072)`, checks that every steady span exceeds a 20 ms lead, then checks `end_at_lead_ms(late, 20) - end == ratio.late * 20`, the early side with `-ratio.early * 20`, and lead 0 equals `ms.at(end)` exactly.

What the test checks, against what the claim says (the header comment in squeeze_rating.h: "transfer_scale_between is this rule's slope at a lead of zero"):

| Input | Checked? |
|---|---|
| one lead (20 ms) inside every span, one timing, tempo change only | yes |
| a very small lead, the slope itself | no |
| a time signature change between anchor and end | no (the timing in this test has a tempo change only) |
| an anchor on a change tick (the early side read at `tick - 1`) | not in this test |
| `MeasureCount::ticks_at` and `MsIndex::tick_at_ms` on their own | no test found: `git grep` of `ticks_at` and `end_at_lead` under `tests/` (outside `single_owner/`) finds only this file |
| `steady_spans_at_ms` | only through the read-range check at lines 2319-2320 |

The file `tests/single_owner/rules/core.json` is a scan list, not a check of the claim. By reading.

## F1-wave2-06 (ref branch; resolves F1-branch-01 row 27 and F1-branch-03 row 2): a time before the song's first tick

By reading the branch code: `index_at` (timing.cpp:35-39) "or 0 before the first entry: a key before the first one reads the opening entry". So for a negative time `MsIndex::tick_at_ms` (:106-111) extends the first tempo section backwards and returns a negative tick; `MeasureCount::measures_at` (:195-205 area) takes span 0 for a negative tick (`span_at(floor(ticks))`); `MeasureCount::ticks_at` (:235-239) takes span 0 for a negative count; `ms_at_tick_f` (:97-104) the same. So `end_at_lead_ms` gives an answer for an Early press before time 0 by running the opening tempo and opening meter backwards. It never clamps.

| Input | `end_at_lead_ms` | `SongTiming::display_tick_at_ms` (timing.cpp:351-354) |
|---|---|---|
| a press time below 0 ms | negative tick, first section's slope, end moves by that slope | clamps to tick 0 |
| press exactly at 0 ms | tick 0, same as lead 0 for an anchor at tick 0 | tick 0 |

The two functions answer different questions (where an end lands, against which tick a pixel or a time shows). Both are engine functions; the tool uses the first. No chart shown with an anchor close enough to the start; the game's clock reads below zero through the lead-in (D325, TM-11), so the extension is the same direction the game's clock runs.

## F1-wave2-07 (ref branch; resolves the "other code that places an end" search): only `end_at_lead_ms` gives a sub-tick end

Searched, on a1f07c97, `src/search`, `src/app`, `src/render`, `src/ui` and `src/store` for `sp_end`, `window_end_tick`, `deact_tick`, `nominal_end`, `squeeze_end_tick`, `plusmeasure`, `tick_after`, `measures_at_tick_f`, `ticks_at` and `measure_count()`.
- The search places ends only as whole ticks: `ScoreGraph::plusmeasure` (src/search/graph.cpp:53-58, used at :317, :321, :323, :402, :409) calling `SongTiming::plusmeasure`, and `engine.cpp` carries `sp_end_time` in ticks, with a moved end read from a map entry's `to_tick` (:1092-1093) or `sqin_time` (:1353). `src/core/sqout_chord.h:108` says one tick of slack "keeps the reach wide enough for plusmeasure's rounding (decision D40, recorded in ADR 0014)".
- `src/app/preview_view.cpp:393-399` walks `measure_count()` spans for the meter shading and :435-439 reads `window_end_tick()` into the screen's end; it places nothing.
- `src/core/model.cpp:746-747` reads measures between a tick and an end; it places nothing.
- The only sub-tick placer is `end_at_lead_ms` (squeeze_rating.cpp:33-42); its callers are `tools/replay_schedule.cpp:114,115,256,257` and the branch tests. It differs from `plusmeasure` by the flooring step (first-wave F1-branch-01 line S1 stands). Its header comment says it is "off the scoring surface, like measures_at_tick_f: it never feeds the graph or a record."

## F1-wave2-08 (ref main): a chord past a moved end is tested in ms, the engine's pay test is by tick

Homes: `tools/replay_schedule.cpp:1005-1022` (main), comment "A chord paid inside, before an end a lead moved earlier, is judged by that end when its own time is after it: SP-29 would pay a hit at its own time without Star Power". Line 1015: `if (c.ms <= moved_end) continue;`. Engine: `after_sp_end(chord_tick, end_tick)` is `chord_tick > end_tick` and `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0` (backend_value.h:28,34, "the window is inclusive at the deactivation node").

The engine has no function for a moved, sub-tick end, so the tool compares ms.

| Chord against the moved end | Tool (line 1015) | Engine's rule for the unmoved end |
|---|---|---|
| chord ms below the moved end | `continue`: no end band | paid |
| chord ms exactly the moved end | `continue`: no end band | paid (inclusive) |
| chord ms above the moved end | gets the "inside_moved_end" band | paid by the engine (D unmoved) |

The two agree on the inclusive edge. The only difference is the input: ticks for the engine, ms for the tool. No chart shown where they disagree.

## F1-wave2-09 (ref main): the equal-room formula and the engine's need, history only (adds to F1-main-03)

By blame: `equal_room_lead_ms` (main :109-122) is `9e9ffd33c` (2026-11-21) over `b60fd96dd` (2026-11-08) lines. Its comment quotes "it can be split equally" (D320 item 1). The branch formula is `5444ea52b` (2026-11-25) over the same `b60fd96dd` and `9e9ffd33c` lines. The steady-tempo closed form `(side_a - side_s + gap)/(1 + r)` is kept on the branch for `at_zero <= 0` (branch :155) and explained in the comment (:146-151). No user's words for the 200-round halving (`last_lead_that_fits`, branch :118-129, from `5444ea52b`) were found.

## Scout lines

My dispatch named no scout candidate ids for F1 in this wave. The first wave's C01 to C10, N1 and N2 are not repeated. This wave touched: C03 (F1-wave2-02, -09), C04 (F1-wave2-02, -03), C05 and C08 (no new row; commits `ceb3bfb32` and `7efbe2860` named for the conversion), C07 (F1-wave2-04 to -07).

## Side notes

- `tools/replay_schedule.cpp:700` (main) cites the removed plan with `git show 48401572:...`; the plan was removed by `9f6ad74b5` ("Remove the finished schedule-ratios plan"). The pointer works. Whether `48401572` is a commit that holds the file was not checked.
- The branch commit `6df3c63d5` has the subject "Join the exact end at a lead: an anchor's lead may cross a tempo change, the end is moved by the engine's measure rule" and no body, signed `Agent: main`; I did not check whether it has two parents.
- `docs/development.md:558` (branch) names `end_at_lead_ms` as the engine's rule; nothing in `docs/` names `step_end_at_lead_ms`.

## Homes not reached

- The 2026-11-08 player audit's `ledger.md` and `exits.md` were not opened, so earlier row ids for F1 candidates are not given.
- ADR 0011, 0014 and 0023 were searched by keyword only, not read through; ADR 0021 and 0013 were read in part.
- Session cards: only the index grep for `aa0ce9ac` and the one card `2026-11-13-e14f7e34` were read. Other cards the first-wave grep for "steady span" and "tempo change" lists (2026-08-20-9f5a3914, 2026-10-24-3310742e, 2026-10-29-bea11e68, 2026-11-19-e5229eba) were not opened.
- `tools/replay_schedule.cpp` main lines 270-365 hold the press groups, the squeeze-out group rule and `far_press_refusal`; they have no F1 question and belong to F2 and F3. Lines 560-1050 on main and 310-end on the branch were read only where F1 rows above name them.
- `git log -L` was not run; blame at the pinned refs and the commit messages were used instead.
- Python side (`play_chart.py`, `sp_compare.py`) was not reread this wave.
