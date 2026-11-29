# rewired_action_lookup_1EE8D40: Rewired's table lookup for an action's stored record (build 6142)

Listing: `rewired_action_lookup_1EE8D40.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1EE8D40 0x200` (69 lines). `rewired_getbuttondown_1F39540.asm` line 28 and `rewired_getbutton_1F3B730.asm` line 28 call it with the player's data (`rcx`), the player's id (`edx`), the action id (`r8d`) and a bool (`r9b`) that is 1.

Plain version: it only indexes tables. It turns the action id into a row, reads a column number from the row, and returns the record found at row and column in a second table (or in a third when the player id is 9999999, 0x98967F). A missing row or column returns null at the end of the listing. It reads no controller and no clock.

- Lines 1 to 13: load the first table at +0xD8 and test the action id against its size at +0x34 (an id below 0 or above it returns null).
- Lines 14 to 25: load the row at the action's index, then its column number at +0x1C (a negative one returns null).
- Lines 26 to 36: for an ordinary player id, load the second table at +0x60 and return the entry at row times width plus column.
- Lines 37 to 42: for player id 9999999, return the entry at the column in the table at +0x58.

What it does not show: what fills the tables; the null returns go to the end of the listing.
