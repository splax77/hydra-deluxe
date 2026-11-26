# Verify V02: F1-main-09, F1-main-10, F1-branch-01 to -06, and the five F1-branch side notes

Task RTA-V02, agent ae5657d94e6890061, session 75aa6e2a. Read-only. Everything below is "by reading" unless a line says otherwise; nothing was run and no game was started. Main is read at f70b623ac, the branch at a1f07c97, both with `git show` from `C:\Users\Patrick\Downloads\Hydra\hydra-test`. The finders' line numbers for the branch were "~" guesses from the diff; the lines I give are the real ones at a1f07c97.

The one-end ruling (`docs/agents/rulings/code-and-engine.md` line 12) holds for everything below: none of the code the branch adds reads `backend_leeway_ms`, and none of the splits below is the 3 ms leeway.

## F1-main-09 (which chord is the last one paid inside Star Power, compare side). Ref main.

Verdict: holds with changes.

Homes found:
1. `src/core/backend_value.h:26-34`. Comment: "The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node)". `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0` (line 28); `after_sp_end(chord_tick, end_tick)` is `chord_tick > end_tick` (line 34).
2. `tools/ch_probe/experiments/sp_compare.py:571-596` `_check_end_chord`. Its docstring says: "The game's is the last chord whose first press (press_reach) is at or before the game's end time; Hydra's is the last chord its score JSON marks `in_sp` from act_tick to deact_tick." Game side, line 589-591: `end_ms = C.s_to_ms(rows[act.drop_row - 1]["sp_end_s"])`, then every chord with `reach[c["index"]].earliest_ms <= end_ms`, last one wins. `press_reach` is at line 107, `_landed_chord` at line 491. I had to open one more home the finder did not name: `src/core/replay.cpp:160-188`, which sets the score JSON's `in_sp` (`row.in_sp = sp_paid > 0`).

Where they differ, input by input:

| Input | Engine side | Compare, game side |
|---|---|---|
| a chord exactly at the end | paid (`<= 0`, `tick > end` is false) | paid (`earliest_ms <= end_ms`) |
| a chord with an early press, chord time after the end | after the end by `after_sp_end` | paid, because the test reads the chord's earliest planned press, not the chord's time |

The second row is a different input, not a different answer to the same one. The finder said the same ("different input (press time against chord time)"). It is true.

What is wrong or overstated in the candidate. "The engine side tests chord time" is right for backend_value.h, but the compare does not call `paid_by_sp_walk` or `after_sp_end`. Its Hydra side reads the replay row's `in_sp`, which `replay.cpp:171-188` sets through `core::paid_by_sp`. That function includes the backend leeway (`counted_without_squeeze`: `paid_by_sp_walk(offset) || offset < leeway`, backend_value.h:39-41). The compare then keeps only chords with `tick <= deact_tick`, and every such chord already has offset `<= 0`, so the leeway cannot change the answer there. "No leeway involved" is true in effect, but only because of that tick filter, not because the compare avoids `paid_by_sp`. By reading, the filter makes the two sides agree on the edge. Nothing here is a Star Power end split.

Splits: none shown.

Quote checks. The finder quotes the code docstring (sp_compare.py:573-576), not the user, and it is word for word. It cites "D319 item 2, Q7". I read `docs/audit/2026-10-03-fix-decisions.md:1840`: the item says "the end check fails when the last chord the game pays inside Star Power is not Hydra's deactivation chord", and the user chose the label "Judge vs Hydra (Recommended)". That label does not say how "pays inside" is worked out for the game. The rule "earliest planned press at or before the stored end" is the tool's own and has no user words behind it in what I read. The finder did not claim otherwise.

Open: no chart was run, so whether any chart separates the two (an early press on a chord past the end) is open and needs a live run or a replay.

## F1-main-10 (how the player reads the live end). Ref main.

Verdict: holds.

Homes found, each read: `tools/ch_probe/experiments/play_chart.py:972-985` and `:1338-1355` (the two read sites, same shape: `read_sp_end()`, None gives `NO_ACTIVATION_READ` and the presses stay, otherwise `C.s_to_ms`, then `retime_from_end`). `tools/ch_probe/engine.py:193-206` `sp_end`: returns None when the active byte is clear, otherwise the stored double in song seconds. `play_chart.py:439-448` `_in_read_range`: both ends included, a null side open. `tools/replay_schedule.cpp:790-792`: `read_low_ms = stored - before_end_ms`, `read_high_ms = stored + after_end_ms`, from `steady_spans`. `anchor_lead_ms` (replay_schedule.cpp:206-232) refuses only when `moved > span`, so `moved == span` is allowed, and the read lands exactly on `read_high_ms`, which the player counts as inside. The two agree on the edge, as the finder said.

Inputs: a read end exactly at `low` or `high` is inside; a null side is open; `sp_end` None is "no activation read". No row where two homes differ. The finder wrote no split and I find none. No quotes in the candidate.

## F1-branch-01 (`end_at_lead_ms` against the engine's other ways of placing an end). Ref branch.

Verdict: holds with changes. All four homes exist. The split S1 as written does not hold.

Homes found, with the question each answers in its own words:
1. `src/core/squeeze_rating.cpp:33-42` `end_at_lead_ms`; header comment at `squeeze_rating.h:164-176`: "Where the end at `end_tick` lands, in ms, once the note at `anchor_tick` that moves it is judged `lead_ms` off its own time ... Off the scoring surface, like measures_at_tick_f: it never feeds the graph or a record." Its src callers: none (`git grep end_at_lead_ms a1f07c97 -- src` finds only the definition, the declaration and `step_end_at_lead_ms`). Tool callers: `tools/replay_schedule.cpp:114-115` (inside `end_shift_ms`) and `:256-257` (inside `end_at_offset_ms`). Test callers: `tests/test_replay_schedule.cpp:2641-2643, 2676`.
2. `src/core/timing.cpp:333-335` `SongTiming::plusmeasure` and `timing.cpp:242` `MeasureCount::tick_after` (`timing.h:234-237`: "walked span by span in exact fractions and floored to a whole tick once, at the end"). Only caller outside timing: `src/search/graph.cpp:53-57`, used at graph.cpp:317-323 and :402-409 to put an end down from a chord's tick.
3. `squeeze_rating.cpp:13-23` `transfer_scale_between`: end ratios, early and late, per side.
4. `src/core/model.cpp:~735-749` `Activation::meter_bars_at` (measures between a tick and the end; it does not place an end).

Correction to the finder's "no engine test of it": the claim "`transfer_scale_between` is this rule's slope at a lead of zero" is checked by `tests/test_replay_schedule.cpp:2641-2643`: `end_at_lead_ms(384, 3072, Late, lead, timing) - end_ms == Approx(ratio->late * lead)`, the early mirror, and `end_at_lead_ms(..., 0.0, ...) == end_ms`. It uses one chart, one lead (20 ms), with the lead kept inside every steady span (test lines 2625-2635). The finder saw only the scan's copy of those lines in `tests/single_owner/rules/core.json:768-774` and called it "not a test"; the test itself is in test_replay_schedule.cpp. The finder's list of unreached homes did name that test file.

Table, recomputed:

| Input | `end_at_lead_ms` | `plusmeasure` |
|---|---|---|
| lead exactly 0 | `ms.at(end_tick)` (line 36), the stored whole-tick end | the whole-tick end it put down |
| lead above 0 | `ms_at_tick_f(ticks_at(measures_at(tick_at_ms(press_ms)) + past))` with `past` = measures from the anchor to the stored whole-tick `end_tick` (lines 38-41) | never asked about a moved press: its input is a chord's whole tick and a whole number of measures |
| a change between press and end | answered by measure position across it | n/a |
| `anchor_tick == end_tick` | `past = 0`, the end sits on the moved press | n/a |
| press before ms 0 or position before measure 0 | resolved by reading (the finder left it open): `index_at` (timing.cpp:35-41) returns span 0 for a key before the first entry, so `tick_at_ms` (:106-111) and `ticks_at` (:235-240) extrapolate span 0's slope. No clamp. | n/a |

Why S1 does not hold as written. The finder says: in the "real lead" row, the tool's moved end is sub-tick and the engine's rule is "floor(press_tick + N measures)", a whole tick, so "the two differ by up to one tick". Two things are off. First, the engine has no function that places an end from a moved press, so there is no engine answer to the same input; the whole-tick end exists only for a chord's own tick. Second, `past` is measured to the stored whole-tick `end_tick`, so the floored remainder of the engine's end stays inside the moved end: the moved end is the engine's whole-tick end plus the press's measure-based move, and it equals the engine's end at lead 0 and moves continuously from it. What the sub-tick form differs from is the game's decimal end that Hydra's whole-tick end rounds down (`docs/clone-hero/05-star-power.md` SP-32, label "Hydra assumes it, never checked"), and that is a question about the engine against the game, not the tool against the engine. By reading, no row shows `end_at_lead_ms` and `plusmeasure` giving two answers to one input.

Splits: none shown by the tables as written. The finder's S1 is not one (see above).

K5 and K2 check (what question each answers, from the code's own words and history). `end_at_lead_ms`: "where the end lands once the note that moves it is judged lead off its time ... off the scoring surface". `plusmeasure`: where the scoring graph puts an end for a chord's activation (SP-32). History: `5444ea52b` ("end_at_lead_ms keeps the end the same measures past the moved press across tempo and time signature changes; MeasureCount::ticks_at inverts the count"), `c363a7007` and `93a5270a3` (list the fractional tick as an owner line). The scan row `tests/single_owner/rules/core.json:1076` says the fractional tick is needed because `display_tick_at_ms` "rounds to a whole tick and floors at zero, which would move that end by up to half a tick; no screen shows this tick". Those are the code's reasons; I report them, I do not grade them. The 3 ms leeway is not read anywhere in these homes.

Quote check. The finder quotes SP-32's label ("Hydra assumes it, never checked") and "about 1.7 ms at resolution 192 and 186 BPM": both are in `05-star-power.md:339-347`, word for word. SP-32's own `Ruling:` line says card c0e1259d's choice "Exact count in both modes (Recommended)" covers Hydra's whole-tick count. The card line (`docs/sessions/2026-10-14-c0e1259d.md:31`) reads "chose 'Exact count in both modes (Recommended)' to 'Should 1.0 mode use the exact count too?' ... Star Power ends count exact whole numbers in both modes". That is about a whole number of measures in both modes, which is a card quote, not a filed ruling, and it does not itself say "floored to a whole tick". The finder did not lean on it.

Open: whether any real chart has a lead where the sub-tick end and a game stored end differ enough to change a pass line: open, needs a live run (SP-32 says the game stores a decimal).

## F1-branch-02 (`steady_spans_at_ms` against `steady_spans`). Ref branch.

Verdict: holds.

Homes found: `squeeze_rating.cpp:133-144` `measure_length_changes` (shared list, tick 0 left out, repeats of the value in force left out); `:149-162` `spans_at`; `:166-173` `steady_spans`; `:175-188` `steady_spans_at_ms`. Header comment at `squeeze_rating.h:99-105`: "The same two sides around a moment `at_ms` that need not sit on a tick ... back to the last change strictly before it and on to the first change strictly after it, each unset when there is none." All as the finder gave them.

Table recomputed:

| Input | `spans_at` (tick) | `steady_spans_at_ms` |
|---|---|---|
| a change exactly on the moment | not before (last change `<= tick-1`), not after (first change past `late`) | `t < at_ms` and `t > at_ms` both strict, so neither |
| no change before / after | unset / unset | unset / unset |
| change at tick 0 | not in the list | not in the list (same list) |
| at_ms between ticks | cannot be asked | answered |
| two changes at one ms | n/a: the list is unique by tick and ms rises with tick | n/a |

I find no row where they disagree. One thing the finder did not say: the tick version compares integer ticks, the ms version compares doubles `ms_index().at(k)` against `at_ms`. For an `at_ms` that is exactly some change's `at(k)` the strict test is exact, so the edge matches; for a value a hair off, the answer follows the float. Not a shown difference.

Splits: none. Quotes: only code comments, all word for word.

## F1-branch-03 (`MeasureCount::ticks_at` against `measures_at` and `tick_after`). Ref branch.

Verdict: holds with changes.

Homes found at the finder's lines: `timing.cpp:225-233` `measures_at`, `:235-240` `ticks_at`, `:242-282` `tick_after`; declarations at `timing.h:226-237`. Questions in their own words: `measures_at` "Continuous measure position at a tick"; `ticks_at` "The inverse of measures_at: the sub-tick position the count reaches `measures` at. Like measures_at it is in doubles, off the scoring surface"; `tick_after` "The tick `add` whole measures after (or, negative, before) `ticks` ... floored to a whole tick once, at the end."

Rows recomputed. A position exactly on a span start takes the later span and returns `starts_[i]`. A position before measure 0 resolves to span 0 and extrapolates (resolved by reading, finder had it open; same reason as F1-branch-01). A fractional position inside a span gives `starts_[i] + (measures - elapsed_[i]) * tpm_[i]` in doubles. For a whole `add` inside one span, `tick_after` gives `ticks + floor(add*tpm)` exactly and `ticks_at(measures_at(ticks) + add)` gives the same number up to double rounding (`measures_at` builds its result from a whole part plus `(rel - whole*tpm)/tpm`, which need not be exact), so the doubles route can land a hair under a whole tick where `tick_after` does not.

What is overstated: "ticks_at is the doubles route to the question tick_after answers exactly". By the code's own words they answer different questions: `ticks_at` turns a (possibly fractional) count position into a tick position; `tick_after` adds whole measures to a whole tick. `end_at_lead_ms` feeds `ticks_at` a fractional position (`measures_at(moved press) + past`), which `tick_after` cannot take. The "same line as S1" tie in the candidate carries S1's problem (see F1-branch-01).

Splits: none shown.

## F1-branch-04 (the anchor's shift of an end, `end_shift_ms`). Ref branch.

Verdict: holds with changes. S2 holds. One more split is shown by the code and the finder did not list it.

Homes found: `tools/replay_schedule.cpp:101-116` `end_shift_ms` (comment: "The one place the end's shift is worked out; the splits, the equal-room lead, the reads and the final-end chord's band all call it"). With timing: `end_at_lead_ms(lead) - end_at_lead_ms(0)`; without timing: `-ratio*lead` for an early anchor, `ratio*lead` for a late one. The struct comment at `replay_schedule.h:76-81`: "A geometry built on plain numbers leaves `timing` unset and stands for one steady tempo, where the end moves the ratio times the lead." Engine: `squeeze_rating.cpp:33` `end_at_lead_ms`; `note_window.cpp:67` `scaled_anchor_ms(anchor_side, ratio) = anchor_side * ratio`; `note_window.cpp:94-96` `transfer_side`. `moving_side` (replay_schedule.cpp:92) forwards to `transfer_side`.

Production sets `g.timing = &timing` at replay_schedule.cpp:797, the only place the tool builds a `SqueezeGeometry`; `end_shift_ms` is also called with `&timing` at :906 and :927. The null path is reached only by tests (e.g. `tests/test_replay_schedule.cpp:2652` builds a `plain` geometry).

Table recomputed:

| Input | with timing | without timing |
|---|---|---|
| lead 0 | 0 | 0 |
| lead L inside one steady tempo | about ratio x L (test 2641-2642 at one chart, L = 20) | exactly ratio x L |
| a change crossed between press and end, or anchor and end | the true move | still ratio x L |
| negative lead | direction flips, not guarded | `-ratio*lead` for early gives a positive shift |

Split S2 (finder's, holds): with timing and without answer differently across a change. By the struct comment, the no-timing form stands for one steady tempo on purpose, and production never reaches it.

Split not listed by the finder, by reading. On the branch the lead and the rooms come from `end_at_lead_ms` (replay_schedule.cpp:152-159, :178-193), which is true across a change, but `q["feasible"]` (replay_schedule.cpp:845) is `ends.has_value() && !ends->is_short()` from the engine's `squeeze_window_ends` (`note_window.cpp:112-125`): `safe_ms = anchor_side * priced->ratio + squeeze_side - needed`, one ratio, the lead-zero slope. Across a change the two can disagree (a room can be negative while `feasible` is true, or the other way). I did not run a chart. They answer neighbouring questions ("where do the planned presses sit" and "does the squeeze fit by Hydra's rating"), so whether this is a split depends on the question each is meant to answer; the finder's table does not show it, so I list it for the main session.

The finder's last paragraph (the read after chord `x` takes its anchor from `end_anchor_tick(step)`, not from `x`) is true by reading: `replay_schedule.cpp:886` `step = step_on(act, tick)`, `:906-907` `end_shift_ms(... act.end_anchor_tick(*step), act.sp_end_steps[*step].end_tick, lead_of[x])`. `end_anchor_tick` (`model.cpp:797-801`, "D1: an end is measured from the note whose timing moves it, the latest clamp at or before the step that set it, else the activation") can name a clamp earlier than `x`. Whether a real chart has that case is open: needs a chart or a run.

Quotes: only code comments, word for word.

## F1-branch-05 (the equal-room split). Ref branch.

Verdict: holds with changes.

Homes found: `replay_schedule.cpp:118-129` `last_lead_that_fits` (200 rounds; stops when `mid <= lo || mid >= hi`; returns `lo`); `:136-159` `equal_room_lead_ms` with its comment; `:132-134` `squeeze_end_at_lead_ms`. The finder's "branch ~lines 58-80" and "81-90" are not the real lines.

Rows recomputed. `at_zero = anchor_side - squeeze_side + gap`. `at_zero > 0`: halving of `at_zero - lead - |m(lead) - ...| > 0` on `[0, at_zero]` (the code tests `at_zero - lead - abs(squeeze_end_at_lead_ms(g, lead) - g.end_ms) > 0.0`); it returns the last lead that still fits, a hair under the root. `at_zero == 0`: `0/(1+r) = 0`. `at_zero < 0`: `at_zero/(1+r)`, negative, which `anchor_lead_ms` then clamps (F1-branch-06).

S3 (the finder's) holds as a fact: for `at_zero <= 0` the closed form is used, for `at_zero > 0` the halving, and they agree only when `m(L) = r L`. Their question differs in use: the closed form for `at_zero <= 0` is never placed as a press, because `anchor_lead_ms` clamps any negative lead to 0 (`replay_schedule.cpp:235-236`); it is "read only to say so", per the code's own comment (:148-151). So it is not shown to be a second answer to a placed lead.

Not in the finder's table: with several squeezes on one anchor, `anchor_lead_ms` takes the largest equal-room lead (`:213-219`), which compares a positive halving result with a negative closed-form value when the squeezes fall on different sides of zero. And for a returned lead above 0 it checks nothing about the other squeezes' rooms (`:236`); each of them is split at that lead (`:816`), and their rooms can go negative there, while `feasible` is the engine's safe sum. This was the same on main (F1-main-04's "one value used for many") and is unchanged by the branch.

The cap of 200 halvings has no comment, history or ruling that names it: the comment says only "Halving until the two bounds meet in a double". I found no document that names 200 (`git grep -i halving`, `last_lead_that_fits`, `equal_room` over docs). The finder's "a number nobody chose" is true in the sense that I found no record; I make no claim it was never chosen.

Quote check. The comment at :136-137 says: the user's "it can be split equally". The words are in `docs/audit/2026-10-03-fix-decisions.md:1845` (D320 item 1, Q9) and `docs/audit/2026-11-08-player-audit/questions.md:265`, and in `docs/sessions/2026-11-08-31e4f22f.md:31`, which reads: "hydra already knows what timing you need and it can be split equally" (19:28 UTC, on how a squeeze's timing is shared between its two presses). The user's full words in D320: "i provided 45 as an example. why do you keep carrying it forward as if it was a rule? hydra already knows what timing you need and it can be split equally". It covers: Hydra's rated need is shared equally between the two presses. It does not mention tempo changes, a steady tempo, halving, or a cap. It is a decision-log and card quote, not a line under `## Confirmed` in `docs/agents/rulings/` (I searched `docs/agents` and `docs/adr` for "split equal" and "equal room": nothing). Note the user's words say "what timing you need", meaning Hydra's rated need (`SPSqueeze::difficulty()`); the tool's `gap` is recomputed from `g.end_ms - g.squeeze_ms` instead (replay_schedule.cpp:153), the same pair of derivations F1-main-03 listed. That difference is carried over unchanged from main and is not in this candidate's table.

## F1-branch-06 (`anchor_lead_ms`, refusals removed, a clamp added). Ref branch.

Verdict: holds with changes.

Homes found: main `tools/replay_schedule.cpp:162-235`; branch `tools/replay_schedule.cpp:198-253`. Main refused in three cases besides the early-and-late one: lead below 0 (:192-198), `lead > span` or `lead*r > span` on the anchor or the end (:206-215), and a read end's span (:216-233). The finder's text names two removed refusals; the code removed all three. The branch's comments say so in words: "A lead below zero would judge the anchor past its own time the other way, so zero is the floor" and "No tempo or time signature change caps the lead" (:225-234).

Rows recomputed (main, then branch):

| Input | main | branch |
|---|---|---|
| equal-room lead above 0, no span exceeded | the lead | the lead |
| equal-room lead above 0, a span exceeded (moved > span) | refusal | the lead |
| equal-room lead exactly 0 | 0 | 0 (`chosen == lead`) |
| equal-room lead below 0 | refusal | 0 if every squeeze on the anchor has both rooms `>= 0` at 0 (the test is `< 0.0`, so exactly 0 passes); else a refusal naming the rooms |
| the read end's span exceeded | refusal | no check |
| early and late on one anchor | refusal | refusal (unchanged) |

Every row where main refused and the branch accepts is a visible change (a refused anchor is now pressed). The finder said it, I confirm. I found no card, plan or decision for it. The commits are `5444ea52b` (session aa0ce9ac, "so an anchor's lead may cross a tempo change") and `ceb3bfb32` ("anchor_lead_ms loses its end-span caps"); `git grep aa0ce9ac a1f07c97 -- docs` finds nothing and `docs/sessions` at a1f07c97 holds no card for that id. The user's Q9 words (see F1-branch-05) do not cover refusals or tempo changes. So "no record the user was asked" is by reading, with the limit that a card may not be written yet.

Splits: none between two homes; this is a changed behaviour, not two answers. The multi-squeeze point from F1-branch-05 applies here too (a lead above 0 is returned without checking the other squeezes' rooms).

## Side notes (the five under "Side notes" in F1-branch)

1. Holds with changes. `docs/clone-hero/05-star-power.md` says `SongTiming::plusmeasure` is at `src/core/timing.cpp` "line 320" at lines 159, 343 and 345, and "line 326" at line 283. At main f70b623ac the function is at timing.cpp:326; on the branch it is at :333 (the branch adds 7 lines to timing.cpp). So the doc is already stale on main (it says 320 in three places and 326 in one) and the branch moves it further. The finder said only the branch drift.
2. Holds with changes. `tools/replay_schedule.h:174-175` on the branch reads "Design points 3 and 4 of `docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md` (removed; `git show 48401572:...`)". The pointer is already in the "removed; git show" form `CLAUDE.md` asks for, so it is not a dangling pointer. What is stale is the numbering: the removed plan's point 4 is "Thresholds and fallbacks go into read terms" and its point 5 is the steady-tempo rule (`git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`), while `replay_schedule.cpp:102` cites "(design point 4)" for the end's shift by a lead. The finder said the pointer is "not a 'design point 5' any more": true for the .h block (the main-branch `ReadEnd` block that carried "design point 5" is gone on the branch), but `replay_schedule.cpp:346` still cites "Design point 5 of docs/superpowers/plans/2026-11-07-player-limits.md", a different plan.
3. Holds. `end_at_offset_ms` is at `replay_schedule.cpp:255-258`: `offset_ms < 0.0 ? end_at_lead_ms(..., Early, -offset_ms) : end_at_lead_ms(..., Late, offset_ms)`. Two ways to say "early by x" in this file: a `Press` value (`end_shift_ms`) and a signed offset (`end_at_offset_ms`). A third place also turns a press into a sign: `anchor_goes_early(...) ? -lead : lead` at :181 and :910.
4. Holds. `tests/single_owner/rules/core.json:768-774` and `:1076` carry those `why` texts. Line 769 says "the shift's owner is end_shift_ms in tools/replay_schedule.cpp, which sits in an unnamed namespace this test cannot call"; `end_shift_ms` is in the unnamed namespace that opens at replay_schedule.cpp:96 and closes at :130. Line 1076 says `display_tick_at_ms` "rounds to a whole tick and floors at zero, which would move that end by up to half a tick". The finder's paraphrase is right. The lines 768 and 773 are copies of test lines in `tests/test_replay_schedule.cpp` (see F1-branch-01 for the real test).
5. Holds. `git diff f70b623ac...a1f07c97 --stat -- tools/ch_probe/tests/test_play_chart.py` shows 137 insertions, 0 deletions, the same count against 743bbddec. I did not read the file's contents either.

## Count

13 verdicts for 13 items (8 candidates and 5 side notes): holds 5, holds with changes 8, does not hold 0.

Per item: F1-main-09 holds with changes; F1-main-10 holds; F1-branch-01 holds with changes; F1-branch-02 holds; F1-branch-03 holds with changes; F1-branch-04 holds with changes; F1-branch-05 holds with changes; F1-branch-06 holds with changes; side note 1 holds with changes; side note 2 holds with changes; side notes 3, 4 and 5 hold. That is 5 holds and 8 holds-with-changes, 13 in all.

## Things outside the batch's ids, by reading

`step_end_at_lead_ms` (`squeeze_rating.cpp:44-49`, `.h:180`) has no caller in src, tools or tests at a1f07c97 (`git grep step_end_at_lead_ms a1f07c97 -- .` finds only the definition and declaration). That is F1-branch-10's question (another batch); I note the grep because the finder said it had not run it.
