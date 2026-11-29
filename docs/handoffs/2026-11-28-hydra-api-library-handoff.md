# Handoff: one Hydra API library for the tools, in place of the tool wall

## Goal

The user wants the tool wall replaced with a proper API: one library that Hydra's tools call for Hydra's answers. Their words, in session 80ccda02: "i think we've been overcomplicating it this whole time. the real solution is to get rid of all this wall garbage and create a proper api and library for hydra to interface with our other tools." They put it off until the Clone Hero port merged: "we can revisit the rework another time, create a handoff for that and merge what we have now. delete all the old python."

The next session's job is to plan that library. Nothing is built for it yet, and the user has not approved a plan.

## How the wall works today

A layering test case, "layering: a tool reaches no Hydra code unless listed", fails the build when a target with a source under `tools/` links a library with code under `src/`. The one library a walled tool may link is `hydra_platform` (paths, file sizes, starting a program). Seven targets are exempt, listed in `tests/layering/tool_wall_exceptions.json`: `hydra_bench`, `hydra_replay`, `hydra_replay_json`, `hydra_precheck_lib`, `hydra_precheck`, `hydra_compare_db` and `hydra_tests`.

The Clone Hero host (`ch_host`) links `hydra_platform`, `hydra_mcp_protocol` and `ch_machine_lib` only. It gets Hydra's answers in two ways. Before a run, `hydra_replay schedule` writes `schedule.json`, which the host reads and carries out. After a run, the host starts `hydra_replay ch-compare` and the other `ch-*` commands as separate programs and passes their text back.

Where the host needs an engine fact that no file carries, the fact was copied into the host by hand. The copies known at this handoff:

1. The game's two normal-mode half-gap clamps (37.5 ms and 85 ms; TM-18 and TM-19 on `docs/clone-hero/03-timing.md`) are in `tools/ch_host/kit_facts.json`. A test in `tests/test_note_window.cpp` fails if they drift from `kWindowFrontMs` and `kWindowBackMs` in `src/core/note_window.h`. These numbers are not the hit window: each side's half-gap to the neighbour is clamped between them before the window formula runs (TM-20, TM-21), and the window comes out at 48.15 to 85.72 ms a side (TM-22).
2. The squeeze kind's spelling, in `squeeze_words()` in `tools/ch_host/play_message.cpp`. Its engine owner is `squeeze_kind_from_name()` in `src/core/model.cpp`.
3. The activation number shown on screen, as `act + 1` in `tools/ch_host/dry_run.cpp`. Its engine owner is `activation_number()` in `src/app/path_view.cpp`.

Five functions in `tools/ch_host` each print a value the way Python's `json.dumps` or `str()` did: `value_text()` in `read_tools.cpp`, `python_json_text()` in `game_files.cpp`, `py_json()` in `menu_tools.cpp`, `py_text()` in `kit_tools.cpp` and `args_text()` in `method_watch.cpp`. That is not an engine copy, but agent rule 15 wants one owner. They should be merged whatever the API plan decides.

## Where the wall came from

The user was never asked about the wall, and no filed ruling backs it. In session dd1432e7 the main session proposed a boundary: tools never get the chart, "C++ tools build against a header that exposes only the engine's decisions". The user said "Plan it". The owner-wall plan (commit `d2817e982688d9f12c2a855a76613b35c2b7b741`, `docs/plans/2026-11-28-owner-wall.md` line 15) kept that as an "answers-only library". The no-Python plan (commit `fdd54a296f79dcfba3d6634f1e8c66101dafd2a5`) replaced it with "A new tool target links nothing of Hydra's" as its own goal G4 and asked the user nothing about it. The wall test came in with commit `d2ceaa79c0415c9138c0d82052c46a9c66aa9b0c` (session 445c375e). The user's only click near it, "Allow hydra_platform", answered which library could pass a wall the question took as given.

Session `local_8ac01486-f450-4abd-a9ac-08e1dcf88a3a` ("Plans: every design choice traces to the user's words") was started to close that gap in plan review. It does not touch the wall.

## What is next

Write a plan for the API library, starting from an Owner map: a scout lists every place a tool needs a Hydra answer today, beside the engine code that already answers it. That list is the API's first set of functions. These have to be settled first, and the first is the user's to decide:

1. Do tools get the chart's notes through the API, or only Hydra's answers? Handing out notes lets a tool work out game rules again.
2. What stops a tool from going around the API? Without a layering rule, a tool can still `#include "core/..."`. The likely shape is that tools may link the API library and nothing else from `src/`, with the layering test guarding that one door.
3. Is it one program or two? Linking the engine into `ch_host` puts it beside Frida in a long-running MCP host. The mimalloc link-order memory note says linking it into a library broke the GUI programs once.
4. Which run files stay? Kept run folders, such as `schedule.json` and the hit logs, are evidence and probably stay.
5. What becomes of `hydra_replay` and the seven exceptions? Its `schedule`, `score` and `ch-*` commands could become thin wrappers over the same API.
6. Which tools need the API at all? Many tool targets ask Hydra nothing.

The leftovers the CH1 reviewers named and left for a later round are still open, and the plan should fold in the ones the API touches. They are: `ch_status`'s play line, `ch_sp_compare`'s default to the last play's press log, `ch_snapshot`'s score lines, `start_minimized` calling `CreateProcessW` directly instead of the platform launcher, the two homes of `OFF_SONG_CLOCK` and `OFF_SCORE`, the uncapped Frida `*_sync` calls, the missing old-manifest restore lines, the copied "not compared: " text in `sp_watch.cpp`, and the duplicated `worker_call` pipe helper in the tests.

## The user's words from session 80ccda02

- "is it by design, or did you make that up? was i ever asked about it?"
- "how big is the wall right now? why was i never asked about a very significant part of the plan? why did the plan directly contradict what was presented to me?"
- "seriously? a plan is allowed to cite itself as a source? that's an insane gaping hole for agents to launder shit through"
- "so how does this wall work exactly? is it an interface or a new copy of everything?"
- "i think we've been overcomplicating it this whole time. the real solution is to get rid of all this wall garbage and create a proper api and library for hydra to interface with our other tools. how would that work? what do we need to consider before planning it?"
- "is it ready for use now? we can revisit the rework another time, create a handoff for that and merge what we have now. delete all the old python."

## Claims

| Kind | Value | Claim | How to check |
|---|---|---|---|
| path | `tests/layering/tool_wall_exceptions.json` | Lists the seven targets exempt from the tool wall. | the checker finds the file; read it |
| path | `tests/test_layering.cpp` | Holds the wall's case, "layering: a tool reaches no Hydra code unless listed". | `git grep -n "reaches no Hydra code" tests/test_layering.cpp` |
| commit | `d2ceaa79c0415c9138c0d82052c46a9c66aa9b0c` | Added the wall's test case and the exceptions list; on `main`, not yet pushed to origin. | `git branch --contains` |
| commit | `fdd54a296f79dcfba3d6634f1e8c66101dafd2a5` | The no-Python plan that set goal G4, "A new tool target links nothing of Hydra's"; on `main`, not yet pushed to origin. | `git show fdd54a296f79dcfba3d6634f1e8c66101dafd2a5:docs/plans/2026-11-28-no-python.md` line 113 |
| commit | `d2817e982688d9f12c2a855a76613b35c2b7b741` | The owner-wall plan's reviewed text, with its answers-only library at line 15; on a plan branch, not on `main`. | `git show d2817e982688d9f12c2a855a76613b35c2b7b741:docs/plans/2026-11-28-owner-wall.md` |
| path | `tools/ch_host/kit_facts.json` | Holds the two half-gap clamps the host checks the game's build against. | the checker finds the file |
| path | `tests/test_note_window.cpp` | Holds a test that fails when kit_facts.json's clamps drift from `src/core/note_window.h`. | `git grep -n kit_facts tests/test_note_window.cpp` |
| function | `squeeze_words()` | In `tools/ch_host/play_message.cpp`; spells a squeeze kind, a copy of the engine's spelling. | the checker finds it |
| function | `squeeze_kind_from_name()` | The engine's owner of a squeeze kind's name, in `src/core/model.cpp`. | the checker finds it |
| function | `activation_number()` | The app's owner of an activation's screen number, in `src/app/path_view.cpp`; `tools/ch_host/dry_run.cpp` adds 1 itself. | the checker finds it; `git grep -n "act + 1" tools/ch_host/dry_run.cpp` |
| function | `python_json_text()` | One of five Python-style value printers in `tools/ch_host`, in `game_files.cpp`. | the checker finds it |
| function | `py_json()` | Another, in `tools/ch_host/menu_tools.cpp`. | the checker finds it |
| function | `py_text()` | Another, in `tools/ch_host/kit_tools.cpp`. | the checker finds it |
| function | `args_text()` | Another, in `tools/ch_host/method_watch.cpp`. | the checker finds it |
| function | `value_text()` | Another, in `tools/ch_host/read_tools.cpp`. | the checker finds it |
| ruling | `80ccda02-5e95-4b10-b59f-0bf40b3f3d90` | "i think we've been overcomplicating it this whole time. the real solution is to get rid of all this wall garbage and create a proper api and library for hydra to interface with our other tools." | the transcript holds those words |
| ruling | `80ccda02-5e95-4b10-b59f-0bf40b3f3d90` | "we can revisit the rework another time, create a handoff for that and merge what we have now. delete all the old python." | the transcript holds those words |
| state | no API plan exists | No plan for the API library is written or approved. | `ls docs/plans` shows none |

## Checker output

```
ok | path | tests/layering/tool_wall_exceptions.json | Lists the seven targets exempt from the tool wall.
ok | path | tests/test_layering.cpp | Holds the wall's case, "layering: a tool reaches no Hydra code unless listed".
not-pushed | commit | d2ceaa79c0415c9138c0d82052c46a9c66aa9b0c | Added the wall's test case and the exceptions list; on `main`, not yet pushed to origin.
not-pushed | commit | fdd54a296f79dcfba3d6634f1e8c66101dafd2a5 | The no-Python plan that set goal G4, "A new tool target links nothing of Hydra's"; on `main`, not yet pushed to origin.
not-on-main | commit | d2817e982688d9f12c2a855a76613b35c2b7b741 | The owner-wall plan's reviewed text, with its answers-only library at line 15; on a plan branch, not on `main`.
ok | path | tools/ch_host/kit_facts.json | Holds the two half-gap clamps the host checks the game's build against.
ok | path | tests/test_note_window.cpp | Holds a test that fails when kit_facts.json's clamps drift from `src/core/note_window.h`.
ok | function | squeeze_words() | In `tools/ch_host/play_message.cpp`; spells a squeeze kind, a copy of the engine's spelling.
ok | function | squeeze_kind_from_name() | The engine's owner of a squeeze kind's name, in `src/core/model.cpp`.
ok | function | activation_number() | The app's owner of an activation's screen number, in `src/app/path_view.cpp`; `tools/ch_host/dry_run.cpp` adds 1 itself.
ok | function | python_json_text() | One of five Python-style value printers in `tools/ch_host`, in `game_files.cpp`.
ok | function | py_json() | Another, in `tools/ch_host/menu_tools.cpp`.
ok | function | py_text() | Another, in `tools/ch_host/kit_tools.cpp`.
ok | function | args_text() | Another, in `tools/ch_host/method_watch.cpp`.
ok | function | value_text() | Another, in `tools/ch_host/read_tools.cpp`.
manual | ruling | 80ccda02-5e95-4b10-b59f-0bf40b3f3d90 | "i think we've been overcomplicating it this whole time. the real solution is to get rid of all this wall garbage and create a proper api and library for hydra to interface with our other tools."
manual | ruling | 80ccda02-5e95-4b10-b59f-0bf40b3f3d90 | "we can revisit the rework another time, create a handoff for that and merge what we have now. delete all the old python."
manual | state | no API plan exists | No plan for the API library is written or approved.
checked 18 rows: 12 ok, 0 missing, 1 not-on-main, 2 not-pushed, 3 manual
```
