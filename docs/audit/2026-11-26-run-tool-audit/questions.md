# Run-tool audit: questions (T7)

Three rows-groups reached the user under the rule in `log.md`, "How T5 and T7 run now". Every other row took the main session's recommendation (`exits.md`, exit 5).

## Q1: a skipped fill with nothing to send (rows L-F5-048, L-F5-027, L-F5-028, L-F5-049)

First asked with `testdata/input/test_path_reduction` (path 0, chord 3, one declined Green at 8,000 ms). The user, typed: "i dont care if something fails on a fake chart you invented. give me a real example on a real chart and ill decide."

Asked again on a real chart: Hail The Sun – Discography (2025), Pro Drums Expert, 5000% (`hydra-data\ch-mcp-runs\2026-11-26\speed-run-plain\schedule-hydra.json`). The path skips 12 fills whose only gem is the activation note; the first is chord 12846 at 46,336 ms, one Red, `declined: true`, `kept_gems: []`. `hydra_replay schedule` writes a press with `"gems": []` for each (`kept_gems` at `tools/replay_schedule.cpp:80-87`, one empty group from `press_groups`). The keys route skips it (`play_chart.py:937`, `sends = not (chord.declined and not chord.lanes)`). The kit route passes an empty element list (`kit_tools.play_entry`), and the agent's `readEntry` fails with "needs a list of elements" (`press_schedule.ts:376-378`). That run played only because `make_plain_schedule.py` in its run folder dropped all 12 by hand.

Answer: the user chose "Stop writing it (Recommended)": `hydra_replay` writes no press for a skipped fill with no gem left; the chord row still says declined.

## Q2: which frame the kit agent sends a press on (rows L-F5-003, L-F5-004, L-F5-005)

Asked: the filed ruling `docs/agents/rulings/clone-hero.md:21` ("Fire at the schedule time (Recommended)", 2026-11-12) against the kit agent's pick since aa21971da (2026-11-22), the frame whose predicted judge time, clock plus two measured steps, is nearest the press's time. The user, typed: "what does the game's code say should happen? i care that runs are working, not that an answer i made in response to your guess is followed".

The game's code, from `docs/clone-hero/07-internals.md`: IN-93 (Proven in a live run, with the listing `code/6142/baseplayer_update_20A1B0.asm` lines 152-155) and IN-95 (Proven in a live run, LS-F1a). A press written as `GameManager.Update` returns is first read at the next frame's first engine call and judged against that next frame's `songTime`; the engine clock the agent reads in the hook holds the frame before's `songTime`. So the judge lands about two frame steps after the clock read, which is what `JUDGE_FRAMES = 2` predicts. Firing when the clock reaches the press's time would put the judge about two frames late.

Outcome: today's code stays, by the game's code and the user's words that working runs are what matter. Exit 5. The filed line at `clone-hero.md:21` reads against the code; only the user can file a replacement.

## Q3: the branch's removed refusals for a squeeze anchor's lead (rows L-F1-028, L-F1-040)

Asked: the schedule branch removes three refusals main makes (a lead crossing a tempo or time-signature change, a lead below zero, a read end past its steady span) and places those presses with `core::end_at_lead_ms`. No test chart reaches it. The leftover `feasible` flag still uses the one-tempo `squeeze_window_ends`.

Answer: the user chose "Accept (Recommended)". The fix plan makes `feasible` ask the same owner as the rooms.
