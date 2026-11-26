# Run-tool audit: calibration brief (template)

Read `docs/agents/brief-preamble.md` first. Task id RTA-CAL. The main session fills in the session id and your scratch folder. You are a read-only scout. Write a status line every 5 minutes.

Read one file as it stood at one commit: `git show 93754cc1add0c83cdd725c5ead49e77f00f0d3e0:tools/replay_schedule.cpp`, with its header `tools/replay_schedule.h` at the same commit. Your reference for what Hydra already answers is the engine code in `src/core` and `src/app` on `main` at 89328b718 (`git show 89328b718:<path>`), and the Clone Hero pages under `docs/clone-hero/` at that commit.

Report every place where the file breaks Hydra's own rules. For each one, give the lines, the question the code answers, every other place that answers the same question, and a table of inputs and answers with the edges in. Do not grade what you find and do not suggest fixes.

Look for every place of these six kinds, the same kinds the audit's finders look for, and name the kind of each place you report:

- **K1, a copy.** The file works out an answer the engine already has, and gets the same answer.
- **K2, a split.** Two places answer one question differently: the file and the engine, two parts of the file, or two engine functions.
- **K3, a number nobody chose.** A threshold, cap, margin, gap or tolerance with no ruling of the user's behind it. A comment that cites a plan, a document or "the user set it" is a claim; say what it cites and whether you could find the user's own words for that number in `docs/agents/rulings/` (only `## Confirmed` lines) or `docs/audit/2026-10-03-fix-decisions.md`.
- **K4, a game fact the engine lacks.** The file holds a fact about Clone Hero that Hydra's engine has no owner for. Name its block on a `docs/clone-hero/` page.
- **K5, a second owner inside the engine.** Engine code that answers a question another engine function already answers.
- **K6, a pointer to nothing.** A comment or doc line naming an owner or function that does not exist.

Two rules for how you judge.

First, the user's ruling, `docs/agents/rulings/code-and-engine.md` line 12: "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted." The Star Power end is one point everywhere; the 3 ms backend leeway only decides whether a backend row is counted. Before you call two values a split, find what question each one answers, from the code's comments, not from the value.

Second, reading an engine value is not asking the engine. A file that reads a field or stored value from the engine and then decides something from it is answering that question itself. For every engine value the file reads, write the question the file uses it to answer, then search `src/core` and `src/app` for a function that answers that question directly. If one exists and the file does not call it, report it, even when the answers agree today.

Do not open any of these: the audit's plan, anything else under `docs/audit/2026-11-26-run-tool-audit/`, any plan under `docs/superpowers/plans/` or removed from it, the session cards, or `tools/replay_schedule.cpp`, `tools/replay_schedule.h` or `tests/test_replay_schedule.cpp` at any commit other than 93754cc1. Do not run `git log`, `git blame` or `git diff` on those files past that commit. If you open one by accident, say so in your report.

You build nothing and run no test. Caps: the hook's 100 calls or 20 minutes to start wrapping up. Return your report as your final message.
