# net_connected_145FE0.asm (build 6142, RVA `0x145FE0`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x145FE0 0x80` (5 lines). It is `CHNetManager`'s public bool ʵʵʸʿʹʷʹʸʺʷʹ() (`dump.cs` lines 36355 and 36356; the class is TypeDefIndex 672, line 36274). Our name: the connected test.

- Line 1: compare the byte at +0x38 with 2. That field is a `ConnectionState` (`dump.cs` line 36283), and the enum's values are NotConnected 0, Connecting 1 and Connected 2 (`dump.cs` lines 805466 to 805472).
- Lines 2 and 3: return true only when the state is Connected.

So the "online" test that the pause toggle (`gm_pause_toggle_B9680.asm` lines 57 and 253), `GameManager.Update` (`gm_update_C05A0.asm` lines 77 and 107) and `GameManager.Start`'s body (`gm_start_movenext_D2190.asm` lines 460 and 522) branch on is "this game is connected to an online session". The callers read it from the static `CHNetManager.instance` (`dump.cs` line 36277; for example `gm_update_C05A0.asm` lines 71 to 73). Where the state field is written was not read.
