# The mutation runner runs the rest after a stop, and takes either slash

## What the user asked for

Another session found two problems in `hydra_mutate` while gating the join of three fixes (branch `claude/join-three-asks`), and started this session to fix them. This session asked the user two questions, and the user chose both recommended answers.

The first question: "In hydra_mutate, when a planted bug crashes or hangs hydra_tests partway, every test after that point never runs with the bug on, yet the gate counts the run. On the join's run that skipped 18,890 test runs (99 crashed and 175 timed-out bug runs of 873); bug 169 crashed in the first of its 265 tests. How should the tool handle those tests?" The user chose "Run the rest (Recommended)", whose description read: "The runner starts hydra_tests again with the same bug on, from the test after the one that crashed or hung, until every test has run. The gate then judges each test on a real result. Costs extra runs: the skipped tests held 873 s of clean test time in that run, spread over the parallel processes."

The second question: "hydra_mutate's --test-files matches nothing when given backslash paths, though docs/development.md says to give backslashes; doctest records tests/test_app_mode.cpp with forward slashes in this build. What should change?" The user chose "Accept either slash (Recommended)", whose description read: "--test-files turns backslashes into forward slashes, as gate --files already does, and the page says to pass the path as the precheck prints it, with no swap."

## The problem in plain words

A bug run is one `hydra_tests` process with one planted bug switched on. When the bug crashes the process, or hangs it until the time limit stops it, the process is gone. Every test after that point never runs with the bug on. The run still counts, so the gate reads those tests as "reached the bug, caught nothing" and refuses them, although they never ran.

Bug 169 shows it. It crashed the very first test of its run, `tests/test_app_library.cpp:165`. The gate then refused `tests/test_preview_source.cpp:274`, which never ran.

The fix is to pick up where the stopped process left off. The runner starts a fresh process with the same bug on, told by doctest's own `--first` option to begin at the test after the one that crashed or hung. If that process stops early too, the runner does the same again, until every test of the bug's files has run. Each process is one "part" of the bug's run. The bug's verdict and its red tests come from all its parts together.

The second problem is smaller. The page tells you to give `--test-files` paths with backslashes, but this build's doctest records them with forward slashes, so a backslash path matches nothing. The fix turns backslashes into forward slashes, the way `gate --files` already does, and the page is corrected.

## Where the work is

The code is in `tools/mutate/` and its tests in `tests/test_mutate_*.cpp`. The page is `docs/development.md`. The work happens on two branches, each in its own worktree under `.claude/worktrees/`, cut from `main` at `4ef1cb842`.

M1 works on branch `claude/mutate-continue`, in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\mutate-continue`, which holds this plan. M2 builds on M1's code, so its branch `claude/mutate-continue-runner` is cut from M1's branch once M1's executor commits, in the worktree `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\mutate-continue-runner`.

## How a bug's run works after this change

The first part of a bug's run is the run that happens today: the bug's files (`files_for`), the same doctest filter, and the time limit the user chose, its own clean time plus 5 s.

A part stops early in one of two ways. It crashed, and `find_crash` names the test it died in. Or the time limit stopped it, and the listener's file names the test that was running (`running_at_end`), or none when the limit hit between two tests. The last test the stopped part started is the crashed test, else the running test, else the last test in the listener's `order` (the tests that ended, in order; `map.h`). The next part starts at the test after that one.

Places count in the bug's whole expected list (`expected_tests`), from 1, the way doctest's `--first` counts among the tests that pass the filter. So part three's `--first` is its place in the whole list, not in what part two had left. The tests a part must report are the expected list from its starting place on, and `find_crash` and the missing-test check judge it against that shorter list. Its time limit follows the same rule: the clean time of those remaining tests, plus 5 s.

The one new function that owns the next start finds the last started test's place in the part's own expected list. It gives a next place only when the tests the part started (`order`, plus the running test) are exactly the first tests of that list, the check `find_crash` already makes, and at least one test remains after it. Otherwise it gives none: a part that started no test (the next part would begin at the very same place and stop the same way), a part whose files the scorer cannot read (today's "incomplete"), a part whose tests are not the expected ones in order, and a part that stopped at the last expected test. The time-out path of `bug_result` makes no such check today, so the function makes it itself. In each of those cases the tests no part started are written down as never run for that bug. A part that has a next part started at least one test, and the next place is strictly past it, so a bug has at most as many parts as expected tests and the loop ends.

A test "ran" in a part when the part started it. The crashed test and the test running at the time limit started, so they ran. A later part scored "incomplete" is not counted, as a bug whose first part is incomplete is not, so its tests count as not run.

The bug's state stays the state of its first part, so a bug that crashed is still "crashed" and counted as found. Its red tests (`caught_by`, `caught_through_shared_state`, `red_unexplained`) gather every part's red tests. Each part's red tests are sorted only by what happened in its own process, the way one run's are sorted today, so a timed-out part lists red tests in its file only (`red_in_file`) and credits none.

The gate changes in one place. For each test, a bug counts only when one of its parts ran that test. A test that every counted bug skipped is "not judged", with words saying no part ran it, instead of refused. A bug json from before this change has no parts and no never-run list; it reads back as one part, which is how the gate counted it before.

## The tasks

### M1: The parts of a bug's run, scored

M1 owns `tools/mutate/score.h`, `tools/mutate/score.cpp`, `tools/mutate/report.h`, `tools/mutate/report.cpp`, `tools/mutate/gate.h`, `tools/mutate/gate.cpp`, `tests/test_mutate_score.cpp`, `tests/test_mutate_report.cpp` and `tests/test_mutate_gate.cpp`.

`bug_result` stays the one owner of a bug's verdict. It takes the list of parts a bug's run made, each with its listener file, console output, exit code, seconds, time-out flag and starting place. The old single-part forms of `bug_result` and `result_from_files` keep working, as overloads that hand one part to the new code, so `runner.cpp` (M2's file) still compiles on M1's branch alone; M2 moves the runner onto the parts. One new function in `score.h` owns the rule above for where the next part starts, or that none does. The runner asks it after each part and never works the place out itself. `clean_seconds` and the slice of the expected list from a place also live in `score.cpp`, so M1 gives them a starting place and M2 only calls them. `BugResult` keeps its first part's fields where they are today, adds each later part (its starting place and test, its state, its exit code, its time-out flag, its crash or running test, its seconds, its clean time and limit, so `rescore` and `resume` can score it again from its files), and lists the tests no part ran. `to_json`, `result_from_files` and `rescore` carry the parts. Part one keeps its files `bugs/<n>.out` and `bugs/<n>.log`; each later part k gets `bugs/<n>.p<k>.out` and `bugs/<n>.p<k>.log`. `stored_result` in `report.cpp` reads the parts back, and `bugs.txt` names each later part's starting test and how it ended. `counted_bugs` in `gate.cpp` leaves out a bug for a test no part of it ran, and the gate's words say so.

The tests: a crash in the first of three tests gives a second part starting at the second test; a time-out with a running test gives the same; a part that started no test gives no next part; a bug whose second part catches a later test credits that test; the gate does not count a bug for a test none of its parts ran; a bug json with parts reads back equal through `stored_result`; a bug json with no parts reads back as one part; `clean_seconds` from a place sums only the tests from that place; a part whose started tests are not the expected ones in order gives no next part; a part stopped at the last expected test gives none. Each test must fail on today's code.

### M2: The runner runs every part, and --test-files takes either slash

Waits for M1's executor commit. M2 owns `tools/mutate/runner.h`, `tools/mutate/runner.cpp`, `tools/mutate/map.h`, `tools/mutate/map.cpp`, `tools/mutate/main.cpp`, `tests/test_mutate_map.cpp` and `docs/development.md`.

`run_bug` runs part one, asks M1's function for the next start, and runs parts until it says none. A later part's doctest arguments are the same filter plus `--first=<place>`, where the place counts from 1 among the bug's whole expected list. `run_args` in `map.h` owns those arguments. `resume` checks every part of a kept bug the way it checks one run today. The clean time of a later part comes from M1's `clean_seconds` with a starting place.

`--test-files` turns backslashes into forward slashes with the function `gate --files` already uses (`gate_path` in `gate.h`), so there is one owner of that rule. One new function in `map.h` applies `gate_path` to each name, and `run()` in `runner.cpp` calls it once where `options.test_files` enters, before `run_args`, `check_test_files` and the stored `test_files`, which all compare the names with the recorded forward-slash paths. `main.cpp` is not linked into `hydra_tests`, so the call is not there. A test in `tests/test_mutate_map.cpp` calls that function and shows a backslash name giving the forward-slash filter; another shows `run_args` with a starting place giving the filter plus `--first=<place>`. Each fails on today's code.

The page: "The gate on a change's new tests" says to pass the path as the precheck prints it, either slash taken, and drops the swap. The sections that say what a crash or a time-out means for a run, "What the report says" among them, say that the runner then runs the rest in a new part, and how the gate treats a test no part ran.

## Builds and tests, in one place

No agent builds. After both branches are reviewed and signed, the main session merges them into one join branch and builds it once with the `release` preset (targets `hydra_tests` and `hydra_mutate`), then runs the tests `hydra_precheck --tests` prints for the join's range.

The change holds C++ test files, so the mutation gate runs on the join as `docs/agents/derive-once-review.md` says: `hydra_mutate rewrite` on the `tools/mutate` source files the new tests check, plus `src/app/preview_source.cpp`, then one `mutation` preset build of `hydra_tests`. That is the second and last build.

That one mutation build gives two runs. The first is the gate's run on the changed test files. The second is the proof on bug 169's own case: `hydra_mutate run --test-files tests/test_app_library.cpp tests\test_preview_source.cpp`, one path with each slash. It passes when the mapping run records tests from both files, and bug 169's json shows a second part after the crash in `tests/test_app_library.cpp:165` with `tests/test_preview_source.cpp:274` among its caught tests.

## Out of scope

| Item | Chosen by |
|---|---|
| A part that started no test, or whose files the scorer cannot read, or whose started tests are not the expected ones, gets no next part; its tests are written down as never run and the gate does not judge them | blocked `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\mutate-continue\tools\mutate\score.cpp:424` `if (started.empty() || !starts_expected(started, left) || started.size() >= left.size()) return std::nullopt;` removed by nothing the runner can do: with no test started, or no readable record of which test stopped it, the next part would begin at the same place and stop the same way |

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| After a part crashes or times out, the runner starts a new part with the same bug from the test after the last one the stopped part started, until every test has run | "How a bug's run works after this change" | chose "Run the rest (Recommended)" to "In hydra_mutate, when a planted bug crashes or hangs hydra_tests partway, every test after that point never runs with the bug on, yet the gate counts the run. On the join's run that skipped 18,890 test runs (99 crashed and 175 timed-out bug runs of 873); bug 169 crashed in the first of its 265 tests. How should the tool handle those tests?" (session 696de249-685f-47e2-8f1e-8db9a1620f23) | M1, M2 | M1's next-start tests; the bug 169 run in "Builds and tests" |
| The gate judges each test on the parts that ran it, and never refuses a test no part ran | "How a bug's run works after this change" | chose "Run the rest (Recommended)" to "In hydra_mutate, when a planted bug crashes or hangs hydra_tests partway, every test after that point never runs with the bug on, yet the gate counts the run. On the join's run that skipped 18,890 test runs (99 crashed and 175 timed-out bug runs of 873); bug 169 crashed in the first of its 265 tests. How should the tool handle those tests?" (session 696de249-685f-47e2-8f1e-8db9a1620f23) | M1 | M1's gate test |
| --test-files takes either slash, and the page says to pass the path as the precheck prints it | "M2" | chose "Accept either slash (Recommended)" to "hydra_mutate's --test-files matches nothing when given backslash paths, though docs/development.md says to give backslashes; doctest records tests/test_app_mode.cpp with forward slashes in this build. What should change?" (session 696de249-685f-47e2-8f1e-8db9a1620f23) | M2 | M2's map test; the backslash path in the bug 169 run |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The gate counts every bug run whose state is not "incomplete", so a crashed or timed-out run counts. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/gate.cpp:20` `if (it != r.bugs.end() && it->second.state != "incomplete") out.push_back(n);` | checked 2026-12-18 |
| P2: A bug run is one hydra_tests process today. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/runner.cpp:199-200` `run_tests(exe, run_args(n, mapped.m, mapped.test_files), out_file, log_file, cwd, n, limit);` | checked 2026-12-18 |
| P3: bug_result names the crash state from find_crash, which is checked against the tests the run had to report. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:305` `if (std::optional<Crash> crash = find_crash(parsed, exit_code, log_text, expected)) {` | checked 2026-12-18 |
| P4: A timed-out run keeps the test that was running when the limit stopped it. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:299` `out.running_at_limit = parsed->running_at_end;` | checked 2026-12-18 |
| P5: doctest's --first skips every test whose 1-based place among the tests passing the filters is below it. | code | `third_party/doctest/doctest.h:6940` `(p->first > p->numTestCasesPassingFilters))` | checked 2026-12-18 |
| P6: doctest runs tests in file order by default. | code | `third_party/doctest/doctest.h:6662` `DOCTEST_PARSE_STR_OPTION("order-by", "ob", order_by, "file");` | checked 2026-12-18 |
| P7: A test marked skip is not counted among the tests passing the filters. | code | `third_party/doctest/doctest.h:6919-6920` `if(tc.m_skip && !p->no_skip) skip_me = true;` | checked 2026-12-18 |
| P8: The bug's expected tests keep the mapping run's order, filtered to its files. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/map.cpp:313` `if (wanted.count(m.tests.at(id).file) != 0) out.push_back(id);` | checked 2026-12-18 |
| P9: hydra_tests' run guard refuses an argument only when it does not start with a dash, or repeats a filter, so --first passes. | code | `tests/run_guard.h:96` `a.front() != '-'` | checked 2026-12-18 |
| P10: The listener writes nothing for a skipped test. | code | `tools/mutate/listener.cpp:159` `void test_case_skipped(const doctest::TestCaseData&) override {}` | checked 2026-12-18 |
| P11: A bug run's time limit is its clean time plus 5 s. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:188` `double test_timeout_seconds(double clean) { return clean + kStuckMarginSeconds; }` | checked 2026-12-18 |
| P12: The user chose that limit. | ruling | `docs/sessions/2026-11-16-60c3a576.md:26` `"own time plus 5s"` | checked 2026-12-18 |
| P13: resume keeps a bug's result only when the current rules give it again from its files. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/runner.cpp:607` `throw RunError("runner: " + path + " is not the result the current rules give for its run; score " + run_text +` | checked 2026-12-18 |
| P14: rescore takes each bug's exit code, seconds and time-out flag from its old json. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:550` `field_or_score_error(old, "timed_out", path).get<bool>(), read);` | checked 2026-12-18 |
| P15: The report reads each bug's stored json back with stored_result. | code | `tools/mutate/report.h:98` `BugResult stored_result(const nlohmann::ordered_json& j, const std::string& path);` | checked 2026-12-18 |
| P16: The gate exits 1 only when a test is refused, so "not judged" lets a test through. | code | `tools/mutate/main.cpp:282` `return g.refused.empty() ? 0 : 1;` | checked 2026-12-18 |
| P17: gate --files turns backslashes into forward slashes with gate_path. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/gate.cpp:32` `std::string gate_path(const std::string& path) { return hydra::replace_all(path, "\\", "/"); }` | checked 2026-12-18 |
| P18: --test-files is read as given, with no slash change. | code | `tools/mutate/main.cpp:172` `else if (a == "--test-files") set(o.test_files, names());` | checked 2026-12-18 |
| P19: A named test file with no recorded test stops the mapping run. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/map.cpp:277` `throw MapError("map: the mapping run recorded no test from " + sorted_list(empty) +` | checked 2026-12-18 |
| P20: The page says to give backslashes and swap the precheck's slashes. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/docs/development.md:997-998` `registered, with backslashes as doctest prints it on Windows` | checked 2026-12-18 |
| P21: This build's doctest records test paths with forward slashes. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\join-three-asks\build-mutation\runs\20261218-192831\bugs\169.json` `"tests/test_app_library.cpp"` | checked 2026-12-18 |
| P22: Bug 169 crashed in tests/test_app_library.cpp:165, the first test of its run, and was credited to that test only. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\join-three-asks\build-mutation\runs\20261218-192831\bugs\169.json` `SIGSEGV - Segmentation violation signal` | checked 2026-12-18 |
| P23: The gate refused tests/test_preview_source.cpp:274 on bug 169 alone. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\join-three-asks\build-mutation\runs\20261218-192831\gate.txt` `bug 169: src/app/preview_source.cpp:306` | checked 2026-12-18 |
| P24: tests/test_preview_source.cpp:274 fails with bug 169 on once it runs. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\join-three-asks\build-mutation\runs\20261218-192831\gate.txt` only the other session's report says so | the bug 169 run in "Builds and tests" settles it; it blocks no task |
| P25: The change's C++ tests go through the mutation gate on the join before it merges, which takes the second build. | code | `docs/agents/derive-once-review.md:230` `on the changed test files, then run` | checked 2026-12-18 |
| P27: The listener's `order` holds the tests that ended, in order; the running test is kept apart. | code | `tools/mutate/map.h:65` `std::vector<std::string> order;           // test ids, in the order they ended` | checked 2026-12-18 |
| P28: The map's `order` is the mapping run's own order, which the bug's expected list filters. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/map.cpp:209` `m.order = parsed.order;` | checked 2026-12-18 |
| P29: `clean_seconds` is in score.cpp, M1's file. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:195` `double clean_seconds(const TestFiles& files, const TestMap& m, double map_seconds) {` | checked 2026-12-18 |
| P30: `--test-files` names enter the run at `run()` in runner.cpp, which hands them to `run_args`. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/runner.cpp:458` `const ProcessRun mapping = run_tests(exe, run_args(std::nullopt, TestMap{}, options.test_files), map_out, map_log,` | checked 2026-12-18 |
| P31: A timed-out run is scored with no check that its tests are the expected ones in order. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:294-301` `if (timed_out) {` | checked 2026-12-18 |
| P32: `bug_result`'s callers are `result_from_files` in score.cpp, which `run_bug` and `resume` in runner.cpp call. | code | `C:/Users/Patrick/Downloads/Hydra/hydra-test/tools/mutate/score.cpp:375` `return bug_result(n, m, files, parsed ? &*parsed : nullptr, exit_code, seconds, timed_out, log, parse_error);` | checked 2026-12-18 |
| P26: A main session builds once, after review, on the join of the signed branches. | code | `CLAUDE.md` `It builds once, after review: when every branch of a piece of work is signed, they merge into one join branch, which is built once.` | checked 2026-12-18 |
