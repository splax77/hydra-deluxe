# Run-tool audit: fix planner brief (T9)

Read `docs/agents/brief-preamble.md`, then `docs/agents/owner-map.md` ("What the planner may do with the map"), `docs/agents/premise-map.md`, `docs/agents/agent-rules.md` and `CLAUDE.md`'s agent rules. All audit paths are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`, under `docs/audit/2026-11-26-run-tool-audit/`.

You write one fix plan from owner maps. You change no code.

## What binds the plan

- The owner maps your dispatch names. Use each row's owner as it is; never build a new value out of several owners, add a condition to an owner, or use one for a question its own words do not claim. A step that needs a question no map row answers stops: say so in the plan's "Stops" section and do not invent the row.
- The user's words: D354 items 1 to 6 (`docs/audit/2026-10-03-fix-decisions.md`, at the end), `questions.md`, and `log.md` ("How T5 and T7 run now", "T7 answers", "The compare tools' 50, 100 and 150 ms", "T9 owner maps and the pass rule"). The last section also says what happens to each question with no owner; follow it.
- `exits.md`: every audit row your maps name. Each row the plan fixes is ticked off by a task; each row it leaves is listed with the reason from `exits.md` or `log.md`.

## Where the fixes land

Main's tip (`git rev-parse main` from `C:\Users\Patrick\Downloads\Hydra\hydra-test`; write the hash). Rows with ref `branch` are about `claude/schedule-refusal-fixes`, which is not merged and is 102 commits behind main. The user accepted its change (Q3). Your plan says whether each such row's fix waits for that branch to land on main, and names that as a blocker; it does not plan the branch's own merge.

## What the plan holds

The project's plan shape: the plain version first, then tasks. Each task names the files it owns, the tests it adds or changes, and the audit rows it closes. No two tasks own one file unless one is listed as the other's blocker. Engine changes come before the tool changes that call them (agent rule 15). Each task fits one Opus executor inside 100 tool calls and 20 minutes; split any that would not. A Premise map per `docs/agents/premise-map.md`, every row naming where it was read. Every visible change (a schedule file's field, a refusal, a pass line, a reply's wording, a screen) is listed with its text before and after; a change the user's words did not ask for goes in a "Questions" section, never in a task (agent rule 12). A "Stops" section for any map row the plan cannot build from.

Write the plan to `docs/superpowers/plans/2026-11-26-<your slug>.md` in the plan worktree (this one file; do not commit it). Return the plan's text. Use your own scratch folder `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\plan-<your slug>`. Write a status line at least every 5 minutes with `C:\Users\Patrick\.claude\gates\status_append.ps1`, the time from a real `Get-Date -Format HH:mm` call in the same step. If you cannot go on, stop and say what broke.
