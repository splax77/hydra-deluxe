# The wait-for-the-wave build gate (plan, 2026-11-29)

Nothing in this plan is approved to build. It goes to one fresh reviewer, then to the user.

## The short version

A main session asks for a build pass before every build. This plan adds one rule to the hook that sees that request. While an executor or reviewer that this session launched is still running, the pass is refused, and the refusal names those agents. When the last one finishes, the same request goes through. Nothing is counted, no plan is read, and nobody types anything.

The planning turned up three things the proposal did not know. They shape the design, so they come first.

1. **The agent records do not say what type an agent is.** The hooks keep one small record per agent, and it holds call counts and times only (P4). So "executor or reviewer, not scout or planner" cannot be read today. Task G1 adds the type to the record, from the field Claude Code already sends with every agent call (P16).
2. **A "still running" record does not always clear.** On this machine at 10:20 on 2026-11-29, 11 of 1,243 agent records were unfinished, and 8 of those were last written on earlier days (P20; a reviewer's count of the `.json` files under `gates\state\agents\`). Six of the 8 have no stop on record at all, and 2 are parked. So the `finished` flag alone would strand a pass, which is the old gate's failure. The design adds one exit that needs no stop: the agent time limit the progress hook already keeps (P15). Question 2 puts that exit to the user, because it narrows the rule's words "reads only live facts".
3. **The red-run exception met the rule, and red runs are dropped.** Hydra's review page lets a main session build a branch before review when a brief asked for a red run (P25). A red run builds a branch with a new test but not its fix, to watch the test fail. Under the rule, that build would wait while any other executor ran. Asked, the user chose "Drop red runs" (question 1, session bb292079-f1f4-42ea-8020-9631263cf0f9). A scout's search that day found 5 real red runs since D314 (2026-11-07), and all 5 failed as their authors expected, so none caught a weak test. Reviewers, audits and the mutation tool caught about 10 weak tests in the same period. D1 and G5 remove red runs from the pages and the posture text, so no build before review is left for the gate to meet.

## What the user asked for

On 2026-11-29 session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4 proposed the text below and ended it with "Should a planner write up this "wait for the wave" gate: yes, or not yet?" The user answered "change the hook text now and create handoff to plan the rest." (P21; that session has no card yet, so task C0 writes it before any go). This is the proposal, word for word (a reviewer read it against that session's transcript on 2026-11-29):

> Keep the one good idea from the plan-run gate: review first, then build the joined result once. Drop the budget, the plan state and the typed allows.
>
> 1. **Change the hook text.** When an executor returns, send its branch to a reviewer without building it. Reviewed branches merge into one join branch, and that join is built once. If it fails, a fresh executor fixes the join, followed by one rebuild.
> 2. **Add one rule to the build-pass hook.** Refuse a main session's pass while any executor or reviewer it launched is still running, and name the agents still running. Scouts and planners don't count. The rule reads only live facts, so it can't strand a build nobody planned for. The last agent finishes, and the pass goes through. No counts, no plan table, no typed line. Different presets, like mutation builds, are already treated as separate builds. The existing "already covered" rule stays.
> 3. **Test it on its own cases before calling it done.** Replay these 14 days of transcripts through the rule. Then run the cases that broke the old gate: a precheck rebuild, a mutation build outside any plan, main moving, and a merge while another session works.
>
> Based on the scan, the rule alone would have held back those 149 builds. The hook-text change removes the per-branch builds the rule can't see. Neither change touches solo fix-build-test loops with no agents running: one session built 26 times with no agents out. That would need its own fix.

Part 1 is done. The hook text changed in hooks merge `a0d382a7ef73e7bfc8e5072a22b0b4ea54269b6b`, and Hydra's pages followed in Hydra merge `7d84c71793d065ad7a657fd14abfdcf6c2ee62c1` after the user said "Yes, change them" (P22). This plan covers parts 2 and 3.

Each sentence of part 2 and part 3 has a home in this plan:

- "Refuse a main session's pass while any executor or reviewer it launched is still running": the rule in "What the gate reads", built by G2 and G3.
- "name the agents still running": "The refusal text", built by G3.
- "Scouts and planners don't count": "Which agent types count", built by G1 and G2.
- "reads only live facts, so it can't strand a build": "How an agent stops counting", built by G2 and proved by G3's tests and R1.
- "The last agent finishes, and the pass goes through": G3's release tests and W1.
- "No counts, no plan table, no typed line": Global constraints 1 to 3, checked in G3.
- "Different presets ... are already treated as separate builds" and "The existing 'already covered' rule stays": the gate changes nothing in `build_rules.py` (P6, P7); G3 tests that `covered()` still answers.
- "Replay these 14 days of transcripts": tasks G4 and R1.
- "the cases that broke the old gate": the four named tests in G3, and the live check W1.
- The solo loop ("one session built 26 times with no agents out") is out of scope. See "Out of scope".

## Existing owners (agent rule 15)

**Which of this session's agents are still running.** One function answers it: `running_agents` in `C:\Users\Patrick\.claude\gates\stall.py` (P1). It reads this session's folder of agent records and keeps the ones whose `finished` field is not set. The wake hook asks the same function (P2). I searched every `.py` file in `C:\Users\Patrick\.claude\gates\` for `finished`, `agents_dir`, `running`, `parked` and `agent_type`. Every other reader of the flag sits inside `stall.py` itself (its stall notices, its past-limit notice, its check-in) or checks one record before closing it by hand in `agent_stop.py`. So there is one owner, and the gate calls it.

**When an agent is past its limit.** `stall.py` already works this out for its "past its time limit and has not handed back" notice: the agent's first call is more than `LIMIT_SECONDS` ago, and that number is the progress hook's own `MINUTES_STOP` (P15). The gate uses that same comparison and that same constant. G2 moves the comparison into one small function in `stall.py` that both the notice and the gate call, so it is written once.

**What type an agent is.** No owner exists. The search above found `agent_type` read only from the hook input of the call in hand (`blind.py`, `percall.py`, `review_dispatch.py`, `agent_stop.py`), and never from a record. The record is made by `progress.check` with no type in it (P4). So the type has to be carried into the record. G1 does that in `progress.check`, which is the one place a record is made and updated on an agent's call.

**Whether a folder's last build still covers it.** `covered()` in `build_rules.py` (P6). The gate does not touch it.

**Where a main session's pass request is judged.** `_main_session` in `percall.py`, at the line that calls `_build_covered` (P5). The hooks' own page says a new per-call rule becomes a module `percall.py` calls, never a second registration (P27). The new check goes on the line before it.

## What the gate reads

When a main session calls `hydra_build_pass`, the hook asks one new function in `stall.py`, here called `wave_running(session_id, now, root)`. It returns the agents that hold the pass. An agent holds the pass when all four of these are true:

1. Its record is in this session's own folder. Another session's agents are never read (P28).
2. `running_agents` returns it, meaning its `finished` field is not set (P1).
3. Its record's `agent_type` is `executor` or `reviewer` (G1 writes the field).
4. Its first call is not more than the progress hook's time limit ago (P15). Question 2 asks about this one.

If the list is empty, the gate says nothing, and the request goes on to the existing "already covered" check exactly as today. If the list is not empty, the request is refused with "The refusal text".

The gate reads the pass request's tool name and the session id, and nothing else. It does not read `repo`, `preset` or `target`. So it holds every preset alike, a mutation build included, and it cannot tell a "planned" build from an unplanned one.

The gate refuses only on proof. If the check raises, cannot read the folder, or meets a record it cannot parse, the pass is handed out and one `systemMessage` line says why. This is how `_build_covered` already behaves (P8). A record with no `agent_type`, or a type that is not a text value, does not hold the pass.

The new check runs before the "already covered" check. Both only refuse, so the order changes no outcome except which sentence a doubly-refused request gets. Running it first is what lets the live check W1 see the release without spending a build.

## Which agent types count

`executor` and `reviewer` count. `scout`, `planner`, `claim-checker`, `card-writer`, `blind-auditor`, `origin-tracer`, `run-miss-tracer` and every other type do not. The names are the agent files in `C:\Users\Patrick\.claude\agents\` (P29). `reviewer` already has a constant, `REVIEWER_TYPE` in `agent_stop.py` (P29). `executor` has none, so G2 adds one constant beside the new function and nothing else spells the word.

The hook tells the types apart by the `agent_type` field of the hook input. Every tool call an agent makes carries it, and the main session's calls do not (P16). An agent started with the `Agent` tool has the `subagent_type` its dispatch named. An agent a Workflow script starts has the script's `agentType`. A live probe saw a Workflow reviewer's first call carry `agent_type: "reviewer"` (P16). For a Workflow executor the same field at a tool call was never probed (P18), though its stop does carry it: of 1,445 Workflow agent start files on this machine, every one of the 510 marked `executor` has a stop line that says `executor` (P17b). W1 settles the tool-call half on the live hook.

G1 writes the type into the record on every call, under the record's lock (P42). So the gate reads one record and never a transcript.

## How an agent stops counting

This is the part the old gate got wrong, so each way is traced.

**A normal hand-back.** The agent's stop runs `agent_stop.py`, which sets `finished` through the one function that writes it (P3, P9). The agent no longer holds the pass.

**An `Agent` call that returns in the foreground.** The PostToolUse hook also marks the record finished when the call's result says the agent completed (P10). A background launch marks nothing, which is right, because that agent is still running (P11).

**An agent that stops to wait on its own background work.** It is parked, not finished, and its record stays unfinished (P12). It still holds the pass. That is correct: it will resume. Its next stop marks it finished.

**A Workflow agent.** No `Agent` call returns for it, so only its stop marks it. The stop hook does fire for Workflow agents (P17, P17b).

**A TaskStop.** Whether Claude Code runs the stop hook for an agent the main session stops with TaskStop is not known. The hooks' probe notes never tried it (P19). W1 tries it.

**A crash, a killed agent, or a killed session.** No stop runs, so `finished` is never set. This is the case behind the stale records in the short version (P20).

So the `finished` flag does not end on its own in the last two cases. The fourth condition ends them. Thirty minutes after its first call (`MINUTES_STOP`, the progress hook's number), an agent's every call is refused except a git command, its status line and its final report (P15). It can no longer edit a file. From that moment it does not hold the pass, whether or not anything ever marks it finished. So the longest a dead agent can hold a pass is 30 minutes from that agent's own first call, and the hold ends without anyone doing anything. A session resumed the next day meets its own old dead records, and they hold nothing.

There is also a by-hand close, `agent_stop.py --finish` (P13). The gate does not rely on it. As the Python check is written, a main session cannot start it from a shell (P14), and a rule that needs a hand-run command would be the typed line the proposal drops.

One window stays open. A record is made on an agent's first tool call (P31), so an agent that was launched and has not yet made a call holds nothing. The gate lets a pass through in that window. That errs toward building, never toward stranding. It is listed under "Out of scope".

## How it avoids each way the old gate failed

The old gate's code (removed in hooks commit `f34d995bc138bd38288afb68756f964667e0f849`) shows three of its four failures (P33a to P33c). The fourth is the user's own verdict on it (P38). Each has one line of this design against it.

1. **It was a budget, not a rule.** The old gate gave a plan one build and one rebuild per phase (P33a). The new gate keeps no number. `wave_running` returns agents, and the refusal depends only on whether that list is empty. Global constraint 1; G3 tests that ten requests in a row with no agent running all pass.
2. **It kept state across sessions, which typed lines opened and closed.** The old gate kept a file per plan run, ended only by a line the user typed (P33b). The new gate writes nothing. It reads the agent records the progress and stop hooks already keep for their own reasons, and only this session's folder. Nothing is opened, so nothing can be left open. Global constraints 2 and 3; G3 tests that the check leaves the state folder byte-for-byte as it found it, and that another session's running executor holds nothing.
3. **It stranded the real loop.** The old gate refused every pass from a session that had joined no plan run, so a build outside a plan waited for a typed `allow build` (P33c). The new gate looks at the one moment the waste happens: a pass asked for while a code-writing agent is still out. R1 replays 14 days of real pass requests through it to show which ones it holds.
4. **It broke at once on ordinary work.** The user's words are "a gate that breaks the instant you build it isnt a good gate" (P38). The hooks page now lists nine ordinary situations a gate must let through (P30). G3 holds a named test for each of the four cases that broke the old gate and for each row of the hooks page's "Normal work a gate must let through" that a pass request can meet. R1 replays real history. W1 runs the gate live, in both directions, before the work is called done.

## The refusal text

`<n>` is how many agents hold the pass. Each agent gets one line. The times are the hook's own clock from the record.

```
Build pass held: <n> agent(s) this session launched are still running.
executor <agent id>: first call <HH:MM>, last call <HH:MM>
reviewer <agent id>: first call <HH:MM>, last call <HH:MM>
Review first, then build the joined result once. This pass goes through once they have finished: ask for it again after the last one hands back. Nothing else is needed. If one of them is dead, it stops holding the pass <M> minutes after its first call.
```

`<M>` is read from `progress.MINUTES_STOP`, never typed. If question 2 is answered "no time exit", the last sentence is dropped.

When the check cannot run, the pass is handed out with this `systemMessage`:

```
The wait-for-the-wave check could not run, so this pass is handed out: <error type>: <error>
```

## Do the pages agree with each other, and with the gate

I read the posture text and the four Hydra pages against each other (P24).

They agree on the rule itself: review first, no build of a branch, one build of the join, a failed join goes to a fresh executor and one rebuild.

Three gaps:

1. **"Of the same work" against "any".** The posture text and Hydra's review page say never to build while an executor or reviewer "of the same work" still runs (P24). The gate cannot know which work an agent belongs to, and the rule's words say "any executor or reviewer it launched". So the hook is wider than the pages. D1 and G5 add one sentence to each page saying what the hook does.
2. **The red-run exception.** The user chose to drop red runs (question 1). Five files still tell a session to run one: CLAUDE.md rule 14, `docs/agents/agent-rules.md` rule 14, the preamble's failing-first paragraph (`docs/agents/brief-preamble.md`, the paragraph that starts "If your brief asks for a failing-first test"), four places in `docs/agents/derive-once-review.md` (the implementer's report line, the reviewer's "no red line in your brief" line, the "runs a test red only when a brief asks" paragraph, and step 2's exception), and the posture text's sentence "Run a test red only when a brief asks." D1 and G5 remove them. The preamble's rule for a bug that shows up only some of the time ("Prove the fix red-then-green on that forced case") is a different rule, about forcing a rare failure to happen every run, and stays as it is.
3. **A second failed fix.** Hydra's review page says that if the fix of a failed join fails the build too, the main session stops and tells the user (P24). The posture text stops at "build the join once more". Your words ("followed by one rebuild") do not ask for a change there, so this plan leaves the posture text alone and lists the gap under "Out of scope".

One more thing is outside both repos. The memory note `one-build-per-wave.md` says "No hook enforces it". After this lands, that line is wrong. M1 has the main session correct it.

## The tasks

G1 to G5 and D1 touch different files and run at the same time. Each hooks task works in its own worktree under `C:\Users\Patrick\.claude\worktrees\`, cut from hooks `main`, and gets one fresh reviewer. D1 works in a Hydra worktree and gets one fresh reviewer. No agent runs Python, so no agent runs a hooks test; the main session runs them all in J1. Each task is sized for one Opus executor inside 100 tool calls and 20 minutes.

G2, G3 and G4 are written against names this plan fixes: the record field `agent_type`, and the function `stall.wave_running(session_id, now, root=None)`, which returns a list of `(agent_id, record)` pairs in agent id order.

### C0: Write the card for session 71c7d0fb

Who: the main session, before it asks for a go. Files: the new card under Hydra's `docs/sessions/` and that folder's index and checker records, written the usual way.

The plan's two quotes from that session (P21, P22) sit in no card today, so they are `unchecked`. C0 writes the card from the transcript, which exists.

Acceptance criteria:
- The card holds both quotes exactly: "change the hook text now and create handoff to plan the rest." and "Yes, change them". Check: the card checker passes, and a search of the card finds each.
- If the transcript does not hold either quote as the user's typed words, the main session stops and tells the user before any go.

### C1: Write the card for session bb292079

Who: the main session that runs J1. Waits for: session bb292079-f1f4-42ea-8020-9631263cf0f9 to have ended, which it has by the time J1 runs. Files: the new card under Hydra's `docs/sessions/` and that folder's index and checker records, written the usual way.

The plan's answers to its two questions (P49) were given in that session's chat. It has no card yet, so the row is `unchecked`.

Acceptance criteria:
- The card holds the user's words exactly: "why is this run necessary? why is it in the brief?", "is there evidence that this would help?", and the chosen labels "Drop red runs" and "Yes, 30-min exit (Recommended)". Check: the card checker passes, and a search of the card finds each.
- D1's new D entry may cite this card once it exists; until then it names the session id.

### G1: The agent record holds the agent's type

Who: one executor. Files: `gates/progress.py`, `gates/tests/test_progress.py`.

In `progress.check`, inside the function that already runs under the record's lock, write the hook input's `agent_type` into the record as `agent_type` when it is a non-empty text value. Leave the field alone otherwise. Write it on every call, not only the first, so a record the status helper or the stop hook made first still gets it.

Acceptance criteria, each a test in `test_progress.py` that calls `progress.check` and reads the record back:
- A call with `agent_type: "executor"` leaves `agent_type` equal to it. The same for `reviewer` and `scout`.
- A call with no `agent_type`, or one that is not text, writes no `agent_type` field. An earlier value stays.
- A record that already exists with no type gains the type on the agent's next call.
- A status call writes the type too.
- Every existing test in `test_progress.py` still passes unchanged.

### G2: One function says which agents hold a pass

Who: one executor. Files: `gates/stall.py`, `gates/tests/test_stall.py`.

Add `wave_running` as "What the gate reads" describes, built on `running_agents`. Add the constant for the executor type beside it and use `agent_stop.REVIEWER_TYPE` for the other. Move the past-limit comparison that `_past_limit` holds into one small function, and call it from both `_past_limit` and `wave_running`. If question 2 is answered "no time exit", leave `_past_limit` as it is and drop condition 4.

Acceptance criteria, each a test in `test_stall.py` that writes records into a temp root and calls `wave_running`:
- An unfinished `executor` holds. An unfinished `reviewer` holds.
- An unfinished `scout`, `planner`, `claim-checker` and `card-writer` each hold nothing.
- An unfinished record with no `agent_type`, and one whose type is a number, hold nothing.
- A finished executor holds nothing. The record is finished by calling `agent_stop.finish`, never by typing the flag.
- A parked executor (the record `agent_stop.py` leaves for one) holds, and holds nothing after its next stop.
- An executor in another session's folder holds nothing for this session.
- With question 2 as planned: an unfinished executor holds one second before the limit and holds nothing one second after it. The limit is read from `progress.MINUTES_STOP` by name. An executor with no readable `first` time holds nothing.
- `_past_limit`'s existing tests still pass unchanged, which shows the moved comparison still gives the notice.
- A session with no agents folder returns an empty list and raises nothing.

### G3: The pass request asks the function, and refuses with the agents' names

Who: one executor. Files: `gates/percall.py`, new `gates/tests/test_percall_wave_gate.py`.

In `_main_session`, before the `_build_covered` call, ask `stall.wave_running` when the tool is `BUILD_PASS_TOOL`. Refuse with "The refusal text" when it returns agents. Hand the pass out with the `systemMessage` when it raises. Change nothing in `_build_covered` or `build_rules.py`.

Acceptance criteria, each a test that calls `percall.body` with a main session's `hydra_build_pass` input and a temp state root. The agent records are made by calling `progress.check` with real-shaped inputs, and ended by calling `agent_stop.body` or `agent_stop.agent_returned`, so the test goes through the real writers.

The rule:
- With one executor running, the request is denied, and the reason holds that agent's id, the word `executor`, and the sentence that the pass goes through once they have finished.
- With an executor and a reviewer running, both ids are in the reason, and `<n>` is 2.
- After each one's stop, the next request is not denied by this check. This is tested four ways: a stop with a saved hand-back, an `Agent` call that returns `completed`, a parked agent's second stop, and a Workflow-shaped stop (an input with a transcript path under `subagents\workflows\`).
- With only a scout and a planner running, the request is not denied.
- An agent's own `hydra_build_pass` call still gets the "Agents never build" refusal, unchanged.
- A tool call that is not `hydra_build_pass` is never touched by the check, with executors running.

No budget, no state, no typed line:
- Ten requests in a row with no agent running: none is denied by this check.
- Before and after a refused request and a passed one, every file under the temp state root has the same bytes, apart from the refusal log line `common.run` writes.
- With an executor running, a request made after `allow build`, `allow merge` or any other text was "typed" in the session is still denied, and with none running it passes without one. The test feeds the prompt through `prompt.py`'s parts the way the waiver tests do.

Never strands:
- A record left unfinished with no stop at all (the dead-agent case) is denied before the limit and passes after it. With question 2 as "no time exit" this test is replaced by one that shows the by-hand close releases it.
- When `stall.wave_running` raises, the pass is handed out and the `systemMessage` names the error. The test makes it raise by pointing the state root at a file.
- A record file holding bytes that are not JSON does not deny the request.

The four cases that broke the old gate:
- **A precheck rebuild.** A request for the main checkout with target `hydra_precheck`, no agents running, in a session that has already made other pass requests: not denied by this check.
- **A mutation build outside any plan.** A request with preset `mutation`, no agents running, and no plan file anywhere: not denied. The same request with an executor running is denied, and passes after that executor's stop.
- **Main moving.** In a temp git repo, a request is made, `main` gains a commit, and the request is made again, with no agents running: this check denies neither. The check's answer is also the same before and after the move with an executor running.
- **A merge while another session works.** Another session's folder holds a running executor and a running reviewer. This session's request is not denied. And the hook's answer to a `git merge` shell call in this session is the same with and without those records, which shows the gate has no say in a merge.

The rows of "Normal work a gate must let through" (P30) that a pass request can meet:
- A release whose only change is the version bump: a request with no agents running passes. (Same shape as the precheck case; one test names both.)
- The merge that removes the gate itself: with `stall.wave_running` missing (the test removes the attribute), the pass is handed out with the `systemMessage`, and a `git merge` call is not judged by this check at all.
- `main` moving while several sessions work: the main-moving test above, run with another session's agents present.
- The step the gate was built for sitting outside a plan's phase table: the mutation test above.
- Work reviewed in another session, branch or worktree: a request whose `repo` is a worktree another session's reviewer signed, with that reviewer finished and in the other session's folder, passes.
- A check run from a worktree, not the main checkout: a request whose `cwd` and `repo` are a worktree passes with no agents running, and is denied with one running.

The other three rows (a plan committed by the main session, a reviewer's path-only edit, an HTML page) are about review stamps and documents. A pass request carries no commit, author or document, so the gate's input cannot meet them. The plan's reviewer checked that against the code: the hook reads a pass request for `repo`, `preset` and `target` and nothing else (P43), and the other situations are git commits and documents, which are not pass requests.

The existing rule stays:
- With no agents running and a folder `covered()` says is covered, the request still gets the covered refusal, word for word as today. `test_percall_build_gate.py` passes unchanged.
- With an executor running and a covered folder, the request gets the wave refusal.

### G4: The replay

Who: one executor. Files: new `gates/tests/test_wave_replay.py`.

A shell cannot start Python except as the hooks' own test command (P26), so the replay is a hooks test file. It does nothing unless the main session asks: it reads a request file, `gates/state/replay/wave_request.json`, holding the transcript folder and the first and last day. With no such file the test skips, so a whole-suite run never reads the user's transcripts. It uses P17b's start files only where they exist; an `Agent`-tool agent's type comes from its own start file the same way.

For each main-session transcript in the range, it lists every `hydra_build_pass` call with its time. For each agent of that session it reads the agent's transcript under `subagents\` or `subagents\workflows\<run>\` for its first and last record times, and its `agent-<id>.meta.json` for its type. For each pass request it writes those agents' records into a temp root, as they stood at that moment, and calls the production `stall.wave_running`. It never works the answer out itself.

It writes a report to `gates/state/replay/wave_report.txt` (gitignored) and prints the totals. The report holds, per session: each pass request, whether the rule holds it, and which agents hold it.

Acceptance criteria:
- For every held request, the test calls `wave_running` again at the time that session's last holding agent ended, or at that agent's limit if it never ended, and requires an empty list. A request that would never be released fails the test and is named. This is the "allowed once that session's agents finish" promise, checked on every held request, not on a sample.
- The report gives the counts the proposal claimed, each with how it was counted: all pass requests in the range (the proposal said 550 builds), requests held by the rule (the proposal said 149), and requests that repeat an earlier request for the same folder, preset and target in the same session (the proposal said 382 rebuilds). It also gives the largest number of requests one session made with no agent ever running (the proposal said 26). The test asserts none of these numbers; they are a recount, not a pin (P23).
- The report lists separately every request held only by an agent that never stopped, so the time exit's effect on real history is visible.
- An agent with no start file or an unreadable transcript is counted and listed as "type unknown" and holds nothing, as in the live rule.
- With no request file the test skips with a message that says how to ask.

### G5: The hooks page and the posture text say what the hook does

Who: one executor. Files: `gates/README.md`, `model-postures.md` (both in the hooks repo).

Acceptance criteria:
- `gates/README.md` gains one paragraph after the build gate's, saying what the wave check reads, which function owns it, that it refuses only on proof and that it writes nothing. It points at `stall.wave_running` and does not restate the conditions.
- The `percall.py` paragraph's list of main-session checks names the new check in its place.
- `model-postures.md` gains one sentence saying the hook refuses a pass while any executor or reviewer the session launched is still running, whatever work it belongs to, and that the pass goes through when they finish.
- `model-postures.md` loses the sentence "Run a test red only when a brief asks." (question 1: the user chose "Drop red runs").
- `model-postures.md` is changed only by that sentence's removal and the one new sentence. The second-failed-fix gap stays as it is.
- The reviewer checks every label and number on both pages against the code.

### D1: Hydra's pages say what the hook does

Who: one executor. Files: `docs/agents/derive-once-review.md`, `docs/agents/agent-rules.md`, `CLAUDE.md`, `docs/agents/brief-preamble.md`, `docs/audit/2026-10-03-fix-decisions.md` (Hydra).

Acceptance criteria:
- `derive-once-review.md` and `agent-rules.md` each gain one sentence, beside their "never build while one of them still runs" text, saying the build-pass hook refuses a pass while any executor or reviewer the session launched is still running, and naming `stall.py` in the hooks' gates folder as the owner. Neither page restates the conditions.
- Red runs are gone from every Hydra page (question 1: the user chose "Drop red runs"). Step 2 of "For the orchestrator" loses its red-run exception, so it says only: do not build the branch yet, and run the precheck. The implementer's report line loses its red-line sentence. The reviewer's line "For each new test with no red line in your brief" becomes "For each new test". The paragraph "The main session runs a test red only when a brief asks for it. If your brief quotes a red line, use that line." loses those two sentences, keeping "read the test and say what would make it fail". Rule 14 in `CLAUDE.md` and in `agent-rules.md` loses "The main session runs a test red only when a brief asks", and keeps that the reviewer reads each new test and says what would make it fail. The preamble's failing-first paragraph says an executor writes the test and hands it back, and the reviewer says what would make it fail. Nothing is said about a red run.
- The preamble's paragraph on a bug that shows up only some of the time is left as it is.
- `docs/audit/2026-10-03-fix-decisions.md` gains the next free D entry. It records that on 2026-11-29 (session bb292079-f1f4-42ea-8020-9631263cf0f9) the user chose "Drop red runs", that this replaces D314's item 3 ("Failing-first tests"), and that a reviewer now reads every new test and says what would make it fail. It quotes the scout's counts with their source: 5 real red runs since D314, none caught a weak test, and about 10 weak tests caught by reviewers, audits and the mutation tool.
- A grep of the five files for "red run", "test red" and "red line" finds only the intermittent-bug paragraph and D314's own text.
- `hydra_pointers.exe` from the main checkout, run by the main session in J1, reports no broken pointer on the two pages.

### J1: Join, test and merge

Who: the main session. Waits for: every reviewer of G1 to G5 and D1.

Merge the five signed hooks branches into one join branch in its own hooks worktree. Run the tests the hooks page's rule names (P26): the test files for the scripts the merge changed. Those are `test_progress.py`, `test_stall.py`, `test_percall_wave_gate.py` and `test_wave_replay.py`, plus the tests of scripts that import the changed ones: `test_percall_build_gate.py`, `test_percall_handback.py`, `test_percall_key.py`, `test_percall_python.py`, `test_percall_review.py`, `test_percall_rewrite.py` and `test_wake.py`. The merge touches no shared file (`common.py`, `lib\`, `settings.fragment.json`, `tests\lib\`), so the whole suite is not run. No Hydra build is needed: the Hydra change is two pages.

Acceptance criteria:
- Every named test file passes on the join, with its pass count in the report.
- A failing test goes, with every failure at once, to one fresh executor on the join, and a fresh reviewer reads only that fix. Then the tests run once more.
- R1 has passed before the join is merged into hooks `main`.
- The hooks merge is fast-forward only. `settings.fragment.json` did not change, so `sync_settings.py` is not run.

### R1: Run the replay on 2026-11-15 to 2026-11-29

Who: the main session, on the join, before the merge.

Write the request file with the Hydra project's transcript folder and the two days, then run `test_wave_replay.py` with the hooks' own test command against the join's worktree.

Acceptance criteria:
- The test passes: every held request is released at its agents' end.
- The main session reports to the user the recounted figures beside the proposal's 550, 149, 382 and 26, and says where they differ and why (P23). A difference is reported, never smoothed over.
- The main session reports how many requests were held only by an agent that never stopped, and for how long (P20).
- If the replay holds a request made with no executor or reviewer of that session running, that is a bug in the rule: stop, do not merge, and tell the user.

### W1: Run the gate on its own case, live

Who: the main session, after J1's merge. This needs the user's yes, because it launches two executors and may run one build.

1. Launch one executor from a Workflow script with a brief that makes it wait in the foreground for about two minutes and change nothing. Read its record: it must hold `agent_type` `executor`. This settles P18.
2. While it runs, ask `hydra_build_pass` for the Hydra main checkout. The request must be refused with the wave refusal naming that agent.
3. When it has handed back, ask again. The request must not be refused by the wave check. If the folder is already covered, the covered refusal comes back, and that is a pass for this step. If a pass is handed out, the main checkout's build was needed, and the main session runs it.
4. Launch a second executor the same way with the `Agent` tool, stop it with TaskStop after its first call, and read its record. Report whether `finished` is set. This settles P19. Either way, ask for the pass once more at the limit and confirm it goes through.

Acceptance criteria:
- Steps 2 and 3 behave as written. If either does not, the gate is rolled back the way the hooks page's "Rolling back" says, and the user is told.
- The result of step 4 is written into the hooks' `tests\probe_results.md` by a one-line doc change that goes through its own review.
- Cap: one attempt at each step. A step that fails is reported, not retried.

### M1: Correct the memory note

Who: the main session, after W1. File: the memory note `one-build-per-wave.md`.

Acceptance criteria:
- The note's line "No hook enforces it" is replaced by one that names the wave check, and the index line in `MEMORY.md` matches.

## Global constraints

1. The gate keeps no count of builds, requests or agents across calls. Check: G3, "Ten requests in a row".
2. The gate writes no state. Check: G3, the byte-for-byte test.
3. No typed line opens or closes anything. Check: G3, the typed-text test.
4. The gate refuses only on proof; anything it cannot read hands the pass out. Check: G3, "Never strands".
5. `build_rules.py` and `_build_covered` are not edited. Check: J1's diff holds neither, and `test_percall_build_gate.py` passes unchanged.
6. No agent runs Python or a hooks test. Check: each brief names no test to run; J1 runs them.
7. The plan leaves the repo in the merge that finishes W1, with any line that names it reworded as the project's rule asks.

## Questions for the user

Both are answered, in session bb292079-f1f4-42ea-8020-9631263cf0f9 on 2026-11-29. These are the user's choices in chat; neither is a filed ruling.

- Question 1: the user asked "why is this run necessary? why is it in the brief?", then "is there evidence that this would help?", and after the evidence chose "Drop red runs". So red runs are removed (D1, G5), and no build before review is left.
- Question 2: the user chose "Yes, 30-min exit (Recommended)". So the planned time exit stands, and the "no time exit" branches in G2 and "The refusal text" are not taken.

The questions as asked:

1. **Should a red-run build wait for the session's other executors and reviewers?** Hydra's review page says: "Do not build the branch yet. ... The one exception is a red run: if a brief asked for one, build and run it now, and pass the red line to the reviewer." (`docs/agents/derive-once-review.md:209`, P25). Your rule refuses a pass while "any executor or reviewer it launched is still running". The pass request carries only a folder, a preset and a target, so the hook cannot tell a red run from any other build. Two examples. A session has three executors out and the first returns with a brief that asked for a red run: today the main session builds that branch at once; under the rule it waits until all three have handed back. A session has only that one executor out: the red run goes through as soon as it returns, under either choice. The planned answer is that the red run waits. The other choice is to let red runs through, which needs a new field or a typed line in the pass request for the hook to read, and your rule says no typed line.
2. **Should an agent more than 30 minutes past its first call stop holding the pass?** Your rule says the check "reads only live facts". An agent that crashed or was killed leaves a record that says "not finished" for good, and the hook has no live fact that tells it from a running agent. On this machine, 6 of the 8 unfinished records from earlier days have no stop on record (P20). The real limit is in `progress.py`: from `MINUTES_STOP` (30) minutes after its first call, an agent's calls are refused except a git command, its status line and its final report (P15). `stall.py` already says an agent is "past its time limit" when its first call is more than that many seconds ago (`_past_limit`). The plan uses that same limit as the exit. It does not use the 150-call limit. Example, dead agent: an executor makes its first call at 10:00 and dies at 10:12; your build requests are refused until 10:30 and go through after. Example, live agent: an executor whose first call was at 10:00 is still committing at 10:31; a build request at 10:31 goes through while it is alive, and the build may miss its next commit. The other choice is no time exit: then a dead agent holds every build in that session until someone closes its record by hand, and a hook change is needed to let the session run that command.

## Out of scope, for the user to approve

- **Solo fix-build-test loops.** A session with no agents out is never held. The proposal says so itself: "one session built 26 times with no agents out. That would need its own fix."
- **Per-branch builds made with no agent running.** The hook-text change (part 1) covers these; the gate cannot see them.
- **An agent that was launched and has not made its first tool call.** It has no record yet, so it holds nothing for those few seconds. This is real: a record is made on an agent's first call (P31), and no hook is registered on SubagentStart (P40). It errs toward building, and it closes by itself at the agent's first call.
- **An executor dispatched under another type**, such as `general-purpose`. The hook reads the type it is given. The posture text already says every dispatch names its type (P41).
- **Agents of another session.** They never hold this session's pass.
- **Letting a main session run `agent_stop.py --finish`.** The Python check refuses it today (P14). The gate does not need it if question 2 is answered as planned.
- **The posture text after a second failed fix.** It stops at "build the join once more"; Hydra's review page says to stop and tell you (P24). Your words do not ask to change it, so it is left as it is.

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A pass is refused while an executor or reviewer the session launched is running | "What the gate reads" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G2, G3 | G2 "An unfinished executor holds"; G3 "With one executor running, the request is denied" |
| The refusal names the agents still running | "The refusal text" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | G3 tests the reason holds each id and type |
| The refusal says the pass goes through once they finish | "The refusal text" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | G3 tests the sentence is in the reason |
| Scouts, planners, claim-checkers and card writers do not count | "Which agent types count" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G2, G3 | G2's four-type test; G3 "only a scout and a planner running" |
| The type is read from the record, for Workflow agents too | "Which agent types count" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G1, W1 | G1's tests; W1 step 1 reads a live Workflow executor's record |
| The last agent finishes and the pass goes through | "How an agent stops counting" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3, G4, W1 | G3's four release tests; G4's release check on every held request; W1 step 3 |
| A parked agent still holds, then releases | "How an agent stops counting" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G2, G3 | G2 parked test; G3 "a parked agent's second stop" |
| A dead agent never strands a pass, and an agent past its limit stops holding | "How an agent stops counting" | question 2 | G2, G3, W1 | G2 limit test; G3 "Never strands"; W1 step 4 |
| The limit is the progress hook's own number, written once | "Existing owners" | question 2 | G2 | G2 reads `progress.MINUTES_STOP` by name; `_past_limit` tests pass unchanged |
| Red runs are removed from Hydra's pages and the posture text, and D314's item 3 is recorded as replaced | "The short version", item 3; "Do the pages agree", gap 2 | "Drop red runs" (question 1, session bb292079-f1f4-42ea-8020-9631263cf0f9) | D1, G5 | D1's grep of its five files; G5's posture sentence gone; the new D entry |
| The gate refuses only on proof | "What the gate reads" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | G3 raise test, bad-JSON test, missing-function test |
| No counts | Global constraint 1 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | "Ten requests in a row" |
| No state, no plan table | Global constraint 2 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | byte-for-byte test |
| No typed line | Global constraint 3 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | typed-text test |
| Another session's agents hold nothing | "What the gate reads" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G2, G3 | G2 other-folder test; G3 "A merge while another session works" |
| The gate has no say in a merge | "How it avoids each way" 2 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | G3 `git merge` answer test |
| The "already covered" rule stays, unedited | Global constraint 5 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3, J1 | `test_percall_build_gate.py` unchanged and passing; J1's diff |
| Different presets stay separate builds | "What the user asked for" | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | the mutation test passes with no agents; `build_rules.py` not in the diff |
| Each of the four cases that broke the old gate passes | "The tasks", G3 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | the four named tests |
| Each reachable row of "Normal work a gate must let through" passes | G3 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G3 | the six row tests; the reviewer checks the three rows called unreachable |
| The 14 days are replayed, every held build is released, and the replay reads transcripts only when asked | G4, R1 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G4, R1 | G4's release assertion and its skip test; R1's run |
| The proposal's figures are recounted and reported | R1 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G4, R1 | R1's report beside 550, 149, 382, 26 |
| The gate is run on its own case before done | W1 | "change the hook text now and create handoff to plan the rest." (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | W1 | W1 steps 2 and 3 |
| Hydra's pages and the hooks' README and posture text say what the hook does | "Do the pages agree" | chose "Yes, change them" to "Change Hydra's pages to match the new hook text now?" (session 71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4) | G5, D1 | each task's criteria; reviewer checks labels against code |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: One function returns this session's agents that have not finished, by the `finished` field. | code | `C:\Users\Patrick\.claude\gates\stall.py:76-79` `def running_agents(session_id, root=None):` | checked 2026-11-29 |
| P2: The wake hook asks that same function whether any agent is still running. | code | `C:\Users\Patrick\.claude\gates\wake.py:45` `return bool(stall.running_agents(data["session_id"], root))` | checked 2026-11-29 |
| P3: One function writes the finished value of the flag. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:444-448` `rec["finished"] = True` | checked 2026-11-29 |
| P4: A new agent record is made with `finished` false and no type field. | code | `C:\Users\Patrick\.claude\gates\progress.py:101-103` `"warned_minutes": False, "finished": False, "status_calls": [],` | checked 2026-11-29 |
| P5: A main session's pass request is judged in `_main_session`, at the call to `_build_covered`. | code | `C:\Users\Patrick\.claude\gates\percall.py:466` `refusal, note = _build_covered(data)` and `C:\Users\Patrick\.claude\gates\percall.py:439` `if data.get("tool_name") != BUILD_PASS_TOOL or not isinstance(tool_input, dict):` | checked 2026-11-29 |
| P6: `covered()` owns the "already covered" answer. | code | `C:\Users\Patrick\.claude\gates\build_rules.py:135` `def covered(repo_dir, preset, targets):` | checked 2026-11-29 |
| P7: A build record of another preset never covers a request, so presets are separate builds. | code | `C:\Users\Patrick\.claude\gates\build_rules.py:66` `if rec["preset"] != preset or not set(targets) <= set(t):` | checked 2026-11-29 |
| P8: When the covered check cannot run, the pass is handed out with a note. | code | `C:\Users\Patrick\.claude\gates\percall.py:449` `The build gate could not run, so this pass is handed out` | checked 2026-11-29 |
| P9: An agent's stop marks its record finished unless it is parked. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:619` `finish(rec)` | checked 2026-11-29 |
| P10: An `Agent` call that returns completed marks the record finished. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:518` `lambda rec: finish(rec or {})` | checked 2026-11-29 |
| P11: A background launch marks nothing. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:482-483` `if status == AGENT_LAUNCHED:` | checked 2026-11-29 |
| P12: A parked agent's record stays unfinished. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:615` `rec["finished"] = False` | checked 2026-11-29 |
| P13: A record can be closed by hand with `agent_stop.py --finish`. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:531` `FINISH_USAGE = "python -I agent_stop.py %s <session id> <agent id>" % FINISH_FLAG` | checked 2026-11-29 |
| P14: The Python check lets a main session start only the hooks' test command or a file git lists in Hydra and its side repos, and the by-hand close is neither. | code | `C:\Users\Patrick\.claude\gates\percall.py:276` `if not (_is_hook_test(words) or _starts_listed(words, cwd)):` and `C:\Users\Patrick\.claude\gates\percall.py:100` `Hydra and its two side repos` | checked 2026-11-29 |
| P15: Thirty minutes after its first call an agent's calls are refused except a report, a git command and a status line, and `stall.py` already compares a first call with that same limit. | code | `C:\Users\Patrick\.claude\gates\progress.py:15` `MINUTES_WARN, MINUTES_STOP = 20, 30` and `C:\Users\Patrick\.claude\gates\progress.py:161` `if record["calls"] >= CALL_STOP or minutes >= MINUTES_STOP:` and `C:\Users\Patrick\.claude\gates\progress.py:151` `exempt = data.get("tool_name") in REPORT_TOOLS or command.startswith("git ")` and `C:\Users\Patrick\.claude\gates\stall.py:24` `LIMIT_SECONDS = progress.MINUTES_STOP * 60` and `C:\Users\Patrick\.claude\gates\stall.py:136` `now - first <= LIMIT_SECONDS` | checked 2026-11-29 |
| P16: An agent's tool calls carry `agent_type` and the main session's do not, and a Workflow reviewer's first call was seen to carry it. | code | `C:\Users\Patrick\.claude\gates\README.md:240` `the main session's carry neither` and `C:\Users\Patrick\.claude\gates\README.md:240` `a Workflow reviewer's first tool call carried both` | checked 2026-11-29 |
| P17: The stop hook fires for an agent a Workflow script launches. | code | `C:\Users\Patrick\.claude\gates\README.md:236` `for an agent a Workflow script launches` | checked 2026-11-29 |
| P17b: Of 1,445 Workflow agent start files in the Hydra project's transcript folder, every one has a line in the stop log, and all 510 marked executor have a stop line whose `agent_type` is executor. | unchecked | `C:\Users\Patrick\.claude\gates\state\agent_stop.jsonl` is the stop log; a reviewer joined it to the `agent-<id>.meta.json` files under the transcript folder's `subagents\workflows\` folders on 2026-11-29 and got 1,445 files, 510 executors, 510 matching executor stop lines and 0 files with no stop line (the plan's first count said 7 with none). No Kind word fits a machine's log files, and nothing re-runs the join except G4 | G4 |
| P18: A Workflow executor's tool calls carry `agent_type: "executor"`. | unchecked | `C:\Users\Patrick\.claude\gates\tests\probe_results.md` holds the probe for a Workflow reviewer only | W1 |
| P19: Claude Code runs the stop hook for an agent stopped with TaskStop. | unchecked | `C:\Users\Patrick\.claude\gates\tests\probe_results.md` was searched for TaskStop and holds no mention of it | W1 |
| P20: At 10:20 on 2026-11-29, 11 of 1,243 agent record files were unfinished; 8 of the 11 were last written on earlier days, and of those 8, 6 have no line in the stop log and 2 are parked. | unchecked | `C:\Users\Patrick\.claude\gates\state\agent_stop.jsonl` and the `.json` record files under the gates state folder's agents folder, counted by a reviewer once (grep for `"finished": false`, then each id against the log). The count moves every day, and no Kind word fits a machine's state files; R1's replay lists the unfinished agents again | R1 |
| P21: The user answered the proposal with "change the hook text now and create handoff to plan the rest." | unchecked | `docs/sessions/index.md` has no card for session 71c7d0fb. A reviewer found the words in the typed user message of that session's transcript (`C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4.jsonl`) on 2026-11-29, and the proposal there matches this plan's copy word for word. A transcript is not a card, so the row waits for the card | C0 |
| P22: The user clicked "Yes, change them" to the question "Change Hydra's pages to match the new hook text now?" | unchecked | `docs/sessions/index.md` has no card for session 71c7d0fb. A reviewer found the label and the question's text in that session's transcript (`C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\71c7d0fb-b7c5-4a80-8075-bfdc2a3debd4.jsonl`) on 2026-11-29; it is a clicked label, not typed words | C0 |
| P23: The proposal's figures: 550 builds in the 14 days, 149 started while an executor or reviewer ran, 382 rebuilds, and one session with 26 builds and no agents. | unchecked | `docs/sessions/index.md` has no card for the session that counted them; nobody has recounted them | R1 |
| P24: The posture text and Hydra's pages say review first, no build of a branch, one build of the join, and never build while an executor or reviewer of the same work runs; only the review page says to stop after a second failed fix. | code | `C:\Users\Patrick\.claude\model-postures.md:11` `Never build while an executor or reviewer of the same work is still running.` and `docs/agents/derive-once-review.md:222` `never build while one of them still runs` and `docs/agents/derive-once-review.md:222` `If that fix fails the build too, stop and tell the user.` and `docs/agents/agent-rules.md:20` `The main session builds after review, once, when everything is ready.` and `CLAUDE.md:80` `It builds once, after review` and `docs/agents/brief-preamble.md:61` `The main session builds after review, once every branch of the work is signed.` | checked 2026-11-29 |
| P25: Hydra's review page lets a branch be built before review for a red run a brief asked for. | code | `docs/agents/derive-once-review.md:209` `The one exception is a red run` | checked 2026-11-29 |
| P26: A shell may start Python only as the hooks' test command with a test file name, and a hooks merge runs the test files for the scripts it changed. | code | `C:\Users\Patrick\.claude\gates\percall.py:110` `HOOK_TEST_FILE = r"test_\w+\.py"` and `C:\Users\Patrick\.claude\gates\README.md:210` `A merge runs the test files for the scripts it changed.` | checked 2026-11-29 |
| P27: A new per-call rule becomes a module `percall.py` calls. | code | `C:\Users\Patrick\.claude\gates\README.md:144` `A new per-call rule becomes a module` | checked 2026-11-29 |
| P28: Agent records are kept one folder per session. | code | `C:\Users\Patrick\.claude\gates\common.py:125-126` `return os.path.join(agents_root(root), check_id(session_id))` | checked 2026-11-29 |
| P29: The agent types are the files in the hooks repo's agents folder, and only reviewer has a constant. | code | `C:\Users\Patrick\.claude\gates\agent_stop.py:33` `REVIEWER_TYPE = "reviewer"` and `C:\Users\Patrick\.claude\agents\executor.md` and `C:\Users\Patrick\.claude\agents\reviewer.md` | checked 2026-11-29 |
| P30: The hooks page lists nine situations a gate must let through, and it is the one home of that list. | code | `C:\Users\Patrick\.claude\gates\README.md:170-182` `This page is the one home of the list.` | checked 2026-11-29 |
| P31: An agent's record is made on its first tool call. | code | `C:\Users\Patrick\.claude\gates\progress.py:100` `if record is None:` | checked 2026-11-29 |
| P32: A pass request never waits; it hands back a pass or a reason. | code | `docs/development.md:125-126` `The call never waits` | checked 2026-11-29 |
| P33a: The old plan-run gate gave each plan phase one build and one rebuild, and refused a third. | code | `f34d995bc138bd38288afb68756f964667e0f849^:gates/plan_run_judge.py` `has used its build and its one rebuild for phase` | checked 2026-11-29 (read with `git show` in the hooks repo; the file is gone from `main`) |
| P33b: The old gate kept one state file per plan run, and a run ended only by a line the user typed. | code | `f34d995bc138bd38288afb68756f964667e0f849^:gates/plan_run.py` `A run ends only by a line the user typed` | checked 2026-11-29 (same read) |
| P33c: The old gate refused every pass from a session that had joined no plan run, unless the user typed `allow build`. | code | `f34d995bc138bd38288afb68756f964667e0f849^:gates/plan_run_judge.py` `this session has joined no plan run` | checked 2026-11-29 (same read) |
| P34: The user said one build comes when everything is ready. | ruling | `docs/sessions/2026-11-21-c9413f4f.md:26` `i thought we were supposed to one build when everything is ready` | checked 2026-11-29 |
| P35: The user said memory does not enforce rules, which is why this is a hook. | ruling | `docs/sessions/2026-11-24-7d77876e.md:16` `memory is not a reliable way to enforce rules` | checked 2026-11-29 |
| P36: The user said a move of main calls for no new test of the combination. | ruling | `docs/sessions/2026-11-23-c8e04ae2.md:29` `you dont need to test the new combination every time main moves.` | checked 2026-11-29 |
| P37: The user said different kinds of builds must be told apart while unneeded builds are limited. | ruling | `docs/sessions/2026-11-25-1ee040a7.md:20` `the whole point of this work was for different kinds of builds to be recognized as different while still limiting unnecessary builds.` | checked 2026-11-29 |
| P38: The user said a gate that breaks at once is not a good gate. | ruling | `docs/sessions/2026-11-25-1ee040a7.md:22` `a gate that breaks the instant you build it isnt a good gate` | checked 2026-11-29 |
| P40: No hook is registered on SubagentStart, so nothing records an agent before its first tool call. | code | `C:\Users\Patrick\.claude\gates\README.md:240` `no hook is registered on it` | checked 2026-11-29 |
| P41: The posture text says every dispatch names its agent type as `subagent_type`. | code | `C:\Users\Patrick\.claude\model-postures.md:5` `Every dispatch names its agent type as` | checked 2026-11-29 |
| P42: `progress.check` changes a record inside one function that runs under the record's lock. | code | `C:\Users\Patrick\.claude\gates\progress.py:98` `Runs under the record's lock (common.update_agent)` | checked 2026-11-29 |
| P43: A pass request's input is read for three fields only: `repo`, `preset` and `target`. | code | `C:\Users\Patrick\.claude\gates\percall.py:441` `repo, preset, target = tool_input.get("repo"), tool_input.get("preset"), tool_input.get("target")` | checked 2026-11-29 |
| P39: The user said routine steps must not need manual approval. | ruling | `docs/sessions/2026-11-25-1ee040a7.md:27` `if I have to manually approve everything then all this work was pointless` | checked 2026-11-29 |
| P44: The posture text tells the main session to run a test red only when a brief asks. | code | `C:\Users\Patrick\.claude\model-postures.md:11` `Run a test red only when a brief asks.` | checked 2026-11-29 |
| P45: Rule 14 in CLAUDE.md and in agent-rules.md both carry the red-run sentence. | code | `CLAUDE.md:80` `The main session runs a test red only when a brief asks` and `docs/agents/agent-rules.md:20` `The main session runs a test red only when a brief asks for it.` | checked 2026-11-29 |
| P46: The preamble's failing-first paragraph and three more places in the review page name a red run or red line. | code | `docs/agents/brief-preamble.md:55` `If your brief asks for a failing-first test` and `docs/agents/derive-once-review.md:22` `When a brief asked for a red run` and `docs/agents/derive-once-review.md:53` `For each new test with no red line in your brief` and `docs/agents/derive-once-review.md:125` `If your brief quotes a red line, use that line.` | checked 2026-11-29 |
| P47: D314's item 3 is the decision red runs came from. | code | `docs/audit/2026-10-03-fix-decisions.md` `The main session runs a test red only when a brief asks for it.` | checked 2026-11-29 |
| P48: Since D314, 5 real main-session red runs all failed as expected and none caught a weak test, while about 10 weak tests were caught by reviewers, audits and the mutation tool. | unchecked | A scout's phrase search of `docs/sessions/index.md` and the session cards and transcripts on 2026-11-29; the main session opened three of the five transcripts and found the results, for example `docs/sessions/2026-11-25-5fb1d25b.md` `The new switch test could not fail on any planted bug`. A phrase search gives lower counts, and no Kind word fits a search of transcripts | D1 |
| P49: The user chose to drop red runs and to keep the 30-minute exit. | unchecked | Typed and chosen in this session's chat on 2026-11-29; session bb292079-f1f4-42ea-8020-9631263cf0f9 has no card yet, `docs/sessions/index.md` | C1 |
