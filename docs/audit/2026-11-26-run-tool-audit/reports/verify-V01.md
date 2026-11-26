# Verify V01 (F1-main-01 to -08, and the four side notes of F1-main)

Task RTA-V01, agent a4736d9288a421094, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. Ref `main` pinned at f70b623ac throughout, read with `git show` and `git grep`. Nothing was run. Every claim below is "by reading" unless it says otherwise. Line numbers are at f70b623ac. `rs` is tools/replay_schedule.cpp, `pc` is tools/ch_probe/experiments/play_chart.py.

One thing for the main session first: the finder's report is at the pin only in its code claims. Its line numbers for rs and pc all matched what I read. Its N1 and N2 notes also hold (see the end).

## F1-main-01 (the end's shift by the anchor's lead). Verdict: holds with changes.

Homes found: rs:104 `anchor_end_shift_ms` (comment lines 100-103, "The one place the end's shift is worked out; the splits, the reads and the final-end chord's band all call it"). Engine: src/core/note_window.cpp:67 `scaled_anchor_ms(anchor_side_ms, ratio) = anchor_side_ms * ratio`, used at :130 as `frontend_effective_ms` and inside `squeeze_safe_ms` (:69-70). Both found.

The questions they answer, from their own comments. Engine: how much of the squeeze's budget the anchor's whole window gives (`frontend_effective_ms`, the anchor's full side times the ratio). Tool: how far the end moves for the one lead the tool chose. These are the same transfer (ms the end moves per ms the anchor moves) asked at two inputs: the engine at the anchor's whole side, the tool at the chosen lead. At lead equal to the anchor's side the two numbers are equal. No row where they give different answers.

Table rows recomputed: lead 0 gives shift 0 (rs:105, either sign). Early anchor gives -r*lead, late gives +r*lead. Ratio exactly 1 gives |shift| = lead. All hold. The engine function has no sign, as the finder says.

What is overstated: the comment at rs:103 says this is "the one place the end's shift is worked out". It is not. `lead * r` is worked out again at rs:207 (`std::tuple{at_end, lead * r, end_name}`, the steady-span check on the end) and at rs:224 (`lead * moving_side(...)`, the read end's span check), and the lead's algebra at rs:121 builds the same `r * L`. Those two are magnitudes for the refusals, not signed shifts, and they give the same number as `anchor_end_shift_ms` gives in size. No differing answer shown. The candidate as written does not name them.

Also true and not in the candidate: the split uses the squeeze's stored ratio (`g.ratio = priced->stored`, rs:635) while the reads use the ratio recomputed from timing (`step_transfer_scale`, rs:738, :641). Both are engine owners (`stored_scale` and `step_transfer_scale` in squeeze_rating.cpp:71 and :25). The header says a record's stored and recomputed ratios agree (squeeze_rating.h:15-17). No chart shown where they differ. Not a split I can prove.

Splits: none shown. Open: whether stored and recomputed ratios ever differ on a real chart needs a run (open: needs `hydra_replay schedule` on a chart with a tempo change).

Quote checks: none quoted from the user.

## F1-main-02 (moving_side and moving_ratio). Verdict: holds.

Homes found: rs:91 `moving_side` returns `transfer_side(scale, anchor_press)`; rs:93 `moving_ratio(g)` returns `moving_side(g.anchor_press, g.ratio)`. Engine: note_window.cpp:89 `transfer_side`. Pure forwarding, confirmed. Same product at every call: rs:120, :142, :201, :224, :750, :767.

One value for many, rechecked: `anchor_lead_ms` refuses an anchor that is both early and late (rs:169-174), so one press per anchor chord. rs:224 uses `need->anchor_press` with each squeeze's own read ratio (`g.read_end->ratio`). That matches the finder's text. rs:750 and :767 use `way_of[x]` with the step's own scale. Fine.

Splits: none. Quote checks: none.

## F1-main-03 (the equal-room split). Verdict: holds with changes.

Homes found: rs:118-122 `equal_room_lead_ms`; rs:124 `press_room_ms`; rs:141-158 `split_at_lead`; engine note_window.cpp:69 `squeeze_safe_ms`; model.h:304 `squeeze_difficulty`; model.h:439 `SPSqueeze::difficulty`. rs:669-670 and :691 call the engine's safe sum for `safe_ms` and `feasible`. All found.

Algebra recomputed. With L = (a - s + g)/(1 + r): anchor room a - L = (r a + s - g)/(1 + r), which is the engine safe sum (r a + s - needed) divided by 1 + r when needed = g. That holds. For the squeeze press the tool's room is `side_s - |aim_end - squeeze_ms|` (rs:156 and :124), with an absolute value. The finder's line "the tool's rooms are non-negative exactly when the engine's safe sum is" is true of the anchor room always. It is true of the squeeze room only while `gap - r*L >= 0`, because only then does the absolute value equal the signed figure the comment at rs:109-117 solves with. The condition `gap - r*L >= 0` is the same as `gap >= r*(a - s)`.

Input where the homes differ (a split the finder did not list): a squeeze-out with anchor side a = 100 ms, squeeze side s = 50 ms, r = 1, gap = 0 (end on the squeeze chord). L = (100 - 50 + 0)/2 = 25. The end moves 25 ms early, so `aim_end - squeeze_ms = -25`, and the tool's squeeze room is 50 - 25 = 25, anchor room 100 - 25 = 75. The comment's promise "both presses keep the same room" is the signed formula: safe sum r*a + s - gap = 150, divided by 1 + r, gives 75 for each press. The code gives 75 for the anchor and 25 for the squeeze press. So the code and the comment's algebra disagree whenever `gap < r*(a - s)`. Whether the user's "split equally" ruling covers that case is for the main session; I only report that the code's squeeze room is not equal to the anchor room there. Both numbers are worked out by reading only; no chart shown where a real squeeze has gap < r*(a - s). Open: needs a chart with a squeeze whose end is close to its chord and whose anchor window is wider than its own.

Split line 1 (finder's, confirmed as stated): two derivations of the need. The tool's `gap` is `end_ms - squeeze_ms` or `squeeze_ms - end_ms` (rs:120); the engine's need is `SPSqueeze::difficulty()` from the stored `offset_ms`, which model.h:145 defines as `note_ms - sp_end_ms`, and model.h:304 negates for a SqOut. So SqIn: offset = chord - end = tool's gap for a late anchor. SqOut: -offset = end - chord = tool's gap for an early anchor. The signs agree on paper. The same JSON line that carries the tool's `end_ms` also carries the engine's `offset_ms` (rs:424, :428), and `equal_room_lead_ms` reads neither the offset nor the engine's difficulty. No row shown where they differ.

Split line 2 (not in the candidate): the engine's sides come from `chord_sides_ms(out.ms)` over `song.sequence` (note_window.cpp:61); the tool's `sides` come from `chord_sides_ms(chord_ms)` over the replay's chord times (rs:499). One function, two input lists. Differs only if the replay's chord list is not the song's, which rs:605-612 already refuses by index. No row shown.

Quote check. rs:109-110 quotes the user: `the user's "it can be split equally"`. The words are in the decision log, `docs/audit/2026-10-03-fix-decisions.md` line 1845 (item 1 of D320, Q9): "hydra already knows what timing you need and it can be split equally". Word for word. The session card `docs/sessions/2026-11-08-31e4f22f.md` line 31 quotes the same words with the time 19:28 UTC. A card quote and a decision-log line are not a filed ruling: I found nothing under `docs/agents/rulings/` containing the words (git grep for "split equally" and "can be split" there found none). What it covers: Hydra's rated need is split equally between the two presses, and "-45/+45" is not an option. It says nothing about the case where the end passes the chord.

One-end ruling check: the code reads no 3 ms leeway (`git grep leeway` in rs and pc finds none). Not a Star Power end question.

## F1-main-04 (anchor_lead_ms refusals). Verdict: holds with changes.

Homes found: rs:162-235. Rules, each read at the lines the finder gives: early and late on one anchor refused (:169-174); lead below 0 refused (:192-198, comment :186-191 matches the finder's quote); lead or lead*r beyond a steady span refused with strict `moved > *span` (:206-215); read end's span refused (:220-233). Engine owner of the spans: squeeze_rating.cpp:148 `steady_spans`. Edge rows hold: lead exactly 0 returns 0 (the `lead < 0.0` test does not fire); `moved == span` passes; a null span passes.

One value for many, rechecked and extended. The finder says the largest lead wins (:177-183) and the others are split at it (:662). Confirmed. What the finder missed: the two steady-span checks at :201-215 use only `need`, the winner's own `steady` and `ratio`. With several squeezes on one anchor, each other squeeze's end span (`g.steady.before_end_ms` or `after_end_ms`) and its own ratio are not checked at the chosen lead. The loop at :220-233 checks the read end of every squeeze, not its own end. The anchor-side span is the same for all of them (same anchor tick), so that one is fine. So the other squeezes' own ends can move by `lead * r_g` past a tempo change with no refusal. Whether the engine gives each squeeze its own ratio: yes, `stored_scale` returns the SqIn's own `transfer` or the activation's `transfer_post` (squeeze_rating.cpp:71-76). No chart shown where it matters.

"No ruling found for refusing instead of recomputing": confirmed. I searched `docs/audit/2026-10-03-fix-decisions.md` whole for "steady", "tempo change" and "read end": only D17 (line 45, a hover hint) and line 1466 (a spec line) match, neither about this. Not a ruling but a record: `docs/superpowers/plans/2026-11-08-replay-press-schedule.md` line 73 says the split "refuses a lead that crosses a steady span, as today", and line 199 lists a test of it. So the refusal was carried over from the Python on that plan, which the user did not rule on as far as I can find.

Splits: none between two homes for one question. Open: nothing a run is needed for.

Quote checks: none quoted from the user.

## F1-main-05 (read-to-own conversion). Verdict: holds with changes.

Homes found: rs:237-239 `end_conversion` (own/read per side); rs:243-246 `read_at_own_ms`; pc:428-436 `own_end_now_ms`. The comments quote correctly: rs:241-242 "The player's sum (retime_from_end in tools/ch_probe/experiments/play_chart.py), solved for the read"; pc:432-433 "Every number in the sum is the file's; the schedule ... worked out the conversion". Both found.

Table rows recomputed. Python: side = late if read >= read_stored; own = own_stored + conv[side] * (read - read_stored). C++: side = late if own >= own_stored; read = read_stored + (own - own_stored) / conv[side]. They are inverses of each other while both conversion factors are positive. Read equal to read_stored gives own_stored, and own equal to own_stored gives read_stored. Both land on the same point, and the side chosen at the tie does not matter because the shift is zero. A move across the stored point is piecewise with the early and late factors, in both. All hold.

The finder's last paragraph, its "question the code does not answer", needs a correction. It says the read end's anchor might not be chord x. From the code: the read chords `x` come only from three places (rs:719-722): the activation's chord, `final_anchor` (`deact_anchor_tick`) and each timed squeeze's anchor chord. By model.cpp:799-817 (`end_anchor_tick` is the latest Clamped step at or before a step, else the activation tick; model.h:549 `is_clamp_kind` is Clamped only) each of those ticks is a Clamped step's tick or the activation tick. `step_on` (rs:568) then finds the step on that tick, and a Clamped step's own anchor is its own tick; step 0's anchor is the activation tick. So by construction the step's scale is anchored at x. The only way it is not is two steps sharing one tick, which I found nothing in the engine that rules out or produces (model.cpp:722-826 does not say). So "nothing checks it" is true; "if the step is a Collected one" cannot arise from those three sources unless two steps share a tick. Not shown on a chart; open: needs a chart (or a search over the path files) with two SP-end steps on one tick.

Split (same question, two homes): the one sum is written twice, as the finder says. They answer the same question (own end for a given read end, and its inverse). They agree at every row above.

One-end ruling check: no leeway read. Not a Star Power end question.

## F1-main-06 (step_on and end_anchor_tick). Verdict: holds with changes.

Homes found: rs:568-573 `step_on` (comment quoted word for word at :566-567); model.cpp:797-801 `end_anchor_tick` (comment at :797-798 quoted word for word); model.cpp:733-749 `meter_bars_at` (comment "the one in force is the last one reached" at :736). All three found.

What is wrong in the candidate: it counts three step pickings as one question. By their own comments they answer different questions. `step_on` asks which end is in force after the chord on this tick (equal tick, last one). `end_anchor_tick` asks which note moves a given step's end (latest clamp at or before that step; a step is a given, not a tick). Those are not the same question, so "two steps on one tick: tool takes the last; `end_anchor_tick(s)` takes the clamp at or before s" is not a disagreement.

The one pair that does answer one question: `step_on` and `meter_bars_at(tick, just_before=false)` both answer "which end is in force at this tick". On a tick with a step, both take the last step on or before the tick: `meter_bars_at` breaks at `at > tick`, so it takes the last step with tick <= the query, which is the last step on the tick when one exists. Same answer. On a tick with no step: `step_on` gives none and rs:733-735 refuses; `meter_bars_at` takes the earlier step. That is the one input where they differ, and it is a refusal against an answer. The three read chords at rs:719-722 are always anchor ticks that hold a step (see F1-main-05), so the refusal is a guard, not a reachable difference. No chart shown.

Splits: one line only, and only as above: tick with no step, tool refuses, `meter_bars_at` answers with the earlier step.

One-end ruling check: no leeway. Not a Star Power end question; it is about which end is in force, and both ask the same stored steps.

## F1-main-07 (band copies in Python). Verdict: holds with changes.

Homes found: rs:126-139 `band_middle_ms`, `window_band`, `end_band`, `late_gem_band`; pc:395-403 `end_band`, `band_middle_ms`; pc:576-607 `_ending_at`, `moved_band`. All found, line numbers match.

Rules recomputed. Upper edge `min(end, last judge)` in both (rs:134, pc:586). Late gem band lower edge is the end, strict, upper edge the window's back edge (rs:138; pc:605). Middle is (from+to)/2 in both. Python adds the two empty cases: end before the front edge (pc:583-585) and a strict band whose lower edge is at or past the back edge (pc:599-604). In C++, grep of the whole of rs finds no "no_frame", no empty-band marker, and no test of `from > to`; `band_json(p.band)` (rs:1067) writes the band as built. So the finder's "marks nothing there" holds for the whole file, not just the lines it read.

Edge rows: end equal to front edge: both give [f,f], non-empty (pc:583 uses `<`). End equal to back edge with a strict lower edge: Python gives no band (pc:599 `>=`); C++ gives [back, back] strict, which holds no judge time, with no marker. End past back edge, non-strict: both clamp to the back edge. End before front edge: C++ builds a band with from > to; Python gives no band and says `no_frame_in_band`.

What is overstated: the two do different jobs. The C++ ones plan a band at schedule time; the Python ones move that band at play time when the read end differs. The finder calls them copies of one rule; the rules for the band's two edges are the same, but the empty-band rule exists only in Python. Splits (own lines): (a) end before the front edge: C++ writes an inverted band, Python gives no band; (b) strict band with end at or past the back edge: C++ writes a one-point strict band, Python gives no band. Whether the C++ planned end can ever reach either case at plan time is not shown on a chart. Open: needs a chart where `aim_end_ms` is before a squeeze-in's front edge or at a squeeze-out's back edge.

Quote checks: pc:402 "design (c) of the squeeze timing plan" is cited, not the user's words. None quoted from the user.

## F1-main-08 (fallback thresholds). Verdict: holds.

Homes found: rs:963 `if_end_after_ms = read_at_own_ms(*link, sqout_fallback_after_ms(c.ms, side))`, comment rs:957-961 "once the own end reaches the window's back edge the late gem's band is empty"; rs:983 `if_end_before_ms` (comment :978-980 "once the own end is before the window's front edge the band is empty"); rs:254 and :258 the two thresholds (comment :252-253 "empty once the end reaches that edge"). Python pc:538 `read_end_ms > block["if_end_after_ms"]`, pc:546 `read_end_ms < block["if_end_before_ms"]`; docstring pc:487-488 "A read end equal to a threshold keeps the press." All found.

Row recomputed. Squeeze-out late gem, read end exactly at `if_end_after_ms` (own end exactly at the window's back edge). Band question: `moved_band` (pc:598-604) tests `own_now_ms >= p.window_to_ms`, which is true, so the press gets no band, is aimed at the back edge and says `no_frame_in_band`. Fallback question: pc:538 tests `>`, which is false, so the join or end-band action does not fire; pc:544-545 then takes `replace(p, retimed=RETIMED_LATE)` on the moved press, which keeps the no-band, `no_frame_in_band` result. So at exact equality the band is called empty by one test and the fallback is not taken by the other. This is the finder's split and it holds. Same question? The C++ comment says the band is empty "once the own end reaches" the edge, and `moved_band` empties at `>=`, so both call the band empty at equality; the fallback's `>` is the odd one. The docstring says the keep at equality is intended; that is a claim, not a ruling. D319 Q8 (decision log line 1848) is about how late a press may be judged in frames, not about this edge, as the finder says.

Squeeze-in at the front edge: band is [f,f], non-empty, and `<` does not fire. Consistent, as the finder says. Floating point: the equality in the split needs `own_end_now_ms(read = threshold)` to give the back edge exactly, and the C++ threshold comes from `read_at_own_ms` (the inverse). A round trip of two floating-point multiplies can miss by one ulp, so the exact-equality row may in practice fall either side. Open: needs a run (a real chart whose read lands on a threshold) to show whether it is reachable.

Quote checks: no user quote. The finder's "TM-27" is the schedule's own label at rs:248 ("a judge time equal to either edge is inside"); the docs page I did not need to read for this.

One-end ruling check: no leeway read. These are window edges, not Star Power ends.

## Side notes of F1-main

Side note 1 (play_chart.py `end_band` and replay_schedule.cpp `end_band` share a name and do different jobs). Holds. pc:395 builds a dict from (from, to, strict); rs:132 builds a Band from (chord, side, end).

Side note 2 (squeeze_rating.h header understates the tool's reads). Holds with changes. The header (lines 16-23) says the tool reads `stored_scale` and `squeeze_multiplier`. The tool also calls `step_transfer_scale` (rs:641, :738, :766, :782), which the header does not name for the tool. It does say "the replay dump reads steady_spans", so `steady_spans` is covered. `squeeze_window_ends` is in note_window.cpp and `end_anchor_tick` and `squeeze_end_step` are in model.cpp, so they are not names that header would carry. So the understating is one function (`step_transfer_scale`), not five.

Side note 3 (press_schedule.ts holds no SP end rule; carries `end_read_after` and the retime at 74, 126, 511, 807, 907). Holds. Lines 74, 126, 511, 807 and 907 all hold those names; a grep of the file for sp_end, deact, star power, read_end, aim_end, own_end and conversion finds only line 74's comment. The "band edge rules belong to F2" part is a pointer, not a claim, and I did not check it.

Side note 4 (kit_tools.py, bot_run.py, sp_tools.py hold no end rule; game_tools.py:272-310 prints planned against game end; kit_tools.py:693, :851 passes `end_read_after`). Holds with changes. The files are under `tools/ch_mcp/`, not `tools/ch_probe/`. game_tools.py:272-310 (`activation_end_lines`, `planned_end_ms` lines 282, 297) and kit_tools.py:693 and :851 are as stated; bot_run.py has no match for any end name. sp_tools.py prints the game's end (lines 102-103, 570), which is display of an engine or game value, no end rule.

## Extra checks, not counted in the total

N1 (05-star-power.md:365 cites `kFrameMs` and `kJudgeEarlyMs` in replay_schedule.cpp lines 37 and 42): holds. `git grep` for both names in src and tools at f70b623ac finds none, and rs:18-24 says the schedule keeps no millisecond value of its own.

N2 (05-star-power.md:295 cites `SongTiming::sp_end_ms` in timing.cpp line 340 and `activation_initial_end_times` in graph.h line 167): holds. timing.cpp:336-344 holds `ms_per_measure_at` and `measures_at_tick_f`, with no `sp_end_ms` anywhere in src/core; `activation_initial_end_times` is at src/search/graph.h:179.

## Count

Candidates: F1-main-01 holds with changes; -02 holds; -03 holds with changes; -04 holds with changes; -05 holds with changes; -06 holds with changes; -07 holds with changes; -08 holds. That is 8 verdicts for 8 candidate ids.
Side notes: 4 verdicts for the 4 side notes (1 holds, 2 holds with changes, 3 holds, 4 holds with changes).
Total 12 verdicts for 8 ids plus 4 side notes. N1 and N2 are two extra lines, outside the count.
