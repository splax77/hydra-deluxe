# latency_deviation_279D10.asm (build 6142, RVA `0x279D10`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0x279D10 to the last byte before the next method in `script.json` (0x279F10), 113 lines. It is a static extension method of class #1123 that takes a list of the calibration's beat entries (class #154) and a double, and returns a double (`dump.cs` lines 59567 to 59569). Our name: the standard deviation.

Plain version: the sample standard deviation of the pressed beats' latencies about the mean it is given.

- Line 8: keep the mean it is given (the second argument) in xmm8.
- Lines 54 to 57: skip an entry whose +0x18, the press time, is 0.
- Lines 58 to 61: add (+0x18 minus +0x10 minus the mean) squared to the sum.
- Lines 63 and 64: count the entry.
- Lines 85 to 88: divide the sum by the count minus 1.
- Line 93: return the square root; lines 89 to 91 and 102 and 103 send a negative value to the call at 0x183031390 instead, which was not read.
- Line 105: return 0 when the count is 0.
