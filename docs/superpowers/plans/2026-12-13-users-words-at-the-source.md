# The user's words at the source

Plan written 2026-12-13 by the planner of task `plan-users-words`, session ba89accf-659e-45ca-8086-f323c2b2955b. Revised the same day by the planner of task `plan-users-words-r2`, after the user's words quoted under "The revision of 2026-12-13".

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

### The revision of 2026-12-13

The first version of this plan put two questions to the user. Question 1 asked the user to accept a quote check limited to quotes marked with a session id. Question 2 asked the user to accept leaving the main session's chat text to an optional claim-checker. The user's words after that, in the same session, in order:

- After the main session asked "Accept that the quote hook judges only quotes marked with a session id?", and asked in chat whether leaving its chat text to an optional claim-checker was acceptable: "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b).
- Quoting the main session's line "The claim-checker didn't catch it either. It checked that my questions were accurate, not whether they asked you to give something up.": "so will our plan fix this?" (session ba89accf-659e-45ca-8086-f323c2b2955b).
- "so how did we end up with a disconnect between what i asked for and what the planner wrote down? why is the planner trying to narrow the scope of what i asked for?" (session ba89accf-659e-45ca-8086-f323c2b2955b).
- Asked whether to fold the fixes below into this plan, the user chose "Yes, fold them in" to "Fold these root fixes into the plan revision?" (session ba89accf-659e-45ca-8086-f323c2b2955b).

The text the user said yes to is the main session's, not the user's words. It is copied whole, as a quote block.

> ## A. The two narrowings the plan put to the user are withdrawn
>
> The plan's question 1 asked the user to accept a quote check limited to quotes marked with a session id. The plan's question 2 asked the user to accept leaving the main session's chat text to an optional claim-checker. The user's answer: "so you're using a question box to try and narrow the scope of what I asked for". Both are withdrawn as questions.
>
> - The quote check is fully in scope: the approved proposal says a hook "refuses any brief, plan or question box that labels text as your words when that text isn't in the file". The plan must deliver that, by design where a hook cannot read prose. Example of a design route the main session named, unchecked: once briefs are built by script, the user's words can only appear in their own section, copied from the transcript, so an unmarked "the user said" in a brief becomes structurally impossible. The plan must cover plans and question boxes too.
> - The main session's chat text is in scope. The plan's first step for it settles whether a hook can see what the main session types (the main session has not checked; do not assume either answer). If it truly cannot be delivered, the plan reports a blocker with the code or harness fact that blocks it and what it would take to remove it, never an "accept?" question.
>
> ## B. A question to the user is not a route for narrowing
>
> The main session's finding, from the plan text: W4 lets a NARROWS line pass with `question N`, and W5 lets an Out of scope row pass with `question N`. So a plan can narrow anything by turning it into a question.
>
> - A narrowing or exclusion line passes only with the user's words, or with a cited blocker: a code or harness line in the `path:line` plus quote form the hooks already check, and what would remove it. Then the question is "here's what blocks it; how do you want to remove it?", with the full scope as the default. `question N` stays for real choices between options the user would want either way.
> - The claim-checker's report on a question box holds one line per option: "gives up nothing", or the words of the user's that option gives up. A hook checks the lines exist, in the form reviewers' lines already use.
> - The question gate ties the box to that report by fingerprint, the way the brief gate ties briefs. The box is refused until every option has a line, and an option that gives something up shows the user which of the user's words it gives up.
>
> ## C. The root rules that produced the narrowing
>
> - `C:\Users\Patrick\.claude\agents\planner.md` line 11 says a promise with no task goes "to an 'Out of scope' list for the user to approve" (added in hooks commit 4fd4daa, 2026-10-18, session 4a364288; no record the user approved it). Change: a promise the planner cannot give a task first gets a search for a design that delivers it; if there truly is none, the planner reports a blocker, with the line that blocks it quoted and what would remove it.
> - `docs/agents/premise-map.md` line 81 lets a Promise map "Chosen by" cell hold `question N` (added in Hydra commit ca42cddb6, 2026-11-29, from session 75f70577's plan; no record the user approved that form). Change: `question N` no longer passes a line that removes or narrows something the user asked for.
> - The main session's own proposals mark a property they have not checked (such as "no judgement involved") as unchecked until it is read.

While this revision was being written, the main session added a third root rule of the same kind for section C, found by the second blind scout. Hydra's `docs/agents/doc-review.md` line 65 makes "a question in the plan" the standard fix for a plan that narrows the user's request (P49). It is changed with the other two: the fix for a narrowing is to restore the scope, or a cited blocker, never a question that asks the user to accept less.

**The rule this revision follows.** The plan delivers everything the user approved. Where a piece cannot be built, the plan names a blocker: the code or harness line that blocks it, quoted, and what would remove it. The full scope stays the default. Nothing the user approved is moved to Out of scope, and no question asks the user to accept less.

## The problem in plain words

The user's words reach agents through the main session's retelling. A brief can add a rule, drop a request or turn the main session's own offer into "the user said". Nothing today compares a brief with what the user typed. Reviews compare the work with the plan, so a plan that narrowed the request passes.

This plan puts the user's typed words in front of every agent, checks every quote marked as theirs, and makes reviewers show where each request was delivered.

## What the reading found

The proposal listed three facts to read first. Here is what the code says, and where the proposal is wrong.

**A quote check against the transcript already exists.** The ruling gate's words test finds a quote in what the user typed in the session a line names, and falls back to the session card when the transcript is gone (P1). The plan check already hands every Promise map "Chosen by" cell to that same test (P2). So change 1 builds no new quote test. It calls the one that exists, from three new places.

**The check reads the transcript, so the file is only a reading copy.** The proposal says the hook refuses text that "isn't in the file". The existing test reads the transcript every time, and a file would be a second copy that can drift or be edited. So the checks in this plan read the transcript through the existing test. The words file exists for agents and the main session to read. A transcript keeps the user's earlier messages after a compaction (P6), so the script can rebuild the file at any time.

**A hook judges a marked quote; an unmarked one is refused by design.** The existing test needs a session id, and it knows one written form: the words in quote marks followed by `(session <id>)`, or a clicked label in the `chose` form (P7). A hook cannot tell that a sentence such as `the user said "X"` claims to be the user's words without guessing at prose. The proposal still promised that text labelled as the user's words is refused when the user never typed it, in a brief, a plan and a question box. So the plan delivers the unmarked case in two ways that need no prose-reading hook.

The first way is structure. In a built brief the user's words sit only in the part the script copies from the transcript, and the script opens the main session's part with a fixed sentence saying nothing under it is the user's words unless it is in the marked form (W3). The main session's route in section A, that an unmarked "the user said" becomes structurally impossible, was opened and does not hold as written: the main session's part of a brief is free text, so the sentence can still be typed there. What the structure does is take away its label. The brief itself tells the agent that such a sentence is the main session's claim.

The second way is a required line. Every brief, every question box and every plan is read by a checker before it is used: a claim-checker for a brief (W6) and a box (W2), the plan's reviewer for a plan (W4). That reader owes one SAID line for each place the text credits the user with words or a wish outside the marked form. The line holds the user's real words as a marked quote, which the hook checks against the transcript, or it says the words are not the user's. A text with a line of the second kind is not cleared: the brief is not launched, the box is not sent, the plan is not stamped. The hook checks that the lines exist and that every quote in them is real. It cannot check that the reader found every place, which is the limit every hand-back line has today (P51).

**"No judgement involved" was never checked.** The proposal said the quote check involves no judgement. That was the main session's own description, and nobody had read the code to see whether it holds. It holds for marked quotes and not for unmarked ones, as above. Section C makes this a rule for the main session's proposals, and W8 and W11 carry it.

**The proposal's example would not have been refused by the marked-quote hook alone.** "Time the setup step first" was the main session's own offer. The planner's brief quoted it, and the planner's hand-back then wrote that "the user said" it, in plain prose with no session id (P30). The words were never marked as the user's, so a marked-quote check has nothing to refuse there. Two things in this plan would have stopped it. The built brief puts the offer under a heading that says it is the main session's text, and puts the user's real reply beside it. And the checker's SAID line for that sentence could not hold a real quote, so the text would not have been cleared.

**A hook can see what the main session types in chat, but this machine has not tried it.** Three things were read. First, the gates already run a hook at the end of every turn of the main session: `wake.py`, the one Stop hook (P39). A Stop hook that exits with code 2 hands its text to the main session and starts a new turn; that was seen in the desktop app (P40). Second, the Stop hook's input names the session's transcript, but Claude Code writes the transcript in batches, so the turn's last text may not be on disk when the hook runs (P41). Claude Code's hooks page says the Stop input also carries the text itself, in a field called `last_assistant_message`; the gates' own notes say the desktop app sends no such field to the hook that runs when an agent stops (P42), and nobody has looked at the main session's Stop input there (P43). Third, the hooks page describes an event called MessageDisplay that runs while the main session's text is drawn on screen. It hands the hook the text, and the hook may return other text to draw in its place. It cannot block the message, and it changes only the screen, never the transcript. No gate registers it and it has never run on this machine (P44, P45).

So the answer to "can a hook see the main session's chat text" is yes at the end of the turn, and possibly yes while the text is drawn. Three live steps settle which (LS1 to LS3), and W10 and W11 are built on what they find. The chat check is in scope either way.

**The hand-back line format.** Each line starts with a fixed label. A citation is an absolute path with a line or range in backticks, and a quote in backticks follows it (P11). An executor owes PREMISE, UNSOURCED and OWNER lines (P13). A reviewer owes OWNER, ROW and BLIND lines, and which ones depends on the range its stamp signs (P12). A blind-list item can be dismissed today with `not needed` and any reason at all (P14).

**How the question gate knows a claim-checker ran.** It compares hand-back times in the session's agent records: the newest planner or reviewer hand-back against the newest claim-checker hand-back (P8). Its own page says the weakness: it knows that a claim-checker ran, not that it read this box (P9). The brief gate in this plan does not reuse that rule, because it would carry the same weakness. It ties a brief to the checker's verdict by the brief's fingerprint instead.

**No hook reads a brief today** (P19). An Agent call carries the brief as its prompt, and a Workflow call carries a script, not briefs (P15, P16). So the brief gate judges an Agent launch at the call, and a Workflow agent at its first tool call, the way the reviewer check already does (P17, P18).

**The "quarter" is nearer a fifth.** The proposal says briefs caused about a quarter of the new window's cases. The T6 report's table names a brief in eight of its 41 rows (P27). The plan does not depend on the share.

## Which T6 cases each change would have met

The cases come from `reports/Critical agents T6 rescan (Nov 29-Dec 12).md`. That report is a summary, so each case below is opened in its card or transcript before a test is built from it (P28 to P32).

**Change 1, the marked-quote check.** On its own it would have refused none of the T6 cases that this planner could open. In the one case the proposal names, the false attribution was unmarked prose (P30). Change 1 is the base the other three stand on.

**Change 2, briefs built from sources.** Case 39 of the new window (b1bd4715): the brief would have shown the main session's offer under the main session's heading and the user's reply under the user's heading, so the planner had no quote to credit to the user. Case 8 (ebd2822f): the planner brief turned a handoff line into an "out of scope" section, and the user said "the planner inserted a scope limitation without asking" (P28). In a built brief that handoff line can only sit under "Main session's reading: verify before acting".

**Change 3, the brief check.** Case 8 again: the checker compares the brief with the user's words and reports the exclusion as added. Cases 4 and 34 are of the same kind by the report's wording (a brief that told an executor to accept new refusals, and a brief that asked for a value that should not exist); both are unopened (P32).

**Change 4, scope in both directions.** Case 15 (3719eddf): the user's "account for overlap" became an equal split, and the user said "so when i asked you to account for overlap, thats not what you built" (P29). The code reviewer would have owed a line quoting those words and citing where they were delivered. Case 10 of the first window (97245ab7): "i never approved that scope limitation" (P31). The plan's exclusion would have needed the user's words or a cited blocker, and had neither. Case 5 (e9b29b09): the blind scout flagged a stop and the plan kept it; a dismissal would have needed a quote or a code line (P32, unopened).

## Global constraints

Every hook change is in the hooks repo, `C:\Users\Patrick\.claude`, in a worktree under its `worktrees` folder, and gets one fresh reviewer before it reaches `main` (`C:\Users\Patrick\.claude\gates\README.md:170`). The hooks repo stays Python, and only the main session runs its tests (`C:\Users\Patrick\.claude\gates\README.md:23`). A new per-call rule is a module `percall.py` calls, never a new registration (`C:\Users\Patrick\.claude\gates\README.md:148`). A hook that can refuse denies on a crash (`C:\Users\Patrick\.claude\gates\README.md:129`); the question gate is the standing exception and lets the box through (`C:\Users\Patrick\.claude\gates\README.md:21`). These are standing rules, so they have no Promise row.

No task changes Hydra code. The Hydra side is pages under `docs/agents/` and one report. The plan has four live steps, LS1 to LS4, which only watch what Claude Code hands a hook; none touches the game.

**The cited blocker.** Several tasks below use one new written form, so it is defined once here and owned by one file. A cited blocker is the word `blocked`, then a citation with a quote in the form the hooks already check (an absolute path with a line or range in backticks, and a backticked quote after it, P11), then `removed by` and what would remove the block. `handback_lines.py` owns the form (W4), and the plan check calls that owner (W5). A cited blocker says why something cannot be built yet. It never says the user agreed to go without it.

Every test below is built from a real case: a transcript record or a card line saved as a fixture, never a made-up one (`docs/agents/brief-preamble.md:127`).

## The tasks

W1 goes first, and the four live steps can run beside it. W3 and W4 then run at the same time. W5 waits for W4, because it calls the cited blocker's owner. W2 waits for W4 and LS4. W6 waits for W2, W3 and W4. W7 waits for W4 and W5, because its reviewer reads the pages against their code. W10 waits for W1 and LS1 to LS3, and W11 waits for W4, W6 and W10. W8 waits for all of W2 to W6, W10 and W11. W9 is a later job.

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

**Repo:** hooks. **Owns:** `gates/question_gate.py`, `gates/percall.py`, `gates/tests/test_question_gate.py`.

**Waits for:** W1, W4 and LS4.

`question_gate.check` already sees every question box the main session sends (P10). Today it lets a box through unless a planner or reviewer handed back and no claim-checker has since (P8), and it cannot tell that the claim-checker read this box (P9). It changes in four ways.

First, every string in the box goes to W1's check. A refused quote denies the box and names the quote and the test's reason.

Second, the box is tied to a claim-checker's report by its fingerprint, the way W6 ties a brief. The main session writes its draft box to a file and runs one command of `question_gate.py`, which prints the draft's fingerprint. One function makes that fingerprint, from each question's text and each option's label and description, and the gate uses the same function on the real box. A claim-checker reads the draft and hands back the lines W4 defines: one OPTION line for every option of every question, and the box's SAID lines. `percall.py` records them under the fingerprint when the checker hands back. The box goes through only when its fingerprint has an OPTION line for every option it holds and no SAID line that says words are not the user's. A box changed by one character after the check has a new fingerprint and is refused. This replaces the hand-back-time rule, because the fingerprint covers every box, whoever handed back before it.

Third, an option that gives something up must say so to the user. An OPTION line either says the option gives up nothing, or holds the user's words the option gives up, as a marked quote. When the line holds a quote, the gate looks for that same marked quote in the option's own text in the box. If it is not there, the box is refused, and the refusal gives the sentence to add. So the user reads, inside the option, which of their words it would give up.

Fourth, the next-step box gets the same gate. The narrowing question the user objected to was not sent through the question box. It was sent through the next-step box, the tool the transcript names `mcp__ccd_turn__wrap_up`, which holds a recap, a question and a list of buttons. The gate judges only the tool named `AskUserQuestion` today (P52), so that box met no check at all. `percall.py` hands both tools to `question_gate.check`, and a button is an option. A next-step box that asks nothing, with no buttons, owes no OPTION line; its recap is chat text and W10 and W11 read it. Whether a hook is handed that tool's calls is unchecked (P53), and LS4 settles it before this task starts.

A box whose every question files a ruling still goes through with no report, as today (P50), because the ruling check already tests that text. The question gate lets a box through when its own code fails (`C:\Users\Patrick\.claude\gates\README.md:21`), and that stays.

**Acceptance criteria.**

1. A box holding the b1bd4715 offer marked as the user's words is denied, and the denial names the quote. A box holding the user's real reply, marked, with a full report, goes through.
2. The case this was built for: a fixture cut from this session's real record of the next-step box that asked the user to accept a quote check limited to marked quotes. With no report it is denied. With a report whose line for the accepting button holds the user's words it gives up, and a box that does not show those words in that button's text, it is denied. With the words shown in the button's text, it goes through. This fails if a question can ask the user to give something up without saying so.
3. A box with a report that lacks a line for one option is denied, and the denial names the option. A box changed by one character after its report is denied.
4. An OPTION line whose marked quote the user never typed is refused when the checker hands back, and records nothing.
5. With `users_words.py` or the report reader missing or raising, the box goes through and the note names the error. This is the row "The merge that removes the gate itself".
6. A box that only files a ruling still goes through with no report.
7. A report made in another session passes a box with the same text. This is the row "Work reviewed in another session, branch or worktree".
8. The draft command gives the same fingerprint when it is run from a worktree folder. This is the row "A check run from a worktree, not the main checkout".
9. The main session times this check once on the largest transcript on disk and reports the time beside the timeout `percall.py` is registered with. If the check is slower than that timeout, stop and report; do not merge. This settles P33.

### W3: The brief builder

**Repo:** hooks. **Owns:** a new `gates/brief_build.py`, `gates/tests/test_brief_build.py`.

The main session stops writing briefs by hand. It runs this script, which writes the brief file. The file has fixed parts in a fixed order. First come the preamble pointer, the task id, the session id and the agent type. Then `## The user's words` holds the session's words file, whole. Then `## What the user asked for` and `## The plan task` hold those two sections of the plan, copied from the plan at a commit the caller names. Between those, `## Where the work is` holds the job's mechanical facts, passed as fields the script checks before it writes: the worktree folder (must exist), the branch (must exist there), the commit to build on or review (must be a commit there), the scratch folder and the tests the agent may run. Without this part the launch sentence of W6 leaves a reviewer or executor no place to be told its folder and commit, and the only home left would be the heading that says "verify before acting". Last, `## Main session's reading: verify before acting` holds whatever the main session passes in a file of its own. The script writes one fixed sentence at the top of that part, before the main session's text: nothing under this heading is the user's words unless it is written in the marked form, and the user's words are the part headed `## The user's words`. So a sentence there that says the user said something is labelled, by the brief itself, as the main session's claim.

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
9. Every built brief that has a reading part holds the fixed sentence as that part's first line, and the test reads the sentence from the script's own constant. A brief built from the real b1bd4715 planner brief's text, passed as the reading, holds "Time the setup step first" only under that sentence. This fails if the main session's text can sit in a brief with no label saying whose it is.

### W4: The hand-back lines

**Repo:** hooks. **Owns:** `gates/handback_lines.py`, `gates/agent_stop.py`, `gates/tests/test_handback_lines.py`, `gates/tests/test_agent_stop.py`.

`handback_lines.py` stays the one home of every line form (P11), the cited blocker's among them ("The cited blocker" under Global constraints). It gains seven things.

A code reviewer owes ASKED lines when its range changes a gated code file. Each line holds the user's words as a marked quote, then either a citation with a quote and the word `delivered`, or the words `not delivered` and what is missing. A range that delivers nothing the user worded, such as a version bump, takes one `ASKED: none` line with a reason. The marked quote goes to W1's check and the citation to the existing citation test.

A plan reviewer owes NARROWS lines when its range changes a plan. Each line names a place where the plan does less than the proposal it quotes. It carries one of two things: the user's words for that narrowing, as a marked quote, or a cited blocker. A numbered question is not one of them. The first version of this plan let `question N` pass here, and that is how a plan could narrow anything by asking about it. A plan that narrows nothing takes one `NARROWS: none` line saying what was read.

A reader owes SAID lines for the text it read. The reader is a claim-checker for a brief, a question box or a chat message, and the plan's reviewer for a plan. Each line names the text by its fingerprint, or the plan by its path, and one place in it that credits the user with words or a wish outside the marked form. The line then holds the user's real words as a marked quote, which goes to W1's check, or the fixed words that say they are not the user's. A text with no such place takes one line saying so and what was read. A line of the not-the-user's kind makes the text not clean: a plan's stamp line is refused until the reviewer has fixed the place, and a brief, box or chat message is recorded as faulted.

A claim-checker owes OPTION lines for a question box. There is one line for every option of every question, naming the box's fingerprint, the question and the option's label. It ends with the fixed words for "gives up nothing", or with the user's words the option gives up, as a marked quote that goes to W1's check. The check returns, for each fingerprint, which options have lines and which quotes they hold, so W2 can record them.

A claim-checker owes one CHAT line for each chat message it read, naming the message's fingerprint and ending `clean` or `findings`, the way a BRIEF line does. W11 records the clean ones.

A blind-list item can no longer be dismissed with a reason alone (P14). `not needed` must carry a citation with a quote, or a marked quote that passes W1's check.

A claim-checker owes one BRIEF line per brief it read, naming the brief's fingerprint and ending `clean` or `findings`. The check confirms each fingerprint is a built brief of some session and returns the clean ones, so W6 can record them.

Every `not delivered` line and every NARROWS line that names a place must reach the user's screen. Today it would not: the notice a passing hand-back leaves holds only its `STOPPED:` lines, the rules it listed as unsourced and the lines missing at the cap, and the user's screen gets only the first and last (P37). So this task also changes the record writer in `agent_stop.py` and `handback_lines.user_notice`, the owner of that split, so these two kinds of line are written into the notice of a passing reviewer hand-back and are part of what the user's screen gets. The reviewer fixes none of them, as its page already says for a finding that needs the user (`docs/agents/doc-review.md:102`). The proposal promised "Scope findings go to you", and this is the code that does it.

**Acceptance criteria.**

1. A code review hand-back for a gated code range with no ASKED line refuses the stamp line. One with a real marked quote and a citation whose quote is on disk passes. One whose marked quote the user never typed is refused, using the W1 fixture.
2. An ASKED line built from the 3719eddf card's words (P29) with `not delivered` passes the check, and `user_notice` returns that line, so the user's `systemMessage` holds it. The same holds for a NARROWS line that names a place. A notice holding only STOPPED lines and unsourced rules is unchanged. This fails if a scope finding is swallowed.
3. `ASKED: none` with a reason passes for a range whose only change is a version bump. This is the row "A release whose only change is the version bump".
4. `BLIND B1: not needed | <reason only>` refuses the stamp line. The same line with a citation and quote passes, and so does one with a real marked quote.
5. A plan range with no NARROWS line refuses the stamp line. `NARROWS: none` with what was read passes. A NARROWS line with a real marked quote passes. One with a cited blocker whose quote is on disk at the cited line passes. One that cites `question 3` is refused, whether or not the plan holds an item 3. One whose cited blocker lacks the `removed by` part, or whose quote is not at the cited line, is refused. The case this was built for: the first version of this plan, at Hydra commit daf453024, narrowed the quote check to marked quotes and cited `question 1`; a NARROWS line for that place with `question 1` is refused.
6. A range of documents only, with no plan and no gated code, owes none of the new lines. An HTML page in the range changes nothing. This is the row "A reviewed HTML page, not a `.md` file".
7. A BRIEF line whose fingerprint no builder recorded is refused. A `findings` line records nothing as clean.
8. Lines are owed by what the range changed, never by who committed it. The same range committed under another author owes the same lines. This is the row "A plan a planner wrote and the main session committed under its own name".
9. A plan range with no SAID line refuses the stamp line. A SAID line whose marked quote the user never typed refuses it, using the W1 fixture. A SAID line of the not-the-user's kind refuses it. The case this was built for: the b1bd4715 planner hand-back's sentence that the user said "Time the setup step first" (P30), put on a plan line; no SAID line for it can hold a real quote, so the plan cannot be stamped while the sentence stands.
10. A claim-checker hand-back with OPTION lines for every option of a real box returns each option with its quote or its gives-up-nothing answer. A hand-back that skips one option returns that option as missing. An OPTION line whose marked quote the user never typed is refused.
11. A CHAT line whose fingerprint no chat check recorded is refused. A `findings` line records nothing as clean.
12. A reviewer's edit that only rewrites a path on a plan line owes no SAID line for the lines it did not change. This is the row "A reviewer's edit that only rewrites paths in rows someone else wrote".

### W5: The plan checks

**Repo:** hooks. **Owns:** `gates/premise_evidence.py`, `gates/tests/test_premise_evidence.py`. **Waits for:** W1 and W4.

The plan check already judges the rows a reviewed range added or changed (P2, P20). It gains two things.

Every marked quote on a plan line the range added or changed goes to W1's check. A refused quote refuses the stamp, in the same refusal that names failing rows today.

A plan's exclusions sit in one table under a heading that is exactly `## Out of scope`, and the table has a "Chosen by" column. The proposal named three kinds of line that must quote the user: "out of scope", "deferred" and "approved as drawn". All three kinds are rows of this one table, the kind written in the Item cell. A hook cannot find such a line written elsewhere in prose, so the plan reviewer does, and it is a finding (W7 puts that in the page). Each row the range added or changed is judged. Its Chosen by cell passes with the user's words, through the test Promise rows already get (P2), or with a cited blocker, through the form's owner in `handback_lines.py` (W4). It never passes with `question N`: a numbered question passes a Promise row today (P48), and on an exclusion it would let a plan drop anything by asking about it. A table with no such column fails every judged row.

A Promise row keeps `question N` for a real choice between options the user would want either way. The hook cannot tell from a Promise row whether it narrows the request, so that is the reviewer's NARROWS line (W4) and the page change in W7.

**Acceptance criteria.**

1. A plan line that marks the b1bd4715 offer as the user's words refuses the stamp. The user's real reply, marked, passes.
2. An Out of scope row whose Chosen by cell is empty, a reading, or the plan's own text refuses the stamp. A row with a real marked quote passes. A row with a cited blocker whose quote is on disk at the cited line passes. A row citing a question refuses the stamp, even when the plan holds that question. A cited blocker with no `removed by` part, or with a quote that is not at the cited line, refuses the stamp.
3. A fixture plan with the 97245ab7 exclusion and no words of the user's for it (P31) is refused. This is the case the check was built for.
4. A line the range did not add or change is not judged, whatever it holds. A reviewer's edit that only rewrites a path on a line with a real quote passes. This is the row "A reviewer's edit that only rewrites paths in rows someone else wrote".
5. A plan with no Out of scope heading is not refused for lacking one.
6. When W1's module cannot load, the stamp is recorded and the notice says the check could not run, as the plan check does today for its own failure.

### W6: The brief gate

**Repo:** hooks. **Owns:** a new `gates/brief_gate.py`, `gates/percall.py`, `gates/tests/test_brief_gate.py`, `gates/tests/test_percall_handback.py`. **Waits for:** W3 and W4.

This gate makes sure an agent starts only on a built brief that a claim-checker read and found clean.

When a claim-checker hands back, `percall.py` runs W4's check on its BRIEF and SAID lines and records each clean fingerprint. A brief is clean only when its BRIEF line ends `clean`, it has its SAID lines, and none of them says words are not the user's. The record is keyed by fingerprint alone, so a brief cleared in one session counts in another when its text is the same, character for character.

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
10. A brief whose reading part holds the b1bd4715 sentence that the user said "Time the setup step first", unmarked, is not launched: a hand-back with a `clean` BRIEF line and no SAID line for the brief records nothing, and so does one whose SAID line says the words are not the user's. The same brief with the sentence removed, rebuilt and read again, launches. This fails if an unmarked false credit can ride a cleared brief.

### W7: The Hydra pages

**Repo:** Hydra, docs only. **Owns:** `docs/agents/brief-preamble.md`, `docs/agents/derive-once-review.md`, `docs/agents/doc-review.md`, `docs/agents/premise-map.md`, `docs/agents/agent-rules.md`.

Each page says what changed for its reader and points at the owner file. No page copies a line form.

The preamble says a brief has built parts, which part is whose, and that anything under the main session's heading is a claim to verify. It also says the user's words are written only in the marked form. Step 9 of the code review page gains its mirror: list what the user's words asked for and show where each is delivered. The doc review page's "Plans" paragraph says every "out of scope", "deferred" or "approved as drawn" line sits in the Out of scope table, that one found anywhere else is a finding, and that a blind-list item is dismissed only with a quote or a code line. The premise map page gives the Out of scope table's shape and updates "The blind list".

Two of these pages hold a root rule that made narrowing by question the normal route, and section C changes both.

The doc review page tells a plan's reviewer that when a plan narrows, swaps or drops part of the proposal, "the fix is a question in the plan" (P49). The new text says the fix is to restore the scope. Where the reviewer finds the piece truly cannot be built, the fix is a cited blocker, and the finding goes to the user as what blocks it and what would remove it. A question that asks the user to accept less is never the fix. The same paragraph's second check, on a Chosen by cell that does not ask about its choice, says "fixed the same way", so it changes with it. The page also tells the reviewer to write the SAID and NARROWS lines, pointing at their owner.

The premise map page lets a Chosen by cell hold `question N` with no limit on what the question may do (P48). The new text keeps `question N` for a real choice between options the user would want either way, and says it never passes a line that removes or narrows something the user asked for: an Out of scope row, a NARROWS line, or a Promise row that does less than the proposal. It names the cited blocker as the other thing an Out of scope cell may hold and points at the form's owner. It also says a plan's `## Questions` item that would narrow the request states the blocker and asks how to remove it, with the full scope as the default.

**Acceptance criteria.**

1. `hydra_pointers.exe --rev <branch> --since main` prints nothing for the branch.
2. The reviewer opens each owner file a page names and confirms the page says nothing the owner does not.
3. After the change, no sentence on `docs/agents/doc-review.md` or `docs/agents/premise-map.md` names a question as the fix for, or as what may pass, a narrowed, swapped, dropped or excluded part of what the user asked for. The reviewer reads both pages whole for this and quotes each sentence it checked against W4's and W5's code, because the hook refuses `question N` there and a page that still allows it would send a planner into a refusal.

### W8: The hooks pages

**Repo:** hooks. **Owns:** `gates/README.md`, `model-postures.md`, `agents/claim-checker.md`, `agents/planner.md`, `agents/reviewer.md`, `agents/executor.md`, `agents/scout.md`. **Waits for:** W2 to W6.

The README gains a paragraph for each new file. The posture page tells the main session to build briefs with the script, to send the claim-checker before a wave, and to rebuild and read the words file after a compaction. It drops the sentence that no hook reads a brief (P19).

The claim-checker's page changes most. Today it says it never reads a plan (P22). Now it reads the plan task a brief names and the user's words, and reports what each brief adds, drops, narrows or states without a source. It does the same for a draft question box. It still fixes nothing. For a box it writes the OPTION lines: for each option, whether choosing it gives up anything the user asked for, and which of the user's words. For every text it reads it writes the SAID lines. It also reports each property a text states about a design or a check that names no source, such as "no judgement involved", as stated without a source.

The planner's page holds the root rule section C names: a promise with no task is either given a task or moved "to an 'Out of scope' list for the user to approve" (P35). That sentence made dropping a promise one of two equal routes. The new text says a promise the planner cannot give a task first gets a search for a design that delivers it. If there truly is none, the planner reports a cited blocker: the line that blocks it, quoted, and what would remove it, with the full scope as the default. The planner never moves something the user asked for to Out of scope, and never asks the user to accept less. An Out of scope row is for something the user's own words left out.

The posture page gains the third rule of section C for the main session's own proposals: a property the main session has not checked by reading, such as "no judgement involved" or "one script and one hook", is written as unchecked until it is read. A sentence on a page forces nothing by itself, so the hook behind it is W11: every chat message is read by a claim-checker, and its page above tells it to report such a property. The posture page also tells the main session to send a draft box through the draft command before asking, and what to do when the chat check wakes it.

**Acceptance criteria.**

1. Every file, function and constant the pages name exists on the join branch. The reviewer opens each one.
2. The reviewer reads each changed agent page against the hook that enforces it and says where they differ.
3. After the change, `agents/planner.md` holds no sentence that offers Out of scope, or a question to the user, as a home for a promise the planner could not give a task. The reviewer reads the page whole and quotes the sentence that replaced line 11's.
4. The case the claim-checker's new duty was built for: the reviewer reads the changed claim-checker page against W2's and W4's code. It confirms that a checker following the page owes an OPTION line for each button of the W2 fixture box, and that W2 refuses that box without one.

### W9: The rescan

**Repo:** Hydra, reports only. **When:** 14 days after the last of W1 to W8, W10 and W11 merges (P25), because the chat checks are part of what the rescan measures. It needs the user's go on that day.

It repeats task T6 of the critical-agents plan with the same method, case definition and cap of five scouts in one round (P26). It adds one column: for each new case, which of this plan's checks was in its path, and whether that check fired.

**Acceptance criteria.**

1. The report meets the four acceptance criteria of that plan's T6.
2. Every new case that passed through a brief, a plan review or a code review says which check it met and what the check did.
3. The report does not call the change a success or a failure from the totals alone.
4. The report counts, from the hooks' own records for the window, how many chat messages a claim-checker read, how many it faulted and how many the watch found unread, so the cost "What you will see" under Questions describes is a measured number.

### W10: The chat check for marked quotes

**Repo:** hooks. **Owns:** a new `gates/chat_check.py`, `gates/wake.py`, `gates/prompt.py`, `gates/settings.fragment.json`, `gates/tests/test_chat_check.py`, `gates/tests/test_wake.py`. **Waits for:** W1, LS1, LS2 and LS3.

This task puts W1's check on what the main session types to the user. The main session's text is not a tool call, so no hook can refuse it the way the question gate refuses a box. What a hook can do was read, and is under "What the reading found": act when the turn ends, and perhaps act while the text is drawn.

`chat_check.py` holds one function: given a piece of the main session's text, it returns the marked quotes W1's check refuses. Two passes call it.

The end-of-turn pass runs in `wake.py`, the Stop hook the gates already have (P39). At the start of each watch it takes the turn's last message. LS1 says where that text is: in the Stop input's own field if the desktop app sends one, and otherwise in the transcript, which the watch reads again on each of its passes until the turn's last record is there, for at most `stall.STALL_SECONDS`, the wait the watch already has. When a marked quote is refused, the watch wakes the main session with the quote, the test's reason and the instruction to correct it in its next message. A Stop hook waking the session this way was seen in the desktop app (P40). The watch also writes the refusal to the session's state, and `prompt.py` shows it to the user as a notice on the user's next message, because that hook never refuses a prompt and says such things in a notice (P46). Each message is judged once.

The display pass is built only if LS2 and LS3 pass. It registers `chat_check.py` on the MessageDisplay event (P44). For each batch of lines Claude Code is about to draw, it runs the same function. A line that holds a refused marked quote is drawn with the quote replaced by a fixed notice saying the user never typed those words (P45). The transcript keeps the original text, so the end-of-turn pass still wakes the main session to correct it. With this pass the user never reads the false quote as their own words. Without it, the user reads the message first and the correction after; "Blockers" below says so.

**Acceptance criteria.**

1. A turn whose last message holds the b1bd4715 offer marked as the user's words makes the watch wake the session, and the text names the quote. The user's real reply, marked, wakes nothing. The fixture's Stop input is the one LS1 captured, never a hand-built one.
2. A message with no marked quote opens no transcript for the words test, and every existing test in `test_wake.py` still passes unchanged.
3. A second watch for the same turn hands the same refusal over no second time. The refusal is in the notice `prompt.py` gives on the next prompt, once.
4. If LS1 found the text only in the transcript: with a transcript that gains the turn's last record on the watch's second pass, the refusal still comes. With one that never gains it inside `stall.STALL_SECONDS`, the watch wakes the session once with a sentence saying the chat check could not read the turn, and never passes silently.
5. A marked quote that names another session passes when that session's transcript holds it. This is the row "Work reviewed in another session, branch or worktree".
6. With `chat_check.py` removed in the same change as its calls, the watch behaves as it does today. This is the row "The merge that removes the gate itself, while another session has work open under it".
7. When `chat_check.py` raises, the watch's existing crash path reports it once, and the status relay still runs.
8. Display pass, if built: a batch from LS2's captured input holding the refused quote returns replacement text that holds the notice and not the quote. A clean batch returns no replacement. A quote split across two batches is not replaced, and criterion 1 still catches it at the end of the turn.
9. Display pass, if built: the main session times it once on the largest transcript on disk and reports the time beside the timeout the event is registered with. If it is slower, stop and report; do not merge. This settles P55.

### W11: Every chat message is read by a claim-checker

**Repo:** hooks. **Owns:** `gates/chat_check.py`, `gates/wake.py`, `gates/percall.py`, `gates/tests/test_chat_check.py`, `gates/tests/test_wake.py`, after W10 and W6 have finished with those files. **Waits for:** W4, W6, W10 and LS1.

W10 catches a marked quote. It cannot catch a plain sentence that credits the user with something, a question typed in chat that asks the user to give something up, or a property stated with no source. This session held all three in chat: the main session's closing message told the user that the claim-checker reads chat text only when the main session chooses to send it a draft, and asked "Do you accept that for now, or do you want a further task for chat text?" (P54), and its proposal said "no judgement involved". A hook cannot judge those, so a claim-checker reads every message, and a hook makes sure it did.

The main session drafts its message to a file and runs one command of `chat_check.py`, which prints the draft's fingerprint. A claim-checker reads the draft against the user's words and hands back a CHAT line, the SAID lines, and for a message that asks the user to choose, OPTION lines for the choices it offers (W4). `percall.py` records a clean fingerprint when the checker hands back, keyed by fingerprint alone. Then the main session sends the message. A message read this way was checked before the user saw it.

The end-of-turn pass of W10 gains one test: the turn's last message must have a clean fingerprint. If it has none, the watch wakes the main session with the fingerprint and the instruction to send the message to a claim-checker and post what it found. That follow-up would need its own check, and so on without end, so the command has a second form: given a checked fingerprint, it prints the exact text to post, made only of the checker's lines and one fixed sentence, and records that text's fingerprint as clean. A message that was faulted or never read is also in the notice `prompt.py` gives the user on their next message, so the user knows which message nobody checked.

A turn that ends with no text owes nothing. Every other turn of the main session owes a read, with no exception by kind, because any rule that picked which messages matter would be a hook guessing at prose. This costs one claim-checker for each message the main session sends the user; "Questions" says so to the user, and W9 measures it.

A next-step box of the turn is part of the turn's last message. The end-of-turn pass reads the box call's `recap`, `ask` and `actions` from the transcript record that holds it (P47), and the checker owes an OPTION line for each button, whatever LS4 finds about the call-time hook. So the question that narrowed the user's request, sent through that box, is read at the end of the turn even if W2's fourth part cannot refuse it at the call.

**Acceptance criteria.**

1. The case this was built for: this session's real closing message, record 1231 of its transcript, which asks "Do you accept that for now, or do you want a further task for chat text?" (P54), as the turn's last message with no CHAT line, makes the watch wake the session. With a `findings` line it stays uncleared and the user's next prompt carries the notice. This fails if a chat question can ask the user to give something up unread.
2. A message with a clean CHAT line and its SAID lines wakes nothing. The same message changed by one character wakes the session.
3. A turn whose text equals the text the command printed for a checked fingerprint wakes nothing. A turn with no text wakes nothing.
4. A message cleared in another session passes when the text is identical. This is the row "Work reviewed in another session, branch or worktree".
5. The draft command gives the same fingerprint from a worktree folder. This is the row "A check run from a worktree, not the main checkout".
6. With the test removed in the same change as its record, the watch behaves as W10 left it. This is the row "The merge that removes the gate itself, while another session has work open under it".
7. A subagent's stop starts no chat check, as `wake.py` does nothing for one today (P39).
8. A message that states "no judgement involved" with no source cannot be cleared by a checker that follows its page: the reviewer reads `agents/claim-checker.md` as W8 leaves it and confirms the page makes that a finding. This is the hook behind section C's third rule.
9. The next-step box of record 1226 of this session's transcript, as the last record of a turn, with no OPTION line for its button "Accept marked-only", makes the watch wake the session. With an OPTION line for each of its two buttons and a clean CHAT line, it wakes nothing. This fails if a box can narrow the user's request unread when the call-time hook does not see it.

## The live steps

Each step is run once by the main session in the desktop app, on the user's go for that step. Each adds one capture hook to a temporary project settings file, the way the agent-supervisor plan's LS-P1 did (P40), and removes it as soon as the step ends. The cap for every step is one run, because every step needs a stop condition (`docs/agents/brief-preamble.md:83`). When the run's turn ends, the main session reports what the capture file holds, even if it is empty, and does not run the step again. Each step's result folder is under `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-12-13-chat-hooks\`, named for the step.

### LS1: what the main session's Stop hook is handed

The main session ends one turn with a known sentence. The capture hook writes its whole input, and whether the transcript it names already holds that sentence. It settles P43: whether the desktop app's Stop input holds the turn's last message, and whether the transcript does at that moment.

Calls: `Write` of the temporary project settings with a Stop hook (seen: LS-P1 of the agent-supervisor plan), `capture script on Stop` (never tried), `Read` of the capture file (seen: LS-P1 of the agent-supervisor plan)

### LS2: whether the display event runs here

The same capture script is registered on MessageDisplay, and the main session writes one message of three lines. It settles P44: whether the installed Claude Code runs that event in the desktop app, and what text it hands over.

Calls: `Write` of the temporary project settings (seen: LS-P1 of the agent-supervisor plan), `capture script on MessageDisplay` (never tried), `Read` of the capture file (seen: LS-P1 of the agent-supervisor plan)

### LS3: whether replaced text is what the user sees

The hook returns a fixed replacement for one known line, and the user says what the screen shows. It settles P45. It runs only if LS2 passed.

Calls: `Write` of the temporary project settings (seen: LS-P1 of the agent-supervisor plan), `capture script on MessageDisplay` (seen: LS2's passing run), `replacement text returned by the hook` (never tried), `Read` of the capture file (seen: LS-P1 of the agent-supervisor plan)

### LS4: whether a hook is handed the next-step box

The capture script is registered on PreToolUse for every tool, and the main session ends one turn with a next-step box. It settles P53: whether the hook is handed that call, under which tool name, and with which fields.

Calls: `Write` of the temporary project settings (seen: LS-P1 of the agent-supervisor plan), `capture script on PreToolUse` (never tried), `mcp__ccd_turn__wrap_up` (seen: record 1226 of this session's transcript), `Read` of the capture file (seen: LS-P1 of the agent-supervisor plan)

## Blockers

Nothing the user approved is out of this plan, and no blocker is established yet. Two pieces depend on something Claude Code may not do on this machine, and each rests on an unchecked row (P44, P45, P53) that a live step settles. Each is built in full, and each says what the plan still delivers if its live step fails. A blocker is reported only in the cited form defined under "Global constraints": the main session copies the failing step's capture file into the report as the quoted line, with `removed by`. Until then the full scope stands.

**Stopping a false quote before the user reads it, in chat.** The part that may be blocked is the display pass of W10. It is blocked if the MessageDisplay event does not run in the desktop app or its replacement text is not drawn: `blocked` by the capture file of LS2 or LS3 (the one with no input from the event, or the screen the user reports), `removed by` a Claude Code version whose display event runs in the desktop app. The chat check itself is not blocked, because the one Stop hook runs after each of the main session's turns (`C:\Users\Patrick\.claude\gates\README.md:41` `It is the one Stop hook, and it runs in the background after each of the main session's turns`), and W10 and W11 read the turn from there. If the display pass is blocked, a message the main session sent through the claim-checker first was checked before the user saw it (W11), and a message it did not is corrected at the end of the turn and named to the user (W10, W11). The full chat check is delivered either way.

**Gating the next-step box before it is sent.** The part that may be blocked is a hook refusing the box at the call (W2's fourth part). It is blocked only if LS4's capture file shows the hook is not handed `mcp__ccd_turn__wrap_up`. The line `C:\Users\Patrick\.claude\gates\percall.py:579` `QUESTION_TOOL = "AskUserQuestion"` shows only that the gate judges one tool today, which adding the tool name removes, so it is not the block. Whatever LS4 finds, the box is still read: the transcript holds the box call with its `recap`, `ask` and `actions` (P47), so W10's and W11's end-of-turn pass reads the box from the transcript record as part of the turn's last message, and W11's claim-checker writes the OPTION lines for its buttons. What the plan would then lack is only the refusal before the box is shown; the correction after it and the notice on the user's next prompt stay. That is removed by LS4 passing.

## Builds and tests, in one place

No task asks for a Hydra build. The main session runs each hooks task's own test file on its branch, then the whole hook suite once on the join, because W2, W6 and W11 change `percall.py`, which every call runs through. Those three edit that file one after another, W2 first, then W6, then W11, each on the tip the one before left. W10 and W11 share `chat_check.py` and `wake.py` the same way. W7 needs only the pointer check.

## Out of scope

The user approved a proposal that put these five under "Later, or only if those fall short". The source is `C:\Users\Patrick\AppData\Local\Temp\claude\s\832435677980\scratchpad\approved-proposal-2026-12-13.md`, copied whole above.

| Item | Chosen by |
|---|---|
| Approval only by a clear go | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| Memory notes can't be cited as the user's rules | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| An outside auditor before each build or merge | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| A firmer cap on session length | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |
| A written hard stop for executors | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) |

The first version of this plan ended this section by leaving the main session's chat text outside the plan and asking the user about it. That is withdrawn. Chat text is in the plan: W10 and W11.

## Questions

None. The first version's two questions are withdrawn, and the one the revision left is withdrawn too. Each asked the user to accept less than the approved proposal and the revision: a quote check for marked quotes only, chat text left to an optional check, and a later "option B" that built only the marked-quote chat check. The user's words on the first two are "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b), and this plan's own rule, stated above, is that no question asks the user to accept less. An option that gives up part of the user's words, with no code or harness line that blocks the full scope, is not a choice the user would want either way, so it is not asked. Cost is not a blocker. The plan builds the full scope: W10 and W11.

**What you will see once this is built (a statement, not a question).**

- Every message the main session sends you has been read by a claim-checker first, so each reply arrives later by the time that run takes, and costs one more agent run. A message nobody read is followed by a correction, and your next message shows a notice naming it.
- Every agent launch waits for a claim-checker to clear its brief, so a launch costs one more agent run too.
- A scope finding in a reviewer's hand-back reaches your screen.
- If the display event works here (LS2, LS3), a quote marked as yours that you never typed is replaced on screen by a notice.

W9 counts how many messages and briefs were read, so the cost is a measured number. If the delay is more than you want, say so; the plan does not offer to build less.

(Which agents wait for the brief check is not a question. The approved proposal says "Before a wave of agents starts, one claim-checker reads all its briefs", with no exception by type, so every type but the claim-checker waits, card writers included; W3 gives a card writer its own built form. A brief the checker faults is not a question either. The proposal says "A hook makes sure it ran", so a rebuilt brief is a new brief and needs its own check. W6 says so.)

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A marked quote the user never typed is refused in a question box | W2, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W2 | `test_question_gate.py`: the b1bd4715 offer, marked, is denied |
| A marked quote the user never typed refuses a plan's stamp | W5, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W5 | `test_premise_evidence.py`: the same fixture on a plan line |
| A marked quote the user never typed stops an agent's launch | W6, criterion 2 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: a cleared brief holding it is denied |
| Every quote check reads the transcript, never the words file | W1, criterion 7 and "What the reading found" | "the user's words and the code are the sources of truth, not the plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W1 | `test_users_words.py`: with the words file edited to hold the offer, the offer is still refused |
| A plan line that credits the user with words outside the marked form cannot be stamped while it stands | W4, criterion 9 | "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: the b1bd4715 sentence on a plan line; no SAID line, a false quote and a not-the-user's line each refuse the stamp |
| A brief that credits the user with words outside the marked form is not launched | W6, criterion 10 | "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: the brief with the b1bd4715 sentence is not launched with a `clean` line alone, nor with a not-the-user's SAID line |
| The main session's part of a built brief opens with the sentence that says nothing under it is the user's words | W3, criterion 9 | chose "Yes, fold them in" to "Fold these root fixes into the plan revision?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W3 | `test_brief_build.py`: the sentence, read from the script's constant, is the reading part's first line |
| A question box or next-step box is refused until a claim-checker's report, tied to it by fingerprint, has a line for every option | W2, criteria 2 and 3 | chose "Yes, fold them in" to "Fold these root fixes into the plan revision?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W2 | `test_question_gate.py`: this session's real box with no report is denied; a report missing one option is denied; one changed character is denied |
| An option that gives something up shows the user, in its own text, which of the user's words it gives up | W2, criterion 2 | "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W2 | `test_question_gate.py`: the box is denied until the accepting button's text holds the quoted words |
| A numbered question never passes a NARROWS line | W4, criterion 5 | "why is the planner trying to narrow the scope of what i asked for?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: the NARROWS line for this plan's first version, citing `question 1`, is refused |
| A marked quote the user never typed, in the main session's chat, wakes the main session to correct it and is named to the user | W10, criteria 1 and 3 | "the main session is a significant weak spot" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W10 | `test_wake.py` and `test_chat_check.py`: the b1bd4715 offer in a turn's last message wakes the session; the notice is on the next prompt |
| The chat check never passes silently when it could not read the turn | W10, criterion 4 | "the main session is a significant weak spot" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W10 | `test_wake.py`: a transcript that never gains the turn's last record wakes the session with the could-not-read sentence |
| If the display event works here, a false marked quote is replaced on screen before the user reads it | W10, criterion 8 | "the main session is a significant weak spot" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W10 | `test_chat_check.py`: a captured batch holding the quote returns text with the notice and without the quote |
| Every message the main session sends the user is read by a claim-checker, with no exception by kind of message | W11, criteria 1, 2 and 3 | "the main session is a significant weak spot" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W11 | `test_wake.py`: this session's real chat question with no CHAT line wakes the session; only a cleared text, the command's printed text or an empty turn wakes nothing |
| The planner's page no longer offers Out of scope, or a question, as a home for a promise with no task | W8, criterion 3 | "why is the planner trying to narrow the scope of what i asked for?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W8 | The reviewer reads `agents/planner.md` whole and quotes the replacing sentence |
| The premise map page and the doc review page no longer let a question pass, or fix, a narrowing | W7, criterion 3 | "why is the planner trying to narrow the scope of what i asked for?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W7 | The reviewer reads both pages whole against W4's and W5's code |
| A property the main session states without having read it is a finding before the message is cleared | W11, criterion 8 | chose "Yes, fold them in" to "Fold these root fixes into the plan revision?" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W11 | The reviewer reads the claim-checker page as W8 leaves it; W11's test shows an uncleared message wakes the session |
| A built brief's copied parts equal their sources character for character | W3, criterion 1 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W3 | `test_brief_build.py`: compare with the words file and `git show` |
| The main session's additions sit only under their own heading | W3, criterion 2 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W3 | `test_brief_build.py`: the reading text appears in no other part |
| A brief edited after it was built or checked is not launched | W6, criterion 1 | "the biggest weak spot is specifically the briefs that the main session gives to the agents it spawns" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: one changed character denies the launch |
| No agent but a claim-checker starts on a brief no claim-checker cleared | W6, criteria 1, 3 and 7 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: uncleared Agent launch denied, uncleared Workflow agent refused, claim-checker passes |
| A faulted brief is not launched until a fresh check clears it | W6, criterion 9 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W6 | `test_brief_gate.py`: a `findings` line records nothing |
| The words file is written from the transcript and keeps words typed before a compaction | W1, criterion 3 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W1 | `test_users_words.py`: the compaction fixture |
| The claim-checker flags scope narrowing, in briefs and in question boxes | W8, "The claim-checker's page" | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W8 | The reviewer reads the page against the hook, W8 criterion 2 |
| Step 9 of the code review gains its mirror, and the plan review page says an exclusion needs the user's words | W7 | "that sounds good. start he plan" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W7 | The reviewer reads each page against its owner, W7 criterion 2 |
| A code reviewer shows where each thing the user asked for was delivered | W4, criterion 1 | "the reviewers should be aiming to find any holes, gaps, incorrect assumptions, or scope limitations i didn't ask for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W4 | `test_handback_lines.py`: no ASKED line refuses the stamp |
| Every exclusion in a plan carries the user's words or a cited blocker, and never a numbered question | W5, criteria 2 and 3 | "so you're using a question box to try and narrow the scope of what I asked for" (session ba89accf-659e-45ca-8086-f323c2b2955b) | W5 | `test_premise_evidence.py`: the 97245ab7 fixture is refused, and a row citing a question the plan holds is refused |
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
| P39: The gates already run one Stop hook, `wake.py`, after each turn of the main session, and it does nothing for a subagent's stop. | code | `C:\Users\Patrick\.claude\gates\README.md:41` `It is the one Stop hook, and it runs in the background after each of the main session's turns; a subagent's stop does nothing.` | checked 2026-12-13 |
| P40: In the desktop app, a Stop hook in a temporary project settings file that exits 2 started a new turn of the main session holding the hook's text. | code | `C:\Users\Patrick\.claude\gates\tests\probe_results.md:244` `A new turn started by itself about 20 s later` | checked 2026-12-13 |
| P41: Claude Code writes the transcript in batches, so a record can reach the file after a stop hook has read it. | code | `C:\Users\Patrick\.claude\gates\README.md:242` `Claude Code writes the transcript in batches` | checked 2026-12-13 |
| P42: The desktop app sends no `last_assistant_message` to the hook that runs when an agent stops. | code | `C:\Users\Patrick\.claude\gates\README.md:242` `The desktop host sends no` | checked 2026-12-13 |
| P43: The main session's Stop input in the desktop app holds the turn's last message, or the transcript it names does by then. Neither was seen. Claude Code's hooks page, read on the web on 2026-12-13, says the Stop input carries the field and that the transcript may lag; the probe notes were searched for a capture of the main session's Stop input and hold none with that field. | unchecked | `C:\Users\Patrick\.claude\gates\tests\probe_results.md` | LS1, blocks W10, W11 |
| P44: The installed Claude Code runs a MessageDisplay hook in the desktop app and hands it the main session's text as it is drawn. Only the hooks page says so, read on the web on 2026-12-13; the gates' registrations were read whole and hold no such event. | unchecked | `C:\Users\Patrick\.claude\gates\settings.fragment.json` | LS2, blocks W10 |
| P45: Text a MessageDisplay hook returns is drawn in place of the original in the desktop app, and the transcript keeps the original. Only the hooks page says so. | unchecked | `C:\Users\Patrick\.claude\gates\settings.fragment.json` | LS3, blocks W10 |
| P46: The prompt hook never refuses a prompt and says a refusal in a notice to the user instead. | code | `C:\Users\Patrick\.claude\gates\README.md:43` `A prompt is never refused here, so a part's deny or ask is said in the` | checked 2026-12-13 |
| P47: The question that asked the user to accept a marked-quotes-only check was sent through the next-step box, the tool `mcp__ccd_turn__wrap_up`, in record 1226 of this session's transcript. | code | `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\ba89accf-659e-45ca-8086-f323c2b2955b.jsonl:1226` `"ask":"Accept that the quote hook judges only quotes marked with a session id?"` | checked 2026-12-13, read with grep |
| P48: The premise map page lets a Chosen by cell hold a numbered question, with no limit on what the question may do. | code | `docs/agents/premise-map.md:81` `where N is a numbered item under the plan's own heading that starts` | checked 2026-12-13 |
| P49: The doc review page makes a question in the plan the fix for a plan that narrows, swaps or drops part of the proposal. | code | `docs/agents/doc-review.md:65` `and the fix is a question in the plan, never a sentence explaining the change` | checked 2026-12-13 |
| P50: The question gate lets a box through when every question in it files a ruling. | code | `C:\Users\Patrick\.claude\gates\question_gate.py:77` `if closing is None or ruling_only(data.get("tool_input")):` | checked 2026-12-13 |
| P51: The hand-back check confirms a line exists and its quote is real, not that the quote bears on the fact. | code | `C:\Users\Patrick\.claude\gates\README.md:71` `The check cannot tell whether a real quote bears on the fact, and the none forms carry nothing it can test` | checked 2026-12-13 |
| P52: The question gate judges only the tool named `AskUserQuestion`. | code | `C:\Users\Patrick\.claude\gates\percall.py:579` `QUESTION_TOOL = "AskUserQuestion"` | checked 2026-12-13 |
| P53: A PreToolUse hook is handed the main session's `mcp__ccd_turn__wrap_up` calls, with the recap, the question and the buttons. The gates folder was searched for that tool name and holds no mention and no record of it. | unchecked | `C:\Users\Patrick\.claude\gates\percall.py` | LS4, blocks W2 |
| P54: This session's transcript holds the chat message in which the main session asked the user to accept a claim-checker that reads chat text only when the main session sends it a draft. The earlier text of this row, that the message held the words "optional claim-checker", was wrong: those words are the main session's later note of the user's words, and the message is the closing message at record 1231, read with grep. | code | `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\ba89accf-659e-45ca-8086-f323c2b2955b.jsonl:1231` `Do you accept that for now, or do you want a further task for chat text?` | checked 2026-12-13 |
| P55: The display pass on the largest live transcript finishes inside the timeout its event is registered with. Nothing was timed. | unchecked | `C:\Users\Patrick\.claude\gates\settings.fragment.json` | W10 |
| P56: The watch already has a longest wait, `stall.STALL_SECONDS`, which W10 uses as its cap for reading the transcript. | code | `C:\Users\Patrick\.claude\gates\wake.py:63` `if waited >= stall.STALL_SECONDS:` | checked 2026-12-13 |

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

A second blind scout, sent with the plan's revision, read the user's words items 1 to 13. Its list follows unchanged.

**What problem should be solved.** In the 2026-12-13 session the user first asked for reviewers to act as adversarial auditors. The user's words and the code are the sources of truth, not the plan. The user wants reviewers to find holes, gaps, wrong assumptions and "scope limitations i didn't ask for" (items 4-9). Then the main session, while planning that very job, used a question box ("Accept that the quote hook judges only quotes marked with a session id?") plus a chat question about leaving its own chat text to an optional claim-checker. The user read both as the main session "using a question box to try and narrow the scope of what I asked for" (item 10). The user asked whether the plan fixes this, because the claim-checker checked that the questions were accurate, not whether they asked the user to give something up (item 11). The user then asked how a gap opened between what they asked for and what the planner wrote, and why the planner narrows scope (item 12). The user approved folding root fixes into the plan revision (item 13). So the job has two layers. The first is the original ask: more adversarial review, covering reviewers, the main session and its briefs to spawned agents, at the highest value for the lowest cost. The second is a root-cause fix. Today nothing in the hooks or agent files compares the planner's plan, or the main session's questions, against the user's words for dropped, swapped or narrowed scope. The only comparison step is prose in doc-review.md, and no hook checks it. The fix must also not do to the user what it is meant to catch: no scope cut put as a question, and no unasked narrowing.

| id | What any plan must stand on | Where read |
|---|---|---|
| B23 | The user's own words are the spec, not the plan. Items 4 and 10-13 say scope narrowing was the failure: "a question box to try and narrow the scope of what I asked for", and "why is the planner trying to narrow the scope of what i asked for?". Every narrowing, swap or drop of the ask is a finding. It is never a question put to the user, and never a sentence explaining the change. | users-words-2026-12-13.md items 4, 10, 12; `docs/agents/doc-review.md:65` ("Every place the plan narrows it, swaps a part of it or drops a part of it is a finding, and the fix is a question in the plan, never a sentence explaining the change") |
| B24 | The planner narrows scope because nothing in the planner's loop makes it carry the ask forward. `planner.md` tells the planner to prove premises and Chosen-by cells, and never to offer its own reading as a question. It has no rule to restate every clause of the user's ask and show each one covered. The only "what the user asked for" comparison is a reviewer's reading; no hook checks the section. A plan that fixes the narrowing must say where the check lives, since a rule line alone is not forced (memory notes "rule-text-does-not-force-agents", "more-rules-do-not-fix-agents": fix in structure). | `C:\Users\Patrick\.claude\agents\planner.md:13-19`; `docs/agents/doc-review.md:65`; grep of `C:\Users\Patrick\.claude\gates\*.py` and `docs/agents/*.md` finds "What the user asked for" only in doc-review.md:65 |
| B25 | The claim-checker checks facts and options, not scope. Its steps cover "Numbers", "References", "Paraphrases", "Unsourced confident claims", "Compliance claims" and "Decision questions" (whether options lean). None asks "does this question ask the user to give up part of what they asked for?" That is the gap the user named in item 11. | `C:\Users\Patrick\.claude\agents\claim-checker.md` step 4; `docs/agents/doc-review.md:61` (Decision questions: predicate quoted, examples, lean, strongest case against); users-words item 11 |
| B26 | The question gate only forces that a claim-checker ran after a planner or reviewer hand-back. It does not know the checker read this box, and it ignores a question typed in chat with no box. So a narrowing question reaches the user whether or not the checker is sound. The previous plan listed "A go question typed in chat with no box. No hook sees it" as out of scope. The user's item 10 was partly about chat text, so this exclusion now conflicts with the ask. | `C:\Users\Patrick\.claude\gates\question_gate.py` (docstring and `closing_agent`); `C:\Users\Patrick\.claude\gates\README.md:21` ("the gate knows that a claim-checker ran, not that it read this box"); `docs/superpowers/plans/2026-11-28-critical-agents.md` "Out of scope" section |
| B27 | The main session's own chat text is the user's biggest open channel. Item 6 says "the main session is a significant weak spot", and in item 10 the narrowing came in chat as well as in a box. Hooks judge tool calls (`percall.py` runs the question gate on the question-box tool only; `stall.py` and `prompt.py` handle prompts and stalls). No hook reads the main session's prose. A plan must say what, if anything, covers chat text. "Optional claim-checker" is the thing the user objected to. | users-words items 6, 10; `C:\Users\Patrick\.claude\gates\README.md:11` (what percall runs in the main session); grep of `percall.py`, `stall.py`, `prompt.py` finds no chat-text check |
| B28 | A question box must not be a place where the main session or a planner sets scope. Rule 15 and the planner file already say a rule a plan makes up is never put to the user as a question, and agent rule 12 makes an unasked visible change a question before merge. Whether "does the quote hook judge only session-marked quotes?" is a design fact (read from code) or a scope choice (the user's) has to be decided from the code and the user's words before any box is shown. Memory notes name the same traps: "ask-only-game-or-permission-questions", "side-effects-are-questions", "a-chosen-wording-is-not-relitigated". | `docs/agents/agent-rules.md` rules 12 and 15 (lines 18, 21); `C:\Users\Patrick\.claude\agents\planner.md:19`; users-words item 10 |
| B29 | The "quote hook" claim has to be checked against the code before it is repeated. The ruling gate's words test judges a ruling line only against a named session's transcript or card. The Promise map's Chosen-by cell is judged by `premise_evidence.py` ("neither the user's words with a session id nor ..."). A quote with no session id is, on the premise-map page, "refused", and on the code side the hook's refusal text says a session id is needed. Whether anything checks a quote that sits elsewhere in the plan, such as `## What the user asked for` or a brief, is unread. That quote may be unjudged. | `C:\Users\Patrick\.claude\gates\premise_evidence.py:529` and `:612-614`; `docs/agents/premise-map.md:65, 80-83`; `C:\Users\Patrick\.claude\gates\ruling_rules.py:223-276` (`words_problem`) |
| B30 | Reviewers today check a plan against a proposal the user answered, but they are trusting. Item 4 says reviewers "are too trusting" and must be "adversarial auditors". The reviewer file runs derive-once for code and doc-review for documents, and adds one stamp line. The plan must say what an adversarial pass adds beyond that. It must also keep "one review per change, then done" (rule 5, D107), or else the user must be asked, because rule 5 rules out a second checker. | users-words items 4-5; `C:\Users\Patrick\.claude\agents\reviewer.md:9`; `docs/agents/agent-rules.md` rule 5 (line 11); `docs/superpowers/plans/2026-11-28-critical-agents.md` "The question gate" section (P31 note on the checker rule 5 rules out) |
| B31 | Briefs the main session writes to spawned agents are named the biggest weak spot (item 7). There is no hook or template that checks a brief against the user's words. Rule 9 says a brief is another agent's summary. The blind-list scout's brief is the one case deliberately limited to the user's words, `CONTEXT.md` and the repo. A plan that touches briefs must say how a brief gets checked and by whom, without leaning on the main session's own memory. | users-words item 7; `docs/agents/agent-rules.md` rule 9; `docs/agents/premise-map.md:111`; `C:\Users\Patrick\.claude\agents\scout.md:13` |
| B32 | The rule for what shape the fix may take: the user wants cost-effective changes (item 8, "highest value ... lowest cost"). The memory notes "more-rules-do-not-fix-agents" and "rule-text-does-not-force-agents" say a new line in an agent file is not enough. Root fixes must change what hooks or structure force. Each hook or gate that can refuse needs a test on its own motivating case and on each "Normal work a gate must let through" row it can meet. | users-words items 8, 13; `C:\Users\Patrick\.claude\agents\planner.md:17` (tests for gates, README "Normal work a gate must let through"); `C:\Users\Patrick\.claude\gates\README.md:162-187` |
| B33 | Plan 2026-11-28-critical-agents.md (T6 rescan report 98e517f38) is the base the user called good but not far enough (items 3-4). New work must say which of its pieces stay (hand-back lines, blind list, question gate, claim-checker) and which change. Every change to its design that narrows or drops a piece the user already approved is itself a question, not a note. The user's "yes" in item 13 covers only the root fixes discussed in chat, not other edits. | users-words items 3-4, 9, 13; `docs/superpowers/plans/2026-11-28-critical-agents.md` ("Suggestions I changed or dropped", "The design", "Questions" sections) |
| B34 | The brief that started this job must be checked for the same fault. The plan's own "What the user asked for" section must quote items 4-13 whole and in order, with the session id (ba89accf-659e-45ca-8086-f323c2b2955b). The plan must also hold a clause-by-clause list of what item 4 asks, so a reviewer can find any clause with no task. Clauses: reviewers as adversarial auditors; sources of truth are the user's words and the code, not the plan; find holes, gaps, incorrect assumptions, and unasked scope limitations. | users-words items 4-5, 9; `docs/agents/doc-review.md:65` (the plan quotes the proposal and the answer under `## What the user asked for`) |
| B35 | Items 10-13 mean the planner must stop and report, not resolve, when the code or its own working contradicts or narrows the user's words. This rule is already in the preamble and the planner file. A plan must check that the planner's route to stopping still works when the contradiction is the plan's own scope. | `docs/agents/brief-preamble.md:119` (a result that contradicts the user's words stops you); `C:\Users\Patrick\.claude\agents\planner.md:21`; `docs/agents/agent-rules.md` rule 3 (no work starts without the user's yes) |

Not read, so marked open: whether the transcript of session ba89accf holds the main session's exact chat wording of the "optional claim-checker" question. Only the user's typed words were given to me, so I cite items 10-11 as written there, and the transcript wins where they differ. I also did not trace what `agent_stop.py`'s plan checks (`_plan_problem`, cited in premise_evidence.py:18) do with a `## What the user asked for` section. B24 and B29 say to read that first.
