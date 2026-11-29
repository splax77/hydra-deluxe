# Pointer check at merge time

Status: a plan, waiting for review and then for the user's yes. Nothing here has started.

## What the user asked for

Session `0a8b5156-5691-43da-9be1-4d8f0f294de4`. The main session was asked why new broken pointers keep appearing. It answered with the rule below and then asked, in a next-step box, "Should I plan a merge-time pointer check?" The user chose "Yes, plan it".

The rule the main session put to the user, whole:

> Run the pointer check on the branch before it can merge, so a break is fixed on its own branch before it lands. Two ways would work: have `hydra_precheck` add the pointer check to its `always:` line whenever a change touches `docs/agents`, `CLAUDE.md` or the memory notes; or have the ref gate refuse a merge onto main while the merged tree has broken pointers. This is a hooks or tools change.

## The problem

A pointer is a file name a page gives. The pointer checker, `hydra_pointers`, lists each one that no longer leads to a file. Today it runs in one place only: the hook at the start of a session (premise P1). So a branch can break a pointer, merge, and nobody hears of it until some later session starts.

That is what happened today. The merge that moved main from `2c0c8c7ba` to `f64eb4a74` rewrote line 11 of `docs/agents/clone-hero-mcp.md` with bare file names, and deleted `tools/ch_mcp/README.md` while two lines of the same page still named it (premises P18 and P19). The docs branch inside that merge ran through `hydra_precheck --tests`, which printed `tests: (none)` and its two fixed `always:` lines, neither of which is the pointer check (premise P2). No test catches it either: the one test that runs the whole checker on the real repo counts only the lines of a memory note the test wrote itself (premise P16).

Session cards record the same page broken the same way before: `docs/sessions/2026-11-13-e14f7e34.md` line 15, `docs/sessions/2026-11-26-246b2b4c.md` line 11 and `docs/sessions/2026-11-26-fe86bf66.md` line 28. Those cards are background only; nothing in this plan is built on them. One correction to the brief: the card `2026-11-29-80ccda02` does not mention pointers. Today's break is shown by git, not by that card.

## The design, and why this one

The plan builds one of the two ways the rule offers: the ref gate refuses the merge. It does not change `hydra_precheck`. Two facts in the code decide that.

First, an `always:` line cannot check a docs branch. Each `always:` line is a filter for `hydra_tests.exe` (premise P2). That program has to be built, and it reads the source tree it was built from. A docs branch is never built, so the test would read main's tree, not the branch's. The memory note `repo-scans-read-main-checkout.md` records this exact trap for the two scans that already sit on those lines.

Second, `hydra_precheck` only prints. Nothing stops a merge when a printed line is skipped. The ref gate is the one place that can say no to a move of main (premise P11).

The gate cannot use the checker as it is, though. The checker reads pages from disk, and decides whether a file exists by listing folders on disk (premises P3 and P7). A merge has to be judged by what is committed. The main checkout is shared, and right now it holds uncommitted fixes that hide four breaks the committed tree still has (premise U2). So the checker first learns to read one commit.

The work has three parts.

1. **The checker reads a commit.** `hydra_pointers --rev <commit>` reads `CLAUDE.md` and the `docs/agents` pages from that commit, and judges every path inside the Hydra repo against that commit's list of files. With `--since <older commit>` it prints only the breaks the newer commit adds, and its exit code says whether there are any.
2. **The ref gate asks the checker.** On a move of Hydra's main, the gate runs the checker on main's old tip and the new commit. If the move adds a break, main does not move, and the refusal lists each broken line.
3. **Reviewers run the same command early.** The two review pages name the by-hand command, so the reviewer fixes a break on the branch, before the gate ever has to refuse.

Nothing changes at session start. The hook keeps its command line, so it still reads the main checkout and still reports every break it finds, old or new. A visible change the user did not ask for would be a question first (agent rule 12, `CLAUDE.md` line 78), and this plan makes none there.

### What "adds a break" means

The checker runs twice, once on each commit. Its findings have the form page, line number, pointer, reason. Lines shift when a page is edited, so the comparison drops the line number. A finding counts as added when the new commit holds more copies of the same page, pointer and reason than the old one did.

Only broken pointers are compared. The checker also lists each line that names a dated handoff, and its plain exit code counts those too (premise P22). The gate does not: the user asked for broken pointers, and a handoff cite is a different rule. A branch that adds test input which reads a handoff would otherwise be refused with no edit that fixes it, and whether such input counts as citing a handoff is left open on a session card (`docs/sessions/2026-11-29-71c7d0fb.md` line 29, background only; nothing here stands on it). This plan does not settle it. Session start keeps listing handoff cites as it does now.

### Memory notes

The memory notes sit outside the repo, so no commit holds them. Both runs read them from disk as they are at that moment. A note changes nothing between the two runs, so a note that was already broken never refuses a merge. A note can still become broken by the merge itself: the branch deletes a file the note names. That refuses the merge like a break on any page, because the checker reads the notes as one of its pages (premise P5) and this plan leaves which pages are read as they are (see "Out of scope"). The fix is an edit to the note, which needs no commit, and then the same merge again.

### Paths git ignores

Some pages name a path git ignores, such as `build-cpp\Release` (premise P10). No commit can hold such a path, so a commit's file list can say nothing about it. The checker's verdict on such a path stays what it is today: the disk of the checkout named by `--repo` decides (premise P7), and a program under `build-cpp\Release` is live when `CMakeLists.txt` builds it (premise P9), which with `--rev` is read from the commit. Both runs of `--since` read the same disk moments apart, so only a page that newly names such a path can add a finding. This plan adds no rule for it.

### When the check cannot run

The ref judge already refuses a move when a helper it calls is missing or crashes (premise P23). The new reason follows it. If the program is missing, is too old to know `--rev`, git fails, or the check runs out of time, main does not move, and the refusal says what failed. There is no way to let the move pass unchecked, so no question is asked about it.

### Breaks main already holds

Main's committed tree holds breaks today (premise P28). Under the recommended answer to question 1, they do not block anyone: the gate refuses only what a merge adds. They still get fixed, in task T4, because the session-start hook keeps reporting them.

### Owner map

This plan needs no owner map. `docs/agents/owner-map.md` line 13 says a plan that "only moves files, edits docs or changes hooks" needs none, and the main session decides. This plan changes a hook and a developer tool that reads pages, never a chart, a score or a screen, so it is the same kind. The existing owners it builds on are named in the Premise map: the checker's page list, its verdict, the ref judge and the marker pattern.

## Questions

One question is the user's. The user's rule said the gate would refuse "while the merged tree has broken pointers". The recommended answer narrows that, so it is asked. The other choices this plan first listed as questions (memory notes, ignored paths, a check that cannot run) are reads of an owner that already answers them, and are written into the design above.

1. **Which breaks stop a merge?** (a) Only the breaks the merge adds (recommended). Breaks already on main are reported at session start, as now. Example: today's merge, which rewrote line 11 of `docs/agents/clone-hero-mcp.md` and deleted the file two lines of that page name, is refused. A later merge that touches no page is allowed, even though main still holds that page's other breaks. (b) Any break in the merged tree. Example: the same later merge that touches no page is refused too. With (b), every merge by every session is refused until main is clean. Main can also go bad with no commit at all: a page that names a branch stops being fine when that branch is deleted, and a page that names a hook file breaks when the hooks repo removes it. Under (b) either one would then block every session's merges.

**Answered.** The user chose (a), 2026-11-29, typed: "only new breaks".

## Out of scope, for the user to approve

- **Merges in the hooks repo.** A hooks merge that deletes a hook file can break a Hydra page that names it. This plan checks moves of Hydra's main only.
- **`hydra_precheck` stays as it is.** No new `always:` line and no new printed line.
- **Which pages are read stays as it is.** `CLAUDE.md`, `docs/agents` and the memory notes (premise P5). Plans, Clone Hero pages and session cards are not read.
- **No typed waiver.** The way past a refusal is to fix the pointer, or to write the removed-file form the checker already accepts.

## Global constraints

- **G1.** A move of Hydra's main is refused when the new commit holds a broken pointer that question 1's answer counts. Only broken pointers count, never a handoff cite.
- **G2.** A break main already held before the move never refuses it (question 1, answer a).
- **G3.** The pages and the file list come from the committed trees only. An uncommitted edit to a page or a file in any checkout changes no verdict. The memory notes and a path git ignores are the two things read from disk, as G4 and G5 say.
- **G4.** A path git ignores is judged as the checker judges it today: the disk of the `--repo` checkout decides.
- **G5.** A memory note's pointer that the merge breaks refuses the merge like a broken pointer on any page.
- **G7.** Today's merge, `2c0c8c7ba` to `f64eb4a74`, is refused by the finished gate, and the refusal names `docs\agents\clone-hero-mcp.md`.

Standing rules this plan obeys, with no promise row: a check that cannot run refuses the move and names what failed, as the ref judge already does for a helper that is missing or crashes (`C:\Users\Patrick\.claude\gates\ref_judge.py` lines 9-10 and 18-19; the tests below call this rule G6); agents never build and the main session builds once after review (`CLAUDE.md` line 80, rule 14); the reviewer of each code branch is one fresh agent who fixes and signs (`CLAUDE.md` line 71, rule 5); a new gate is tested on each row of "Normal work a gate must let through" that its input can meet (`C:\Users\Patrick\.claude\gates\README.md` lines 176 to 190).

## Tasks

T1 and T4 start together. T3 starts with them, written against T1's command line as this plan gives it. T2 follows T1, because it documents T1's command. T5 is the main session's and comes last.

### T1: the checker reads a commit

Executor on Opus, in a Hydra worktree. Reviewer: one fresh reviewer on Sonnet.

Owned files: `tools/pointers/check.cpp`, `tools/pointers/check.h`, `tools/pointers/judge.cpp`, `tools/pointers/judge.h`, `tools/pointers/cites.cpp`, `tools/pointers/cites.h`, `tests/test_pointers_main.cpp`, `tests/test_pointers_judge.cpp`, `tests/test_pointers_cites.cpp`, and the entries in `tests/single_owner/rules/core.json`, `tests/single_owner/rules/parse.json` and `tests/single_owner/rules/app/d268-missing-chart-folder.json` that name those files.

What it builds. Two new flags, `--rev <commit>` and `--since <commit>`. With `--rev`, three things read the commit instead of the disk: the page text (premise P3), the question "does this path exist in the Hydra repo, in this exact spelling" (premise P7), and the handoff scan (premise P8). The hint list already comes from git and switches from the work tree's list to the commit's (premise P7). `CMakeLists.txt` is read from the commit too (premise P9). Paths outside the Hydra repo, the hooks repo's files and the memory notes are read from disk, as now. With `--since`, the checker runs on both commits and prints only the added findings, as "What adds a break means" above says, then a summary line. The exit code with `--since` looks at broken pointers only, never at handoff cites. The checker's own exit code and its by-hand form stay as they are (premise P22). `--since` without `--rev`, or either flag with `--session-start`, is a bad argument.

The existing functions stay the one owner of each question. `documents` still says which pages are read, `Judge::judge` still gives the verdict, and `names_file` still says what a pointer is. The new mode gives them a different place to read from; it adds no second copy of any rule.

Acceptance criteria. Each is a doctest case; the main session runs them after the build.

- G3: a test writes a small git repo in the temp folder, commits a page with a live pointer, then breaks the page on disk without committing. `--rev HEAD` reports nothing broken on that page. The reverse too: a break committed and then fixed only on disk is still reported.
- G2 and G1: in that repo, commit A holds one break. Commit B adds a second break on another line and moves the first one down a line. `--rev B --since A` prints the second break only and exits 1. `--rev A --since A` exits 0 and prints no finding.
- G1: a commit that deletes a file a committed page names makes `--rev <it> --since <its parent>` exit 1 and name that page, though the page itself did not change.
- G4: the test repo ignores a folder, and a page names it. With the folder present on disk the page is not reported, and with it absent the page is reported, as the checker does today. Both cases give the same verdict at both commits, so `--since` prints neither.
- G5: with `--memory` pointing at a test folder whose note names a file, a commit that deletes the file makes `--rev <it> --since <its parent>` exit 1 and name the note. A note broken at both commits is never printed with `--since`.
- Handoff cites: a commit that adds a line naming a dated handoff and adds no break makes `--rev <it> --since <its parent>` exit 0 and print no finding.
- G6: `--since` without `--rev` exits 2 with the usage line; `--rev` of a name that is no commit exits 1 with "nothing was checked" and no summary line.
- Nothing changes without the flags: the existing cases in `tests/test_pointers_main.cpp` pass unedited.

### T2: the marker and the reviewer pages

Executor on Opus, in a Hydra worktree. These are agent pages and one empty marker file, so no reviewer is gated (`CLAUDE.md` line 57). Starts when T1's branch is signed.

Owned files: `.pointer-gate` (new, at the repo root), `docs/agents/derive-once-review.md`, `docs/agents/doc-review.md`.

What it builds. The marker switches the gate on for this repo, the way `.no-python-gate` switches on the Python wall (premise P12). Each review page gains the by-hand command, run from any folder with the main checkout's program: `build-cpp\Release\hydra_pointers.exe --rev <branch> --since main`. Each says the reviewer fixes what it prints before signing, and that the pages point at `tools/pointers/check.h` for what the command does rather than describing it again.

Acceptance criteria.

- The pages' own pointers are live: `hydra_pointers --rev <T2's tip> --since main` exits 0. This is the "check run from a worktree" row of the normal-work list: the executor runs it with its worktree as the current folder.
- The marker merges last, after T3 is live and T4 has merged. T5 checks that order.

### T3: the ref gate asks the checker

Executor on Opus, in a hooks worktree under `C:\Users\Patrick\.claude\worktrees\`. Reviewer: one fresh reviewer on Sonnet, because `gates/` is gated (premise P17). The executor writes the tests and does not run them: they are Python, and a hook refuses Python to every agent (`docs/agents/brief-preamble.md` line 49). The main session runs them.

Owned files, in the hooks repo: `gates/ref_judge.py`, `gates/tests/test_ref_judge.py`, `gates/README.md`.

What it builds. One new reason in `judge`, beside `review_reason` and asked for the same moves of main (premises P11, P14 and P15). It does nothing unless local main holds `.pointer-gate` at its top, read the way `python_walled` reads its marker (premise P12). It finds the main checkout from git, not from a second hard-coded path, and runs that checkout's `build-cpp\Release\hydra_pointers.exe --repo <main checkout> --rev <new> --since <old>`. When main is being created there is no old commit, so it runs with `--rev` alone and every break counts. Exit 0 means no reason. Exit 1 with findings means a refusal that lists them and says: fix them on the branch, or cite a removed file in the removed-file form. Anything else is "the check could not run", and the move is refused, with the message naming what failed. The checker is started with the environment the judge's own `git` helper builds (premise P24), and with `GIT_DIR`, `GIT_WORK_TREE` and `GIT_INDEX_FILE` removed, so its git calls read the repo `--repo` names and not the checkout the move is made from; the reason holds no git call of its own beyond that helper. The judge gives up after 60 seconds (premise P13), so the reason gives the checker a shorter limit of its own and treats running out as "could not run"; premise U1 says the time has to be measured first.

`gates/README.md` gains the new reason in its description of `ref_judge.py`. It gains no row in the normal-work list, which records refusals that happened.

Acceptance criteria. Each is a case in `gates/tests/test_ref_judge.py`, on a fixture repo the test writes, with the real program from Hydra's main checkout. A case that cannot find the program fails; it never skips.

- G1: a move of main to a commit that adds a break gets a deny, and the message holds the checker's line for it.
- G2, and the normal-work row "main moving while several sessions work": main already holds a break, and a move that adds none is allowed.
- G6: with the program's path pointed at a file that is not there, the move is refused and the message names the missing path. The same for a program that exits 2.
- Normal-work row "a release whose only change is the version bump": a move that changes only a version line in `CMakeLists.txt` is allowed.
- Normal-work row "the merge that removes the gate itself": a move whose commit deletes `.pointer-gate` and adds no break is allowed.
- Normal-work row "work reviewed in another session, branch or worktree": the same allowed and refused moves give the same verdicts when the judge's current folder is a linked worktree of the fixture.
- With `GIT_DIR` set in the judge's environment to another repo, the verdicts on the fixture's allowed and refused moves are unchanged.
- A repo whose main holds no marker is never checked: a move that adds a break is allowed there, and the program is not started.
- The other rows of the list cannot be met by this gate's input: it reads no plan, no review record, no HTML page and no phase table. The reviewer confirms that by reading, and says so in its notes.

### T4: fix the breaks main holds now

Main session, on its own docs branch. No reviewer is gated (`CLAUDE.md` line 57).

Owned files: `docs/agents/clone-hero-mcp.md`, `docs/agents/rulings/clone-hero.md`.

The main checkout holds uncommitted edits to both files. First the main session confirms those edits are its own (premise U3). If they are not, they wait for the user (agent rule 13) and only line 11 is fixed here. Then line 11 of `docs/agents/clone-hero-mcp.md` gets full paths, and the branch is committed. A changed line on a rulings page passes through the ruling check, which the ref gate already runs.

Acceptance criteria.

- `hydra_pointers --repo <T4's worktree>` lists no line of the two owned files. Premises P28 and U2 are re-read from this run, not from this plan.

### T5: build, prove the case, switch it on

Main session. Waits for T1's and T3's reviewers to sign.

1. Build T1's join branch once, and run the doctest files `hydra_precheck --tests` picks for it, plus the two `always:` lines.
2. Merge T1. Check that the main checkout's `hydra_pointers.exe --help` prints `--rev`. Premise U4 says nobody has checked whether that program is rebuilt by step 1; if it is not, this step is a second build, and the user is told before it starts.
3. Run the hooks tests for `gates/tests/test_ref_judge.py` in T3's worktree, then make T3 live as `C:\Users\Patrick\.claude\gates\README.md`, "Making a change live", says. Until the marker lands the new reason does nothing.
4. Time it: run `hydra_pointers --rev f64eb4a74 --since 2c0c8c7ba` five times and note the slowest. This settles premise U1. If the slowest run is not well inside the judge's 60 seconds, stop and report before the marker merges.
5. Merge T4, then T2 with the marker.
6. **The gate's own case (G7).** In a scratch clone of Hydra whose main is set to `2c0c8c7ba`, with the marker's commit already on it, move main to a commit that merges `f64eb4a74`. The ref gate must refuse, and its message must name `docs\agents\clone-hero-mcp.md`. The scratch clone is needed because the real main has moved on; the gate, the program and the commits are the real ones. If the review rule also refuses the move there, that is expected: the pointer reason must be among the reasons printed.
7. **The allow side.** The next real merge onto Hydra's main after the marker goes through with no pointer reason. If it is refused, the refusal is reported whole and nothing is retried.

Acceptance criteria.

- G7: step 6's refusal text is pasted into the hand-back, with the line naming the page.
- Step 4's five times are in the hand-back.

## Builds

One build, of T1's join branch, by the main session after T1's review (`CLAUDE.md` line 80). T2, T3 and T4 change no C++. No file under `src/ui` changes, so no real-app check is called for (premise P20). A second build is possible only as T5 step 2 describes, and premise U4 settles whether it is needed.

## Blind list

The problem. Pointers in the agent docs (a file path, or the bare name of a hook script, that a page gives for a file) go dead. The cause is the way work lands, not the way a page is written. The only check is `hydra_pointers --session-start`, which runs when a session opens and reports to the main session, so a break found there was merged earlier with nothing to stop it. A change that renames, moves or deletes a file does not touch the pages that name it. The job is to catch a dead pointer before it reaches `main`, using the one checker that already owns "is this pointer live". Nothing may add a second pointer rule beside it. The merge-time check must also cope with the checker reading pages outside the repo and with the fact that the checker is a built exe.

| Id | What any plan must stand on | Where it was read |
|---|---|---|
| B1 | The checker that answers "does this pointer lead to a live file" is `hydra_pointers`. Its own header says it "lists each pointer that no longer leads to a live file" and "never fixes a page". Any merge-time check calls this owner and writes no second one. | `tools/pointers/check.h` lines 1-10; target at `CMakeLists.txt` line 1374 |
| B2 | The checker is also the owner of which pages it reads: CLAUDE.md, every `.md` page under `docs/agents/`, and the top-level memory notes. It is also the owner of which names count as pointers (`docnames::names_file`) and of the verdict on one pointer (`Judge`). A plan must say how its check inherits these three and does not re-state them. | `tools/pointers/check.h` lines 12-17 and 44-49 |
| B3 | Today the checker runs in exactly one place, the SessionStart hook, as `build-cpp\Release\hydra_pointers.exe --session-start`. That form always exits 0 and only hands the broken lines to the session as context. Nothing stops a merge on a break. The plan must say where the new check hooks in and what it does on a break. | `C:\Users\Patrick\.claude\settings.json` lines 106-113; `tools/pointers/check.h` lines 109-114 |
| B4 | The checker has a by-hand form that exits 1 on any broken pointer or handoff cite, and 2 on a bad argument. When git or a page fails to open, it says why on stderr and exits 1, so it never claims the pages are sound. A merge-time check needs this exit-code form, not the session-start form. The plan must say which one it uses and how it treats the "could not check" case. | `tools/pointers/check.h` lines 98-107 |
| B5 | The checker reads pages that are not in the merged branch. The memory notes live under `C:\Users\Patrick\.claude\projects\...\memory`. The hooks repo's gates folder is also read. `check()` takes `--repo`, `--memory` and `--gates`, and `--repo` defaults to the work tree holding the exe. A check run at merge time must say which tree it points `--repo` at (the merge result, not main), and whether a break in the memory notes or the hooks repo, which no branch's change causes, may refuse a merge. | `tools/pointers/check.h` lines 44-56, 84-89 and 100; `tools/pointers/check.cpp` lines 21 and 259-260 |
| B6 | The checker is a built exe, and agents never build (agent rule 14). The hook uses the main checkout's `build-cpp\Release` copy. That copy can be missing or older than a branch's changes to `tools/pointers/`. The plan must say what the check does when the exe is absent or stale. The brief's rule is to fail loudly and never to pass quietly. | `C:\Users\Patrick\.claude\settings.json` line 108; brief preamble "Builds"; CLAUDE.md agent rule 14 |
| B7 | The checker's list of "names that are not files" comes from git: the branch names of both repos and each remote's `owner/name`. A merge-time run therefore makes git calls and can throw when git fails. A check run from inside the ref gate must not trip the gate's own pinned-git environment, so the plan must say how it avoids that. | `tools/pointers/check.h` lines 51-56; `C:\Users\Patrick\.claude\gates\ref_judge.py` lines 38-39 and 59-69 |
| B8 | The merge-time gates today live in the hooks repo. The ref judge decides every move of `main`. Rule 3 (review before main) is `review_rules.main_move_refusal`. Rulings changes have their own judge (`ruling_rules.judge_move`), called only for moves that touch `docs/agents/rulings/`. A new check lands as one of these existing shapes or as a named new one. It also has to fail closed, because a missing or crashing helper already refuses the move. The plan must name where it lives, and why. | `C:\Users\Patrick\.claude\gates\ref_judge.py` lines 1-21; `C:\Users\Patrick\.claude\gates\review_rules.py` line 1 |
| B9 | The `hydra_precheck` tool is the existing merge-time reader of a git range. It "reads a git range and lists what a reviewer should look at" and never writes. Agents may run it from main. The plan must say whether the pointer check is a precheck check, a ref-gate rule, or neither, and why. | `tools/precheck/main.cpp` lines 1-27; brief preamble "Tests" and "Builds" |
| B10 | Whether a break comes from the branch under merge is not known from the checker's output. The checker lists every dead pointer in the tree, including ones left by earlier merges. The first merge-time run on today's `main` would refuse on breaks already there (the 8 in `clone-hero-mcp.md` and `rulings/clone-hero.md`). The plan must say whether the check judges the whole tree or only the pointers the merge adds or breaks. It must also say how the breaks that exist now get fixed first. | `tools/pointers/check.h` lines 58-69 (`Findings` holds every broken line); user's words (8 breaks found most recently) |
| B11 | A pointer break has two causes with different fixes: a page names a file that was renamed or removed, or a page was edited to name a wrong or not-yet-existing file. A rename of a file makes pages break even when the branch never touched those pages. The check must read the merged tree, not only the changed pages. The plan must say which cause it catches, or whether it catches both. | `tools/pointers/check.h` lines 5-10; user's words ("why do we keep getting new breaks") |
| B12 | The checker deliberately leaves some pointers out: a line starting "Sessions:", and on a rulings page a pointer inside quotes (the user's words as typed). A pointer whose own line gives a `git show` that opens is not broken. These are the rules of the existing checker. A check at merge time must not ask the user to rewrite a ruling's words to pass. | `tools/pointers/check.h` lines 71-79 and 38-41; `docs/agents/rulings/README.md` line 32 |
| B13 | A broken-by-design pointer already exists. The session card for 71c7d0fb records that the checker flagged seven lines "that an edit cannot fix" (a test input that reads a handoff, which the checker cannot tell from a real cite), and that a user decision is still open on whether such input counts as citing. Any merge-time refusal would fire on these. The plan must say how it treats them, and must not settle that decision. It is a user decision and the plan may only ask it. | `docs/sessions/2026-11-29-71c7d0fb.md` lines 15 and 29 |
| B14 | The checker also lists "each line outside the handoffs folder that names a dated handoff", and `clean()` is false when any such cite exists. A merge-time check that fails on `!clean()` would also refuse a handoff cite, which is a different rule from a broken pointer. The plan must say whether the handoff-cite rule is part of the merge refusal. | `tools/pointers/check.h` lines 8-10, 59-69 and 102-105 |
| B15 | Workflow constraints on any plan for this job. A code change goes on its own branch in its own worktree and gets one fresh review. The hooks repo is a separate repo with its own tests, and a hook test never runs the whole suite. The brief preamble also forbids new Python in Hydra (`.no-python-gate`), and a hook "never guesses": no default and no fallback, and it refuses when it lacks the value. The plan must say where its code goes and which tests it names. It must not ask the user a question about a rule the plan itself made up. | `docs/agents/brief-preamble.md` "Tests" and "Committing"; `C:\Users\Patrick\.claude\gates\ref_judge.py` lines 20-21 and 47-52; MEMORY.md "Hooks never guess" |
| B16 | Timing and visible effect. A refused merge is a change the user sees, so the plan must state the refusal text, which a session reads when a check refuses the merge. The refusal must name each broken pointer line the way `Findings.broken` prints it (`<shown>:<line>: <pointer> (<why>)`). It must not reword that line. | `tools/pointers/check.h` lines 58-62; CLAUDE.md agent rule 11 |

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A move of Hydra's main is refused when the new commit holds a broken pointer that counts | G1 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1, T3 | T1's `--since` cases exit 1 on an added break and on a deleted file; T3's deny case holds the checker's line |
| A break main already held never refuses a move | G2 | question 1 | T1, T3 | T1: `--rev A --since A` exits 0, and a moved old break is not printed; T3: main holding a break, a clean move is allowed |
| Only committed trees are read | G3 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1 | T1's two disk-against-commit cases, one each way |
| An ignored path is judged as the checker judges it today | G4 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1 | T1's ignored-folder case, folder present and absent |
| A memory note the merge breaks refuses the merge like any page | G5 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1 | T1's `--memory` case, and the note broken at both commits |
| Today's merge is refused by the finished gate | G7 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T5 | T5 step 6's refusal text, naming the page |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: the pointer check is registered only as a session-start hook | code | `C:\Users\Patrick\.claude\gates\settings.fragment.json:98-100` `"--session-start"` | checked 2026-11-29; a search of the gates folder for the program's name found this registration, a README line and tests, and no other caller |
| P2: precheck's fixed `always:` lines are two filters for the test program, and neither is the pointer check | code | `tools/precheck/test_pick.cpp:868-872` `The two repo-wide checks of docs/agents/agent-rules.md rule 1, run at` | checked 2026-11-29; the range `6621aea1b^..25b9b10bb` was also run through the main checkout's precheck and printed no test |
| P3: the checker reads each page's text from disk | code | `tools/pointers/check.cpp:266` `const std::string text = hydra::read_file_text(page.full);` | checked 2026-11-29 |
| P4: with no `--repo`, the checker reads the work tree that holds the program | code | `tools/pointers/check.cpp:205` `root = a.repo ? *a.repo : precheck::Repo(exe_folder).root();` | checked 2026-11-29 |
| P5: the pages read are `CLAUDE.md`, the `docs/agents` pages and the top of the memory folder | code | `tools/pointers/check.h:44-48` `Every page read, in order: CLAUDE.md at the repo root, then each .md page` | checked 2026-11-29 |
| P6: the memory folder is outside the Hydra repo | code | `tools/pointers/check.cpp:21` `const char kMemoryDefault[] =` | checked 2026-11-29 |
| P7: the verdict lists folders on disk, and the hint list is git's list of the work tree's files | code | `tools/pointers/judge.cpp:174` `for (const hydra::DirEntry& e : hydra::list_dir(cur))` and `tools/pointers/judge.cpp:290` `precheck::run_git(places_.repo_root, {"ls-files", "-z"});` | checked 2026-11-29 |
| P8: the handoff scan greps the work tree | code | `tools/pointers/cites.cpp:113` `"grep", "-z", "-n", "-I", "-F", "-e", kHandoffsPart` | checked 2026-11-29 |
| P9: a program under the build folder is live when `CMakeLists.txt` builds it | code | `tools/pointers/judge.h:13-19` `A program in the build folder is live when the repo builds it, built yet or` | checked 2026-11-29 |
| P10: git ignores the build folder | code | `.gitignore:23` `build-cpp/` | checked 2026-11-29, by asking git which line ignores the folder |
| P11: the ref judge asks the review rule for a move of main, in one line | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:412` `msgs.append(review_reason(*main) if main else None)` | checked 2026-11-29 |
| P12: a top-level marker on local main is how a repo switches a ref-gate rule on | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:255-260` `True when local main holds NO_PYTHON_MARKER at the top of its tree.` | checked 2026-11-29 |
| P13: the judge gives up after 60 seconds | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:42` `WATCHDOG = 60` | checked 2026-11-29 |
| P14: a forward move of local main reaches the judge as the old and new commit | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:151-152` `main = (cur, new)` | checked 2026-11-29 |
| P15: a push of local main, or of an earlier point on it, is not judged again | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:157-158` `Rule 3 skips a push` | checked 2026-11-29 |
| P16: the whole-checker test counts only the lines of the memory note it wrote | code | `tests/test_pointers_main.cpp:204-205` `const std::vector<std::string> broken = note_lines(found.broken);` | checked 2026-11-29 |
| P17: a change under the hooks repo's `gates/` needs one fresh reviewer | code | `C:\Users\Patrick\.claude\gates\README.md:174` `So a change to any of them needs one fresh reviewer before it reaches` | checked 2026-11-29 |
| P18: line 11 of the Clone Hero MCP page names a file by its bare name at the tip | code | `docs/agents/clone-hero-mcp.md:11` `kit_tools.cpp` | checked 2026-11-29; the same page at the first parent of f64eb4a74 holds no such name, read with git show |
| P19: the merge f64eb4a74 has parents 2c0c8c7ba and 3e998fa82, and deleted the Clone Hero tools README that line 11 of the page still names | code | `docs/agents/clone-hero-mcp.md:11` `says how the Frida agents` | checked 2026-11-29; the reviewer read the parents with git log and found the file in the tree of 2c0c8c7ba and not in that of f64eb4a74, with git ls-tree |
| P20: only files under `src/ui` call for a real-app check | code | `C:\Users\Patrick\.claude\gates\review_rules.py:31` `UI_CODE = re.compile(` | checked 2026-11-29 |
| P21: the normal-work list has nine rows, and the gate's input can meet four of them plus the worktree row for the by-hand command | code | `C:\Users\Patrick\.claude\gates\README.md:176-190` `A check run from a worktree, not the main checkout` | checked 2026-11-29 |
| U1: two runs of the checker fit well inside 60 seconds; one run on the main checkout took about 1.3 seconds when timed once from PowerShell | unchecked | `tools/pointers/check.cpp` was read; the time was measured by hand, not read from a file | T5 (step 4) |
| P28: main's committed tree holds eight breaks, seven on the Clone Hero MCP page and one on a rulings page; the checker run on this branch's fresh worktree printed 12 broken, the other 4 being `build-cpp\Release` named on the UI testing page, which the worktree has not built | code | `docs/agents/clone-hero-mcp.md:11` `kit_tools.cpp` and `docs/agents/rulings/clone-hero.md:78` `tools/ch_mcp/quiet.py` | checked 2026-11-29; the reviewer ran the main checkout's `hydra_pointers.exe --repo` on this worktree, which took 1.7 seconds |
| U2: the main checkout's uncommitted edits hide four of those breaks, since the checker printed 4 broken on the main checkout | unchecked | `docs/agents/clone-hero-mcp.md` is the page; the count is from one run of the checker today and the main checkout is shared and changes | T4 |
| U3: the uncommitted edits to the two pages in the main checkout are the main session's own | unchecked | `docs/agents/clone-hero-mcp.md` is one of the two files; git status shows both modified and cannot say who edited them | T4 |
| P22: the checker's plain exit code is 1 when a pointer is broken or a line cites a handoff | code | `tools/pointers/check.h:68` `bool clean() const { return broken.empty() && cites.empty(); }` and `tools/pointers/check.cpp:346` `o.code = f.clean() ? 0 : 1;` | checked 2026-11-29 |
| P23: the ref judge refuses a move when a helper it calls is missing or crashes | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:10` `that line refuses.` and `C:\Users\Patrick\.claude\gates\ref_judge.py:390` `except Exception as e:  # an import that fails refuses, like a crash inside the check` | checked 2026-11-29 |
| P24: the judge's own git helper builds the environment its git calls run in, with replace objects and grafts switched off | code | `C:\Users\Patrick\.claude\gates\ref_judge.py:61` `GIT_NO_REPLACE_OBJECTS="1"` | checked 2026-11-29 |
| P25: the memory folder and the hooks repo's gates folder are default paths the checker reads from disk | code | `tools/pointers/check.cpp:22` `kGatesDefault[]` and `tools/pointers/check.h:89` `extern const char kGatesDefault[];` | checked 2026-11-29 |
| P26: a plan that only moves files, edits docs or changes hooks needs no owner map | code | `docs/agents/owner-map.md:13` `A plan that only moves files, edits docs or changes hooks needs none.` | checked 2026-11-29 |
| P27: building the test program also builds `hydra_pointers`, in the build folder of the checkout whose `build_cpp.ps1` runs | code | `CMakeLists.txt:1394` `add_dependencies(hydra_tests hydra_pointers)` and `build_cpp.ps1:39` `$root = $PSScriptRoot` | checked 2026-11-29 |
| U4: the join build runs in the main checkout, so the main checkout's own `hydra_pointers.exe` is the one rebuilt | unchecked | `docs/agents/derive-once-review.md` was read at "Builds and test runs" and does not say which checkout the join build runs in; P27 settles the rest | T5 (step 2) |
