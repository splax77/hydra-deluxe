# rewired_getbuttondown_1F39540: Rewired's Player.GetButtonDown reads stored state (build 6142)

Listing: `rewired_getbuttondown_1F39540.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1F39540 0x200` (52 lines). The method is `Rewired.Player.GetButtonDown(int actionId)` (`dump.cs` line 306997).

Plain version: it checks that the player is still current, looks up the stored record for that action, and hands over to a method that returns a stored byte. It reads no controller and no clock.

- Lines 11 to 20: load `Rewired.ReInput`'s statics and compare the player's number at +0x3C with the statics' id at +0x80; when they differ, lines 37 to 44 run ReInput.CheckInitialized and lines 45 to 49 return false.
- Lines 21 to 28: load the player's data at +0x10 (a null one goes to the stop at line 50) and call `0x1EE8D40` with that data, the player's id at +0x1C and the action id; it indexes tables and returns the action's stored record (`rewired_action_down_state_1ECFF20.md`).
- Lines 29 to 36: a record found is passed on by a tail jump to `0x1ECFF20` (line 36); none found returns false (lines 29 and 30 jump to line 45).

What it does not show: when Rewired writes the stored record; that is in its per-update code (`rewired_update_1F6E430.md` lists the order of the update's calls but not who writes the flags).
