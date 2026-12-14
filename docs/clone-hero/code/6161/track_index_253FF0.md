# track_index_253FF0 (build 6161, RVA `0x253FF0`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. The track lookup `track_lookup_20B6480.asm` calls it at line 22, with the difficulty in `dl` and the instrument in `r8b`.

Lines 5 and 6 take the instrument into `edi` and the difficulty into `ebx`. Lines 11 and 12: a difficulty of 0xFF returns -1 (lines 26 to 30). Lines 18 to 21 return the instrument times a stride, read from +0x60 of the class's static fields, plus the difficulty.

6142 has no such helper: its track lookup `0x20CFD40` works the same sum out in line (`../6142/track_lookup_20CFD40.asm`).
