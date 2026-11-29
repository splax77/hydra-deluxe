# modifier_name_214DE80: a modifier's display name (build 6142)

Listing: `modifier_name_214DE80.asm` beside this file, made 2026-11-26 (session 246b2b4c) with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`. The method is `public static string ...(modifier, kind)` of the modifiers enum's helper class (`dump.cs` line 548766); the modifier enum's values start at `dump.cs` line 547679.

Plain version: the method turns a modifier value into the name a player reads. Value 4096 gives "Precision Mode", whatever the second argument is.

Lines 8 to 63 load the string literals once. Line 5 keeps the second argument in `dil` and line 6 the modifier in `ebx`. Lines 65 to 84: for a second argument of 6 or 9, 8 gives "All Kicks" and 16 "Deadly Dynamics"; every other value falls through to line 85. Lines 85, 86, 87, 88, 133 and 134 step through the compares for 4096 (above 0x800, not above 0x10000, not above 0x2000), and lines 156 to 162 compare with 0x1000 and return the literal "Precision Mode".

Not read: which menu code calls this method for its labels. A byte scan of the il2cpp and .text sections finds no direct call or jump to it, so any caller reaches it through a table or a delegate.
