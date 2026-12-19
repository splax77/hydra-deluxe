# GUI testing: drive the real UI by label, read back text

Hydra's UI is Dear ImGui. The Dear ImGui Test Engine (vendored at `third_party/imgui_test_engine`) can find a widget by its label, click it, type into it, and read what is on screen. `hydra_uitest` runs the whole UI with no window on a software GPU, so the main session can verify a GUI change in about a second and get **plain text** back — not screenshots.

## Which check a GUI change needs

One rule covers every GUI check. It has four cases, and each case names what the check is for.

1. **Behaviour and text.** `hydra_uitest`, or the `hydra` MCP server that drives the same engine, answers it. It takes the place of launching `Hydra.exe` and taking screenshots. The user asked for it because "repeatedly taking screenshots is very inefficient".
2. **What the user sees.** A layout, a width, spacing, alignment, or what the screen does when a song opens or closes. Here the headless check is not enough. Before merge the change is also seen in the real dev app, with the user's `hydra_ui.ini` and a copy of their database, and the captures are shown to the user. A headless run starts from a fresh settings file on the test charts, so it misses saved table state, real text lengths and real DPI. This case exists because a column-width rule passed every headless test and then squeezed every column of the user's real Library. The user's words: "did you never once do a UI test?". If the user says to merge before this check is done, say plainly that it is still owed.
3. **How a report or other analysis-backed view draws.** Run the real app on `testdata/input`, never a whole-library analysis. Drawing looks the same with a few rows as with the whole library. A copy of the user's database is for the Library view only, never for starting an analysis. The user's words (2026-10-14): "you dont need a full library run to check the rendering".
4. **What the Preview plays, and when.** A change to what the Preview plays, or to when it plays, is checked in window mode, with `hydra_audio_level`. Open a song in the window, press play, call `hydra_audio_level(2)` and require a peak above 0. Press pause, call it again and require 0. The other three cases cannot answer this. `hydra_uitest` and headless mode open no sound device, so the Preview there is always silent. A screenshot cannot hear. The user's words (2026-11-27): "audio should never fail silently".

"Seeing it in the real app" below says how to set up cases 2 and 3. "Live mode and the MCP server" says how to run case 4.

## Build and run

The main session builds and runs these; an agent does neither (agent rule 14). `docs/development.md`, "Building under Claude Code", says how to build.

```bash
.\build_cpp.ps1 -Target hydra_uitest
```

```bash
.\build-cpp\Release\hydra_uitest.exe --all
```

Agents do not run `hydra_uitest` at all. The main session does not pick a change's GUI tests by hand. `hydra_precheck --tests` names them, on its `uitest:` line for `hydra_uitest` and its `pb_uitest:` line for `hydra_pathbuilder_uitest`, and `tools\test_round.ps1` runs both lines as printed; `docs/agents/agent-rules.md`, rule 1, says which tests a merge runs.

| Command | What it does |
|---|---|
| `hydra_uitest --all` | run every checked-in test, each in its own process |
| `hydra_uitest --test scan` | run one test, in this process; give `--test` more than once and each test gets its own process |
| `--jobs <n>` | how many test processes run at once (default: `kDefaultJobs` in `tests/ui/uitest_engine.h`) |
| `hydra_uitest --list` | list the tests |
| `hydra_uitest --script file.txt` | run a command file (see below) |
| `hydra_uitest --live --pipe <name>` | take commands one at a time from the named pipe `<name>` (see "Live mode and the MCP server"; `run_live` in `tests/ui/uitest_live.cpp` decides when it ends). The two flags go together, and `--live` runs alone |
| `--keep-temp` | keep the scratch folder (DB, INI) and print its path |
| `--shots <dir>` | where `screenshot` files go (default: the scratch folder) |
| `--db <file>` | start each test from a copy of this database instead of an empty one (the file itself is never opened). A missing file is an error. Close Hydra first: a database it has open is not a clean copy |
| `--ini <file>` | start each test from a copy of this settings file instead of the scratch settings. A missing file is an error. Copied the same way as `--db` |
| `--stagetour-db <file>`, `--stagetour-ini <file>` | start Stage Tour's own database and settings from a copy of these, instead of absent. A missing file is an error. Copied the same way as `--db`. `uitest::kSeedFlags` in `tests/ui/uitest_harness.h` is the one list of seed flags |

Output is `[PASS]`/`[FAIL]` per test. A failed test prints the engine's log. The log names the check that failed, as a file and line under `tests/ui/` (like uitest_library.cpp:120), and every action before it. A run of more than one test ends with an `N of M passed` line. The exit code is 0 only when everything passed. `ctest` runs `--all` too, so ctest, CI and a run by hand all mean the same thing.

**One run mode.** A run of more than one test gives each test its own `hydra_uitest --test <name>` process, at most `--jobs` at once. `run_in_processes` in `tests/ui/uitest_engine.cpp` does this for both GUI runners, so the Path Builder's runner (below) runs a set of tests the same way. Each process has its own scratch folder and a fresh ImGui context, so no test sees another's leftovers, and the order the tests run in does not matter. The results print in registration order. A single `--test`, or a `--script`, runs in the one process instead: a script needs the test engine in that process, and one test is the debugging case. A script runs only on its own, never beside other tests. `hydra_uitest --list` prints the current tests. The full suite took about 90 s at the default job count, measured on 2026-10-10 at commit 4c037634 over 1 run, on a machine whose CPU other builds held at 100%; a quiet machine will be faster.

The 98 test charts analyze in a blink: a whole-library batch can start and finish between two frames. So a test that looks at a running batch (the strip, Pause, Stop, the settings lock) makes a `BatchGate` before it starts the batch. The gate holds each chart until the test lets it through with `allow(n)`, and `started()` says how many charts have reached it. The run is then provably still going when the test looks, however busy the machine is. The gate runs the batch on one worker unless given a count: `BatchGate gate(3)` runs three, so three charts sit at the gate at once (`batch-strip-workers` tests the strip that way).

Each test starts from scratch: a temp folder with a settings INI (song folder = `testdata/input`, 98 charts; "open report automatically" off; search depth 2) and an empty DB. No sound card is touched. A test run in the real window is the one exception: attached mode and window mode (both below) keep the real sound device, so a sound check runs in window mode (case 4 at the top). The tests have no network: any fetch, such as the dmleaderboards picker's, fails with `hydra_uitest has no network`. No fake server stands in, because a made-up reply says nothing about real data. So no headless test opens the dmleaderboards picker or comparison. The picker's name filter, picking a player, the remembered player and "Compare another player..." have no GUI test; only the real window (below) shows them against the live server. The Compare button's greyed-out states are still tested (`compare-disabled`, `note-shuffle-switch`, `legacy-fills`). A test that does trigger a fetch sees the picker's failed state, not a harness failure, so a new test must not rely on a fetch. The reports live in memory and write no file. The seams are `audio::set_headless`, `net::set_fetcher`, and `app::set_path_overrides`.

The runner draws at the size of a maximized Hydra window on the computer that runs it, read from that computer's screen when the runner starts (`maximized_client_size` in `src/ui/win32_window.h` says how). The Path Builder's runner and the MCP server's headless mode draw at that size too. So a run on a computer with another screen draws a frame of another size. A layout check therefore compares widgets with each other, with the app's own minimum widths, or with the frame's size read while the test runs, never with a fixed number. GitHub's Windows machine starts with a 1024 x 768 desktop, so its CI jobs run `tools/ci_set_screen.ps1` first, which sets it to 1920 x 1080. A test never lays the program out wider than the frame: the render target keeps its size.

## Command files (no rebuild)

A command file is one verb per line. Example:

```
wait-idle
click Scan library
wait-idle
state
type **/##search | Burnout
wait 0.2
click **/Burnout
timeout 300
wait-idle
click **/##DetailsTabs/Stars
wait 0.2
text
dump Hydra
screenshot stars.png
```

| Verb | Meaning |
|---|---|
| `window <ref>` | set the window the following refs are relative to (default `//Hydra`) |
| `click <ref>` | click a widget |
| `check <ref>` / `uncheck <ref>` | set a checkbox |
| `type <ref> \| <text>` | put text into an input. The text is everything after the first ` \| `, kept exactly, spaces included. A line that ends in a bare ` \|` types nothing, which clears the field |
| `open <title>` | open a song: type the title into `**/##search`, then open the row whose title is exactly `<title>` (`open_titled_reason` in `tests/ui/uitest_harness.cpp`). When no shown row has that title, it refuses and says what the search shows. It waits for the song's tabs to settle for at most the timeout in force (the `timeout` verb); past that it refuses with `opened "<title>", but its analysis was still running after N s; use wait-idle`, and the song stays open. The ref goes back to `//Hydra` afterwards |
| `key <keys>` | press a key or a chord, such as `Escape`, `Enter`, `Down`, `Ctrl+W` or `Ctrl+Shift+Tab`. The names it knows are in `key_named` and `parse_chord` in `tests/ui/uitest_commands.cpp`; an unknown name fails |
| `wait <seconds>` | let frames run |
| `wait-idle` | wait until every background job has finished; `AppState::any_job_running` says which ones count |
| `wait-text <substring>` | wait until the text appears on screen |
| `expect-text <substring>` / `expect-not-text <substring>` | assert on screen text now |
| `text [\| <substring>]` | print everything on screen as text. After a bar, only the lines holding the substring, or a line saying none did |
| `state` | print the key app state (library count, rows, selection, jobs, preview, status, and the store line: `store=opening`, `store=ready` or `store=failed`) |
| `dump [<window>] [\| <substring>]` | print the widget tree of every window whose name holds `<window>`, child windows included, at every depth; each item is listed under its own window: label, id, rect, checked/disabled/opened/inputable. No window means every window. After a bar, only the item lines holding the substring, each under its window's line |
| `rect <ref>` | print one widget's line, in the dump's shape. A ref that finds nothing fails |
| `screenshot <file.png> [\| <ref>]` | save the frame, and print `screenshot: <path>`. After a bar, save only that window's or widget's rectangle, clamped to the frame: the ref is tried as a window first, then as a widget, such as `screenshot report.png \| //###pathreport`. A ref that finds neither fails with `screenshot found no window or item "<ref>"` |
| `timeout <seconds>` | change the wait-text / wait-idle limit (default: `CommandSession::timeout` in `tests/ui/uitest_commands.h`) |
| `reset` | a fresh app on a fresh scratch library, with the ref back on `//Hydra`. With `--db` or `--ini`, the seeds are copied again. In a command file it waits for the library to open. In live mode the window keeps drawing while the library opens, and the wait is capped by the timeout in force: past it, the reply is `the library was still opening after N s; use wait-idle`, and the open goes on |
| `quit` | end the run here. In a script that is a pass |
| `#` | comment |

`timeout` and `wait` take a plain number of seconds, 0 or more, and nothing else. What counts as a plain number is `hydra::parse_finite_number`'s rule (`src/platform/core/strutil.h`). So `timeout 90s`, `wait abc` and a bare `wait` fail, naming what they were given.

A bar with nothing after it (a line ending in ` |`) is the same as a bar with empty text. So `text |` and `dump Hydra |` filter on nothing and keep every line. `split_bar` in `tests/ui/uitest_commands.cpp` is the one place a line is split at its bar.

Lines print as they run. A failed engine action, like a click that finds nothing, prints `!! failed at line N: <line>`. A line the interpreter itself refuses (an unknown verb or key, a bad number, an `expect-text` that does not hold, a `rect` that finds nothing, a wait that ran out) fails the test, and its log names the line as `line N: <reason>`. The script stops at the first failure.

Three guards keep the commands from scrolling the library or picking the wrong widget. The first two sit in front of `click`, `check`, `uncheck` and `type`; `item_ref` in `tests/ui/uitest_commands.cpp` owns both. First, a lookup of a library row's title is refused while the search box is empty, because finding a row that is not drawn makes the test engine scroll the whole library; use `open <title>` instead, or type into `**/##search` first. An absolute ref (one that starts with `/`) whose last label is a row's title is refused the same way. A widget outside the library that is drawn with the same label (a button that shares a song's title) is not refused. Second, a bare label that finds nothing in the current window is tried once more as `**/<label>`, and the reply starts with `used ref **/<label>` so you learn the path that works. The test engine keeps only the last widget a `**/` lookup matches, so the guard counts the drawn widgets under the current window with that label first (`drawn_items_labelled`, the gather `dump` walks) and refuses the retry when two or more carry it, naming them. A ref of several labels is not counted; the engine matches its whole path. Third, the `key` verb refuses a key that pages a list or jumps to its end, such as `PageDown` or `End`, while the library has the focus and the search box is empty, because it would scroll the whole library. The keys are `kPageKeys` and the check is `library_key_refusal`, both in `tests/ui/uitest_commands.cpp`. The same key in another window, or after a search, goes through, and so do `Up` and `Down`, which move one row. No guard here can stop a shell script that sends wheel or key messages to Hydra's window from outside the command channel. That is a shell command, and no hook reads shell text, so the rule against scrolling the library without the user's yes is the only thing that binds there.

Clicking a song starts its analysis (D87 item 1), and `wait-idle` waits for it. There is no `Done!` flash, so the tabs show as soon as it finishes. A tab click still needs a frame or two before its text shows.

## Refs (how to name a widget)

- A bare label is looked up in the current window: `Scan library`.
- `//Window/Label` is absolute: `//Analyze library/Start analyzing`.
- `**/Label` searches every child window too. Most of the screen now lives in child windows (the library, the song panel, the scan and batch strips), so use it for anything below the toolbar: `**/##search`, `**/Try again`, `**/Expand all`, `**/Pause`.
- `##id` labels work as written: `**/##spcap`, `**/##DetailsTabs/Preview`, `**/##scrub`.
- `###` labels are addressed by the part after `###`: DM picker rows are `**/###<discord id>`.
- Library rows: `**/<title>`; escape `/` and `#` in the title with a backslash.
- Child window names are mangled (`Hydra/##songpanel_BBB91B00`), so a C++ test points at one with `ctx->WindowInfo("//Hydra/##songpanel").Window`, the way `set_panel_ref` does.

## Label cheat-sheet

These are the labels the merged app draws. Every GUI test finds widgets by them. The `...` is three ASCII dots.

| Area | Labels |
|---|---|
| Version bar, child `##versionbar` (first in window `Hydra`, above the toolbar) | the name text `Hydra Deluxe <version>` (from `named_version`), which has no click and no hover; then the status from `version_bar_status`: `Up to date`, `Checking for updates...`, `Hydra couldn't check for updates when it started.` with the reason, `Hydra Deluxe <new> is available.` (with `Skipped.` after a skip), or `Only the installed copy of Hydra Deluxe checks for updates.`. Update buttons, by label: `Update##update`, `Skip this version`, `Later`, `Cancel##update` while downloading, `OK##update` on the `Updated to Hydra Deluxe <version>.` note |
| Toolbar (window `Hydra`) | `Manage folders... (N)`, `Scan library`, `Analyze library...`, or `Analyze shown (N)...` while the search or a status chip narrows the table (N is the heading's count, `analyze_shown_label`), `Compare with dmleaderboards...`, `Open path report` / `Building path report...` |
| Status line | a problem stays until `X##dismissstatus` |
| Analysis settings button (window `Hydra`) and its column | The button is `###analysissettings`, the first item on the toolbar; its text is `Analysis settings: <changes>`, made by `settings_button_label` (`src/ui/library_dialogs.cpp`). Clicking it opens the panel as a column: the child window `//Hydra/##settingscolumn`, on the left edge under the button, with the library and the song panel to its right. A second click on the button folds it; `Escape` does not. The column is a child of `Hydra`, not a popup, so a control in it is reached the way the library's are, with `**/<label>`. The `**/` is needed because the controls sit in tables. Each group's table has five columns, the same in all three groups: the checkbox, the setting's name, its `(?)`, the control (a number box or the Difficulty list), and the unit (`bars`, `ms`, `%`, or Score range's scores/points list). A row leaves empty the columns it has nothing for, and the checkboxes have no visible label. Combo `##difficulty`, checkboxes `##prodrums`, `##bass2x` and `##noteshuffle`, input `##spcap`, checkbox `##legacyfills`, inputs `##earlyfillwindow` and `##songspeed`, input `##depthvalue`, combo `##depthmode`, checkbox `##mslimit`, input `##mslimitvalue`, checkbox `##safepaths`. A `**/` ref can't find a combo, because the test engine files combos with an empty label; find one through a checkbox in its group with `settings_control`. The helpers in `tests/ui/uitest_harness.h` do all this: `open_settings_panel`, `settings_control`, `settings_combo_pick` and `close_settings_panel`, which folds the column with the button. Nothing needs closing before the next click: the column covers no other window and stays open through other clicks. Whether it is open is saved in `hydra_ui.ini`, and `reset_app` saves it folded, so every test starts with the column folded. A list the form opens, such as `##difficulty`, is still a popup, and `Escape` closes only that list. Only a batch locks the settings; the label then ends in ` (locked)` and the panel shows `Stop the batch to change these.` (D90 item 2) |
| Library, child `##library` | search input `**/##search`, clear button `X##clearsearch`, chips `All (N)##chipall`, `Not analyzed (N)##chipnew`, `Stale (N)##chipstale`, `Analyzed (N)##chipdone`, table `##librarytable` with columns `Title`, `Artist`, `Album`, `Charter`, `Folder`, `Best path` (an open song hides `Album`, `Charter` and `Folder`). A Best path cell reads `Not analyzed`, `Stale`, or `<score>  <path>`. A search that matches nothing shows `Nothing matches.` in place of the table |
| Song panel, child `##songpanel` | `Open in Path Builder` (left of `Hide library`; greyed when `HydraPathBuilder.exe` is not beside Hydra, which a test steers with `set_sibling_dir_for_test`), `Hide library` / `Show library`, `<##prevsong`, `>##nextsong`, `X##closepanel` (Escape does the same). A click's analysis shows `Analyzing chart...` with `Cancel` once it has run 0.15 s; a cancelled one shows `Analysis cancelled.` with `Try again`; a failed one shows its error with `Continue`. Tab bar `##DetailsTabs` with tabs `Paths`, `Preview`, `Dynamics`, `Stars` |
| Paths tab | path buttons `##path<i>` (0-based), `Expand all` / `Collapse all`, activation rows `##act<i>` (1-based), links `Show in Preview >##showact<i>`, folds `Backend timings##act<i>`, `Multiplier squeeze##mult` (absent when the song has no multiplier squeezes), `Score breakdown##breakdown`, button `Copy path` (flashes `Copied!`), checkbox `Hide backend rows beyond##backendlimit`, input `##backendlimitvalue` |
| Preview tab | text `Showing` beside the combo `##previewpath`, `< Act##prevact`, `Act >##nextact`, transport `-5s`, `< 10 ms`, `Play` / `Pause`, `10 ms >`, `+5s`, sliders `##volume` and `##scrub`. Over the highway, while each is drawn: `##time_box`, `##score_box`, `##drain_box`, `##next_act_box`, `##solo_box` (during a solo and its result) and the gauge `##sp_gauge` |
| Batch confirm, popup `Analyze library` | checkbox found by `###redo` (its words are `Also re-analyze charts that already have a result` in Clone Hero and name songs in Stage Tour, so find it by `###redo`, never by the words), buttons `Start analyzing` and `Cancel` |
| Running batch, child `##batchstrip` | `Pause` / `Resume`, `Stop` |
| Finished batch, child `##batchdone` | `Open report`, `X##dismissdone`, checkbox `Open automatically` |
| Path report window, `###pathreport` (title `Path report — Hydra`) | header `Export to Excel...` and `Refresh` (Ready only; `Export to Excel...` only with rows, and in a headless test the window's callback, never a save dialog) and `Close` (every state); the export's line under the subtitle (`Saved to <path>`, or why the save failed); out-of-date strip `Refresh##outofdate`; search `##search`, combo `##timing` (`All timing tiers` first), checkbox `Optimal paths only`; table `##pathtable`, whose rows are clicked by their row number (`**/1`); when nothing passes, `Clear filters`; while building, `Cancel`; cancelled or failed, `Try again`. `Escape` and `Ctrl+W` close it |
| Comparison window, `###dmreport` (title `dmleaderboards: <player> — Hydra`) | the same frame, `Export to Excel...` and its line included, plus `Compare another player...` in the header (left of `Export to Excel...`) and the failed state; combo `##status` (`All charts` first, then the statuses, like `##status/Not in your library`); table `##dmtable`. A `not in library` row has no click |
| Startup screen (window `Hydra`, drawn instead of everything above until the store is open) | an empty window until the click's progress delay (`kViewProgressDelaySeconds`) has passed. Then a bordered box reads `Opening your library...` with no bar while the file itself opens, then `Reading your charts...` and `Reading your results...`, each over a bar whose overlay reads `charts done / charts total`. An upgrade of an old library file puts two lines above the step line, `Updating your library file for this version of Hydra` and `This happens once. Your charts and results are kept.`, and its step line reads `Updating the results table...` and `Reading saved paths...` over a bar of rows done out of rows total (`12,345 / 38,009`) before the same two library-read lines. `StoreOpenProgress::label()` in `src/ui/library_jobs.cpp` owns the lines. There are no buttons |
| Running scan, a strip under the toolbar | `Cancel` |
| Finished scan, a strip under the toolbar, only when the scan had problems or was cancelled | an X that dismisses it; `dump Hydra` prints its label |
| Other modals | `Song folders` (`Add folder...`, `Scan now`, `Close`); `Compare dmleaderboards user` (`Cancel` while the list loads, `Retry` and `Close` when it fails, then `##dmfilter`, player rows `###<discord id>` and `Close`; picking a player closes the box and opens the comparison window) |

When unsure, `dump Hydra` and read the labels off it. The dump lists items at every depth, so controls inside tables and pushed IDs show too, indented by their depth. It prints whole labels, through a Hydra patch to the test engine (`THIRD_PARTY_NOTICES.txt` lists the patches). Combos print with an empty label; take their `##id` from the source.

## The report windows

The path report and the dmleaderboards comparison are their own windows (ADR 0027). In the app each one is a separate OS window. `hydra_uitest` has no platform backend, so ImGui turns that off by itself and each report window draws inside the main viewport. The test engine finds windows by name across viewports, so the same refs work in both. A report window's name ends in `###pathreport` or `###dmreport`, so its title can change without moving its saved place. A C++ test points at one with `window_named("###pathreport")` and `ctx->SetRef(...)`; a command file can try `window //###pathreport`.

A script can't click `Open path report` in the real window, so a dev build's `Hydra.exe --open-report` opens the path report once, on a plain launch, the first time the toolbar shows that button (`AppState::open_path_report_once_shown`). To close it from a script, post `WM_CLOSE` to the report's own OS window (class `ImGui Platform`, title `Path report — Hydra`): the Win32 backend turns it into ImGui's close request for that window, which runs the same close as its X.

Their tests live in `tests/ui/uitest_report_windows.cpp`, in two groups.

The first group opens the windows on a real report. Its fixture (`real_path_fixture`) scans the corpus, batches its first chart (or the whole corpus, when a test needs many rows), and takes the path window's input from AppState's report through `path_report_input`, with recording callbacks in place of the app's. The comparison side holds no rows, because a real one needs dmleaderboards. The test's own GUI function (`draw_windows`) draws both windows from that input every frame and records what each button hands back. These tests are `report-window-sort`, `report-window-filters`, `report-window-states`, `report-window-keys` and `report-windows-both`. The app's own frame also calls both windows every frame, open or not (`render_main_window`, `src/ui/library_view.cpp`), from AppState's input and state, while the fixture holds its own. Each test starts from a fresh AppState, whose windows are closed, and nothing in these tests opens them, so the app's frame draws neither window over the fixture's.

The second group goes end to end through AppState: the toolbar, the batch strip and the analysis settings, on real batches over the corpus. These are `report-window-open-path`, `report-window-open-analyzes`, `report-window-open-asks`, `report-window-cant-analyze-list`, `report-window-row-click`, `report-window-reopen`, `report-window-hidden-lets-go`, `report-window-reopen-keeps-filters`, `report-window-out-of-date`, `report-window-scan-out-of-date` and `report-window-fresh-state`. `report-window-hidden-lets-go` holds a path report build, hides the window, lets the build land and checks the old result is let go while the window is still hidden (D280). No test in this group fetches dmleaderboards scores, because the GUI tests have no network.

## The Path Builder's tests

The Path Builder has its own headless runner, `hydra_pathbuilder_uitest`, built on the same engine. Its tests live in `tests/pb_ui`. Its flags mean what they mean to `hydra_uitest`, without `--live`, `--db` and `--ini`. `--all` runs every test, `--test <name>` runs one, and `--list` prints the names. A run of more than one test gives each test its own process, at most `--jobs` at once, through the same `run_in_processes`. The main session builds it with `.\build_cpp.ps1 -Target hydra_pathbuilder_uitest`.

| Item | What it is |
|---|---|
| `##fill_<tick>` | a fill on the timeline's "Your activations" row, by its chord tick (`timeline_fill_id`) |
| `##band_<index>` | an activation's band on the same row, by its index from 0 |
| `##timeline` | the rows' own item, which takes the clicks and drags the fills and bands leave |
| `##label_saved`, `##label_activations` | the two row names that show a hover |
| `##scrollbar` | the bar under the rows (`kTimelineScrollbarId`) |
| `##choice_<tick>` | a "Where to activate next" row, by its fill's chord tick |
| `##end_<tick>` | an opened step's ending line, by the ending's deact tick |

These are under `**/`, because the rows and panels sit in child windows; `any_ref` in `tests/pb_ui/pbtest_harness.h` writes the ref.

Which test pins what, for the timeline's moves: `hover-moves-nothing`, `drag-moves-the-clock`, `drag-stays-in-the-window`, `activations-row-never-drags` and `fill-click-moves-clock`. `choose-an-ending` drives the ending lines.

## Watching it run: attached mode

```bash
.\build-cpp\Release\Hydra.exe --uitest scan
```

Runs the same test inside the real window at human speed, with the Test Engine's own panel showing. Accepts a test name, `all`, or a command-file path. Here `all` runs every test one after another in the one window, so a test can see the previous test's leftovers; `hydra_uitest --all` is the run that counts. Results and any `text`/`state`/`dump` output go to `hydra_uitest.log` next to the exe (`--uitest-log <file>` to change); the window stays open afterwards so the end state can be inspected. Attached mode also runs on the scratch library, never on the real `hydra.db` — the tests wipe their DB at start.

Attached mode exists only in dev builds (`build-cpp`). The installer builds with the `ship` preset, which leaves the GUI tests out, so an installed Hydra.exe ignores `--uitest` and `--live`.

## Live mode and the MCP server

A command file runs top to bottom, and you see nothing until it ends. Live mode keeps the app running and takes one command at a time, so Claude can read the screen and then decide what to click next. The commands are the same verbs as a command file, run by the same interpreter.

Claude reaches live mode through the project's MCP server, `hydra`. MCP (Model Context Protocol) is how Claude Code starts a helper program, asks it which tools it has, and sends it each tool call. The server is registered in `.mcp.json` at the repo root. It is the C++ program `hydra_mcp.exe`, built from `tools/hydra_mcp/` (the `hydra_mcp` target in `CMakeLists.txt`; `docs/adr/0034-the-gui-server-is-cpp.md` says why). Each tool call becomes one command line, and each reply comes back as plain text. So Claude clicks, types and reads Hydra by widget label, with no screenshots.

### Setting it up

The server is itself a build: `.mcp.json` starts it through the launcher `tools/hydra_mcp.cmd`, which runs the main checkout's `build-cpp/Release/hydra_mcp.exe`, so the `hydra` tools, `hydra_build_pass` among them, answer only once the main session has built the `hydra_mcp` target there. The launcher never runs that exe in place. It copies the exe, with the mimalloc DLLs beside it, into a fresh folder under `%TEMP%\hydra_mcp` and runs the copy with `--checkout` naming the checkout, so the copy still runs that checkout's exes and writes its records. Windows will not let a build replace an exe that is running, so a server run in place would make every build of the main checkout fail while a session is open; with the copy, a build is never blocked by a running session. The copy is made when the server starts, so a new session picks up a new build, and a session already running keeps the build it started with. The launcher also removes the copies earlier sessions left, except those still running. In a checkout with nothing built, the main session asks for its first build pass from the shell instead, with `pwsh -NoProfile -File tools\build_slot.ps1 -NewPass` and the arguments that script's header gives, then builds `hydra_mcp` with it. Claude Code asks the user to approve the server the first time it is used. The helper runs the exes in `build-cpp\Release` of its own checkout, or of the worktree `hydra_start` names (see "A branch's check from the main checkout" below), and never builds them. When one is missing, its reply says to ask the main session, which makes it with `build_cpp.ps1`. The helper starts `hydra_uitest.exe`, so the server is the main session's too (agent rule 14).

### The two modes

**Headless**, `hydra_start("headless")`, runs `hydra_uitest.exe --live`. It is exactly a GUI test: no window, the `testdata/input` corpus, an empty database, no sound and no network. To check sound, use window mode, below. A command tool called before the first `hydra_start` starts a headless session by itself. After a session stops, every tool answers `no session; call hydra_start` until one is started.

**Window**, `hydra_start("window")`, runs the real `Hydra.exe --live` window on a copy of the user's library, so the charts, results, settings and layout are real. The user can watch it, because it runs at normal speed with the mouse drawn. The test engine's own panel is hidden in this mode, so it covers none of the layout and none of its text reaches `hydra_text`. The window plays through the real sound device, as the user's Hydra does (`reset_app` keeps the device when Hydra runs in its real window), so `hydra_audio_level` can measure it. The dmleaderboards picker talks to the real server, because the harness installs no fetcher in this mode. If the server is down, the picker shows its real error.

Before it launches anything, window mode takes a snapshot. The helper copies the files `kSnapshotFiles` lists into a fresh folder of its own under the Windows temp folder: Clone Hero's library, settings and layout, and Stage Tour's library and settings. Only `hydra.db` must be there; a machine with no Stage Tour library still starts. The library folder is `library_dir` if given, else the `HYDRA_LIBRARY_DIR` variable, else `kDefaultLibraryDir` in the helper. The reply lists each file copied with its size and modification time, so you know how old the copy is. `hydra_mcp --snapshot <library folder> <dest folder>` takes the same snapshot and prints the arguments a window session would give Hydra.exe, without starting anything; `tests/test_hydra_mcp.cpp` tests the snapshot through it.

A window session shows Stage Tour as the user's Hydra does. Stage Tour's database and settings reach the window as seeds, the same way Clone Hero's do. Its store of decrypted charts (`stage_tour_chart_folder()` in `src/app/config.cpp`) is not copied. That folder sits beside whichever Stage Tour database the app opens, so in a window session it is in Hydra's scratch folder, and the app decrypts a chart again when its stored copy is missing (`StageTourSongs::song_file`). The window session's start searches for the real Stage Tour install, as the app does, and scans Stage Tour's library at startup. It only reads the install: the library, settings and stored charts it writes land in the scratch copies. Every other run, headless sessions and checked-in tests in the real window (`Hydra.exe --uitest`) alike, searches a folder that never exists, so no test reads this machine's install. `searches_real_install` in `tests/ui/uitest_harness.cpp` decides which.

The installed Hydra may be open while the snapshot is taken. A plain copy of a database another program is writing can catch it halfway through a write, so the helper copies `hydra.db` with SQLite's online backup instead, through a read-only connection, whenever a `hydra.db-wal` sits beside it. (The `-wal` file is where SQLite keeps rows that are saved but not yet moved into `hydra.db`.) The backup reads those rows too, and gives one consistent moment of the database even while Hydra writes. So the snapshot has no `-wal` or `-shm` file of its own. With no `-wal` beside it, nothing has the database open, and the helper copies `hydra.db` as a plain file; `copy_database` in the helper says why the backup is not used then. The reply's `hydra.db` line says which of the two copies was made. `snapshot_library` is the only code that knows the library folder's path.

The real `hydra.db` and `hydra_stagetour.db` can never be opened in window mode. Three things keep them out:

1. The helper names only its snapshot on Hydra's command line, as the seed flags and `--ui-ini` (`window_seed_args` in the helper).
2. Hydra copies those seeds again into its own scratch folder (`reset_app`) and opens only that copy. The seed itself is only read.
3. The live test refuses any seed in `kSeedFlags` that is not under the temp folder (`testtemp::is_under_temp` in `tests/temp_util.h`). Even a helper bug that passed the real path would get "refused: a live seed must be a copy under the temp folder", and no app would be built.

Changes Claude makes in window mode, a batch included, land in the copy. A batch there is still real work on real charts, so the library-run rule in `docs/agents/brief-preamble.md` applies: narrow the library with a search first. `hydra_reset` goes back to the snapshot taken at start; a new `hydra_start` takes a new one. When the session ends the window closes, unless `hydra_stop(keep_window=True)` leaves it open for the user to look at. If the user closes the window, Hydra exits and the next tool reply says the session is stopped.

Both modes exist only in dev builds. The live code sits in the test harness and under `HYDRA_UITEST_ATTACHED`, which the `ship` preset leaves out.

### The tools

Each tool but `hydra_audio_level` sends one command line and returns Hydra's reply text, unchanged except for the length cap below. `hydra_audio_level` sends Hydra nothing: the helper asks Windows for the sound itself. The tool list, the `add` calls in `main()` of `tools/hydra_mcp/main.cpp`, is the owner; this table is a copy of it.

A step that did not happen comes back as an MCP error (`isError: true`), with the same text it would have had and no structured result. "Requests and replies" in "The protocol" below says which replies those are. Read `isError` to know a step failed, not the text.

| Tool | Sends | Notes |
|---|---|---|
| `hydra_start(mode, library_dir=None, keep=False, worktree=None)` | launches the exe | `mode` is `headless` or `window`. Stops any running session first. `worktree` runs that worktree's build instead of the helper's own (see "A branch's check from the main checkout" below). The reply gives the pid, the engine's scratch folder, the wait cap, the log file and the helper's scratch folder, plus the snapshot list in window mode, and a `tree:` line naming the worktree and its commit when one was given. The helper's scratch folder is `hydra_live_<tag>` in the `claude` folder of the Windows temp folder. `keep=True` keeps it after `hydra_stop`. The SessionStart cleanup sweep removes a kept folder after a week with no writes |
| `hydra_stop(keep_window=False)` | `quit` | waits for Hydra to exit, kills it if it does not, and returns the exit code. Then deletes the helper's scratch folder unless `keep` was set (see `hydra_start`). In window mode the reply adds a line naming the real-app record and its commit (see "The real-app record" below), or saying why none was written |
| `hydra_reset()` | `reset` | a fresh library in the same process |
| `hydra_open_song(title)` | `open <title>` | the way to open a song. Clicking a row's title with the search box empty is refused (see the first guard above). Hydra types the title into the search box and waits until that search has applied and a frame has drawn, then opens the first row in the list's order whose title equals it, by that row's own ref (`library_row_ref` in `tests/ui/uitest_harness.cpp`), never by its label. When several rows carry the title, the reply's first line names the one it opened: `opened row 1 of <matches> titled "<title>": <artist>, charted by <charter>, <chart folder>`, the artist and charter as the table shows them and the chart folder the one holding the chart's notes file. With one match the reply is empty. `open_titled_reason` there owns both |
| `hydra_click(ref)` | `click <ref>` | widgets below the toolbar need `**/`; a bare label that finds nothing is retried as `**/<label>`, unless several widgets carry it |
| `hydra_type(ref, text)` | `type <ref> \| <text>` | an empty `text` clears the field. The library search is `**/##search`; the same retry applies |
| `hydra_check(ref, on)` | `check <ref>` or `uncheck <ref>` | |
| `hydra_key(keys)` | `key <keys>` | refuses `PageUp`, `PageDown`, `Home` and `End` while the library has the focus and the search box is empty (the third guard above); `Up` and `Down` go through |
| `hydra_window(ref)` | `window <ref>` | |
| `hydra_wait_idle(timeout=None)` | `wait-idle` | a `timeout` applies to this call only: the helper sends `timeout`, the wait, then the old timeout back |
| `hydra_wait_text(text, timeout=None)` | `wait-text <text>` | the same one-call `timeout` |
| `hydra_text(contains=None)` | `text`, or `text \| <contains>` | |
| `hydra_state()` | `state` | |
| `hydra_dump(window=None, contains=None)` | `dump [<window>] [\| <contains>]` | no `window` means every window |
| `hydra_rect(ref)` | `rect <ref>` | |
| `hydra_screenshot(name)` | `screenshot <name>` | give the `.png` yourself. The file lands in the helper's scratch folder, which `hydra_stop` deletes unless `keep` was set (see `hydra_start`) |
| `hydra_run(script)` | each line in turn | stops at the first failure with `stopped at line N of M`, counting the script's own lines |
| `hydra_audio_level(seconds)` | nothing | the loudest sample Windows receives from the session's Hydra process and its child processes over `seconds`, from 0 (silence) to 1 (full scale). Other programs' sound is not in it. It is a per-process loopback capture, and `audio_level` in `tools/hydra_mcp/main.cpp` owns it. The reply is one line, such as `audio level: peak 0.37 over 2.0 s (Hydra pid 1234)`; silence reads `peak 0.00`, and so does a capture whose packets Windows marks silent or that gets no packets at all. A headless session answers `audio level: headless sessions are muted`. If Windows refuses the capture, the reply is `audio level: Windows refused a per-process capture (<error code>)`, with the code in hex, and the tool never measures the whole speaker instead. It never starts a session: with none it answers `no session; call hydra_start`, and a Hydra that has exited gets the same exit report as a command tool (`kill_report`; see "A dead or silent Hydra" below), never a level. `seconds` is required and has no default. Without it the reply is `missing argument: seconds`, and a value that is not a number gets `argument seconds must be a number`. A number that is not above 0, or is too long for one Windows wait, gets `argument seconds must be above 0 and below <limit>` |

`hydra_run` exists so a known sequence (scan, wait, search, open) costs one tool call instead of four. To open one song, `hydra_open_song` does the search and the click in one call.

### The real-app record

A window session leaves a record that says which files were checked in the real app: it names the commit and that commit's git tree. It exists so a gate on merges that change `src/ui/` can tell a real-app check that happened from one that did not. The field names below are that gate's contract, so a change to them is a change to the gate too. Headless sessions write no record.

The helper appends one JSON line per window session to a file named realapp.jsonl in the repo's git common dir. That is the `.git` folder of the main checkout (what `git rev-parse --git-common-dir` prints), so every worktree of the repo writes to the same file and git never tracks it. The record names the session's tree: the checkout the helper's own code sits in, or the worktree `hydra_start` named. That is always the tree whose `build-cpp\Release` exes the session ran.

A line has eight fields:

| Field | What it holds |
|---|---|
| `kind` | always `"realapp"` |
| `commit` | the full hash of that tree's HEAD when the session ended |
| `tree` | the id of that HEAD's git tree (`git rev-parse HEAD^{tree}`), git's own fingerprint of every file in it |
| `dirty` | `true` when `git status --porcelain` in that tree printed anything, untracked files included, so the build may hold changes the commit does not |
| `commands` | how many command lines Hydra answered in the session, screenshots and the `timeout` lines of a one-call timeout included |
| `shots` | how many of those answers were a saved screenshot |
| `started` | when the session started, local time with its UTC offset, to the second |
| `stopped` | when the helper wrote the record, in the same form |

Four endings write the record: `hydra_stop` when Hydra exits with code 0, `hydra_stop(keep_window=True)`, the stop a new `hydra_start` makes first, and the user closing the window (Hydra exits with code 0 and the next tool call notices). The helper's own exit writes one too, for a window session still open then (or one that already exited with code 0). A crash, a nonzero exit, a silent Hydra the helper killed, or a window that would not quit writes nothing, because a session that died is not a check. The reply says "no real-app record written" in those cases, and also when git cannot say what HEAD is. `record` in `tools/hydra_mcp/main.cpp` writes the line; `kRealappFile` there names the file.

The gate reads a record by its `tree`, not its commit. A clean, used record covers any merge whose `src/ui/` files land the same as in that tree, apart from changes to comments only, whatever branch or worktree it was taken on, so one window check on a joined branch covers every branch whose UI files land unchanged. `realapp_checked` in `C:\Users\Patrick\.claude\gates\review_rules.py` owns that test, and `UI_CODE` in the same file owns which files count as UI code; the helper names no UI path.

The record has three limits. `Hydra.exe` carries no commit of its own, so the record names the tree's HEAD, not the build: a stale exe is recorded under the current commit. The record shows that a window was opened and used on those files, not what anyone looked at. And when the user checks a copy of the exe by hand, no helper session runs, so no record is written.

### A branch's check from the main checkout

The `hydra` server Claude Code starts runs from the main checkout. Without a worktree, its sessions run main's build and record main's HEAD. The main checkout also always reads dirty, because the `worktrees` folder and other untracked files sit in it. So a main session whose branches live in worktrees could never leave a record the ref gate accepts for a branch.

`hydra_start("window", worktree=<folder>)` fixes that. Give it the absolute path of the branch's worktree, after the main session has built that worktree's `Hydra.exe`. The session runs that worktree's `build-cpp\Release` exes, and its record names that worktree's HEAD and that worktree's own `git status`. The record still goes to the one realapp.jsonl in the repo's git common dir. Headless mode takes the option too and runs the worktree's `hydra_uitest.exe`, but it writes no record, as without it. The option holds for that one session; the next `hydra_start` without it goes back to the helper's own checkout.

The helper refuses the folder, and says what was wrong and what to pass, unless it is exactly the top folder of a git worktree whose git common dir is the helper's own repo's. That rules out a relative or empty path, a missing folder, a folder git does not know, a folder inside a worktree, and a worktree of another repo, whose record would land where the gate never reads. A worktree with the exe not built gets the same "is not built" reply as the helper's own folder, naming the folder it looked in. `session_tree` in `tools/hydra_mcp/main.cpp` owns these checks.

### An open dialog

A dialog of the kind that blocks the rest of the app (a modal) stops every click and key outside it. `Analyze library...` opens one: the `Analyze library` box stays until you click `//Analyze library/Start analyzing` or `//Analyze library/Cancel`. A scan opens none. It shows in a strip under the toolbar, and `wait-idle` waits for it to end.

The replies name an open dialog, with its buttons, in one line that `open_modal_note` in `tests/ui/uitest_engine.cpp` writes. `wait-idle` still answers ok once jobs stop, but its text is that line while a dialog is open. A command that fails while a dialog is open adds the line after its first line, or after the `!! failed at line N` line in a command file. `dump` lists the open dialog's window first, so a long dump that the helper cuts from the end still shows it.

### The protocol

The helper and Hydra talk over a Windows named pipe. The helper picks the pipe's name and passes it with `--pipe <name>`, which `--live` requires on both exes. Hydra opens exactly that name and never makes one up.

**The hello line.** On connect, Hydra writes one line first: `{"ok":true,"hello":{...}}`, holding `mode`, `scratch` (the engine's scratch folder), `pid`, `timeout` (the starting wait cap), `log` and `crash_dump`. `log` is the file Hydra writes its output to; it is empty for `hydra_uitest`, which writes to stdout, and the helper captures that itself. For `Hydra.exe` the helper asks for a `window.log` in its own scratch folder with `--uitest-log`. `crash_dump` is where a crash's minidump would go: `crash.dmp` in the engine's scratch folder for `hydra_uitest`, and empty for `Hydra.exe`, where nothing writes one.

Hydra writes the hello line only once its library is open, so every command finds the library ready. Until then the window keeps drawing what the real Hydra draws at startup: an empty window, then the startup box (the Startup screen row above says what it reads). The session's start waits at most `testwait::kUitestProcessCap` (`tests/wait_util.h`) for the open; `start_live_session` in `tests/ui/uitest_live.cpp` is the start.

**Holding the open (dev only).** Set `HYDRA_UITEST_HOLD_OPEN_S` to a number of seconds before launching `hydra_uitest --live` or `Hydra.exe --live`, to watch a slow start on a library that opens in a blink. The session's first open then waits at the library read's first report until a startup frame has been drawn and that many seconds have passed, and it holds only that once. A held open shows `Reading your charts...` over a bar at `0 / N`, N being the library's chart count. The value is read like the `timeout` verb's; anything else ends the run with an error naming it. The hold is an `OpenGate` (`OpenHold::StartupDrawn` in `tests/ui/uitest_harness.h`).

**Requests and replies.** A request is one line, exactly as a command-file line. Every line gets exactly one reply, blank and `#` lines too. A reply is one JSON line: `{"ok":<true or false>,"text":"<finished text>","timeout":<seconds>}`.

- On success, `text` is what the verb printed, or `ok` when it printed nothing.
- On a failure, `text` is the reason on its first line, then the engine's log lines from this command. A live reply names no line number; only `hydra_run` numbers lines.
- `timeout` is the wait cap in force after the command.
- A failed command does not end the session. The next command runs normally.

The helper turns a reply into an MCP result. Each tool body hands `add` in `tools/hydra_mcp/main.cpp` its text and whether the step happened (`Reply`), and a step that did not becomes an MCP error with the same text and no structured result. These are the errors:

- Any reply with `"ok":false`, on every tool that sends a line. That includes `wait-idle` and `wait-text` running out of time, and a one-call `timeout` line Hydra refused.
- A `hydra_run` that stopped at a line.
- A command tool whose Hydra has died, or that has no session to send to.
- A `hydra_start` that started nothing: an unknown mode, a refused worktree, an exe not built, a refused snapshot, a child that would not start, or a Hydra that died before its hello line.
- A `hydra_audio_level` that measured nothing: no session, a headless session, a Hydra that has exited, or a capture Windows refused.

`hydra_stop` and `hydra_build_pass` never answer with an error. A stop always ends the session, and the build hooks read the build pass's reply as it is.

`tests/ui/live_protocol.h` writes these lines, and `tests/test_live_protocol.cpp` pins them.

**Numbers and the wait cap.** The strict number rule above holds in live mode too. On top of it, a live `wait` longer than the timeout in force fails. So no command can run longer than the timeout Hydra last reported, plus the time of one action. The helper waits that long plus `kReplyMarginS` for each reply, and `kHelloTimeoutS` for the hello line. All its numbers live at the top of `tools/hydra_mcp/main.cpp`.

**A dead or silent Hydra.** The helper reports it and never waits on it. When Hydra has exited, the reply says `Hydra exited with code X`, quotes the last lines of its log, and names the crash dump if one was written. When Hydra is alive but silent past the cap, the reply says `Hydra did not answer within N s`, and the helper kills it. Either way the session is stopped, and the helper's scratch folder is kept so the log can be read. It lives in the `claude` folder of the Windows temp folder. The SessionStart cleanup sweep removes it after a week with no writes.

**Long replies.** A reply longer than `kReplyCapChars` is cut at a line boundary, with a last line saying how many lines were dropped. `contains` on `hydra_text` and `hydra_dump` narrows the output instead.

### Who owns what

Hydra's C++ side owns every command rule: what a verb means, how its arguments parse, which numbers it takes, the timeout, line numbers, the reply's wording, the filters, and where the log and crash dump go. The helper only carries messages. It owns launch and stop, the pipe name, the reply caps (worked out only from numbers Hydra reports), the snapshot, the real-app record, the audio level and the tool list. Its tests, `tests/test_hydra_mcp.cpp`, run it on the real headless `hydra_uitest --live`, with no stand-in Hydra.

So a question about a command is answered by Hydra's live channel, never by the helper. The full table and the reasons are in `docs/adr/0030-hydra-owns-every-live-command-rule.md`, and `docs/adr/0034-the-gui-server-is-cpp.md` says why the helper is C++.

## Adding a C++ test

Tests are split by area into four files: `tests/ui/uitest_library.cpp`, `tests/ui/uitest_details.cpp`, `tests/ui/uitest_preview.cpp` and `tests/ui/uitest_batch_reports.cpp`. Each file ends with an entry table (`library_tests()`, `details_tests()`, and so on). Write the test in the file for its area, then add `{"thing", test_thing}` to that file's table. `tests/ui/uitest_paths.cpp` holds the Paths tab tests and registers them itself, from `register_paths_tests`. `tests/ui/uitest_report_windows.cpp` registers its own: the sample-row tests from `register_report_window_tests`, and the end-to-end ones from `report_window_flow_tests()`, which `register_tests` calls last.

`register_tests` in `tests/ui/uitest_tests.cpp` registers the four tables, then the Paths tab and report window tests. Order does not matter, because every run of more than one test gives each test its own process. So a new or renamed test needs no other change.

Template:

```cpp
void test_thing(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);                 // fresh scratch library
    scan_library(ctx);            // helper: click Scan library, wait for the scan to end
    if (ctx->IsError()) return;   // helpers only return from themselves
    open_details(ctx, 0);         // click row 0, wait for the song panel, land on Paths
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);      // the click's analysis finishes and is Ready
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Stars");  // the ref points at the panel now
    IM_CHECK(visible_text(h).find("Base score") != std::string::npos);
}
```

The shared helpers live in `uitest_harness.{h,cpp}`, except the ones that need no Hydra (`wait_until`, `visible_text`, `widget_dump`, `screenshot`), which live in `uitest_engine.{h,cpp}`; both headers are in scope in a test file. `open_titled(ctx, search, title)` searches and opens a song by title. `set_panel_ref(ctx)` points refs at the song panel. `wait_song_analyzed(ctx)` waits for the open song's analysis, which a click or a setting change starts, and checks it is Ready. `open_preview(ctx)` opens row 0 on the Preview tab and waits for it to load.

Rules of thumb:

- Wait on app state (`h.app->…`) with `wait_until`, never on frame counts. Jobs are real threads.
- To look at a running batch, hold it open with `BatchGate` (see above); never hope it is still running.
- To look at a click's running analysis (its progress box, Cancel, a setting changed under it), hold it with `ViewGate`. Make the gate after `reset_app`; every click's job then waits at it until `open()`, and `started()` counts the jobs that reached it.
- The app opens its store on a worker thread. `reset_app(h)` blocks until that open ends (`AppState::wait_store_open`) and fails the test if it failed, so every test can click at once, and no frame of the new app is drawn inside it. A live session waits by drawing instead (`reset_app_drawing`), so its window is never frozen; both waits word a failed open through `store_open_failure`. To look at the startup screen, make an `OpenGate` **before** `reset_app` (the open starts in AppState's constructor), then call `reset_app(h, "", false)`. The open then waits at the gate until `open()`, and `h.app->store_ready()` stays false. Where the gate holds is its `OpenHold`, in `tests/ui/uitest_harness.h`. The `startup-screen` test seeds an old-layout library file through `h.seed_db` to get the upgrade's screen. The `startup-library-read-bar` test seeds a copy of the scanned corpus and holds with `OpenHold::StartupDrawn`, so its held box reads `Reading your charts...` over `0 / N`; it saves that box as a PNG named startup-library-read in the screenshot folder (`Engine::shots_dir`, which `--shots` sets).
- Click a song-panel tab only once the click's analysis has settled or a closed `ViewGate` holds it (`open_details_within` waits for it). The headline above the tabs (`render_headline`) grows when the record lands and pushes them down, so a click whose mouse is still travelling misses. `open_details` and `wait_song_analyzed` already wait for it.
- `wait_until` yields one extra frame after its condition holds, so `visible_text` reflects it.
- `wait_until` returns false at once when the test has already failed (`ctx->IsError()`). A click that found no item no longer sits out the whole timeout.
- An `IM_CHECK` inside a helper only returns from the helper. Check `ctx->IsError()` after calling one.
- The Dynamics tab's counts come from the click's own analysis; nothing is read from the database. So wait for the click (`wait_song_analyzed`, or `wait-idle` in a script) before reading the tab.

## Layout

- `tests/ui/uitest_engine.{h,cpp}` — the app-free half of the runner, in the library `hydra_uitest_engine`: the WARP device, the offscreen target, the test engine's setup, `frame()`, `visible_text`, `wait_until`, `widget_dump`, `open_modal_note`, `screenshot`, and `run_in_processes`, which runs a set of tests one process each for both GUI runners. It reaches the program it drives only through the hooks in `EngineHooks`, so it includes nothing from Hydra's window and another GUI program can link it.
- `tests/ui/uitest_harness.{h,cpp}` — Hydra's half: `Harness` builds on the engine, owns the `AppState`, and fills in the hooks from it. It also holds the scratch files, the seams, the gates, and the shared helpers every area file calls.
- `tests/ui/uitest_commands.{h,cpp}` — the command interpreter: what one line does (`run_command`), shared by command files and live mode. Part of `hydra_uitest_engine`.
- `tests/ui/uitest_script.cpp` — the command-file test, and `command_line`, which decides which lines are commands. Part of `hydra_uitest_engine`.
- `tests/ui/uitest_live.cpp` and `tests/ui/live_protocol.h` — the live channel: the pipe, the loop that keeps the app drawing between commands, and the JSON lines.
- `tools/hydra_mcp/` — the MCP server, `hydra_mcp.exe`, on the protocol in `tools/mcp/`; `tests/test_hydra_mcp.cpp` tests it.
- `tests/ui/uitest_tests.cpp` — `register_tests`.
- `tests/ui/uitest_library.cpp`, `tests/ui/uitest_details.cpp`, `tests/ui/uitest_preview.cpp`, `tests/ui/uitest_batch_reports.cpp` — the checked-in tests by area, each with its entry table.
- `tests/ui/uitest_paths.cpp` — the Paths tab tests.
- `tests/ui/uitest_pacing.cpp` — when the frame loop draws and when it waits (`src/ui/frame_pacing.h`).
- `tests/ui/uitest_report_windows.cpp` — the report windows' tests, on the real report a corpus batch builds.
- `tests/ui/uitest_main.cpp` — the CLI. A run of several tests goes to `run_in_processes` in the engine.
- `tests/ui/uitest_processes.cpp` — the `process-report` test, of the report `run_in_processes` prints. It is compiled into `hydra_uitest` only.
- `src/ui/app_shell.{h,cpp}` — `run_frame` and Hydra's window placements, shared by `Hydra.exe` and the runner. `src/ui/imgui_setup.{h,cpp}` — `setup_imgui` and the `FrameText` capture that `run_frame` calls around its draw (`begin_frame_text_capture` / `end_frame_text_capture`); `FrameText` holds every string ImGui drew, which is what `text`/`wait-text` read. Callers of `setup_imgui` set `ImGuiSetupOptions::before_ini_load` to `install_placement_handler` (app_shell.h).

## Seeing it in the real app

Cases 2 and 3 of the rule at the top run the real dev `Hydra.exe` from a scratch folder of its own. Hydra reads `hydra.db` and `hydra_settings.ini` from the folder its exe sits in (`exe_dir` in `src/app/config.cpp`). It reads `hydra_ui.ini` from the same folder unless `--ui-ini` names another (`setup_imgui` in `src/ui/imgui_setup.cpp`).

1. The main session builds `-Target Hydra` first. A build of only `hydra_tests` or `hydra_uitest` leaves `Hydra.exe` as it was.
2. Copy `Hydra.exe`, the two mimalloc DLLs and the `assets` and `resource` folders from `build-cpp\Release` into a fresh scratch folder.
3. For case 2, copy the user's `hydra.db`, `hydra_settings.ini` and `hydra_ui.ini` from the installed folder, `C:\Program Files\Hydra`, while the installed Hydra is closed. For case 3, copy only `hydra_ui.ini`, and write a `hydra_settings.ini` whose song folder is the repo's `testdata\input`. Then scan, analyze and open the view.
4. Copy the database and settings files again before each run, because a run saves over them.
5. Capture with `tools/capture_window.ps1`. Its `Start-Hydra` launches the copy, `Save-WindowShot` draws one window into a PNG with PrintWindow, and `Send-WindowMessage` posts clicks and keys. So the window never has to come to the front.

Window mode of the `hydra` server makes its own copy of the library (see "Live mode and the MCP server"), so use it when Claude drives the check. When the user drives the check themself, use the scratch folder above instead. The live window takes no input from the real mouse (the user, 2026-10-29: "my mouse doesnt work in it").

## Traps

Each trap names the file that owns the behaviour. Read the detail there.

- A third argument to IM_CHECK_FLOAT_EQ_EPS is dropped without an error, because the vendored engine defines that macro as another name for the two-argument IM_CHECK_FLOAT_EQ. Use IM_CHECK_FLOAT_NEAR_EQ for a tolerance (`third_party/imgui_test_engine/imgui_te_context.h`).
- The vendored test engine carries Hydra's own patches, each marked `// Hydra patch:`, and a refresh of the engine must apply them again. `THIRD_PARTY_NOTICES.txt` lists them. The `engine-wildcard-patches` test fails when either wildcard patch is lost.
- `hydra_replay` and `hydra_bench` are left out of a plain build (EXCLUDE_FROM_ALL in `CMakeLists.txt`). The main session builds them by `-Target`, or they stay stale.
- `tools/capture_window.ps1` loads its C# code as the type `HydraCaptureV1`, and the PowerShell host keeps a type once it is loaded. A changed C# body under the same name is never loaded, and the script fails with no error. Change the version in the type's name whenever the C# block changes.
- The `hydra` server runs the build of the checkout the launcher names with `--checkout`, the folder above `tools/hydra_mcp.cmd` (`main()` in `tools/hydra_mcp/main.cpp` says which folder an exe started without it uses), unless `hydra_start` names a worktree (see "A branch's check from the main checkout"). Pass `keep=True` to `hydra_start`, or `hydra_stop` deletes the screenshots.
- A session's `hydra` server is the `hydra_mcp.exe` that was started with the session, so a change to `tools/hydra_mcp/` does not reach it. Drive the changed build's `hydra_mcp.exe` yourself over stdio, one JSON-RPC message per line as `tests/test_hydra_mcp.cpp` does, rather than asking the user to reconnect the server. The user's words: "you created the server, you figure it out".
- Holding Escape in the live window for a moment sets the test engine's abort flag. `clear_abort` in `tests/ui/uitest_engine.cpp` clears it between commands, so it does not end the session. A live window closes on the engine's stop request, which `engine_stopping` in the same file reads.
- Dear ImGui publishes no accessibility tree, so Windows UI-automation tools cannot read Hydra. Use `hydra_uitest` or the `hydra` server instead.
