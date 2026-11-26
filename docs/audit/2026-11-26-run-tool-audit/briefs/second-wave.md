# Run-tool audit: second wave (T3)

Each second-wave finder follows `briefs/finder.md` and `briefs/common.md` like the first wave, with one difference: it reads only the homes listed for its family below, by name, on the ref each names. It does not redo first-wave work. Its report goes to `reports/<family>-wave2.md`, with candidate ids `<family>-wave2-NN`. Before writing a candidate, it reads its family's first-wave reports (`reports/<family>-main.md`, `reports/<family>-branch.md`) and reports only what is new or what changes a first-wave candidate; for the latter it names the first-wave id. Main is f70b623ac; the branch is a1f07c97.

This is the last finding round (the plan's T3 stop rule). Anything still unread at the end goes in "Homes not reached" and reaches the user as "not audited".

## F1 (Star Power end and read conversion)

- The decision log `docs/audit/2026-10-03-fix-decisions.md` D318 to D353, and ADRs 0011, 0013, 0014, 0021, 0023, for any ruling on the end's shift, the equal-room lead, refusals across a tempo change, or the read conversion. Quote what applies to an F1 candidate.
- Main: `tools/replay_schedule.cpp` lines 270-365, 454-560 and after 1050, for F1 questions.
- Branch: callers of `step_end_at_lead_ms` in `tools` and `tests`; `MsIndex::tick_at_ms` and `MeasureCount::ticks_at` for a negative time; the branch tests' check that `end_at_lead_ms` has `transfer_scale_between`'s slope at lead 0; a search of `src/search` and `src/app` for other code that places a Star Power end.
- `git log -L` (or `git blame`) on the lines behind F1-main-03, -04 and F1-branch-01, -05, -07, to name the commit and its message for each side.

## F2 (when a press may be judged)

- Main: `tools/ch_mcp/bot_run.py` and `tools/ch_mcp/game_tools.py` code that decides a window, band or refusal (the first wave only grepped them).
- Main: the body of `lane_bit` (`src/core/model.cpp`), compared with C++ `Pad` (colour, cymbal) and Python `_KEY_FOR_PAD`, on every pad including 2x kick and cymbal/tom.
- Main: whether page 03's TM-50 "Hydra: no owner in `src/`" line still says that at f70b623ac, now that `src/core/pad_order.h` exists (a K6 if it does).
- Branch: `tools/ch_probe/experiments/play_chart.py` lines 540-600 and 690-760; `judged_inside` against `core::after_sp_end`.
- The replay-press-schedule plan line 33 and the player-limits plan's design point 5, and the 2026-11-08 player audit's `ledger.md` and `exits.md`, for earlier row ids on F2 candidates.

## F3 (pay and numbering)

- Main: `kit_tools.py`, `bot_run.py`, `game_tools.py` and `press_schedule.ts` read for every place an activation, chord or path is numbered or named in text a person reads.
- The decision log D318 to D339, the ADRs, and the session cards (grep `docs/sessions/index.md` for numbering, activation number, "from 1", "0-based") for a ruling on how activations are numbered.
- Main: `sqout_late_notes` (`src/core/scoring.h`), against F3-main-04's refusal.
- Branch: whether `early_move_refusal` really keeps a squeezed-out chord out of `pay_changes` (trace every path that reaches `pay_changes`).

## F4 (did the run match Hydra)

- Main: `tools/ch_mcp/sp_tools.py` lines 371-570 (`ch_sp_between` and the other row questions).
- Main: `tools/ch_probe/experiments/edge_probe.py`, `watch_window.py` and `engine.pressed_input_hit`, for any pass/fail rule or window they hold.
- The session cards (grep the index for `EVENT_WINDOW`, `LANDING_WINDOW`, "100 ms", "150 ms", "one chord of lag") for the user's words on those numbers.

## F5 (what the player and frame picker decide while the game runs)

- Main: `tools/ch_mcp/kit_tools.py` lines 400-835 and 905-1752; `tools/ch_mcp/game_tools.py` lines 540-1225 and 1390-1953; `tools/ch_mcp/bot_run.py` beyond the cap; `tools/ch_mcp/agent/kit.ts` beyond the play and press handlers.
- Main: `tools/ch_probe/experiments/stall_harness.py`, `edge_probe.py` and `overlay_logs.py` where they call `play_chords`.
- The history of `START_LEAD_MS = 150`, `STALL_S = 5.0` and `JUMP_BACK_S = 1.0` before ae03930c1 (`git log -S`), for a user's words.
- The 2026-11-08 player audit's `ledger.md` and `exits.md`, for earlier row ids on F5-main-02, -04, -05 and -11.
- Branch: whether two chords can be timed from one end read; `kit_tools.py` `entries_for` and the kit agent's `retime_message` path; whether later groups keep their order once their aims all move to the floor.
