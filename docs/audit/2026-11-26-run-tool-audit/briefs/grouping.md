# Run-tool audit: grouping brief (T5)

Read `docs/agents/brief-preamble.md`, then `briefs/common.md`, then `log.md`'s section "How T5 and T7 run now (the user, 2026-11-26)". All paths are in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\run-tool-audit-plan`, under `docs/audit/2026-11-26-run-tool-audit/`.

The user's words, which this brief carries out: "find a way to group it into less than 10 questions. then, for each of those 10, only bring me the highest priority items that would change a value a user would see. otherwise, proceed with your recommendation."

You read the five ledgers, `ledger-F1.md` to `ledger-F5.md`, whole. You read code only to settle a row's "visible" field, with `git show f70b623ac:<path>` or `git show a1f07c97:<path>` from `C:\Users\Patrick\Downloads\Hydra\hydra-test`. You write one file and pick no exit; the main session does.

## 1. Groups

Make at most 9 groups. A group is one question in game words, such as "where a Star Power activation ends" or "how a squeeze's timing is shared between its two presses", never a file or a language. Put every ledger row in exactly one group. A side note or doc line goes in the group of the question it is about.

## 2. One line per row

For each row, one line:

`<row id> | <group> | visible: <what> | rec: <recommendation> | why: <one sentence>`

**visible** says what a person would see change if the row were fixed, in the most visible of these, highest first:

1. `screen` — a number or word on a Hydra screen, or a score Hydra reports.
2. `run outcome` — whether a run passes or fails a compare check, whether a chart or chord is refused, or where a press lands in the game so its score can change.
3. `message` — only the wording of a reply, refusal or report line.
4. `none` — nothing anyone sees changes, because the homes give the same answer on every input shown ("Differ at: none shown"), or the row is a doc or comment only.

Name the screen, file key, pass line or message. If the row's "Differ at" says the homes disagree but no chart has been shown to reach that input (its "Open" says a run is needed), write `visible: <level>, unshown` and keep the level.

**rec** is one of these, never a new rule or number:
- `call <engine owner>`: the tool asks the named existing function instead of its own copy. The owner must be named in the row's Homes or Words.
- `carry out <engine value>`: the engine has the value; the tool needs it in the file it reads (agent rule 15).
- `owner map`: no engine owner answers it; the fix plan's Owner map scout settles where it lives.
- `fix doc`: a stale doc line, comment or pointer, fixed to match the code.
- `ruling applies <file:line>`: a line under `## Confirmed` in `docs/agents/rulings/` already names both sides; quote it.
- `no change`: the two homes answer different questions, each named from the code's comments in the row. Say both in the why.
- `out of scope`: the row's verdict is out of scope.
- `drop`: the row's verdict is "does not hold".

## 3. What goes to the user

For each group, list the rows to bring to the user: only rows with `visible` at `screen` or `run outcome`, at most three per group, highest first (screen before run outcome; shown before unshown; a row that breaks a `## Confirmed` ruling first of all). For each, write the two sides with their real values and the input where they differ, as the row gives them. A group with no such row says "nothing to ask".

Every other row takes its `rec`. A row at `screen` or `run outcome` that is not in the top three still goes on the group's list as "also visible", so the main session can see what it left out.

## What you write

Write `groups.md` in the audit folder (do not commit it), and return the same text. Start with the group list (name, question, row count). Then section 3 per group. Then the per-row lines, in ledger order. End with counts: rows read per ledger, rows placed, and rows per `visible` level. Every row id in the five ledgers appears exactly once in the per-row lines; check by count before you hand back.

Use your own scratch folder `C:\Users\Patrick\AppData\Local\Temp\claude\11768ad03ed967d9\75aa6e2a-9bbd-496d-9cef-5c37805af1e6\scratchpad\grouping`. Write a status line at least every 5 minutes with `C:\Users\Patrick\.claude\gates\status_append.ps1`, the time from a real `Get-Date -Format HH:mm` call in the same step. If you cannot go on, stop and say what broke.
