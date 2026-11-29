# drums_player_slot36_339E00: the drums player's queue of timed events (build 6142)

Listing: `drums_player_slot36_339E00.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x339E00 0x100` (35 lines). The method is `DrumsPlayer`'s override of `BasePlayer` slot 36 (`dump.cs` line 10086), a `bool` method taking a time and an `out` time. `BasePlayer.Update` calls slot 36 at its listing line 105 (`baseplayer_update_20A1B0.asm`).

Plain version: with no list set it returns false at once. With a list set it hands the work to `0x1166BE0` (`player_next_cached_time_1166BE0.md`).

- Lines 13 and 14: when the player's field at +0x1F0 is null, jump to lines 28 to 34: return false and set the out time to 0.
- Lines 15 to 22: otherwise call `0x1166BE0` with the player, the time, the out pointer and the list at the +0x1F0 object's +0x60.

What it does not show: what sets +0x1F0. `DrumsPlayer`'s setup `0x33C560` and `BasePlayer` at 0x20A6B3 store to it; neither was traced here.
