# Rulings: agents and workflow

How agents are run: status lines, parallel work, budgets, approvals, and how far an agent's word is trusted. The line format is in README.md beside this file. Newest first.

Under Confirmed are the user's exact words, filed with the user's approval or through the backfill route; under Unconfirmed are older lines written by sessions, which guide sessions as working rules but are never cited as the user's ruling.

## Confirmed
- **2026-11-22** "the plan is a guideline, not the source of truth. if the plan has redundant or unnecessary steps, it is okay to deviate from it" (session 7ff4eef0)
- **2026-11-22** "why does it matter? the plan is not the source of truth. the code and the chart is" (session 7ff4eef0)
- **2026-11-24** chose "One at a time" to "Your 2026-11-07 "one build per session": one build in total, or one at a time?" (session 2eba124d)
- **2026-11-21** "a handoff isnt proof of anything. it should never be cited anywhere by anything. it only exists as a summary the next session can pick up." (session 9f61bc5c)
- **2026-11-21** chose "Yes, 120 s" to "Build pass limit: a pass from hydra_build_pass runs out if no build claims it within 120 seconds ($BuildPassUnclaimedSeconds in tools/build_slot.ps1). Only an unconfirmed session line records 120 s as your rule. The test now reads the limit from the lock file either way. Is 120 seconds your rule?" (session 069082c4)
- **2026-11-07** "i want a limit of three builds at once, strictly enforced. agents are never allowed to start their own builds, only the main session, with a limit of one build per session." (session e3e9069c)
- **2026-11-07** "any tests that require a build are done by the main session, not agents." (session e3e9069c)
- **2026-10-31** "so this whole time we've been accepting another agent's framing without verifying any of this is actually necessary." (session b15bb484)
- **2026-10-30** "alright how many traces have you fucked up now?" (session 12fcfbd2)
- **2026-10-14** "use haiku for these simple transcript readers" (session 205c56ae)
- **2026-10-14** "the whole point of this system is to not need 3 GB of transcripts" (session 205c56ae)
- **2026-10-14** "the important part is more organizing for claude so it can easily reference past sessions and see what topics were covered, what roadblocks were encoutnered, and what the user ruled." (session 205c56ae)
- **2026-10-14** "continue, and raise the cap to 60." (session 205c56ae)
- **2026-10-05** "and why are you waiting for j4? start it now" (session 9ce5e1bb)
- **2026-10-04** "run all the library runs in parallel instead of one after the other" (session a9a461da)
- **2026-10-04** "agents should fail loudly. freezing is unacceptable" (session a9a461da)
- **2026-10-04** "if anything changes a display in the app or a record, run it by me. if it only changes code you can use your recommendation without input." (session 1f13cd5d)
- **2026-10-03** "why do i have to constantly babysit you? why is it so hard for you to understand parallel work is okay?" (session ade9655b)
- **2026-10-03** "you dont need to stay limited to 10. run as many as you can." (session b5aa7c31)
- **2026-09-26** "run the decisions that require judgement by me first" (session 4908325e)
- **2026-09-26** "the plan should allow for everything to be run in parallel as a workflow with the main session merging the changes" (session 4908325e)
- **2026-09-24** "you can't just go straight into writing code without confirming first. you need to tell me exactly how that is being counted right now." (session 8070412a)
- **2026-09-05** "i don't care if an agent is read only, no status updates is unacceptable" (session e81b56eb)
- **2026-09-05** "the status updates should be brief but relayed in plain english" (session e81b56eb)
- **2026-09-05** "the current session should only reference itself unless explicitly told otherwise" (session e81b56eb)
- **2026-09-03** "implement all three changes and make workflows the default" (session ed2ef2f0)
- **2026-09-03** "diagnose your scope failure and learn from it for future sessions" (session 38e11f97)
- **2026-12-13** chose "Always" to "When task B builds on task A's code, may B's executor start once A's executor has committed, before A's review signs? The session-start text (model-postures.md:7) allows it only when the plan lists A in B's earlyStart. The memory note lean-agent-fanout.md says always. Your filed words: "and why are you waiting for j4? start it now" (session 9ce5e1bb; agents-and-workflow.md:21)." (session 0c531333-c9c0-432a-bc4c-c52578e64dde)


## Unconfirmed

- **2026-11-07** "Yes, merge", to: five recommendations. Merge now; agents do not use the `hydra` MCP server; a reviewer's fix that fails a test goes the way of one that fails the build; a fix-review fix that fails too stops for the user; and four tool numbers stand. D314 lists them. (session e3e9069c; note: none; backs: CLAUDE.md rules 5 and 14)
- **2026-11-07** "Yes, all recommended", to: the seven questions on who fixes a failed build, a reviewer's failed C++ fix, red test runs, low priority, terminal builds, the pass limit (an unclaimed pass runs out after 2 minutes, 120 seconds) and which programs an agent may run. D314 lists the answers. (session e3e9069c; note: none; backs: CLAUDE.md rules 5 and 14)
- **2026-10-31** "this whole time we've been accepting another agent's framing without verifying any of this is actually necessary." Also, as the note records it: The user asked (2026-10-31) why earlier attempts never checked the code. (session: not stated; note: trace-pass-inputs-before-live-runs; backs: CLAUDE.md rule 9)
- **2026-10-30** "how many traces have you fucked up now?" As the note records it: Each failure only surfaced when the user asked for status. (session 2026-10-31-12fcfbd2, the note's only one; note: check-long-captures-early; backs: no page yet)
- **2026-10-15** As the note records it: Sonnet card writers ran ~150K tokens each (round 1 of [[session-cards-backfill-2026-10]]), 2-3x the plan's estimate; the user switched the rest to Haiku. And: The user wants Haiku, not Sonnet, for simple bulk transcript/text readers such as session-card writers. (session: not stated; note: haiku-for-simple-readers; backs: CLAUDE.md rule 2)
- **2026-10-15** "the whole point of this system is to not need 3 GB of transcripts" As the note records it: User said yes: a cross-part dedupe scout found 3 dups; Task 9: prune-list.txt rebuilt after numbering (584 paths, 3,205 MB, 10 held back); the user runs the delete. Follow-on (user approved the start-of-session hook). Cap is 60 lines (user, 4f18f31). And: Claude forgets past sessions; the user wants topics, roadblocks and rulings findable. (session 2026-10-15-c1c32c35, named in the note; note: session-cards-backfill-2026-10; backs: CLAUDE.md "Past sessions")
- **2026-10-11** As the note records it: the user asked that Claude clean up after itself instead of leaving ~76 GB (free-space delta) behind. (session 2026-10-11-5a8caf72, the note's only one; note: cleanup-sweep-hook-2026-10; backs: no page yet)
- **2026-10-08** "you do not have the freedom to waste unlimited time." (session 2026-10-08-e40fb55d, by date; note: every-step-has-a-stop-condition; backs: docs/agents/brief-preamble.md "Every step has a stop condition")
- **2026-10-04** "what the fuck do you mean an hour and a half? what is it doing?" (session: not stated; note: parallel-by-default; backs: CLAUDE.md rule 6)
- **2026-10-04** "use recommended answers to everything" As the note records it: user said "use recommended answers to everything" -> D53 (4 questions) + D54 (recorded list), b1d596e. New user rule 7 this session: status every 10 calls/5 min, soft cap 100 calls (hand off), hard cap 150. (session 4f777343, named in the note; note: archive/phase6-plan-2026-10-04; backs: CLAUDE.md rule 7)
- **2026-10-04** "all recommended" As the note records it: The user answered "all recommended" on 2026-10-04, and it is recorded as D51 in the decisions file. (session: not stated; note: archive/phase7-plan-2026-10-04; backs: no page yet)
- **2026-10-04** "why did you launch two fix agents for t10?" (session: not stated; note: fleet-orchestration-lessons; backs: CLAUDE.md rule 5)
- **2026-10-04** As the note records it: The user asked for an audit of where steps 1 and 2 spent agent time before planning phases 3-5. And: the user watches where time goes and wants enforced fixes, not reminders. (session: not stated; note: archive/session-audit-steps-1-2; backs: no page yet)
- **2026-10-03** "so you're saying you want to spend days running one agent at a time when you could do all this work in parallel? complete insanity", then "why do i have to constantly babysit you? why is it so hard for you to understand parallel work is okay?" (session 2026-10-03-ade9655b, by date; note: parallel-by-default; backs: CLAUDE.md rule 6)
- **2026-10-03** "do we really need 54 merge agents?" and "was running 8 agents per round really necessary? i suspect a lot of overthinking and overlap". The user also said "run as many as you can" earlier the same day. Parallel for speed is welcome, but small, uniform jobs get batched. (session 2026-10-03-b5aa7c31, by date; note: lean-agent-fanout; backs: CLAUDE.md rule 6)
- **2026-10-03** "was it really necessary to open so many tabs" (session 2026-10-03-dadb77f5, the note's only one; note: browser-tests-dont-flood-tabs; backs: no page yet)
- **2026-09-03** As the note records it: Scope-failure diagnosis (2026-09-03, user asked for it). And: the user called it unacceptable (a hung decode left running while other work slowed). (session: not stated; note: fleet-orchestration-lessons; backs: CLAUDE.md rule 9)
