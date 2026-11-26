# Run-tool audit: finder brief (template, T2)

Read, in this order: `docs/agents/brief-preamble.md`, then `docs/audit/2026-11-26-run-tool-audit/briefs/common.md`, then the plan's sections "The kinds of finding", "The families of questions" and "What finders must read first" in `docs/superpowers/plans/2026-11-26-run-tool-audit.md` (all in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`). Do the reading that section lists before you report, as far as your family needs it, and say which items you read.

Your dispatch names your task id, the session id, your family, your ref and the scout candidate ids for your family.

## What you read

The run tool: the press schedule (`tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tools/replay.cpp`), the player (`tools/ch_probe/experiments/play_chart.py` and what it imports from `tools/ch_probe/` and `tools/ch_probe/experiments/`), the kit agent's frame picker (`tools/ch_mcp/agent/press_schedule.ts`) and the kit tools (`tools/ch_mcp/kit_tools.py`, `bot_run.py`, `game_tools.py`), and the compare tools (`tools/ch_mcp/compare_scorestats.py`, `tools/ch_mcp/sp_tools.py`, `tools/ch_probe/experiments/sp_compare.py`). The engine (`src/core`, `src/app`) is your reference for each question's owner. Out of scope: the launch and menu tools, and grading the tool's tests (read tests only as evidence of what a home answers).

On ref `main`, read the whole tool for your family's questions. On ref `branch`, read only what the branch's own change adds or changes (`git diff f70b623ac...a1f07c97 -- tools src`, three dots), in the pinned worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\run-tool-audit-branch-pin` or with `git show a1f07c97:<path>`.

## What you report

Write your report to `docs/audit/2026-11-26-run-tool-audit/reports/<family>-<ref>.md` in the plan worktree, and do not commit it; the main session commits it. Return the same report as your final message.

For each candidate: an id (`<family>-<ref>-NN`), the ref, the kind (K1 to K6), every home with file and line, the question each home answers in the code's own words (quote the comment or name the commit), and a table of inputs and answers with the edges in. Each split in a table is its own line under the candidate. Mark each claim "by reading" or "proven by" a named run; you run nothing that needs a build, so most will be "by reading".

Then a section "Scout lines": for each scout candidate id your dispatch names, one line saying found (with your candidate id), not found (with where you looked), or not reached. Then "Side notes", with file and line. Then "Homes not reached", if your budget ran out.

Do not grade candidates and do not pick exits.
