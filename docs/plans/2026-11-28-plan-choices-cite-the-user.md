# Plan: a plan's own choices must cite the user

Written 2026-11-28 by the session the user started from the card "Plans: every design choice traces to the user's words". Nothing here has started. The work waits for the user's yes.

## Read this first

Today a plan may make a binding choice that nobody showed the user. Its facts must name a source, but its choices need none. The no-Python plan used that gap: it walled new C++ tools off from every Hydra library, and the only thing its Promise map row pointed at was the plan's own text. The user had been shown something softer, and no question asked about the change.

This plan closes the gap in two places. A hook refuses a plan's Promise map row unless it says who chose it: the user's own words, checked against the transcript, or a numbered question in the plan. And the plan's reviewer compares the plan with the proposal the user said "Plan it" to, so a narrowing or a swap becomes a question.

The user answered every question on 2026-11-28 in session 75f70577. "The user's answers" near the end holds each one, and each Promise row cites the answer that chose it.

One answer narrows the real case. The user chose that only plans committed after this merges are judged for who chose their promises. So the check refuses the no-Python plan's wall row text when it appears in a new plan, which the tests prove, but the no-Python plan itself is exempt from the new column.

## What the user asked for

The user's typed words, in session 80ccda02, on reading that the no-Python plan's wall row cited only itself: "seriously? a plan is allowed to cite itself as a source? that's an insane gaping hole for agents to launder shit through".

The user then started this session by clicking the start card titled "Plans: every design choice traces to the user's words". A click is a chosen label, not typed words, so it backs the title and nothing more. Every narrower choice below is a question.

## The real case

The no-Python plan, as committed in `fdd54a296`, says in its goal G4 and its section "The wall against C++ tools that decide things" that "A new tool target links nothing of Hydra's". Its Promise map row reads `| A new tool links nothing of Hydra's | G4, "The wall against C++ tools" | TW1 | ... |`. Both cells point at the plan itself.

What the user had seen was different. In session dd1432e7 the main session proposed that "C++ tools build against a header that exposes only the engine's decisions", and the user answered "Plan it". The owner-wall plan written from that answer (`d2817e982:docs/plans/2026-11-28-owner-wall.md`, line 91) put the engine's answers behind one new library, `hydra_answers`, whose header includes only standard headers. The no-Python plan keeps that plan's library for the writer tools but gives the new tools none: "This plan does not need it for the new tools, because the new tools link nothing at all" (`fdd54a296:docs/plans/2026-11-28-no-python.md`, line 190). None of its five questions asked about that change.

## What exists, and what is missing

The Premise map already makes each fact name a source, and `docs/agents/premise-map.md` refuses "another plan" as one (row E1). The hook `premise_evidence.py` checks those rows when a reviewer stamps a plan (row E2). Nothing checks the Promise map, where a plan's promises and choices sit (row E3). Nothing asks who chose them.

There is a second hole. The hook only judges plans under `docs/superpowers/plans/` (rows E4 and E5). New plans now go in `docs/plans/`, the no-Python plan among them, so the hook never judged that plan's Premise map either.

The question "are these the user's own words" already has one owner. The ruling gate's words test, `Judge.words_problem` in `ruling_rules.py`, finds a quote in what the user typed in the named session, or a chosen label with its question, and falls back to the session card when the transcript is gone (rows E6 and E7). It already knows that a next-step-box click sends hidden text, so it never counts a click as typed words (row E8). The new check calls it. It writes no second reader of transcripts.

"Is N a question in this plan" has no owner yet. I searched the gates, the session-card tools and Hydra's `src`, `tools` and `tests` for `## Questions` and found no parser. The new check adds one, in `premise_evidence.py`.

## The design

**The Promise map gets a "Chosen by" column.** It sits between "Plan line" and "Task". The planner's page gives the new shape (row E3).

**Each cell holds one of two things.**

1. The user's words, in the same shape as a Confirmed ruling line without its date: `"<exact words>" (session <id>)` or `chose "<label>" to "<question>" (session <id>)`. The check passes the cell to the ruling gate's words test. So a quote passes only if the user typed it in that session, and a label only if the user chose it for that question. A ruling line or a card quote passes too, because the words test reads the same transcript or card they came from.
2. `question N`, where N is a numbered item under the plan's own heading that starts `## Questions`, at the tip.

Anything else is refused: an empty cell, the plan's own text, another plan, a handoff, an agent's message, a paraphrase, a click quoted as typed words.

**Standing rules stay out of the map.** The Promise map holds only the plan's own promises. A rule the plan obeys because a rules page already says it, such as "A step holds at most one `(never tried)` call" (`docs/agents/premise-map.md`, line 84), gets no row. The plan's text names that page and line instead, and the reviewer checks the line says it. Today the planner's page makes every "must" or "never" anywhere in a plan a promise (row E3), which is why the no-Python plan carried rows such as "Live steps never chain two untried calls". That sentence changes.

**Which rows are judged.** The same rows the Premise check judges: those the reviewed range added or changed, found by `git blame` (row E9). A row nobody touched is not judged. A table with no "Chosen by" column fails every judged row, with one line per row naming its promise.

**Only new plans.** A plan file that already exists at one fixed Hydra commit, the `main` tip the D1 merge lands on, is not judged for Chosen by. The hooks hold that commit's id as one constant. The six plans in flight and every older plan are exempt; each plan added after it is judged. When git cannot find that commit, the check raises and the stop hook says loudly that it could not run, as it does today for any error.

**Which plans.** Plans under `docs/plans/` as well as `docs/superpowers/plans/`. For the Premise map this holds for every plan in both folders, old ones included.

**What the refusal says.** It names each failing row by its promise, says what the cell holds and why that is not a source, and says how to fix it: quote the user's words with the session id, or add a question and cite its number. Like the Premise refusal, it denies the reviewer's hand-back, so the reviewer fixes the plan itself.

**What the hook cannot judge.** A cited question can take a choice as given instead of asking about it. The CH1 plan did that: it cited the user's "Allow hydra_platform" click as if it covered the wall, but that question assumed the wall. Only a reader can tell. So the reviewer gets that job (next paragraph).

**The reviewer compares the plan with the proposal.** The plan quotes, under `## What the user asked for`, the proposal the user said "Plan it" (or similar) to, and the user's answer, with the session id. The planner's brief carries both. The reviewer opens that session's transcript and reads the proposal whole. Every place the plan narrows it, swaps a part of it, or drops a part of it is a finding. The fix is a question in the plan, never a sentence explaining the change. The reviewer also reads each "Chosen by" cell against its promise. A cell whose words or question do not ask about that exact choice is a finding, fixed the same way. It also checks that each standing rule the plan names in its text is said by the line it cites.

## The tasks

### H1: the check, in the hooks repo

One Opus executor, in a worktree of `C:\Users\Patrick\.claude` cut from its `main` (`gates/README.md`, "Working on the hooks").

It changes four files and adds one fixture.

`gates/ruling_rules.py`: split the body half of `parse()` into `parse_body(body)`, which `parse()` calls. Behaviour of `parse()` is unchanged.

`gates/premise_evidence.py`: `PLANS_DIR` becomes `PLANS_DIRS`, a tuple of the two folders. A new reader finds the `## Promise map` table and its "Chosen by" column by its header. A new reader lists the numbered items under the plan's `## Questions` heading. Each judged row's cell is judged by `parse_body` and `ruling_rules.Judge(None).words_problem`, or as `question N`. `judge()` returns the Promise refusals beside the Premise ones, in one refusal text. The module docstring and the refusal's closing line say what a Chosen by cell must hold.

`gates/agent_stop.py`: reads `PLANS_DIRS`.

`agents/planner.md`: the promise sentence of line 11 changes, so a promise is a must, never or limit the plan itself sets, and a standing rule the plan obeys is named in its text instead of the map. The Promise map sentence names the new column and points at the new section of `docs/agents/premise-map.md`. It also says the brief quotes the proposal the user answered, which the plan copies under `## What the user asked for`.

`gates/tests/fixtures/no-python-fdd54a296.md`: the no-Python plan byte for byte, from `git show fdd54a296:docs/plans/2026-11-28-no-python.md`.

`gates/README.md`: the paragraph on the premise check says it now judges the Promise map too, and names both folders.

Acceptance, all in `gates/tests/test_premise_evidence.py`, each test on a temp repo and, where it needs one, a temp transcript built with the helpers in `test_ruling_rules.py`:

- The real case as written: the fixture added in the range is refused, and the refusal names the row "A new tool links nothing of Hydra's".
- The real case fixed: the fixture with a Chosen by column, every row but the wall row filled in the base commit, and a range that sets the wall row to `question 6` and adds a sixth question. That row is not refused. The same range with `question 7` is refused.
- A quote the temp transcript holds as typed words passes. The same quote in a next-step-box click's sent text is refused. A chosen label with its question passes. A quote from a session with no transcript and no card is refused.
- A cell that names the plan's own section, another plan's path, or a handoff is refused.
- A row the range did not touch is not judged, and a plan with no Promise map passes.
- A plan under `docs/plans/` is judged; a file outside both folders is not.
- A plan that exists at the fixed commit is not judged for Chosen by, while its Premise rows still are. A plan added after it is judged. A fixed commit git cannot find raises.
- One test for each "Normal work a gate must let through" row this input can meet (row E10): a plan a planner wrote and the main session committed, a reviewer's edit that only rewrites paths in Premise rows someone else wrote, work reviewed in another worktree, and a check run from a worktree.

The executor runs none of these tests, because the hooks refuse every Python start from an agent (row E14). It writes them and says in its report which tests prove which promise. The main session runs `test_premise_evidence.py`, `test_ruling_rules.py` and `test_agent_stop.py` in M1, with the command in `gates/README.md`, "Running the tests" (row E11), from the H1 worktree's top folder. A failure there goes to a fresh executor on the same branch, and a fresh reviewer reads only that fix.

### D1: the rule, in Hydra's docs

The same executor, in its own Hydra worktree cut from `main`.

`docs/agents/premise-map.md` gains a section, "Who chose each promise". It is the one home of the rule: the column, the two cell forms, what is refused, that standing rules stay out of the map, that only plans added after the fixed commit are judged, and that the hook checks the form while the reviewer checks the meaning. Its opening line changes to say the page covers both maps.

`docs/agents/doc-review.md`, "Plans", gains the reviewer's two checks: the proposal comparison and the reading of each Chosen by cell against its promise. It points at the new section rather than repeating it.

### R1: one review of both

One fresh Sonnet reviewer reads H1 and D1, fixes what it finds, commits, and signs both repos with one stamp line each.

### M1: merge

The main session runs the three hooks test files in the H1 worktree (R1 cannot, for the same reason as the executor), merges, fast-forwards the hooks `main`, then merges D1 with the tests `hydra_precheck --tests` prints for its range. No build: nothing here is C++. `settings.fragment.json` does not change, so no settings sync.

## The user's answers

Each answer is the label the user chose, with the whole question, in session 75f70577-7944-40ee-b98d-cd08f0441cfd on 2026-11-28.

- What a Chosen by cell may name, and standing rules: chose "Take them out (Recommended)" to "Take standing rules out of the Promise map? The map would hold only the plan's own promises, each with your words or a question number. A rule the plan obeys gets named in its text with page and line, and the reviewer checks that line says it." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) The user first asked whether the rule-page form was a real concern, then why a plan repeats a standing rule at all. The paragraph "Standing rules stay out of the map" is the answer to that.
- Which folders: chose "Yes, read docs/plans (Recommended)" to "Q2: The premise check only reads plans in docs/superpowers/plans/, but the no-Python plan and five others are in docs/plans/. Should the check read docs/plans/ too, for both maps?" (session 75f70577-7944-40ee-b98d-cd08f0441cfd)
- Plans in flight: chose "Only new plans" to "Q3: Six plans already in flight (the no-Python plan, the three press-schedule plans, squeeze-same-pad-order, side-repos-in-cpp) have no Chosen by column. When someone next edits one of their Promise rows, should it be refused until the column is added? Adding the column touches every row, so every row would then need your words or a question." (session 75f70577-7944-40ee-b98d-cd08f0441cfd)
- The proposal comparison: chose "Yes, compare (Recommended)" to "Q4: Should the plan reviewer compare the plan with the proposal you said "Plan it" to? The plan would quote that proposal and your answer, with the session id. Each narrowing, swap or dropped part becomes a question. The reviewer would also check that each Chosen by cell actually asks about its choice, which is how it would catch CH1 citing your "Allow hydra_platform" click for the wall." (session 75f70577-7944-40ee-b98d-cd08f0441cfd)
- Where the rule lives: chose "premise-map.md (Recommended)" to "Q5: The rule gets written in one place. Put it as a new section, "Who chose each promise", in docs/agents/premise-map.md, the page that already defines both maps, with doc-review.md and the planner's page pointing at it?" (session 75f70577-7944-40ee-b98d-cd08f0441cfd)

## Out of scope

The wall itself. The user's decision on it is being taken in session 80ccda02, and this plan changes no word of the no-Python plan.

A hook check that the `## What the user asked for` section quotes real words. The reviewer checks it with the proposal comparison.

The SessionStart hook's broken-pointer list (`docs/agents/audit-method.md`, `docs/agents/doc-screenshots.md` and four test files that cite handoffs). It asks the main session, not this one.

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A plan cannot cite itself as the source of a choice | "Read this first" | "a plan is allowed to cite itself as a source? that's an insane gaping hole for agents to launder shit through" (session 80ccda02) | H1 | H1's real-case test as written |
| A Chosen by cell holds the user's words or a question number, nothing else | "The design", cell forms | chose "Take them out (Recommended)" to "Take standing rules out of the Promise map? The map would hold only the plan's own promises, each with your words or a question number. A rule the plan obeys gets named in its text with page and line, and the reviewer checks that line says it." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | H1 | H1's quote, click, plan-text and other-plan tests |
| A cited question number must exist in the plan | "The design", cell forms | chose "Take them out (Recommended)" to "Take standing rules out of the Promise map? The map would hold only the plan's own promises, each with your words or a question number. A rule the plan obeys gets named in its text with page and line, and the reviewer checks that line says it." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | H1 | H1's `question 7` test |
| A standing rule the plan obeys gets no Promise row | "Standing rules stay out of the map" | chose "Take them out (Recommended)" to "Take standing rules out of the Promise map? The map would hold only the plan's own promises, each with your words or a question number. A rule the plan obeys gets named in its text with page and line, and the reviewer checks that line says it." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | H1 | R1 reads the new promise sentence in `planner.md` |
| The check judges plans in `docs/plans/` | "Which plans" | chose "Yes, read docs/plans (Recommended)" to "Q2: The premise check only reads plans in docs/superpowers/plans/, but the no-Python plan and five others are in docs/plans/. Should the check read docs/plans/ too, for both maps?" (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | H1 | H1's folder test |
| Only plans added after the fixed commit are judged for Chosen by | "Only new plans" | chose "Only new plans" to "Q3: Six plans already in flight (the no-Python plan, the three press-schedule plans, squeeze-same-pad-order, side-repos-in-cpp) have no Chosen by column. When someone next edits one of their Promise rows, should it be refused until the column is added? Adding the column touches every row, so every row would then need your words or a question." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | H1 | H1's fixed-commit tests |
| The reviewer compares the plan with the proposal | "The reviewer compares" | chose "Yes, compare (Recommended)" to "Q4: Should the plan reviewer compare the plan with the proposal you said "Plan it" to? The plan would quote that proposal and your answer, with the session id. Each narrowing, swap or dropped part becomes a question. The reviewer would also check that each Chosen by cell actually asks about its choice, which is how it would catch CH1 citing your "Allow hydra_platform" click for the wall." (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | D1 | R1 reads the new lines of `doc-review.md` |
| The rule has one written home, in `premise-map.md` | D1 | chose "premise-map.md (Recommended)" to "Q5: The rule gets written in one place. Put it as a new section, "Who chose each promise", in docs/agents/premise-map.md, the page that already defines both maps, with doc-review.md and the planner's page pointing at it?" (session 75f70577-7944-40ee-b98d-cd08f0441cfd) | D1 | R1 checks the other pages point at it and do not copy it |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| E1: A fact whose only source is another plan is unchecked. | code | `docs/agents/premise-map.md:68` `A row whose only source is one of those, or nothing, is` | checked 2026-11-28 |
| E2: The hook judges Premise map rows found under one heading. | code | `C:\Users\Patrick\.claude\gates\premise_evidence.py:129` `in_map = line.strip() == PREMISE_MAP_HEADING` | checked 2026-11-28 |
| E3: The planner's page defines the Promise map's four columns. | code | `C:\Users\Patrick\.claude\agents\planner.md:11` `End the plan with a "Promise map" table: promise, plan line, task, and the check that proves it.` | checked 2026-11-28 |
| E4: The hook judges only plans under `docs/superpowers/plans/`. | code | `C:\Users\Patrick\.claude\gates\premise_evidence.py:27` `PLANS_DIR = "docs/superpowers/plans/"` | checked 2026-11-28 |
| E5: The stop hook picks plans by the same folder. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:315` `if p.startswith(premise_evidence.PLANS_DIR)]` | checked 2026-11-28 |
| E6: The ruling gate's words test judges a parsed ruling body. | code | `C:\Users\Patrick\.claude\gates\ruling_rules.py:212` `def words_problem(self, f, before=None):` | checked 2026-11-28 |
| E7: A ruling line's shape is parsed in one place. | code | `C:\Users\Patrick\.claude\gates\ruling_rules.py:97` `def parse(line):` | checked 2026-11-28 |
| E8: A click is never counted as typed words. | code | `C:\Users\Patrick\.claude\tools\session_cards\common.py:326` `NOT_TYPED_SOURCES = ("clicked", "unclear")` | checked 2026-11-28 |
| E9: The rows judged are the lines the range last wrote, by blame. | code | `C:\Users\Patrick\.claude\gates\premise_evidence.py:142` `def rows_in_range(repo, plan_rel, base, tip):` | checked 2026-11-28 |
| E10: The gates README keeps the normal-work list. | code | `C:\Users\Patrick\.claude\gates\README.md:166` `### Normal work a gate must let through` | checked 2026-11-28 |
| E11: The hooks' tests run with one command from a worktree root. | code | `C:\Users\Patrick\.claude\gates\README.md:187` `-I -m unittest discover -t . -s gates/tests -p test_common.py` | checked 2026-11-28 |
| E12: The no-Python plan's wall row cites only the plan. | code | `docs/plans/2026-11-28-no-python.md:512` `G4, "The wall against C++ tools"` | checked 2026-11-28 |
| E14: A shell call that starts Python is refused in every agent. | code | `C:\Users\Patrick\.claude\gates\percall.py:271` `return ("Starting Python from a shell is refused in an agent: Python is being replaced, and agents start "` | checked 2026-11-28 |
| E13: Six plans in `docs/plans/` have a Promise map. | unchecked | `docs/plans/2026-11-28-no-python.md`; counted with a grep for the Promise map header over `docs/plans`, which is not a file read | H1 (its executor recounts before the no-column test) |
