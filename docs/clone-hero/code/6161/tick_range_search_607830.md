# tick_range_search_607830 (build 6161, RVA `0x607830`, the twin of 6142's `0x5FAD90`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`, with the 6161 dump for names. The 6161 dump names `0x607830` as the shared `<object>` copy of the same generic method as 6142's `0x5FAD90` (`dump.cs` lines 530538 to 530542). The disco step calls it at `disco_apply_2155A00.asm` line 192, with the start tick in `rdx` (line 191) and the end tick minus 1 in `r8` (line 189).

Plain words: binary-search a tick-sorted span for the first and last items whose start tick (+0x10) lies in [low, high], and return (-1, -1) when none does. Here `rbp` is low, `r12` is high and `r15` is the span (lines 7 to 10).

Lines 19 to 22: low above high, or an empty span, returns (-1, -1) (lines 129 to 136). Lines 32 to 55: a lower-bound search; an item whose tick is below low moves the low end past it (line 53), and any other item moves the high end to it (line 49). Lines 56 to 66: if the item found is still below low, return (-1, -1) (lines 123 to 128). Lines 73 to 94: an upper-bound search from there; an item whose tick is at or below high moves the low end to it (line 91), and any other moves the high end below it (line 90). Lines 95 to 102: if the item found is above high, the last index is -1, and then both are -1 (lines 106, 107 and 120 to 122). Lines 103 to 119: return (first, last).

Plain consequence: the same rule as 6142's `../6142/tick_range_search_5FAD90.md` (NL-20). A section covers the notes whose tick lies from the start tick to the end tick minus 1, both ends included. The compiler used conditional moves here where 6142 used branches; the searches and the bounds are the same.
