# Run-tool audit: ledger writer brief (T5)

Read `docs/agents/brief-preamble.md` first. All paths below are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`, under `docs/audit/2026-11-26-run-tool-audit/`.

You copy facts from reports into ledger rows. You read no code, judge nothing, and pick no exit. The main session picks every exit from your rows. Where a verifier corrected a finder, the verifier's text wins: write what the verifier says is true, never the finder's wrong version.

Your dispatch names your family (F1 to F5), the finder reports and the verifier reports to read. Read all of them whole.

## What a row is

One row per candidate id, one row per split inside it, and one row per side note. A split row is any line a verifier lists as a split (including splits a verifier added that the finder missed, and "outside the batch" items in your family). A split the verifier says does not hold still gets its row, with that verdict. Items a verifier marked "out of scope" get a row with verdict "out of scope".

Row ids run `L-<family>-001`, `L-<family>-002`, … in the order you write them. Keep each candidate's split rows straight after its own row.

## Row shape

Each row is a block in exactly this shape, every field present, `none` where there is nothing:

```
### L-F1-001
- Source: <candidate id, or "<candidate id> split <n>", or "<report> side note <n>">, verifier <Vnn>
- Ref: main | branch | both
- Kind: <K1..K6 as the verifier left it, or as the finder gave it if the verifier did not change it>
- Verdict: holds | holds with changes | does not hold | out of scope
- What: <one plain sentence: what the tool does and what it should ask instead, or what two places disagree on>
- Homes: <each home as file:line at its ref, from the verifier>
- Differ at: <the input where the homes give different answers, and what each gives; "none shown" if the verifier found none>
- Changes: <what the verifier corrected in the finder's text, or none>
- Words: <every user quote, ruling, D-number or card the verifier checked for this row: the file:line, whether it is under `## Confirmed` in `docs/agents/rulings/`, and what it covers in the verifier's words; or none>
- Open: <each "open: needs <run>" the verifier wrote, or none>
- Engine pay home: yes if any engine home is in `src/core/backend_value.h`, `src/core/scoring.*`, `src/core/replay.*`, `src/core/model.*` or `src/search/`; otherwise no
```

Copy file names, line numbers, quotes and values exactly as the verifier wrote them. Do not reword a quote.

## What you write

Write `ledger-<family>.md` in the audit folder (this one file is allowed; do not commit it). Start it with a line giving the row count and the count of candidate ids it covers. Return the same text as your final message.

Before you hand back, check: every candidate id of your family appears as the Source of exactly one main row, and every side note of your family's finder reports has a row. List any id you could not place.

Use your own scratch folder under `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\<your family>-ledger`. Write a status line at least every 5 minutes with `C:\Users\Patrick\.claude\gates\status_append.ps1`, taking the time from a real `Get-Date -Format HH:mm` call in the same step. If you cannot go on, stop and say what broke.

## Families

| Family | Finder reports | Verifier reports | Candidate ids |
|---|---|---|---|
| F1 | F1-main, F1-branch, F1-wave2 | verify-V01, V02, V03, V04 | F1-main-01..10, F1-branch-01..11, F1-wave2-01..09 (30) |
| F2 | F2-main, F2-branch, F2-wave2 | verify-V04, V05, V06 | F2-main-01..05, F2-branch-01..06, F2-wave2-01..06 (17) |
| F3 | F3-main, F3-branch, F3-wave2 | verify-V06, V07, V08 | F3-main-01..04, F3-branch-01..07, F3-wave2-01..04 (15) |
| F4 | F4-main, F4-wave2 | verify-V08, V09, V10 | F4-main-01..11, F4-wave2-01..05 (16) |
| F5 | F5-main, F5-branch, F5-wave2 | verify-V10, V11, V12, V13 | F5-main-01..11, F5-branch-01..04, F5-wave2-01..08 (23) |

A verifier report covers several families; take only your family's blocks from it.
