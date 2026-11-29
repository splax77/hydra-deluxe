# psm_mods_filter_333620: the leaderboard filter's test on a menu modifier (build 6142)

Listing: `psm_mods_filter_333620.asm` beside this file, made 2026-11-26 (session 246b2b4c) with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`. The method is `internal bool ...(m)` of the nested class `PlayerSelectionMenu.<scrambled>` (TypeDefIndex 1428, `dump.cs` lines 72807 to 72817), whose one field `disallowed` is at `+0x10`.

Plain version: the test keeps a modifier when it is not in the `disallowed` array. `psm_mods_list_32CE60.asm` builds the closure, puts the array in it and passes this test to `Where` when the online leaderboards are on.

Lines 11 to 14: the Linq Contains call on the array at `this+0x10` with the modifier. Line 16: `xor al, 1` turns the answer round, so the test is true when the modifier is not in the array.

The arrays it is given: `psm_mods_list_32CE60.asm` lines 42 to 60 make a one-value array holding 8 (`AllTaps`) when the menu byte `+0x242` is set, else a three-value array filled by `InitializeArray` from the static field `7FCC07...` (`dump.cs` line 27242, metadata offset 0x8593D0). Its 12 bytes in `C:\Clone Hero\1.1 june\Clone Hero\Clone Hero_Data\il2cpp_data\Metadata\global-metadata.dat` at 0x8593D0, read 2026-11-26 as little-endian 32-bit values, are 16, 16384 and 8192: `AllOpens`, `AutoStrum` and `DrunkMode` (`dump.cs` lines 547684, 547694 and 547693). Neither array holds 4096 (`PrecisionMode`, line 547692), so the filter keeps Precision Mode.
