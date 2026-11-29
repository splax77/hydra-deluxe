# gm_resume_finish_D1DE0.asm (build 6142, RVA `0xD1DE0`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xD1DE0 0x1000` (205 lines). It is the `MoveNext` of the async state machine of TypeDefIndex 445, nested in `GameManager` (`dump.cs` lines 25176 to 25188; our name ResumeFinisher in `names-6142.tsv`), which `GameManager` `0xBEA90` starts. The rewind coroutine `0xD9B90` and `0xC04C0` both call `0xBEA90`, and so does the song-start task offline, outside practice (`gm_flag158_movenext_D7150.asm` line 211). Our name: the resume finisher.

- Lines 23 to 26: on the first step (state not 0) go to line 77.
- Line 79: set `GameManager.isPaused` (+0x90) to 0. This is the only write of 0 found outside the toggle's online branch.
- Lines 80 to 97: when `songTime` (+0x70) is at or past `songLength` (+0x50) minus 1.0 and practice is off, skip to the end (line 59) without playing the audio.
- Lines 98 to 123 and on: otherwise wait, through `UniTask.WaitUntil`, for the `GameManager` test `0xBC4B0` to be true, and return. Line 102 names that test as the `Func<bool>`'s method and line 103 binds it to the `GameManager`. The test takes `GameManager.sync` and tail-calls the clock-started test `0x16C910` (`gm_resume_ready_BC4B0.md`), which is true once the raw clock (+0x38) reaches +0x58, the clock time of audio position 0 (`clock_started_16C910.md`). Line 79 has already cleared `isPaused`, so `GameManager.Update` ticks the clock again while this waits (`gm_update_C05A0.md`).
- Lines 35 to 57: on the next step, call `BassAudioManager` `0x36B440` with true, which plays the song's stream (`bass_resume_36B440.asm`), then the song background's resume.
