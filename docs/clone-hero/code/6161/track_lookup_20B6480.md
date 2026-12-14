# track_lookup_20B6480 (build 6161, RVA `0x20B6480`, the twin of 6142's `0x20CFD40`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. The dump does not name it. The .mid drum reader calls it at `mid_drum_reader_21383B0.asm` line 416, with the chart (`rcx`), the instrument byte (`edx`) and the parsed difficulty (`r8d`).

Lines 7 and 8 keep the difficulty in `ebp` and the instrument in `r14`. Lines 18 to 25: get the track's index from `0x253FF0` (`track_index_253FF0.asm`), passing the difficulty in `edx` and the instrument in `r8d`; -1 throws `Invalid difficulty` (lines 66 to 82). Lines 26 to 35: read that slot of the chart's track list (+0xD0). Lines 36 to 53: if the slot is empty, make a new track for that instrument and difficulty with `0x21576B0` and store it there. Lines 54 to 65: return the track in that slot.

`track_index_253FF0.asm` lines 5 and 6 take the instrument (`r8b`) into `edi` and the difficulty (`dl`) into `ebx`. A difficulty of 0xFF returns -1; otherwise lines 19 to 21 return the instrument times a stride (+0x60 of the class's static fields) plus the difficulty.

Plain consequence: the same as 6142's `0x20CFD40`, which works the same sum out in line. So each difficulty has its own track.
