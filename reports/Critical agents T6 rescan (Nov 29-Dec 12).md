# Critical agents T6: who caught the wrong premises, before and after

Task T6 of `docs/superpowers/plans/2026-11-28-critical-agents.md`, run 2026-12-13.

The question T6 asks is whether you still have to catch most of the wrong facts that plans, handoffs and briefs hand to agents. The changes went live on 2026-11-29 at 15:50:55 UTC (Hydra `9e93c2e82`, hooks merge `92c7cb5`). This report compares the 14 days before that with the 14 days after.

## The short version

After the change, you were still the first to find most cases: 25 of 41, against 18 of 32 before. Agents found fewer: 2 of 41 after, against 6 of 32 before. Builds, tests and live runs found more: 14 of 41 after, against 5 of 32 before.

These counts are a floor, and they are not a verdict. The new window holds fewer sessions but much longer ones, so the case counts are not comparable as totals. More than half the new window's cases are weak (26 of 41). The two windows were also read by different scouts with the same written bar. Read the shares, not the totals, and read the strong-only row too.

## Both windows side by side

The finder is whoever surfaced the wrong fact first. "Agent" includes the main session.

| Window | Sessions read | Cases | Weak | You | Agent | Hook | Build, test or run | Share found by you |
|---|---|---|---|---|---|---|---|---|
| Before: 11-14 to 11-28 (re-read) | 32 sessions behind the 33 listed cases | 32 | 10 | 18 | 6 | 3 | 5 | 56% |
| After: 11-29 15:51 UTC to 12-12 | 36 | 41 | 26 | 25 | 2 | 0 | 14 | 61% |
| Before, strong cases only | | 22 | 0 | 14 | 4 | 1 | 3 | 64% |
| After, strong cases only | | 15 | 0 | 9 | 0 | 0 | 6 | 60% |

Where a build, test or run surfaced the error first, you usually found the cause after it. Counting every case where you took part in finding it, you were in 27 of 32 before and 33 of 41 after.

## How it was read

Five Sonnet scouts read in one round, the cap T6 step 2 sets. Three read the new window, and two re-read the first window's 33 cases (T6 step 4). All used one method file, with the first list's case definition. A case is four things. A plan, handoff or brief said something wrong. An agent acted on it without opening the source. Someone later showed it was wrong. Nobody caught it before anyone acted. One root error counts once.

The main session checked 22 of the scouts' quotes against the transcripts. 21 were found in the session named. One was in a different session. Case 12 of the first window cites "about 930 frames a second" in 1390758e, but it is in b76a5e05, in the main session's reasoning. The case still holds.

**Sessions judged from the card alone.** Before (re-read): none of the 32 sessions behind the cases; every transcript still exists. The original list judged about half its 146 sessions from cards alone, and this re-read did not revisit the sessions it found no case in. After: 5 of the 36 sessions (c5649e51, 3154dc23, 2ceb2847, 26f26df0, 0a8e0b16), because their cards named no plan, handoff or brief.

**Sessions with no card.** Six sessions in the new window had no card yet (5340e724, 4c1f2bc8, b25335af, 14c20574, 3daa7153, b1bd4715). A scout read their transcripts directly. Twelve of the 41 new cases come from two of them, the Stage Tour build session 14c20574 and the next session b1bd4715.

**Before go-live.** Five 11-29 sessions ran wholly before 15:51 UTC and were left out (71c7d0fb, 80ccda02, 98915e19, 75f70577, f8eadba6). Four straddled it (52719877, b7eeee12, 8a0e7d9b, d098c8f9), and only their later parts were read.

**Limits.** No scout opened an agent's own sidechain transcript. The largest transcripts (14c20574 at 57 MB, 279f1780, 3719eddf, 8db6cf40, 39308264) were searched, not read whole, so a case that no user line or card pointed to could be missed. Nothing was left unread for lack of scouts.

**The first list's file is gone.** `reports/Agents accepting wrong plans (Nov 14-28).md` was never committed and is no longer on disk. Its text was rebuilt from the transcript of session b7eeee12, which wrote it on 11-29.

## The first window, re-read

The re-read changes the first list in five ways. Case 17 is not a case: you stopped a needless start-only run before anything ran. Case 24 is strong, not weak. Case 33 is weak. The first finder changes in cases 4, 6, 12, 13, 16, 20, 23, 31 and 33. Case 31 also appeared under "caught in time"; it is a case.

| # | Session | Verdict | First finder | Line that shows it |
|---|---|---|---|---|
| 1 | 7d28ae9a, 04fbfbab | confirmed | you | You: "the frontend and backend are wrong, they are switched." (04fbfbab) |
| 2 | 7d28ae9a | confirmed | you | You: "squeeze 3 has a timing." (7d28ae9a) |
| 3 | 99e8481e | confirmed | you | Main: "Then I told you the Preview was already right. It isn't." (99e8481e) |
| 4 | 8f4b57ab | weak | you | Main: "I passed it on without asking whether it mattered." (8f4b57ab) |
| 5 | ae1c19f5 | confirmed | you | You: "this one isnt even possible in clone hero" (ae1c19f5) |
| 6 | 79ad8d0f | confirmed | agent (C192 executor, then a scout) | Main: "The scout found 43 rows filed under the wrong test file." (79ad8d0f) |
| 7 | 8e6a2908 | weak | run (wave 1), then you | Main: "the plan gave each about 45." (8e6a2908) |
| 8 | c783491f | confirmed | you | Main: "I presented a borrowed number as a choice." (c783491f) |
| 9 | 218b9d64 | confirmed | you | You: "why did no review catch this?" (218b9d64) |
| 10 | 97245ab7 | confirmed | you | You: "i never approved that scope limitation." (97245ab7) |
| 11 | 97245ab7 | confirmed | you | You: "a comment is not a source of truth." (97245ab7) |
| 12 | b76a5e05, 1390758e | confirmed | run (failed Petal try) | Main: "So it measured the game running nearly idle" (b76a5e05) |
| 13 | f5c01069 | confirmed | agent (main saw 49 of about 251), then you | Main: "The plan expected about 251, so I'm stopping" (f5c01069) |
| 14 | 3396b39c | confirmed | you | You: "i asked for one question per kind of flaw." (3396b39c) |
| 15 | 3396b39c | weak | you | You: "why are you expecting me to accept invented numbers?" (3396b39c) |
| 16 | 63088e3d | weak | hook (merge gate), then you | Main: "I only noticed at merge time." (63088e3d) |
| 17 | 7ff4eef0 | not a case | | You stopped LS-P1 before any run (7ff4eef0) |
| 18 | b885c6f8, 1ee040a7 | confirmed | hook (build gate), then you | Main: "I find no record of you approving M1 being left outside the phases." (1ee040a7) |
| 19 | 641b227d | weak | hook (ref gate) | Main: "nobody noticed that ordering when the plan was reviewed." (641b227d) |
| 20 | 5fb1d25b | confirmed | agent (main, at the test gate) | Main: "one more build the plan did not count" (5fb1d25b) |
| 21 | 7d77876e, ef243058 | confirmed | you | You: "why are you offering to revert an intentional change?" (ef243058) |
| 22 | d2e12a33 | weak | you | Main: "The reviewer checked the work against my brief" (d2e12a33) |
| 23 | aa0ce9ac | confirmed | agent (main read the loader), then you | Main: "So the game never reads or writes that line." (aa0ce9ac) |
| 24 | 80607634 | confirmed | run, then you | Main: "I made up a rule about the player list." (80607634) |
| 25 | fe86bf66 | confirmed | you | You: "a guess nobody verified" (fe86bf66) |
| 26 | 00d710f0 | confirmed | you | You: "every note has a fixed point in time where it must be pressed" (00d710f0) |
| 27 | 00d710f0 | weak | run (MS6) | Main: "nobody checked it." (00d710f0) |
| 28 | 63d89b5e | confirmed | you | You: "the song speed doesnt affect the framerate at all." (63d89b5e) |
| 29 | 63d89b5e | weak | you | You: "this is the first I'm hearing of a speed bar" (63d89b5e) |
| 30 | a08f8813 | confirmed | tests, then you | Main: "they show a gap in T3." (a08f8813) |
| 31 | d7c10694 | weak | agent (closure checker), then you | You: "i dont know why you brought up d102 here" (d7c10694) |
| 32 | 9da321d5 | confirmed | you | Main: "neither the plan, its review, nor I caught it" (9da321d5) |
| 33 | a495479b | weak | agent (T2f executor), then you | Executor: "your brief said to use the value the `feasible` key carries." (a495479b) |

## The new window's cases

| # | Session | What was wrong | Weak | First finder | Line that shows it |
|---|---|---|---|---|---|
| 1 | e389ad0a (plan from 8a0e7d9b) | The 5 ms early-fill margin plan kept passed-over fills and needs-no-timing squeezes out, in a list you never saw | | run, then you | Main: "That list never reached you." (e389ad0a) |
| 2 | e389ad0a | The executor brief judged activations by `own_fill_e_offset`, not the engine's `e_offset` | | run, then you | Main: "I carried that choice over from the earlier plan without checking it" (e389ad0a) |
| 3 | e389ad0a | The schedule's hidden-fill rule contradicted the engine; plan and reviewers accepted it | weak | run, then you | Main: "They passed for days while that rule contradicted the engine." (e389ad0a) |
| 4 | e389ad0a | Main's brief told the executor to make the corpus test list any new refusal; the test was widened and hid 2 bugs | | build, then you | Main: "the corpus test was rewritten to accept two charts the schedule can't build." (e389ad0a) |
| 5 | e9b29b09 | The range-order plan kept a "no rule times both" stop the blind scout had flagged | | run (LS1), then you | Main: "One agent caught it, and the rest of us ignored it." (e9b29b09) |
| 6 | 8a0e7d9b | Main repeated three scope items from the old plan; only 2 were real | weak | you | Main: "Those three came from the old plan." (8a0e7d9b) |
| 7 | 8a0e7d9b | Main's question offered only the old plan, and your yes was read as building it | weak | you | Main: "its buttons only offered building the old plan or waiting." (8a0e7d9b) |
| 8 | ebd2822f | The planner brief turned a handoff line into an "out of scope" section | | you | You: "the planner inserted a scope limitation without asking?" (ebd2822f) |
| 9 | ebd2822f | The plan gave chord 90479 0.355 ms of room; the true room is 0.005 ms | | you | You: "where did you get 0.355 ms from?" (ebd2822f) |
| 10 | ebd2822f | The planner said no code tells how late an anchor may land | weak | you | You: "its a very simple subtraction problem" (ebd2822f) |
| 11 | ebd2822f | The early-fill change was not checked against a left-out fill's deadline | weak | you | Card: "the fill risk was not read before the plan was shown" (ebd2822f) |
| 12 | 67b4963c | The handoff's test needed a chart no test had; an executor was briefed to invent one | weak | you | You: "trying to make the test pass by inventing a fake chart" (67b4963c) |
| 13 | 67b4963c | The dry run replayed a fixed list of frame times, ported from an old tool | weak | you | You: "did i ever ask for that?" (67b4963c) |
| 14 | cb47a86b | T1 gave activating presses no aim while the SP end assumed chord time | weak | run | Card: "the two parts of the schedule disagreed" (cb47a86b) |
| 15 | cb47a86b, 3719eddf | Your "account for overlap" became an equal split in the plan and handoff | | build, then you | You: "so when i asked you to account for overlap, thats not what you built" (3719eddf) |
| 16 | 3719eddf | A reviewer swapped the approved frame step for the measured median | weak | you | Main: "we swapped it for a different source without asking you." (3719eddf) |
| 17 | 3719eddf | 34 test cases built Star Power on hand-made charts | weak | tests, then you | You: "i care if it fails on a real chart" (3719eddf) |
| 18 | 3719eddf | Main said no ruling approves hand-built charts and only replay_far splits; both wrong | weak | you | Card: "both were wrong" (3719eddf) |
| 19 | 8db6cf40 | Main trusted the handoff that about 117 unmerged commits were a separate job | | you | Main: "I took the handoff's word ... and pointed every agent at main." (8db6cf40) |
| 20 | 8db6cf40 | T4's criterion called a correct squeeze-out wrong; a test was written from it | | tests, then you | You: "so why did you write a test that thinks a squeeze out is wrong?" (8db6cf40) |
| 21 | e905fee9 | A September plan narrowed the approved spec (folder line, charter swap) | | you | Main: "a later planning step narrowed it without asking you." (e905fee9) |
| 22 | 6ffe6366 | Page 03 block TM-22 said Hydra judges every note at 85 ms; main repeated it | weak | agent (scout and main) | Card: "never checked against the code" (6ffe6366) |
| 23 | f41912df | Main repeated owner-map row OA15 on 3 ms of leeway without the filed ruling | | you | You: "what have i said about 3ms in the past?" (f41912df) |
| 24 | f41912df | Main listed differences from Clone Hero using Hydra's code, not the CH pages | | you | Main: "It's an edge case I invented" (f41912df) |
| 25 | 279f1780, f41912df | The Stage Tour findings page had wrong units, song count and flam example | weak | agent (main) | Card: "the tick positions and the song count were wrong" (f41912df) |
| 26 | 279f1780 | The research brief never asked how fills spawn; the mockup dropped Path Builder | | you | You: "you didnt even check to see how stage tour spawns fills?" (279f1780) |
| 27 | 279f1780 | The mockup was drawn from a September screenshot | weak | you | You: "you're using a mockup from three months ago" (279f1780) |
| 28 | 39308264 | An old planner line ran unit tests one at a time with no reason | weak | you | You: "did i ever ask for it?" (39308264) |
| 29 | 1bb3bf35 | The Coverage limit was cut to 5 minutes on one trial run (card only) | weak | run (CI) | Card: "the limit was cut from 15 to 5 minutes in an earlier session" (1bb3bf35) |
| 30 | 14c20574, b1bd4715 | The Stage Tour plan read your mockup approval as "match it exactly" (GC5, U4, OA35) | | you | Main: "anything an agent left out of the drawing became a rule." (14c20574) |
| 31 | b1bd4715 | The plan never asked which difficulty Stage Tour starts on | weak | you | Main: "It never asked which one Stage Tour should start on." (b1bd4715) |
| 32 | 14c20574 | W2b was briefed on reading your reply as a yes to every wording item | | you | Main: "I read that as a yes to every item in the question, which it wasn't." (14c20574) |
| 33 | 14c20574 | The audio check was the muted test window; the plan never named the streaming reader | weak | you | Main: "called the real-app window its final check." (14c20574) |
| 34 | 14c20574 | The G5 brief asked for a Stage Tour offset value that should not exist | weak | you | Main: "That invited it to pick a value instead of asking whether there should be one." (14c20574) |
| 35 | 14c20574 | A memory note's "3-4 agents" was read as your cap | weak | you | Main: "I treated it as your rule." (14c20574) |
| 36 | 14c20574 | S5 assumed the charter field is one name | weak | run | Main: "S5's test data only used single names" (14c20574) |
| 37 | 14c20574 | Plan B's seek-table rule is right only for a bank's first track | weak | run (plan's stop) | Main: "Its rule is only right for the first track in a file." (14c20574) |
| 38 | 14c20574 | ADR 0019 said the seekable reader gives exactly the old samples | weak | run | ADR 0019 line 67: "gives exactly the old samples" (14c20574) |
| 39 | b1bd4715 | The plan gated two fixes on a timing, from main's own hedge | weak | you | Main: "that conditional was mine" (b1bd4715) |
| 40 | b1bd4715 | The chart-cache plan still loaded the DLL on every Path Builder open | weak | you | Main: "I should have checked it against your words myself" (b1bd4715) |
| 41 | b1bd4715 | T4's brief missed a stored-Expert settings test | weak | tests | Main: "the two files now differ in one line." (b1bd4715) |

The scout flagged rows 10, 11 and 15 as close to "caught in time", because they are planner or main-session claims caught when the plan was shown. Row 35 rests on a memory note, not a plan, handoff or brief. Moving all four would leave 37 cases, 22 found by you (59%).

## Caught in time

Scouts listed 35 wrong facts caught in time in the new window. Most were caught by agents: executors that stopped on a brief, reviewers that corrected a plan row, and checkers. Some were caught by you before anyone acted. The first list said "over 30" but kept only six examples, so the two counts do not compare. Examples from the new window:

- **8a0e7d9b.** The plan reviewer read `tools/replay_ch_compare.cpp` and corrected unchecked row U13.
- **c14b6416.** A room check on all 226 gems moved a handoff's "flaw in the engine" to the scheduler before a planner used it.
- **0a6e5b4f.** A fact-checker dropped a planner question that ignored the existing pinned search.
- **b1bd4715.** The T2 executor found premise P35 false and applied the plan's own remedy. The T13 executor stopped on a brief that would have run the reporter twice.
- **f41912df.** The reviewer pointed the planner at row OI1:25, which owns when a Stage Tour fill is drawn.

## What the numbers do not say

The share found by you barely moved. It was 56% before and 61% after; strong cases only, 64% before and 60% after. Agents found fewer cases after the change, and the scouts listed many wrong facts that agents caught in time. The first list kept only six of its caught-in-time items, so this report cannot say whether agents catch more in time than before.

Most of the new cases are about scope and design read into your words, not facts the code could settle. Examples: an "out of scope" list, a mockup read as a spec, a hedge turned into a gate, a reply read as a yes. The T1 to T5 checks test whether a quoted line exists. They do not test whether a plan narrowed what you asked for. Neither count says the change succeeded or failed: the counts are a floor, the readers differ, and the windows differ in shape.
