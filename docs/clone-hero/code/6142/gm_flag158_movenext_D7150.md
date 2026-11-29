# gm_flag158_movenext_D7150.asm (build 6142, RVA `0xD7150`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xD7150 0x2000` (268 lines). It is the `MoveNext` of the async state machine of TypeDefIndex 442, nested in `GameManager` (`dump.cs` lines 25070 to 25080), the body of `GameManager`'s private UniTask ʽʼʴʹˀʾʲʼʼʲʵ() at RVA `0xBF1F0` (`dump.cs` lines 25515 to 25517). The Start body calls it offline, outside practice (`gm_start_movenext_D2190.md`). Our name: the song-start task.

- Line 27: r15 = the state machine's `<>4__this` (+0x18), the `GameManager`.
- Lines 26 to 43: the state number picks the step: 0 resumes after the first wait (line 103), 1 after the second (line 160), anything else starts at line 44.
- Lines 44 to 102: call `GameManager` `0xBD520`, then await a `FadeBehaviour` task (line 56, not read).
- Lines 103 to 159: await UniTask's Delay (RVA `0x272E770`) with 250 (0xFA) milliseconds, `ignoreTimeScale` true and the timing 8 (lines 110 to 117; the overload is `dump.cs` lines 607840 and 607841).
- Lines 160 to 165: set the byte `GameManager+0x158` to 1 (line 165). This is the other of the two writes of that byte found in the DLL.
- Lines 166 to 207: call `GameManager` `0xB6570` and a static method `0x1A6EF0` with 1.0 (neither read), then walk the players (`GameManager+0x58`) and make one virtual call on each active player's `BaseNeckController`.
- Lines 208 to 225: call `GameManager` `0xBEA90`, which starts the resume finisher (`gm_resume_finish_D1DE0.md`), turn its task into a coroutine, start it and keep it at `GameManager+0x150`, the coroutine slot the pause toggle stops (`gm_pause_toggle_B9680.asm` lines 124 to 129). So offline, outside practice, the song's start runs the same finisher as an unpause: it clears `isPaused`, waits for the clock-started test and plays the audio.
