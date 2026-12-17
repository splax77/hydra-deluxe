# break_list_build_20D4440: the list of breaks the countdown runs over (build 6142)

Listing: `break_list_build_20D4440.asm` beside this file, made 2026-12-16 (session 7da1a307) with Visual Studio's `dumpbin /DISASM:NOBYTES`. An address it prints as `820DA350` is the DLL's load address `0x180000000` plus the RVA.

Plain version: it walks the note list and makes one break for each gap longer than 10 seconds. A big rock ending inside a gap cuts the gap in two.

The method takes the chart, the note list (`rdx`), the list of ending windows (`r8`, kept in `r14`) and the beat timeline (`r9`). The note builder calls it at 0x20D3512 (`note_builder_20D2EA0.md`) and passes as `r8` the list that `0x20D26A0` returned at 0x20D345C. That is the ending-window list of `fill_windows_build_20D26A0.md`, so ordinary Star Power fills are not in it.

Two constants are read at lines 70 and 72. Read from the DLL file, `0x3066280` is the double -1.0 and `0x30643C0` is the double 10.0.

The loop starts at index -1, so the first gap runs from time 0 to the first note (lines 75 and 79 to 83). For any other index the gap starts at the note's end time, +0x30 (line 91), and ends at the next note's start time, +0x28 (line 102). After the last note the gap's end is -1.0 (line 104) and the loop stops (lines 131 to 133), so nothing after the last note makes a break. Lines 134 to 137 keep the latest end time seen so far in xmm11, and the length is measured from that. The stored start is not xmm11: it is xmm7, the end of the note at the loop's index, loaded at line 91 and stored at line 256. When that note ends before an earlier note does, the break starts at the nearer end and its end (start plus length) falls before the next note.

Lines 144 to 155 skip windows that start at or before the gap's start. Lines 160 to 178 test whether the next window starts inside the gap. When it does, lines 179 to 219 make the window's start the end of the first part, and the window's end the start of the second part.

Lines 237 to 240 take the length of the first part and skip it unless it is above 10.0 (`comisd` then `jbe`, so exactly 10.0 makes no break). Lines 254 to 259 store the break: start time +0x10, length in seconds +0x18, start tick +0x20, and two measure counts at +0x30 and +0x34. The +0x34 count is `0x20DA350` asked for the break's end (lines 241 to 246). Lines 279 to 286 do the same length test for the second part, and lines 287 to 319 store it.
