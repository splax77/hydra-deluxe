# F2-main: when a press may be judged (task RTA-F2-main)

Pin used. I read tools and docs at 743bbddec. I read `src/core/pad_order.h` and `.cpp` at f70b623ac. The coordinator then corrected the pin to f70b623ac. `git diff --stat 743bbddec f70b623ac -- tools` printed nothing, so the tool text is the same at both. The only difference in src is the new pad-order files, `model.h` comments and a test, which I read at f70b623ac. All claims are "by reading"; I ran nothing.

Items read: the brief preamble, common.md, the plan's kinds, exits and families, `tools/replay_schedule.cpp` (lines 60-370, 462-520, 800-1090) and `.h`, `play_chart.py` (lines 126-150, 380-640), `press_schedule.ts` (lines 36-80, 285-310, 796-875), the `kit_tools.py` band pass-through (lines 852-858), `src/core/note_window.h/.cpp`, `src/core/pad_order.h/.cpp`, 03-timing.md TM-27 and TM-50, 06-scoring.md SC-38, D322 Q16, the freak-fixes plan Q3, and the earlier audit's exits.md L12.

## Does the tool call the new owner?

No. At f70b623ac, `git grep -E "same_pad|hit_before|pad_order"` over `tools` finds nothing. The only hit outside the owner files is a comment in `src/core/model.h:75`. `pad_order.h` says: "This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra". `far_press_refusal` (`tools/replay_schedule.cpp:314-361`) says it follows TM-50 and keeps its own pad test. See F2-main-03.

## Candidates

### F2-main-01 (K1, main): the schedule recomputes each chord's window side

Homes:
- `tools/replay_schedule.cpp:496-499`: `chord_ms` is rebuilt from `replay.chords[].ms`, then `sides = chord_sides_ms(chord_ms)`.
- `tools/replay_schedule.cpp:465`: the same function already builds `ChordTimes chords = chord_times(song)`.
- `src/core/note_window.cpp:61`: `out.sides_ms = chord_sides_ms(out.ms)`.
- `note_window.h` says ChordTimes is "Built once from the song by chord_times, so every reader sees the same list."

The tool calls the engine's function, but on its own list of times. The two lists differ only if `ReplayChord::ms` differs from `timecode.ms()`. I did not check that. Edge rows: none. An empty chord list gives an empty `sides` in both. This is a copy of the input, not of the rule.

### F2-main-02 (K2/K6, main; scout C11, C12): the window and band edge rule has no engine home

Homes (the rule is "is a judge time inside this window or band at the edge"):
- C++, `replay_schedule.cpp:248-250`. Comment: "TM-27: a judge time equal to either edge is inside." `first_judge_ms = chord - side`, `last_judge_ms = chord + side`. The `.h` comment at lines 106-107 says "TM-27: equal is inside".
- C++, `far_press_refusal` `in_own` and `meets` (lines 327-332), inclusive `>=` and `<=`. The comment says measuring `|t - chord| <= side` instead "rounds an edge one bit past it".
- C++ bands: `window_band`, `end_band` and `late_gem_band` (lines 128-139). The `Band` comment (`.h:111-113`) says "`to_ms` is always inside" and the late gem's `from_ms` is strict.
- Python, `play_chart.py`: `_in_read_range` (439-448, ends included), `_ending_at` (576-588, empty when `own_now_ms < window_from_ms`), `moved_band` (591-607, empty when `own_now_ms >= window_to_ms`).
- TypeScript, `press_schedule.ts:294-304`: `inWindow` is `ms >= from && ms <= to`. `beforeBand` is `ms <= from` when strict, else `ms < from`. `inBand` is `!beforeBand && ms <= to`. The header at lines 56-60 says "both inside (TM-27)".
- Engine: `note_window.h` has the side (`window_side_ms`, `chord_sides_ms`) and no in-window or at-edge test. Searched `src` for `in_window`, `window_side`, `edge` and `TM-27` and found none.

Where the cited page stands. `docs/clone-hero/03-timing.md:353-361` (TM-27) says the edge is "Not proven": "that the stored window held 85.72 ms on those notes (the run did not read it); and the edge on notes with closer neighbours, whose side is smaller". Its ruling line is "open split: see questions page Q-32". The tool's "equal is inside" comments cite TM-27, and that block does not state that rule. TM-27 only fits an early press 88.43 ms out hitting and a late press 84.92 ms out missing on an 85.72 ms side.

Inputs and answers:

| Input | C++ | Python | TypeScript |
|---|---|---|---|
| time exactly on a window edge (front or back) | inside | not tested | inside |
| band from-edge, non-strict, time equal | inside (`Band` comment) | `end_band(...,False)` | inside |
| band from-edge, strict, time equal | outside (strict) | `from_strict` carried | outside |
| band to-edge, time equal | inside | inside | inside |
| squeeze-in: own end exactly on the window front edge | `sqin_fallback_before_ms` fires on `<` (`rs.cpp:978-986`, `play_chart.py:546`), so the band `[front, front]` stays | `_ending_at` is empty only when `own_now < from` | n/a |
| squeeze-out late gem: own end exactly on the window back edge | the C++ comment (`rs.cpp:252-253`) says the band "is empty once the end reaches that edge", and the fallback threshold is the back edge (`rs.cpp:963`) | `play_chart.py:538` fires the fallback only on `read_end_ms > if_end_after_ms` (strictly after). But `moved_band` (line 599) already treats `own_now >= window_to_ms` as empty: `no_frame_in_band`, band None, `retimed` stays late (line 545) | a band None press is picked inside its window |

The last row is a split at one exact point. At own end equal to the back edge, the C++ comment and the strict-start band say "empty". The fallback test (`>`) does not fire, so the gem is not moved inside. `moved_band` already gave it no band, so it goes out as no-frame late. The comment and the code differ on "reaches". The read-end side is also converted: `read_at_own_ms` in C++ against `own_end_now_ms` in Python, so equality of own end and equality of read end may not coincide (not worked through). Two ends of one question, by reading only.

### F2-main-03 (K5/K4/K6, main; scout C13): pad order and the far-press refusal

Homes:
- Engine, `src/core/pad_order.h/.cpp` at f70b623ac. `same_pad(a, b)` is `lane_bit(a) == lane_bit(b)`. `hit_before(chords, chord_place, after_tick)` lists the earlier notes sharing a pad with the chord's notes, after `after_tick` by `core::after_sp_end`. Header: "which earlier notes a press on a chord's pads has to hit first... the one home of TM-50".
- Tool, `replay_schedule.cpp:314-361` `far_press_refusal`, called at lines 1035-1056. Comment: "TM-50: the game gives a press inside two unhit same-pad windows to the earlier note." It walks earlier chords with the same pad whose window overlaps the press's judge range, and refuses unless that chord's own press on the pad is judged strictly before this press's `from_ms`.
- Pad identity in the tool, three forms: `Pad = pair<NoteColor,bool>` (`replay_schedule.h:228`, built from `note.color, note.cymbal` at line 515); the Python `_KEY_FOR_PAD` (`play_chart.py:135-145`, comment "A 2x kick is the kick pad, and a ghost or accent hits the same pad as a plain gem"); and the engine `lane_bit`. I did not read the body of `lane_bit`, so I do not say they agree.
- Page 03 line 369 at the pin: "Hydra: no owner in `src/`; the press schedule's `far_press_refusal`... follows this rule". The new header says `pad_order.h` is the one home. I did not check whether page 03 was updated after f70b623ac.

The two answer different questions. The engine's is "which earlier notes must be hit first". The tool's is "will an earlier note on this pad still be unhit when this press lands". The refusal has no use of `hit_before`; it has its own pad test and its own walk. The tool also has no `after_tick` filter. Whether they should share the pad test is for the main session. The tool's pad test is not a call to `same_pad`.

Inputs and answers (the tool's side; the engine does not decide these):

| Input | Answer |
|---|---|
| earlier same-pad chord, own press judged before this press's `from_ms` | not a refusal (`pressed_ms < from_ms`, line 351) |
| earlier chord's press at exactly the same `from_ms` | refused (the check is `<`, not `<=`). TM-50 caveat 3: same-clock is "not proven", and the page says the schedule "takes the safe side". D322 Q16 chose (a): refuse "only when an earlier note on its pad, whose window holds it, will still be unhit when it lands (no press for it, or its press sent later)". Equal is neither in the D322 words |
| earlier chord has no send on that pad (declined chord's left-out gem, or a chord refused earlier in the pass) | refused ("sends it no press on that pad") |
| earlier chord's window does not overlap the press's range | not considered (`meets`, lines 330-332), edge inclusive |
| press range leaves its own window | refused (lines 341-342), edge inclusive |
| earlier chord more than `widest_side` back | the walk stops (line 346) |
| press for a chord whose gems are empty, or `checked` false | skipped (line 1046) |
| a press checked once, then a chord it relied on is refused | the pass repeats until nothing more is refused (lines 1035-1056) |

Note: the earlier chord's `PadSend.to_ms` is used as "may be judged as late as", and `min` over its sends on that pad (lines 349-350).

### F2-main-04 (K3/K6, main; scout C16): the two fallbacks cite a plan question

Homes: `replay_schedule.cpp:254-258` (`sqout_fallback_after_ms`, `sqin_fallback_before_ms`) and their branches at 957-987, written into each row as `fallback` (`if_end_after_ms` / `if_end_before_ms`, then `action`, `retimed`). The Python applies them at `play_chart.py:523-550`. The comments cite "The freak-fixes plan's question 3 (a)" and "Question 3 (a)".

Plan text, `docs/superpowers/plans/2026-11-08-player-freak-fixes.md:86`: question 3 offers (a) join the last inside group, (b) send as today, (c) drop it, with "Recommended: (a)". That is the plan's own recommendation, not a filed ruling. The earlier audit's `exits.md` L12 says "Question 3 of the freak-fixes plan ruled ... under 'Yes, start it' (`2026-11-08-replay-press-schedule.md` line 33)". That is a start approval, not a Confirmed ruling line. I did not open the card or the replay plan. The plan's Q3 covers squeeze-out. The squeeze-in "plain" fallback (a press made at the chord's own time once its band is gone) is described in code only as "Question 3 (a)". I found no text for squeeze-in in Q3.

The engine side: no function says what a squeeze press does once its end has moved past its window (searched `src/core` for `fallback`, `no_frame`, `retimed`; none). The numbers (the edges) come from F2-main-02.

### F2-main-05 (K2/K4, main; scout C17): order of gems inside a chord and the late-gem refusal

Homes:
- `replay_schedule.cpp:260-282` `press_groups`. Comment: "_order_groups in tools/ch_probe/experiments/play_chart.py, moved: 'An activation's chord presses its activating_gem first; the rest go in groups by multipliers, the lower multiplier first.'". The activating gem goes first via `flagged()` (lines 859-866), which asks `Chord::activation_note()` (comment: "owns the pad order").
- `replay_schedule.cpp:284-312` `squeeze_out_inside_groups`: refuses a chord "whose late gem pays x<lowest> and an inside gem x<highest>" with the text "Hydra assumes an order no press gives". The comment cites `docs/superpowers/plans/2026-11-07-player-limits.md` design point 5 (not opened).
- The engine's per-gem price is read from `ReplayNote::multiplier`. Chord order is `Chord::note_list(true)` (`src/core/replay.cpp:132`, `scoring.cpp:45`). SC-38 (`06-scoring.md:113-119`) says the game scores a one-frame chord in its own order ("a green cymbal before a kick and a yellow cymbal before a green cymbal"), and "Whether the order is a fixed lane order... was not read in the code". The code's "lower multiplier first" is a rule the tool states about how to press; no engine function names press order.

Inputs and answers: gems all one multiplier give one group. Gems with several multipliers give one group per multiplier, lowest first. A flagged gem on an activation chord goes first alone. An empty gem list gives one empty group (line 268). A late gem paying less than an inside gem refuses the chord. Late gem equal to the highest inside is allowed (the test is `highest > lowest_late`).

## Scout lines

- C11: found (F2-main-02). The TM-27 block says the edge is not proven.
- C12: found (F2-main-02). Homes: C++ `first_judge_ms`/`last_judge_ms`, Python `_ending_at`/`moved_band`/`_in_read_range`, TS `inWindow`/`beforeBand`/`inBand` (lines 294-304).
- C13: found (F2-main-03). The page line 363-371 text and D322 Q16 checked.
- C14: not found on main. `same_pad_floor`, `floored_band`, `judge_after_ms` and Python `_floored`/`_after_floor`: searched `tools/replay_schedule.cpp`, `.h` and `play_chart.py` at 743bbddec. The scout marks it as the branch's.
- C15: not found on main. `chain_judge_times`, `ChainSlot` and `early_move_refusal`: searched the same files. The scout marks it as the branch's.
- C16: found (F2-main-04).
- C17: found (F2-main-05).

## Side notes

- `play_chart.py:127-131`: `RUN_CAP_S = 240.0` is called "an engineering choice; no ruling sets it" (F5's question).
- `press_schedule.ts:72-73` and `:832-834, 846-848`: a later order group is dropped once its prediction is past its window's back edge. The TS drops a press with no frame left in its window (lines 846-848). That is a refusal of a press at run time, with its own edge (`now > window.to_ms`). F5 holds it; it reads the same edge as F2-main-02.
- `play_chart.py:571-573` `_window_band` builds a band from the window fields, which the schedule also writes as `window_band` (C++ line 128). Two homes for "a plain press's band".
- `kit_tools.py:852-858` only copies `band` and `window_*` into the agent's entry. It decides nothing.

## Homes not reached

- `tools/replay.cpp`, `bot_run.py`, `game_tools.py` and `sp_tools.py`/compare tools: not read for F2 beyond a grep of `bot_run.py`/`game_tools.py`/`kit_tools.py` for `window`, `band`, `from_strict`, `85`, `same.pad`, `refus`. The `kit_tools.py` hits are the band pass-through only; I did not open the `game_tools.py` or `bot_run.py` matches in full.
- `src/core/model.h` `lane_bit` body (does not say whether it equals color plus cymbal).
- ADRs 0011, 0013, 0014, 0021, 0023; the session cards; the replay-press-schedule plan line 33; the player-limits plan design point 5.
- Whether page 03's TM-50 "no owner in `src/`" line changed after f70b623ac.
- The branch (not in this dispatch).
