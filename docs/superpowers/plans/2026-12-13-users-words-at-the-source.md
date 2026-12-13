# The user's words at the source

Plan written 2026-12-13 by the planner of task `plan-users-words`, session ba89accf-659e-45ca-8086-f323c2b2955b.

## What the user asked for

The main session wrote the proposal below. The user answered it with: "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b). The proposal is the main session's text, not the user's words. It is copied whole, as a quote block.

> The changes all point at one root problem: your words reach agents second-hand, through the main session's retelling. So the cheapest, highest-value move is to build one thing once, a verbatim copy of your words with a check on every quote, and then plug it into the three places errors get in: briefs, plan reviews and code reviews.
>
> ## Do first: biggest value for the cost
>
> **1. A file of your words, plus a quote check.** This is the foundation. A script copies your messages from the session transcript into a file that survives compaction. A hook then refuses any brief, plan or question box that labels text as your words when that text isn't in the file. It's one script and one hook, with no judgement involved. It would have caught the invented "Time the setup step first" quote outright. It also makes everything below cheaper.
>
> **2. Briefs built from sources.** A brief names its plan task. A script pastes in that task's text and your words verbatim. Anything the main session adds goes under "Main session's reading: verify before acting". This is mostly a script and a template. It targets the biggest growing weak spot: briefs caused about a quarter of the new window's cases.
>
> **3. A brief check per wave.** Before a wave of agents starts, one claim-checker reads all its briefs against the plan and your words. It reports what each brief adds, drops or states without a source. A hook makes sure it ran. That's one Sonnet agent per wave, reusing the claim-checker that already exists. Its job also grows to flag scope narrowing, which covers the question-box relays as well.
>
> **4. Reviews check scope in both directions.** In code review, step 9 gains its mirror: list what your words asked for and show where it's delivered. In plan review, every "out of scope", "deferred" or "approved as drawn" line must quote you. A blind-list item can be dismissed only with a quote or a code line, never a reason alone. All three hang on the hook that already checks hand-back lines, `handback_lines.py`, and on the existing review pages. Scope findings go to you, so the one-reviewer rule (D107) doesn't change.
>
> **5. Measure it.** Run a T6-style rescan two weeks after it goes live. That's five scouts and one report.
>
> ## Later, or only if those fall short
>
> - **Approval only by a clear go** (a button click, not a free-text reply). It's worth doing, but first I'd need to check whether a hook can even see which button you clicked.
> - **Memory notes can't be cited as your rules.** Change 1 already covers part of this, since a note's wording won't match anything you typed.
> - **An outside auditor before each build or merge.** It's effective but costs an agent at every gate. Hold it in reserve.
> - **A firmer cap on session length.** The words file in change 1 removes the worst of the compaction drift.
> - **A written hard stop for executors.** On its own it's just another rule. Change 3 enforces the same thing.
>
> ## How it fits together
>
> Changes 1 to 4 make one plan with one foundation. Change 1 lands first, and the other three build on it in parallel. A few facts need reading before anyone plans:
> - whether a hook already checks quotes against the transcript, so nothing gets built twice;
> - the exact line format `handback_lines.py` checks;
> - how the question gate decides when a claim-checker has run, so the brief gate can reuse it.

The user's earlier words in the same session set the aim. They are: "the user's words and the code are the sources of truth, not the plan", "the reviewers should be aiming to find any holes, gaps, incorrect assumptions, or scope limitations i didn't ask for", "reviews are good and they do work, they just need to go further", and "the biggest weak spot is specifically the briefs that the main session gives to the agents it spawns".

## The problem in plain words

The user's words reach agents through the main session's retelling. A brief can add a rule, drop a request or turn the main session's own offer into "the user said". Nothing today compares a brief with what the user typed. Reviews compare the work with the plan, so a plan that narrowed the request passes.

This plan puts the user's typed words in front of every agent, checks every quote marked as theirs, and makes reviewers show where each request was delivered.

## What the reading found

The proposal listed three facts to read first. Here is what the code says, and where the proposal is wrong.

**A quote check against the transcript already exists.** The ruling gate's words test finds a quote in what the user typed in the session a line names, and falls back to the session card when the transcript is gone (P1). The plan check already hands every Promise map "Chosen by" cell to that same test (P2). So change 1 builds no new quote test. It calls the one that exists, from three new places.

**The check reads the transcript, so the file is only a reading copy.** The proposal says the hook refuses text that "isn't in the file". The existing test reads the transcript every time, and a file would be a second copy that can drift or be edited. So the checks in this plan read the transcript through the existing test. The words file exists for agents and the main session to read. A transcript keeps the user's earlier messages after a compaction (P6), so the script can rebuild the file at any time.

**The check can only judge a quote that is marked.** The existing test needs a session id, and it knows one written form: the words in quote marks followed by `(session <id>)`, or a clicked label in the `chose` form (P7). A hook cannot tell that a sentence such as `the user said "X"` claims to be the user's words without guessing at prose. So the hook judges marked quotes, and readers judge the rest. Question 1 puts this to the user, because the proposal promised a check "with no judgement involved".

**The proposal's example would not have been refused by that hook alone.** "Time the setup step first" was the main session's own offer. The planner's brief quoted it, and the planner's hand-back then wrote that "the user said" it, in plain prose with no session id (P30). The words were never marked as the user's, so a marked-quote check has nothing to refuse there. What would have stopped it is change 2: the built brief puts the offer under a heading that says it is the main session's text, and puts the user's real reply beside it.

**The hand-back line format.** Each line starts with a fixed label. A citation is an absolute path with a line or range in backticks, and a quote in backticks follows it (P11). An executor owes PREMISE, UNSOURCED and OWNER lines (P13). A reviewer owes OWNER, ROW and BLIND lines, and which ones depends on the range its stamp signs (P12). A blind-list item can be dismissed today with `not needed` and any reason at all (P14).

**How the question gate knows a claim-checker ran.** It compares hand-back times in the session's agent records: the newest planner or reviewer hand-back against the newest claim-checker hand-back (P8). Its own page says the weakness: it knows that a claim-checker ran, not that it read this box (P9). The brief gate in this plan does not reuse that rule, because it would carry the same weakness. It ties a brief to the checker's verdict by the brief's fingerprint instead.

**No hook reads a brief today** (P19). An Agent call carries the brief as its prompt, and a Workflow call carries a script, not briefs (P15, P16). So the brief gate judges an Agent launch at the call, and a Workflow agent at its first tool call, the way the reviewer check already does (P17, P18).

**The "quarter" is nearer a fifth.** The proposal says briefs caused about a quarter of the new window's cases. The T6 report's table names a brief in eight of its 41 rows (P27). The plan does not depend on the share.

## Which T6 cases each change would have met

The cases come from `reports/Critical agents T6 rescan (Nov 29-Dec 12).md`. That report is a summary, so each case below is opened in its card or transcript before a test is built from it (P28 to P32).

**Change 1, the marked-quote check.** On its own it would have refused none of the T6 cases that this planner could open. In the one case the proposal names, the false attribution was unmarked prose (P30). Change 1 is the base the other three stand on.

**Change 2, briefs built from sources.** Case 39 of the new window (b1bd4715): the brief would have shown the main session's offer under the main session's heading and the user's reply under the user's heading, so the planner had no quote to credit to the user. Case 8 (ebd2822f): the planner brief turned a handoff line into an "out of scope" section, and the user said "the planner inserted a scope limitation without asking" (P28). In a built brief that handoff line can only sit under "Main session's reading: verify before acting".

**Change 3, the brief check.** Case 8 again: the checker compares the brief with the user's words and reports the exclusion as added. Cases 4 and 34 are of the same kind by the report's wording (a brief that told an executor to accept new refusals, and a brief that asked for a value that should not exist); both are unopened (P32).

**Change 4, scope in both directions.** Case 15 (3719eddf): the user's "account for overlap" became an equal split, and the user said "so when i asked you to account for overlap, thats not what you built" (P29). The code reviewer would have owed a line quoting those words and citing where they were delivered. Case 10 of the first window (97245ab7): "i never approved that scope limitation" (P31). The plan's exclusion would have needed the user's words or a numbered question, and had neither. Case 5 (e9b29b09): the blind scout flagged a stop and the plan kept it; a dismissal would have needed a quote or a code line (P32, unopened).

## Global constraints

Every hook change is in the hooks repo, `C:\Users\Patrick\.claude`, in a worktree under its `worktrees` folder, and gets one fresh reviewer before it reaches `main` (`C:\Users\Patrick\.claude\gates\README.md:170`). The hooks repo stays Python, and only the main session runs its tests (`C:\Users\Patrick\.claude\gates\README.md:23`). A new per-call rule is a module `percall.py` calls, never a new registration (`C:\Users\Patrick\.claude\gates\README.md:148`). A hook that can refuse denies on a crash (`C:\Users\Patrick\.claude\gates\README.md:129`); the question gate is the standing exception and lets the box through (`C:\Users\Patrick\.claude\gates\README.md:21`). These are standing rules, so they have no Promise row.

No task changes Hydra code. The Hydra side is pages under `docs/agents/` and one report. The plan has no live step.

Every test below is built from a real case: a transcript record or a card line saved as a fixture, never a made-up one (`docs/agents/brief-preamble.md:127`).

## The tasks

W1 goes first. W2, W3, W4 and W5 then run at the same time. W6 waits for W3 and W4, because it reads what they write. W7 runs beside them. W8 waits for all of W2 to W6. W9 is a later job.

### W1: The words source

**Repo:** hooks. **Owns:** a new `gates/users_words.py`, its test file `gates/tests/test_users_words.py`, and fixtures.

This module is the one place that turns "text someone wrote" into "is each marked quote the user's". It does three things and adds no test of its own.

It writes the words file. For a session id it reads the transcript with the card tools' `condense` (P5) and writes every message the user typed and every label the user chose, in order, to `gates\state\words\<session id>.md`. Each line is in the marked form, so a line copied out of the file is already a checkable quote. Clicks are written in the `chose` form, never as typed words, as the existing owner does (P4).

It finds marked quotes in any text. A marked quote is a quoted span directly followed by `(session <id>)`, or a `chose` span followed by the same note. The span is the shortest one that ends at the note. The existing test asks whether the quote sits inside a typed message (P3), so a short span cut from a real quote still passes and an invented one still fails.

It judges them. Each marked quote goes to `ruling_rules.Judge.words_problem` (P1), and the answer is that test's own sentence.

It also runs by hand: one command writes the file and prints its path, and one checks a file and prints each refused quote.

**Acceptance criteria.**

1. A fixture cut from the real records of session b1bd4715 holds the main session's "Time the setup step first" offer and the user's typed reply. The offer, marked with that session's id, is refused. The reply, marked the same way, passes. This test fails if the check reads assistant text as the user's. It also settles P30.
2. A label the user clicked passes in the `chose` form and is refused in the typed form. This fails if clicks are read as typed words.
3. A fixture with a compaction record: words typed before it are in the written file, and the compaction summary's text is not. This fails if the writer stops at a compaction or treats a summary as the user's words.
4. A quote that names another session passes when that session's transcript holds it, and passes from the card when the transcript is gone. This is the row "Work reviewed in another session, branch or worktree".
5. The by-hand check gives the same answer when it is started from a worktree folder. This is the row "A check run from a worktree, not the main checkout".
6. Text with no marked quote yields no problem and opens no transcript.
7. With the written words file edited by hand to hold the b1bd4715 offer, the offer is still refused, because the check reads the transcript and never the file.

### W2: The question box

**Repo:** hooks. **Owns:** `gates/question_gate.py`, `gates/tests/test_question_gate.py`.

`question_gate.check` already sees every question box the main session sends (P10). It gains one step: every string in the box goes to W1's check, whether or not the planner-and-reviewer rule has the gate closed. A refused quote denies the box and names the quote and the test's reason.

**Acceptance criteria.**

1. A box holding the b1bd4715 offer marked as the user's words is denied, and the denial names the quote. A box holding the user's real reply, marked, goes through.
2. A box with no marked quote is judged exactly as today.
3. With `users_words.py` missing or raising, the box goes through and the note names the error. This is the row "The merge that removes the gate itself".
4. A box that only files a ruling still goes through.
5. The main session times this check once on the largest transcript on disk and reports the time beside the timeout `percall.py` is registered with. If the check is slower than that timeout, stop and report; do not merge. This settles P33.

### W3: The brief builder

**Repo:** hooks. **Owns:** a new `gates/brief_build.py`, `gates/tests/test_brief_build.py`.

The main session stops writing briefs by hand. It runs this script, which writes the brief file. The file has fixed parts in a fixed order. First come the preamble pointer, the task id, the session id and the agent type. Then `## The user's words` holds the session's words file, whole. Then `## What the user asked for` and `## The plan task` hold those two sections of the plan, copied from the plan at a commit the caller names. Between those, `## Where the work is` holds the job's mechanical facts, passed as fields the script checks before it writes: the worktree folder (must exist), the branch (must exist there), the commit to build on or review (must be a commit there), the scratch folder and the tests the agent may run. Without this part the launch sentence of W6 leaves a reviewer or executor no place to be told its folder and commit, and the only home left would be the heading that says "verify before acting". Last, `## Main session's reading: verify before acting` holds whatever the main session passes in a file of its own.

A job with no plan, such as a scout or a small direct request, is built with no plan parts. Its brief holds the user's words and the main session's reading.

A card writer works on past sessions, not on this session's request, and its own page says its prompt only names its batch (`C:\Users\Patrick\.claude\agents\card-writer.md`, lines 9-10). Its brief is built with no user's-words part and no plan parts: `## Where the work is` holds the batch the start-of-session hook names, and nothing else. The brief check (W6) reads it like any other brief.

The script records each brief it builds by its fingerprint, in the session's state folder. A brief edited by hand afterwards has a new fingerprint, so it is no longer a built brief. The script prints the one sentence the launch must use, which names the brief's path.

**Acceptance criteria.**

1. The user's-words part of a built brief equals the words file character for character, and the plan parts equal `git show <commit>:<plan>` for those sections. This fails if the script trims, reorders or rewords anything.
2. Text passed as the main session's reading appears only under its heading. This fails if any of it lands in another part.
3. A task id the plan has no `### <id>:` heading for is refused with a sentence, and no file is written. A worktree folder, branch or commit that does not exist is refused the same way.
4. A brief with no plan builds and is recorded. This is the row "The step the gate was built for sitting outside the plan's phase table".
5. A plan read from a worktree path builds the same brief as from the main checkout at the same commit.
6. A built brief changed by one character no longer matches any recorded fingerprint.
7. A task of a plan that holds an `## Owner map` is built with no reading part, and a non-empty reading file is refused with a sentence. The user's rule for such briefs is "gives the user's requirement in the user's own words and names the engine values it points at. It never adds the main session's own sentence about how to apply them" (`docs/agents/agent-rules.md:25`), and the reading part would break it.
8. A card-writer brief builds with only the batch under `## Where the work is`, is recorded, and passes W6. This fails if the builder demands a words file for it.

### W4: The hand-back lines

**Repo:** hooks. **Owns:** `gates/handback_lines.py`, `gates/agent_stop.py`, `gates/tests/test_handback_lines.py`, `gates/tests/test_agent_stop.py`.

`handback_lines.py` stays the one home of every line form (P11). It gains four things.

A code reviewer owes ASKED lines when its range changes a gated code file. Each line holds the user's words as a marked quote, then either a citation with a quote and the word `delivered`, or the words `not delivered` and what is missing. A range that delivers nothing the user worded, such as a version bump, takes one `ASKED: none` line with a reason. The marked quote goes to W1's check and the citation to the existing citation test.

A plan reviewer owes NARROWS lines when its range changes a plan. Each line names a place where the plan does less than the proposal it quotes, and carries a marked quote or `question N`. A plan that narrows nothing takes one `NARROWS: none` line saying what was read.

A blind-list item can no longer be dismissed with a reason alone (P14). `not needed` must carry a citation with a quote, or a marked quote that passes W1's check.

A claim-checker owes one BRIEF line per brief it read, naming the brief's fingerprint and ending `clean` or `findings`. The check confirms each fingerprint is a built brief of some session and returns the clean ones, so W6 can record them.

Every `not delivered` line and every NARROWS line that names a place must reach the user's screen. Today it would not: the notice a passing hand-back leaves holds only its `STOPPED:` lines, the rules it listed as unsourced and the lines missing at the cap, and the user's screen gets only the first and last (P37). So this task also changes the record writer in `agent_stop.py` and `handback_lines.user_notice`, the owner of that split, so these two kinds of line are written into the notice of a passing reviewer hand-back and are part of what the user's screen gets. The reviewer fixes none of them, as its page already says for a finding that needs the user (`docs/agents/doc-review.md:102`). The proposal promised "Scope findings go to you", and this is the code that does it.

**Acceptance criteria.**

1. A code review hand-back for a gated code range with no ASKED line refuses the stamp line. One with a real marked quote and a citation whose quote is on disk passes. One whose marked quote the user never typed is refused, using the W1 fixture.
2. An ASKED line built from the 3719eddf card's words (P29) with `not delivered` passes the check, and `user_notice` returns that line, so the user's `systemMessage` holds it. The same holds for a NARROWS line that names a place. A notice holding only STOPPED lines and unsourced rules is unchanged. This fails if a scope finding is swallowed.
3. `ASKED: none` with a reason passes for a range whose only change is a version bump. This is the row "A release whose only change is the version bump".
4. `BLIND B1: not needed | <reason only>` refuses the stamp line. The same line with a citation and quote passes, and so does one with a real marked quote.
5. A plan range with no NARROWS line refuses the stamp line. `NARROWS: none` with what was read passes. A NARROWS line citing `question 3` in a plan with no item 3 is refused.
6. A range of documents only, with no plan and no gated code, owes none of the new lines. An HTML page in the range changes nothing. This is the row "A reviewed HTML page, not a `.md` file".
7. A BRIEF line whose fingerprint no builder recorded is refused. A `findings` line records nothing as clean.
8. Lines are owed by what the range changed, never by who committed it. The same range committed under another author owes the same lines. This is the row "A plan a planner wrote and the main session committed under its own name".

### W5: The plan checks

**Repo:** hooks. **Owns:** `gates/premise_evidence.py`, `gates/tests/test_premise_evidence.py`.

The plan check already judges the rows a reviewed range added or changed (P2, P20). It gains two things.

Every marked quote on a plan line the range added or changed goes to W1's check. A refused quote refuses the stamp, in the same refusal that names failing rows today.

A plan's exclusions sit in one table under a heading that is exactly `## Out of scope`, and the table has a "Chosen by" column. The proposal named three kinds of line that must quote the user: "out of scope", "deferred" and "approved as drawn". All three kinds are rows of this one table, the kind written in the Item cell. A hook cannot find such a line written elsewhere in prose, so the plan reviewer does, and it is a finding (W7 puts that in the page). Each row the range added or changed is judged by the test Promise rows already get: the user's words, or `question N` (P2). A table with no such column fails every judged row.

**Acceptance criteria.**

1. A plan line that marks the b1bd4715 offer as the user's words refuses the stamp. The user's real reply, marked, passes.
2. An Out of scope row whose Chosen by cell is empty, a reading, or the plan's own text refuses the stamp. A row with a real marked quote passes. A row citing a question the plan holds passes.
3. A fixture plan with the 97245ab7 exclusion and no words of the user's for it (P31) is refused. This is the case the check was built for.
4. A line the range did not add or change is not judged, whatever it holds. A reviewer's edit that only rewrites a path on a line with a real quote passes. This is the row "A reviewer's edit that only rewrites paths in rows someone else wrote".
5. A plan with no Out of scope heading is not refused for lacking one.
6. When W1's module cannot load, the stamp is recorded and the notice says the check could not run, as the plan check does today for its own failure.

### W6: The brief gate

**Repo:** hooks. **Owns:** a new `gates/brief_gate.py`, `gates/percall.py`, `gates/tests/test_brief_gate.py`, `gates/tests/test_percall_handback.py`. **Waits for:** W3 and W4.

This gate makes sure an agent starts only on a built brief that a claim-checker read and found clean.

When a claim-checker hands back, `percall.py` runs W4's check on its BRIEF lines and records each clean fingerprint. The record is keyed by fingerprint alone, so a brief cleared in one session counts in another when its text is the same, character for character.

When the main session launches an agent with the Agent tool, the prompt must be exactly the sentence the builder printed. The brief it names must be a built brief, must be cleared, and must pass W1's check on its marked quotes. Otherwise the launch is denied, and the denial says which of the three failed and what to do.

A Workflow call holds a script, so the gate cannot judge it at the call (P15). It judges each Workflow agent at its first tool call instead, as the reviewer check does (P17, P18). The text the agent was given must name exactly one built, cleared brief. If not, every call but its hand-back is refused with the reason. What a Workflow script adds around the brief's path is not judged by the hook (P34), so the claim-checker is given the script too.

A claim-checker's own launch is never held, or nothing could start. Every other agent type is held, card writers included, because the approved proposal says "Before a wave of agents starts, one claim-checker reads all its briefs" with no exception by type. A brief the checker faults is rebuilt, and the rebuilt brief is a new fingerprint that needs its own check: the proposal says "A hook makes sure it ran", and a changed brief was not read.

**Acceptance criteria.**

1. An Agent launch whose prompt names a built, cleared brief goes through. One that names a brief nobody cleared is denied. One whose brief was edited after the check is denied. One whose prompt holds any text beyond the builder's sentence is denied.
2. A built, cleared brief holding the b1bd4715 offer marked as the user's words is still denied at launch.
3. A claim-checker launch goes through with no brief record at all.
4. A brief cleared in another session passes when the text is identical. This is the row "Work reviewed in another session, branch or worktree".
5. The gate reads no branch and no commit, so a move of `main` between the check and the launch changes nothing. A test moves `main` in a fixture repo and launches. This is the row "`main` moving while several sessions work".
6. A brief built with no plan can be cleared and launched. This is the row "The step the gate was built for sitting outside the plan's phase table".
7. A Workflow agent whose given text names one built, cleared brief passes its first call. One whose text names none, or two, has its calls refused and can still hand back. The fixture is a real Workflow agent transcript. The executor's first step reads where the script's task text sits in that transcript and reports it; this settles P34.
8. With `brief_gate.py` removed in the same change as its call in `percall.py`, a session holding built but unlaunched briefs can launch. This is the row "The merge that removes the gate itself, while another session has work open under it".
9. A claim-checker hand-back with a `findings` line records nothing, and the launch of that brief stays denied.

### W7: The Hydra pages

**Repo:** Hydra, docs only. **Owns:** `docs/agents/brief-preamble.md`, `docs/agents/derive-once-review.md`, `docs/agents/doc-review.md`, `docs/agents/premise-map.md`, `docs/agents/agent-rules.md`.

Each page says what changed for its reader and points at the owner file. No page copies a line form.

The preamble says a brief has built parts, which part is whose, and that anything under the main session's heading is a claim to verify. It also says the user's words are written only in the marked form. Step 9 of the code review page gains its mirror: list what the user's words asked for and show where each is delivered. The doc review page's "Plans" paragraph says every "out of scope", "deferred" or "approved as drawn" line sits in the Out of scope table, that one found anywhere else is a finding, and that a blind-list item is dismissed only with a quote or a code line. The premise map page gives the Out of scope table's shape and updates "The blind list".

**Acceptance criteria.**

1. `hydra_pointers.exe --rev <branch> --since main` prints nothing for the branch.
2. The reviewer opens each owner file a page names and confirms the page says nothing the owner does not.

### W8: The hooks pages

**Repo:** hooks. **Owns:** `gates/README.md`, `model-postures.md`, `agents/claim-checker.md`, `agents/planner.md`, `agents/reviewer.md`, `agents/executor.md`, `agents/scout.md`. **Waits for:** W2 to W6.

The README gains a paragraph for each new file. The posture page tells the main session to build briefs with the script, to send the claim-checker before a wave, and to rebuild and read the words file after a compaction. It drops the sentence that no hook reads a brief (P19).

The claim-checker's page changes most. Today it says it never reads a plan (P22). Now it reads the plan task a brief names and the user's words, and reports what each brief adds, drops, narrows or states without a source. It does the same for a draft question box. It still fixes nothing.

**Acceptance criteria.**

1. Every file, function and constant the pages name exists on the join branch. The reviewer opens each one.
2. The reviewer reads each changed agent page against the hook that enforces it and says where they differ.

### W9: The rescan

**Repo:** Hydra, reports only. **When:** 14 days after the last of W1 to W8 merges (P25). It needs the user's go on that day.

It repeats task T6 of the critical-agents plan with the same method, case definition and cap of five scouts in one round (P26). It adds one column: for each new case, which of this plan's checks was in its path, and whether that check fired.

**Acceptance criteria.**

1. The report meets the four acceptance criteria of that plan's T6.
2. Every new case that passed through a brief, a plan review or a code review says which check it met and what the check did.
3. The report does not call the change a success or a failure from the totals alone.

## Builds and tests, in one place

No task asks for a Hydra build. The main session runs each hooks task's own test file on its branch, then the whole hook suite once on the join, because W6 changes `percall.py`, which every call runs through. W7 needs only the pointer check.

## Out of scope

The user approved a proposal that put these five under "Later, or only if those fall short". The source is `C:\Users\Patrick\AppData\Local\Temp\claude\s\832435677980\scratchpad\approved-proposal-2026-12-13.md`, copied whole above.

| Item | Chosen by |
|---|---|
| Approval only by a clear go | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| Memory notes can't be cited as the user's rules | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| An outside auditor before each build or merge | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| A firmer cap on session length | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| A written hard stop for executors | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |

One more thing is outside what any hook here can see: what the main session types to the user in chat. No hook reads it (P21), and the proposal did not name it. The user has not chosen to leave it out, so question 2 asks.

## Questions

1. **Marked quotes only.** The hook judges a quote written with its session id, in the form the rulings already use. It refuses a marked quote you never typed, in a question box, a plan or a brief. It cannot see a plain sentence that says you said something, with no session id. Those are left to the claim-checker before a wave and to the reviewer, who may notice and report them; no required line forces that, and a claim-checker's report goes to the main session, not to you. What you would see: an invented marked quote is refused on the spot and never reaches you; an unmarked one is caught only if a checker or reviewer notices it. The proposal said "no judgement involved", and this is less than that. Is that acceptable, or should the plan stop here?

2. **The main session's chat.** What the main session types to you in chat, such as a go question or a summary of what you said, is read by no hook (P21), and the proposal did not name it. You called the main session "a significant weak spot". As planned, the claim-checker already reads a go question when the main session sends it a draft (P22), but nothing makes the main session send one. What you would see: a chat sentence that misquotes you is caught only if the main session sends it to the checker first. Is that acceptable, or do you want a plan for chat text as well? No hook reads chat today, and whether the harness lets a hook see the main session's chat at all is unchecked; a plan for it would settle that first.

(Which agents wait for the brief check is not a question. The approved proposal says "Before a wave of agents starts, one claim-checker reads all its briefs", with no exception by type, so every type but the claim-checker waits, card writers included; W3 gives a card writer its own built form. A brief the checker faults is not a question either. The proposal says "A hook makes sure it ran", so a rebuilt brief is a new brief and needs its own check. W6 says so.)

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A marked quote the user never typed is refused in a question box | W2, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W2 | `test_question_gate.py`: the b1bd4715 offer, marked, is denied |
| A marked quote the user never typed refuses a plan's stamp | W5, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W5 | `test_premise_evidence.py`: the same fixture on a plan line |
| A marked quote the user never typed stops an agent's launch | W6, criterion 2 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: a cleared brief holding it is denied |
| Every quote check reads the transcript, never the words file | W1, criterion 7 and "What the reading found" | "the user's words and the code are the sources of truth, not the plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W1 | `test_users_words.py`: with the words file edited to hold the offer, the offer is still refused |
| Only marked quotes are judged by a hook | "What the reading found", third finding | question 1 | W1 | `test_users_words.py`, criterion 6: unmarked text yields no problem |
| A built brief's copied parts equal their sources character for character | W3, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W3 | `test_brief_build.py`: compare with the words file and `git show` |
| The main session's additions sit only under their own heading | W3, criterion 2 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W3 | `test_brief_build.py`: the reading text appears in no other part |
| A brief edited after it was built or checked is not launched | W6, criterion 1 | "the biggest weak spot is specifically the briefs that the main session gives to the agents it spawns" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: one changed character denies the launch |
| No agent but a claim-checker starts on a brief no claim-checker cleared | W6, criteria 1, 3 and 7 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: uncleared Agent launch denied, uncleared Workflow agent refused, claim-checker passes |
| A faulted brief is not launched until a fresh check clears it | W6, criterion 9 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: a `findings` line records nothing |
| The words file is written from the transcript and keeps words typed before a compaction | W1, criterion 3 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W1 | `test_users_words.py`: the compaction fixture |
| The claim-checker flags scope narrowing, in briefs and in question boxes | W8, "The claim-checker's page" | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W8 | The reviewer reads the page against the hook, W8 criterion 2 |
| Step 9 of the code review gains its mirror, and the plan review page says an exclusion needs the user's words | W7 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W7 | The reviewer reads each page against its owner, W7 criterion 2 |
| A code reviewer shows where each thing the user asked for was delivered | W4, criterion 1 | "the reviewers should be aiming to find any holes, gaps, incorrect assumptions, or scope limitations i didn't ask for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: no ASKED line refuses the stamp |
| Every exclusion in a plan carries the user's words or a numbered question | W5, criteria 2 and 3 | "the reviewers should be aiming to find any holes, gaps, incorrect assumptions, or scope limitations i didn't ask for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W5 | `test_premise_evidence.py`: the 97245ab7 fixture is refused |
| A plan reviewer states each place the plan narrows the proposal | W4, criterion 5 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: no NARROWS line refuses the stamp |
| A blind-list item is never dismissed with a reason alone | W4, criterion 4 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: reason-only `not needed` refuses the stamp |
| A scope finding reaches the user's screen and the reviewer does not fix it | W4, criterion 2 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_agent_stop.py` and `test_handback_lines.py`: `user_notice` returns the `not delivered` line (P37) |
| The rescan runs 14 days after go-live, with five scouts in one round, on the user's go | W9 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W9 | The report's own table and its count of scouts, read by its reviewer |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The ruling gate's words test already checks a quote against what the user typed in the session it names. | code | `C:\Users\Patrick\.claude\gates\ruling_rules.py:223` `None when the line's words are the user's in the session it names, else what is wrong.` | checked 2026-12-13 |
| P2: The plan check hands each Chosen by cell to that same test. | code | `C:\Users\Patrick\.claude\gates\premise_evidence.py:531` `why = words_judge().words_problem(fields)` | checked 2026-12-13 |
| P3: A quote passes when it sits inside one thing the user typed, after white space is collapsed. | code | `C:\Users\Patrick\.claude\tools\session_cards\common.py:342` `return bool(q) and any(q in s for s in said)` | checked 2026-12-13 |
| P4: The typed-words list leaves clicks out. | code | `C:\Users\Patrick\.claude\tools\session_cards\common.py:334` `if m.get("source") not in NOT_TYPED_SOURCES` | checked 2026-12-13 |
| P5: The card tools' `condense` reads one transcript and returns the user's text. | code | `C:\Users\Patrick\.claude\tools\session_cards\prepass.py:65` `Returns (meta, turns, user_text).` | checked 2026-12-13 |
| P6: A transcript keeps earlier records after a compaction, and the card tools know the record that marks one. The transcript of session 14c20574 holds that marker five times, the first on line 2656 of 23565, read with grep. | code | `C:\Users\Patrick\.claude\tools\session_cards\common.py:67` `CONTINUED = "This session is being continued from a previous conversation"` | checked 2026-12-13 |
| P7: The quote form is anchored to a whole line body, so finding a marked quote inside prose needs a span finder. | code | `C:\Users\Patrick\.claude\tools\session_cards\common.py:104` `QUOTE = re.compile(r'^"(?P<q>.*)"' + RULING_NOTE)` | checked 2026-12-13 |
| P8: The question gate decides by comparing hand-back times in the session's agent records. | code | `C:\Users\Patrick\.claude\gates\question_gate.py:53` `if newest_closing is None or (newest_check is not None and newest_check >= newest_closing[0]):` | checked 2026-12-13 |
| P9: The question gate does not know that the claim-checker read the box. | code | `C:\Users\Patrick\.claude\gates\README.md:21` `the gate knows that a claim-checker ran, not that it read this box` | checked 2026-12-13 |
| P10: The question gate reads the box's questions from the tool input. | code | `C:\Users\Patrick\.claude\gates\question_gate.py:66` `questions = (tool_input or {}).get("questions") if isinstance(tool_input, dict) else None` | checked 2026-12-13 |
| P11: `handback_lines.py` is the one home of the line forms. | code | `C:\Users\Patrick\.claude\gates\handback_lines.py:3` `This file is the one home of the line forms.` | checked 2026-12-13 |
| P12: A reviewer's lines are checked once per stamp line, by `check_review`. | code | `C:\Users\Patrick\.claude\gates\handback_lines.py:303` `def check_review(report, plans, map_ids, owner_needed):` | checked 2026-12-13 |
| P13: Only the executor has an entry in the per-type checks today. | code | `C:\Users\Patrick\.claude\gates\handback_lines.py:255` `CHECKS = {EXECUTOR_TYPE: _executor}` | checked 2026-12-13 |
| P14: A blind-list item is dismissed today with any reason. | code | `C:\Users\Patrick\.claude\gates\handback_lines.py:328-329` `if _BLIND_NOT_NEEDED.match(answer): continue` | checked 2026-12-13 |
| P15: A Workflow call holds a script, not briefs. | code | `C:\Users\Patrick\.claude\gates\README.md:51` `because the main session's Workflow call holds a script, not briefs` | checked 2026-12-13 |
| P16: An Agent call's prompt is the child's first message; a Workflow agent's first message wraps the brief. | code | `C:\Users\Patrick\.claude\gates\tests\probe_results.md:28` `Yes for Agent dispatches, live, twice. No for Workflow-launched agents` | checked 2026-12-13 |
| P17: A subagent's calls carry its agent type, and the main session's do not. | code | `C:\Users\Patrick\.claude\gates\README.md:244` `the main session's carry neither` | checked 2026-12-13 |
| P18: A Workflow reviewer is already judged at its first tool call that finds its transcript. | code | `C:\Users\Patrick\.claude\gates\review_dispatch.py:150` `The Workflow reviewer's one decision, made at its first tool call that finds its transcript and` | checked 2026-12-13 |
| P19: No hook reads a brief today. | code | `C:\Users\Patrick\.claude\model-postures.md:5` `No hook reads the brief, so the brief only tells the reviewer what to review` | checked 2026-12-13 |
| P20: The plan check judges plans under two folders of Hydra. | code | `C:\Users\Patrick\.claude\gates\premise_evidence.py:38` `PLANS_DIRS = ("docs/plans/", "docs/superpowers/plans/")` | checked 2026-12-13 |
| P21: The posture page says a go question typed in chat is seen by no hook. | code | `C:\Users\Patrick\.claude\model-postures.md:5` `or on a go question typed in chat, which no hook sees` | checked 2026-12-13 |
| P22: The claim-checker's page says it never reads a plan, and already takes a brief as a draft. | code | `C:\Users\Patrick\.claude\agents\claim-checker.md:14` `because you never read a plan` and `C:\Users\Patrick\.claude\agents\claim-checker.md:12` `says what kind of draft it is (a go question, a question box or a brief)` | checked 2026-12-13 |
| P23: Step 9 of the code review lists visible changes and asks for the words that asked for each; it has no step in the other direction. | code | `docs/agents/derive-once-review.md:59` `List every change in the range that a player can see` | checked 2026-12-13, lines 42 to 62 read |
| P24: The plan reviewer already compares the plan with the proposal the user answered. | code | `docs/agents/doc-review.md:65` `Every place the plan narrows it, swaps a part of it or drops a part of it is a finding` | checked 2026-12-13 |
| P25: The first rescan ran 14 days after its changes merged and needed the user's go that day. | code | `docs/superpowers/plans/2026-11-28-critical-agents.md:280` `14 days after the last of T1 to T5 merges` | checked 2026-12-13 |
| P26: That rescan's cap was five scouts in one round. | code | `docs/superpowers/plans/2026-11-28-critical-agents.md:287` `Cap: five scouts, one round` | checked 2026-12-13 |
| P27: The T6 report's table of 41 new cases names a brief in eight rows: 2, 4, 8, 12, 26, 32, 34 and 41. | code | `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:87` `The executor brief judged activations` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:89` `Main's brief told the executor` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:93` `The planner brief turned a handoff line` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:97` `an executor was briefed to invent one` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:111` `The research brief never asked how fills spawn` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:117` `W2b was briefed on reading your reply` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:119` `The G5 brief asked for a Stage Tour offset value` `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:126` `T4's brief missed a stored-Expert settings test` | checked 2026-12-13 |
| P28: In session ebd2822f the user objected to a scope limit a planner added. | ruling | `docs/sessions/2026-11-30-ebd2822f.md:20` `the planner inserted a scope limitation without asking` | checked 2026-12-13 |
| P29: In session 3719eddf the user said the built split was not what "account for overlap" asked for. | ruling | `docs/sessions/2026-12-03-3719eddf.md:24` `so when i asked you to account for overlap, thats not what you built` | checked 2026-12-13 |
| P30: In session b1bd4715 "Time the setup step first" was the main session's offer, the planner's hand-back wrote that the user said it, and the user never typed it. Grep of that session's transcript found the offer in the main session's text and the hand-back sentence. Whether any of the 25 matching records is a typed message was not settled, because that needs the card tools' reader, which an agent may not run. | unchecked | `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:124` | W1 |
| P31: In session 97245ab7 the user rejected a scope limit nobody had asked them about. | ruling | `docs/sessions/2026-11-22-97245ab7.md:22` `i never approved that scope limitation` | checked 2026-12-13 |
| P32: Cases 4, 5 and 34 of the T6 report's new window happened as the report says. Only the report was read for them. | unchecked | `reports/Critical agents T6 rescan (Nov 29-Dec 12).md:89` | W4 |
| P33: The words test on the largest live transcript finishes inside the timeout `percall.py` is registered with. Nothing was timed. The registered timeout is 10, read at the lines named. | unchecked | `C:\Users\Patrick\.claude\gates\settings.fragment.json:141-143` `"timeout": 10,` | W2 |
| P34: A Workflow agent's transcript holds the script's task text before its first tool call. One real transcript was opened (session 279f1780): its first record is the harness's relay of the user's request and says the computed task text follows in the next turn. That next record was not read. | unchecked | `C:\Users\Patrick\.claude\gates\README.md:244` | W6 |
| P35: The planner's page already tells a planner to move an unhomed promise to an "Out of scope" list for the user to approve. | code | `C:\Users\Patrick\.claude\agents\planner.md:11` `move it to an "Out of scope" list for the user to approve` | checked 2026-12-13 |
| P36: The hooks repo gates `gates/`, `agents/` and the session-card tools, so each hooks task needs one fresh reviewer. | code | `C:\Users\Patrick\.claude\gates\README.md:170` `So a change to any of them needs one fresh reviewer before it reaches` | checked 2026-12-13 |
| P37: The user's screen gets only a notice's `STOPPED:` lines and the lines missing at the cap; `user_notice` owns that split. | code | `C:\Users\Patrick\.claude\gates\handback_lines.py:129-131` `The part of a notice text (RECORD_FIELD) that the user's screen gets: its STOPPED lines and the lines` | checked 2026-12-13 |
| P38: The stamp and hand-back checks run at the `SubagentHandback` call, inside `percall.py`. | code | `C:\Users\Patrick\.claude\gates\percall.py:357` `if data.get("tool_name") != "SubagentHandback":` | checked 2026-12-13 |

## Blind list

The user thinks reviewers are "too trusting" and should be "adversarial auditors": the user's words and the code are the sources of truth, not the plan, and a reviewer should hunt for "holes, gaps, incorrect assumptions, or scope limitations i didn't ask for". The user wants this added to the current review setup ("reviews are good and they do work, they just need to go further"), not a replacement. The user also named two weak spots beyond the reviewers: the main session, and above all "the briefs that the main session gives to the agents it spawns". The job is to pick and plan the highest-value, lowest-cost changes from that discussion. The evidence behind it is the T6 rescan: after the 2026-11-29 changes, the user still found 25 of 41 wrong-fact cases first, and most new cases were scope and design read into the user's words, which the existing checks cannot see because they only test whether a quoted line exists. A plan for this must keep the one-review rule, must not lean on more prose rules that agents can ignore, and must put its checks where code or a hook enforces them.

| ID | What any plan must stand on | Where I read it |
|---|---|---|
| B1 | The job's scope is only what the user typed: reviewers as adversarial auditors; user's words and code as truth; hunt holes, gaps, wrong assumptions, unasked scope; fold into the current review setup; address the main session; address briefs as the biggest weak spot; pick highest value for lowest cost. The "previous suggestions" the user refers to exist only in chat, so a plan that adds anything beyond these words (a design the user never chose) needs the user's own words or a question, per rule 12. | `C:\Users\Patrick\AppData\Local\Temp\claude\s\832435677980\scratchpad\users-words-2026-12-13.md` lines 8-14; agent rule 12 in `docs/agents/agent-rules.md` line 18 |
| B2 | Today's reviewer is built around the plan as the contract: it checks "what the task promised to deliver ... sentence by sentence", and treats the plan's claims about code and the user's words as facts to open. So the starting point is a reviewer that is already half-skeptical of plan facts but audits promises, not what the user left out or what the plan added. | `C:\Users\Patrick\.claude\agents\reviewer.md` line 11 |
| B3 | A plan's reviewer already compares the plan with the proposal the user answered (under `## What the user asked for`), and every narrowing, swap or drop is a finding. That exists for plans only. Code reviews have no equivalent comparison against the user's words. | `docs/agents/doc-review.md` line 65; `C:\Users\Patrick\Downloads\Hydra\hydra-test\docs\agents\derive-once-review.md` lines 59 (step 9 asks for the user's words only for player-visible changes) |
| B4 | For a code review, the user's words reach the reviewer only through what the main session writes in the brief ("the words your brief quotes"). No hook reads a brief; the only brief fact any hook touches is `subagent_type` and `isolation` on a reviewer dispatch. So whatever the main session leaves out of a brief, no reviewer and no hook can see. | `docs/agents/derive-once-review.md` line 59 and line 228; `C:\Users\Patrick\.claude\model-postures.md` line 5 ("No hook reads the brief"); `C:\Users\Patrick\.claude\gates\review_dispatch.py:104-112` (`body` reads only `subagent_type` and `isolation`); `C:\Users\Patrick\.claude\gates\README.md` line 49 |
| B5 | The brief is the main session's own writing, and it is an agent summary under rule 9 ("A plan and a brief are another agent's summary too"). The checker that reads a brief is the claim-checker, but it is optional for a brief: the hook forces it only before a question box after a planner/reviewer hands back; a brief or a chat go-question is "no hook sees". | `docs/agents/agent-rules.md` line 15; `C:\Users\Patrick\.claude\model-postures.md` line 5; `C:\Users\Patrick\.claude\gates\README.md` line 21; `C:\Users\Patrick\.claude\agents\claim-checker.md` line 3 |
| B6 | The user has already ruled on how briefs for plan-type work are built: they give the user's requirement in the user's own words, name the engine values, and add no sentence of the main session's own about how to apply them; memory notes add that a rule the user asked to plan goes in whole and that an unasked visible change must never be listed as a requirement in a brief. A change to briefs must not contradict these. (The memory notes are session notes, not rulings; the first rule is from agent-rules, user-approved "Yes, write them".) | `docs/agents/agent-rules.md` line 25; memory `the-rule-the-user-asked-to-plan-goes-in-the-brief.md` and `side-effects-are-questions.md` in `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\memory\` |
| B7 | One review per change, then done (D107): one fresh reviewer fixes its own findings, commits, signs off; nothing goes back to the executor, no second round. Only exception: a reviewer's C++ fix that fails the build gets a fresh executor and a fresh reviewer of only that fix. An adversarial pass must live inside that one review, or the user must be asked to change D107. | `docs/agents/agent-rules.md` line 11 (rule 5); `docs/agents/derive-once-review.md` line 97; `C:\Users\Patrick\.claude\agents\reviewer.md` line 9 |
| B8 | A reviewer has a hard budget: warning at 100 calls or 20 minutes, hard stop at 150 calls or 30 minutes, and at the warning it stops fixing, signs off and lists unfixed findings under Notes. More audit duties cost reviewer time and must fit this limit, and Sonnet is the reviewer's model. | `docs/agents/brief-preamble.md` line 75; `docs/agents/agent-rules.md` lines 7 and 8 (rules 2 and 7); `C:\Users\Patrick\.claude\agents\reviewer.md` line 4 |
| B9 | The reviewer cannot fix a finding that needs the user (a new number, a visible change, a choice between behaviours); it writes it under Notes as a question. A visible change with no quote of the user's words is marked "not asked" and holds the merge until the user answers. Unasked scope is already handled this way for visible changes only; non-visible scope additions (extra behaviour, extra files, narrowed requests) have no such rule. | `docs/agents/derive-once-review.md` lines 59, 115 (and 228 for what the main session does with "not asked"); `docs/agents/agent-rules.md` line 18 |
| B10 | What a hook can and cannot judge is limited. The stamp hook checks that hand-back lines exist and that cited quotes are found in cited lines; it "cannot check that the reviewer understood the line" and the premise check does not test whether a plan narrowed the user's ask. Any new check that depends on judgement (e.g. "did the reviewer really look for holes") cannot be enforced by a hook; only a form a hook can test (a line present, a quote real) can. User rule: no quotas, zero is a valid answer, a label is not a check. | `C:\Users\Patrick\.claude\gates\README.md` lines 69-73; `docs/superpowers/plans/2026-11-28-critical-agents.md` line 52; `docs/agents/premise-map.md` lines 39-45 and 125-127; memory `labels-are-not-reasons.md` (TOP RULE, a session note) |
| B11 | The existing hand-back lines (PREMISE, UNSOURCED, OWNER; for plans a line per Premise-map row and per blind-list item) are owned by `handback_lines.py`, and their forms must not be copied into pages. A new required line or form belongs in that one owner, with tests under `gates\tests`. | `docs/agents/brief-preamble.md` line 109; `docs/agents/doc-review.md` line 63; `C:\Users\Patrick\.claude\gates\README.md` lines 71-73; `C:\Users\Patrick\.claude\agents\reviewer.md` line 13 |
| B12 | Any new or changed refusing hook must let ordinary work through: each row of "Normal work a gate must let through" its input can meet needs a test, and a refusing hook that would still refuse normal work is a question to the user. Hook changes go through a worktree of `~\.claude`, get one fresh reviewer, and are tested by that gate's own test file one at a time (the main session runs them; agents run no Python). | `C:\Users\Patrick\.claude\gates\README.md` lines 172-186; `C:\Users\Patrick\.claude\agents\reviewer.md` line 23; `docs/agents/derive-once-review.md` line 133; `docs/agents/brief-preamble.md` line 49 |
| B13 | The Premise map, Promise map ("Chosen by" must hold the user's exact typed words with a session id, or a numbered question), Blind list and Owner map rules apply to the plan itself. This job changes hooks and agent pages, so an Owner map is not needed ("A plan that only moves files, edits docs or changes hooks needs none"), but every number in the plan (call counts, thresholds, shares) needs a source row, and every promise needs a user quote or question. | `docs/agents/premise-map.md` lines 39-47, 74-89, 107-119; `docs/agents/owner-map.md` line 13 |
| B14 | The user's words are in a transcript, which the user clears from time to time; the session's transcript path is named in the words file. Session cards keep only part of a quote. A "Chosen by" quote for this job can be checked only while the transcript for session ba89accf-659e-45ca-8086-f323c2b2955b exists (or via a card later). Also the earlier chat suggestions have no file, so a plan that cites them cites nothing unless the user's words in the transcript hold them. | words file line 3; `docs/agents/brief-preamble.md` line 99; `docs/agents/premise-map.md` line 80 |
| B15 | Evidence for how well the setup works so far: T6 report counts you found 25 of 41 (61%) after vs 18 of 32 (56%) before; agents found 2 of 41 after vs 6 of 32 before; more than half of the new cases are weak (26 of 41); scouts differed between windows; counts are "a floor, not a verdict". It names scope narrowing ("out of scope" list, mockup read as spec, hedge turned into gate, reply read as yes) as the main new kind that T1-T5 do not test. A plan that cites these numbers must carry the report's own caveats. | `reports/Critical agents T6 rescan (Nov 29-Dec 12).md` (in Hydra commit 98e517f38, `git show 98e517f38:"reports/Critical agents T6 rescan (Nov 29-Dec 12).md"`), "The short version" and "What the numbers do not say" (last paragraph, line 144) |
| B16 | What the 2026-11-28 critical-agents plan already built or left out: hand-back lines for executors and reviewers, the question gate before a question box, the blind list, and a T1 change to reviewer.md. Its "Out of scope" list names, as not built, anything forcing the main session to stop at its own plan's stop ("No hook can see it"), a go question typed in chat ("No hook sees it") and "A different model as critic" (withdrawn). A new plan must say which of these it overlaps or reverses and cannot silently re-open one the user approved to leave out. | `docs/superpowers/plans/2026-11-28-critical-agents.md` lines 327-335 (Out of scope), 129-131, 197-250 (T3, T4) |
| B17 | The main session's own limits are written, not enforced: "No hook sees a stop inside your own work, so nothing forces this but you", and the posture file is resent every prompt and after compaction. A fix for "the main session is a weak spot" is either an agent-visible check (a hook or a separate agent that reads the main session's output) or another sentence in the posture; the user has said more rules do not fix agent failures ("fix agent failures in code structure, not more briefs or process rules"). | `C:\Users\Patrick\.claude\model-postures.md` line 13; `C:\Users\Patrick\.claude\gates\README.md` line 45; memory `more-rules-do-not-fix-agents.md` and `rule-text-does-not-force-agents.md` (session notes) |
| B18 | Rule 9 says a plan, a brief and a handoff are all another agent's summary and must be checked against the code and user's words; and a plan is "a guideline, not the source of truth" per user ruling, so a reviewer may accept a skipped redundant plan step. An adversarial reviewer must not flag a justified deviation as a defect, and must not re-treat the plan's promises as the standard. | `docs/agents/agent-rules.md` line 15 (rule 9); `C:\Users\Patrick\.claude\agents\reviewer.md` line 15 (quotes the Confirmed ruling in `docs/agents/rulings/agents-and-workflow.md`) |
| B19 | Visible changes on screen are out of scope for this job; it only changes agent pages, briefs and hooks, so no screen text moves. Rule 11's "You will see" list therefore says "nothing on screen" but a plan should say so in one line. The change does change what the user sees in review hand-backs and Notes if new lines are added, so any new line the user reads is a visible change that needs its own user question under rule 12. | `docs/agents/agent-rules.md` lines 17-18 (rules 11, 12); `C:\Users\Patrick\.claude\gates\README.md` line 71 (which hand-back lines reach the user's screen) |
| B20 | Build, test and approval constraints for doing the job: nothing starts without the user's yes (the user has said "start he plan", which is approval for the plan phase only, not for building); agents never build and never run Python; the main session runs hook tests one file at a time; a plan is committed on a branch and reviewed once before the user sees it (and a plan shown with ExitPlanMode needs a signed review). | words file line 13 ("start he plan"); `docs/agents/agent-rules.md` lines 9 and 20 (rules 3, 14); `docs/agents/brief-preamble.md` lines 49 and 59; `docs/agents/doc-review.md` line 17; memory `plans-reviewed-before-shown.md` (session note) |
| B21 | Words the plan uses ("adversarial auditor", "hole", "gap", "scope limitation", "source of truth") are not defined in CONTEXT.md: it is the game glossary and has no entry for any review term, so a plan cannot cite CONTEXT.md for what "adversarial" means. The plan must define each term in plain words from the user's sentence, and any other term gets one meaning (doc-review step 4: one term per thing). | `CONTEXT.md` (searched for review/brief/plan/agent; every hit is "Preview" or a game term); `docs/agents/doc-review.md` line 79; words file line 8 |
| B22 | Where the current checks run today and who owns each file a change would touch: reviewer behaviour is `C:\Users\Patrick\.claude\agents\reviewer.md`; the review method pages are `docs/agents/derive-once-review.md` and `docs/agents/doc-review.md`; how a brief is built is `C:\Users\Patrick\.claude\model-postures.md` (section on dispatch) and `docs/agents/derive-once-review.md` line 228 ("Give it this page, the two lines...") and `docs/agents/brief-preamble.md`; planner and scout behaviour are `agents\planner.md` and `agents\scout.md`. Rule 15 applies to the plan too: find the existing owner before writing a new place that answers "what does a reviewer check" or "what does a brief hold". The existing places that already answer these two questions are listed here; a plan that creates a third must say why. | files named in the row; `docs/agents/agent-rules.md` line 21 (rule 15) |
