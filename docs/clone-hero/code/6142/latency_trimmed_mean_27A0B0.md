# latency_trimmed_mean_27A0B0.asm (build 6142, RVA `0x27A0B0`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0x27A0B0 to the last byte before the next method in `script.json` (0x27A2A0), 116 lines. It is a static extension method of class #1123 that takes a list of the calibration's beat entries (class #154) and returns a double (`dump.cs` lines 59563 to 59577). Our name: the trimmed mean.

Plain version: it averages the pressed beats' latencies (press time minus beat time), leaving out any latency more than one standard deviation from the plain average. With no latency left it returns 0.

- Line 27: the plain mean m of the latencies (`latency_mean_279F10.md`).
- Line 32: the standard deviation d about m (`latency_deviation_279D10.md`).
- Lines 58 to 64: skip an entry whose +0x18, the press time, is 0 (a beat nobody pressed).
- Lines 65 and 66: the latency x is the entry's +0x18 minus its +0x10.
- Lines 67 to 74: skip x unless m - d <= x <= m + d.
- Lines 75 to 78: add x to the sum and count it.
- Lines 93 to 97: return the sum over the count; line 108 returns 0 when the count is 0.
