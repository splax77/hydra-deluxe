# drum_pad_mask_20D36A0.asm (build 6142, RVA `0x20D36A0`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x20D36A0 0x300` (175 lines). The note build `0x20D4BE0` calls it (`note_build_20D4BE0.asm` line 187). Our name: the pad mask of a chart note. It returns a 16-bit mask.

- Lines 10 to 16: switch on the byte argument in r8. The jump table at 0x20D3914 (lines 170 to 175 are its bytes, not code) was read from the DLL file: values 6 and 9 go to line 24, values 4, 5, 10, 11 and 14 go to line 79, and every other value up to 14 goes to line 17. Values 6 and 9 are the instrument enum's Drums and ProDrums (`dump.cs` lines 533194 and 533197), so line 24 is the drums case.
- Lines 24 to 39: the drums case reads only the chart note's type at +0x20. Type 13 gives mask 1 (lines 27, 28 and 76 to 78), 14 gives 2 (lines 29, 30 and 73 to 75), and 15, 16 and 17 give 4 or 0x20, 8 or 0x40, and 0x10 or 0x80 by the test `0x214DCA0` (lines 31 to 72, test body not read). Any other type gives 0.
- The drums case never reads the note's flag word. So two chart notes of the same type get the same mask whatever their flags.

The chart reader gives both a .chart N 0 and an N 32 (2x kick) note type 13; the N 32 also gets flag word 8 (`chart_n_handler_213D620.asm` lines 95 to 109). The other cases (lines 17 to 23 and 79 to 155) were not read for this note.
