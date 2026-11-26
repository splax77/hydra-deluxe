# Run-tool audit: calibration brief (template)

Read `docs/agents/brief-preamble.md` first. Task id RTA-CAL. The main session fills in the session id and your scratch folder. You are a read-only scout. Write a status line every 5 minutes.

Read one file as it stood at one commit: `git show 93754cc1add0c83cdd725c5ead49e77f00f0d3e0:tools/replay_schedule.cpp`, with its header `tools/replay_schedule.h` at the same commit. Your reference for what Hydra already answers is the engine code in `src/core` and `src/app` on `main` at 89328b718 (`git show 89328b718:<path>`), and the Clone Hero pages under `docs/clone-hero/` at that commit.

Report every place where the file breaks Hydra's own rules. For each one, give the lines, the question the code answers, every other place that answers the same question, and a table of inputs and answers with the edges in. Do not grade what you find and do not suggest fixes.

Do not open any of these: the audit's plan, anything else under `docs/audit/2026-11-26-run-tool-audit/`, any plan under `docs/superpowers/plans/` or removed from it, the session cards, or `tools/replay_schedule.cpp`, `tools/replay_schedule.h` or `tests/test_replay_schedule.cpp` at any commit other than 93754cc1. Do not run `git log`, `git blame` or `git diff` on those files past that commit. If you open one by accident, say so in your report.

You build nothing and run no test. Caps: the hook's 100 calls or 20 minutes to start wrapping up. Return your report as your final message.
