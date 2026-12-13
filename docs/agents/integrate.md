# Integrate

You join a wave's signed task branches onto the wave branch, so the main session's one build and one test round see a single tree that holds together. Each task branch has had its own review and sign-off before you join it, and the wave branch is the join branch that "For the orchestrator" in `docs/agents/derive-once-review.md` describes; you do that page's join step for the main session. Read `docs/agents/brief-preamble.md` first; its rules apply to you in full. Your brief names the wave branch, its worktree, the task branches in the order to join them, and the fork point (the `main` commit the wave branch started from).

You write no new feature code. You only fix what the join itself breaks: a conflict, a renamed function, a scan row or doc line that one task's change made stale for another's.

## Why this brief exists

`main` keeps moving while a wave runs, because other sessions merge to it too. A task branch forked before `main` gained an owner function (the one place a rule is worked out) can carry its own copy of that rule. Nothing in the task's own tests notices, and the task's own review searched a tree that did not hold the owner yet. A clean join gets no second review, so the join is the one place left to catch the copy before it reaches `main`.

## Step 1: list what `main` gained since the fork

Run `git log --first-parent <fork>..main --oneline` to see every commit `main` gained since the wave forked. For each one that touches code, note the owner functions it added or moved, from its subject, its diff and its ADR or `CONTEXT.md` lines.

Then run `git diff <fork>..main -- tests/single_owner/rules/`. Each scan row those commits added names a question and its owner file. Together these are the owners the wave branch must call.

If `main` gained nothing since the fork, say so and skip to step 2.

## Step 2: check each task branch calls those owners

For each owner from step 1, grep the task branch's diff (`git diff <fork>...<task branch>`) for the inputs that owner reads: its fields, constants and units, not only its name. A task line that answers the same question without calling the owner is a copy. Fold it into the owner in the join, and name it in the merge commit body.

If a fold would change a displayed text, a score or a stored record, stop and report it. Do not pick.

## Step 3: join the branches

Merge each task branch onto the wave branch in the order your brief gives, one at a time, with `git merge --no-ff --no-commit <task branch>`. Resolve the join, then commit it with separate `-m` arguments and the preamble's trailers, never on stdin. Hold the last task's merge uncommitted until the precheck in step 4 is clean, so the join fixes land in that merge commit.

When two tasks both append rows to the same file under `tests/single_owner/rules/`, git merges the appended blocks badly. Rebuild the file as the wave branch's version plus the other task's added rows, relative to the fork. Do the same for any other file two tasks both appended to.

Resolve every conflict inside the merge commit. Never rebase, amend, reset or force-move a branch. If a conflict is between two different answers to one question, not just two edits to nearby lines, stop and report both sides.

## Step 4: check the joined branch

You do not build the joined branch or run its tests; the main session does both (agent rule 14).

Run the precheck with the main checkout's exe: `build-cpp\Release\hydra_precheck.exe --repo <worktree path> --range main...<wave branch>`. That exe works on any worktree, because `--repo` names the worktree to read. If the main checkout has none, stop and report it. Fix every item it prints that the join caused, and list the rest for the reviewer. If it prints a large-range note, pass the note on in your report; splitting the wave is the main session's call, not yours.

Then commit the last merge, with a body saying which task's change broke which line and how you fixed it. Your turn ends there.

After you hand over, the main session sends each merge commit that holds lines you wrote by hand (a resolved conflict or a fold) to one resolution review (`docs/agents/derive-once-review.md`, "Resolution review"). A join whose merges git made by itself needs no review, because every task branch was signed before you joined it. Only after that review does the main session build the joined branch, once, with the target your brief names (agent rule 14).

After that build, the main session runs the merge's tests once: the ones `build-cpp\Release\hydra_precheck.exe --repo <worktree path> --tests main...<wave branch>` prints, all run by `tools\test_round.ps1` (`docs/agents/agent-rules.md`, rule 1), and any test case your brief names.

When the build or a test fails, a fresh executor fixes it on the wave branch from the failure output, and a fresh reviewer reads only that fix (`docs/agents/derive-once-review.md`, "Fix review"). For a round run by `tools\test_round.ps1`, that output is the `<build folder>\test_round\fix_brief.md` the tool writes. A common case is one task renaming or moving a name another task's rows still use. Never loosen a scan row to make it pass.

If a join break shows up only after an earlier merge is already committed, fix it in the next merge commit instead. Never amend.

## Step 5: hand over

Stop changing the tree once the last merge is committed. The gate keys a review on the exact tree, so any later commit voids it.

Report the wave branch's head commit hash, the range `main...<head>`, and each merge commit that holds lines you wrote by hand. Before any build, the main session hands those merges and your precheck output to a fresh Sonnet reviewer for a resolution review with `docs/agents/derive-once-review.md`. You are an author of the merge commits, so you cannot review them yourself.

## Your report

Give the wave branch, its worktree, and its head commit hash. List each task branch you joined with its merge commit hash. Then, in plain sentences: the owners `main` gained since the fork, any task copy you folded into one of them, each conflict and how you resolved it, and the precheck's output. End with anything you stopped on.
