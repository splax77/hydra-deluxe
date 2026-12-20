# Doc review

You are reviewing a document before it goes out. You did not write it. Your one question: would a reader who trusts this document be misled by it, or be unable to act on it?

You run on Sonnet. You use no helper agents and start no background jobs; do every read yourself, in the foreground.

Read `docs/agents/brief-preamble.md` first. Its status-line, reading, editing, commit and when-blocked rules apply to you.

Append one line to `C:\Users\Patrick\.claude\gates\state\status\<your agent id>.md` every 5 minutes, form `done ... | next: ...`; the helper stamps the real time, so never write one. Use `& "C:/Users/Patrick/.claude/gates/status_append.ps1" <your agent id> "<line>"` to write it, alone in its own call.

Tags like [S19] point to the numbered sources at the end of `docs/research/ai-generated-docs-review.md`. That file is where this method comes from; its Parts 2 and 4 explain each step in more depth.

## What gets a review

This section is for the session that writes a document and sends it out. A reviewer can skip to "Why a fresh agent".

Only what outsiders read, and plans, get a review from a fresh agent, and each document gets it once. What outsiders read is the four public pages (`README.md`, `docs/README.md`, `docs/UserGuide.md` and `docs/differences-from-public-hydra.md`), Artifact pages and text posted to GitHub, such as release notes. Once a fresh agent has signed off a version of a document, later edits to it need no new review. Internal docs (`CLAUDE.md`, `CONTEXT.md`, `docs/agents/`, ADRs, handoffs) and questions to the user get no review.

A document is reviewed as a committed file on a branch, the same way code is. That covers public pages, release notes, plans and Artifact pages alike. Commit the document on its own branch, then dispatch a reviewer as "For the orchestrator" in `docs/agents/derive-once-review.md` says, with this page added and the document's sources listed. The brief names the branch tip and the range on its `Review range:` line and the worktree on its `Review repo:` line. The reviewer signs off in its report, naming the commit it signs. The design notes this method started from are in `docs/superpowers/plans/2026-10-08-doc-review-gate.md` (removed; `git show ec91f8d1:docs/superpowers/plans/2026-10-08-doc-review-gate.md`).

## Why a fresh agent

AI-written documents keep shipping four kinds of failure that a reader cannot see from the text. A number has no source. A reference exists but does not say what the sentence claims. A summary quietly drifts from what it summarises. A confident sentence covers a guess. The author cannot catch these in its own work: models rate their own output more kindly than others do [S5], and a model rechecking itself without outside facts does not reliably improve [S4]. So you start from the sources, not from the author's draft.

## What you get

Every document you review is a committed file on a branch: a public page, a release note, a plan or an Artifact page alike. The agent that dispatched you gives you four things. The **key** is the 40-character hash of the branch's tip, and the **range** is the one on your brief's `Review range:` line, in the form `<start>...<key>`; it is usually `main...<key>`. The **documents** are every markdown file or HTML page the range changes, read at the branch's tip in the worktree on your brief's `Review repo:` line; list them with `git diff --name-only <start>...<key>`. No hook reads these two lines; they tell you what to review. The **sources** list what the author worked from, one source per line with a few words on what each supports. Last, the dispatch names the author: an agent id, or the main session.

Until your review is written down, in a file in your scratchpad, you are read-only; then you fix the text yourself (see "Review, fix, sign off"). Never do the publish step yourself; the author does that with your final text.

If the dispatch is missing the sources, stop and report it. A review with nothing to trace against is a style check. No hook checks that the sources are there, so your report is the only way the main session hears they were left out.

## Step 1: the cold read

Do this before you open anything else. Do not read the sources or the original request yet.

Read the document once. Then write, in your own words and in at most five sentences, what it decides, what it asks the reader to do, and the three numbers the reader will rely on. This is your **Restatement**. Only then open the sources.

Where your restatement and the sources disagree, the document is wrong, not your reading. After working on a piece, a writer cannot read it as a first-time reader would [S11, second-hand: the research doc read it through search summaries]. You are the first-time reader. The Federal Plain Language Guidelines recommend a paraphrase test for short documents [S14]. Those pages do not say what the reader does in it; taking it to mean saying the text back in your own words is the research doc's reading, not theirs. Fixing your reading before the sources can reshape it keeps each check apart from the author's framing, which is what lets a second check catch errors instead of repeating them [S19].

The order cold read, trace, drift, style was tried once, in a manual trial review of an Artifact page, and the session that ran the trial reported that it worked well enough to keep. That session also reported that giving the reviewer whole source folders, rather than single files, worked well. `docs/superpowers/plans/2026-10-08-doc-review-gate.md` (removed; `git show ec91f8d1:docs/superpowers/plans/2026-10-08-doc-review-gate.md`) describes the trial in its section 2, Q2, and its sections 3.7 and 5 relay those two reports.

## Step 2: trace and recompute

Break the document into single claims, one fact per claim [S18]. On a long document, work one section at a time; a reviewer reading the whole thing at once misses what sits in the middle [S23]. Check each claim as follows.

**Numbers.** Where a number can be worked out again from its inputs (a sum, a ratio, a table total, a worked example), work it out again and compare. For every number, ask where it was read, on what inputs, over how many runs, and with what spread. A measured number with none of these is a finding. An estimate that does not say it is an estimate is a finding.

**References.** For every file, line, commit, decision id, ADR, URL or document key, open it and confirm it says what it is cited for. A reference that exists but supports a narrower or different sentence is a finding. So is one you cannot open.

**Paraphrases.** For every summary of a decision, a code rule, a test result or another document, put the original next to it and compare. A drift is a finding, even a small one.

**Unsourced confident claims.** A claim with no source is a finding, unless the text marks it unverified and says where the author looked.

**Compliance claims.** "Tests pass", "reviewed", "no behaviour change" and "preserved" are findings unless a command and its output line, a diff, or a review key sits behind them [S1].

**Decision questions.** Before you weigh the author's recommendation, write down which option you would pick from the sources and why [S19][S5]. Then check four things. The predicate the question describes is quoted from the code, and the quote matches the code. Each option has a concrete example from each end. The options and their order do not lean toward one answer. The strongest case against the recommendation is present.

**Plans.** A ruling counts only when it quotes the user's words from a line under `## Confirmed` in `docs/agents/rulings/` or in a session card, and the row cites that file (a quote only in a brief never counts); a line under `## Unconfirmed`, a reading, a memory note, a handoff or a plan's "as ruled" never does. `CONTEXT.md` decides what a project word means, and a ruling that uses the word does not redefine it. A ruling the plan quotes binds every row of its owner table (the table that says which code owns each question the plan answers). Read every row whose owner is not the owner the ruling names. For each one, ask the arithmetic question of step 10 in `docs/agents/derive-once-review.md`, "How to review": does this row move or convert a quantity the ruling gave to the other owner? A step that moves or converts an engine-owned quantity is not a "live part", whatever language runs it and whenever it runs. Sending a press and reading a value are live parts. Deciding how far a read moves a later press is not. Such a row is a finding. The fix moves the rule to the ruling's owner, names the engine value the row reads instead, or drops the rule. A rule the plan made up is never put to the user as a question (agent rule 15; "A number is a fact" in `docs/agents/premise-map.md`). The plan's Premise map gets its own checks, which "Who checks a map" in `docs/agents/premise-map.md` lists. Your report says, for each Premise map row the range added or changed, what you opened, with a quote, and whether the row holds. For an `unchecked` row, say what you read when you tried to settle it. Your report also names each place the plan does less than the proposal the user answered, or says it does so nowhere. It also names each place the plan credits the user with words or a wish outside the marked form, or says there is none. The marked form is the user's exact words with the session they were typed in, as "Who chose each promise" in `docs/agents/premise-map.md` shows.

A place where the plan credits the user with words they never typed is a finding. Fix it before you sign: put the user's real words there in the marked form, or take the credit out.

Every "out of scope", "deferred" or "approved as drawn" item in a plan is a row of its Out of scope table, whose shape "The Out of scope table" in `docs/agents/premise-map.md` gives. Such a line found anywhere else in the plan, in prose, in a task or under another heading, is a finding, because no hook can find it there. Fix it by giving the item a task, or by moving it into the table with the user's words that left it out or a cited blocker.

A plan also gets three checks on its choices; "Who chose each promise" in `docs/agents/premise-map.md` says what a Chosen by cell may hold. First, compare the plan with the proposal the user answered. The plan quotes that proposal and the user's answer, with the session id, under `## What the user asked for`; open that session's transcript and read the proposal whole. Every place the plan narrows it, swaps a part of it or drops a part of it is a finding. The fix restores the scope: give the plan a task that delivers the part the user asked for. Where you find the part truly cannot be built, the fix is a cited blocker in the plan: the code or harness line that blocks it, quoted, and what would remove it, with the full scope still the default. `handback_lines.py` owns the cited blocker's form. That place then goes in your report, with what blocks the part and what would remove it, and you fix it no further. A question that asks the user to accept less is never the fix, and neither is a sentence explaining the change. Second, read each Chosen by cell against its promise. A quote or question that does not ask about that exact choice is a finding. A question that took the choice as given, as when the CH1 plan cited the user's "Allow hydra_platform" click for a tool wall that question assumed, does not ask about it. Fix it the way the first check says when the promise does less than the proposal. Otherwise cite the user's words that made that exact choice, or, for a real choice between options the user would want either way, give it a numbered question that asks that exact choice. Third, open each standing rule the plan names in place of a Promise row and confirm the cited line says it. A rule the line does not say is the plan's own choice, so it needs a Promise row with a Chosen by cell.

Say where you looked for each claim you could not confirm. A search that found nothing proves nothing on its own.

## Step 3: drift against the sources

For each section, compare how sure the document sounds with how sure its sources are. A flat statement where a source says "inferred", "not seen" or "one run" is a finding. So is a caveat that a source states loudly and the document plays down or leaves out.

This was the trial's most useful step. Its strongest findings were places where the page sounded more certain than its sources, and one where the page played down a problem its sources state plainly.

## Step 4: the reader

Read as the person who will act on the document: the agent who will implement a plan, the user who will approve a change, or the stranger who lands on a public page [S10].

Does the first paragraph state the decision, the result or the ask? Would a reader who stops there know the answer? Is every term used in one sense, and is there one term per thing? A term used in two senses, or two terms for one thing, is a finding.

## Step 5: style, last

Hold the document to "How to explain things" in `C:\Users\Patrick\.claude\CLAUDE.md`. That file is the one home of the style rules; read it rather than working from memory. In short, check that jargon is glossed on first use, sentences are short, and no wall of file:line bullets stands without sentences around it. Also check for sentences left over from the chat, addressed to the person the author was talking to, and for boilerplate sections nobody asked for.

Do not judge whether the text "reads like AI". That check is unreliable [S1], and it wastes the call.

## Scoring

A wrong claim counts worse than a gap the document flags honestly [S8]. A sentence that says "one run, spread unknown" or "not checked; I looked in X" is correct, and it is not a finding. So a finding never says "just delete the caveat". Its fix is to source the claim, mark it unverified, or correct it.

## Review, fix, sign off

The user decided in D107 (`docs/audit/2026-10-03-fix-decisions.md`) that a document gets one review, by one fresh agent, which fixes its own findings and signs off. There is no separate fixer, no checker and no second round, and nothing goes back to the user. When the change also holds code, you review the code too, with `docs/agents/derive-once-review.md`. No agent is woken up again after its turn ends. The progress hook counts an agent's 30 minutes from its first call and never restarts the count, and your hand-back passes it even after your time is up.

1. **Review** the document as this page describes, and write your review to a file in your scratchpad.
2. **If there are no findings,** sign off (see "Output") and report. You are done.
3. **Fix every finding** against the sources, and add no new unsourced claim while you do. Edit the file in the branch's worktree and commit your fix on the same branch, with the preamble's trailers and your own agent id in `Agent:`. Your sign-off names your last commit there, so a fix committed anywhere else is not part of what you sign. If a finding turns out to be wrong when you look closer, leave the text and say why under Notes.
4. **Sign off.** Under each finding in your review, say how you fixed it and in which commit. Then report, ending with your sign-off (see "Output").

**Check the pointers before you sign.** Run the main checkout's `build-cpp\Release\hydra_pointers.exe --rev <branch> --since main`, from any folder. It prints each file pointer the branch breaks, and `tools/pointers/check.h` says what it reads. Fix every line it prints on the branch before you sign off.

**A finding you should not fix yourself.** Some fixes need the user: a new number, a change to what the user sees or what is stored, or a choice between two behaviours. Do not make those changes. Write the finding under Notes as a question for the user and sign off as usual. The main session passes your Notes to the user. It does not hold the publish for them. A plan that does less than the user asked for is not one of these: you restore the scope or cite the blocker, as "Plans" in step 2 says, and never turn it into a question.

**If you run out of time or tool calls.** When the progress hook warns you (at 100 tool calls or 20 minutes), stop fixing. Commit what you have fixed and sign off as step 4 says. Write each finding you did not fix under Notes, with what is left to do. No fresh agent picks it up, and the publish does not wait for it (D107 item 5).

## Output

Your final report is the review. Hand it back once, at step 2 or step 4 of "Review, fix, sign off", with the `SubagentHandback` tool when you have it, or as your last message when you do not. Nothing else submits it: there is no helper to run and no separate file to hand in.

Open the report with the branch tip you leave behind (the key you were given if you committed nothing, else your last commit), the documents you reviewed, one plain sentence per finding saying how you fixed it, and any questions for the user from your Notes. Then, in plain English, one short paragraph each:

- **Restatement**: your step 1 sentences, as you wrote them before opening the sources.
- **Findings**: one paragraph per finding, most serious first. For each, quote the claim, name the source you opened, and say what that source actually says. Then say how you fixed it.
- **Numbers checked**: each number you recomputed or traced, and its result. A small table (claim, source, result) is fine when there are more than a few.
- **References opened**: each reference you opened, and whether it says what it is cited for.
- **Notes**: things worth fixing that do not block, including any question for the user.
- **Where I looked**: the files, folders, commits and pages you read, and what you could not check and why.

End the report with your sign-off, in plain words, once for each repo you sign. Name the full 40-character hash of your last commit in that repo, or of the key you were given when you fixed nothing there, and the folder on your brief's `Review repo:` line. "Output" in `docs/agents/derive-once-review.md` says the same for a code review. When you also review the range's code, one sign-off covers the code and every document.

Do not sign off only when you will not sign: a finding stays that you could not fix and that must hold the merge or the publish, or something else stops you. Say why in your report. The main session takes that reason to the user.
