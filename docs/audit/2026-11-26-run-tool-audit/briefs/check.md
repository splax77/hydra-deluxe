# Run-tool audit: closure checker brief (T6)

Read `docs/agents/brief-preamble.md`, then `briefs/common.md`, then the plan's "The four exits" (`docs/superpowers/plans/2026-11-26-run-tool-audit.md`) and `log.md`'s section "How T5 and T7 run now". All paths are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`, under `docs/audit/2026-11-26-run-tool-audit/` unless they say otherwise.

Your dispatch names a batch of ledger row ids. Each row closes with no fix: its line in `exits.md` is exit 3 (covered by a ruling), exit 4 (does not hold, or out of scope), or exit 5 with `no change` (the main session judged the homes answer different questions, or there is one home). You did not find or verify these rows; check them fresh. Another agent's text is a claim, not proof (agent rule 9).

For each row: read its block in `ledger-F<n>.md`, its line in `groups.md` and `exits.md`, and the verifier block it cites in `reports/verify-V<nn>.md`. Then read the code yourself with `git show <ref>:<path>` from `C:\Users\Patrick\Downloads\Hydra\hydra-test`: main is f70b623ac, the branch is a1f07c97; for a row marked "(tip)" in `groups.md` or listed as changed in `tip-recheck.md`, read main's tip 59ad0c38b as well.

Give one verdict per row:

- **PASS**: the closure is right. For exit 3, the quoted words are in the cited file word for word, under `## Confirmed` in `docs/agents/rulings/`, they name both sides, and they back today's code. For exit 4, the verifier's "does not hold" or "out of scope" stands on the code and the user's scope words in `log.md`. For `no change`, each home's question is named from the code's own comments or history, they are different questions (or there is truly one home), and no input you can find gives two answers to one question.
- **FIX**: the row names a real problem whose fix is plain: a ruling or the user's words say the code is wrong (say which words), or one home should call an engine owner the row names. It moves to the fix plan.
- **REOPEN**: the closure does not hold and the fix is not plain: two homes answer one question differently with no words of the user's settling it. Name the input and both answers.
- **GONE**: the code the row describes is no longer there at the ref it names.

Before you write "no ruling found", search `docs/agents/rulings/`, `docs/audit/2026-10-03-fix-decisions.md` and the session cards (`docs/sessions/`, grep the index and the cards). One sentence of reason per verdict, with file:line.

Write `reports/check-<batch>.md` (this one file; do not commit it), one line per row: `<row id> | <verdict> | <reason>`, then the count per verdict, which must equal the rows in your batch. Return the same text. Use your own scratch folder `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\<batch>`. Write a status line at least every 5 minutes with `C:\Users\Patrick\.claude\gates\status_append.ps1`, the time from a real `Get-Date -Format HH:mm` call in the same step. If you cannot go on, stop and say what broke.

## Batches

| Batch | Rows |
|---|---|
| C01 | L-F1-001, L-F1-002, L-F1-005, L-F1-010, L-F1-011, L-F1-018, L-F1-019, L-F1-020, L-F1-021, L-F1-022, L-F1-023, L-F1-024 |
| C02 | L-F1-027, L-F1-031, L-F1-032, L-F1-033, L-F1-037, L-F1-038, L-F1-042, L-F1-043, L-F1-044, L-F1-046, L-F1-047, L-F1-049 |
| C03 | L-F1-050, L-F1-055, L-F1-057, L-F1-060, L-F1-061, L-F2-005, L-F2-010, L-F2-011, L-F2-012, L-F2-013, L-F2-014, L-F2-017 |
| C04 | L-F2-020, L-F2-021, L-F2-029, L-F2-030, L-F2-032, L-F2-033, L-F2-037, L-F2-038, L-F2-039, L-F2-040, L-F2-042, L-F2-045 |
| C05 | L-F2-046, L-F3-013, L-F3-014, L-F3-015, L-F3-016, L-F3-017, L-F3-023, L-F3-024, L-F3-028, L-F3-042, L-F3-043, L-F3-044 |
| C06 | L-F3-045, L-F3-048, L-F3-049, L-F3-050, L-F3-052, L-F4-003, L-F4-004, L-F4-008, L-F4-009, L-F4-010, L-F4-015, L-F4-016 |
| C07 | L-F4-020, L-F4-026, L-F4-029, L-F4-032, L-F4-034, L-F4-035, L-F4-036, L-F4-037, L-F5-017, L-F5-022, L-F5-045, L-F5-050 |
| C08 | L-F5-051, L-F5-052, L-F5-056, L-F5-057, L-F5-058, L-F5-060, L-F5-062, L-F5-063, L-F5-065, L-F5-066, L-F5-067, L-F5-068 |

96 rows in all.
