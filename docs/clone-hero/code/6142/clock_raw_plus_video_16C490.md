# clock_raw_plus_video_16C490.asm  (build 6142, RVA 0x16C490, #707, video-time getter)
Made with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), 2026-10-30, session b02ab3e6. Lines 2-4: return +0x50 (video minus audio) plus the raw clock (+0x38). So video time = songTime + the video calibration.
