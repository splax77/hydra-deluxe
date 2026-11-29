# rewired_getbutton_1F3B730: Rewired's Player.GetButton reads stored state (build 6142)

Listing: `rewired_getbutton_1F3B730.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1F3B730 0x200` (52 lines). The method is `Rewired.Player.GetButton(int actionId)` (`dump.cs` line 306991).

Plain version: the same shape as `rewired_getbuttondown_1F39540.md`, ending in a different stored-byte reader. It reads no controller and no clock.

- Lines 11 to 20: the player-is-current check (the player's +0x3C against the statics' +0x80).
- Lines 21 to 28: the same table lookup `0x1EE8D40` for the action's stored record.
- Lines 29 to 36: a tail jump to `0x1ED12B0` (`rewired_action_held_state_1ED12B0.md`); no record returns false.
