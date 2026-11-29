# Plan: the seven false lines the session-start pointer check prints

## The short version

Every session starts with the same seven lines from `hydra_pointers.exe --session-start`, the hook that lists broken file pointers in the agent docs and the lines that name a handoff. None of the seven is a real broken pointer, so each session is told to fix something that cannot be fixed. They come in three kinds, and each kind gets its own fix.

The first kind is two names on `docs/agents/audit-method.md` line 60: the blind copy's destination folder, and the name the preamble file takes inside that copy. Both are meant not to exist until a copy is made. The fix is a page rewording, because the checker already has a way to say "not a real file yet": a placeholder in angle brackets, and the checker skips any name holding one. The destination's full path stays on line 58, inside the command that makes the copy, where the checker already reads it as a command and not a pointer.

The second kind is `build-cpp\Release\hydra_doc_shrink.exe` on `docs/agents/doc-screenshots.md` line 17. It is a real build target. It is only missing because the main checkout's build folder has not built it yet. The fix is a checker rule: a path to an `.exe` under `build-cpp` counts as live when the repo's `CMakeLists.txt` defines that program with `add_executable`. `CMakeLists.txt` is the one place that says which programs the repo builds, so the rule asks it instead of the disk. A program whose target is gone is still flagged.

The third kind is four lines in two test files, `tests/test_handoff_scrape.cpp` and `tests/test_handoff_table.cpp`. Each names a dated handoff inside a string, so the test can read that handoff at a pinned commit and feed it to the handoff checker as input. Whether that counts as citing a handoff is the user's call, so it is question 1, and the plan carries both answers. If test input is not a citation, the checker skips a handoff path written inside a string in a file under `tests/`, and still flags one in a comment. If it is, the two tests stop naming handoffs: their input is written into the tests themselves, with no handoff path in it.

## What the user asked for

The session that started this one asked for a plan that names, for each of the three kinds, either a checker rule or a page rewording, with the fixture question put to the user and not decided here. After the user's yes the change goes through one executor, one fresh reviewer and the builds below, and the next session start prints none of the seven lines.

The ruling the third kind turns on is the user's 2026-11-21 line in `docs/agents/rulings/agents-and-workflow.md`: "a handoff isnt proof of anything. it should never be cited anywhere by anything. it only exists as a summary the next session can pick up." `docs/agents/handoff.md`, "A handoff is never a source", carries it out: only the handoffs folder names handoff files, and quoted words keep the path as typed.

## What I checked

The rewording was tried. With line 60 changed as task PF1 says, `hydra_pointers.exe --repo` on this branch's worktree printed no line for `audit-method.md`. The edit was then put back, since nothing is approved yet.

The four test lines are input, not citations, in the sense that each is a string a test passes to `git show`. None of the four handoffs is still in `docs/handoffs/`; the tests read them at the commits they name.

The checker already has two exemptions of the same shape as the third kind's first answer. A name inside quotes on a rulings page or a session card is skipped, because those pages keep the user's words as typed. The new rule would add `tests/` to the same kind of list, with string quotes in place of quoted words.

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: the session-start hook runs the main checkout's built `hydra_pointers.exe` | code | `C:\Users\Patrick\.claude\gates\settings.fragment.json:98` | checked 2026-11-29 |
| P2: the checker skips any name holding `<`, `>` or another placeholder character | code | `tools/pointers/doc_names.cpp:36` `constexpr std::string_view kPlaceholder = "<>*?{}$%|";` and `tools/pointers/doc_names.cpp:271` | checked 2026-11-29 |
| P3: line 58 of the audit page already gives the destination's full path inside the copy command | code | `docs/agents/audit-method.md:58` | checked 2026-11-29 |
| P4: a pointer that leads nowhere live is reported as missing | code | `tools/pointers/judge.cpp:254` `return "missing";` and `tools/pointers/judge.cpp:186` | checked 2026-11-29 |
| P5: `hydra_doc_shrink` is a program the repo builds | code | `CMakeLists.txt:1255` `add_executable(hydra_doc_shrink tools/doc_shots/shrink_main.cpp)` | checked 2026-11-29 |
| P6: the screenshot page already says what to do when `hydra_doc_shrink` is not built | code | `docs/agents/doc-screenshots.md:19` | checked 2026-11-29 |
| P7: the handoff scan reads every tracked file outside `docs/handoffs/`, tests included | code | `tools/pointers/cites.cpp:113-114` | checked 2026-11-29 |
| P8: a handoff path inside quotes is already skipped on pages that quote people | code | `tools/pointers/cites.cpp:93` `if (quotes_people && in_quotes(line, start)) continue;` | checked 2026-11-29 |
| P9: the four test lines are strings the tests pass to `git show` at a pinned commit | code | `tests/test_handoff_scrape.cpp:28-40` and `tests/test_handoff_table.cpp:27-38` | checked 2026-11-29 |
| P10: the user ruled that a handoff is never cited anywhere by anything | ruling | `docs/agents/rulings/agents-and-workflow.md:11` "a handoff isnt proof of anything. it should never be cited anywhere by anything." | checked 2026-11-29 |
| P11: a backticked name with no slash and no known file extension is not read as a path, so a bare folder name is never judged | code | `tools/pointers/doc_names.cpp:276` `if (has_separator(p)) return true;` and `tools/pointers/doc_names.cpp:278` `for (size_t i = 0; i < kKnownExtensionCount; ++i)` | checked 2026-11-29 |
| P12: whether test input that names a handoff is a citation under P10 | unchecked | `docs/agents/handoff.md:7`, which names docs, plans, records, cards, notes and code comments but not test input | question 1 |

## Questions

1. Two tests name four dated handoffs inside strings, to read them at pinned commits as input for the handoff checker. Does your ruling that a handoff "should never be cited anywhere by anything" cover that? If not, the checker skips a handoff path inside a string in `tests/` and still flags one in a comment (PF3a). If it does, the tests are rewritten to carry their own input and name no handoff (PF3b).

## Builds

Two builds, one at a time. The first is on the branch's worktree after its review, with targets `hydra_tests` and `hydra_pointers`, and the main session runs the tests `hydra_precheck.exe --tests` prints for the change. The second is after the merge, target `hydra_pointers` in the main checkout, because the hook runs the main checkout's copy (P1). Without it the next session start would still run the old checker.

## The tasks

One executor does PF1, PF2 and whichever of PF3a or PF3b question 1 picks, on one branch, since all of them touch the checker or its pages. One fresh reviewer reads that branch.

### PF1: reword line 60 of the audit page

On `docs/agents/audit-method.md` line 60, "The destination must be" names the `hydra-blind` folder that the line 58 command names, in place of the full path (P3). A bare folder name with no slash and no file extension is not read as a path (P11), so the checker does not judge it. The preamble sentence says the file becomes `<copy>\BLIND-PREAMBLE.md`, which the checker skips as a placeholder (P2). The rest of the line is unchanged. What this hides: the full destination path is no longer checked on line 60, and it is meant not to exist; line 58 still carries it inside the command. The line's one real pointer, `C:\Users\Patrick\.claude\gates\blind.py`, is still checked. The reviewer ran this wording on a copy of this branch: no line printed for `audit-method.md`, and the edit was then undone.

### PF2: a build output counts as live when CMake builds it

In `tools/pointers/judge.cpp`, before a name is reported missing (P4), a path of the form `build-cpp\Release\<name>.exe` (a leading `.\` or `./` allowed, either slash; the docs use no other build folder for programs) is live when the repo root's `CMakeLists.txt` has a line that starts, after blanks, with `add_executable(` and then exactly `<name>`, ended by a blank or `)` (P5). A longer target name does not count: `add_executable(hydra_doc_shrink_lib` must not make `hydra_doc_shrink.exe` live, and a commented-out line must not either. A target named by a variable, as the fuzz targets are, is not matched and is judged as now. The judge reads `CMakeLists.txt` once per run. Any other missing path, including a typo in `Release` or a folder other than `Release`, is judged as now. `tools/pointers/judge.h` says the rule beside the other live-file rules. Tests in `tests/test_pointers_judge.cpp` cover a defined target with no exe on disk (live), an exe whose target is not defined (missing), a target that exists only as a longer name (missing), a commented-out `add_executable` line (missing), a typo in the middle folder (missing), and a non-exe path under `build-cpp` (judged as now).

### PF3a (if question 1 is "not a citation"): skip handoff paths in test strings

In `tools/pointers/cites.cpp`, a file under `tests/` gets the same in-quotes skip that pages quoting people get (P8), with double quotes as the test's string quotes, except that a path after a `//` on its line is always a cite, because one stray quote in a comment would otherwise hide it (`in_quotes` only counts quotes before the path). `tools/pointers/cites.h` and the "never a source" paragraph of `docs/agents/handoff.md` say so. Tests in `tests/test_pointers_cites.cpp` cover a path inside a string in `tests/` (skipped), a path in a `//` comment in `tests/` (a cite), a path in a `//` comment after one stray double quote (a cite), and a path inside quotes in a file outside `tests/` and the quoting folders (a cite).

### PF3b (if question 1 is "a citation"): the tests carry their own input

`tests/test_handoff_scrape.cpp` and `tests/test_handoff_table.cpp` stop reading the four handoffs at pinned commits. Each test's input becomes text written in the test file, holding the parts of each handoff the test checks, with no dated handoff path anywhere in it. Each test still checks what it checks now. The checker is unchanged.

## Done

The main session runs `build-cpp\Release\hydra_pointers.exe --session-start` in the main checkout after the second build, and none of the seven lines prints.
