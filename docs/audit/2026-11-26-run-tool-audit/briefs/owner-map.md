# Run-tool audit: owner map scout brief (T9)

Read `docs/agents/brief-preamble.md`, then `docs/agents/owner-map.md` whole (the map's shape and its two stops), then `briefs/common.md`. All audit paths are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`, under `docs/audit/2026-11-26-run-tool-audit/`.

The audit is done. Its rows that need a fix are your input. You write the owner map a fix planner will build from. You write no plan and no code.

## Your rows

Your dispatch names your families. Your rows are every line of `exits.md` for those families whose exit is:
- exit 2 (answered questions: `questions.md` says what the user chose), or
- exit 5 with a recommendation other than `no change` (`call …`, `carry out …`, `owner map`, `fix doc`, a numbering or wording fix, or a T6 FIX).

Read each row's block in `ledger-F<n>.md`, its line in `groups.md`, and, for rows marked "(tip)" or listed in `tip-recheck.md`, that file's line. The user's words that bind the fix are in `log.md` ("How T5 and T7 run now", "T7 answers", "The compare tools' 50, 100 and 150 ms") and in D354 (`docs/audit/2026-10-03-fix-decisions.md`, at the end of the file).

## What you read the code at

The fix lands on today's main, so read main's tip with `git show main:<path>` from `C:\Users\Patrick\Downloads\Hydra\hydra-test` (run `git rev-parse main` first and write the hash at the top of your map). For a row whose ref is `branch`, also read `claude/schedule-refusal-fixes` (`git rev-parse claude/schedule-refusal-fixes`; write that hash too), because those fixes land on that branch.

## What you write

`owner-map-<your families>.md` in the audit folder (this one file; do not commit it), in the shape `docs/agents/owner-map.md` gives: one row per question in game words, its existing owner at main's tip (file:line and the owner's own words claiming the question), and its Status. Group the audit rows under the question they share; several audit rows usually share one question. Name every audit row id under its question, so the planner can tick them off. A row the rec calls `fix doc` gets a question too ("what does this comment or page line say?") with the code it must match as the owner.

Follow the two stops in `docs/agents/owner-map.md` exactly: a question with no owner is Status `none` and stops; you write no owner for it. A result that contradicts the user's words in `log.md` or D354 is reported, quoted, and not resolved.

End with: the count of audit rows you placed against the count you were given, every row you could not place and why, and every `none` row. Return the same text.

Use your own scratch folder `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\owner-<your families>`. Write a status line at least every 5 minutes with `C:\Users\Patrick\.claude\gates\status_append.ps1`, the time from a real `Get-Date -Format HH:mm` call in the same step. If you cannot go on, stop and say what broke.
