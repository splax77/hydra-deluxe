# Verifier report V03 (task RTA-V03, agent a1fa9d0a0ffe4be4a, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6)

Batch: F1-branch-07 to -11 and F1-wave2-01 to -03, plus the three side notes in F1-wave2. Read only. Everything below is "by reading" unless it says otherwise. Code was read with `git show` and `git grep` at main f70b623ac and branch a1f07c97. Files read: `tools/replay_schedule.cpp` and `.h`, `tools/ch_probe/experiments/play_chart.py`, `src/core/squeeze_rating.cpp` and `.h`, `src/core/model.cpp` and `.h`, `src/core/replay.cpp`, `src/app/preview_view.cpp`, `tests/single_owner/rules/core.json`, the decision log, `docs/agents/rulings/code-and-engine.md`, and the removed schedule-ratios plan (`git show 9f6ad74b5^:...`).

A general point on the finders' line numbers: for the branch file `tools/replay_schedule.cpp` the F1-branch report's numbers are about 57 lines too low (details under F1-branch-07). Names and code are right. The F1-wave2 report's numbers for main and for the branch's `anchor_lead_ms` are right.

## F1-branch-07: the read conversion, C++ `plan_conversion` and Python `own_end_now_ms`

Verdict: **holds with changes** (ref branch).

Homes found, all four:
1. C++ branch `tools/replay_schedule.cpp`: `plan_conversion` at 260-272, `read_range_around_plan` at 274-293, `own_at_read_ms` at 295-298, `read_at_own_ms` at 302-305. The report says 203-215, 217-236, 238-241, 245-250. Those numbers are wrong. The code matches the report's description.
2. Python branch `play_chart.py`: `_conversion_base` 448-455, `own_end_now_ms` 458-467, `_in_read_range` 470-479 (unchanged by the branch, as the report says; it is not in `git diff f70b623ac...a1f07c97`).
3. Main `end_conversion(own, read)` at main 237-239 is `{own.early / read.early, own.late / read.late}`. Main's `read_at_own_ms` (243-246) reads the stored ends. Correct.
4. Engine: `git grep -i -E "conversion|read_range|plan_conversion"` over `src` at a1f07c97 finds nothing that converts one end's move into another's (the hits are unrelated: audio, flam). `transfer_scale_between` (squeeze_rating.cpp:13) gives one end's ratio per end, as the report says.

Table rows recomputed:

| Input | C++ | Python | Holds? |
|---|---|---|---|
| plan file, read at or after the planned read | `own_end + late * (read - aim_end)` (cpp 296-297, `>=` is late) | `base_own + conv["late"] * (read - base_read)` (py 466-467, `>=` is late) | yes |
| read exactly the planned read | late side, times zero | late side, times zero | yes |
| file with no `conversion_from` | not written | stored ends used as base (py 453-455) | yes, see Split 1 |
| unknown key value | n/a | `ValueError` (py 438-440) | yes |
| key "plan" and `aim_end_ms` null | n/a | `ValueError` (py 441-443) | yes |
| read does not move later as the press does | `plan_conversion` returns nullopt on `!(read_late > 0.0) \|\| !(read_early > 0.0)` (cpp 269); `end_link` returns nullopt (cpp 949) | n/a | yes |
| step 1e-3 ms | `kPlanSlopeStepMs = 1e-3` (h 203, comment "Small next to any steady span") | n/a | yes |
| offset exactly 0 | `read(0+h)-read(0)` and `read(0)-read(0-h)` (cpp 267-268). `end_at_offset_ms` sends offset 0 to the Late call, and `end_at_lead_ms` at lead 0 returns `ms.at(end_tick)` exactly (squeeze_rating.cpp:36) | n/a | yes |

What in the candidate is wrong or overstated:
- Line numbers, as above.
- "C++ writes the key every time (`conversion_from` = "plan" whenever `p.link`)" is not quite right. cpp 1518 writes `"plan"` when `p.link` is set and null otherwise. A press with no link also has a null `end_read_after`, and Python returns `{}` for those before it reads the key (py 424-425). So the null case is never read. The conclusion stands.
- The Python docstring (py 463-464) says `own_at_read_ms` "worked out the conversion". The header (h 182-184) says `own_at_read_ms` is the sum, and the conversion itself comes from `plan_conversion`. The report quotes the docstring correctly; the docstring is loose.
- The header-comment quotes (h 179-182, h 225-227) are word for word.

Splits (each its own line):
- Split 1 (same question, two answers): for a file with no `conversion_from`, Python takes the stored ends as the base (py 453-455) and the branch's C++ no longer writes that rule. Main's C++ wrote stored ends (main 243-246, 789). So files made by main's tool and played by the branch's player would use the older rule. That is what the code does. Whether it is a problem is for the main session. No chart shown.
- No other row differs.

Open: `read_at_own_ms` divides by the conversion (cpp 304) and nothing checks the conversion is above zero there; `plan_conversion` only checks the read slopes. By reading, the own slope is not shown to reach zero. Not settled; it needs a run only if someone wants it. K3 for the 1e-3 step stands: no ruling found (the step appears first in `ceb3bfb32`, not on main; grepped the decision log and `docs/agents/rulings/`).

## F1-branch-08: `read_range_around_plan`

Verdict: **holds with changes** (ref branch).

Home found: `tools/replay_schedule.cpp` 274-293 (the report says ~217-236). It calls `steady_spans_at_ms(link.aim_end_ms, ...)` and `steady_spans_at_ms(link.own_end_ms, ...)`, divides the own span by the conversion (only when above 0), and takes the nearer side. Confirmed.

Table rows recomputed against `steady_spans_at_ms` (squeeze_rating.cpp:46-59, strict `<` and `>`):
- no change on either side: both null; `_in_read_range` is true for a press with a null side: yes (py 478-479).
- own conversion not above 0: `in_read` returns nullopt (cpp 281): yes. The comment is quoted word for word (cpp 277-280).
- change exactly at the read end: neither side bounded, because `t < at_ms` and `t > at_ms` are both strict (squeeze_rating.cpp:55-56): yes.
- smaller span wins: `nearer` uses `std::min`: yes.
- plain-pressed press: `end_link` with `moved` false sets `aim_end_ms` to the stored read (cpp 952): yes.

What is overstated: "Engine owner ... none in `src`" is only partly right. `steady_spans_at_ms` is an engine function and its own header comment says "The schedule's read ranges around a planned end read it" (squeeze_rating.h, near line 100). The engine owns "how far to the nearest change from a moment, each side". The tool owns the combination (own span through the conversion, then the nearer). The report does say the tool calls it, so this is a wording point, not a missing home. The kind label "K5-adjacent" is off: K5 is core code, and this code is in the tool.

Splits: none. The Python `_in_read_range` and the C++ range agree in shape (open null side, ends included); the numbers' meaning is the schedule's.

## F1-branch-09: `step_on` against `Activation::end_anchor_tick`

Verdict: **holds with changes** (ref branch).

Homes found: `tools/replay_schedule.cpp` 725-732 (the report says 727-732; the comment starts at 725). The quoted comment is word for word, with one more sentence ("Unset when none is."). Engine `src/core/model.cpp` 797-801: comment and body match the quote.

Claims checked:
- "The branch now feeds `step_on`'s result into `end_anchor_tick` (lines 906, 911)": true. Lines 906 and 911 call `act.end_anchor_tick(*step)`. On main the same read was planned from the chord's own tick: main 731 uses `step_on(act, tick)` and main 753 passes `tick` as the anchor to `steady_spans`. So the branch moved the read's anchor from "the chord" to "the step's anchor", which is the engine's D1 rule. The `step_on` lambda itself is not in the branch diff.
- "No `src` function gives the step read after a given chord": **not complete**. `Activation::meter_bars_at` (model.cpp:735-750, header model.h:713-723) holds the engine's own "which step is in force at a tick" loop: "the last step at or before `tick` ... The first step stands for every tick before it." It is inline in that function and returns bars, not a step index, so a caller cannot ask it for the step. The finder did not name it.

The two search loops, row by row (the engine loop at `just_before` false, against `step_on`):

| Chord tick | `step_on` | `meter_bars_at` loop |
|---|---|---|
| equals one or more steps' ticks | the last step with that tick | the last step with tick at or before it: the same |
| lies between two steps' ticks | unset, so the schedule refuses ("has no SP-end step on chord") | the earlier step |
| before the first step | unset | step 0 (the first step stands for every tick before it) |

Split lines:
- Split 1 (rows 2 and 3): the tool refuses where the engine's loop picks an earlier step. They answer related but not obviously the same question: the engine's loop answers "how many bars are left at this tick" for the gauge (comment: "the SP end in force there"), the tool answers "which end does the player read after this chord". Whether a chord that is not on a step tick can be read at all is open: the reads' chords are the activation's chord, the final anchor chord (a clamp step's tick, or the activation) and each led squeeze's anchor chord, which `end_anchor_tick` returns, so each is a step tick or the activation tick. By reading I did not find a chart where the rows differ. Open: needs a chart where a read chord is not a step tick.
- The report's claim that `step_on` and `end_anchor_tick` answer different questions holds: one finds a step from a tick, the other finds a note from a step.

## F1-branch-10: `step_end_at_lead_ms`

Verdict: **holds with changes** (ref branch). The caller question is now settled.

Homes: definition `src/core/squeeze_rating.cpp:44-49`, declaration `squeeze_rating.h:180`. Both match the report. The wave-2 candidate F1-wave2-04 resolves it and I rechecked it: `git grep -n step_end_at_lead_ms a1f07c97 -- .` (the whole repo, not just tools, tests and src) finds only those two lines. Nothing in `docs` names it. It does not exist on main (`git grep` at f70b623ac finds nothing). It was added by `5444ea52b` (found with `git log -S`), the branch commit that moved the schedule onto `end_at_lead_ms`.

What in the candidate is wrong: it says "caller not searched" and leaves "no caller" open. That is now closed: no caller anywhere on the branch. It is "K6-adjacent / dead code" as written.

One more line the candidate does not say: the tool does by hand what this function does. `tools/replay_schedule.cpp` 114-115, 256-257 and 906-907, 928, 947-948 call `end_at_lead_ms` with `act.end_anchor_tick(step)` and `act.sp_end_steps[step].end_tick`, which is exactly the body of `step_end_at_lead_ms` (squeeze_rating.cpp:47-48). So the engine has a function that pairs a step with its anchor and its end, and the tool rebuilds that pair itself at each call. By reading, same answer today. Whether this counts as a finding is for the main session.

Splits: none (same pair, same call).

## F1-branch-11: the player's band copies

Verdict: **holds with changes** (ref branch). It is a statement that the branch changes only the floor in these functions, and it is true, but the candidate lists no table and one edge needs saying.

Home and diff check: `git diff f70b623ac...a1f07c97 -- play_chart.py` touches `retime_from_end` (adds `_floored`, `_after_floor`, `_plain_at`), `_ending_at` and `moved_band` only for the floor (`judge_after_ms`). It does not touch `end_band` (py 407), `band_middle_ms` (py 412), `_window_band` or the threshold comparisons. Correct.

What is wrong: the report names `late_gem_band` as a Python function. Python has no `late_gem_band`; the C++ has it (replay_schedule.cpp:174). Python has `end_band`, `band_middle_ms`, `moved_band`, `_ending_at`. Line numbers for the edge choices are 571-572 and 580, not ~566-580.

Copies: `band_middle_ms` is `(from + to) / 2` in both (cpp 163, py 412-415). `end_band` in C++ is a band with the window's front edge (cpp 169-172) and in Python a plain dict builder (py 407-409); not the same function, the Python builds the band the C++ rule describes.

Edge not in the candidate (two homes answering one question at one input):
- Where the late gem's own end reaches the window's back edge. C++ comment (cpp 311-313): the band "is empty once the end reaches that edge", and a late gem's band is strict at its start (cpp 175). Python `moved_band` (py 675-686) treats `own_now_ms >= window_to_ms` as empty. But the fallback test in `retime_from_end` (py 572) is `read_end_ms > block["if_end_after_ms"]`, strict. So at a read exactly on the threshold the band is already empty (moved_band) yet the fallback is not taken. For a squeeze-in the test is `<` (py 580) and `_ending_at` keeps a one-point band at the front edge (py 656-657), which agrees. Split 1 (late gem only): at exactly that read, the two disagree. Hitting it needs a float equality, so I do not expect a chart; open: needs a run.

## F1-wave2-01: the schedule names two ends for one activation

Verdict: **holds with changes** (ref main).

Homes found at main: `tools/replay_schedule.cpp` 480-484 (the comment, quoted word for word), 492 (`final_ends` from `deact_tick()`), 493 (`sp_ends` from `window_end_tick()`), 547 (`ends_sp` from `sp_ends`), 873 (`on_end`), 993, 1012, 396. Engine `deact_tick()` (model.cpp: last step's `end_tick`) and `window_end_tick()` (model.cpp: `sqout_tick` when `!after_sp_end(sqout, D)`, else D; header comment model.h:706-712). The scan note in `core.json` line 2770 is quoted correctly.

Table, recomputed from the code:

| Activation | `deact_tick` | `window_end_tick` | `ends_sp` | judged by the end (line 993) |
|---|---|---|---|---|
| no squeeze-out | D | D | true on D | yes |
| squeeze-out chord X before D | D | X | true on X, false on D | no (`sqout_tick` is set) |
| squeeze-out equal to D | D | D | true | no |
| `sqout_tick` after D | D | D | true on D | **no** |
| no steps | unset | unset | none | refusal at 396 |

Row 4 is wrong in the report. Line 993 is `if (on_end && acts[end_act[c.tick]]->sqout_tick == std::nullopt)`. Any set `sqout_tick`, before, at or after D, skips the end band. The report's row says "yes" for the `sqout_tick` after D case. Correct answer: no.

Split lines:
- Split 1: for an activation with a squeeze-out chord X before D, the chord row says Star Power ends on X (`ends_sp`) while the press timing for D's chord is not judged by the end at all (line 993 skips it), and the chords judged by an end use D (`on_end` at line 873 and `deact_tick()` at line 1012). The engine's own comments name the two questions: `deact_tick` "Star Power would end with nothing squeezed out" against `window_end_tick` "as played". The one-end ruling (`docs/agents/rulings/code-and-engine.md` line 12, verified word for word) says one end. Which question each side answers is the engine's wording above.
- The report says F1-main-09 and -10 do not mention `window_end_tick`; it is "new". Not new in the repo: `tests/single_owner/rules/core.json` already has a scan row for `tools/replay_schedule.cpp` that reads D, and its "why" says "Owner map row T5-8: the press timing covers the gap from the squeezed chord to D; the ends_sp label reads Activation::window_end_tick instead". So a past owner-map row already records this exact pairing (I read the row at f70b623ac, rule ending at core.json:2770). The candidate does not mention that row.

## F1-wave2-02: one lead used for several squeezes, rooms not checked

Verdict: **holds** (refs main and branch).

Homes found: main `anchor_lead_ms` 162-235, largest lead 175-183, all squeezes split at it at line 662, rooms written at 687-688, `feasible` from `ends->is_short()` at 691. Branch `anchor_lead_ms` 198-253, largest lead 211-219, `chosen = max(0, lead)` at 235, early return at 236, room check 242-251.

Table rows recomputed:
- one squeeze, lead above 0: its own lead, no room check on either ref: yes.
- two squeezes, 20 and 35: 35 for both, no room check on either ref: yes (main loop at 177-183; branch 213-219).
- one squeeze, lead below 0: main refuses (192-198); branch uses 0 and checks both rooms of every squeeze at 0, accepted at exactly 0 (`< 0.0`, cpp 244): yes.
- two squeezes, one below 0 and one above: the larger wins: yes.

The claim that on the branch "the room check runs only when the lead was clamped": yes, line 236 returns first.

Splits: none between homes. The candidate's open point (the first squeeze at 35 is not at its own equal room) is true by reading. The squeeze press's room is `side_s - |aim_end - squeeze_ms|` (cpp 192), which has an absolute value, so it need not rise with the lead. Nothing in the code bounds it for a lead at or above 0. No chart shown.

## F1-wave2-03: who put the refusal in, who took it out, and what is on record

Verdict: **holds** (ref branch).

History checked:
- `b60fd96dd` (2026-11-08) "hydra_replay schedule plans every press ... (TC2)", session 6341c618-c4ce-498f-b3f9-eaa40a90b3c7, no body: yes. It is in main.
- `c1053c6ce` (2026-11-13) "Schedule checks the read end's steady span and writes read_range_ms": yes, in main.
- The removed plan (`git show 9f6ad74b5^:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`, line 63) says word for word "A ratio is true only while the end stays between two tempo or time signature changes. The schedule already refuses a lead that moves the anchor or the own end past such a change". Its Question 1 (line 183 on) is "Where a middle step's ratio lives": about storing, not about the refusal. Yes.
- Branch commits `32d83694d`, `5444ea52b`, `ceb3bfb32`: all session aa0ce9ac-24c9-4938-bb7c-fb0e540f4bff and all ancestors of a1f07c97. The subjects quoted in the candidate are word for word. `32d83694d`'s body says it "clamps the lead to the range from zero to the largest every steady span allows" and later commits removed that: yes.
- `fe7f4bd29` (2026-11-22) "a zero equal-room lead is the anchor on its own time, not a press the other way": yes, session 7ff4eef0, in main. The Mouths Like Sidewinder Missiles chords 740 and 1240 are in its body.
- Main's refusal comment (main 186-187) is quoted word for word.
- "On record from the user for crossing a tempo change: none": I searched `docs/agents/rulings` (no hit for steady, tempo change), the decision log (only D17 on the hover hint and a spec line on a meter; neither about a lead crossing a change), and the session index for `aa0ce9ac` (no card). The removal of the refusal has no user words in those places. The search is by keyword, so it is not a proof that none exist.

Splits: none among homes. The table (refusal against branch) is by reading.

## Side notes in F1-wave2

1. Side note 1, main `tools/replay_schedule.cpp:700` cites the removed plan with `git show 48401572:...`: **holds with changes**. The comment is at main 700 and 219. `48401572` resolves to merge commit 484015728 ("Merge branch 'claude/ch-save-files'"), and `git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md` prints the plan, so the pointer works. The note's "was not checked" is now checked. The plan was removed by `9f6ad74b5` ("Remove the finished schedule-ratios plan"): yes.
2. Side note 2, branch commit `6df3c63d5`: **holds**. Subject quoted word for word; the body is only the trailers (Task: schedule-refusal-fixes, Agent: main, Session: aa0ce9ac); it has two parents (b41e72fd5 and 4f277543c), so it is a merge, and the checks on `Agent: main` show no problem.
3. Side note 3, `docs/development.md:558` names `end_at_lead_ms` and nothing in `docs` names `step_end_at_lead_ms`: **holds**. `git grep -n end_at_lead_ms a1f07c97 -- docs` finds only that line; `step_end_at_lead_ms` finds nothing outside `src/core/squeeze_rating.cpp` and `.h`.

## Count

Eleven verdicts for eleven items (8 candidate ids and 3 side notes): holds 4 (F1-wave2-02, F1-wave2-03, side notes 2 and 3), holds with changes 7 (F1-branch-07, -08, -09, -10, -11, F1-wave2-01, side note 1), does not hold 0.

## Edits in the tree I did not make

None found. I wrote only this file and scratch files under my scratch folder.
