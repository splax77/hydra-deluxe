# F1, ref branch (a1f07c97): where Star Power ends and how a read end moves later presses

Agent a1172682d98abf9a9, task RTA-F1-branch, session 75aa6e2a. Read-only; nothing run. Every claim is "by reading" unless it says otherwise. Read: the plan sections the brief names, `common.md`, `scout-candidates.md`, the branch's own diff (`git diff 743bbddec...a1f07c97 -- tools src`) for src/core/squeeze_rating.{h,cpp}, src/core/timing.{h,cpp}, tools/replay_schedule.{h,cpp}, tools/ch_probe/experiments/play_chart.py, and the pinned worktree for the engine owners (src/core/model.cpp 715-835, squeeze_rating.cpp whole top half). I did NOT open: D318-D339 text, ADRs, the removed plans, rulings other than the one quoted in common.md, session cards, `git log -L` history of the lines. See "Homes not reached".

The one-end ruling (`docs/agents/rulings/code-and-engine.md` line 12) is in force for every line below: nothing here treats the 3 ms backend leeway as a second end. None of the code the branch adds reads `backend_leeway_ms`.

## F1-branch-01 (scout C07, K5 and K2): `end_at_lead_ms` against the engine's other ways of placing an SP end

Ref: branch. Kind: K5 (a second place inside the engine that answers "where does the end land"), with a K2 edge at the sub-tick versus whole-tick end.

Homes, with the question each answers in its own words:

1. `src/core/squeeze_rating.cpp:33-42` `end_at_lead_ms`, declared with its comment at `src/core/squeeze_rating.h:75-86` (branch lines 164-176): "Where the end at `end_tick` lands, in ms, once the note at `anchor_tick` that moves it is judged `lead_ms` off its own time... Star Power runs a whole number of measures on the continuous count (MeasureCount), so the end stays the same measures past the moved press... Off the scoring surface, like measures_at_tick_f: it never feeds the graph or a record." Its only callers are in tools (replay_schedule.cpp `end_shift_ms`, `end_at_offset_ms`) and tests; no src caller (`git grep end_at_lead_ms -- src` finds the definition and `step_end_at_lead_ms` only).
2. `src/core/timing.cpp:333-335` `SongTiming::plusmeasure` and `MeasureCount::tick_after` (timing.cpp:242): "walked span by span in exact fractions and floored to a whole tick once" (timing.h comment above the declaration at line ~240). This is the engine's rule for where an end sits when the search puts it down. It is called from `src/search/graph.cpp:53-57` `ScoreGraph::plusmeasure`. Doc: `docs/clone-hero/05-star-power.md` SP-32 "Hydra puts the end on a whole tick" (label "Hydra assumes it, never checked").
3. `src/core/squeeze_rating.cpp:13-23` `transfer_scale_between`: the end's slope against the anchor at lead zero, one ratio per side from `ms_per_measure_at`. The new header comment says "transfer_scale_between is this rule's slope at a lead of zero, so inside the steady spans the end moves exactly the ratio times the lead." That is a claim about two engine functions agreeing; no engine test of it was in the diff I read (the tests I saw are `tests/single_owner/rules/core.json` lines 768-774, which check `end_at_lead_ms` against `ratio->late * lead` for one chart; that file is a scan allow-list, not a test of the claim).
4. `src/core/model.cpp:746-747` `Activation::meter_bars_at`: measures between a tick and `end_tick` on `measures_at_tick_f`. This is the same measure arithmetic read the other way (the bars left) and does not place an end.

Inputs and answers (each split is its own line):

| Input | Home 1, `end_at_lead_ms` | Home 2, `plusmeasure` / stored `end_tick` |
|---|---|---|
| lead exactly 0 | `ms.at(end_tick)`: the stored whole-tick end (line 36) | the whole-tick end itself; same |
| lead tiny, above 0 | `ms_at_tick_f(ticks_at(measures_at(tick_at_ms(press)) + past))`, with `past` taken between the anchor and the stored whole-tick `end_tick`; continuous with lead 0 | n/a: plusmeasure is never asked for a moved press |
| a real lead (a press moved off its note) | the end lands on a fractional tick | if the engine put the end down from that moved press it would be `floor(press_tick + N measures)`, a whole tick (SP-32). Split S1: the tool's moved end is sub-tick, the engine's rule for an end is whole-tick. The two differ by up to one tick (the SP-32 evidence says about 1.7 ms at resolution 192 and 186 BPM). The header comment says the sub-tick form is "off the scoring surface"; the file's planned end and the engine's whole-tick end are the same question ("where does the end land") |
| press crosses a tempo or time signature change | answered across the change by measure position | answered the same way by plusmeasure; both read `MeasureCount` |
| `anchor_tick == end_tick` | `past = 0`, end lands on the moved press | not reachable by a real activation by reading; not checked |
| `Press::Early` at a lead larger than the anchor's ms | `press_ms` can be below 0; `tick_at_ms` and `ticks_at` for a negative position were not read for a clamp (`MsIndex::tick_at_ms`, timing.cpp:106, not opened) | n/a |

Split S1 is the K5 question the brief asks: the branch adds a second engine function for "where does an SP end land" that does not floor to a whole tick, beside the existing one that does. Claim: by reading. I did not find a chart where the difference changes a pass line; not looked for.

## F1-branch-02 (scout C07, K5): `steady_spans_at_ms` against `steady_spans`

Ref: branch. Kind: K5.

Homes:
1. `src/core/squeeze_rating.cpp:166-173` `steady_spans(anchor_tick, end_tick, timing)`, with the helper `spans_at(tick, changes, ms)` at lines 149-162. Its header comment (squeeze_rating.h, the `SteadySpans` struct) explains that a change on the tick itself bounds neither side, and `spans_at` reads the early side at `tick - 1` and the late side at `tick`.
2. `src/core/squeeze_rating.cpp:175-188` `steady_spans_at_ms(at_ms, timing)`: "The same two sides around a moment `at_ms` that need not sit on a tick, such as an end a lead has moved: back to the last change strictly before it and on to the first change strictly after it" (squeeze_rating.h, new lines ~99-105). It reuses `measure_length_changes` but does its own walk.

Inputs and answers:

| Input | `spans_at` (tick) | `steady_spans_at_ms` |
|---|---|---|
| a change exactly on the moment | ticks: a change on the tick bounds neither side (`before` reads at `tick-1`, `after` starts after `late`) | `t < at_ms` and `t > at_ms` are both strict, so a change exactly at `at_ms` bounds neither side. Same rule. |
| no change before | `before` unset | `before` unset |
| no change after | `after` unset | `after` unset |
| a change at tick 0 | `measure_length_changes` leaves tick 0 out for both | same list, same |
| two changes at the same ms | n/a | `before` takes the last, `after` the first; same as `spans_at` |
| `at_ms` between ticks | needs a tick; cannot be asked | answered |

I find no row where the two disagree. They are two walks of one list for the same question; whether that is "a second owner" is not graded. The list function `measure_length_changes` is shared (one owner of the change list). Claim: by reading.

## F1-branch-03 (scout C07, K5): `MeasureCount::ticks_at` against `MeasureCount::measures_at` and `tick_after`

Ref: branch. Kind: K5.

Homes: `src/core/timing.cpp:235-239` `ticks_at(measures)` (new), "the inverse of measures_at"; `timing.cpp:~220-232` `measures_at(ticks)`; `timing.cpp:242` `tick_after(ticks, add)`, "walked span by span in exact fractions and floored to a whole tick once". Question each answers: `measures_at`, where a tick sits on the count; `ticks_at`, which sub-tick a count position falls on; `tick_after`, which whole tick lies `add` whole measures past a tick.

Inputs and answers:

| Input | `ticks_at` | `tick_after` |
|---|---|---|
| a measure position at a span start | `index_at(elapsed_, measures, kSelf)` picks the last span "whose count has reached `measures` by its start", so a position exactly on a span start takes the later span; answer is the span's own `starts_[i]` | exact fractions; lands on the same tick |
| a position before measure 0 (negative) | `index_at` on a negative value was not read; whether it clamps to span 0 and extrapolates with span 0's slope is not known by reading | `add` negative is allowed |
| a fractional position inside a span | `starts_[i] + (measures - elapsed_[i]) * tpm_[i]`, doubles | floored |
| whole measures only | gives a whole-tick number in exact doubles only when the fractions are exact; tick_after does exact fractions | exact |

So `ticks_at` is the doubles route to the question `tick_after` answers exactly, and they differ by the flooring (same line as S1 in F1-branch-01). Claim: by reading.

## F1-branch-04 (scout C01, C02): the anchor's shift of an end, `end_shift_ms`

Ref: branch. Kind: K1 on main becomes K5/K2-adjacent on the branch.

Homes:
1. `tools/replay_schedule.cpp` `end_shift_ms` (branch lines ~101-117): "How far an anchor judged `lead_ms` off its chord's time moves the end at `end_tick` that the note at `anchor_tick` moves (design point 4)... The one place the end's shift is worked out; the splits, the equal-room lead, the reads and the final-end chord's band all call it." With timing it is `end_at_lead_ms(lead) - end_at_lead_ms(0)`. Without timing (`timing == nullptr`) it is `-ratio*lead` (early) or `ratio*lead` (late).
2. Engine: `src/core/squeeze_rating.cpp:33` `end_at_lead_ms` (home 1 of F1-branch-01).
3. Engine: `src/core/note_window.cpp:67` `scaled_anchor_ms(anchor_side_ms, ratio) = anchor_side_ms * ratio`, which is the same "ratio times a lead" product on the engine's side for the effective window; and `transfer_side` (note_window), which the tool's `moving_side` forwards to (header comment "transfer_side (core/note_window.h), the same side the Dynamic Hit Window row's tag reads").

Inputs and answers:

| Input | With `timing` | Without `timing` (nullptr) |
|---|---|---|
| lead 0 | `end(0) - end(0) = 0` | `0` |
| lead L, inside one steady tempo | `end_at_lead_ms(L) - ms.at(end_tick)`, about ratio x L (the header's claim) | exactly ratio x L, with the ratio the stored one |
| lead L, crossing a change between anchor and end, or between press and end | the true move across the change (differs from ratio x L) | still ratio x L. Split S2: with timing and without answer differently across a change. Who builds a geometry without timing: tests ("a geometry built on plain numbers", replay_schedule.h `SqueezeGeometry::timing` comment). Production sets `g.timing = &timing` at the one place that builds geometries (replay_schedule.cpp ~line 795). |
| negative lead | `end_at_lead_ms` with Early/Late side; a negative `lead_ms` just flips direction (line 37), not guarded | `-ratio*lead` for an early anchor with negative lead gives a positive shift, the other way |

Also by reading: the read plan (branch ~lines 886-912) uses `act.end_anchor_tick(*step)` as the anchor of the shift for the read after chord `x`, where `step = step_on(act, chord x's tick)`. The lead applied belongs to chord `x`. `end_anchor_tick(step)` is "the latest clamp at or before the step", which need not be chord `x`'s tick (e.g. a step on `x` whose end was last pinned by an earlier clamp). In that row the code moves the read end by a press at `x` using the anchor of a different note, as `ms.at(anchor_tick)` is the basis for `press_ms`. Whether a real chart has that case is not looked for; this is a question the code raises, not a shown difference. Claim: by reading.

## F1-branch-05 (scout C03): the equal-room split

Ref: branch. Kind: K2 resolved on main (formula) now K3 (new numbers).

Homes: `tools/replay_schedule.cpp` `equal_room_lead_ms` (branch ~lines 81-90) with its comment (branch lines 58-80): "m grows with L, so that difference only falls, and its one root lies between zero and its value at zero; the lead is found by halving between them. Inside one steady tempo m(L) is r L and the root is (side_a - side_s + gap) / (1 + r). A difference already at or below zero at L = 0 has its root at or below zero... written as the steady-tempo root... and read only to say so." Engine owner for "equal room": none found in `src/core` by `git grep -n "equal\|room" -- src/core` (I searched names, I did not read each hit); D320 item 1 (Q9) covers an equal split, which I did not open. The halving is `last_lead_that_fits` (replay_schedule.cpp, branch lines ~40-51), 200 rounds, no ruling cited, also reused by `chain_judge_times` for F2.

Inputs and answers:

| Input | Answer |
|---|---|
| `at_zero > 0` (usual) | halving root of `at_zero - L - |m(L)| = 0` on [0, at_zero] |
| `at_zero == 0` | `at_zero <= 0` branch: `0/(1+r) = 0` |
| `at_zero < 0` | `at_zero/(1+r)` negative; the comment says "read only to say so"; `anchor_lead_ms` then clamps to 0 (see 06) |
| a tempo change inside the span | `m(L)` is the true move; root differs from the steady-tempo formula. The old main formula (`(side_a - side_s + gap)/(1+r)`) answered it only at steady tempo (main replay_schedule.cpp:118). This is split S3: the steady-tempo closed form remains in the code for `at_zero <= 0` while the other branch uses the halving; the two forms agree only when `m(L) = rL`. |
| loop limit | 200 halvings or `mid <= lo || mid >= hi`; the cap is a number nobody chose (no ruling in what I read) |

Claim: by reading. K3 candidates: 200 rounds; `kPlanSlopeStepMs = 1e-3` (F1-branch-07).

## F1-branch-06 (scout C04): `anchor_lead_ms`, the refusal removed and a clamp added

Ref: branch. Kind: K3 (a behavior change nobody was asked about).

Home: `tools/replay_schedule.cpp` `anchor_lead_ms` (branch ~lines 217-260). The main version (743bbddec:162-235) refused a lead that crossed a steady span ("moves past a tempo or time signature change") and refused a negative lead ("presses it the other way; no rule times that"). The branch deletes both refusals and writes: "A lead below zero would judge the anchor past its own time the other way, so zero is the floor"; "No tempo or time signature change caps the lead"; then it clamps `chosen = max(0, lead)` and refuses only if some squeeze on the anchor has a negative room at the chosen lead.

Inputs and answers (main -> branch):

| Input | main | branch |
|---|---|---|
| equal-room lead > 0, no change crossed | lead | lead |
| equal-room lead > 0, crossing a change | refusal line, no schedule for that anchor | lead (crossing allowed; the end then moves by the true rule) |
| equal-room lead == 0 | lead 0 returned (`lead < 0` is false) | `chosen == lead` returns 0 |
| equal-room lead < 0 | refusal | clamped to 0, accepted only if both presses of every squeeze on the anchor keep room >= 0 at 0 |
| lead < 0 and room at 0 is exactly 0 | refusal | accepted (`< 0.0` test, so 0 passes) |

Each row where main refused and the branch accepts is a visible change (a refusal now becomes a placed press). It is a question for the user by the plan's exit rules, not mine to pick. Claim: by reading.

## F1-branch-07 (scout C05, C08): the read conversion, C++ `plan_conversion` and Python `own_end_now_ms`

Ref: branch. Kind: K2 (two languages, plus a "plan" and an older "stored" rule), K3 (the step size).

Homes:
1. `tools/replay_schedule.cpp` `plan_conversion` (branch ~lines 203-215) and `read_range_around_plan` (217-236), `own_at_read_ms` (238-241), `read_at_own_ms` (245-250). Header comment (replay_schedule.h `EndLink`): "an error at the read end around the planned read converts to an error at the own end around the planned own end by the conversion, the slope of one against the other at the plan."
2. `tools/ch_probe/experiments/play_chart.py` `own_end_now_ms` and `_conversion_base` (branch lines ~71-97 of the diff): the same sum, on the planned ends for a file saying `conversion_from: "plan"`, on the stored ends otherwise. The docstring says "the schedule (tools/replay_schedule.cpp, own_at_read_ms) worked out the conversion"; header comment in the .h says own_at_read_ms is "The player's own_end_now_ms ... works the same sum from the file's numbers."
3. Main's version, kept here as the older rule: `end_conversion(own, read)` = own scale / read scale, each side over the same side (main replay_schedule.cpp:237), around the stored ends.
4. Engine: nothing converts one end's move into another's; the engine has `transfer_scale_between` per end (squeeze_rating.cpp:13) and the tool divides two of them (main) or measures slopes by two calls of `end_at_lead_ms` (branch).

Inputs and answers:

| Input | C++ branch (`own_at_read_ms`) | Python (`own_end_now_ms`) |
|---|---|---|
| file has `conversion_from: "plan"`, read >= planned read | `own_end + late * (read - aim_end)` | `base_own + conv["late"] * (read - base_read)`, same |
| read exactly equal the planned read | the late side (`>=`) | the late side (`>=`); same (multiplied by zero either way) |
| old file, no key | n/a: C++ writes the key every time (`conversion_from` = "plan" whenever `p.link`) | stored ends as base: the Python keeps a second rule alive for old files. Split S4: for a file with no key, Python's answer is the old stored-end rule, and C++ no longer writes it. By reading, this is a compatibility branch, not a disagreement on any file the branch writes. |
| unknown key value | n/a | raises ValueError |
| `conversion_from == "plan"` and `aim_end_ms` null | n/a | raises |
| `plan_conversion` when read does not move later as the press does | returns nullopt, so `end_link` returns nullopt, so the press has no link | n/a; the player reads no conversion |
| slope step | `kPlanSlopeStepMs = 1e-3` ms, "small next to any steady span" (replay_schedule.h) | n/a. No ruling for 1e-3; K3. A plan offset within 1e-3 ms of a tempo change would measure one side's slope across the change, by reading. |
| slope at an offset exactly 0 (a plain-pressed read) | `read(0+h)-read(0)` and `read(0)-read(0-h)`: early and late slopes at the stored end | n/a |

Note by reading: `plan_conversion` differences are taken from `end_at_lead_ms` at the 1e-3 step, so the conversion is a numerical slope of an engine function, not an engine value. The brief's rule ("a display decides nothing") does not bind here, but the conversion is a derived engine value kept in the tool, for the "carry out" question: the engine works the slope out only as `transfer_scale_between`'s ratios (per end, at lead zero); the slope of one end's move against another's is worked out in the tool by differencing, nowhere in `src`.

Claim: by reading. Whether the Python's `read_range_ms` check `_in_read_range` (play_chart.py:470, unchanged by the branch) matches `read_range_around_plan`'s new meaning: the C++ range changed meaning (planned read plus the nearer of the read span and the own end's span carried by the conversion; main's was stored end plus steady span), the Python test is the same `low <= read <= high` with open null sides. The shape agrees; the meaning of the numbers is the schedule's.

## F1-branch-08 (scout C08): `read_range_around_plan`

Ref: branch. Kind: K5-adjacent (tool builds a steady-span rule on engine `steady_spans_at_ms`), K3.

Home: `tools/replay_schedule.cpp` `read_range_around_plan` (branch ~217-236). It calls `steady_spans_at_ms(link.aim_end_ms, timing)` and `steady_spans_at_ms(link.own_end_ms, timing)`, converts the own end's span to read terms by dividing by the conversion, and takes the nearer. Engine owner for "how far may a read stray before the conversion stops holding": none in `src` by searching `steady`, `read_range`, `conversion` (names only). The conversion is a tool object.

Inputs and answers:

| Input | Answer |
|---|---|
| no change either side of either end | both sides null; the player's `_in_read_range` is always true |
| own side conversion <= 0 | `in_read` returns nullopt, "a side whose conversion is not above zero never moves the own end that way, so its own span bounds nothing" |
| change at exactly the read end | neither side bounded, as in F1-branch-02 |
| read side span 5 ms, own side span 5/c ms | the smaller wins |
| `aim_end_ms` for a press that had no lead (plain-pressed) | the stored end, so the range centers on the stored end |

Claim: by reading.

## F1-branch-09 (scout C06): `step_on` against `Activation::end_anchor_tick`

Ref: branch (unchanged by the branch). Kind: K2 candidate carried through.

Homes: `tools/replay_schedule.cpp:727-732` `step_on`: "The step whose end the player reads after the chord at `tick`: the last step on that chord, the end in force after it." Engine: `src/core/model.cpp:797-801` `Activation::end_anchor_tick`: "D1: an end is measured from the note whose timing moves it, the latest clamp at or before the step that set it, else the activation." The two answer different questions (which step is read after this chord; which note moves this step's end), and the branch now feeds `step_on`'s result into `end_anchor_tick` to get the anchor (lines 906, 911). So the read after chord `x` takes its anchor tick from the step, not from `x` (see the last paragraph of F1-branch-04). Where `step_on` would find no step but the engine has a step at an earlier tick, the tool refuses with "has no SP-end step on chord". No `src` function "the step read after a given chord" was found by searching `sp_end_steps` users in src/core/model.cpp, search/ (names only). Claim: by reading.

## F1-branch-10 (scout C08): `step_end_at_lead_ms`

Ref: branch. Kind: K6-adjacent / dead code. `step_end_at_lead_ms(act, step, press, lead, timing)` (squeeze_rating.cpp:44-49) is declared in the header and defined; `git grep step_end_at_lead_ms` in tools and tests: I did not run this grep over tools/ and tests/ separately, so "no caller" is not established. The tool calls `hydra::end_at_lead_ms` directly with `end_anchor_tick` and `end_tick` (replay_schedule.cpp `end_shift_ms`, `plan_conversion`). Claim: by reading, caller not searched.

## F1-branch-11 (scout C09, C10): the player's band copies

Ref: branch. The branch's player diff touches `moved_band`, `_ending_at`, `retime_from_end` fallback branches only to add `judge_after_ms` flooring (`_floored`, `_after_floor`, `_plain_at`), which is F2 (TM-50 same-pad order). It does not change `end_band`, `band_middle_ms`, `late_gem_band` or the fallback thresholds `if_end_after_ms` and `if_end_before_ms` (those come from the schedule's `read_at_own_ms`, now measured around the plan). So for F1: the thresholds' meaning moves with `read_at_own_ms` (branch lines 245-250, solving `own_at_read_ms` for the read), and the Python edge choices (`read_end_ms > if_end_after_ms`, `read_end_ms < if_end_before_ms`, play_chart.py ~lines 566-580) are unchanged.

## Scout lines

- C01: found, F1-branch-04 (main's `anchor_end_shift_ms` is renamed `end_shift_ms` on the branch and gains a timing path).
- C02: found, F1-branch-04 (`moving_side` and `moving_ratio` unchanged by the branch; forwarded to `transfer_side` as before, not re-read on the branch by me beyond the header comment).
- C03: found, F1-branch-05.
- C04: found, F1-branch-06.
- C05: found, F1-branch-07.
- C06: found, F1-branch-09.
- C07: found, F1-branch-01, -02, -03.
- C08: found, F1-branch-04 (no-timing fallback, S2), -05 (200-round halving), -07 (`plan_conversion` step, `conversion_from: "plan"`), -08 (`read_range_around_plan`).
- C09: on the branch's change only through the floor (F2); not on F1's change.
- C10: not on the branch's change (the thresholds' edge comparisons in play_chart.py are unchanged; their numbers now come from the plan-based `read_at_own_ms`, F1-branch-11).
- N1: found as stated, and unchanged by the branch: `git grep -n -E "kFrameMs|kJudgeEarlyMs" -- tools src` in the pinned worktree finds nothing; `docs/clone-hero/05-star-power.md` still cites `kFrameMs` 3.0 at tools/replay_schedule.cpp line 37 (SP-30 block). Not on the branch's change; confirmed missing on the branch.
- N2: confirmed. `SongTiming::sp_end_ms` is not found in src or tools in the pinned worktree (`git grep -n "sp_end_ms" -- src tools` finds only `PathAct::sp_end_ms` in preview_view.* and the `offset_from_sp_end(note_ms, sp_end_ms)` parameter in model.h:143). SP-27's Hydra line says "`SongTiming::sp_end_ms` in src/core/timing.cpp line 340". Not on the branch's change. K6.
- Other scout ids in my family (C01-C10, N1, N2) all listed above.

## Side notes

- `docs/clone-hero/05-star-power.md` SP-32 (Hydra puts the end on a whole tick) says "`SongTiming::plusmeasure` in src/core/timing.cpp line 320"; the function is at timing.cpp:333 on the branch. K6 in the line number only.
- `tools/replay_schedule.h` still carries a comment pointing at the removed plan `docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md` in the `EndLink` block (line ~175 on the branch); the branch rewrites part of the sentence but the pointer to the removed plan stays and is not a "design point 5" any more (the new rule moved). K6.
- `tools/replay_schedule.cpp` `end_at_offset_ms` (branch ~196-199) is a second place that turns a signed offset into an `end_at_lead_ms` call with `Press::Early`/`Late`; `end_shift_ms` takes a `Press`. Two ways to say "early by x" in one file.
- The test file `tests/single_owner/rules/core.json:768-774, 1076` carries `why` text calling `end_shift_ms` "the shift's owner" and saying `end_at_lead_ms` needs a fractional tick "since display_tick_at_ms rounds"; those are the scan's own claims about the new function, not read by me beyond the lines quoted.
- `tools/ch_probe/tests/test_play_chart.py` +137 lines on the branch: read only as evidence, not opened.

## Homes not reached

Not opened or not finished, for budget: the decision log (D318-D339, D320 Q9 text, D322, D341-D344, D353); the earlier audit's ledger, `docs/audit/2026-11-08-player-audit/`; ADRs 0011/0013/0014/0021/0023; `git log -L` history for `end_shift_ms`, `equal_room_lead_ms`, `anchor_lead_ms`; `MsIndex::tick_at_ms` and `MeasureCount::index_at` behaviour at negative and out-of-range inputs; a search of `src/search` and `src/app` for any other function that places an end at a moved press (I searched `plusmeasure`, `sp_end_ms`, `tick_after`, `measures_at_tick_f`, `steady_spans`, `transfer_scale_between` only); whether `step_end_at_lead_ms` has any caller outside src; `tests/test_replay_schedule.cpp` and `tests/test_squeeze_rating*` for an engine-side check of the "slope at lead zero equals `transfer_scale_between`" claim; `tools/ch_mcp/agent/press_schedule.ts`, `sp_tools.py`, `sp_compare.py` for any F1 home there (not read at all; the F1 brief on ref branch is limited to what the branch changes, and the branch does not change them).
