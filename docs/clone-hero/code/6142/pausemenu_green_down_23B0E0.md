# pausemenu_green_down_23B0E0.asm (build 6142, RVA `0x23B0E0`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x23B0E0 0x1000` (576 lines; the method ends before the last lines, which run into the next method). It is `PauseMenu`'s override of BaseMenu slot 31 (`dump.cs` line 53504), the slot the menu button method calls for Green down (`menu_buttons_1D4BC0.md`). Our name: the pause menu's Green down.

- Lines 1 to 81: the runtime's one-time setup of the strings and method records it uses. The strings are the menu's row names ("Resume", "Restart", "Quit", "Practice", "Skip Song", "Drop Out", "Song Settings", "Options" and others) and the confirmation texts.
- Lines 85 to 89: call `BaseMenu` method `0x1D6590` on the menu, then hash the string it returns (`ComputeStringHash`). Its body was not read; its result is compared with the row names below, so it reads as the highlighted row's text.
- Lines 90 onward: a switch on the hash. Each case compares the string with one row name (`String.op_Equality`) and then acts. For example "Quit" opens a confirmation with "Are you sure you want to quit?" (lines 98 to 120).
- Lines 407 to 421: the "Resume" case. When the string equals "Resume", the method jumps straight to the pause menu's Resume `0x23AC90` (line 421, at 0x23B8D0), with no confirmation.

The other cases were not read one by one.
