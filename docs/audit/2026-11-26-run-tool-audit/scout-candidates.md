# Run-tool sizing scouts, 2026-11-26: candidate list

These are candidates from four read-only sizing scouts (session 75aa6e2a), not findings. No candidate has been verified by the audit. The main session spot-checked only the ones marked "checked". Refs: `main`, and `a1f07c97cc596ffb232a152bdd90465234e348c4` (branch `claude/schedule-refusal-fixes`, not merged). "B" = branch only. Each line carries an id (W1, C01 to C33, N1 to N3) so a report can name it.

Kinds: (a) copy of an existing answer, (b) second home that answers differently, (c) number nobody chose, (d) game fact the engine lacks, (e) tool's own job.

## Withdrawn

- [W1] `judged_inside` (B) "has no 3 ms leeway": WRONG. The leeway (`Rules::backend_leeway_ms`, `counted_without_squeeze`) only decides counted/uncounted backends; the SP end is one point (`paid_by_sp_walk`, offset <= 0). `judged_inside`'s `<= end_ms` matches it. The same withdrawal covers `sp_compare.py` `_check_end_chord` "leeway" claim. User's words (2026-10-29, memory `sp-end-is-one-point-leeway-is-delgars`): "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted."

## Star Power end and read conversion

- [C01] main `anchor_end_shift_ms` (replay_schedule.cpp:104): ratio x lead; (a) of `scaled_anchor_ms` / `squeeze_multiplier`.
- [C02] main `moving_side`/`moving_ratio` (:91,93): forward to `transfer_side` (note_window.cpp:89); (a).
- [C03] main `equal_room_lead_ms` (:118) formula `(side_a - side_s + gap)/(1+r)`: steady-tempo only; (b) vs B `end_at_lead_ms` across a tempo change. D320 Q9 (fix-decisions.md:1845) covers an equal split, not the formula.
- [C04] main `anchor_lead_ms` (:162-235): steady-span crossing refusal, no owner (c); B removes it and clamps a negative lead to 0 (c).
- [C05] main `end_conversion` (:237), `read_at_own_ms` (:243) and player `own_end_now_ms` (play_chart.py:428): one formula in C++ and Python (b/a).
- [C06] main `step_on` (:568): last step whose tick equals the chord's tick, vs engine `Activation::end_anchor_tick` (model.cpp:799, latest clamp at or before). Code differs (checked); no chart shown where it matters.
- [C07] B `end_at_lead_ms`, `steady_spans_at_ms` in src/core/squeeze_rating.cpp: second end rule in the engine (ratio x lead for badges, measure walk for the tool); sub-tick end vs SP-32 whole-tick end (b).
- [C08] B `end_shift_ms` no-timing fallback (b); B equal-room halving with 200-round cap (c); B `plan_conversion` with `kPlanSlopeStepMs = 1e-3` (c/b); B `read_range_around_plan` (e/b); B `conversion_from: "plan"` makes two live conversion rules in the player (b).
- [C09] player `moved_band`, `_ending_at`, `end_band`, `band_middle_ms` (play_chart.py:395-607): copies of C++ `end_band`/`late_gem_band`/`band_middle_ms` (replay_schedule.cpp:126-139) (a).
- [C10] player fallback thresholds `if_end_after_ms`/`if_end_before_ms` edge choices (play_chart.py:526-550) (c?).

## Placement and refusals

- [C11] main `first_judge_ms`/`last_judge_ms`, "equal is inside": rests on TM-27 (03-timing.md:353), whose ruling line is "open split: see questions page Q-32" (checked).
- [C12] band edge rule in three homes: C++ schedule, Python player, `press_schedule.ts` `inWindow`/`beforeBand`/`inBand` (:294-304) (a).
- [C13] main `far_press_refusal` (:320-361): TM-50, no engine owner (page 03 line 363 "Hydra: no owner in `src/`", checked); D322 Q16 covers the refusal only (checked).
- [C14] B `same_pad_floor`, `floored_band`, `judge_after_ms` (C++ and Python `_floored`, `_after_floor`): moves presses for TM-50; no ruling covers moving (checked: D322 Q16 text asks only how much to refuse).
- [C15] B `chain_judge_times`/`ChainSlot` equal spacing of moved notes (c); B `early_move_refusal` reason list (c).
- [C16] main fallbacks `sqout_fallback_after_ms`/`sqin_fallback_before_ms` and the "question 3 (a)" branches (~:940-1010): cite a freak-fixes plan not opened.
- [C17] main `press_groups` order and refusal when a late gem pays less (:262-318) (e/c).

## Pay, numbering, judging

- [C18] B `pay_changes` (:506-520): may ignore squeezed-out pay (`sqout_sp_points`) vs `backend_row_value`; start edge `> start_ms` has no engine twin. Unchecked.
- [C19] B `overage` (:1529-1554): written, read by nothing under tools/ch_mcp or tools/ch_probe (checked) (c).
- [C20] activation index: `one["index"] = a;` from 0 (replay_schedule.cpp:488) vs screen from 1 (preview_view.cpp:803); `sp_tools.py:543,551` print "ready for activation {act.index}" while `:568` prints "activation {act.number}" from 1 (checked) (b).
- [C21] `sp_compare.py` multiplier check recomputes the doubled value vs engine `multiplier_shown` (replay.h:203, timing.cpp:29); "one chord of lag either way" (c).
- [C22] `sp_compare.py` `EVENT_WINDOW_MS = 100`, `LANDING_WINDOW_MS = 150`: cite "Task S" of `docs/superpowers/plans/2026-10-28-overlay-spike.md` (removed; `git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md`), not yet opened.
- [C23] `compare_scorestats.py` pass lines: counting over engine rows (a); exact score equality.

## Player and frame picker at run time

- [C24] `JUDGE_FRAMES = 2` (press_schedule.ts:224): IN-93 (d).
- [C25] frame pick "nearest at_ms" rule: no ruling found (c); D339 (fix-decisions.md:1956) records four answers.
- [C26] `no_frame_in_band`: one name, two meanings (picker and player, OR'd at play_chart.py:1299) (b).
- [C27] window-past drop rule in two homes (press_schedule.ts:846 vs play_chart.py:939) (b).
- [C28] group order re-derived in TS and Python; SC-38 (d/a).
- [C29] same-pad busy rule from `KIT_HOLD_FRAMES = 2` (c).
- [C30] `START_LEAD_MS = 150` (live.py:188) on two routes (checked) (c/a); `STALL_S = 5.0`, `JUMP_BACK_S = 1.0` (live.py:61,65) re-implemented in press_schedule.ts:952 (checked) (a/c).
- [C31] `RUN_CAP_S = 240` vs `bot_run.run_cap_s` (b/c); `SCORE_READ_DELAY_S = 0.005` (c); keys-route wait constants (live.py:149-151) (c).
- [C32] pad maps in three tables vs `NoteColor` (a); pad strengths SC-13 (d).
- [C33] `load_schedule` refuses a chord reading more than one activation's end (c).

## Side notes

- [N1] `docs/clone-hero/05-star-power.md:365` cites `kFrameMs` 3.0 in the schedule; no `kFrameMs` exists in src or tools on either ref (checked).
- [N2] `05-star-power.md` SP-27 names `SongTiming::sp_end_ms` (timing.cpp:340) as owner; not on main.
- [N3] `play_chart.py:937` `sends = not (chord.declined and not chord.lanes)` may be dead; module header says `kept_gems`, `load_schedule` reads `entry["gems"]`.

## Sizes (git)

On main: replay_schedule.cpp 1,054 lines, .h 285, play_chart.py 1,489, press_schedule.ts 1,005, sp_compare.py 706 (Measure-Object -Line, skips blanks). Branch's own change (`git diff main...a1f07c97 --stat`): +1,056/-164 over 8 files in the branch's family; vs merge base the full branch is 14 files, +1,805/-265. Schedule first commit 2026-11-08; 22 commits on main.
