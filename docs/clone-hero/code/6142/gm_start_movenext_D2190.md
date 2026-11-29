# gm_start_movenext_D2190.asm (build 6142, RVA `0xD2190`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xD2190 0x2000` (604 lines). It is the `MoveNext` of the async state machine of TypeDefIndex 447, nested in `GameManager` (`dump.cs` lines 25238 to 25250), which `GameManager.Start` runs (the `AsyncStateMachine` attribute at `dump.cs` lines 25446 to 25448). Our name: the Start body. Only the lines that bear on `GameManager+0x158` were read line by line.

- Line 66: rbx = the state machine's `<>4__this` (+0x28), the `GameManager`. Nothing later in the listing writes rbx (it is only pushed and popped at lines 2 and 562).
- Lines 443 to 453: read `GlobalVariables.isPracticeEnabled` (+0x72, `dump.cs` line 55818). Set means practice: jump to line 486.
- Practice, lines 486 to 497: turn on the game object of `GameManager.practiceSectionMenu` (+0x148, `dump.cs` line 25344) and set the byte `GameManager+0x158` to 1 (line 497). This is one of the two writes of that byte found in the DLL.
- Not practice, lines 454 to 485: when the `CHNetManager` connected test (`net_connected_145FE0.md`) is false (line 460), call `GameManager` `0xBF1F0` and let its task run on (`Forget`, lines 463 to 471); `gm_flag158_movenext_D7150.md` reads that task. Either way the practice menu's game object is destroyed (lines 472 to 484), and line 485 jumps past the `+0x158` write to line 498. So outside practice this body does not write `+0x158`; offline, the `0xBF1F0` task does.
- Lines 498 to 515: a `GlobalVariables` call and the `GameManager` method `0xBA0C0`, then the end of the body (line 552 sets the done state).
