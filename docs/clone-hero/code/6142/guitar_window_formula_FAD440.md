# guitar_window_formula_FAD440.asm (build 6142, RVA `0xFAD440`)

Made 2026-12-08 with mingw `objdump -d -M intel` on the installed 6142 `GameAssembly.dll` (MD5 106e15e5bf799ea62f916e8ceaf38bc6), the whole function (6 lines). The scout of session 6ffe6366 read it as the slot 19 override of class #8544, the abstract base of the five-fret guitar engine #8655 and the GHL engine #8289; the slot was taken from `dump.cs` near line 544794 and was not re-read when this listing was made.

Plain words: the guitar window formula, a straight line: whole window in seconds = (x × 1000 × 0.552381 + 42) / 1000, with x the summed half-gaps in seconds.

- Line 1: `x * 1000.0` (the double at 0x183064c28, bytes 0x408f400000000000).
- Line 2: times 0.552381 (0x183067020, bytes 0x3fe1ad18d25edd05).
- Line 3: plus 42.0 (0x183067028, bytes 0x4045000000000000).
- Line 4: divided by 1000.0.
- Lines 5 and 6: return it. No clamp.
