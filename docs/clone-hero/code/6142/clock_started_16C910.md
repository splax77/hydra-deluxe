# clock_started_16C910.asm (build 6142, RVA `0x16C910`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x16C910 0x80` (5 lines). It is the song clock's (class #707) public bool ˀʽˁˁʸʵʲʻʺʷʻ() (`dump.cs` lines 38560 and 38561). Our name: the clock-started test.

- Line 1: load the raw clock, the double at +0x38 (TM-47).
- Lines 2 and 3: compare it with the double at +0x58 and return true when the raw clock is at or above it (`setae`). A NaN on either side gives false.
- The constructor stores -(delay / ratio) at +0x58 (`clock_ctor_16C9A0.md`, line 32 of its listing), and the clock reads audio position / ratio plus +0x58, so +0x58 is the clock time at which the audio file's position is 0 (TM-05). The test is therefore true once the raw clock has reached the start of the audio. The raw clock starts at -1.0, or at +0x58 minus 1.0 when +0x58 is below -1.0 (TM-11), so at song start the test is false until the raw clock has risen to +0x58, unless +0x58 is exactly -1.0.

Callers seen in the listings: the pause toggle (`gm_pause_toggle_B9680.asm` line 96, before the audio pause), its twin (`gm_score_disabled_4_B5F90.asm` line 92), `GameManager.Update` (`gm_update_C05A0.asm` line 114, on its online branch), the resume-ready test (`gm_resume_ready_BC4B0.asm` line 7) and `0xBEB50` (`gm_video_time_BEB50.asm` line 115). Callers outside these listings were not searched.
