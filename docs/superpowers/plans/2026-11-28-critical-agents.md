# Critical agents: a plan is one agent's reading, not the truth

Written 2026-11-28 by a planner agent. Nothing here is built. Every task waits for the user's yes.

## The short version

Agents keep acting on a wrong fact that a plan, a handoff or a brief handed them. The case list counts 33 times in 14 days, and says the user found about 25 of them. Both numbers are the case list's own; row P34 says how far the planner checked them. The case list itself marks 9 of the 33 as weak.

The rules that should have stopped this mostly exist already. Rule 9 says never trust another agent's summary. The planner must settle what a read can settle. The reviewer must open every premise. They did not hold, because nothing reads an agent's output to see whether it did the reading. One hook does read an output today: the reviewer's stamp line. That one holds.

So this plan adds three checks on output, and changes the pages to match.

1. **A hand-back must show its reading.** An executor's and a reviewer's hand-back must hold a few fixed lines: the facts it opened, each with a quoted line from the code, and the existing owner or simpler route it looked for. A hook refuses a hand-back without them, the same way it refuses a reviewer's hand-back with no stamp line today.
2. **A second pair of eyes that never saw the plan.** While the planner writes, a scout gets only the user's words and the code, and lists what any plan for this job must stand on. The plan's reviewer must answer each item of that list.
3. **A question box waits for a claim-checker.** After a planner or a reviewer hands back, the main session's next question box is refused until a claim-checker has run. The claim-checker exists today, but the main session sends it only when it chooses to.

The plan also rewrites the sentence that tells the reviewer "the plan is the contract", and measures the result with the same scan two weeks later.

A hook can force a line to exist and its quoted text to be real. It cannot force the agent to think about what it quoted. A real quote that does not bear on the fact passes. So do `UNSOURCED: none`, `OWNER: none | searched <where>` and `PREMISES: none | <why>`, which carry nothing a hook can test. The plan says so wherever that limit applies. Two things reach past it. The reviewer reads the executor's lines against the task (T1 step 3), and the claim-checker reads the question box (T4). The two-week rescan (T6) is the only check of whether behaviour changed.

## Words used here

- **Hand-back**: an agent's final report, sent with the `SubagentHandback` tool.
- **Stamp line**: the `STAMP: <commit> in <folder>` line that ends a reviewer's hand-back and records its sign-off.
- **Premise**: a fact a plan uses but does not build. A plan lists them in its Premise map.
- **Claim-checker**: an existing agent type that reads a draft question or brief and checks each stated fact against the code.
- **Blind list**: new in this plan. A scout's list of what a plan must stand on, written without seeing the plan.
- **The hooks repo**: `C:\Users\Patrick\.claude`. It holds the agent files (`agents\`) and the hooks (`gates\`).

## What already exists

The planner searched for an existing owner of each check before planning a new one (agent rule 15). This is what it found.

The reviewer's hand-back is checked while the reviewer still runs. `_handback_refusal` in `percall.py` refuses a hand-back with no stamp line, up to three times (P3, P5). It acts only for an agent of type `reviewer` (P3). Every other agent's hand-back passes through the same hook and is saved, but nothing reads it (P4). So the place to add a hand-back check exists, and no second hook is needed.

The premise check, `premise_evidence.py`, already proves that each Premise map row cites a file that exists and quotes text that is really there (P6, P7). It reads only the row's Kind and Source. It cannot tell whether the quoted line means what the row says.

The claim-checker exists and already covers question boxes, go questions and briefs. The main session's instructions say "You may send" one (P8). No hook names it (P9).

The reviewer's page already asks for a list of every number beside its source (P12). The planner's page already says a premise a code read can settle is settled before the plan is returned (P16). The review page already has a cold read, but it reads the plan first and the sources second (P13).

The owner map already splits finding from planning: a scout that has no design finds the owners, and the planner may use only its rows (P14). The blind list below copies that pattern.

## Suggestions I changed or dropped

The main session sent fifteen suggestions. Each was checked against the code, the hooks and the case cards. Nine are planned with a change (1, 2, 3, 5, 7, 8, 9, 10, 12), three are planned as written (4, 13, 14), two are dropped or already done (6, 11), and one is a question for the user (15).

**1. Reviewer contract. Changed.** The sentence is there as quoted (P1). Deleting it whole would lose something that works: the reviewer walks the task sentence by sentence and treats anything promised and not built as a finding. So T1 splits it in two. What the task promised to deliver is still checked sentence by sentence. What the plan says is true about the code, the chart or the user's words is one agent's reading, and the reviewer checks it against the source. A plan the reviewer finds wrong is a finding that holds the merge, through the route that already exists: no stamp line, with the reason in the report.

**2. Blind first pass. Changed.** The suggestion gave the blind pass to the plan's reviewer. A reviewer's brief names the range that holds the plan, and one agent cannot un-read what it is about to read. Rule 5 also allows one review and no second checker (P31). So the blind pass goes to a scout that runs at the same time as the planner. No plan exists yet for it to read, it costs no waiting time, and it is not a second review because it never sees the change. The reviewer then answers each item of the scout's list. No model swap is planned.

**3. The reviewer names premises and quotes lines. Changed.** "The premises the plan most depends on" is a judgment a hook cannot check, and a number of them would be a quota. T3 asks for one line per Premise map row the range wrote, each with a citation and a quote the hook can find. Zero broken rows stays a valid answer. The hook checks that every row has a line and that every quote is real. It cannot check that the reviewer understood the line, and the plan does not claim it does.

**4. Executors check before they build. Planned as written,** with a hook behind it (T2). The executor page asks for this only for handoffs today (P2).

**5. Claim-checker on every question box. Changed.** A hook cannot tell which question boxes were built from a planner's or reviewer's output; that would be reading prose. So T4 uses a fact the hooks can record: a planner or reviewer of this session handed back, and no claim-checker has handed back since. That is wider than the suggestion. Boxes that only file a ruling are let through, because the ruling check already tests their text (P23). Two limits stay. A go question typed in chat, with no box, is seen by no hook. And the gate knows that a claim-checker ran, not that it read this exact box.

**6. Real runs are the last word. Already done; no task.** Rule 14 already has the main session build each branch and run its tests before review, and the premise page already makes a premise that only a live run can settle block the tasks that rest on it. The planner found no gap to build. It sits in "Out of scope" for the user to confirm.

**7. Every brief line names its source. Changed.** No hook reads a brief, by design, and reading one for sources would be reading prose. So the check moves to the receiving end. An executor's hand-back must list each rule in its brief that named no source, or say there was none (T2). The main session is told. This would have surfaced cases 22, 24 and 33, where the brief held a rule the main session invented. It would not have stopped case 30. There the handoff's Star Power limit was left out of the briefs, and a rule that every line names a source does nothing about a line that is missing. The card says the limit sat in a handoff paragraph with no Claims row; the handoff page already says a claim with no row is not a claim. Nothing in this plan fixes case 30, and the plan does not promise to.

**8. An unchecked premise never reaches the user. Changed, and one part dropped.** As written it contradicts the premise page, which lets an unchecked row name a user question as the thing that settles it (P15). Some facts only the user can settle. The real failure in case 23 was a row a code read could have settled, left for a live run; the card says "the planner left it for a live run, and the reviewer did not test it". No hook can tell whether a read could settle a row. Two things can be forced. The reviewer's line for an unchecked row must cite what it read when it tried the row (T3). And the go question box waits for a claim-checker, whose step 6 applies the no-go-on-unread-code note (T4). The dropped part is a hook that checks an unchecked row's Status cell names a real task or question. The premise check does not read that cell today (P6), so the hook is possible. But no case in the list is a row with a bad Status, and a gate with no case behind it is the pattern "Normal work a gate must let through" records. It is in "Out of scope".

**9. A plan's stop is a stop. Changed, and only half can be forced.** When an agent hits a stop, T2 makes it a fixed `STOPPED:` line and shows it to the user directly, not through the main session's retelling. Case 13 was different: the main session itself ran the step, saw 49 where about 251 were expected, and went on. No hook can see a stop fire inside the main session's own work, because there is no fixed shape to read. T1 adds the rule to the main session's instructions, and the plan says plainly that nothing forces it. The rescan is its only check.

**10. Every number names its source. Changed: no new check.** The reviewer's page already asks for each number beside its source (P12), and the review page already makes an unsourced measured number a finding. A hook cannot find the numbers in a plan's prose. So T5 writes one sentence on the premise page: a number is a fact, so it gets a Premise map row. The existing premise hook then judges its citation, and T3's per-row line covers it. An invented number, such as case 29's "1.5× main's time", has no source, so its row is `unchecked` and must name a user question.

**11. Build counts from the gate's own code. Dropped as a hook.** The suggestion asked whether the gates can answer "which builds will this plan need". They cannot. The build gate answers one question, about a folder that already exists: does it already hold a passing build (P17). A plan has no folder and no commits yet. A hook that counted builds per plan was built on 2026-11-24 and removed the same night, and three rows of the gates' own "normal work" table record what it refused (P18). So T5 treats a build count as a number like any other: a Premise map row that cites the gate line behind each build, such as the line that says which paths are UI code (P19). The claim-checker then checks the count on the go box. Question 2 asks whether the user wants more than that.

**12. Labels are never a reason in a question. Changed to a one-line fix.** The review page already has this rule: "reviewed" and "tests pass" are findings unless a command, a diff or a review key sits behind them (P11). The claim-checker's page lists the paragraphs of that page it applies, and leaves this one out (P10). T1 adds it. The link to case 8 is weak. The card says the audit pick's writer grepped two numbers and never read the code; it does not say the question used "approved" as a reason.

**13. The owner or simpler-route line. Planned as written** (T2 for executors, T3 for reviewers). In case 32 the card says nobody looked for the existing owner, `ch_run_chart`, because the plan named a new tool.

**14. Measure it. Planned** (T6), with one caution. The case list says about half its sessions were judged from the card alone, so its counts are a floor. The rescan compares who found each error, not the totals.

**15. File the "guideline" line as a ruling. A question for the user** (question 1). The card holds the words (P24). Its time stamp is 04:51 UTC on 2026-11-22, and the memory note dates the same words 2026-11-21, so the by-hand ruling check decides which date the line carries.

## The design

### The hand-back lines

One new module in the hooks repo, `gates\handback_lines.py`, owns the forms below. Pages point at it and do not copy them. The hook tells each executor and reviewer the forms on its first call, the way it tells a reviewer the stamp form today.

An **executor's** hand-back holds, each whole on its own line:

- `PREMISE: <fact> | <citation> <quote> | holds` or `| breaks`, one line for each fact its task stands on. A citation is an absolute path with a line or a range, and the quote is text from those lines. If the task stands on nothing, the one line `PREMISES: none | <why>`.
- `UNSOURCED: <the rule from the brief>`, one line for each rule in its brief that named no source, or the one line `UNSOURCED: none`.
- `OWNER: <the existing owner or simpler route, with a citation>`, or `OWNER: none | searched <where>`.
- `STOPPED: <what stopped the work>`, required whenever any premise line ends `breaks`.

A **reviewer's** hand-back holds:

- The same `OWNER:` line, when the range it signs changes gated code or a plan. A range of documents only needs none.
- For each plan the range adds or changes: one `ROW <id>: <citation> <quote> | holds` or `| breaks` line for each Premise map row the range wrote. For a row whose Kind is `unchecked`, the citation is what the reviewer read when it tried to settle the row.
- For each plan that holds a `## Blind list`: one `BLIND <id>: <row id>`, `BLIND <id>: added as <row id>` or `BLIND <id>: not needed | <why>` line for each item.

The hook checks three things and nothing else. Each required line is there. Each citation names a file that exists and lines inside it. Each quote is found in those lines. The quote test is the premise hook's own; no second one is written.

A missing or failing line is handled the way a bad stamp line is today. The hand-back is refused while the agent still runs, with the missing lines named. After three refusals the next one goes through (P5). For a reviewer, an incomplete hand-back makes its stamp line a refused line, so nothing is recorded and the merge stays refused. For an executor, the main session is told which lines were missing.

### The blind list

The main session sends a scout at the same moment as the planner. The scout's brief holds the user's words, `CONTEXT.md` and the repo, and nothing the main session thinks about how to do the job. The scout returns one paragraph saying what problem should be solved, and a table of what any plan for it must stand on, each item with an id (`B1:`) and the place it was read.

The main session pastes that, unchanged, into the plan under `## Blind list` before the review. The premise page becomes the one home of the shape (T5).

A new plan reviewed with no blind list is not refused. The user is shown one line saying so. A hard refusal would stop a small plan the user asked for directly, which is normal work.

### The question gate

One new module, `gates\question_gate.py`, called from the main session's side of `percall.py`. It refuses the main session's question box when both are true: a planner or a reviewer of this session has handed back, and no claim-checker of this session has handed back since. The refusal says to send a claim-checker with the draft. A box whose every question starts with the ruling check's own question text passes (P23). If the gate itself cannot run, the box goes through and the user is told, so a broken gate never stops the user being asked something.

This does not add the "checker" that rule 5 rules out (P31). The claim-checker reads the main session's draft box, never the reviewer's work, and its findings change the draft, never the review or the merge. A reviewer's findings still go nowhere but into its own fixes.

The gate needs to know each agent's type and when it handed back. The agent record does not hold the type today (P22), so T4 adds it.

## Global constraints

Each of these is in the Promise map with its check.

- No task changes Hydra code, so the plan needs zero Hydra builds (P28, P29). If a task finds it must touch a Hydra code file, it stops and reports.
- No new hook registration. `percall.py` stays the only hook on every call, and the new modules are called from it. So `settings.fragment.json` does not change and no settings sync is needed.
- No hand-back is refused for ever. The existing cap of three applies to every new check (P5).
- A crash in a new check never blocks a hand-back or a question box. It lets the call through and says so.
- Hook changes are made in a worktree of the hooks repo, never in the live folder, and each gets one fresh reviewer (P26).
- Agents run no hook test, because the hook tests start Python (P27). The main session runs them.
- No page copies a line form. Each points at `handback_lines.py`.

## The tasks

T1, T2, T4 and T5 are independent and start together. T3 starts from T2's branch once T2 commits. T6 runs two weeks after the last merge.

Executors run on Opus and reviewers on Sonnet. Each task is one executor in its own worktree, cut by hand from `main` under the repo's own `worktrees` folder, the one `WORKTREE_FOLDERS` in `delete_rule.py` names.

### T1: The agent files and the main session's instructions

**Repo:** hooks. **Files:** `agents\reviewer.md`, `agents\executor.md`, `agents\scout.md`, `agents\claim-checker.md`, `model-postures.md`.

**Goal.** The pages say what the hooks will check, and stop telling the reviewer the plan is the contract.

**Steps.**

1. Before any edit, confirm the user's two sentences are in this session's transcript (row P35). Stop and report if either is missing.
2. In `reviewer.md`, replace "When the change builds a plan task, the plan is the contract." The new text says two things. The task's promises are still walked sentence by sentence, and anything promised and not built is a finding. The plan's facts are one agent's reading: the code, the chart and the user's words decide, and a plan found wrong is a finding that holds the merge by writing no stamp line.
3. In `reviewer.md`, add that when the brief hands the reviewer the executor's hand-back, the reviewer reads its `PREMISE:`, `UNSOURCED:` and `OWNER:` lines against the task text. A task that stands on facts but came back with `PREMISES: none`, or a rule in the brief the executor did not list as unsourced, is a finding the reviewer fixes or holds the merge on. This is the same single review, not a second one.
3a. In `reviewer.md`, add that a step the executor skipped as redundant, and said so, is not a finding by itself. Quote the user's words from the card (P24) and do not call them a ruling unless question 1 has filed them.
4. In `executor.md`, add the check before building: open the source of each fact the task stands on, and stop if one is wrong. Point at `handback_lines.py` for the lines.
5. In `scout.md`, add a paragraph for the blind list, next to the owner-map paragraph (P33). It points at the premise page for the shape.
6. In `claim-checker.md`, add "Compliance claims" to the list of review-page paragraphs it applies (P10, P11).
7. In `model-postures.md`: replace "You may send a claim-checker" with what the question gate does; add that a blind scout goes out with every planner; add that when a plan's stop or expected count is not met, the next message to the user leads with it.

**Acceptance criteria.** Each is a search the reviewer runs on the branch.

- `reviewer.md` no longer holds the words "the plan is the contract".
- `reviewer.md` holds the words "one agent's reading".
- `reviewer.md` tells the reviewer to read the executor's `PREMISE:`, `UNSOURCED:` and `OWNER:` lines against the task text, and names `PREMISES: none` on a task that stands on facts as a finding.
- `executor.md` names `handback_lines.py`, and no page in the task holds the text `PREMISE: <fact>` (the form is not copied).
- `claim-checker.md` holds "Compliance claims".
- `model-postures.md` no longer holds "You may send a claim-checker".
- `scout.md` holds a paragraph that starts "When your brief asks for a blind list".

**Tests.** None can run: no test reads what a page says. The reviewer reads the pages against these criteria.

**Merge order.** After T2, T3 and T4, so no page describes a hook that is not live.

### T2: The executor's hand-back lines

**Repo:** hooks. **Files:** new `gates\handback_lines.py`, `gates\percall.py`, `gates\premise_evidence.py` only if step 1 needs it, new `gates\tests\test_handback_lines.py`, `gates\tests\test_percall_handback.py`, one new paragraph in `gates\README.md`.

**Goal.** An executor's hand-back with no premise, unsourced or owner line is refused while the executor still runs.

**Steps.**

1. Read the `Places` class and `_judge_token` in `premise_evidence.py` first (row P37). The plan needs their quote test to run on a file on disk at an absolute path. If it already can, call it. If it cannot, add the disk reader inside `premise_evidence.py`, beside the reader it has, so the quote test keeps one owner.
2. Write `handback_lines.py`: the line forms as named constants, a parser, and one function that returns the missing or failing lines for a report and an agent type.
3. In `percall.py`, call it from the hand-back check for an agent of type `executor`. Use the existing refusal counter and cap, so the two checks share one count.
4. Give an executor the forms on its first call, the way `_first_reviewer_call` gives a reviewer the stamp form.
5. When a hand-back holds a `STOPPED:` line, or goes through at the cap with lines missing, write that into the agent's record. The main session's next call carries it twice: as context for the main session, through the relay `stall.py` already has (P20), and as a `systemMessage` for the user (row P36).

**Acceptance criteria.** Each is a test in `test_handback_lines.py` or `test_percall_handback.py`.

- The case that motivated it (case 24's shape): an executor hand-back with no `UNSOURCED:` line is refused, and the refusal names the missing line. The same hand-back with `UNSOURCED: the player list must hold exactly one entry` passes, and the record holds that line for the main session.
- A hand-back whose `PREMISE:` line cites a file that does not exist is refused. So is one that cites a line past the file's end, and one whose quote is not in the cited lines. Three tests, one each.
- A hand-back with a `breaks` line and no `STOPPED:` line is refused.
- `OWNER: none | searched src/core, tools` passes. A hand-back with no `OWNER:` line is refused.
- `PREMISES: none | the task only renames a file` passes.
- The fourth refused hand-back goes through as written, and the record names the missing lines.
- An agent of type `scout`, `planner`, `claim-checker` or `card-writer` is never checked.
- With `handback_lines` failing to import, the hand-back goes through and the output says the check could not run.
- Normal work, from the gates' table (P30). "A check run from a worktree": a citation into a worktree folder is judged on that folder's file. "`main` moving while several sessions work": the check reads no branch, so a test moves `main` in a fixture repo and the same hand-back still passes. The other seven rows are about merges, review records and plans, which an executor's hand-back never carries; the test file says so in one comment per row.
- A `STOPPED:` line produces a `systemMessage` on the main session's next call that quotes it.

**Tests the main session runs,** from the worktree's path as "Running the tests" says (P27): `test_handback_lines.py`, every `test_percall_*.py`, and `test_premise_evidence.py` if step 1 changed that file.

**After the merge, one check by the main session (settles P36).** Dispatch one executor on a throwaway task whose brief tells it to hand back a `STOPPED:` line. The user confirms the line appeared on screen. If it did not, stop and tell the user: the user-facing half of suggestion 9 does not work, and only the relay to the main session is left.

### T3: The reviewer's hand-back lines

**Repo:** hooks. **Files:** `gates\handback_lines.py`, `gates\agent_stop.py`, `gates\tests\test_handback_lines.py`, `gates\tests\test_agent_stop.py`, `gates\tests\test_percall_review.py`, the same new paragraph in `gates\README.md`.

**Starts from:** T2's branch, once T2 commits (`earlyStart: T2`). T2 is reviewed and merged first, then merged into this branch before this task's reviewer starts.

**Goal.** A plan cannot be signed off without a line for every premise row and every blind-list item, and a code review cannot be signed off without the owner line.

**Steps.**

1. Add the reviewer's forms to `handback_lines.py`: `OWNER:`, `ROW <id>:` and `BLIND <id>:`.
2. In `agent_stop.py`, extend `check_stamp` so a stamp line is refused when the hand-back lacks a required line for its range. It already knows the range and the plans in it (P7). Which rows the range wrote is `rows_in_range`'s answer (P25), not a new one.
3. The `OWNER:` line is required when the range changes a gated code file or a plan. `code_files` in `agent_stop.py` already lists the gated files of a range.
4. A plan the range adds that holds no `## Blind list` heading is not refused. It adds one line to the notes the main session gets, and the same line goes to the user as a `systemMessage`.

**Acceptance criteria.** Each is a test.

- The case that motivated it (case 23's shape): a plan whose map holds an `unchecked` row deferred to a live step, reviewed with no `ROW` line for that row, has its stamp line refused, and the refusal names the row. With a `ROW` line whose citation and quote are real, it passes.
- A `ROW` line whose quote is not in its cited lines is refused.
- A plan with three rows and `ROW` lines for two is refused, and the refusal names the third.
- A plan with a `## Blind list` of two items and one `BLIND` line is refused. With two, it passes.
- A range that adds a plan with no blind list is recorded, and the notice says the plan had no blind list.
- A range that changes gated code with no `OWNER:` line is refused.
- Normal work, from the gates' table (P30), one test each. "A release whose only change is the version bump": the range's reviewer writes `OWNER: none | nothing new is written` and passes. "A plan a planner wrote and the main session committed under its own name": rows are found by range, not by author, and pass. "A reviewer's edit that only rewrites paths in rows someone else wrote": with the plan already on `main` and two rows changed, only those two rows need lines. "A reviewed HTML page": a documents-only range needs no line at all. "The merge that removes the gate itself": with `handback_lines` missing, the stamp is recorded and the notice says the check could not run. "`main` moving while several sessions work": a fixture moves `main` after the review, and the recorded stamp is unchanged. "Work reviewed in another session, branch or worktree": the check writes no new kind of record, so a test shows a stamp recorded before this change still passes the merge check. "A check run from a worktree": a `ROW` citation into the reviewed worktree is judged there. "The step sitting outside the plan's phase table": the check reads no phase table; one comment says so.

**Tests the main session runs:** `test_handback_lines.py`, `test_agent_stop.py`, every `test_percall_*.py`, `test_premise_evidence.py`, `test_review_dispatch.py`.

### T4: The question gate

**Repo:** hooks. **Files:** new `gates\question_gate.py`, `gates\percall.py` (the main session's side only), `gates\progress.py`, `gates\agent_stop.py` (one field), new `gates\tests\test_question_gate.py`, `gates\tests\test_progress.py`, one new paragraph in `gates\README.md`.

**Goal.** After a planner or reviewer hands back, the main session's next question box waits for a claim-checker.

**Steps.**

1. First repeat the search that found no hook naming the claim-checker (row P9), and read how the hook input names the question box (row P21). Stop and report if a hook already owns this. Also read what `agent_type` value a planner's and a claim-checker's calls carry; the gate may match only a value the hook input really holds, never one assumed from the agent file's name.
2. Record each agent's type in its record on its first call, and the time of its hand-back. The hook input carries the type on every subagent call (P32).
3. Write `question_gate.py`: one function that answers, for a session, whether a planner or reviewer has handed back since the last claim-checker hand-back.
4. Call it from `_main_session` in `percall.py` for the question-box tool only. Import it only then, as the build gate is imported, so no other call depends on it.
5. Let a box through when every question in it starts with the ruling check's question text, read from `ruling_rules.QUESTION` (P23), never typed again.

**Acceptance criteria.** Each is a test in `test_question_gate.py`.

- The case that motivated it (the shape of cases 8 and 23): a reviewer of this session hands back, then the main session asks "Start the work?" in a box. Refused, and the refusal says to send a claim-checker. After a claim-checker of this session hands back, the same box passes.
- A second planner hand-back after that claim-checker closes the gate again.
- A session with no planner or reviewer hand-back is never refused.
- A box that only files rulings passes while the gate is closed. A box that mixes a ruling question with another question is refused.
- Normal work, from the gates' table (P30). "`main` moving while several sessions work" and "Work reviewed in another session": a planner or reviewer hand-back in another session's records never closes this session's gate. One test for each. The other rows are about merges, plans and review records, which a question box never carries; one comment per row says so.
- With `question_gate` failing to import or raising, the box goes through and a `systemMessage` names the error.
- A subagent's call is never judged by this gate.

**Tests the main session runs:** `test_question_gate.py`, `test_progress.py`, `test_agent_stop.py`, every `test_percall_*.py`, `test_stall.py`.

**After the merge, one check by the main session (settles P21).** With a reviewer's hand-back in the session and no claim-checker since, open one question box. The refusal must appear, and `state\refusals.jsonl` must gain one line naming the question-box tool. If the box opens instead, the hook never sees that tool on this machine: stop and tell the user that suggestion 5 cannot be forced this way.

### T5: The Hydra pages

**Repo:** Hydra. **Files:** `docs\agents\brief-preamble.md`, `docs\agents\agent-rules.md`, `docs\agents\premise-map.md`, `docs\agents\doc-review.md`, `docs\agents\derive-once-review.md`.

**Goal.** The pages every agent reads say a plan is one agent's reading, and give the blind list and the number rule one home.

**Steps.**

1. `agent-rules.md`, rule 9: add that a plan and a brief are another agent's summary too. Today the rule names only a handoff (P38). The rule's number does not change.
2. `brief-preamble.md`, "The code is the source of truth": the section ends "Follow your brief's instructions" (P39). Add that a fact in a brief or plan is checked like any other claim, that a rule in a brief with no named source is reported, and that an executor's and reviewer's hand-back carries the lines `handback_lines.py` owns.
3. `premise-map.md`: add "The blind list" as a section, with its shape, who writes it and who answers it. Add under "Rules for the table" that a number is a fact and gets a row, a build count included, and that a build-count row cites the gate line behind each build.
4. `doc-review.md`, the "Plans" paragraph: add that the reviewer answers each blind-list item and writes one line per map row, pointing at `handback_lines.py`.
5. `derive-once-review.md`, "Output" and "For the orchestrator": add the owner line, and that a blind scout is sent with every planner and its list pasted into the plan unchanged.

**Acceptance criteria.** Each is a search the reviewer runs on the branch.

- `agent-rules.md` rule 9 holds the word "plan".
- `premise-map.md` holds a heading "## The blind list".
- No page in the task holds the text `PREMISE: <fact>` or `ROW <id>:` (no form is copied).
- Every path the pages name exists once T2, T3 and T4 are merged. The main session's pointer check at its next session start reports no broken pointer from these pages.
- The range changes no file outside `docs\agents\`.

**Tests.** No Hydra build (P28, P29). At the merge the main session runs the two tests that run at every merge to Hydra's `main` (P40), with the binaries the main checkout already holds.

**Merge order.** After T2, T3 and T4.

### T6: The rescan

**Repo:** Hydra, reports only. **When:** 14 days after the last of T1 to T5 merges. It needs the user's go on that day.

**Goal.** Find out whether the share of wrong premises the user had to catch went down.

**Steps.**

1. Use the same method the case list describes: Sonnet scouts read every session card dated in the 14 days after the last merge, and open the transcript of each session whose card points at a plan, handoff or brief. A case is the same four things: a plan, handoff or brief said something wrong; an agent acted on it without opening the source; someone later showed it was wrong; and it was not caught before anyone acted.
2. Cap: five scouts, one round (the case list's own method used five scouts for its 146 cards; this window's card count is not known yet, and the window length of 14 days copies the first window so the two compare). If the window holds more cards than five scouts can read inside their limits, report how many were left unread and do not start a second round without asking.
3. For each case record who found it: the user, an agent, a hook, or a build, test or run.
4. Re-read the first window's cases the same way, so row P34 is settled by the same readers.
5. Report both windows side by side: cases, and the share found by the user.

**Acceptance criteria.**

- The report holds one table with a row per window and a column per finder.
- Every case names its session id and quotes the card or transcript line that shows it.
- The report says how many sessions were judged from the card alone, in each window.
- The report does not call the change a success or a failure from the totals alone, because the counts are a floor.

## Builds and tests, in one place

Hydra builds: zero. The only Hydra change is T5, which edits five pages under `docs\agents\`. A passed build covers a branch until it gains a code commit (P28), and a doc edit is not gated code (P29).

Hook tests are the main session's, run one file at a time from the worktree's full path (P27). T2, T3 and T4 each list their files. None of the three touches the shared files that call for the whole suite.

Reviews: five. One fresh reviewer each for T1, T2, T3, T4 and T5.

## Questions

1. **File these lines as rulings?** The by-hand ruling check runs first and prints the exact question text. The lines, from session 7ff4eef0, go in `docs/agents/rulings/agents-and-workflow.md`:
   - "the plan is a guideline, not the source of truth. if the plan has redundant or unnecessary steps, it is okay to deviate from it"
   - "why does it matter? the plan is not the source of truth. the code and the chart is"

   You will see: two new lines under `## Confirmed` in that file. Agents and pages may then cite them as your ruling. Nothing in Hydra changes. If you choose "Do not file", T1 still quotes the first line from the session card, as your words but not as a ruling.

   **Answered 2026-11-28: "File it" for both lines.** Filed on main in commit 022068af2, dated 2026-11-22. T1 step 3a cites them as rulings.

2. **Build counts: is a sourced number enough?** No gate can say which builds a plan will need before its code exists, and the hook that counted builds per plan was removed on 2026-11-24. This plan makes a build count a number with a row that cites the gate line behind each build, and the claim-checker reads it before you are asked to start. The other choice is a new plan for a tool that takes a list of files and prints the builds they call for.

   You will see, with this plan as it stands: a go question's build count comes with a reason for each build, such as "one build for the joined branch, and one real-app check because two tasks change files under src/ui". Nothing stops a wrong count mechanically.

   **Answered 2026-11-28: "Sourced number (Recommended)".** No tool plan.

3. **Rule 5 and the question gate.** The reviewer of this plan asked whether a claim-checker run after a reviewer's hand-back counts as the "checker" rule 5 rules out. **Answered 2026-11-28: "Yes, allowed (Recommended)"**: the claim-checker reads only the main session's draft question, so the review stays one review, and T4's gate covers reviewer hand-backs too.

Not a question, but a change you will notice once this is built. Every new plan costs one more Sonnet scout, run beside the planner. Every question box that follows a planner's or reviewer's hand-back arrives after one Sonnet claim-checker has run. An executor or reviewer whose hand-back lacks a line is refused and hands back again, up to three times. A stop an agent reports appears on your screen as a system line.

## Out of scope, for the user to approve

- **A hook that checks an unchecked row's Status cell.** Possible, but no case in the list motivates it (suggestion 8).
- **A hook that counts a plan's builds.** Built once and removed; question 2 covers what replaces it (suggestion 11).
- **Anything new for "real runs are the last word".** Rule 14 and the premise page's blocking rule already own it (suggestion 6).
- **A fix for case 30.** A handoff rule that never reached the briefs is an omission, and no line check finds a missing line.
- **Forcing the main session to stop at its own plan's stop.** No hook can see it; T1 writes the rule and T6 measures.
- **A go question typed in chat with no box.** No hook sees it.
- **A different model as critic.** Withdrawn by the main session before this plan.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| The reviewer page stops saying the plan is the contract | "Suggestions", item 1 | T1 | Search: `reviewer.md` holds no "the plan is the contract" and holds "one agent's reading" |
| A plan found wrong holds the merge | "Suggestions", item 1 | T1, T3 | T1's search for the new text; T3's test that an incomplete plan review has its stamp refused |
| An executor's hand-back with no premise, unsourced or owner line is refused | "The hand-back lines" | T2 | T2's tests: missing `UNSOURCED:`, missing `OWNER:`, each refused |
| A premise line's quote must be real | "The hand-back lines" | T2 | T2's three tests: missing file, line past the end, quote not found |
| A broken premise needs a `STOPPED:` line | "The hand-back lines" | T2 | T2's test: `breaks` with no `STOPPED:` is refused |
| An agent's stop is shown to the user directly | "Suggestions", item 9 | T2 | T2's test for the `systemMessage`, and the main session's check after the merge |
| A plan review needs a line per premise row the range wrote | "The hand-back lines" | T3 | T3's tests: case 23's shape; three rows with two lines |
| An unchecked row's line cites what the reviewer read | "Suggestions", item 8 | T3 | T3's test on case 23's shape, refused without the line and passed with a real citation |
| The reviewer answers every blind-list item | "The blind list" | T3 | T3's test: two items, one line, refused |
| A new plan with no blind list is not refused, and the user is told | "The blind list" | T3 | T3's test: stamp recorded, notice names the plan |
| A code review needs the owner line; a documents-only review needs none | "The hand-back lines" | T3 | T3's tests: gated code with no `OWNER:` refused; HTML page passes with no line |
| The quote test has one owner | "The hand-back lines" | T2 | T2 step 1, and the reviewer's derive-once read finds no second quote test in `handback_lines.py` |
| A question box after a planner or reviewer hand-back waits for a claim-checker | "The question gate" | T4 | T4's first test, and the main session's check after the merge |
| A ruling box is let through | "The question gate" | T4 | T4's test: ruling-only box passes, mixed box refused |
| Another session's agents never close this session's gate | "The question gate" | T4 | T4's two normal-work tests |
| No hand-back is refused for ever | "Global constraints" | T2, T3 | T2's test: the fourth hand-back goes through |
| A crash in a new check never blocks | "Global constraints" | T2, T3, T4 | One import-failure test in each task |
| Zero Hydra builds | "Global constraints" | T5 | T5's criterion: the range changes no file outside `docs\agents\` |
| No new hook registration | "Global constraints" | T2, T3, T4 | The reviewer confirms `settings.fragment.json` is not in any range; `test_settings_fragment.py` is unchanged |
| No page copies a line form | "Global constraints" | T1, T5 | The searches for `PREMISE: <fact>` and `ROW <id>:` find nothing |
| Each gate is tested on its own case and on normal work | T2, T3, T4 | T2, T3, T4 | The "case that motivated it" test and the "Normal work" tests in each task |
| The claim-checker treats "reviewed" and "approved" as findings | "Suggestions", item 12 | T1 | Search: `claim-checker.md` holds "Compliance claims" |
| A number gets a Premise map row, a build count included | "Suggestions", items 10 and 11 | T5 | T5's read of `premise-map.md`; the reviewer confirms the sentence is under "Rules for the table" |
| Rule 9 names plans and briefs | T5 step 1 | T5 | Search: rule 9 in `agent-rules.md` holds "plan" |
| The rescan uses the same case definition and reports who found each case | T6 | T6 | T6's criteria: one table, a row per window, a column per finder |
| The rescan is capped | T6 step 2 | T6 | The report states the scouts used and the cards left unread |
| Pages merge after the hooks they describe | T1 and T5, "Merge order" | T1, T5 | T5's pointer criterion; the main session merges T1 and T5 last |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The reviewer's page says the plan is the contract. | code | `C:/Users/Patrick/.claude/agents/reviewer.md:11` `When the change builds a plan task, the plan is the contract.` | checked 2026-11-28 |
| P2: The executor's page asks for a check before building only for a handoff. | code | `C:/Users/Patrick/.claude/agents/executor.md:9` `If your brief points you at a handoff, check its Claims table against the code before you build on it` | checked 2026-11-28, the page's 11 lines read whole |
| P3: The hand-back check acts only for an agent of type reviewer. | code | `C:/Users/Patrick/.claude/gates/percall.py:331` `if data.get("agent_type") != agent_stop.REVIEWER_TYPE or data.get("tool_name") != "SubagentHandback":` | checked 2026-11-28 |
| P4: Every agent's hand-back passes through the hook and is saved. | code | `C:/Users/Patrick/.claude/gates/percall.py:394` `if data.get("tool_name") == "SubagentHandback" and isinstance(message, str):` | checked 2026-11-28 |
| P5: A reviewer's hand-back is refused at most three times. | code | `C:/Users/Patrick/.claude/gates/percall.py:322` `HANDBACK_REFUSAL_CAP = 3` | checked 2026-11-28 |
| P6: The premise check judges a row by its Kind and its Source only. | code | `C:/Users/Patrick/.claude/gates/premise_evidence.py:372-393` `name, kind = row["name"], row["kind"]` | checked 2026-11-28; a search of the file for "Status" found no match |
| P7: The premise check runs inside the stamp check, on the stamped range. | code | `C:/Users/Patrick/.claude/gates/agent_stop.py:342` `why, notes = _plan_problem(folder, fields["base"], key)` | checked 2026-11-28 |
| P8: The main session's instructions make the claim-checker optional. | code | `C:/Users/Patrick/.claude/model-postures.md:5` `You may send a claim-checker to do the checks the memory notes` | checked 2026-11-28 |
| P9: No hook names the claim-checker. A search of the gates folder's Python, markdown and JSON files for "claim-checker" and "claim checker" found nothing. | unchecked | `C:/Users/Patrick/.claude/gates/percall.py` | T4, step 1 repeats the search |
| P10: The claim-checker's list of review-page paragraphs leaves out "Compliance claims". | code | `C:/Users/Patrick/.claude/agents/claim-checker.md:14` `"Unsourced confident claims" and "Decision questions" paragraphs apply.` | checked 2026-11-28 |
| P11: The review page makes "reviewed" a finding unless something sits behind it. | code | `docs/agents/doc-review.md:59` `"reviewed", "no behaviour change" and "preserved" are findings unless` | checked 2026-11-28 |
| P12: The review page already asks the reviewer to list each number beside its source. | code | `docs/agents/doc-review.md:112` `each number you recomputed or traced, and its result` | checked 2026-11-28 |
| P13: The review page's cold read reads the document before the sources. | code | `docs/agents/doc-review.md:41` `Read the document once.` | checked 2026-11-28 |
| P14: The owner map splits finding from planning. | code | `docs/agents/owner-map.md:9` `The map splits finding from planning.` | checked 2026-11-28 |
| P15: The premise page lets an unchecked row name a user question as what settles it. | code | `docs/agents/premise-map.md:47` `row's Status names how it gets settled, in one of three ways` | checked 2026-11-28 |
| P16: The planner's page already says a row a read can settle is settled before the plan is returned. | code | `C:/Users/Patrick/.claude/agents/planner.md:15` `row that a read of the code or the docs can settle is settled before you return the plan` | checked 2026-11-28 |
| P17: The build gate answers one question, about a folder that already exists. | code | `C:/Users/Patrick/.claude/gates/build_rules.py:1` `Does this folder already hold a passing build that covers what is in it now: answered here only.` | checked 2026-11-28, lines 1 to 32 read |
| P18: The hook that judged builds per plan was removed. | code | `C:/Users/Patrick/.claude/gates/README.md:173` `which removed the plan-run gate` | checked 2026-11-28 |
| P19: One line owns which paths are UI code. | code | `C:/Users/Patrick/.claude/gates/review_rules.py:31` `UI_CODE = re.compile(r"(?i)^src/ui/")` | checked 2026-11-28 |
| P20: The stall relay reaches the main session as context, which the user does not see. | code | `C:/Users/Patrick/.claude/gates/stall.py:501` `return common.context(data["hook_event_name"], "\n\n".join(parts))` | checked 2026-11-28 |
| P21: The hook fires for the main session's question box, and its input holds the questions. The Claude Code hooks page on the web lists the question-box tool among the tools the hook matches; nothing on this machine has shown it. | unchecked | `C:/Users/Patrick/.claude/gates/tests/probe_results.md` | T4, step 1 and the check after the merge |
| P22: An agent's record does not hold the agent's type when it is made. | code | `C:/Users/Patrick/.claude/gates/progress.py:101-103` `record = {"first": now, "last": now, "calls": 0, "warned_calls": False,` | checked 2026-11-28 |
| P23: The ruling box's question text has one owner. | code | `C:/Users/Patrick/.claude/gates/ruling_rules.py:74` `QUESTION = "File this ruling in {path}?"` | checked 2026-11-28 |
| P24: The user said the plan is a guideline. | ruling | `docs/sessions/2026-11-22-7ff4eef0.md:25` `the plan is a guideline, not the source of truth. if the plan has redundant or unnecessary steps, it is okay to deviate from it` | checked 2026-11-28 |
| P25: One function already answers which map rows a range wrote. | code | `C:/Users/Patrick/.claude/gates/premise_evidence.py:142` `def rows_in_range(repo, plan_rel, base, tip):` | checked 2026-11-28 |
| P26: In the hooks repo the gated paths are the gates folder, the agents folder and the session-card tools. | code | `C:/Users/Patrick/.claude/.derive-once-gate:1-6` `gate: agents/` | checked 2026-11-28, the file's six lines read whole |
| P27: The hook tests start Python, so only the main session runs them, by the worktree's full path. | code | `C:/Users/Patrick/.claude/gates/README.md:19` `they start Python, so only the main session runs them` | checked 2026-11-28 |
| P28: A passed build covers a branch until the branch gains a code commit. | code | `docs/agents/agent-rules.md:20` `A passed build covers a branch until the branch itself gains a code commit` | checked 2026-11-28 |
| P29: A doc edit is not gated code. | code | `docs/agents/derive-once-review.md:202` `A commit after the review that touches no gated code, such as a doc edit, needs no new derive-once review either` | checked 2026-11-28 |
| P30: The gates' page lists the normal work a gate must let through. | code | `C:/Users/Patrick/.claude/gates/README.md:166-180` `Normal work a gate must let through` | checked 2026-11-28, all nine rows read |
| P31: Rule 5 allows one review and no second checker. | code | `docs/agents/agent-rules.md:11` `There is no separate fixer, no checker and no second round` | checked 2026-11-28 |
| P32: A subagent's calls carry the agent's type in the hook input. | code | `C:/Users/Patrick/.claude/gates/README.md:238` `A subagent's tool calls carry` | checked 2026-11-28 |
| P33: The scout's page already holds one paragraph for a named kind of job. | code | `C:/Users/Patrick/.claude/agents/scout.md:11` `When your brief asks for an owner map` | checked 2026-11-28 |
| P34: The case list's 33 cases and its "about 25 found by the user" are right. The planner opened the cards for cases 8, 13, 16, 20, 22, 23, 24, 25, 30, 32 and 33 and each says what the list says; the other 22 were not opened, and a card only reports. | unchecked | `docs/sessions/2026-11-26-aa0ce9ac.md` | T6, step 4 |
| P35: The user asked for this plan in the words the brief quotes ("how can i make my agents more ambitious and critical ..." and "incorporate all of that into the plan"). The planner found both sentences in this session's transcript on 2026-11-28; no rulings file or session card holds them yet. | unchecked | `docs/sessions/index.md` | T1, step 1 |
| P36: A hook's systemMessage is shown to the user in the desktop app. The Claude Code hooks page on the web says "Warning message shown to the user"; nothing on this machine has shown it for this case. | unchecked | `C:/Users/Patrick/.claude/gates/common.py` | T2, the check after the merge |
| P37: The premise hook's quote test can run on a file on disk at an absolute path. Its reader lists a tree at a git tip; whether it also reads an absolute path outside that tree was not read. | unchecked | `C:/Users/Patrick/.claude/gates/premise_evidence.py` | T2, step 1 |
| P38: Rule 9 names a handoff as another agent's summary, and does not name a plan. | code | `docs/agents/agent-rules.md:15` `A handoff is another agent's summary.` | checked 2026-11-28 |
| P39: The preamble's truth section ends by telling the agent to follow its brief. | code | `docs/agents/brief-preamble.md:105` `This is about claims of fact. Follow your brief's instructions.` | checked 2026-11-28 |
| P40: Two tests run at every merge to Hydra's main, docs-only ones included. | code | `docs/agents/agent-rules.md:7` `Two tests read the whole repo, so they also run at every merge to Hydra's` | checked 2026-11-28 |
