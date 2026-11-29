# stats_ctor_254830: the stats object's constructor keeps the screenshot folder (build 6142)

Listing: `stats_ctor_254830.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 254830 200` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: when the results screen's stats object is made, it copies the game's screenshot folder into its own read-only field.

The method is class #1037's constructor taking one int (`dump.cs` line 54694). Line 19 stores the int at +0x50 and lines 20 to 30 make the list at +0x58. Lines 31 to 38 read the `GlobalVariables` instance (its static +8), and lines 41 to 43 copy its `screenshotPath` (+0xE8, `dump.cs` line 55844) into the stats object's +0x60. Line 40 throws when there is no instance (the jump to line 49).
