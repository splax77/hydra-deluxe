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

### Memory notes

The memory notes sit outside the repo, so no commit holds them. Both runs read them from disk as they are at that moment. A note changes nothing between the two runs, so a note that was already broken never refuses a merge. A note can still become broken by the merge itself: the branch deletes a file the note names. Whether that refuses the merge is question 2. If it does, the fix is an edit to the note, which needs no commit, and then the same merge again.

### Paths git ignores

Some pages name a path git ignores, such as `build-cpp\Release` (premise P10). No commit can hold such a path, so a commit's file list can say nothing about it. The checker already knows one case: a program under `build-cpp\Release` is live when `CMakeLists.txt` builds it (premise P9), and with `--rev` it reads that file from the commit. For any other ignored path, question 3 asks whether the disk decides, as it does today.

### Breaks main already holds

Main's committed tree holds breaks today (premise U2). Under the recommended answer to question 1, they do not block anyone: the gate refuses only what a merge adds. They still get fixed, in task T4, because the session-start hook keeps reporting them.

### Owner map

This plan needs no owner map. It changes a developer tool and a hook, and `docs/agents/owner-map.md` line 13 says a plan that only changes hooks needs none. The existing owners it builds on are named in the Premise map: the checker's page list, its verdict, the ref judge and the marker pattern.

## Questions

Each question changes what the gate does. The recommended answer is marked.

1. **Which breaks stop a merge?** (a) Only the breaks the merge adds (recommended). Breaks already on main are reported at session start, as now. (b) Any break in the merged tree. With (b), every merge by every session is refused until main is clean, including merges that touch no page. Main can also go bad with no commit at all: a page that names a branch stops being fine when that branch is deleted, and a page that names a hook file breaks when the hooks repo removes it. Under (b) either one would then block every session's merges.
2. **Does a memory note count?** (a) Yes: a merge that deletes a file a memory note names is refused until the note is fixed (recommended; today's merge did exactly this kind of thing to a page). (b) No: only pages in the repo can refuse; a note's break waits for the next session start.
3. **A path git ignores, such as `build-cpp\Release`:** (a) the main checkout's disk decides, as today (recommended). (b) It always counts as broken under `--rev`, which means a page may no longer name such a folder without a refusal.
4. **When the check cannot run** (the program is missing, is too old to know `--rev`, git fails, or it runs out of time): (a) main does not move, and the refusal says what failed and how to fix it (recommended). (b) Main moves, and the main session gets a loud notice that nothing was checked.

## Out of scope, for the user to approve

- **Merges in the hooks repo.** A hooks merge that deletes a hook file can break a Hydra page that names it. This plan checks moves of Hydra's main only.
- **`hydra_precheck` stays as it is.** No new `always:` line and no new printed line.
- **Which pages are read stays as it is.** `CLAUDE.md`, `docs/agents` and the memory notes (premise P5). Plans, Clone Hero pages and session cards are not read.
- **No typed waiver.** The way past a refusal is to fix the pointer, or to write the removed-file form the checker already accepts.

## Global constraints

- **G1.** A move of Hydra's main is refused when the new commit holds a broken pointer that the answers to questions 1 and 2 count.
- **G2.** A break main already held before the move never refuses it (question 1, answer a).
- **G3.** The check reads committed trees only. An uncommitted edit in any checkout changes no verdict.
- **G4.** A path git ignores is judged as question 3 answers.
- **G5.** A memory note's pointer that the merge breaks is judged as question 2 answers.
- **G6.** A check that cannot run ends as question 4 answers, and its message names what failed.
- **G7.** Today's merge, `2c0c8c7ba` to `f64eb4a74`, is refused by the finished gate, and the refusal names `docs\agents\clone-hero-mcp.md`.

Standing rules this plan obeys, with no promise row: agents never build and the main session builds once after review (`CLAUDE.md` line 80, rule 14); the reviewer of each code branch is one fresh agent who fixes and signs (`CLAUDE.md` line 71, rule 5); a new gate is tested on each row of "Normal work a gate must let through" that its input can meet (`C:\Users\Patrick\.claude\gates\README.md` lines 176 to 190).

## Tasks

T1 and T4 start together. T3 starts with them, written against T1's command line as this plan gives it. T2 follows T1, because it documents T1's command. T5 is the main session's and comes last.

### T1: the checker reads a commit

Executor on Opus, in a Hydra worktree. Reviewer: one fresh reviewer on Sonnet.

Owned files: `tools/pointers/check.cpp`, `tools/pointers/check.h`, `tools/pointers/judge.cpp`, `tools/pointers/judge.h`, `tools/pointers/cites.cpp`, `tools/pointers/cites.h`, `tests/test_pointers_main.cpp`, `tests/test_pointers_judge.cpp`, `tests/test_pointers_cites.cpp`, and the entries in `tests/single_owner/rules/core.json`, `tests/single_owner/rules/parse.json` and `tests/single_owner/rules/app/d268-missing-chart-folder.json` that name those files.

What it builds. Two new flags, `--rev <commit>` and `--since <commit>`. With `--rev`, three things read the commit instead of the disk: the page text (premise P3), the question "does this path exist in the Hydra repo, in this exact spelling" (premise P7), and the handoff scan (premise P8). The hint list already comes from git and switches from the work tree's list to the commit's (premise P7). `CMakeLists.txt` is read from the commit too (premise P9). Paths outside the Hydra repo, the hooks repo's files and the memory notes are read from disk, as now. With `--since`, the checker runs on both commits and prints only the added findings, as "What adds a break means" above says, then a summary line. `--since` without `--rev`, or either flag with `--session-start`, is a bad argument.

The existing functions stay the one owner of each question. `documents` still says which pages are read, `Judge::judge` still gives the verdict, and `names_file` still says what a pointer is. The new mode gives them a different place to read from; it adds no second copy of any rule.

Acceptance criteria. Each is a doctest case; the main session runs them after the build.

- G3: a test writes a small git repo in the temp folder, commits a page with a live pointer, then breaks the page on disk without committing. `--rev HEAD` reports nothing broken on that page. The reverse too: a break committed and then fixed only on disk is still reported.
- G2 and G1: in that repo, commit A holds one break. Commit B adds a second break on another line and moves the first one down a line. `--rev B --since A` prints the second break only and exits 1. `--rev A --since A` exits 0 and prints no finding.
- G1: a commit that deletes a file a committed page names makes `--rev <it> --since <its parent>` exit 1 and name that page, though the page itself did not change.
- G4: the test repo ignores a folder, and a page names it. The case asserts what question 3 answers, with the folder present on disk and with it absent.
- G5: with `--memory` pointing at a test folder whose note names a file, a commit that deletes the file is reported or not, as question 2 answers. A note broken at both commits is never printed with `--since`.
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

What it builds. One new reason in `judge`, beside `review_reason` and asked for the same moves of main (premises P11, P14 and P15). It does nothing unless local main holds `.pointer-gate` at its top, read the way `python_walled` reads its marker (premise P12). It finds the main checkout from git, not from a second hard-coded path, and runs that checkout's `build-cpp\Release\hydra_pointers.exe --repo <main checkout> --rev <new> --since <old>`. When main is being created there is no old commit, so it runs with `--rev` alone and every break counts. Exit 0 means no reason. Exit 1 with findings means a refusal that lists them and says: fix them on the branch, or cite a removed file in the removed-file form. Anything else is "the check could not run", and ends as question 4 answers. The judge gives up after 60 seconds (premise P13), so the reason gives the checker a shorter limit of its own and treats running out as "could not run"; premise U1 says the time has to be measured first.

`gates/README.md` gains the new reason in its description of `ref_judge.py`. It gains no row in the normal-work list, which records refusals that happened.

Acceptance criteria. Each is a case in `gates/tests/test_ref_judge.py`, on a fixture repo the test writes, with the real program from Hydra's main checkout. A case that cannot find the program fails; it never skips.

- G1: a move of main to a commit that adds a break gets a deny, and the message holds the checker's line for it.
- G2, and the normal-work row "main moving while several sessions work": main already holds a break, and a move that adds none is allowed.
- G6: with the program's path pointed at a file that is not there, the move ends as question 4 answers and the message names the missing path. The same for a program that exits 2.
- Normal-work row "a release whose only change is the version bump": a move that changes only a version line in `CMakeLists.txt` is allowed.
- Normal-work row "the merge that removes the gate itself": a move whose commit deletes `.pointer-gate` and adds no break is allowed.
- Normal-work row "work reviewed in another session, branch or worktree": the same allowed and refused moves give the same verdicts when the judge's current folder is a linked worktree of the fixture.
- A repo whose main holds no marker is never checked: a move that adds a break is allowed there, and the program is not started.
- The other rows of the list cannot be met by this gate's input: it reads no plan, no review record, no HTML page and no phase table. The reviewer confirms that by reading, and says so in its notes.

### T4: fix the breaks main holds now

Main session, on its own docs branch. No reviewer is gated (`CLAUDE.md` line 57).

Owned files: `docs/agents/clone-hero-mcp.md`, `docs/agents/rulings/clone-hero.md`.

The main checkout holds uncommitted edits to both files. First the main session confirms those edits are its own (premise U3). If they are not, they wait for the user (agent rule 13) and only line 11 is fixed here. Then line 11 of `docs/agents/clone-hero-mcp.md` gets full paths, and the branch is committed. A changed line on a rulings page passes through the ruling check, which the ref gate already runs.

Acceptance criteria.

- `hydra_pointers --repo <T4's worktree>` lists no line of the two owned files. Premise U2's counts are re-read from this run, not from this plan.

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

The main session pastes the blind scout's paragraph and table here, unchanged, before review.

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A move of Hydra's main is refused when the new commit holds a broken pointer that counts | G1 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1, T3 | T1's `--since` cases exit 1 on an added break and on a deleted file; T3's deny case holds the checker's line |
| A break main already held never refuses a move | G2 | question 1 | T1, T3 | T1: `--rev A --since A` exits 0, and a moved old break is not printed; T3: main holding a break, a clean move is allowed |
| Only committed trees are read | G3 | chose "Yes, plan it" to "Should I plan a merge-time pointer check?" (session 0a8b5156-5691-43da-9be1-4d8f0f294de4) | T1 | T1's two disk-against-commit cases, one each way |
| An ignored path is judged as question 3 answers | G4 | question 3 | T1 | T1's ignored-folder case, folder present and absent |
| A memory note the merge breaks is judged as question 2 answers | G5 | question 2 | T1 | T1's `--memory` case, and the note broken at both commits |
| A check that cannot run ends as question 4 answers and names what failed | G6 | question 4 | T1, T3 | T1's bad-argument and bad-commit cases; T3's missing-program and exit-2 cases |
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
| P19: the merge f64eb4a74 has parents 2c0c8c7ba and 3e998fa82, and deleted the Clone Hero tools README the page still names | unchecked | `docs/agents/clone-hero-mcp.md` names the file; the parents and the delete were read from git log and git ls-tree on both commits, which are not places a row can cite by line | T5 (step 6 runs the gate on these two commits) |
| P20: only files under `src/ui` call for a real-app check | code | `C:\Users\Patrick\.claude\gates\review_rules.py:31` `UI_CODE = re.compile(` | checked 2026-11-29 |
| P21: the normal-work list has nine rows, and the gate's input can meet four of them plus the worktree row for the by-hand command | code | `C:\Users\Patrick\.claude\gates\README.md:176-190` `A check run from a worktree, not the main checkout` | checked 2026-11-29 |
| U1: two runs of the checker fit well inside 60 seconds; one run on the main checkout took about 1.3 seconds when timed once from PowerShell | unchecked | `tools/pointers/check.cpp` was read; the time was measured by hand, not read from a file | T5 (step 4) |
| U2: main's committed tree holds breaks on the Clone Hero MCP page and one rulings page, and the main checkout's uncommitted edits hide four of them; the checker printed 4 broken on the main checkout and 12 in a fresh worktree of the same commit, 4 of the 12 being the ignored build folder | unchecked | `docs/agents/clone-hero-mcp.md` is the page; the counts are from two runs of the checker today | T4 |
| U3: the uncommitted edits to the two pages in the main checkout are the main session's own | unchecked | `docs/agents/clone-hero-mcp.md` is one of the two files; git status shows both modified and cannot say who edited them | T4 |
| U4: the main checkout's own program is rebuilt by the join build | unchecked | `docs/agents/derive-once-review.md` was read at "Builds and test runs" and does not say where the build's output lands | T5 (step 2) |
