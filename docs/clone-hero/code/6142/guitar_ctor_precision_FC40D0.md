# guitar_ctor_precision_FC40D0.asm (build 6142, RVA `0xFC40D0`)

Made 2026-12-08 with mingw `objdump -d -M intel` on the installed 6142 `GameAssembly.dll` (MD5 106e15e5bf799ea62f916e8ceaf38bc6), RVAs `0xFC40D0` to `0xFC415B` (22 lines). It is the window part of the constructor of the guitar engine's abstract base, class #8544 (constructor RVA `0xFC3B20`, which starts well above this slice). The Ghidra decompile holds no function at `0xFC3B20`.

Plain words: when the precision bit is set, turn on the neighbour-gap window and set guitar's own clamps; in every mode, set the whole window to twice the back value.

- Line 4: `edx = 0`, used at line 17.
- Lines 5 and 6: `test [engine+0x198], 0x1000` (the precision bit, the same one the drum constructor tests). `jbe` jumps when the bit is clear, so lines 7 to 17 run only in precision mode.
- Line 8: `[engine+0x41] = 1`, the byte that sends the per-note window routine down the neighbour-gap branch (TM-17). Nothing in this slice writes it in normal mode.
- Lines 7 and 9: `[engine+0x30]` (back) = 0x3faae147ae147ae1, the double 0.0525.
- Lines 10 to 16: four fields at `+0x358` to `+0x370`; what reads them was not traced.
- Line 17: `[engine+0x38]` (front) = 0.
- Lines 19 to 21: `[engine+0x20] = 2 * [engine+0x30]`: 0.105 s in precision mode, 0.14 s in normal mode, where `+0x30` keeps the 0.07 the base constructor stored (`engine_ctor_20F79E0.asm` lines 29 to 33, the double 0x3fb1eb851eb851ec).
