# latency_mean_279F10.asm (build 6142, RVA `0x279F10`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0x279F10 to the last byte before the next method in `script.json` (0x27A0B0), 91 lines. It is a static extension method of class #1123 that takes a list of the calibration's beat entries (class #154) and returns a double (`dump.cs` lines 59575 and 59576). Our name: the plain mean.

Plain version: the average of press time minus beat time over the beats that were pressed, or 0 when none was.

- Lines 48 to 51: skip an entry whose +0x18, the press time, is 0.
- Line 52: the latency is +0x18 minus +0x10.
- Lines 53 to 56: add it to the sum and count it.
- Lines 71 to 75: return the sum over the count; line 83 returns 0 when the count is 0.
