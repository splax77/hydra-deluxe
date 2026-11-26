# F2-wave2: when a press may be judged (task RTA-F2-wave2, agent aa8d07f7820c84cc3)

Refs: main f70b623ac and branch a1f07c97. Every claim is "by reading"; I ran nothing. I read main with `git show f70b623ac:<path>` and the branch with `git show a1f07c97:<path>`. I read the first-wave reports `F2-main.md` and `F2-branch.md` first. Below, a candidate is new, or it names the first-wave id it changes.

Items read (the F2 list in `second-wave.md`):
- `tools/ch_mcp/bot_run.py` and `game_tools.py` (main), searched for every window, band, refusal, judge, edge and early/late decision.
- `lane_bit` (`src/core/model.cpp:108-117`), `ChordNote` and `NoteColor` (`model.h`), the parse paths that set a cymbal, C++ `Pad`, Python `_KEY_FOR_PAD`.
- `docs/clone-hero/03-timing.md` TM-50 at f70b623ac and at HEAD.
- Branch `play_chart.py` lines 535-770 (`retime_from_end`, `_floored`, `_after_floor`, `_plain_at`, `_ending_at`, `moved_band`, `press_messages`), branch `replay_schedule.cpp` lines 160-190, 305-320, 420-520, 1100-1160, 1240-1262, `replay_schedule.h` 355-372, `core/backend_value.h`, `Activation::deact_tick` and `window_end_tick`, the Preview's `sp_running_in`.
- The replay-press-schedule plan line 33, the player-limits plan (design point 5, question 5, design point 8), the 2026-11-08 player audit's `ledger.md` (L12, L46, L47, L56) and `exits.md` (L12, L46, L47 lines), D322 in the decision log, and the session cards `2026-11-08-6341c618.md` and `2026-11-08-d0a3868c.md`.

## What the user's words say (so a reader can tell what each candidate touches)

Q3 of the freak-fixes plan, quoted in the replay plan line 33 under the user's "Yes, start it": "when the read end leaves a squeeze-out's late gem no room, the gem joins the last inside group and the row says `retimed=inside`." The card `2026-11-08-6341c618.md` line 25 shows that "Yes, start it" is a chosen button label to "Start the Freak fixes plan with every recommended answer?". It is not typed words, and I found no filed ruling for it under `docs/agents/rulings/`.

Player-limits plan question 5 (the split rules, including the refusal when a late gem pays less than an inside gem) is recommended (a). The card `2026-11-08-d0a3868c.md` line 33 shows the user chose "Yes, all recommended" to "Approve the plan with every recommended answer?". That is also a label, not a filed ruling. `replay_schedule.cpp:288` cites "the user's answer to its question 5"; I found no other answer (searched the decision log, `exits.md`, the card index and both cards).

D322 Q16 (decision log line 1858): the user chose "Follow TM-50 (Recommended)". It covers how much a far press refuses. It does not cover moving a press early or flooring a band.

D322 Q17: the user asked "why is the real window different from what we planned? what is the flaw in our planning? how do we fix it?" The answer given was a frame constant, and `exits.md` says the late edge "stays closed by freak-fixes question 3".

## Candidates

### F2-wave2-01 (K6, main; changes F2-main-03)

Page 03's TM-50 "Hydra:" line still says there is no owner in `src/`, and `src/core/pad_order.h` exists.

Homes:
- `docs/clone-hero/03-timing.md` line 369, at f70b623ac and at HEAD: "Hydra: no owner in `src/`; the press schedule's `far_press_refusal` in tools/replay_schedule.cpp follows this rule... The player in tools/ch_probe/experiments/play_chart.py has no check of its own: it sends the presses the schedule wrote."
- `src/core/pad_order.h` header: "This file is the one home of the rule in Hydra." Its `same_pad` comment: "The game's lane bit is its pad, so lane_bit (core/model.h) answers this; nothing here adds a pad test."
- `src/core/model.h:75-77` names `same_pad (core/pad_order.h)` as a reader of `lane_bit`.

`git show HEAD:docs/clone-hero/03-timing.md | grep -c pad_order` gives 0. So the page still says "no owner" at the pin and at HEAD. Two places claim the home of TM-50 in Hydra with opposite answers: the page says none (the tool follows it); the header says the core file is the one home. The tool's `far_press_refusal` and branch `same_pad_floor` still do not call it (F2-main-03, F2-branch-01).

The page line also says the player "has no check of its own". On the branch the player has `_floored`, `_after_floor` and `judge_after_ms` (F2-branch-01), which the page line does not describe.

### F2-wave2-02 (K5, main and branch; changes F2-main-03 and F2-branch-01 split S2)

The pad test: `lane_bit` against the tool's `Pad` and Python `_KEY_FOR_PAD`. They agree on every note a chart can produce. Two table rows are unreachable and give different answers.

Homes:
- Engine, `src/core/model.cpp:108-117`, `lane_bit`: Kick 0x01 (the 2x flag is not read), Red 0x02 (the cymbal flag is not read), Yellow 0x20 cymbal or 0x04 tom, Blue 0x40 or 0x08, Green 0x80 or 0x10; any other value throws `std::logic_error("lane_bit: a note with no lane")`.
- C++ `Pad = std::pair<NoteColor, bool>` (`replay_schedule.h:227`, "A drum pad: a gem's colour and whether it is a cymbal"), built at `replay_schedule.cpp:515` from `ReplayNote::color` and `ReplayNote::cymbal`, which `src/core/replay.cpp:140-141` sets from `ordering[k].colortype` and `ordering[k].is_cymbal()`.
- Python `play_chart.py:135-145` (`_KEY_FOR_PAD`, comment "A 2x kick is the kick pad, and a ghost or accent hits the same pad as a plain gem"), read at `:356` and `:379` by `gem["color"], gem["cymbal"]`.
- A fourth table, `game_tools.py:206-209`, names each `Lane` for the reply text. It decides nothing about a press.

Can a chart set a cymbal on a Red or Kick note? I searched `src` for every writer of `cymbaltype`. `song.cpp:479` and `:988` set it only where `cymbal_counts(color, pro)` holds; `song.cpp:1936` creates the cymbal op only under the same test; `song.cpp:1278-1283` sets Green, Blue, Yellow only; disco flip (`model.cpp:222-235`) sets Cymbal on a note that becomes Yellow and clears it on the note that becomes Red; `note_shuffle.cpp:28` clears it. I found no path that gives Red or Kick a cymbal. I did not open `cymbal_counts` itself.

| Note | `lane_bit` | Tool `Pad` | Python key |
|---|---|---|---|
| Kick, 2x kick | 0x01 both | (Kick, false) both | `("Kick", False)` |
| Red | 0x02 | (Red, false) | `("Red", False)` |
| Yellow, Blue, Green tom | 0x04, 0x08, 0x10 | (colour, false) | present |
| Yellow, Blue, Green cymbal | 0x20, 0x40, 0x80 | (colour, true) | present |
| Ghost, accent on any pad | same bit as plain | same pair as plain | same key |
| Red with the cymbal flag (no chart path found) | 0x02, same pad as Red | (Red, true), a different pad from (Red, false) | KeyError at `:356`/`:379` |
| Kick with the cymbal flag (no chart path found) | 0x01 | (Kick, true), a different pad | KeyError |
| No lane | throws | n/a | n/a |

Split lines (each its own line):
- S-a: on the two unreachable rows, the schedule's pad test says "different pad" and `lane_bit` says "same pad". No chart gives these rows (by reading).
- S-b: the engine throws on a note with no lane; the tool never asks.

### F2-wave2-03 (K2, main and branch; changes F2-main-02's last row and F2-main-04; user's words quoted above)

At own end exactly on the late gem's window back edge, the C++ comment says the band is empty and the gem goes inside. The Python fallback test is strict and does not fire.

Homes (the question: "does the read end leave the late gem no room"):
- C++, main `replay_schedule.cpp:252-254`, and the branch (`:313`): "The late gem's band runs from its own end to its window's back edge, so it is empty once the end reaches that edge." Written into the row at main `:957-963` / branch `:1130`: `if_end_after_ms = read_at_own_ms(link, last_judge_ms(chord, side))`. The comment before it says "once the own end reaches the window's back edge the late gem's band is empty, so it is paid inside and the row says retimed=inside."
- C++, `late_gem_band` (branch `:174-176`): `Band{end_ms, last_judge_ms, true}`, strict start.
- Python, branch `play_chart.py:572`: `if read_end_ms > block["if_end_after_ms"]:` takes the late/join path; otherwise `:579` `replace(p, retimed=RETIMED_LATE)`.
- Python, branch `moved_band` `:675-686`: when the band is strict, `own_now_ms >= p.window_to_ms` gives band None, aim at the back edge, `no_frame_in_band=True`.

| Read end vs the converted back edge | Late gem's band (`moved_band`) | Fallback (`:572`) | Row |
|---|---|---|---|
| below the back edge | strict band from own end to back edge | not taken | late press in band |
| exactly at the back edge (own end equal to back edge) | none (`>=` at `:676`) | not taken (`>` at `:572`) | `retimed=late`, aimed at the window's last frame, `no_frame_in_band` |
| above the back edge | none | taken | `retimed=inside`, joins the last inside group |

Split: the plan's words and the C++ comments say "reaches" and "no room" (equal counts as no room), and `moved_band` treats equal as no room, but the fallback treats equal as room left. At equal ends the gem goes out late with no band, not inside. The fallback's threshold is in read-end units and `moved_band` compares own-end units; whether their equality coincides depends on `read_at_own_ms` and `own_end_now_ms` being exact inverses in floating point, which I did not work through. The squeeze-in side is consistent: `if_end_before_ms` fires on `<` (`:580`), and `_ending_at` makes a band when `own_now_ms >= window_from_ms` (`:656`), so an own end on the front edge keeps a one-point band.

### F2-wave2-04 (K2, branch only; changes F2-branch-01 split S1)

When a band is moved and the press's floor is at or past the window's back edge, three Python paths answer three ways.

Homes (branch `play_chart.py`):
- `moved_band` `:675-690`, strict case: with `own_now_ms >= window_to_ms` and a floor, `band = end_band(p.judge_after_ms, p.window_to_ms, True)` (`:683-684`) with no check that the floor is below the back edge. With `own_now_ms < window_to_ms`, `_floored(...)` returns None when the floor is at or past the band's end, and the path goes to `_after_floor`.
- `_floored` `:605-614`: `floor >= band["to_ms"]` returns None.
- `_after_floor` `:617-627`: `p.judge_after_ms >= p.window_to_ms` raises ValueError; the docstring says "which the schedule never writes".
- C++, branch `replay_schedule.cpp:1442`: `band_empty(floored_band(p.band, *floor))` refuses the chord at schedule time.

| Floor vs window back edge | `_floored` | `_after_floor` | `moved_band` strict branch, own end past back edge (`:683`) |
|---|---|---|---|
| below the back edge | band cut at floor | plays after the floor in the window | `end_band(floor, back, True)`, a non-empty strict band |
| equal to the back edge | None | raises ValueError | `end_band(floor, back, True)`: strict, from equals to, an empty band, no error |
| above the back edge | None | raises ValueError | an inverted band, no error |

Split at the last two rows: the one question "no judge time left after the floor" gives an error from `_after_floor`, None from `_floored`, and an empty or inverted band from `moved_band`'s own end-past-edge path. By reading, the schedule's check at `:1442` compares the floor with the planned band, not with the band the player builds after a read, so the Python runtime paths are not covered by it. I did not trace whether a read can reach this row.

### F2-wave2-05 (K2/K1, branch; changes F2-branch-04's `judged_inside` note, which was not compared)

`judged_inside` against `core::after_sp_end` and its neighbours. By the user's ruling the end is one point everywhere; what is in question is what each function answers at the edge, and which end value the tool reads.

Homes:
- Tool, `replay_schedule.cpp:504` (branch): `judge_ms > span.start_ms && judge_ms <= span.end_ms`. Header `replay_schedule.h:365-368`: "Whether a press judged at `judge_ms` is paid inside `span`: after the activation's own press and no later than its end (SP-29: a hit in a frame whose clock equals the end is paid inside)." Span built at `:1241-1249`: `start_ms = ms_of(act_tick)` or the activator's `judged_ms`, `end_ms = ms_of(*d) + final_shift[a]` where `d = acts[a]->deact_tick()`.
- Engine, `core/backend_value.h:26-34`: `paid_by_sp_walk(offset_ms)` is `offset_ms <= 0.0` ("The SP walk pays every chord at or before the SP end"); `after_sp_end(chord_tick, end_tick)` is `chord_tick > end_tick` ("A chord exactly on the end is not [after it], so it agrees with paid_by_sp_walk wherever time runs forwards").
- Engine, `src/pathbuilder/pb_text.cpp:83` (branch): `fill.chord_tick > a.tick && !core::after_sp_end(fill.chord_tick, a.sp_end_tick)`, the tick form of "start strict, end inclusive".
- Preview, `src/app/preview_view.h:405-410` `sp_running_in`: `struck_at(now, start) && now < end` ("SP is entered when the window's chord is struck and left at the window's end"), start inclusive, end exclusive. It answers "is SP running at this moment", not "is a hit paid".
- Engine, `Activation::window_end_tick` (`model.cpp:727`): "Where this window's Star Power is over as played: the squeezed-out chord when core::after_sp_end says it is not after deact_tick()... otherwise deact_tick()" (`model.h:705-711`); `deact_tick()` is "the node every backend row's offset was measured against" (`model.h:694-698`).

| Judge time against the end | `judged_inside` | `paid_by_sp_walk` / `after_sp_end` (a chord's time) | `sp_running_in` |
|---|---|---|---|
| equal to the end | inside | inside (offset 0; tick not after) | not running |
| after the end | outside | outside | not running |
| equal to the start | outside (strict) | n/a: the engine's tick form is `> act_tick` | running (start inclusive) |
| activation with a squeeze-out chord not after `deact_tick()` | end is `deact_tick() + final_shift` | `window_end_tick` is the squeezed-out chord | its own `sp_window` |

The comments name different questions for `sp_running_in` (a moment) and for the other two (a chord's pay), so I do not call the first row a split. The tool and `after_sp_end`/`paid_by_sp_walk` agree at both edges. Two points are left for the main session. First, no engine function asks the ms question "is this judge time paid inside the activation"; `judged_inside` is the only ms-level copy, and it is the tool's own (K2). Second, the tool's end is `deact_tick()`, while the engine's header says the end as played is `window_end_tick()`. For an activation whose squeeze-out chord is at or before `deact_tick()`, the two differ. `pay_changes` also reads `paid_by` from the engine, so I did not trace what a chord between the squeezed-out chord and `deact_tick()` does (by reading only; F3 holds `pay_changes`).

### F2-wave2-06 (K4, main; earlier row ids and approvals for first-wave candidates)

- F2-main-01 and F2-main-02: ledger L46 ("The per-note hit-window formula has three homes"), closed by `exits.md` L46 on the user's words "hydra does not currently account for the dynamic hit window, although that is a good idea for a new feature" (replay plan line 31). The ledger's own line says that quote "Covers the screens, not the two copies of the formula."
- F2-main-03: ledger L56 ("The far-press refusal for every pad rests on TM-50, which proves only the kick pair") and D322 Q16. The ledger lists the split "TM-50 Ruling line ('no Hydra rule depends on it') vs replay_schedule.h:169-174 (depends on it for every pad)."
- F2-main-04: ledger L12 and `exits.md` L12: "Question 3 of the freak-fixes plan ruled..." under "Yes, start it". `exits.md` says the replay plan's TP2 owns `retime_from_end` and "re-makes that room check, with tests at both edges".
- F2-main-05: ledger L47 (order groups, inside groups, far-press check) and the player-limits plan design point 5 / question 5. `exits.md` notes that `_TOP_PAD_ORDER` and `activation_note` are "two copies that give the same answer".

Design point 5's own words (player-limits plan, "### 5"): "A squeeze-out's inside gems are pressed in multiplier order at the inside time, and its late gem last at the late time. If the score file gives the late gem a lower multiplier than any inside gem, Hydra has assumed an order that no press pattern gives, and the loader refuses naming the chord as a Hydra question for the user, not a player bug." This is the source of the refusal text in `squeeze_out_inside_groups`. The plan states an assumption about press order, not a game fact (F2-main-05 notes SC-38 says the game's chord order was not read). Question 5 was approved only by the blanket "Yes, all recommended" label.

## Homes read with nothing new

- `tools/ch_mcp/bot_run.py`: its refusals (`LaunchFailed`, `human_refusal`, `song_speed_refusal`, the build stamp, the cap) are launch refusals, out of F2 scope. I searched for `window`, `band`, `from_strict`, `judg`, `early`, `late`, `edge`, `inside`, `85`, `TM-`, `SP-`; the only `TM-` hit is TM-59 at `:139` (launch). It holds no window, band, edge or press-refusal rule.
- `tools/ch_mcp/game_tools.py`: no window, band or edge decision. `declined_line`, `anchor_lines`, `activation_end_lines`, `scored_between_lines`, `squeeze_lines`, `order_lines` only print the schedule's numbers. `path_index_refusal` and `song_speed_refusal` refuse a whole run (path or speed), not a press. `ch_edge_probe` presses "with no window check" by design (docstring `:1452-1454`).

## Scout lines

- C11: found, F2-main-02; nothing new here.
- C12: found, F2-main-02. F2-wave2-03 and -04 add the Python edge rows on the branch.
- C13: found, F2-main-03. F2-wave2-01 (the page line) and -02 (the pad test) change it.
- C14: found, F2-branch-01. F2-wave2-02 settles split S2 for every reachable note; F2-wave2-04 adds the floor-at-edge rows.
- C15: found, F2-branch-03 and -04. F2-wave2-05 compares `judged_inside` with `after_sp_end`.
- C16: found, F2-main-04. F2-wave2-03 adds the equality row; F2-wave2-06 names the cards for the approval.
- C17: found, F2-main-05. F2-wave2-06 adds the design point's own text and the approval card.
- C32 (pad maps against `NoteColor`): the F2 part is F2-wave2-02. F5 holds the kit lane map.

## Side notes

- `game_tools.py:206-209` is a fourth pad table (a `Lane` to name map). The reply text names lanes from it; nothing decides a press from it.
- `game_tools.py:327-349` (`scored_between_lines`): points scored between presses go to "the latest declined chord before it not yet credited" (`pending.pop()` takes the last). That is a rule about who earned points, held in text a person reads. F3 and F4 hold it.
- `game_tools.py:398` `order_lines` prints each later group as "then ... the frame after". The frame gap is the picker's (`press_schedule.ts`), so the text restates a rule the picker owns (F5).
- Sign conventions: `anchor_aim_ms` below 0 is "early" (`game_tools.py:278-281`); a probe's lead is "positive early, negative late" (`game_tools.py:1452-1454`). Different fields, opposite signs.
- Branch `play_chart.py:622-627`: the `_after_floor` docstring "which the schedule never writes" points at behaviour held in `replay_schedule.cpp:1442`; see F2-wave2-04.

## Homes not reached

- `play_chart.py` branch lines 400-535 (`own_end_now_ms`, `_in_read_range`, the start of `retime_from_end`) and 770 onward.
- Whether `read_at_own_ms` and `own_end_now_ms` are exact inverses (F2-wave2-03's equality). F1 holds the read conversion.
- The body of `cymbal_counts` (F2-wave2-02).
- `final_shift`, and what `pay_changes` does for a chord between a squeezed-out chord and `deact_tick()` (F2-wave2-05).
- `git log -L` on any F2 line: not done; that history item is F1's.
