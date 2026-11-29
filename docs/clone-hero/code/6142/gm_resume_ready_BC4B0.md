# gm_resume_ready_BC4B0.asm (build 6142, RVA `0xBC4B0`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xBC4B0 0x80` (9 lines). It is `GameManager`'s private bool ʺʵʾˁʵʿʷˁʿʲʼ() (`dump.cs` lines 25469 and 25470). Our name: the resume-ready test. The resume finisher (`gm_resume_finish_D1DE0.asm` line 102) wraps it in a `Func<bool>` and waits on it through `UniTask.WaitUntil` (line 116).

- Line 2: load `GameManager.sync` (+0xB0), the song clock object of class #707 (`dump.cs` line 25317).
- Lines 3 and 4: when it is null, jump to line 8, the runtime's null-reference throw.
- Lines 5 to 7: otherwise tail-call the clock's test `0x16C910` (`clock_started_16C910.md`) and return its answer unchanged.
