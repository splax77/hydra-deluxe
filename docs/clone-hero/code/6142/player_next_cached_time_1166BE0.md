# player_next_cached_time_1166BE0: the next timed item at or before the song time (build 6142)

Listing: `player_next_cached_time_1166BE0.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1166BE0 0x200` (47 lines). `drums_player_slot36_339E00.asm` line 22 calls it. The method is `BasePlayer<TInputs>`'s instance for the drums inputs record (`dump.cs` lines 53229 to 53241 style: the generic instance's RVA).

Plain version: the player keeps an index at +0x84 into a list. When the list's next item has a time at or before the song time, the method hands that time back through the out argument, moves the index on by one and returns true. Otherwise it returns false with the out time 0.

- Lines 8 and 9: the list is the argument in `rdx`; a null one goes to the null-reference stop at lines 45 to 47.
- Lines 10 to 12: when the index at +0x84 has reached the list's count at +0x18, jump to lines 38 to 44 and return false with the out time 0.
- Lines 13 to 20: fetch the item at the index through the generic list's `get_Item` (line 19); its time is the double that lands at `[rsp+0x30]`.
- Lines 21 to 29: when the song time (`xmm6`) is below the item's time, return false with the out time 0.
- Lines 30 to 37: otherwise store the item's time through the out pointer, add 1 to +0x84 and return true.

What it does not show: what fills the list or resets the index.
