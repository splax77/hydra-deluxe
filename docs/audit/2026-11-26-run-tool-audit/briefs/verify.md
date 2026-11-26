# Run-tool audit: verifier brief (T4)

Read `docs/agents/brief-preamble.md`, then `briefs/common.md`, then the plan's "The kinds of finding" and "The four exits" sections (`docs/superpowers/plans/2026-11-26-run-tool-audit.md`). All paths are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`. Main is f70b623ac; the branch is a1f07c97 (pinned worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\worktrees\run-tool-audit-branch-pin`). Read code only with `git show <ref>:<path>` or `git grep <pattern> <ref> -- <paths>`, from `C:\Users\Patrick\Downloads\Hydra\hydra-test`.

Your dispatch names your batch: candidate ids, and the reports whose side notes you also take. A candidate's text is in `reports/<family>-<ref or wave2>.md`. The finder that wrote it is another agent; its claims are what you check, not what you trust (agent rule 9).

## What you do for each candidate

1. Find every home it names, at the ref it names, and read the lines yourself. A candidate survives only if you find every home it relies on.
2. For each claimed disagreement, name the input where the homes differ and what each gives. Recompute the finder's table rows from the code; mark any row that does not hold.
3. Mark every claim "by reading" or "proven by" a named run. You run nothing that needs a build, so most are "by reading". A claim only a live game or a run can settle is marked "open: needs <the run>" and never becomes "by reading".
4. List every split the tables show as its own line, even when the candidate was written up as something else.
5. Run the two checks from `common.md` on every K2 and K5: the one-end ruling (the 3 ms backend leeway is not a Star Power end), and "before you call two values a split, find what question each answers" from the code's own comments and history.
6. Where the finder quotes the user or a ruling, find the quote in its file and say whether it is there word for word and what exactly it covers.

Verdict per candidate: **holds** (every home found, the claim as written is true), **holds with changes** (true, but say exactly what in the candidate is wrong or overstated), or **does not hold** (a home is missing, or the claim is false; say why). Do not pick exits and do not suggest fixes.

Side notes: for each side note in the reports your dispatch names, one verdict line the same way.

## What you write

Write `reports/verify-<batch>.md` in the plan worktree (this one file is allowed; do not commit it), and return the same text as your final message. One block per candidate id: verdict, homes found, the input where they differ, splits as separate lines, quote checks, and anything still open. End with the count of verdicts, which must equal the number of ids and side notes in your batch.

Use your own scratch folder under `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\<batch>`. Write a status line every 5 minutes with `gates\status_append.ps1`, with the real time from `Get-Date -Format HH:mm`. The hook warns at 100 calls or 20 minutes and stops you at 150 or 30.

## Batches

| Batch | Candidates | Side notes from |
|---|---|---|
| V01 | F1-main-01 to -08 | F1-main |
| V02 | F1-main-09, -10; F1-branch-01 to -06 | F1-branch |
| V03 | F1-branch-07 to -11; F1-wave2-01 to -03 | F1-wave2 |
| V04 | F1-wave2-04 to -09; F2-main-01, -02 | F2-main |
| V05 | F2-main-03 to -05; F2-branch-01 to -05 | F2-branch |
| V06 | F2-branch-06; F2-wave2-01 to -06; F3-main-01 | F2-wave2, F3-main |
| V07 | F3-main-02 to -04; F3-branch-01 to -05 | F3-branch |
| V08 | F3-branch-06, -07; F3-wave2-01 to -04; F4-main-01, -02 | F3-wave2, F4-main |
| V09 | F4-main-03 to -10 | none |
| V10 | F4-main-11; F4-wave2-01 to -05; F5-main-01, -02 | F4-wave2, F5-main |
| V11 | F5-main-03 to -10 | none |
| V12 | F5-main-11; F5-branch-01 to -04; F5-wave2-01 to -03 | F5-branch, F5-wave2 |
| V13 | F5-wave2-04 to -08 | none |

101 candidates in all (66 from T2's nine reports, 35 from T3's five), counted by id from the report files.
