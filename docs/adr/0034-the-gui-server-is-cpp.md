# The GUI server is C++

The `hydra` MCP server, the helper that lets Claude drive Hydra's GUI one
command at a time, is a C++ program: `hydra_mcp.exe`, built from
`tools/hydra_mcp/` by the `hydra_mcp` target in `CMakeLists.txt`. It
replaces the Python helper `tools/hydra_ui_mcp.py`, which is deleted, along
with its stand-in Hydra `tools/fake_hydra_live.py` and its tests
`tools/test_hydra_ui_mcp.py`. `.mcp.json` starts it through the launcher
`tools/hydra_mcp.cmd`, which runs a copy of the main checkout's
`build-cpp/Release/hydra_mcp.exe` from the temp folder, because Windows will
not let a build replace an exe, or the mimalloc DLLs beside it, while a
session runs it.

This supersedes the part of ADR 0030 that chose Python and the `mcp`
package for the helper, and the part that gave a stand-in Hydra to the
helper's tests. The rest of ADR 0030 stands: Hydra's C++ live channel owns
every command rule, and the helper is transport only.

## Why

The user asked for every line of Python in the project to go: "I want to
delete every inch of python in this project and start over from scratch so
we can do it right this time", and "Replace, then delete". Those are the
user's words as `docs/plans/2026-11-28-no-python.md` (removed; `git show b205e16ed:docs/plans/2026-11-28-no-python.md`) records them; this ADR
is that plan's task M2. The C++ server was built and checked first (task
M1), and the Python one is deleted in the same merge that switches
`.mcp.json` over.

## What changes

The helper's MCP protocol comes from `tools/mcp/` (the `hydra_mcp_protocol`
library), which holds no tool and links nothing of Hydra's. The helper
itself links no Hydra library but `hydra_platform`, so it sees no chart and
no engine. Its tests, `tests/test_hydra_mcp.cpp`, run it against the real
`hydra_uitest`; no stand-in Hydra is used.

The `hydra` tools and the build pass now need a built `hydra_mcp.exe`. The
Python server needed no build. A checkout with nothing built asks for its
first build pass from the shell, with `tools/build_slot.ps1 -NewPass`; the
command's form is in that script's header. `docs/agents/ui-testing.md`,
"Setting it up", says so.

The Clone Hero server, `tools/ch_mcp` (removed; `git show bac43e1d1:tools/ch_mcp/kit_methods.json`), stays Python until its own task. It
used the old helper's reply cap, which now lives in its own
`tools/ch_mcp/server.py` (removed; `git show b205e16ed:tools/ch_mcp/server.py`), because no commit may add a Python file.
