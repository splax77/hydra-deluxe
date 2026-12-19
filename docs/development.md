# Hydra Deluxe for developers and power users

This page holds everything the README leaves out: the command line tools in
full, how to build from source, and the developer tools. For using the app,
see the [User Guide](UserGuide.md).

## Command line tools

Two console tools ship next to the app. They share its settings, rules and
database: they read the same `hydra_settings.ini`, `hydra_rules.ini` and
`hydra.db` beside the executable. The path report has no command-line tool;
it lives only in the app (D103 item 5, ADR 0027).

```
hydra_batch --whole-library    Analyze every chart folder from the app's settings
hydra_batch <folder> [...]     ...or specific folders instead (the two don't mix)
hydra_batch --redo             Re-analyze charts already stored
hydra_batch --db <path>        Target a specific database
hydra_batch --rules <path>     Take the rule choices from this file, not hydra_rules.ini
hydra_batch --workers <n>      Analyze on n threads (1 or more), not the app's count
hydra_batch --legacy-fills     Follow Clone Hero 1.0's fill and disco-marker rules

hydra_fillcompare              Compare Clone Hero 1.0 and 1.1 fill results, chart by chart
hydra_fillcompare --db <path>  Compare the results in a specific database
hydra_fillcompare ... --out fill_compare.html
hydra_fillcompare ... --rules <path>
hydra_fillcompare ... --no-open
```

`hydra_batch` with no folder and no `--whole-library` prints a sentence and
stops with exit code 2, so a bare run can't start a library-wide analysis by
accident. The other `hydra_batch` flags in the list go with either form.

`hydra_batch --whole-library` saves its scan as the library, as `Scan library`
does, so it refuses the same way (D268). If a chart folder from the settings
cannot be read, it prints the notice `app::library_scan_blocked_notice` writes
for a scan the user asked for and stops with exit code 2, before it opens the
database. `app::first_missing_chart_folder` is the one check of which folder is
missing. A run over folders given by hand never saves the library, so it skips
that check.

Both read the app's settings file, so they work at the same SP cap, timing
limit, score range and chart mode the app is set to. The fill rule is the
exception, below. Both read the scoring rules from `hydra_rules.ini` next to
Hydra.exe, or from the file `--rules` names. If that file has an error, they
print it and stop with exit code 2.

Both refuse a library file from a Hydra version older than 2.2.0, print one
sentence saying so, and leave the file as it is. Opening such a file in the
app sets it aside and starts a fresh library. A file from 2.2.0 to 2.7.0 is
converted on its first open, by the app or by either tool. ADR 0031 has both
rules.

Clone Hero 1.1 changed when a drum fill appears. The app's **1.0 rules**
setting follows the older 1.0 fill rule instead, and Clone Hero 1.0's disco-marker rule too. Each result remembers which rule
made it, so a song's 1.0 and 1.1 results sit side by side in `hydra.db`.

`hydra_batch --legacy-fills` does the same from the command line. It ignores
the app's 1.0 rules setting and goes by the flag alone. Its results go into the
same database as any other run, the app's own `hydra.db` unless `--db` names
another, beside the 1.1 results.

To see what the rule change did, compare the two. `hydra_fillcompare` reads a
chart's 1.0 result and its 1.1 result from one database: the app's own
`hydra.db`, or the file `--db` names. A chart with a result under only one
rule still gets a row, labelled by that rule. Narrow columns name the rules
CH 1.0 and CH 1.1. Like the path report, it compares library charts only. A
database built by `hydra_batch` with folder arguments has no chart library,
so it stops with the path report's sentence. D92 and
`report::lacks_chart_library` own that rule, and ADR 0026 explains it. The
dmleaderboards comparison follows it too. To fill a database with both rules'
results, run `hydra_batch` once plain and once with `--legacy-fills`:

```
hydra_batch --whole-library
hydra_batch --whole-library --legacy-fills
hydra_fillcompare

hydra_batch --whole-library --db both.db
hydra_batch --whole-library --legacy-fills --db both.db
hydra_fillcompare --db both.db
```

## Building from source

Hydra Deluxe is a native Windows app: C++17, built with CMake and MSVC (Visual
Studio's "Desktop development with C++" workload is all it needs — the build
script finds the VS-bundled CMake itself). Third-party code is vendored under
`third_party/` and built from source. `THIRD_PARTY_NOTICES.txt` at the repo
root lists every library that goes into the shipped programs, with its
licence, and ships beside them. doctest, the test framework, is vendored for
the tests only.

```
.\build_cpp.ps1              # configure + build everything (Release), dev tools too
.\build_cpp.ps1 -Preset ship -Package   # zip a release without the GUI tests
.\build_cpp.ps1 -Target hydra_tests
ctest --test-dir build-cpp -C Release -j 4 -R hydra_tests --output-on-failure   # run the test suite in its slices (tests/shards.txt)
```

To build the Windows installer (needs Inno Setup 6:
`winget install -e --id JRSoftware.InnoSetup`):

```
.\installer\build_installer.ps1        # -> build-cpp\installer\HydraDeluxe-<ver>-setup.exe
```

It builds Release with the `ship` preset (in `build-ship\`, without the
attached GUI tests), stages the ship list via `cmake --install` (so stray user
data in the build tree can never leak into a release), downloads and caches
the VC++ redistributable, and compiles `installer\hydra.iss`.

### Building under Claude Code

Under Claude Code, agents never build, and at most three builds run at once
(agent rule 14, and D314 in `docs/audit/2026-10-03-fix-decisions.md`). So every
`build_cpp.ps1` command on this page is the main session's to run, and so is
any command on another page that builds. An agent that needs one says so in
its report.

A build works like a ticket booth, and the ticket has the seat printed on it.
The main session calls `hydra_build_pass` first, with three things: `preset`,
the preset it will build, such as `default`; `repo`, the folder to build, such
as a branch's worktree; and `target`, one or more targets, comma-separated, as
`build_cpp.ps1 -Target` takes them, such as `hydra_tests`. A preset is a named
build setup in `CMakePresets.json`. None of the three has a default. The call
never waits: it hands back a pass and the command to run, or a line saying why
there is none. The command looks like this, with the main checkout as
`<checkout>`:

```
$env:HYDRA_BUILD_PASS='<pass>'; & '<checkout>\tools\build_slot.ps1' -Repo '<folder>' -Preset <preset> -Target <targets>
```

Run it as printed. It runs the main checkout's `tools\build_slot.ps1`, which
claims the pass, runs the folder's own `build_cpp.ps1`, and records the result.
It refuses a folder or target other than the pass's before it builds, and
`build_cpp.ps1` refuses a preset other than the pass's. Another preset needs
its own pass that names it: the installer's `installer\build_installer.ps1`
builds the `ship` preset with no target, so it needs a pass asked for with
`preset` set to `ship`. The call still wants `repo` and a `target`; the
installer's own claim is not held to them, and it writes no build record. A session holds one pass at a time. The slot is given back whether the
build passed or failed. Without a pass the build stops before configure. A
pass nobody claims runs out, and a slot whose owner died frees itself;
`tools\build_slot.ps1` owns those limits.

The pass is refused when the folder already holds a passing build that covers
what is in it now. The refusal names that build, and the session carries on
with the binaries it has. In plain terms, a passed build covers a branch until
the branch itself gains a code commit, so a move of `main`, a clean merge of
`main` and a commit that changes no code file never call for another build.
When the gate cannot read something it needs, it hands the pass out.
`build_rules.py` in the hooks repo's `gates` folder
(`C:\Users\Patrick\.claude\gates\`) owns the rule, and `percall.py` there
asks it. A build run any other way, such as `.\build_cpp.ps1` under a
pass inside a worktree, records nothing, so the gate cannot refuse a later
build of that folder.

One build tries every target. `build_cpp.ps1` first makes its one `ZERO_CHECK`
call, which regenerates the projects. Then it builds each target with its own
`cmake --build` call, in the order given, and a target that fails does not
stop the next one. The default list (the everything target, `hydra_bench` and
`hydra_replay`) is built the same way. So one build shows the errors of every
target it reaches, not just the first broken one. After the last target the
script prints one line for each target that failed. It still ends with "build
failed" when any target failed, so the build record keeps a non-zero exit
code. `tools\build_targets.ps1` owns the loop, and
`tools\test_build_targets.ps1` is its self-test.

Each build keeps its whole output in files. They go in a `build_log` folder
inside the preset's build folder, such as `build-cpp\build_log`, and each
build replaces them. For a Visual Studio preset, MSBuild writes two files per
target: its whole log, and a second file that holds only its errors. MSBuild
decides what counts as an error, so no line is picked out by a pattern.
`build_cpp.ps1` prints the folder's path as its last line, whether the build
passed or failed.

A project that uses a failed library is skipped, so its own compile errors
would stay hidden until the library is fixed. So when a target fails under a
Visual Studio preset, `build_cpp.ps1` runs a second, compile-only pass. The
pass visits each failed target and every project it references, read from the
project files CMake generated and followed down through their own references.
Each project is visited once. Each one is built with MSBuild's `ClCompile`
target and `BuildProjectReferences` set to false: its own sources compile, no
reference is built and nothing links. Its two log files go in `build_log` with
`compile_only` in their names, so they never replace the per-target files.
The pass never turns a failed build into a passed one. It does not run when
every target passed.

The Ninja preset, `coverage-ninja`, gets Ninja's keep-going switch, `-k 0`
("keep going until N jobs fail (0 means infinity)", from Ninja's help text).
So Ninja runs every job it can reach after one fails. Ninja writes no
errors-only file, so `build_log` holds each target's whole output instead,
saved while it prints. The compile-only pass is MSBuild's, so it does not run
for Ninja. No `coverage-ninja` build has run this way yet; the next one is
the first real check of it.

A round is one build of a folder, then the tests run on that build. After the
build, the main session runs the round's tests with one command:

```
tools\test_round.ps1 -Repo <join folder> -Range <range>
```

It runs `hydra_precheck --tests` on the range and runs exactly what the
precheck prints, so nobody types a test list. `hydra_tests` runs once for the
`tests:` line and once for each `always:` line. `hydra_uitest` runs with the
`uitest:` line's arguments, and `hydra_pathbuilder_uitest` with the
`pb_uitest:` line's. A line that says none runs nothing. Every program runs to
its end, whatever the ones before it did; only a failed precheck stops the
round, because it names nothing to run. Each program's whole output goes to
its own file in a `test_round` folder inside the build folder.

Each program run, the precheck's too, gets 10 minutes. A run still going then
is stopped, along with every process it started, such as the test processes
`hydra_uitest --all` starts. It counts as a failed program, and the round goes
on to the next one; a precheck that ran out of time names nothing to run, so
the round ends there. Its output file keeps what it printed before it was
stopped. `tools\test_round.ps1` holds the limit, as the default of its
`-RunLimitSeconds` parameter, which only its self-test passes.

The tool then writes `fix_brief.md` in that folder. The brief holds the
precheck's lines, then each command with its exit code and wall time, then the
whole output of every failed command. A command that ran out of time is named
with a line saying so, above the output it printed before then. It also holds the build's errors-only
files from `build_log` that hold an error (MSBuild leaves a file with no text
in it for a call with no error, and that file is left out), and the whole log
of a failed target with no such file, such as a failed Ninja target. So unit test,
GUI test and compile failures are all in one file. A failed round goes to one
fresh executor with that brief. The tool prints only the brief's path, its line
count, one line per program, and a line for anything it could not run or
record. It exits non-zero when any program failed or ran out of time, or the
precheck printed no line for one.
Read the brief and the output files with the Read tool, a slice at a time;
`cat` or `Get-Content` would be trimmed by the shell-output hook. The tool also
adds one line per run to `test_results.jsonl` in the git common folder, beside
`build_results.jsonl`. `tools\test_round.ps1` owns that file's name and
fields, and `tools\test_test_round.ps1` is its self-test.

Two failed rounds in a row stop the next build. A round failed when its build
failed or one of its recorded test runs failed; a build that passed with no
recorded test run is not a failed round. The hook counts one folder's rounds
under one preset, newest first, and stops counting at the first round that did
not fail. After two failed rounds it refuses the build pass. The refusal names
both rounds: each one's commit, whether the build or a test failed, and the
folders that hold its logs and fix brief. The main session then stops and
tells the user what failed in both rounds. The user lets one more build
through by sending exactly `allow build round`; each such message lets one
build through, and a build that fails again needs a new one. Another preset's
builds and another folder's rounds never count. When the check cannot read a
record, it hands the pass out and says so in one line. `round_rules.py` in the
hooks repo's `gates` folder owns the rule, and `percall.py` there asks it.

A build folder remembers the Visual Studio install and the compiler, linker
and librarian it was first set up with. A Visual Studio update can remove that
compiler version or move the install to a new version. CMake then refuses to
set the folder up again ("is not a full path to an existing compiler tool",
"could not find specified instance of Visual Studio"), and running it again
does not always help. So before it configures, `build_cpp.ps1` asks
`tools\stale_toolchain.ps1` whether anything the folder saved is gone. If so,
it prints why and configures with `--fresh`, which drops the folder's saved
settings and finds the installed tools again. The next build then compiles
everything once. `tools\test_stale_toolchain.ps1` is its self-test.

A second lock stops a build that skips `build_cpp.ps1`. `Directory.Build.targets`
at the repo root makes every Visual Studio project fail without a claimed pass,
so a hand-run `cmake --build` is refused. Under the limit, Visual Studio builds
also run at low priority, so hooks and other programs go first.

The limit applies only when `CLAUDECODE` is 1. CI and your own terminal build
as they always did, and a terminal build does not count toward the three.

For a round, the main session runs `tools\test_round.ps1` (above), not each
program by hand. To run one test by hand, it runs `hydra_tests.exe` with
`-tc=` (test case) or `-sf=` (source file) filters. Put quotes around the whole filter, like
`"-sf=*test_x.cpp"`, because PowerShell splits an unquoted one at its first dot
and it runs nothing. Give one `-sf=` per command, since doctest keeps only the
last one. A plain run prints only the failed test cases and the totals, with a
line naming each failed test case just above the totals; add `-r=console` to
see every test's notes as doctest prints them.

### Libraries

Apart from the programs' own source files (src/ui/main.cpp and src/cli/), the
code under src/ is built as twelve static libraries, and each program links
only the ones it needs. `CMakeLists.txt` is the one place that says which library a
file is in (its source lists) and which libraries each one may use (its link
lines). Lowest first: `hydra_core` (the chart model, `Song`, scoring, replay
and timing) and `hydra_image` link nothing of Hydra's. `hydra_parse` and
`hydra_search` link `hydra_core`, and so does `hydra_store`, which also links
`hydra_search` privately. `hydra_app` links those three and is the top of the
logic, with no GUI in it; `hydra_batch` and `hydra_fillcompare` link it alone.
`hydra_audio`, `hydra_render` and `hydra_dm` link `hydra_app`. `hydra_preview`
links `hydra_audio` and `hydra_render`, and `hydra_uibase` (the GUI base:
ImGui set-up, theme, fonts, widgets) links them too. `hydra_ui`, Hydra's own
window, links `hydra_uibase`, `hydra_preview` and `hydra_dm`. Files stay in
their folders, so src/ui/ holds files of three libraries and src/app/ of two.

The layering test, tests/test_layering.cpp, reads those lists and fails when a
file includes a header from a library its own does not link. A wrong-way
include gets fixed, not parked: the test keeps tests/layering/known_gaps.json
empty. A third-party header needs one row in tests/layering/externals.json.
ADR 0032 records the design.

### What a Release build does

A Release build is tuned for speed in ways that never change a stored result.
The settings live in `CMakeLists.txt` and `build_cpp.ps1`; this says why.

`build_cpp.ps1` asks MSBuild to build independent projects at the same time
(`--parallel`, uncapped, decision D86 item 5). Each project also compiles its
own files in parallel, as before.

Everyday builds compile in unity batches of 8: CMake glues 8 source files into
one and compiles them together, so shared headers are read once per batch. The
installer's build, the `ship` preset, compiles file by file.
`CMakePresets.json` owns the switch.

Link-time optimization is on only in the installer's build, the `ship`
preset in `build-ship\`. (Link-time optimization means the linker sees the whole
program at once, so it can inline across source files.) It makes the program a
little faster. It shipped only after a whole-library run stored byte-identical
results with it (see "Proving identical results"). The everyday build in
`build-cpp\` leaves it off, as every build did before 2026-10-06, and configure
prints which. So a timing run that should match what ships uses the exes from
`.\build_cpp.ps1 -Preset ship`, not from `build-cpp\`. The HYDRA_LTCG cache
switch in `CMakeLists.txt` decides it, and `build_cpp.ps1` always configures the
`ship` preset, so the installer's build can never miss that switch.

The everyday build leaves it off because both ways of doing it there cost too
much. The incremental kind (`/LTCG:incremental`) is what CMake's Visual Studio
generator gets by default: CMake only switches link-time optimization on, and
MSBuild picks that kind (CMake issue 20484). It keeps a cache beside each exe
(`.iobj` and `.ipdb` files) and redoes only what it thinks changed. On
2026-10-07, its first day on, that cache went stale about seven times: links
failed with C1001 or LNK1000, or `hydra_tests` crashed right after a build that
said it passed. Deleting the cache fixed it every time. The exact trigger was
not pinned down; changing a shared header, then building one target, then all
of them, did not break it in three tries. A garbage `.ipdb` did break it, with
C1301 ("invalid format, please delete and rebuild"). Plain `/LTCG` never reads
the cache, but it redoes the whole program on every link. Timed after a
one-file change in `src\core`, with no other compiler running: the incremental
kind rebuilt every exe in 18.8 s and `hydra_tests` alone in 17.7 s; plain
`/LTCG` took 90.5 s and 56.7 s; with link-time optimization off, 4.6 s and
2.9 s.

The installer's build uses plain `/LTCG`, which `CMakeLists.txt` names on
purpose. MSBuild still names the cache files, so they still appear, but a plain
link with garbage in both of them succeeded; it rewrote the `.iobj` and left
the `.ipdb` alone. Nothing stale can reach a shipped exe.

Each Release exe gets a symbol file (`.pdb`) beside it, for profilers and
crash dumps. The exe records only the symbol file's name, never the build
folder's path; `tests/test_build_flags.cpp` checks that name. Debuggers, the
ASan symbolizer and the coverage tool all find the symbol file by that name
beside the exe. No symbol file ships: the install rules name only the exes and
DLLs, and the installer refuses a staging folder that holds one.

The vendored SQLite is built without its memory-use counters and without
shared cache. Hydra uses neither, and leaving them out trims a little of
SQLite's own work; `tests/test_store_open.cpp` checks both. SQLite's default sync
level for WAL mode is not set at build time, because the store sets it itself
on every open (`record_store.cpp`). The store also caps the write-ahead log
(`hydra.db-wal`) there, at `kJournalSizeLimitBytes` (D93; ADR 0026).

Every exe runs on Microsoft's mimalloc memory allocator instead of the
Windows heap, the tests and benchmarks included (decision D88). It cut Hydra's
own CPU work about 10% on a whole-library run, at the cost of more peak
memory; "mimalloc trial numbers" below has the numbers. It
comes as two DLLs, `mimalloc.dll` and `mimalloc-redirect.dll`, and an exe
won't start without both beside it. `hydra_use_mimalloc` at the bottom of
`CMakeLists.txt` owns which exes link it and how, and puts both DLLs in the
build folder; the install rules stage them beside the shipped exes.

### mimalloc trial numbers

These are the measurements behind D88, copied as written from the trial's
report, which is no longer in the repo.
The trial linked mimalloc v3.5.3 into `hydra_batch` only, built both exes from
commit c2fdb43 so only the allocator differed, and ran each through the
benchmark lock on a fresh copy of the real database.

| `hydra_batch --redo` on a fresh copy of the real database | Wall time | Peak working set | Peak private memory |
|---|---|---|---|
| Without mimalloc (segment heap) | 9.7 s | 412 MB | 448 MB |
| With mimalloc v3.5.3 | 9.6 s | 735 MB | 838 MB |

A second pair of runs also recorded the CPU time the process used:

| `--redo`, 16 cores | Wall time | CPU time (user + kernel) | Peak working set |
|---|---|---|---|
| Without mimalloc | 10.4 s | 17.2 s + 9.6 s | 425 MB |
| With mimalloc | 9.6 s | 15.5 s + 9.2 s | 745 MB |
| With mimalloc, `MIMALLOC_PURGE_DELAY=0` | 13.1 s | 18.8 s + 14.9 s | 333 MB |

The report read them this way. mimalloc cut the program's own CPU work by
about 10% (17.2 s to 15.5 s), but the wall time did not move. The machine has
16 cores, so a 10-second run has 160 core-seconds to spend, and Hydra used only
about 27 of them. The run spends most of its time waiting, not computing. The
0.1 to 0.8 s differences between these pairs are within run-to-run noise.
`MIMALLOC_PURGE_DELAY=0` hands freed memory back to Windows at once; it brought
the peak below the segment heap's but made the run slower, so no setting gave
both less memory and the CPU gain.

mimalloc changed nothing stored. A fresh-database run with it, compared with
table by table against the baseline, matched in every table: results
18,811 rows, paths 90,674, path_refs 90,674, songmeta 18,811, dynamics 18,811,
charts 19,436, meta 3, with 0 rows different. That run took 11.3 s with a peak
of 811 MB. The report recommended not shipping it; the user chose to ship it
anyway (D88).

Four speed flags stay out on purpose. `/fp:fast` and `/fp:contract` let the
compiler reorder or fuse floating-point math, which can move a computed timing
or score in its last bit, and every stored result must stay byte-identical.
`/arch:AVX2` would stop Hydra from starting on a processor without AVX2.
Turning off `/GS`, the compiler's stack-overrun check, gives up a safety check
for a gain too small to measure.

The tests run against the checked-in chart corpus under `testdata/input/`;
nothing else is needed. `hydra_tests` asserts structural invariants and
lossless round-trips over that corpus. GUI changes are checked headlessly with
`hydra_uitest`; see [agents/ui-testing.md](agents/ui-testing.md).

The PowerShell tools have their own self-tests. The `tool-tests` job in
`.github/workflows/ci.yml` runs them, and it is the owner of that list. The
`hydra` MCP server's tests are C++, in `tests/test_hydra_mcp.cpp`, and run with
`hydra_tests`. The derive-once precheck's own
self-test runs inside `hydra_tests`:

    build-cpp\Release\hydra_tests.exe "-sf=*test_precheck*"

The program's name on screen is "Hydra Deluxe", but its files keep their older
names: `Hydra.exe`, `hydra.db`, `hydra_settings.ini`, `hydra_ui.ini` and the
`C:\Program Files\Hydra` install folder. That way an upgrade from an earlier
Hydra finds the user's library where it was. A library file from before 2.2.0
is set aside as `hydra.db.pre-2.2.0` rather than converted (ADR 0031). Older versions also saved
report pages in `Documents\Hydra`. Nothing reads or writes that folder any
more, and Hydra leaves the old pages there (ADR 0027).

### The AddressSanitizer build

AddressSanitizer (ASan) is a compiler check for memory bugs. It stops the
program at the first overrun or use after free and prints where it happened.
The `asan` preset builds with it, in `build-asan\`. It is for tests only and
never ships.

```
.\build_cpp.ps1 -Preset asan -Target hydra_tests
ctest --test-dir build-asan -C Release -j 4 -R hydra_tests --output-on-failure
```

Run these from a Visual Studio developer shell ("Developer PowerShell for VS").
The ASan runtime DLL sits beside the compiler, not beside the exes, and that
shell puts it on `PATH`. The CLI tests start the command line tools as child
processes, and they need it too.

This build runs on the Windows heap instead of mimalloc, because mimalloc's
redirect would hide the heap from ASan. The `HYDRA_ASAN` switch in
`CMakeLists.txt` turns `HYDRA_MIMALLOC` off. The tests that check the mimalloc
redirect are left out of it, and so is the GUI runner's start check for it.
ASan keeps freed memory to itself during a run, so a test's memory use looks
higher than usual; that is how ASan works, not a leak.

### The coverage report

The coverage report is a map of which lines in `src\` the tests reach. It is
not a score: there is no threshold, and nothing fails when the number drops.

`.\build_cpp.ps1 -Preset coverage -Target hydra_tests` builds into
`build-coverage\`. That build links with `/PROFILE`, which
`Microsoft.CodeCoverage.Console` (shipped with Visual Studio, under
`Common7\IDE\Extensions\Microsoft\CodeCoverage.Console`) needs before it can
instrument a native exe. Instrumenting rewrites the exe in place so it records
each line it runs. The build never ships.

The `coverage-ninja` preset is the same build through Ninja and the sccache
compiler cache, in `build-coverage-ninja\`. CI uses it, so a night with few
changes rebuilds from the cache.
The tool still instruments an exe built this way: each object keeps its own
debug info, and the linker still writes the exe's `.pdb`.

The `coverage` job in `.github/workflows/ci.yml` holds the whole recipe and
runs nightly and on a manual run. It instruments the exes, then runs each test
step inside the tool's `collect` command (the unit-test slices three at a time).
`collect` records every instrumented process the command starts and ends when
the command ends, so no collector outlives its step. It merges the two results,
converts them to Cobertura (a common XML coverage format), and turns that into
an HTML report with ReportGenerator. The HTML is the run's
`coverage-report` artifact, and the Cobertura file is its own
`coverage-cobertura` artifact. The line-coverage summary is on the run's
summary page.
`tools\coverage.settings.xml` leaves `third_party\` and `tests\` out of it. It
also turns off the tool's dynamic instrumentation: left on, it injects itself
into each test process ahead of mimalloc, and the mimalloc tests fail.

To instrument again after a test run, relink first (delete the exe and build).

The CI coverage job builds with the 14.51 compiler (cl 19.51), which it
installs next to the image's newest. The 14.52 compiler (cl 19.52, from
Visual Studio 18.12) breaks the coverage build. A plain 14.52 build passes
every test. Instrumented, it crashes, even with only one source file
instrumented. The tool rewrites the whole exe, and in places it pads the code
after an unconditional jump so the next block starts on a 16-byte boundary.
It leaves a short jump over that padding unchanged, so the jump lands early.
In nlohmann's `basic_json` constructor, the jump that skips the shared
`mov qword ptr [rdi+8],rax` after storing a new object's map pointer now lands
on that `mov`. The map pointer is overwritten with a tree node's, and every
JSON object the tests parse is corrupt. The coverage tool from Visual Studio
2022 (17.14.3) breaks the same 14.52 exe the same way. Coverage builds with
14.51 passed in CI every night through 2026-11-17. What in 14.52's output makes
the tool pad these spots is not known. A local build with 14.52 reproduces the
crash: build the `coverage` preset, instrument `hydra_tests`, and run
`hydra_tests.exe -sf=*single_owner*`.

## The report windows

The path report and the dmleaderboards comparison are Hydra windows, each its
own OS window (D103; ADR 0027 says why and what it costs). Each rule behind
them has one owner. This list points at each; read the owner for the rule.

- **The rows.** `report::generate_report` in `src/app/report.h` builds the
  path report's rows, and `dm_report::generate_dm_report` in
  `src/app/dm_report.h` builds the comparison's. Each result also carries the
  subtitle and footer the window shows.
- **The tiles.** `report::path_tiles` and `dm_report::dm_tiles`, beside the
  two builders. Both take the rows the window shows.
- **Search, filtering, sorting and the count line.** `TableView` in
  `src/app/report_view.h`. It is plain C++ with no ImGui, so the doctest
  suite pins it.
- **Each report's columns and keep-rules.** `src/app/path_report_view.{h,cpp}`
  and `src/app/dm_report_view.{h,cpp}`. A keep-rule is what a window's
  dropdown and checkbox let through.
- **When a report goes out of date.** `report::settings_change_touches` and
  `dm_report::settings_change_touches`, beside the two builders (D103 item
  22).
- **The window frame.** `src/ui/report_window.{h,cpp}` draws the header,
  strips, tiles, controls, table, footer and every state from a plain input
  struct. It never sorts, counts or filters by itself. The thin files
  `src/ui/path_report_window.cpp` and `src/ui/dm_report_window.cpp` fill it
  in for each report.
- **The OS window and its placement.** `report_window_class` in
  `src/ui/app_shell.{h,cpp}` makes each report its own OS window.
  `report_placement` beside it decides where a report opens and whether it
  opens maximized, and `place_report_window` applies that and notes where the
  window is (`maximize_due_report_windows` does the maximize itself, between
  frames, called from `main.cpp`), in the `[Hydra][Window:<key>]` sections of `hydra_ui.ini` (D103
  item 14; ADR 0027 says how it behaves). `main.cpp` measures the OS frame
  around a report and hands it over with `set_report_frame_insets`. The popup
  patch in `third_party/imgui/imgui.cpp` keeps popups inside their window
  (D103 item 15).
- **Column widths.** `src/ui/column_widths.h` holds the one rule every data table
  sizes its columns by. The two-column key-and-value forms (the settings bar,
  the batch dialog) are not data tables and keep ImGui's own fit. Its header
  comment says how a table uses it.
- **Chip colours.** `chip_color` in `src/ui/theme.{h,cpp}`.
- **The reports' state.** AppState holds both reports as `ReportSlot`s,
  `path_report` and `dm_report`, in `src/ui/app_state.h`, with the functions
  that build, cancel and show them. The jobs that build them are `ReportJob`
  in `src/ui/library_jobs.h` and `DmReportJob` in `src/ui/dm_jobs.h`.

The GUI tests for the windows are in `tests/ui/uitest_report_windows.cpp`;
[agents/ui-testing.md](agents/ui-testing.md) lists them.

## Developer tools

Two more console programs live in `tools/`. A plain `.\build_cpp.ps1` builds
them; they are not shipped. `hydra_bench` times the
analysis path — parse, search and database write, separately, per chart — so a
change to the engine can be measured instead of guessed at.

`hydra_replay` answers "what is *my* path worth?". Give it a chart and a list
of activation windows in ticks. It walks the chart chord by chord. For each
chord it prints the chord's own score, the running totals, and whether the
chord fell under Star Power — all as JSON, so it can be diffed or graphed.
`hydra_replay dump` analyzes the chart and prints the windows of every path the
engine found, so you can start from a path the app shows and change one
activation. It reads no database (docs/adr/0026).
`hydra_replay score --path <file>` prices a path straight out of the JSON
`dump` or `target` wrote, so nothing has to be retyped and nothing is lost on
the way — in particular the squeeze-out offsets, which a hand-typed window
list drops and which are worth real points. When a window ends on the note
that closes a Star Power phrase and carries no squeeze-out offset, `score`
says so instead of guessing: that score is right if the player did not squeeze
that note out, and a little high if they did.
`hydra_replay target` prices a path the search never kept. Give it the
activation ticks and the engine is made to activate at exactly those fills and
nowhere else; back come that path's squeeze variants with their windows, meter
and skips stamped the engine's way. The search folds equal-scoring paths into
one another, so a real player's path is often not in any record no matter how
deep the search; this is how you get its number anyway.
`score`, `dump` and `target` take `--speed N`, `--safe-paths` and `--no-safe-paths`,
the same as the app's "Song speed" and "Safe paths" settings. `--speed N`
times the chart at N percent; a number outside the setting's range is pulled
to its nearest edge, and 0 or text that is not a whole number is refused.
Without a flag the run uses the setting's default (Safe paths is on); given both safe-paths flags, the last wins. `dump` and `score`
write the speed the chart was timed at as `speed_percent` and the
Safe paths setting as `safe_paths`, so a file says which run made it.
`hydra_replay selfcheck` is what keeps the numbers honest: it re-analyzes
every corpus chart, replays every path the engine found, and fails if the
replay's six score categories disagree with the engine's own by a single
point.

## Proving identical results

Some changes, such as speedups, must leave every stored result exactly as it
was. Three tools prove that, by comparing a run of the old build (A) with a
run of the new one (B) over the same charts.

`hydra_compare_db.exe A.db B.db` compares two databases table by table. It is
built from `tools\compare_db\`. It prints one line per table, "N rows
compared, M differ", and lists the first few keys that differ. A table only
one file holds prints as "only in A" or "only in B", and columns only one
file holds are listed under their table. It reads each file's tables,
columns and keys from the file itself.

It exits 0 when every table is the same in both files, 1 when any table
differs, and 2 when the command line is wrong, a file can't be read, or the
rows can't be matched. One case of exit 2 is two files whose `profiles`
tables are keyed by different columns, which happens only across store
versions: the tool refuses to match their rows rather than call them
different.

It leaves out the ids each file numbers for itself, such as a profile's id
or an old file's `result_id`, which only records the order worker threads
finished in. A row holding such an id is matched by the unique columns of
the row it names instead. `tools\compare_db\key_rules.h` says which ids those
are. A table with no primary key, such as `charts`, is compared as a whole
set of rows: each row must appear the same number of times in both files.
Row order is not compared, with one exception. When a chart (one md5) has
more than one row in a file, the first row in save order names it (D63), so
for each such chart both files must have the same first row. A chart named
by a different copy prints as a `naming copy differs` line under `charts`,
and counts as a difference (exit 1), with or without `--summary-only`.

A baseline made before the store kept summaries only (ADR 0026) has tables a
new file no longer has. Add `--summary-only` to compare just what the new
store keeps. The report then starts with a "skipped tables" line and names
any skipped column under its table; `tools\compare_db\summary_only.cpp` says
which tables and columns those are.

`hydra_bench --engine <folder>` and `hydra_bench --parse <folder>` print one
digest over a whole folder: the first over every chart's whole engine result
plus the best path and summary of the record `prepare_record` makes from it
(`row_hash` in `tests\song_digest.h`), the second over every parsed chart and
its dynamics counts. They read the
same settings file `hydra_batch` reads, the one beside the exe.
`--out <file>` writes one line per chart, so two runs can be diffed to find
the chart that moved. The digests are defined in `tests\song_digest.h`, and
`tests\test_perf_digest.cpp` pins the corpus's values, so a change that moves
a result fails that test.

`tools\bench_run.ps1` runs a timing script under a machine-wide lock, so two
whole-library runs never share the machine. A caller that finds the lock
busy for too long gets exit code 3 and should retry later.

### The recipe

This recipe comes from the speedups plan,
`docs/superpowers/plans/2026-10-06-perf-speedups.md` (removed; `git show 444631e6:docs/superpowers/plans/2026-10-06-perf-speedups.md`),
section "Proving identical results". Two rules come first, because they
override it.

First, one run is the whole correctness check. A fresh-database
`hydra_batch` run, compared table by table with `hydra_compare_db` against the
baseline's fresh database, goes through the scan, the parse, the dynamics
count, the engine and the writer, so it covers every stored table. Extra
engine and parse hashes, other-difficulty parses, rescans and real-database
re-analyses only re-check the same output; below, those are the per-chart
hashes, the scan comparison and the `--redo` run used as a check. The
`--redo` run still times a speedup. The user called them "completely
unnecessary" (`docs/agents/rulings/tests-and-runs.md`).

Second, `hydra_batch` given no chart folder refuses to run unless it also
gets `--whole-library` (`src/cli/batch_scope.h` owns that rule). A
whole-library run needs the user's explicit permission in chat first
(`CLAUDE.md`, agent rule 8). That covers every run below over the user's
library: the fresh-database run, the `--redo` run and the `hydra_bench` runs
over `C:\Clone Hero`. Each happens only when the user allows it. Without that,
run the same compare on the checked-in corpus by naming `testdata\input` as
the chart folder.

A speedup counts only if the output is identical.

The exes. Two sets: the baseline and the task's. The main session builds the
baseline once at dispatch, from the exact commit the wave forks from, in a
detached throwaway worktree through `tools/build_slot.ps1`, under its build
pass, and copies `hydra_batch.exe` and `hydra_bench.exe` to
`C:\Users\Patrick\.claude\hooks\state\bench\baseline-<short hash>\`, so every
task compares against the same baseline. The main session also builds the
task's `hydra_batch` and `hydra_bench` by `-Target` in the task's worktree,
because agents never build (`hydra_bench` is EXCLUDE_FROM_ALL, so a plain
build never rebuilds it).

The settings. `hydra_batch` and `hydra_bench` read `hydra_settings.ini` from
the folder they run in. Both exe folders get a copy of the installed
`C:\Program Files\Hydra\hydra_settings.ini` with its `dm_last_user` line
removed, and the brief has the agent confirm, by reading the ini against the
key table in `src/app/config.cpp`, that it says Expert, Pro Drums on, 2x Bass
on, depth 4 scores, Path limit 10 ms, SP cap 4 and the folder `C:\Clone Hero`.
Never guess a key name.

Fresh-database run. Through the lock, `hydra_batch.exe --db <scratch>\A.db`
with no folder argument (D79 item 1: with no folder arguments the tool scans
the ini's folders and saves the library, so the `charts` table is written
too), once per exe set. Then `hydra_compare_db.exe A.db B.db`. The expected
line for each table is "N rows compared, 0 differ". Any difference is a
finding to report, never something to fix by loosening the comparison.

Per-chart hashes. `hydra_bench --engine "C:\Clone Hero" --out rows.txt`
prints one hash over every prepared row (structure, nodes, best path,
summary) and writes a per-chart line; `hydra_bench --parse "C:\Clone Hero"
--out parse.tsv` does the same for the whole parsed song plus its dynamics
blob, and records a failure's exception type and message. Both are
single-threaded. Run baseline and task through the lock and compare the
printed hash and the per-chart files. Always A against B from the same
harness build.

Scan comparison. `hydra_bench --scan "C:\Clone Hero" --db <scratch>\scanA.db`
for each exe set, then `hydra_compare_db.exe scanA.db scanB.db`. A second run
on the same database exercises the rescan cache; compare that too.

Real database with `--redo`. Timing of analysis runs on a copy of the user's
real GUI database, never only on a fresh one, because a fresh database once
hid a 69-second slowdown. Hydra is usually running, so the copy is taken
through SQLite's backup API, which reads a consistent snapshot while the live
connection keeps writing, and leaves a single-file copy with no `-wal`. Run it
from PowerShell, through Windows' own SQLite (`winsqlite3.dll`; Python is not
the way, see `docs/agents/this-machine.md`, "Python"). Save this as a `.ps1`
file in your scratch folder and run it with the source and the copy's paths:

```powershell
param([string]$Src = 'C:\Program Files\Hydra\hydra.db', [string]$Dest)
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class WinSqlite {
    [DllImport("winsqlite3.dll", CallingConvention=CallingConvention.Cdecl)] public static extern int sqlite3_open_v2([MarshalAs(UnmanagedType.LPStr)] string f, out IntPtr db, int flags, IntPtr vfs);
    [DllImport("winsqlite3.dll", CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr sqlite3_backup_init(IntPtr dst, [MarshalAs(UnmanagedType.LPStr)] string dn, IntPtr src, [MarshalAs(UnmanagedType.LPStr)] string sn);
    [DllImport("winsqlite3.dll", CallingConvention=CallingConvention.Cdecl)] public static extern int sqlite3_backup_step(IntPtr b, int n);
    [DllImport("winsqlite3.dll", CallingConvention=CallingConvention.Cdecl)] public static extern int sqlite3_backup_finish(IntPtr b);
    [DllImport("winsqlite3.dll", CallingConvention=CallingConvention.Cdecl)] public static extern int sqlite3_close(IntPtr db);
}
'@
$s = [IntPtr]::Zero; $d = [IntPtr]::Zero
[WinSqlite]::sqlite3_open_v2($Src, [ref]$s, 1, [IntPtr]::Zero) | Out-Null   # 1 = read-only
[WinSqlite]::sqlite3_open_v2($Dest, [ref]$d, 6, [IntPtr]::Zero) | Out-Null  # 6 = read-write, create
$b = [WinSqlite]::sqlite3_backup_init($d, 'main', $s, 'main')
$step = [WinSqlite]::sqlite3_backup_step($b, -1)    # 101 = done
$fin = [WinSqlite]::sqlite3_backup_finish($b)       # 0 = ok
[WinSqlite]::sqlite3_close($d) | Out-Null
[WinSqlite]::sqlite3_close($s) | Out-Null
"step $step (101 = done), finish $fin (0 = ok)"
```

Keep that copy pristine and copy it again for each run. Then
`hydra_batch.exe --db <copy> --redo` through the lock.

The lock. `pwsh -NoProfile -File tools\bench_run.ps1 -Label "<task>-<what>"
-Script <your timing .ps1>`. It waits for the lock and for compilers and other
Hydra processes to quiet down, runs the script, and logs the run with the
compilers-busy count. Call it with the PowerShell tool's timeout at 600000 ms
and keep each timing script under five minutes. Exit code 3 means the lock
stayed busy: do other work and retry.

## The merge test picker

`hydra_precheck --tests <range>` picks the test files a merge must run from
the range's diff, and prints them as one `tests:` line of `-sf=` filters, plus
the `always:` lines of the two repo-wide checks. It was built so a merge
never misses a test that reaches changed code only through an enum value. Merge
18a2c64f rewrote `Song::place_fills_ch10` and its hand-written test list missed
`tests/test_preview_load_progress.cpp`, which reaches that function only
through `FillDeadlineRule::Ch10`; CI caught it on two pushes. This section keeps the plan's spec,
`docs/superpowers/plans/2026-10-25-merge-test-picker.md` (removed; `git show 444631e6:docs/superpowers/plans/2026-10-25-merge-test-picker.md`),
in short; the code named at each step owns the exact rule.

1. It reads the range's added and deleted lines (`ChangedLines` from
   `parse_diff` in `tools/precheck/range.h`). A merge commit is read as
   first parent to second parent, the range that was reviewed.
2. It decides first whether the whole suite runs: a build file, a test-harness
   file or a header with too many direct includers sends it there
   (`shared_code` in `tools/precheck/test_pick.h`). A release's version bump
   is the one build-file edit that does not. When the range changes only the
   version number on the `project(...)` line of the root `CMakeLists.txt`, the
   bump picks the tests that name the constant the build hands the version
   to the code through (`HYDRA_VERSION`), and the rest of the range is picked
   as usual. Any other edit of a build file, even one beside the bump, still
   runs the whole suite (`version_bump_constants` in
   `tools/precheck/test_pick.cpp`).
3. It takes the names each changed line defines or sits inside: functions,
   types, constants and enum values (`changed_names` in
   `tools/precheck/changed_names.h`). A changed comment counts as a change to
   the declaration below it.
4. It follows one level of callers in production C++ files (`collect_callers`
   in `tools/precheck/test_pick.cpp`), adding the calling function and any
   `A::B` value on the call line or on the nearest `if`, `else if` or `case`
   line above it.
5. It finds the test files that name any of those keys. A key in a test helper
   header picks every test that includes the header, and a test file the
   range changes is always picked.
6. It applies the two size rules, then prints (`pick_lines`).

The same run picks the GUI tests. It prints one more line for each GUI
runner: `uitest:` for `hydra_uitest` and `pb_uitest:` for
`hydra_pathbuilder_uitest`. A line holds `--all`, `--test <name>` once per
picked test, or `(none)`, and a round runs the runner with those arguments.
A `why:` line under it says why each test was picked. The runners, their
folders and how each registers a test are `kGuiRunners` in
`tools/precheck/test_pick.h`; the steps are `GuiRunnerPick` in
`tools/precheck/test_pick.cpp`.

1. Each key from steps 3 and 4 that is not a common name is looked for in the
   runner's own test files, with the same declaring-header rule as the tests
   line (`test_scope`).
2. A mention picks the test whose function it sits in. A test's name is read
   from its registration beside the function (`registrations`).
3. A mention in a helper picks every test whose function calls that helper,
   through helpers that call helpers (`walk`).
4. A GUI test file the range changes picks the tests whose functions hold a
   changed line, and a changed registration picks its own test. A changed
   line outside every function picks every test the file registers
   (`changed_test_files`).

Three cases run every test of a runner, and nothing else does. The first is
the whole `hydra_tests` suite running (`pick_gui`). The second is a change to
the runner's own code: a file in its folder that registers no test, or a
file of the engine library both runners link (`kGuiEngineLibrary`), which
runs both. The third is what the picker cannot read: a registration it
cannot parse, a mention it cannot place in a function, or the engine
library's file list in `CMakeLists.txt`, without which it cannot tell the
engine's files from the others. A change to screen
code that no GUI test names picks no GUI test. The user chose this, "Names
only", in session 0c531333-c9c0-432a-bc4c-c52578e64dde. The cases are tested
in `tests/test_precheck_pick_gui.cpp`.

The user set the three limits on 2026-10-25, in their words: "Approved with
the recommended answers: Q1 30, Q2 40, Q3 20, Q4 one level with selector
values, Q5 C++ only now." Q1: a name mentioned by more than 30 test files
picks nothing by itself. Q2: more than 40 picked test files runs the whole
suite. Q3: a changed header with more than 20 direct includers runs the whole
suite. They live in `tools/precheck/test_pick.h` and nowhere else
(`kCommonNameLimit` and its two neighbours). Three later rulings narrowed the
search; D299 holds them word for word. A comment-only change picks the tests
that name its function but does not follow callers. A call site counts only
in the changed function's own file or a file that includes its header. A test
file counts for a name only if it includes the declaring header, except for a
name in an exe's main file, which picks the tests that name that exe's
`HYDRA_<TARGET>_EXE` constant.

## Mutation testing

A mutation tool plants small deliberate bugs in the real code and checks
that a test notices each one. Hydra's lives in `tools/mutate`. It plants
every bug at once, each behind its own numbered switch, so one build holds
them all. A switch is off unless the `HYDRA_MUTANT` environment variable
names its number. Only doctest's own verdict, or a crash the run's files
prove, says whether the tests caught a bug; nobody judges a result by
reading it.

### Running it

Every step below is the main session's, because two of them build or run
`hydra_tests` (agent rule 14). The tool is `hydra_mutate.exe`, built into
`build-cpp\Release\` with the normal build; building it builds
`hydra_precheck` too. Run each command from the root of the checkout that
holds the code, because the tool reads every relative folder from the
current folder. `tools/mutate/main.cpp` says each command and each default,
and `hydra_mutate --help` prints them.

First, write the switched copies. The `rewrite` command reads the source
files you name and writes a copy of each into `build-mutation\mutated\`,
with every planted bug behind its switch. It also writes `mutants.json`, the
list of switches, and `skipped.txt`, the spots it would not touch and why.
The originals in `src\` are never written.

```
build-cpp\Release\hydra_mutate.exe rewrite src/core/stars.cpp [more files...]
```

It finds the spots with the spot finder in `tools/mutate/find.h`, which asks
the repo's one code lexer which bytes are code. The kinds of bug are
`kinds()` in `find.h`. The reasons a spot is skipped are `skip_reasons()`
there and `rewrite_skip_reasons()` in `rewrite.h`. `--out` and `--root`
change the folders.

Second, build once with the `mutation` preset, through a build pass asked for
with `preset` set to `mutation`, `repo` set to the folder the copies were
written in and `target` set to `hydra_tests`. Run the command the pass prints:

```
$env:HYDRA_BUILD_PASS='<pass>'; & '<checkout>\tools\build_slot.ps1' -Repo '<folder>' -Preset mutation -Target hydra_tests
```

That builds into `build-mutation\`. The `HYDRA_MUTATION` block in
`CMakeLists.txt` compiles each copy in place of its original, and
`tests/test_main.cpp` adds the listener (`tools/mutate/listener.cpp`), which
writes what each test did to the file `HYDRA_MUTANT_OUT` names. Nothing drops
a bug the compiler refuses. If this build fails, stop and take the failed
lines to the user.

Third, the mapping run and the bug runs. One command does both:

```
build-cpp\Release\hydra_mutate.exe run
build-cpp\Release\hydra_mutate.exe run --processes 4
```

The mapping run starts `hydra_tests.exe` once with every switch off. It
records which test reaches which switch. A test that fails in it is "red
with no bug" and is left out of every bug's verdict. Then each reached
switch gets its own fresh `hydra_tests.exe`, with that one switch on and only
the test files that hold a reaching test (`files_for` and `filter_arg` in
`tools/mutate/map.h` say which). `--processes` sets how many run side by
side; without it the tool reads the machine's physical core count.
`--map-only` stops after the mapping run. `--out` names the run folder, which
must not exist yet; the default is a new dated folder under
`build-mutation\runs\`. `--build` names the mutation build folder when it is
not `build-mutation`. The tool never builds. It stops if `hydra_tests.exe` is
older than `mutants.json`. `tools/mutate/runner.h` lists every file a run
writes.

To score an old run folder again with the current rules, without running
anything, give `rescore` the folder:

```
build-cpp\Release\hydra_mutate.exe rescore build-mutation\runs\<run>
```

It takes no other option but `--build`. The `rescore` function in
`tools/mutate/score.h` says what it reads and what it rewrites.

To finish a run that stopped part way, give `resume` its folder:

```
build-cpp\Release\hydra_mutate.exe resume build-mutation\runs\<run>
```

It runs only the reached bugs that have no result json yet, with the
folder's own mapping run, so each gets the files and the time limit it would
have had. It takes `--build` and `--processes`, and stops if
`hydra_tests.exe` was built after the run's mapping run. It writes
`summary.json` from every bug json; the wall time and process count in it
are the resumed part's, and `resumed_bug_runs` says how many bugs it ran.
The `resume` function in `tools/mutate/runner.h` says the rest.

Last, write the report from the run folder:

```
build-cpp\Release\hydra_mutate.exe report build-mutation\runs\<run>
```

It finds `mutants.json` two folders above the run folder, which is where
`run`'s default folder puts it. Give `--mutants` if the run went elsewhere,
and `--out` to write the report somewhere other than the run folder. The
report never works out a verdict. Each bug's verdict is the one the run
stored, and `bug_result` in `tools/mutate/score.h` is the one place that
decides it. If the report refuses a bug's state, score the run again with
`rescore` first.

The tool plants bugs only in C++ code.

### The gate on a change's new tests

The gate asks one question of the tests a change added or changed: did
each one catch a planted bug? It runs after the build and tests pass.
Every step is the main session's. The C++ side needs one build, and the gate
reads results only a built `hydra_tests` writes (agent rule 14). The gate
never decides what "caught" means. It reads the verdicts the run stored, and
`bug_result` in `tools/mutate/score.h` is the one place that decides them.

For a change that holds a C++ test file, the steps go in this order.

First, list the C++ test files the change touched. The precheck's
`--changed-tests` mode prints them, one per line, using the precheck's own
rule for what a test file is. A file the range deletes is not printed.

```
build-cpp\Release\hydra_precheck.exe --repo <folder> --changed-tests main...<tip>
```

Second, write the switched copies with `hydra_mutate rewrite`, as "Running it" says.
It switches only the source files you name on its command line, and it has
no default list. A test reaches a planted bug only through a source file you
named, so name every source file the change's tests check. A test that
reaches no switched source file is "not judged", and the gate says so.

Third, ask `hydra_build_pass` for a pass with `preset` set to `mutation`,
`repo` set to the change's folder and `target` set to `hydra_tests`, and run
the command it prints.

```
$env:HYDRA_BUILD_PASS='<pass>'; & '<checkout>\tools\build_slot.ps1' -Repo '<folder>' -Preset mutation -Target hydra_tests
```

Fourth, run the mapping run and the bug runs on those test files only.
`--test-files` names them, so the mapping run takes only them and the bug
runs cover only the switches they reach. Pass each path as the precheck
prints it, for example `tests/test_run_guard.cpp`. Either slash is taken:
`--test-files` reads its names the same way `gate --files` does
(`given_test_files` in `tools/mutate/map.h`).

```
build-cpp\Release\hydra_mutate.exe run --test-files tests/test_a.cpp [more test files...]
```

Last, run the gate on the run folder, the change's range and the same test
files. `--files` takes either kind of slash. The gate judges only the tests
whose own line in the run's test list falls on a line the range added. A
test runs from its own line to the next test's line in the same file. The
gate gets the added lines by starting `hydra_precheck --added-lines` on the
range, and keeps that output as `added_lines.txt` beside `gate.txt`.

```
build-cpp\Release\hydra_mutate.exe gate build-mutation\runs\<run> --range main...<tip> --files tests/test_a.cpp [more test files...]
```

`--repo <checkout>` names the checkout when it is not the current folder,
`--mutants <mutants.json>` names the build's list of switches when it is not
two folders above the run folder, `--out <folder>` moves `gate.txt`, and
`--precheck <hydra_precheck.exe>` names the precheck when it is not the one
beside `hydra_mutate.exe`.

The gate prints one line per judged test, then one line for each file it
could not look into, then a last line with the counts. The lines start with
these words:

- `passed:` The test caught at least one planted bug. The line says how many
  it caught and how many it reaches.
- `refused:` The test reached planted bugs and caught none. The line names
  the test, how many bugs it reached, and `gate.txt`, which lists them.
- `not judged:` The gate has nothing to say about the test, and the line
  gives the reason. The reasons are these: the test reaches no planted bug;
  it reaches bugs but none has a run that counted and ran it; it was red
  with no bug in the mapping run; or the run holds no test from the file. A
  bug's run ran a test when one of its parts started it ("Its limits" says
  what a part is), so a bug whose run never got to the test is left out for
  it, and the line says how many were. A test in
  `hydra_uitest` is in that last group, because the mutation build builds
  only `hydra_tests`. A test the gate did not judge never reads `passed:`.
- `unchanged:` The file is a named test file, but the range added no line
  inside any of its tests, so the gate does not judge it.

The last line reads `gate: R refused, P passed, N not judged.` The gate
exits 0 when no test is refused, 1 when any is, and 2 when it cannot read its
inputs.

The gate counts lines the range added. A change that only deletes lines
inside a test adds none, so the gate does not judge it. The reviewer, not
the gate, catches a test weakened by deletion.

A refused test is a failed test, handled the way
`docs/agents/derive-once-review.md`, "For the orchestrator", says.

### Two studies of a finished run

Two more commands read a finished run folder and decide no verdict. Every
bug state, red test, catch and clean time they print is the one the report
already holds. `tools/mutate/studies.h` says what each does.

```
build-cpp\Release\hydra_mutate.exe first-use tools\mutate\first_use_lines.txt build-mutation\runs\<run> <out.md> [--mutants <mutants.json>]
build-cpp\Release\hydra_mutate.exe timeout-split build-mutation\runs\<run> <repo root> --fast-below <seconds>
```

`first-use` reads the copied test lines in `tools/mutate/first_use_lines.txt`
and writes `<out.md>`: each line beside the test it sits in and what the run
says that test caught. A line outside every `TEST_CASE` (in a helper) gets no
test and is marked so. `timeout-split` prints the run's timed-out bugs split
two ways: by the test that was running when the limit stopped them against
the clean-time line `--fast-below` gives, and by whether that test reaches a
shared wait from `tests/wait_util.h`.

### What the report says

`hydra_mutate report` writes three files, and every count in them comes from one
result, so they cannot disagree.

`report.txt` opens with the report's limits. Then it gives the counts, then
the bugs in lists, one bug per line with its file, line and change. The
lists are these. Survivors are bugs some test reaches that no test caught.
Timed-out bugs count as caught but are listed apart. Crashed bugs are ones
where the test program crashed; the line names the test that was running.
A crash or a time-out does not end a bug's run: the runner runs the rest of
its tests in a new part, as "Its limits" says.
Incomplete runs are runs whose files were missing, cut short, stayed locked
by Windows for 10 s after the run, or did not agree with the exit code; they
are not counted either way. Caught bugs are
the ones a test went red on. After those come the bugs no test reaches,
the bugs that were reached but never run because the run stopped first,
the red tests with no cause the run shows, the tests red with no bug in the
mapping run, and the skipped spots with their reasons.

A red test with no cause the run shows is an error, not a catch. It means a
test failed in a bug's run although nothing in that process ran the bug
before or during it.

`bugs.txt` has one entry per bug run. It gives the verdict, the seconds the
run took, and every test that caught the bug, with the check lines that
failed. A run of more than one part also gets a line for each later part,
with the test it started from and how it ended, and a line counting the
tests no part started. A test can catch a bug it does not reach itself, "through state an
earlier test left". That happens when an earlier test in the same process
ran the bug and left something behind that the later test reads, such as the
corpus cache in `tests/corpus_util.h`. `sort_red_tests` in `tools/mutate/score.h` decides
which kind of catch each red test is.

`tests.txt` has one line per test: how many bugs it caught and how many it
reaches. The tests that caught no bug come first.

### Its limits

Each verdict comes from one run of its bug. So the report says "caught in
its run" or "survived its run" (`state_words()` in `tools/mutate/report.h`). A survivor is
not run again. A bug in threaded code, or one that reads past the end of
memory, may land either way in another run, because the result then depends
on thread timing or on what memory held.

A run that passes its time limit is stopped and counts as caught. The limit
is the run's own clean time plus 5 seconds, the rule the user chose ("own
time plus 5s"). Its one home is `test_timeout_seconds` in `tools/mutate/score.h`. A bug
run's clean time is how long the tests it runs took with every bug off.
The mapping run runs with doctest's `--duration=true`, so its console
output gives each test's own time, and `clean_seconds` adds up the times of
the tests in the bug's files. A bug that runs every file uses the whole
mapping run's time. Each bug's json holds its `clean_seconds` and
`time_limit_seconds` for its first part, and `summary.json` gives the rule
and the lowest and highest limit of the first parts (a later part has its
own, in its entry of the bug's `later_parts`).

The clean times come from the mapping run, one process alone, but bug runs
go side by side, and a test runs slower when others share the machine. On
the 81 bugs of `src/app/analysis.cpp` and `src/app/allocator.cpp`, runs
that finished took a median 14% and at most 62% longer than their clean
time with 8 side by side, and 6% and 30% with 4. The slowdown grows with a
run's length and the 5 seconds do not, so a run with long test files can
pass its limit only because of the load. Bug 14 did: caught in 31.9 s
alone, against a limit of about 34 s, it timed out at 34.6 s with 8 side
by side and at 34.0 s with 4. A survivor with long test files can be
counted as caught the same way. The user chose to keep the default width
and accept this ("Keep 8, accept it"); `--processes 1` is the run with no
such slowdown.

A crash counts as caught too. `find_crash` in `tools/mutate/score.h` says what proves a
crash. The test the program died in is sorted by `sort_red_tests` like any
other red test, so it is credited the same way a test that failed would be.

A crash or a time-out stops the process, but not the bug's run. The runner
starts a fresh `hydra_tests` with the same bug on, from the test after the
last one the stopped process started, and does so again until every test of
the bug's files has run. Each process is one part of the bug's run.
`next_part_start` in `tools/mutate/score.h` decides whether another part
follows and where it starts. A later part's time limit is the clean time of
the tests it runs, plus the same 5 seconds. The bug keeps its first part's
state, so a crashed bug is still a crashed bug, and its red tests come from
every part. When no part can follow, for example after a part that started
no test, the tests after it never ran with that bug on. The bug's json
lists them as `never_ran`, and the gate does not count the bug for them.
`part_file_stem` in `tools/mutate/score.h` names each later part's files
in the `bugs` folder.

`resume` checks every part of a kept bug. A run folder written before parts
existed can hold bug jsons the current rules no longer give, such as a
crashed bug's, which now lists the tests that never ran. `resume` refuses
such a folder and asks you to run `rescore` on it first.

A test that caught nothing has shown no way to fail against these bugs.
That is a question to look at, not proof the test is empty. A check that
sits after an earlier failing `REQUIRE` in the same test may never have run.
And no tool can say whether a survivor is an equivalent bug, one that changes
nothing a user could see.

## Fuzzing the file parsers

A fuzzer feeds a parser random bytes, keeps the inputs that reach new code,
and mutates those. Hydra has one libFuzzer exe per kind of file it reads. The
list is `kTargets` in `tests/fuzz/harness.h`, which also holds the one body
every exe runs. A file the parser turns away with an exception is fine. A
crash, an AddressSanitizer report or a hang is a bug.

Build them with the `fuzz` preset, which sits on the AddressSanitizer build,
and write the seed folders (the checked-in files each fuzzer starts from).
`tools\fuzz_seeds.ps1` needs a built `hydra_tests`, which does the writing;
its header says why.

```
.\build_cpp.ps1 -Preset fuzz -Target hydra_fuzz
.\build_cpp.ps1 -Target hydra_tests
.\tools\fuzz_seeds.ps1
```

Run one target from a Visual Studio developer shell, for as long as you like.
The first folder is the corpus the fuzzer grows; the second holds the seeds.
The `.chart` target also takes a dictionary of the reader's keywords. Add the
`-timeout` and `-rss_limit_mb` limits `tools\fuzz_run.ps1` holds, so a hang
or a memory blowup stops the run the same way it does in the workflows. That
script can also do the run for you; its header shows how.

```
mkdir corpus\chart
.\build-fuzz\Release\fuzz_chart.exe corpus\chart build-fuzz\seeds\chart -dict=tests\fuzz\chart.dict -max_total_time=3600
```

The progress lines count coverage as `ft:` (features), not the `cov:` that
clang's libFuzzer prints. A rising `ft:` means the fuzzer is still finding new
code. On a finding it stops and writes `crash-<hash>` (or `timeout-`,
`oom-`) in the current folder; `-artifact_prefix=<folder>\` puts it elsewhere.

A finding becomes a permanent test by copying the file into
`testdata/fuzz/<target>/`, where `tests/test_fuzz_regressions.cpp` replays it
(see `testdata/fuzz/README.md`). Check it in with the parser fix, never
before, or the suite goes red. `.github/workflows/fuzz.yml` runs every target
for a fixed time once a week and uploads any finding as an artifact.

The weekly run also saves every input it kept, which the test suite never
sees. So CI replays them: the `fuzz-replay` job in `.github/workflows/ci.yml`
runs on every push and pull request. It builds the fuzz exes, restores the
newest combined corpus that fuzz.yml's `corpus-all` job saved, and runs each
input once, with no mutation, together with `testdata/fuzz`. A saved input
that now crashes, hangs or blows up memory fails the job within minutes, and
the input is uploaded as `fuzz-replay-crashes`. Before the first weekly run
saves a combined corpus, or where a pull request cannot read the cache, the
job replays `testdata/fuzz` alone and says so in a notice. To replay on your
own machine, run `tools\fuzz_run.ps1 -Mode replay` from a developer shell; its
header says how it finds the targets.

## Continuous integration

GitHub builds Hydra and runs its tests on every push to `main` and on every
pull request into `main`. The workflow is `.github/workflows/ci.yml`. It is a
backstop: the local hooks still gate commits first, and CI catches a commit
that went around them.

The jobs run on GitHub's Windows Server 2025 image with Visual Studio 2026,
the same generator the default CMake preset names. They build with
`build_cpp.ps1`, exactly as above, so a compiler warning fails the run. The
main job builds and runs `hydra_tests`. A second job, "GUI tests", builds
`hydra_uitest` and runs the headless GUI tests on its own machine at the same
time, so the run takes as long as the slower of the two, not both added up.
Both jobs also run once a night, from a cold build.

CI runs no AddressSanitizer build of the tests. Only the fuzz exes are built
with it, in the weekly fuzz run and the `fuzz-replay` job (see "Fuzzing the
file parsers" above). To check a change to memory-heavy code under ASan, run
"The AddressSanitizer build" above on your own machine.

Once a night, and when someone starts the workflow by hand, a `coverage` job
builds the tests with the `coverage-ninja` preset (the `coverage` build again,
through Ninja and the sccache compiler cache) and writes the coverage report
(see "The coverage report" above). It never fails a run over a low number. It
skips pushes because it repeats the whole build and both test sets. Its proving
run (run 38083092803, on 2026-10-10) took 11.5 minutes, before the cache. The
cache changes the build step's time. With an empty cache the step took
11 min 17 s (run 40503369133: 487 compiles, all misses). With a full cache it
took 70 s (run 40505915081: 485 hits, 2 misses), and the whole job 5 min 55 s.
The build step before the cache took 7 min 17 s (run 40313402500). The cold
run's coverage report matches the old build's: 158 files, 44,746 coverable lines,
84%.

The `coverage` job keeps its sccache cache in GitHub's own cache storage, and
that storage is sometimes briefly down. Run 43231044457 failed that way: the
storage answered "503 ServerBusy", the sccache server would not start, and the
build stopped. So the job starts the server with `tools\sccache_start.ps1`
before it builds. When
GitHub's cache does not answer, the script starts the server with a local
cache instead and puts a warning on the run. The build is then as slow as a
cold one, but it does not fail. In the same way, the fuzz jobs in
`.github/workflows/fuzz.yml` fetch their seeds a second time, 30 s later, when
the first fetch fails (run 42656444749 lost both fuzz jobs to one dropped
connection).

Another job, `tool-tests`, runs the tool tests above with no C++ build.
The main job and the coverage job
check out the whole history, because the precheck self-test in `hydra_tests` checks two real
commit ranges and skips them in a shallow clone.

The main job and the GUI tests job build on a saved build folder, so a push
recompiles only what it changed. Only the main job saves it: after its build,
a push to `main` or a manual run saves
`build-cpp` in GitHub's cache, and each branch keeps only its two newest
saved folders. Pushes and pull requests restore the newest one, then
`tools/ci_build_folder.ps1` decides whether the build can use it. That script
owns the rules and prints which way it went. In short, the build starts cold
(from nothing) when there is no saved folder, when the saved folder's commit
is not an ancestor of the one being built, or when a build file changed since
then; the script lists the build files. A new runner image also starts cold.
The nightly run always builds cold, so a broken build that a saved folder hid
shows up within a day. A run started by hand is cold too, unless you turn on its
`warm` input: tick it under "Run workflow" on the Actions tab, or run
`gh workflow run ci.yml --ref <branch> -f warm=true`. Leave it off for a cold
check of any branch.

One slice of the tests is left out on GitHub: the one that opens the real
sound output, because hosted runners have no audio device. `tests/shards.txt`
marks which slice that is. Run it locally.

Every run on `main` finishes. A newer push to `main` never cancels the run
before it, so a red run names the push that broke it. On a pull request or any
other branch, a newer push cancels the run it replaces.

## Releasing

Hydra's updater only runs an installer that was signed with the project's
private key. The check is `app::verify_update` in `src/app/update_verify.cpp`,
against the public key in `src/app/update_key.h`. So every release is built,
signed, uploaded as a draft and then published, in that order. Those are the
last steps of a release; "Every release: the order" below gives every step
from the first.

### The version rule

This section keeps the updater's design rules from its plan,
`docs/superpowers/plans/2026-10-22-auto-updater.md` (removed; `git show 444631e6:docs/superpowers/plans/2026-10-22-auto-updater.md`),
and the user's ruling on the installer. The calls the user approved are D259
and D260; "Update check" in CONTEXT.md names the owner of each question.

Which version is newer. A version is three whole numbers, with a leading `v`
allowed; anything else is no version. `parse_version` in
`src/core/app_version.h` reads both the release's tag and the running app's
version, so the two are read the same way. "Newer" means strictly greater, so
an equal or older release is never offered, which rules out a rollback. That
header is the only place two versions are compared.

Where the running version comes from. `running_version()` in
`src/core/app_version.cpp` is the one reader of the build's version text,
`HYDRA_VERSION`. `CMakeLists.txt` hands that definition to two files only, as
a source-file property: `app_version.cpp` and `tests/test_update_release.cpp`,
whose check compares the two. Every other file, the HTTP User-Agent in
`src/net/http.cpp` included, asks `running_version()`. So a version bump
changes the compile command of those two files, and every other file keeps
the compile command it had. The single-owner rule "Which file reads the
build's version text?" in `tests/single_owner/rules/core.json` fails if a
third file names the macro.

When an update is refused. Hydra never runs a downloaded installer unless a
signature made with the project's private key checks out against the public
key built into Hydra. GitHub's own SHA-256 digest is checked too, but it guards
only against a broken download, not a hijacked account. The signature is ECDSA
on the P-256 curve with SHA-256, checked through Windows' bcrypt, because
Windows' crypto API has no Ed25519 (D259). What is signed is the installer's
SHA-256 hash. The `.sig` asset is the 64 raw bytes of the signature in the IEEE
P1363 form (`r` then `s`): `tools/release_sign.ps1` makes it with .NET's
`SignHash`, and `BCryptVerifySignature` in `src/app/update_verify.cpp` reads it
unchanged. The public key is 64 bytes, in `src/app/update_key.h`. The release reading
(`src/app/update_release.h`) refuses a release that lacks exactly one
installer asset, exactly one `.sig` asset, a `sha256:` digest or a tag that
parses. The download refuses a body larger than the asset's stated size. The
verifier (`verify_update` in `src/app/update_verify.h`) refuses a digest that
does not match or a signature that does not verify. Every refusal is one error
kind, `UpdateUnverified`, shows one sentence (D259 call 9) and deletes the
download. Hydra never installs anyway.

How Hydra starts the installer. Inno Setup relaunches Hydra as the original
user only when Setup raised its own permission prompt; started already
elevated, it would relaunch Hydra as administrator. The user ruled on
2026-10-22: "Use the recommended fix: start the installer normally, Inno asks
for admin, Hydra stays open until the installer closes it, and a declined
prompt keeps Hydra running with decision 10's message." So Hydra starts the
installer with the plain open verb, never `runas`, keeps its process handle,
and lets the installer close it through Windows Restart Manager. If the
installer's process ends while Hydra still runs, the update did not happen.
The launch line in `installer/hydra.iss` has no `skipifsilent`, so a silent
install relaunches Hydra too; that file's design notes say why the verb must
stay open.

### Once: make the signing key

Run the key generator once, on the PC you release from:

```
pwsh -NoProfile -File tools\release_keygen.ps1
```

It writes the private key to `%USERPROFILE%\.hydra-release\update-signing.xml`.
The file is locked to your Windows account with DPAPI (Windows' per-user
encryption), so it is useless on another account or PC. It never goes in the
repo or in CI, and the script refuses to write it inside the repo. Back the
file up in your password store straight away.

The script also prints the public key as a C++ array. That array is already in
`kUpdatePublicKey` in `src/app/update_key.h`. The test "the shipped update key
is not the test key" in `tests/test_update_verify.cpp` fails if the test key
ever lands there, so a release can't go out with it.

If the key is ever lost, make a new one the same way and paste its array over
the old one in `update_key.h`. Installed copies only
trust the old key, so the first release with the new key can't update them:
players have to download and install that one release by hand.

### Every release: the order

A release runs these steps in this order. Each step names the page or section
that owns its detail; open it when you reach the step. This list holds no
command of its own.

1. Push main to origin. The user's words: "did you push main first? because
   thats a pretty important step" (card `docs/sessions/2026-11-21-02ed5228.md`).
   The reason: the draft step below creates the release with `--target main`.
   The `gh release create` manual says a missing tag "will automatically get
   created from the latest state of the default branch", and that `--target`
   points that to a different branch or commit
   (https://cli.github.com/manual/gh_release_create). The tag is made on
   GitHub, so it holds what GitHub has on main; local commits not yet pushed
   are not in it.
2. Cut a release branch in its own worktree, as "For the orchestrator" in
   `docs/agents/derive-once-review.md` says.
3. On that branch, change only the version number on the `project(...)` line
   of the root `CMakeLists.txt`. "The merge test picker" above says why only
   the number changes: a bump alone does not send the merge to the whole suite.
4. On that branch, write `docs/releases/release-<version>-notes.md`, folding in
   the lines gathered in `docs/releases/release-next-notes.md`. The style is
   "Release notes" in `docs/agents/public-doc-style.md`.
5. On that branch, retake the screenshots: "Every release: refresh the
   screenshots" below.
6. One fresh reviewer reads the branch: "What is gated" in
   `docs/agents/doc-review.md`, and "For the orchestrator" in
   `docs/agents/derive-once-review.md`.
7. Build the branch, run the tests the precheck prints, and merge: rule 1 in
   `docs/agents/agent-rules.md`, and "For the orchestrator".
8. Push main again, so GitHub's main holds the bump before the draft step
   makes the tag (the reason under step 1).
9. Run the live update test, then build and sign: "Every release: build and
   sign" below. The installer's build pass is asked for with the `ship`
   preset: "Building under Claude Code" above.
10. Draft, then publish: "Every release: upload as a draft, then publish"
    below.

Steps 7 to 10 follow how the 3.3.0 release was done (card
`docs/sessions/2026-11-25-a3088285.md`): merge, then build and sign, then
publish. That is practice, not a rule any page states.

### Every release: refresh the screenshots

The pictures in `docs/images/` are taken from the test charts by one command,
`pwsh -NoProfile -File tools\doc_shots.ps1`. Run it before each release, read
the pictures it saves, and commit the changed ones on a branch for review like
any other change. `docs/agents/doc-screenshots.md` explains the command, the
shot list and the size limits.

### Every release: build and sign

Before the build, the main session runs the live update test:
`build-cpp\Release\hydra_tests.exe "-sf=*test_update_live*" --no-skip`. It
asks the real GitHub for the latest release through Hydra's own network code,
and checks that the reply still parses and names an installer and a signature.
It makes one request and downloads no installer. An ordinary run of
`hydra_tests.exe` skips it, so it runs only when named with `--no-skip`. If it
fails, its output gives the job's own message; find out why before you build.

```
.\installer\build_installer.ps1 -Sign
```

This builds `build-cpp\installer\HydraDeluxe-<version>-setup.exe` and then signs
it, writing `HydraDeluxe-<version>-setup.exe.sig` (64 bytes) beside it. The
signing step is `tools\release_sign.ps1`, which you can also run by hand:

```
pwsh -NoProfile -File tools\release_sign.ps1 -Installer build-cpp\installer\HydraDeluxe-<version>-setup.exe
```

It checks the new signature before it finishes and prints the public key it
signed with; that key must match `src/app/update_key.h`.

### Every release: upload as a draft, then publish

Create the release as a draft with both files, then publish it. Under Claude
Code both steps go through `C:\Users\Patrick\.claude\gates\publish.ps1`, from
the PowerShell tool; raw `gh release create` and `gh release edit` are
refused, and the gates README (`C:\Users\Patrick\.claude\gates\README.md`)
says why. `<notes>` is the reviewed `docs\releases\release-<version>-notes.md`.

```
& C:\Users\Patrick\.claude\gates\publish.ps1 -Kind release -Target v<version> -Title v<version> -BodyFile <notes> -GhArgs '--draft','--target','main','build-cpp\installer\HydraDeluxe-<version>-setup.exe','build-cpp\installer\HydraDeluxe-<version>-setup.exe.sig'
& C:\Users\Patrick\.claude\gates\publish.ps1 -Kind release-edit -Target v<version> -BodyFile <notes> -GhArgs '--draft=false'
```

From your own terminal, outside Claude Code, the plain `gh` commands do the
same: `gh release create v<version> --draft <setup.exe> <setup.exe.sig>
--notes-file <notes>`, then `gh release edit v<version> --draft=false`.

The draft step matters. Hydra asks GitHub for the latest published release,
and a draft is never that. Publishing only after both files are attached means
no player's Hydra ever sees a release with the signature missing. A release
without its `.sig` is refused, not installed.

`tools\test_release_sign.ps1` checks that the signing script and the C++
verifier agree on the signature format, using the committed test key in
`testdata/update/`. Run it after any change to either script.

## Other developer notes in this folder

`adr/` records design decisions. `agents/` holds instructions for coding
agents. `audit/`, `handoffs/` and `superpowers/` are working notes, plans and
specs from past changes. `srb-format.md` and
`cap-clamped-squeeze-frontend-anchor.md` are technical write-ups. None of these
are needed to use the app.
