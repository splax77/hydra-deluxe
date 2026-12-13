# This machine: where the tools are

This page says where the tools live on the user's Windows machine, and how to look inside Hydra's database here. Every path and version on it was checked on the machine on 2026-10-31, with `Test-Path`, a version call or a read of the file named. Things on a machine drift: an update moves a tool, or fixes a problem. If a line here disagrees with what you see, the machine wins. Fix the line in the same commit as the work that found it.

## Python

Python stays out of the repos, but sessions and agents may run Python scripts in their scratch folders. The user asked for this on 2026-12-13: "no python allowed in the main repo but sessions and agents can run python scripts in their scratch folders" (session 2e18f162).

So an agent or a main session may run a script file that already exists inside its own scratch folder. Write the script in one call and run it in a later one. A main session may also run the hooks' own test command, in the form "Running the tests" in `C:\Users\Patrick\.claude\gates\README.md` gives, and a Python file git lists in Hydra, its side repos or the hooks repo (only the hooks repo still holds any). Inline code (`-c`), code on stdin and `-m` modules are not scripts in a scratch folder, so an agent is refused them. `_python_refusal` in `C:\Users\Patrick\.claude\gates\percall.py` owns which commands pass, with `_starts_scratch_script`, `_is_hook_test` and `_starts_listed` beside it. The ref gate's no-Python wall (`ref_judge.py`) refuses any commit that adds a Python file to Hydra or its side repos.

Run every Python script as `py`. That starts the system Python 3.14.5 at `C:\Users\Patrick\AppData\Local\Python\pythoncore-3.14-64\python.exe`, which the user named for general use. It has the `sqlite3` module (SQLite 3.50.4). The hooks' `publish.ps1` calls that same file by its full path.

A bare `python` reaches a different install. In both shells it runs `C:\Python314\python.exe`, which is Python 3.14.7. The Microsoft Store alias (`C:\Users\Patrick\AppData\Local\Microsoft\WindowsApps\python.exe`) comes after it on the PATH. Use `py`, so every script runs on the same Python.

Hydra itself has no Python. pytest is not installed for `py`.

## Clone Hero builds on disk

Two copies of the game are installed. `C:\Clone Hero\1.1 june\Clone Hero` is build 6142, the one the facts table `docs/clone-hero/code/facts-6142.tsv` is read from: its `GameAssembly.dll` MD5 is the one that table's header names. `C:\Clone Hero\1.1 november\Clone Hero` is a different build. The tool that wrote and checked the facts table, `ch_facts` (`tools/ch_facts/main.cpp`, removed; `git show bac43e1d1:tools/ch_facts/main.cpp`), is removed, so the table is no longer generated.

## GitHub CLI

`gh` is version 2.97.0, at `C:\Program Files\GitHub CLI\gh.exe`. A bare `gh` finds it from both PowerShell and Bash. It is already signed in, as the account `patseguin1-commits`, with its token in the Windows keyring and the scopes gist, read:org, repo and workflow. It needs no install and no login.

The repo is `splax77/hydra-deluxe`. Text never goes to GitHub through a hand-typed `gh` command. It goes through `C:\Users\Patrick\.claude\gates\publish.ps1`, as the project CLAUDE.md's "Doc review" section says.

How a release is built, signed and uploaded is in `docs/development.md`, in its "Every release" sections. A release's tag and title are both `v` plus the version, such as `v3.0.0`, and it carries two files: the installer and its `.sig` signature. The version number is set in one place, the project line of `CMakeLists.txt`; read the version there.

The hooks folder is `C:\Users\Patrick\.claude\gates`, outside this checkout, inside the git repo at `C:\Users\Patrick\.claude`. The Python half of the mutation tool takes it as its `--target` (`docs/development.md`, "Mutation testing").

## Ghidra and REA

Ghidra 12.1.3 is at `C:\Users\Patrick\Downloads\ghidra_12.1.3_PUBLIC_20260817\ghidra_12.1.3_PUBLIC`. Its headless runner is `C:\Users\Patrick\Downloads\ghidra_12.1.3_PUBLIC_20260817\ghidra_12.1.3_PUBLIC\support\analyzeHeadless.bat`. Java for it is Eclipse Temurin JDK 25 (25.0.4.1), at `C:\Program Files\Eclipse Adoptium\jdk-25.0.4.101-hotspot\bin\java.exe`. No GHIDRA_INSTALL_DIR variable is set for the machine or the user.

REA is a reverse-engineering toolkit that Claude Code reaches as the MCP server `rea` (an MCP server is a helper program that hands an agent extra tools). It is registered for this project only, at Claude Code's local scope, in `C:\Users\Patrick\.claude.json`. It starts as `npx -y rea-agents@6.5.0 mcp`, with its own GHIDRA_INSTALL_DIR set to the Ghidra folder above. Its skill sits in `C:\Users\Patrick\.claude\skills\reverse-engineer-anything`.

Ghidra's full decompile of Clone Hero build 6142 lives outside the repo. `docs/clone-hero/code/README.md` names its path and says what it holds.

A tool that reports "not configured" says nothing about what is on disk. An unset variable does not mean Ghidra is not installed. Search the disk and the session cards before you say a tool is missing.

## Visual Studio and CMake

Three Visual Studio installs are on the machine. All three report themselves complete and launchable:

| Install | Version | Folder |
|---|---|---|
| Build Tools 2026 | 18.9.12120.119 | `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools` |
| Community 2026 | 18.9.12112.369 | `C:\Program Files\Microsoft Visual Studio\18\Community` |
| Build Tools 2022 | 17.14.37614.0 | `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` |

`cmake` is not on PowerShell's PATH. `build_cpp.ps1` and `installer\build_installer.ps1` both find it through `Find-CMake` in `tools\find_cmake.ps1`, which asks Visual Studio's `vswhere` and uses the CMake bundled with Visual Studio. Today that is the 2026 Build Tools' copy, and the `build-cpp` cache names the 2026 Build Tools as its generator instance.

An interrupted update can leave an install incomplete. `vswhere -latest` then lists nothing, and CMake refuses to configure with "instance is not known to the Visual Studio Installer, and no 'version=' field was given". `Find-CMake` falls back to `vswhere -all` for that case. If CMake refuses that way, configure with `-DCMAKE_GENERATOR_INSTANCE="<install folder>,version=<its version>"`, taking both from the table above. The lasting fix is a repair in the Visual Studio Installer, which is the user's to run.

## The shell is not elevated

The shell agents run in is not elevated (it does not have administrator rights switched on). The account is a member of the built-in Administrators group, but that group is deny-only in this shell, which runs at `Medium Mandatory Level`.

So no Windows trace runs from an agent's shell. `wpr` is Windows' own trace recorder, and `wpr -start` was refused from this shell on 2026-11-07 with error `0xC5585011` (LS-T1 run 1 of `docs/superpowers/plans/2026-11-07-ch-run-timing.md` (removed; `git show bac43e1d1:docs/superpowers/plans/2026-11-07-ch-run-timing.md`)). The user has ruled that no elevated window is opened.

Run scripts with `pwsh`, which is PowerShell 7.6.9 at `C:\Program Files\PowerShell\7\pwsh.exe`. Its execution policy is RemoteSigned. Windows PowerShell (`powershell.exe`) has no policy set here, so a plain call to a script there is refused with "running scripts is disabled on this system".

Clone Hero writes its logs to `C:\Users\Patrick\AppData\locallow\srylain Inc_\Clone Hero\`, which holds `Player.log` and `Player-prev.log`.

## Who holds a file open: Sysinternals Handle

Handle 5.0 from Microsoft Sysinternals is in `C:\Users\Patrick\tools\sysinternals-handle\`. It was downloaded from `https://download.sysinternals.com/files/Handle.zip` on 2026-11-20, its Authenticode signature checks as valid for Microsoft Corporation, and the user accepted its licence that day. Use `handle64.exe`.

From this unelevated shell it reads one process at a time: `handle64.exe -nobanner -p <pid>` lists that process's open files in a second or two. A search of every process by path (`handle64.exe <path>`) ran past two minutes without printing anything on 2026-11-20 and was stopped, so start it with a time limit (`Start-Process ... -PassThru` and `WaitForExit`), never as a plain call. Use it when a folder or file won't delete: list the likely processes by `-p` and look for the path. A process's current directory shows up as a `File` handle on that folder, and that alone stops Windows deleting the folder.

## Debugger: WinDbg and cdb

WinDbg is installed from winget as `Microsoft.WinDbg`, a Store-style package, not through the Windows SDK. So `C:\Program Files (x86)\Windows Kits\10\Debuggers` holds nothing, and a look there alone proves nothing. Its command-line debugger, `cdb.exe`, sits in the package folder, whose name carries the version and changes with every update. Find it with this, never from a typed path:

```powershell
$p = (Get-AppxPackage -Name Microsoft.WinDbg).InstallLocation; Join-Path (Join-Path $p amd64) cdb.exe
```

`cdb` attaches from this unelevated shell, unlike `wpr`. A non-invasive attach (`-pv`) reads every thread's stack without stopping the process for good. Pass the build's symbol folder with `-y`, not `.sympath` inside `-c`, because `.sympath` takes the rest of the line as its path. For example, `cdb -pv -y <build-cpp\Release> -p <pid> -c "~*kc 40; qd"` prints each thread's call stack and detaches. Each attach pauses the process while it runs, so keep samples short. On 2026-11-11 this showed why a live window started blank: its window thread waited in `AppState::wait_store_open` while eight workers ran `fill_saved_hardest`.

## The offline stall harness

`tools/ch_probe/experiments/stall_harness.py` (removed; `git show b205e16ed:tools/ch_probe/experiments/stall_harness.py`) plays a real schedule through the real player loop with no game, and writes a stack dump when one step of the loop runs long. It reads only this checkout's `testdata` and `.git` as load, never the song library, and it never starts Clone Hero. Run it from the checkout's root by its file path, not with `-m`; the docstring at the top of the file says how, and which numbers default to the user's. It attaches `cdb` the way "Debugger: WinDbg and cdb" above does, at most once per run.

## The Opus model behind agents

The global `C:\Users\Patrick\.claude\settings.json` sets the ANTHROPIC_DEFAULT_OPUS_MODEL entry of its `env` block to `claude-opus-5-5`. That entry decides which model the `opus` alias runs, so it decides the model of every agent sent out on Opus. The user picks this model by hand. If agents seem worse after a model release, check this entry first. Do not assume the newest model is the one wanted.

## Looking at the database

### Which file

Hydra keeps its library in `hydra.db`, next to the program that opened it (`db_path()` in `src/app/config.cpp`). So there are two on this machine. The development build's is `C:\Users\Patrick\Downloads\Hydra\hydra-test\build-cpp\Release\hydra.db`. The installed app's is `C:\Program Files\Hydra\hydra.db`. A screen the user shows you, in a video or a report, may come from the installed app. Check which file before you compare a number with it.

### Read a copy, never the live file

Copy the database to your scratch folder and read the copy. The store runs SQLite in WAL mode (write-ahead logging: recent writes sit in a side file until SQLite folds them into the main one). So copy `hydra.db-wal` and `hydra.db-shm` along with `hydra.db` whenever they are there. The bare `hydra.db` alone can miss the newest writes.

Read the copy from PowerShell, with Windows' own SQLite in `C:\Windows\System32\winsqlite3.dll`, which PowerShell calls through `Add-Type`. A Python script in your scratch folder can read it too, with the `sqlite3` module, but a query typed inline with `-c` is refused (see "Python" above). There is no `sqlite3` command-line tool here.

The tables today are `charts`, `meta`, `profiles`, `records` and `record_paths` (read from a copy of the development build's file). Their columns are defined once, in `src/store/record_store.cpp`: the `charts` and `meta` tables in `RecordStore::set_up_schema`, and the result tables in `record_tables_sql()`. Read the columns there, not from an old note. The record layout has changed more than once. One join has held through it: a result row's `song_id` is the chart's `md5` (the hyhash, the chart's id; `docs/adr/0028-a-chart-id-is-clone-heros-song-id.md`). A join on those two columns works on a copy of the development build's file.

### Re-analyze one chart without touching the library

`hydra_batch.exe --db <copy> --redo <folder holding one chart>` analyzes that chart again into the copy. It reads the same `hydra_settings.ini` as the app beside it (`load_tool_settings()`). That is the clean way to test what the analysis does on one chart.

A timing that depends on what the database already holds needs a database that holds rows. A fresh `--db` hides any cost that grows with the library, such as a query that scans every library row on each save. The `charts_by_md5` index exists to stop that one (D76). But a whole-library `--redo` on a copy of the real library is a full library run. It needs the user's `allow library run` first (CLAUDE.md rule 8). Try the chart corpus in `testdata/input` before you ask.

### Quote the numbers the user can see

The user checks every number in the app. A number read straight out of the database can be one the app never shows. It may belong to another path than the one on screen, or the Paths tab may hide it. So before you quote a stored number, say which path it comes from (the optimal path, a path within the limit, or the best all-0 path) and whether the app displays it. What the Paths tab shows is built by `build_path_buttons()` and `build_activations()` in `src/app/path_view.cpp`. To see it as the user does, the main session reads the app as text with the `hydra` MCP server or `hydra_uitest` (agents run neither: agent rule 14); `docs/agents/ui-testing.md` says how.
