# Owner maps: which existing code answers each question

An owner map is a table a scout writes before a plan is written. It lists each question the change touches, in game words, and the code that already answers it. The planner builds only from that table. This page is the one home of the map's shape and of the two stops that go with it. Other pages point here and do not copy it.

## Why it exists

On 2026-11-14 three plans in a row for the Preview's Star Power gauge invented rules the engine already had. Each planner pictured a design first, then searched for a function shaped like it, and wrote its own rule when none matched. The user asked: "so why do planners keep failing to find the rules we already have? why are they inventing their own rules? how can we prevent this in the future?" Then the user approved the fix: "Yes, write them".

The map splits finding from planning. A scout that only finds the owners has no design to bend the search toward. A planner that may only use the map's rows has nothing to invent with.

## When a plan needs one

Every plan that changes what Hydra decides or shows needs an owner map. That covers screens, the engine, scoring, the Path Builder, stored records and tools that report on them. A plan that only moves files, edits docs or changes hooks needs none. The main session decides, and says which in the planner's brief.

## Who writes it

A scout writes it before the planner starts, in its own run. The main session briefs the scout with the user's requirement, in the user's words, and nothing of its own about how to meet it. The scout's job is to find, not to decide. It lists every question the change has to answer, including a question the code shows the change must answer when the user's words do not mention it. Whether a question is in scope is the user's call, never the scout's, so a question that looks out of scope still gets a row. The scout's page, `C:\Users\Patrick\.claude\agents\scout.md`, gives its steps.

The map travels as a file. The scout writes it in its own scratch folder and names that file on a `MAP:` line in its hand-back; `handback_lines.py` in `C:\Users\Patrick\.claude\gates\` owns the line's form. The main session gives that same file, unchanged, to `brief_build.py` with `--owner-map`, and the script copies it whole into the planner's brief as a part of its own. "The stops" says what the hooks check on the way. The planner copies the map into the plan under `## Owner map`.

## The shape

A map has two tables: the owner map itself, and the questions for the user.

The owner map is one table, under a heading that is exactly `## Owner map`, with four columns.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| one question, in game words, such as "where does this squeeze's Star Power end" | the function, field or stored value that answers it, with its file and line, in backticks | the owner's own comment or doc line, quoted, saying what it answers | `found` when one place answers it, in its own words; `split` when two places answer it; `carry out` when the engine works it out but keeps it nowhere readable; `none`, with the search that found nothing; `ask` when the scout cannot tell from the user's words or the code, such as whether the question is in scope or whether an owner really claims it; or `answered`, when the user's own words have settled the row |

Start each question with a short id, such as `O1:`. A plan task names the rows it uses by id. A Status cell starts with its label, and words may follow it, such as `found (a rule in a comment, kept by hand)`.

A question is in game words, never in the shape of a design. "Where does this squeeze's Star Power end" is a question. "Which function returns the tick where payment stops" is a design, because it picks the answer's shape before looking.

The owner's own words are what make a row checkable. If the owner's comment says it answers something else, it is not the owner of this question, however close its name looks. `SPSqueeze::needs_no_timing` (`src/core/model.h`) is the example: its comment says which side of the SP end a note sits on is "not this one".

A question can have only one owner. If two places answer it, the row names both and its Status is `split`. Merging them is the plan's first task (agent rule 15).

A `none` or an `ask` row is a finished answer, not a failed search. A map with several open rows is a better result than a map with the same number of guesses. Only a scout writes `answered`, when it redoes a row after the user has answered that row's question (see "The stops"). The row's "Its own words" cell then holds the user's answer, as their exact words in the marked form: `ruling_rules.py` in the gates folder owns that form, and "Who chose each promise" in `docs/agents/premise-map.md` shows it.

The questions for the user are one table, under a heading that is exactly `## Questions for the user`. It holds one entry for each `none` or `ask` row, and has four columns, in this order:

1. the question, in game words, starting with a short id such as `Q1:`;
2. the user's words it hinges on, in the marked form, or exactly `your words don't mention this`;
3. the code that makes it a real question, as an absolute path with a line or a line range, `<path>:<N or A-B>`, followed by a quote of those lines in backticks;
4. the ids of the rows that wait on it, separated by commas, such as `O11, O12`.

The code column is what keeps a question from being made up. An entry raised from a hunch has no line to cite, so it has no place in the table.

`owner_map.py` in `C:\Users\Patrick\.claude\gates\` is the one owner of how a hook reads these two tables and what it refuses in them. This page gives their shape and does not list its checks.

## The stops

**A row with Status `none` or `ask` stops the work.** The scout reports it as an entry under `## Questions for the user`, and the main session takes it to the user before any plan is written. Nobody writes a new owner for it, because a missing answer to a game question is the user's call, not an agent's. Nobody settles an `ask` row's scope either, for the same reason. The one exception is a value the engine already works out during its search and keeps nowhere a screen can read. There the row names the engine code that works it out, and its Status is `carry out`. The plan then adds a task that carries that same value out, filled by that same engine code.

The gates hold this stop at two points. When a scout hands back, the `percall.py` hook in the gates folder reads the map file its `MAP:` line names and gives it to `owner_map.py`. A map with a problem is refused while the scout still runs, up to the same cap as every other refused hand-back (`HANDBACK_REFUSAL_CAP` in `percall.py`), and it is never recorded. A clean map is recorded by its fingerprint, the SHA-256 of its bytes. Then `brief_build.py` refuses `--owner-map` for a file whose bytes have no such record. For a planner's brief it also refuses a map that still has a `none` or `ask` row, or any entry under `## Questions for the user`, and a reading file that holds a line `## Owner map`, so a map cannot ride in the reading around those checks.

**How a row is cleared.** The main session asks the user each entry's question in a question box. The user's answer lands in the session's user's-words file, which every built brief but a card writer's copies whole. The main session then builds a brief for a fresh scout, with the first map as `--owner-map`. That scout redoes only the rows that waited on the answer, labels each afresh, and hands back a new map file, which goes through the same hand-back check. An entry leaves the map when its rows are redone. Once no row is open and no entry is left, the planner's brief builds.

**Nobody but a scout changes a row.** The main session never relabels a row or edits a map file, even to write the user's answer into it. A map changed by one character after its scout's hand-back has a new fingerprint and no record, so `brief_build.py` refuses it.

The hooks read only the rows a map holds, so they cannot see a question the map left out. The scout's list of every question, the planner's stop below and the reviewer's read with the map closed are what catch that. Whether a plan needs a map at all is still the main session's call ("When a plan needs one"), and a planner's brief built without `--owner-map` is not checked for one.

**A result that contradicts the user's words stops the work.** This holds for the scout, the planner and the plan's reviewer. If the map, the code or the plan's own working leads somewhere the user's words or the handoff say it must not go, the agent stops and returns a report, not a plan. The report quotes the user's words, names what contradicts them, and gives the file and line. A finished plan never carries a list of the ways it contradicts its brief. A reviewer who finds one does not resolve it in passing. It writes no stamp line and says why in its report, quoting the words and naming what contradicts them. With no stamp line nothing is recorded, so the merge stays refused and the reason reaches the user (`docs/agents/derive-once-review.md`, "Output"). The user decides which side is right.

## What the planner may do with the map

The planner uses each row's owner as it is. It never builds a new value out of several owners. It never adds a condition to an owner, and never uses an owner for a question its own words do not claim. If a plan step needs a question the map lacks, the planner stops and returns that question as an entry, in the four columns of `## Questions for the user` above, with the code line that makes it a real question. It does not search and fill the row itself. The main session gives the entry to a fresh scout, and the map that scout hands back goes through "The stops" like any other.

## Who checks it

The plan's reviewer opens each owner and reads its own words against the row's question. A row whose owner does not claim that question is a finding. For each `answered` row, the reviewer reads the user's quoted words against the row's question. The hook checks only that the words are the user's, in the session the quote names, not that they answer this question. A quote that does not answer its row's question is a finding. Then the reviewer reads the plan's steps with the map closed and lists every question they answer. A question with no row is a finding. So is a step that composes owners or adds a condition. The reviewer fixes a finding by naming the row's owner instead. If no owner exists, the reviewer writes no stamp line and says why in its report, so the merge stays refused and the reason goes to the user, as "The stops" says.
