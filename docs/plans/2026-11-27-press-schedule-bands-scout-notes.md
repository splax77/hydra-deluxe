# Scout notes for the press-schedule-bands plan: T2's commits, early end hits, the old stops

Session 39b8f4a1-c2d8-4077-8702-485c969b4fe4, 2026-11-27. Two read-only scouts settled the draft plan's unchecked rows U1 to U4. The main session spot-checked their citations against the code: `feasible` at `tools/replay_schedule.cpp` lines 430 and 434 on `claude/sfe-t2`, the multiplier grouping 814e483df removed, `ends_sp` at line 374 on `claude/sfe-t2`, `src/core/replay.cpp` line 179, and the headings of SC-39 and TM-72. All of them hold. These notes are the scouts' findings, not proof. A plan row that rests on one names the file and line the scout gave, and is checked there.

## PSB-S3: what each `claude/sfe-t2` commit holds (U1) and what `feasible` reads (U3)

Two facts first.

The draft plan's description of T2b1 is incomplete. As well as removing the old placement rules, 52d2d6b90 already adds a same-pad walk and middle-of-band aims. In the file as it stood after that commit, lines 484-537 run `same_pad_walk` over each squeeze's two hits. They give the waiting gems their own `same_pad_wait` presses, aimed at `band_middle_ms` of the span. Lines 654, 673 and 696 also aim at the middle of a band. So T2b1 can't be kept whole. T2c, T2d, and the walk parts of T2e and T2f all hang on that walk.

There is also one change the drift list doesn't cover. 814e483df stopped grouping a chord's gems by multiplier. `press_groups` now makes the activating gem one press and every other gem a second press. The comment that commit removed said the grouping was "by multipliers, the lower multiplier first", and that "The user's "Only where it matters" is why a chord whose gems share one multiplier stays one group." No one asked the user before removing it. Treat it like the numbered drifts: it needs the user's yes to keep.

**Keep as they are.**
- 814e483df, all of it, except that the multiplier-grouping change needs the user's yes. It removes the live re-aim keys and their dead functions, adds each gem's `pad` from `lane_bit`, and writes `deact_tick` and `window_end_tick` under their own keys.
- 8a3eb541d and 887c31238, the T2a tests.
- From 52d2d6b90:
  - the removal of the old placement rules (same-pad floor, runs, chain spacing, read plan, refusal cascade, `anchor_lead_ms`, `kPlanSlopeStepMs`, `far_press_refusal`, `chain_judge_times`, `span_judge_times`);
  - the squeeze presses' calls to `squeeze_judge_times` and `split_at_lead`;
  - the squeeze-out late gem, which takes the split's band and aim;
  - the `pad_press_order_failure` guard.
- From d07140caf: the pad-order guard's better stop text and its three test lines.
- From 15f3948bd: the `plain_song` and `rules_with` helpers in `tests/schedule_charts.h`.

**Needs the user's yes.**
- Drift 1, which is `rule8_end` taking offset 0 or more (52d2d6b90 lines 455-471). The band it uses, `end_band`, fits the design.
- Drift 3: the overage list and `pay_changes` removed, every refusal turned into a stop, and `squeeze_judge_times` in place of `anchor_lead_ms`.
- Drift 7: the not-feasible squeeze stop (8f330a3f5), with the `stopped_on_short_squeeze` helper and the tests that follow it.
- The multiplier-grouping change above.

**Undo, because each is a walk, an overlap or a middle aim.**
- In `tools/replay_schedule.cpp`, the walk and wait machinery: `Wait`, `waits`, `walk_moved`, `end_presses`, `given`, `gem_band`, `moved_by_bands`, `settled`, `add_waiting`, `meets_activating_gem`, `fixed_on_pad`, `Fixed` and the `same_pad_wait` rule.
- The overlap helpers `GemBand`, `overlap_band`, `same_band` and `band_is_empty`.
- Every `band_middle_ms` aim.
- The `to_strict` key, which only the walk's spans ever set.
- The off-time "keeps the pay" check (52d2d6b90 lines 706-732). It only has work when a press moves.
- The tests of all of these: the T2e walk test, the T2f "walk meets a squeeze press" test, and the waiting parts of the gem-order and corpus tests.

The T2b2 and T2b3 test commits (5637a922b, ab0f28ebe, 5c779686d, ef071436f, fc8be2446, 025585464, dec8534bf, 436599666) were not read.

**U3, what `feasible` reads.** `WindowEnds::is_short()` (`src/core/note_window.h:175`) is `safe_is_short(safe_ms) || overlap_failed() || forces_sqout`, and `has_short_row` (`src/search/engine.cpp:531-539`) asks it for every squeeze and for the early-fill row. On both trees, a squeeze that needs timing already writes `feasible` as `!is_short()` (sfe-t2 line 434). A squeeze that needs no timing writes `!(ends && ends->forces_sqout)` (sfe-t2 line 430, main line 845). That is true when `squeeze_window_ends` gives no row.

For a squeeze that needs no timing, calling `is_short()` would add only one test, `safe_ms < 0`. The overlap part is always false there, because `squeeze_geometry` returns nothing for such a squeeze (`src/core/squeeze_split.cpp:13`, `note_window.cpp:157`). Whether `safe_ms` can be negative for such a squeeze was not tested on a chart. `feasible` is written per squeeze and never reads the early-fill row that `has_short_row` also asks.

## PSB-S4: what an early end-note hit does, and why the old schedule stopped

**`ends_sp` (U2).** It's only a label. A chord row gets it when its tick is some activation's `window_end_tick()`. That's the deactivation node, except on an early squeeze-out, where it's the squeezed-out chord. The key is written at sfe-t2 line 374, from `sp_ends`. Nothing in `tools/` or `tests/` reads it. Chord 9981 has it because its tick, 2514240, is activation 28's deactivation node.

**Does an early hit change phrase collection or the end?** In two cases.
- A clamped end. When the phrase fills the bar, the game puts the end one full bar after the hit's own clock (SP-24, SP-40). So a hit up to a window early moves that end earlier. Hydra counts the collecting note by chart time. Whether any end on path 4 is a clamp is not settled. To check, read `clamp_tick()` for path 4's activations.
- A squeeze-out chord. A phrase hit inside Star Power extends the end instead of being saved (SP-34). The plan's `late_gem_band` already keeps those gems after the end.

Otherwise the end doesn't depend on when inside Star Power the phrase is hit (SP-34). Of the 363 chords paid at or after an end on path 4, only 12 end a phrase. All 12 are squeeze-outs at offset 0, in activations 4, 13, 61, 76, 81, 91, 103, 131, 149, 163, 265 and 297.

**Does hitting pads out of chart order change the multiplier?** Not on this path. After chord 30, the multiplier is 4 on every chord of path 4 (`score.json`), and none of the 363 end chords has `combo_before` under 40. The game works the multiplier from the streak, one gem at a time (SC-05, SC-06, SC-10), and the streak counts only hits. Star Power doubling depends on the clock a gem is judged at (SC-08, SP-29, SP-33), not on order. SC-41, whether gems pressed in separate frames score in press order, is Unknown.

**Must an early band be cut at the activation's start?** Yes. A hit judged before the activating press is paid single (SP-19, SP-21, SC-08). SC-38 shows it live. Hydra counts by tick (`src/core/replay.cpp:179`, `row.tick >= act_tick`). On this path the cut never bites. The shortest activation is 63.16 ms (activations 107 and 110), longer than the 48.15 ms window side, and no end-or-after chord has a band front before its activating chord.

**Why the old schedule stopped (U4).** Each stop text comes from session a495479b's transcript, so the wording is a finding to re-check, not a citation.
- **Chord 257.** It's a kick exactly on activation 0's end (976.92 ms). Its end band runs from 928.78 to 976.92 ms and was aimed at the middle, 952.85 ms. The earlier kick, 254, at 967.62 ms, was pressed at its chart time. That's after 257's aim, so chart order broke and `pad_press_order_failure` stopped the schedule. In the new design, 257 waits behind 254's press, inside its band, about 4 to 9 ms before the end.
- **Chord 4912.** It's a plain red 71 ms before activation 15's end. Chord 4957, a kick and red exactly on the end at 18389.16 ms, and chord 4958, a red 1.52 ms after it, were both walked back over about 45 reds spaced 1.53 ms apart. The two spans differed by 0.76 ms. In the new design this stop disappears. A different risk shows instead: those 45 reds, 1.53 ms apart, may not all fit before the end if the read step is larger than 1.53 ms. The dry run on the live-6 frame log checks that.
- **Chord 90532.** It's activation 275's activating chord. Its end press, chord 90545, a green cymbal aimed about 24 ms early, walked the green-cymbal stream before the activating gem. In the new design nothing walks before it. 90545's band front, 369449.8 ms, is after the activation's start at 369430.98 ms.
- **Chord 6542.** It's a lone-kick squeeze-in that needs no timing, at 23783.72 ms, in activation 19. The kick end press of chord 6562 walked back to it. In the new design, 6542 keeps its chart time. 6562's kick waits behind 6559's press at 23837.6 ms, inside its band (23800.1 to 23848.26 ms). That leaves about 3 ms of room, and the dry run checks whether 6562's red and green cymbal gems fit.
- **Chord 9957.** The waiting gems were aimed before the activating gem's press. Dropping the walk removes it.

All five stops come from walk or overlap rules that the new design drops.

**Open points the scout raised.**
- **The game's window order.** TM-50 and TM-27 say the game's press handler "ends at the first chord whose window has not opened". On path 4, 158 chords have a window front earlier than the chord before them. Eight of those are end presses: 1041, 29414, 32383, 53575, 55466, 61912, 88129 and 97304. For those, the game may admit the press only once the previous chord's window opens. That isn't settled. It matters because SC-39, proven live, says a press judged before its gem's window opens is an excess hit and breaks the combo.
- **The bot's window.** TM-72 says a bot's window opens at the note's own time, with no early half. So early-band presses need the kit agent playing as a human (`human=True`), not the game's bot.
