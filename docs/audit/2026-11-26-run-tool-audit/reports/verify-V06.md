# Verification V06 (task RTA-V06, agent ac4aafaff6e17fac0)

Batch V06: F2-branch-06, F2-wave2-01 to -06, F3-main-01, plus the side notes of F2-wave2 (5) and F3-main (5). Main is f70b623ac and the branch is a1f07c97, both read with `git show` and `git grep`. Every claim below is "by reading"; I ran nothing. Where a finder's line number is wrong I say so, and I give the right one.

One process note. My first status lines carried times I typed wrongly (10:00, 11:08 to 11:48); the machine clock read 11:03 at my start and 11:09 at the end. The lines are in my status file as written.

## F2-branch-06 (ref branch): the engine code the branch adds

Verdict: holds. It is a pointer, not a finding: the candidate claims no disagreement and says "not examined".

Homes found (branch a1f07c97, `git diff f70b623ac...a1f07c97 -- src` is four files, 75 lines):
- `src/core/timing.cpp:235` `MeasureCount::ticks_at` (declared `timing.h:232`).
- `src/core/squeeze_rating.cpp:33` `end_at_lead_ms` and `:44` `step_end_at_lead_ms` (declared `squeeze_rating.h:174` and `:180`).
- The branch's own comment in `timing.h:110`: both serve `end_at_lead_ms`, "where the press schedule's SP end lands when a press is moved off its note; no score reads it". `tools/replay_schedule.h:7`, `:78`, `:179` and `:207` name `end_at_lead_ms` as the engine's answer. So "serves the end's position (F1)" is true by reading.

Input where homes differ: none claimed, none tested. Splits: none. Quote check: none. Open: the finder never compared this with anything, and neither did I; the F1 batches hold the end-position question.

## F2-wave2-01: page 03's TM-50 "Hydra:" line says "no owner in src/"

Verdict: holds with changes. The only change is the quote of the header.

Homes found, all read:
- `docs/clone-hero/03-timing.md:369` at f70b623ac: "Hydra: no owner in `src/`; the press schedule's `far_press_refusal` ... follows this rule ... The player in tools/ch_probe/experiments/play_chart.py has no check of its own: it sends the presses the schedule wrote." `git show HEAD:docs/clone-hero/03-timing.md | grep -c pad_order` gives 0, so HEAD says the same.
- `src/core/pad_order.h` (main only; the file is empty on the branch, which was cut before it). Its header reads: "This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra". `pad_order.cpp` `same_pad` is `lane_bit(a) == lane_bit(b)`.
- `src/core/model.h:72-77`: `lane_bit` is "also the one answer to whether two notes share a pad (TM-50 ...)" and names `same_pad (core/pad_order.h)` as a reader.
- On the branch the player does have a check: `play_chart.py:605` `_floored`, `:617` `_after_floor`, field `judge_after_ms` (`:210`). Main has none of these. So the page line is true for main's player and false for the branch's.

Quote check: the finder wrote "This file is the one home of the rule in Hydra." The header says "the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra". It is a paraphrase, not word for word; the meaning is the same.

Other homes: `git grep -n "pad_order\|same_pad\|hit_before" f70b623ac -- src tools` finds no caller outside `pad_order.*` (only the `model.h:75` comment). `tests/test_pad_order.cpp` exists. So the engine owner exists and nothing in `tools/` calls it (F2-main-03 and F2-branch-01 still stand).

Split lines:
- S1: the page (no owner in `src/`) against `pad_order.h` and `model.h` (this file is the one home). Both are claims about where TM-50 lives in Hydra; both exist at the pin.

## F2-wave2-02: pad test, `lane_bit` against C++ `Pad` and Python `_KEY_FOR_PAD`

Verdict: holds for the reachable rows. The two rows "Red with the cymbal flag" and "Kick with the cymbal flag" get the verdict **out of scope**, by the user's words in `log.md` line 55 (the lefty flip setting). I give no judgement on them.

Homes found:
- `src/core/model.cpp:108-117` `lane_bit`: Kick 0x1, Red 0x2, Yellow 0x20 or 0x04, Blue 0x40 or 0x08, Green 0x80 or 0x10; falls through to `std::logic_error("lane_bit: a note with no lane")`. It reads the cymbal flag only for Yellow, Blue and Green, and never reads `is2x`.
- C++ `Pad = std::pair<NoteColor, bool>` at `replay_schedule.h:228` on main (the finder's `:227` is one off; branch `:262`). It is filled from `ReplayNote::color` and `::cymbal` at `replay_schedule.cpp:515` on main (branch `:674`). `src/core/replay.cpp:140-141` sets those from `ordering[k].colortype` and `.is_cymbal()`.
- Python `play_chart.py:137-146` on main (branch `:143`): eight keys, read at `:356` and `:379` on main (branch `:367`, `:391`). The comment says a 2x kick is the kick pad.
- `game_tools.py:205-211` `_LANE_WORDS` (the finder said :206-209): read only through `_gem_words` (`:213`), used at `:228`, `:376`, `:398-399`, so it only words the reply.

Writers of a cymbal flag, checked by reading (I read `cymbal_counts` too; the finder had not): `src/core/song.cpp:73` `cymbal_counts(pad, pro)` is `pro && allows_cymbals(pad)`, and `allows_cymbals` (`model.cpp:18`) is Yellow, Blue, Green only. Guarded writers are `src/parse/song.cpp:479`, `:988-989` (the finder cited 989 as a writer; the guard is at 988), `:1936`; the MIDI marker setters at `:1111-1113` and `:1278-1283` cover only Green, Blue, Yellow. `model.cpp:101` `set_lane_flag` throws for a lane that cannot carry a flag. The disco flip (`model.cpp:222-235`) makes the Red note a Yellow cymbal and the Yellow note a plain Red. `model.cpp:305` `apply_cymbal` has no guard of its own, but its only caller is `parse/song.cpp:1614`, reached only from `:1936`, which is guarded. `Chord::code()` (`model.cpp:123-125`) says a red cymbal, 2x pad or kick cymbal "never comes out of the parsers". `NoteCymbalType::Cymbal` is written nowhere else in `src` or `tools`.

Table, recomputed from the code:

| Note | `lane_bit` | C++ `Pad` | Python key |
|---|---|---|---|
| Kick, 2x kick | 0x01 | (Kick,false) | ("Kick",False) |
| Red | 0x02 | (Red,false) | ("Red",False) |
| Yellow/Blue/Green tom | 0x04/0x08/0x10 | (colour,false) | present |
| Yellow/Blue/Green cymbal | 0x20/0x40/0x80 | (colour,true) | present |
| Ghost or accent | same bit as plain | same pair | same key |
| Red or Kick with the cymbal flag | 0x02 / 0x01 | (Red,true) / (Kick,true), a different pad | KeyError |
| No lane | throws | n/a | n/a |

Every row holds except that the last-but-one is **out of scope** (user's words, `log.md` line 55, the lefty flip). The finder's "no chart path found" is also true for Hydra's own parse paths, as shown above; that is a separate fact from the lefty flip, which is a game setting.

Split lines:
- S-a: the two cymbal-flag rows on Red and Kick: `lane_bit` says same pad, `Pad` says a different pad. Verdict: out of scope.
- S-b: the engine throws on a note with no lane; the tool never asks. By reading this is true, but `NoteColor` has five values (`model.h:56`) and `lane_bit` covers all five, so the throw is only a guard for a bad enum value.

Open: none that a run settles.

## F2-wave2-03: own end exactly at the late gem's back edge

Verdict: holds with changes.

Homes found (main and branch behave the same):
- C++ comment, main `replay_schedule.cpp:252-254` (branch `:313-314`): "The late gem's band runs from its own end to its window's back edge, so it is empty once the end reaches that edge." `late_gem_band` (main `:138`, branch `:174-176`) is `Band{end_ms, last_judge_ms, true}`. The fallback is written at main `:957-963` (branch `:1124-1130`): `if_end_after_ms = read_at_own_ms(link, sqout_fallback_after_ms(...))` with the comment "once the own end reaches the window's back edge the late gem's band is empty, so it is paid inside and the row says retimed=inside."
- Python fallback test, main `play_chart.py:538`, branch `:572`: `read_end_ms > block["if_end_after_ms"]`, strict. `moved_band` main `:591-599`, branch `:667-676`: `own_now_ms >= p.window_to_ms` gives no band and `no_frame_in_band=True`.

Table: below the edge, a strict band and no fallback; at the edge (own end equal to the back edge), band None and `no_frame_in_band`, fallback not taken, so `retimed=late`; above the edge, band None and fallback taken, `retimed=inside`. This holds by reading. At equality the two Python tests disagree with each other (`>=` in `moved_band`, `>` in the fallback test) and with the C++ comment, which says "reaches" and takes equal as empty.

What is wrong or overstated:
- The finder says "the plan's words and the C++ comments say 'reaches' and 'no room'". Only the C++ comments say "reaches". The freak-fixes plan (`2026-11-08-player-freak-fixes.md:86`) says "leaves the late gem no room" and gives its old rule as "the late press is kept only when `read_end + 15 + 2 * FRAME_MS <= chord.ms + side`", which keeps the late press at equality. So the plan does not say equal means no room; it was a different formula.
- On the branch, with a floor (`judge_after_ms`) set, the equal-edge row is not "band None": `moved_band` returns `end_band(floor, back, True)` (branch `:683-684`). The table row holds only for a press with no floor.
- Whether `read_at_own_ms` and `own_end_now_ms` (branch `:458-468`) are exact inverses in floating point is not worked out. Open: needs a numeric run, not a build.

Quote check: "when the read end leaves a squeeze-out's late gem no room, the gem joins the last inside group and the row says `retimed=inside`" is word for word at `docs/superpowers/plans/2026-11-08-replay-press-schedule.md:33`, `docs/audit/2026-11-08-player-audit/exits.md:23`. It is the plan's text of question 3. The user's own act is the chosen label "Yes, start it" to "Start the Freak fixes plan with every recommended answer?" (card `docs/sessions/2026-11-08-6341c618.md:25`, matches). It covers the choice "join the last inside group", not the equality edge. I searched `docs/agents/rulings/` for it: no filed line (a different "Yes, start it" is filed in `clone-hero.md:74`, about five-lane charts).

Split lines:
- S1: C++ comment ("empty once the end reaches that edge") against Python fallback `>` at equality.
- S2: Python `moved_band` `>=` against Python fallback `>` at equality, same file.

## F2-wave2-04: floor at or past the window's back edge, three Python paths

Verdict: holds with changes. The code reading is right; what the finder left open (whether a read reaches the row) I traced.

Homes found (branch `play_chart.py`): `_floored` `:605-614` (None when `floor >= band["to_ms"]`); `_after_floor` `:617-627` (raises ValueError when `judge_after_ms >= window_to_ms`); `moved_band` `:667-690`, strict case `:676`, `:683-684` (`end_band(floor, back, True)` with no check that the floor is below the back edge); C++ `replay_schedule.cpp:1442` `band_empty(floored_band(p.band, *floor))` refuses the chord; `floored_band` `:449`, `band_empty` `:454`.

Table (re-derived): floor below the back edge: `_floored` cuts the band, `_after_floor` plays after the floor, `moved_band` gives a non-empty strict band. Floor equal to the back edge: `_floored` None, `_after_floor` raises, `moved_band` gives an empty strict band with no error. Floor above: `_floored` None, `_after_floor` raises, `moved_band` gives an inverted band. All three rows hold. One small overstatement: `_floored` returns None when the floor reaches the band's own end, which can be earlier than the back edge, so the "below the back edge" row can also go to `_after_floor`.

What I traced: `judge_after_ms` is set only at `replay_schedule.cpp:1459`, only on presses that are `banded` with a `link`, and only after `:1442` has checked that every such press's band is still non-empty after the floor (strict start, so floor must be below `band.to_ms`). A late gem's planned band ends at its window's back edge (`late_gem_band`), and every other band is cut at the back edge by `end_band`'s `min`. So in a file the schedule writes, the floor is always below the planned band's end, which is at or below the back edge. By reading, the "equal" and "above" rows cannot come from a schedule-written file; they can come only from a hand-edited one. That matches the `_after_floor` docstring ("which the schedule never writes"). Open: no run needed; nothing contradicts it.

Split lines:
- S1: on the equal and above rows, `_after_floor` raises, `_floored` returns None, `moved_band` returns an empty or inverted band. Real in the code, not reachable from a written schedule by reading.
- S2: for a floor below the planned band's end but at or past a read-moved band's end, the C++ refuses the chord at schedule time only for the planned band, while Python plays it after the floor with `no_frame_in_band` (this is F2-branch-01 S1; confirmed here by `:1442` against `:617-627`).

## F2-wave2-05: `judged_inside` against `after_sp_end` and its neighbours

Verdict: holds, with one addition (listed as split S3).

Homes found (branch): `replay_schedule.cpp:504` `judge_ms > span.start_ms && judge_ms <= span.end_ms`; header `replay_schedule.h:365-368` ("SP-29: a hit in a frame whose clock equals the end is paid inside"); span built `:1241-1249` from `acts[a]->deact_tick()` plus `final_shift[a]`. Engine `core/backend_value.h:26-34` (`paid_by_sp_walk` is `offset_ms <= 0.0`; `after_sp_end` is `chord_tick > end_tick`; "A chord exactly on the end is not [after it]"). `pb_text.cpp:83` `fill.chord_tick > a.tick && !core::after_sp_end(...)`, with its own comment "The end is the engine's, Activation::window_end_tick". `preview_view.h:405-410` `sp_running_in` is `struck_at(now, start) && now < end`. `model.cpp:727` `window_end_tick`, `model.h:705-711`; `deact_tick()` comment `model.h:694-698`.

Table recomputed: equal to the end: `judged_inside` inside, `paid_by_sp_walk(0)` true, `after_sp_end` false, `sp_running_in` not running. After the end: all outside. Equal to the start: `judged_inside` outside (strict), `sp_running_in` running (inclusive), `pb_text` strict. All rows hold. Each side's comment names a different question for `sp_running_in` ("is Star Power running at `now`") against the other three ("is this chord or press paid"), so I do not list the start row as a split.

Check from the brief: this candidate is about the one-end ruling, not the 3 ms leeway; the leeway (`counted_without_squeeze`, `backend_value.h`) answers whether a backend row is counted and plays no part in `judged_inside`. Correct.

Split lines:
- S1: the tool's span end is `deact_tick()` plus `final_shift` (`:1243`, `:1249`) while the engine says the end as played is `window_end_tick()` (`model.h:705`). They differ when the squeezed-out chord is at or before `deact_tick()` (`model.cpp:727-731`).
- S2 (the finder wrote this up as a note; it is a split): no engine function asks "is this judge time in ms paid inside this activation". `judged_inside` is the only ms-level copy.
- S3 (added by me): inside `replay_schedule.cpp` itself, at `:636-652` on the branch, two sets are filled from the two engine functions: `final_ends` from `deact_tick()` and `sp_ends` from `window_end_tick()`, with the comment "Two sets, each read from its own owner and neither from the other. final_ends holds each window's deactivation node, the node the press timing below measures from (on_end). sp_ends holds where each window's Star Power is over as played." `judged_inside` and `changes_side` (the "does this move change what Star Power pays" question) use the `final_ends` side. The same file answers "where Star Power ends" from both.

Open: what a chord between a squeezed-out chord and `deact_tick()` does in `pay_changes` (not traced by the finder or by me; F3 holds `pay_changes`).

## F2-wave2-06: earlier row ids and approvals

Verdict: holds.

Every row and quote checked against f70b623ac:
- Ledger L46 title "The per-note hit-window formula has three homes (Python, C++, a Python probe copy), plus Hydra's fixed 85 ms" (`ledger.md:492`). Its line 499 says of the quote: "Covers the screens, not the two copies of the formula." Word for word. `exits.md:21` gives the quote "hydra does not currently account for the dynamic hit window, although that is a good idea for a new feature", and the replay plan line 31 holds it.
- Ledger L56 title "The far-press refusal for every pad rests on TM-50, which proves only the kick pair" (`:598`); split line `:604` as quoted. D322 Q16 at `fix-decisions.md:1858` says the user chose "Follow TM-50 (Recommended)".
- L12: `exits.md:23` quotes "the gem joins the last inside group and the row says `retimed=inside`" under "Yes, start it".
- L47: `exits.md:96` says `_TOP_PAD_ORDER` and `activation_note` "are two copies that give the same answer". `play_chart.py:131` and `model.cpp:307-316` are as cited.
- D322 Q17 quote ("why is the real window different from what we planned? what is the flaw in our planning? how do we fix it?") is word for word at `fix-decisions.md:1859`; "the late edge stays closed by freak-fixes question 3" is at `exits.md:82`.
- Player-limits plan design point 5 text ("Hydra has assumed an order that no press pattern gives, and the loader refuses naming the chord as a Hydra question for the user, not a player bug") is word for word at `2026-11-07-player-limits.md:68`. Question 5 is at `:102`, recommended (a). Card `2026-11-08-d0a3868c.md:33`: chose "Yes, all recommended" to "Approve the plan with every recommended answer?" matches. `replay_schedule.cpp:288-289` says "the user's answer to its question 5".
- SC-38 (`06-scoring.md:113`): "Whether the order is a fixed lane order ... was n[ot read]" is on the page (line truncated in my read; the heading and "Proven in a live run" label are there).

The finder's own caveat is right: "Yes, start it" and "Yes, all recommended" are button labels in cards, and no filed ruling for them exists under `docs/agents/rulings/` (searched for "Follow TM-50", "dynamic hit window" and "Yes, start it").

Splits: none new. Open: none.

## F3-main-01: activation numbers, from 0 in the file and from 1 on the screen

Verdict: holds with changes.

Homes found at main (line numbers re-read):
- Screen, from 1: `preview_view.cpp:803` (`i + 1`), `pb_text.cpp:84` (`i + 1`), `paths_tab.cpp:309` (`a.number`; `src/app/path_view.h:165` says "1-based").
- Schedule file, from 0: `replay_schedule.cpp:485-488` (`one["index"] = a` over the loop), `:477` ("place in path order"), `:537`, `:754` (`{"activation", a}`), squeeze `{"index", k}` at `:422`.
- Player, from 0: `play_chart.py:382` (`Activation(act["index"], ...)`), `:323` and `:325` ("activation {act['index']}").
- `sp_tools.py:543` and `:551` print `act.index` (from 0); `:568` prints `act.number` (from 1); `sp_compare.py:265` "1-based", `:301` `len(found) + 1`, `:616` `k + 1`.
- `replay.cpp:881` `--index`, `:132` help text, `:479` the chord's `index`.

Table recomputed: all rows hold.

What is wrong or overstated:
- Line cites for the refusal text: `replay_schedule.cpp:409` is right (`who + "'s " + type_name + " " + k`), but `:753` is a `steady_spans` call and `:835` is a function signature. The real lines that print "the activation at <tick>'s squeeze <k>" are `:594` and `:681`.
- Split A is wrongly paired. The finder says `sp_tools.py:543/551` and `:568` are "two sections of one tool's reply (`:289-292` and `:332`)". `ready_lines` (the 0-based lines) is called only at `:369`, inside `ch_sp_compare`; `_activation_line` (1-based) is called at `:292` in `ch_sp_watch_status` and `:387` in `ch_sp_between`, which are other tools. `:332` is inside `ch_sp_compare`'s docstring. The true same-reply mix is in `ch_sp_compare`: its reply is `report.text()` (which prints the game's activations as "activation n", from 1, `sp_compare.py:516-563`) followed by `ready_lines` ("ready for activation {act.index}", from 0, per the schedule). That is a stronger split than the one the finder wrote, with the caveat that the game's number counts the order the game made them and the schedule's counts path order, so the same number need not name the same activation.
- "Edge: game made more activations than the path" holds (`sp_compare.py:610` `range(max(...))`).

Rulings: I searched `docs/agents/rulings/` for any line on how activations are numbered and found none (only a ".001 scale" line matched my search words). The memory file "Activation numbers: screen, not file" is a session note, not the user's ruling. The finder's claim "no filed ruling found" holds.

Split lines:
- A (as the finder wrote it, with the pairing corrected): `ch_sp_compare`'s reply holds 1-based game activation numbers and 0-based schedule numbers.
- B: schedule file and player messages (from 0) against the screen (from 1).
- C: `sp_compare.py:616` "path activation {k+1}" against `play_chart.py:325` "activation {index}": the same path activation, 1 against 0.
- D (a third meaning on one command line): `--index N` picks a path, from 0 (`replay.cpp:132`), in the same command as activation numbers.

Open: none that a run settles. Whether any commit message or card records the user approving 0-based file numbers: the finder read `git log -S` hits for two lines and no messages; I did not either.

## Side notes: F2-wave2

1. `game_tools.py:206-209`, a fourth pad table: holds. It is at `:205-211` on main and is read only through `_gem_words` (`:213`) for reply words (`:228`, `:376`, `:398-399`). It decides no press.
2. `game_tools.py:327-349` `scored_between_lines`, points go to "the latest declined chord before it not yet credited": holds. `pending.pop()` takes the last pending; the docstring says "the latest declined chord". It is a rule about who earned points, held in a function that builds reply text.
3. `game_tools.py:398` `order_lines` prints "then ... the frame after": holds (main `:398`). The frame step belongs to the picker: `press_schedule.ts:28-42` and `:70` ("down the frame after; null for a head").
4. Sign conventions, `anchor_aim_ms` below 0 is "early" (`:278-281`) and a probe's lead "positive early, negative late" (`:1452-1453`): holds. They are different fields with opposite signs.
5. Branch `play_chart.py:622-627`, `_after_floor` docstring "which the schedule never writes": holds. By my trace in F2-wave2-04, `replay_schedule.cpp:1442` is what makes it true for a schedule-written file.

## Side notes: F3-main

1. `compare_scorestats.py:73-74` `notes_accent_ghost` is a tool-side sum of three engine fields: holds in substance, wrong lines. The sum is at `:76` on main. I did not check whether the engine has a function for that total (the finder did not either): open, no run needed.
2. `compare_scorestats.py:80` `activations=len(score["activations"])`: holds (`:80`).
3. `sp_compare.py:152-175` `header_int` and `sp_multiplier()` read `kStarPowerMultiplier` out of `src/core/timing.h` by regex and stop with a ValueError if the line is reworded: holds. `header_int` is at `:152-163`; it requires exactly one `inline constexpr int` match.
4. `play_chart.py:237,381` `ends_sp` read and used nowhere: holds for `tools/` and `src/`. Checked with `git grep ends_sp f70b623ac -- '*.py' '*.ts' '*.cpp' '*.h'`: the field is declared (`:237`) and filled (`:381`), no code reads it. The C++ test `tests/test_replay_schedule.cpp:342` reads the schedule's `ends_sp` column. Card `2026-11-20-24688ced.md:22` records the user's typed words "why is this a question" on an ends_sp question, and says a filed ruling settles it; I did not open that ruling. "Possibly dead on main" is true for the player; the schedule file's column is tested.
5. The scratchpad file `rs.cpp` overwritten by another agent: not a code claim; I cannot check it from the code. It is a process note about two agents writing the same scratch file name. I used my own folder `.../scratchpad/V06`.

## Count

Verdicts: 8 candidate ids (F2-branch-06 holds; F2-wave2-01 holds with changes; -02 holds, with the two cymbal-flag rows out of scope; -03 holds with changes; -04 holds with changes; -05 holds; -06 holds; F3-main-01 holds with changes) plus 5 F2-wave2 side notes plus 5 F3-main side notes = 18 verdicts for 8 ids and 10 side notes.
