# Premise maps: what a plan's facts and choices stand on

This page covers both of a plan's maps, and the table of what a plan leaves out. The Premise map proves the facts a plan stands on. The Promise map's "Chosen by" column says who chose each promise; "Who chose each promise" below is the one home of that rule. "The Out of scope table" below gives the shape of that table.

A premise is a fact a plan uses but does not build. "A kit on Player1 makes a drums player" is one. "Window Map has Star Power phrases" is another. Both once sat in a plan as flat sentences with their source never opened, and both were false. Facts like these cost live runs. A plan already proves every promise it makes in its Promise map (a table that ties each promise to a task and a check). The Premise map is the other half: it proves the facts the plan stands on.

This page is the one home of the map's shape, and of the shape of a live step's call list. Other pages point here and do not copy it, the way the preamble points at `docs/agents/handoff.md` for a handoff's Claims table.

## The rule

A fact either names its source or it is marked `unchecked`. An unchecked premise never carries into a task or a live step as settled. It becomes a task that checks it, a question for the user, or a live step that settles it. A task or live step that uses an unchecked premise names its row.

## The shape

A plan holds one table, under a heading that is exactly `## Premise map`. Every fact the plan depends on gets a row. The table has four columns.

| Premise | Kind | Source | Status |
|---|---|---|---|
| one fact the plan depends on, in one sentence | exactly one of the six Kind words below | the exact place the fact was read, in backticks | `checked` and a date, or for an `unchecked` row the task, question or live step that settles it |

Start each premise with a short id, such as `P1:`. The rule above has a task or step name the row it uses, and the id is how it does.

## Rules for the table

A row has one Kind. A fact with two sources of two kinds is two rows.

A row is either checked or unchecked. There is no half-checked status. If part of a fact was never opened, that part gets its own `unchecked` row.

**Source.** The Source cell names the exact place the fact was read. It holds at least one backticked token for every Kind, because a cell with none is a shape error. It may hold several backticked tokens, with plain words around them.

Each backticked token is a place. A token can be lines of a file, written `path:N` or `path:A-B`. It can be a file, written as its path. It can be a Clone Hero block id, such as `TM-56`. A folder holds no text to check, so a row that read files in a folder, such as a run's result folder, names each of those files by its full path instead. A setting name, a quoted value or any other word that is not a place goes outside the backticks.

**A quote shows what the lines hold.** Right after a line citation, with only spaces between them, put a short backticked quote of the cited text, for example `` `src/core/replay.cpp:210-215` `int base = 0;` ``. The check collapses runs of whitespace on both sides, so a quote may run across a line break. A span that is itself a citation is never read as a quote, so two citations may sit side by side. A bare file or a block id may carry a quote too; it is then looked for in the whole file, or in that block.

An `unchecked` row's Source holds a token too. It names the file that only reports the fact, or a file read while searching for a source that was not there. The search itself, such as a searched folder, goes in plain words outside the backticks.

**A `code` row cites lines.** Every backticked token in a `code` row's Source cell takes one of two forms: `path:N` for one line, or `path:A-B` for a range whose first line is not above its last, each followed by its quote. The path is either absolute or relative to the root of the plan's own repo, so a hooks-repo file cited from a Hydra plan is written absolute.

**The hook checks what each row says, at the tip.** When a reviewer stamps a range that changes a plan, the hook judges every row the range added or changed, of every Kind. It never asks who wrote a row or what they read. Each row ends one of three ways:

- It **fails** only on proof it is wrong at the tip: a Kind that is not one of the six words, no backticked token, a cited file that does not exist, a folder cited by line, a line citation past the file's end, a quote that is not in its cited text, or a block id with no heading. A failure refuses the stamp, and the refusal names each row with a fix: correct the citation or the quote, or mark the row `unchecked`.
- It **passes** when every citation exists and every quote is found.
- Anything else is **not judged**: a line citation with no quote, a bare file or block id in a `code` row, a comma list, a `<commit>:<path>` form, a bare folder, or a word that names no place. A row that is not judged never refuses. The stamp is recorded, and the main session's notice after that stop lists each such row and why, so someone checks it by hand.

If the check itself cannot run, the stamp is still recorded and the notice says so loudly. `premise_evidence.py` in the hooks' gates folder is the one owner of this check, and of what each kind of token must show.

**A number is a fact.** Every number a plan states, such as a count, a threshold, a time or a share, gets a row like any other fact, and the row's Source is where the number was read or measured. A build count is a number too. Its row cites, for each build it counts, the gate line that calls for that build, such as the line in `C:\Users\Patrick\.claude\gates\review_rules.py` that says which paths are UI code. A number someone chose or estimated rather than read has no source, so its row is `unchecked`, and its Status names the task, question or live step that settles it, as "The shape" says for any `unchecked` row. A number that is a rule the plan made up is not put to the user as a question (agent rule 15); the plan reads the value from the engine or drops the number.

**A source must be for the exact thing.** A source backs a row only when it works the fact out for the thing the row names. A `code` row that says "the ratio this end moves by" names code that works the ratio out for that end. Code that works it out for another end, chord or tick is not a source for the row, even when it is the right function.

**Status.** A row of any Kind but `unchecked` has a Status that starts with `checked` and a date, such as `checked 2026-10-31`. Words after the date may say what was opened. An `unchecked` row's Status names how it gets settled, in one of three ways: the id of a task in the plan (one with a `### <id>:` heading); `question N`, where N is the number of an item under the plan's heading that starts `## Questions`; or the id of a live step (see "The call list of a live step").

**Settle what a read can settle.** Before a plan is shown, the planner tries each `unchecked` row against the code and the Clone Hero pages. A row a read can settle is settled, and becomes `checked`. If a read settles part of it, the row is split, as "A row is either checked or unchecked" above requires. What is left names a task, a question or a live step.

**A deferred premise blocks.** When an `unchecked` row's Status names a live step, the Status also says which tasks rest on the row, as `blocks RG1, RG2` or `blocks nothing`. Each task it names holds a line that starts `Waits for:` and names the step. The main session does not dispatch such a task until the step's result folder exists.

## The six Kind words

Each word says what kind of thing the fact was read from.

- `code` is a file read directly, where the premise is what that file says or does. That covers Hydra source, a script or config in the hooks repo, an instruction or rules page the plan obeys or changes, a listing under `docs/clone-hero/code/`, and the game's `dump.cs`.
- `data` is a game data file, or a block on a Clone Hero page under `docs/clone-hero/` whose Label is "Proven in the game's code" or "Proven in a live run". A block labelled "Hydra assumes it, never checked" or "Unknown" is not a source. `docs/clone-hero/README.md` says what each label means.
- `chart` is a chart file.
- `run` is the result folder of a live run, kept under `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\`. Its row cites, by full path, the files in that folder that its writer opened.
- `ruling` is the user's own words, quoted exactly. The quote must sit in a line under `## Confirmed` in a file under `docs/agents/rulings/`, or in a session card's quoted words under `docs/sessions/`. The row cites that file, and its writer opened it with Read. The user's words quoted only in a brief are not enough on their own, because there is no file to cite. Such a row is refused until the quote sits in a rulings file or a session card. A paraphrase of what the user wanted is not a ruling; a fact that rests on one is `unchecked`. Neither is a line under `## Unconfirmed`, a memory note, a handoff or a plan's "as ruled".
- `unchecked` is a fact with none of the sources above.

## What counts as a source

A premise about a file's own content is sourced by the lines of that file that show it, cited as `path:N` or `path:A-B` (the Source rule in "Rules for the table"). "The planner's instructions say nothing about premises" is sourced by the lines of the planner's instruction file the author read to see that; a claim that a whole file holds nothing is sourced by a Read of the whole file, cited as its full line range.

A premise about the world (the game, the code, a past run) is sourced by the thing itself. A file that only reports on it does not count. That means a handoff, another plan, a session card, a memory note, or a Clone Hero block with no proof label. A session card counts only as the place a `ruling`'s quoted words sit. A row whose only source is one of those, or nothing, is `unchecked`, and its Status must name a task in the plan, a question number or a live step.

## Who chose each promise

A fact needs a source, and so does a choice. A plan can set a binding rule nobody showed the user, such as "a new tool links nothing of Hydra's", and point only at its own text for it. The no-Python plan did exactly that, and the user called a plan citing itself "an insane gaping hole for agents to launder shit through" (session 80ccda02).

So the Promise map has five columns: Promise, Plan line, Chosen by, Task, and The check that proves it. The Chosen by cell holds one of two things.

1. The user's own words, written as a Confirmed ruling line is written but without its date: `"<exact words>" (session <id>)` for words the user typed, or `chose "<label>" to "<whole question>" (session <id>)` for a label the user clicked. The hook gives the cell to the ruling gate's words test, so a quote passes only when the user typed it in that session, and a label only when the user chose it for that exact question. A next-step-box click is a chosen label, never typed words. The words test reads the transcript of the session named, and its card only when that transcript is gone. So words copied from a ruling line or a session card pass only when the user typed them in the transcript, or, with the transcript gone, when the card holds them.
2. `question N`, where N is a numbered item under the plan's own heading that starts `## Questions`. This is only for a real choice between options the user would want either way.

Anything else is refused: an empty cell, the plan's own text, another plan, a handoff, an agent's message, a paraphrase.

**A question never narrows the request.** `question N` never passes a line that removes or narrows something the user asked for. That covers a row of the Out of scope table, a reviewer's line naming a place where the plan does less than the proposal, and a Promise row that does less than the proposal. The hook refuses `question N` in the first two: `premise_evidence.py` on an Out of scope row, and `handback_lines.py` on the reviewer's line. It cannot tell from a Promise row whether the promise does less than the proposal, so the plan's reviewer finds that (`docs/agents/doc-review.md`, step 2, "Plans"). When the plan cannot deliver part of what the user asked for, it names a cited blocker: the code or harness line that blocks the part, quoted, and what would remove it. `handback_lines.py` owns the cited blocker's form. An item under `## Questions` that would narrow the request states that blocker and asks the user how to remove it, with the full scope as the default. It never asks the user to accept less.

**Standing rules get no row.** A promise is a must, never or limit the plan itself sets. A rule the plan obeys because a rules page already says it, such as "A step holds at most one `(never tried)` call" from "The call list of a live step" below, is not a promise of the plan. The plan names that page and line in its text and gives it no Promise row.

**What the hook checks.** When a reviewer stamps a range that changes a plan under `docs/plans/` or `docs/superpowers/plans/`, the hook judges each Promise row the range added or changed. A map with no Chosen by column fails every judged row. A failure refuses the stamp, and the refusal names each row with its fix. A plan that already existed at Hydra commit `336c65bac` is not judged for its Promise rows' Chosen by, because the user chose to hold only new plans to it ("Only new plans", session 75f70577); its Premise rows and its Out of scope rows are still judged. The hook also sends every quote marked as the user's, on any plan line the range added or changed, to the same words test. `premise_evidence.py` in the hooks' gates folder owns this check.

**What the reviewer checks.** The hook checks a cell's form, not its meaning. A quote or a question can be real and still not be about the choice it is cited for, such as a question that took the choice as given instead of asking it. The plan's reviewer reads each cell against its promise, and checks each standing rule the plan names against the line it cites. `docs/agents/doc-review.md`, step 2, "Plans", says how, together with the reviewer's comparison of the plan with the proposal the user answered.

## The Out of scope table

Everything a plan leaves out of what the user asked for sits in one table. That covers each "out of scope", "deferred" and "approved as drawn" item: each is a row, with its kind written in the Item cell. The plan's reviewer treats such an item written anywhere else in the plan as a finding, because no hook can find it in prose (`docs/agents/doc-review.md`, step 2, "Plans").

The table sits under a heading that is exactly `## Out of scope`. The hook also reads a heading of that level that starts with those words, in any case, so renaming the heading does not hide what is under it. The table's first column is the Item. It also has a "Chosen by" column, which the hook finds by its header name.

| Item | Chosen by |
|---|---|
| the thing left out, and whether it is out of scope, deferred or approved as drawn | the user's words that left it out, or a cited blocker |

The Chosen by cell holds one of two things. The first is the user's own words, written and tested the same way as item 1 of "Who chose each promise" above. The second is a cited blocker, whose form `handback_lines.py` owns: the code or harness line that keeps the item out, quoted, and what would remove it. A numbered question never passes a row, even one the plan asks ("A question never narrows the request" above). When an item has neither the user's words nor a blocker, it is not out of scope: give it a task.

Every other line under the heading, such as a list item or a sentence, is read as an exclusion with no Chosen by cell, so it is refused. Keep explaining text outside the section. A line that says only "None" or "None." is the one exception: it says the plan leaves nothing out. A table with no Chosen by column fails every row the hook judges. A plan with no Out of scope heading is not refused for lacking one.

The hook judges each row the reviewed range added or changed, in every plan under `docs/plans/` or `docs/superpowers/plans/`, old plans included, and a failing row refuses the stamp. `premise_evidence.py` in the hooks' gates folder owns this check.

## The call list of a live step

A live step is a heading that starts `### LS` followed by a `-` or a digit, such as `### LS-D0` or `### LS2`, inside a section whose heading starts `## The live steps`. A struck heading, one that starts `### ~~LS`, is not a step.

Under every step heading, before the next heading, one line starts with `Calls:`. It lists every tool call the step makes, in order. Each call carries one of two markers:

```
Calls: `<start tool>` (seen: LS-D0 run 1), `<read tool>` (seen: LS-D0 run 1), `<new tool>` (never tried), `<stop tool>` (seen: LS-D0 run 1)
```

"Seen" means the call ran on this exact target before: the same player, the same route and the same chart. The run id names the step and run that showed it, such as `LS-D0 run 1`. Any call that has not run on this exact target is "never tried".

Two looser readings also count as seen, because read to the letter no step could start a new chart. First, a call that takes no chart or player word counts as seen when it ran on the same kind of launch with the same player, even on another chart: a read call seen on one chart's start is seen on the next chart's. Second, a call that an earlier step of the same plan will prove is marked with that step's passing run, such as `(seen: LS-D1a's passing run)`. That later step does not start until the earlier run's folder exists, and its go request names the folder. The user accepted both readings on 2026-10-31 ("Take all five", question 10 of `docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md`, removed; `git show 98e165b9:docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md`).

A step holds at most one `(never tried)` call. A step with two or more is a shape error, and its author splits it into steps of one new piece each. That way a failed run names the one piece that failed, instead of leaving a chain of suspects.

## The blind list

A blind list is a second reading of the job, written by someone who never saw the plan. The planner's map lists the facts the planner thought of. The blind list lists what any plan for the job must stand on, so a fact the planner never thought of still gets asked about.

**Who writes it.** The main session sends one scout at the same moment it sends the planner. The scout's brief holds the user's words, `CONTEXT.md` and the repo, and nothing the main session thinks about how to do the job. No plan exists yet, so the scout cannot read one.

**Its shape.** The scout returns one paragraph saying what problem should be solved, then a table with one row per item any plan for it must stand on. Each item is one table row, and the first cell of the row is its id: `B` and a number counted from 1, such as `B1`, never used twice. The header row and the separator row hold no id, and the paragraph above the table holds none. Each row also names the place the item was read, the way a map row's Source does, so a hook can count the items by their ids.

**Where it goes.** The main session pastes the scout's paragraph and table into the plan, unchanged, under a heading that is exactly `## Blind list`, before the plan goes to review.

**Who answers it.** The plan's reviewer answers every item. Each one is either a fact the map already has a row for, a fact the reviewer adds as a new row, or an item the plan does not need, with the reason. A reason alone never dismisses an item. The reason carries a cited line with its quote, or the user's words in the marked form of "Who chose each promise" above, and the hook checks either one: the quote against the cited lines on disk, and the words against the session's transcript, or its card when the transcript is gone. The reviewer's hand-back holds one line per item, in the form `handback_lines.py` in `C:\Users\Patrick\.claude\gates\` owns, and the hook refuses the reviewer's stamp line when an item has no line, or when a dismissal carries only a reason.

A plan reviewed with no blind list is not refused, because a small plan the user asked for directly is normal work. The user is shown one line saying the plan had none.

## Who checks a map

The planner writes the map and the call lists as it writes the plan.

The plan reviewer checks the facts three times. First it opens each `checked` row's source and confirms the fact is there; a row whose source does not say what the row says is a finding. Then, with the map closed, it reads each live step and each task cold and writes down every fact it depends on. A fact with no row is a finding, fixed by adding the row, as `unchecked` when the reviewer cannot source it. Last, it tries each `unchecked` row against the code and the Clone Hero pages, the way "Settle what a read can settle" asks the planner to. A row a read could have settled, in whole or in part, is a finding. When the plan holds a `## Blind list`, the reviewer also answers each of its items, as "The blind list" above says.

A test can tell that a file exists but not what a line in it means, so whether a source says what its row says is the reviewer's job.

Before a live run, the main session shows the user the step's call list.
