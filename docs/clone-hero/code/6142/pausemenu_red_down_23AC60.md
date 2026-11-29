# pausemenu_red_down_23AC60.asm (build 6142, RVA `0x23AC60`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x23AC60 0x40` (14 lines). It is `PauseMenu`'s override of BaseMenu slot 51 (`dump.cs` line 53465), the slot the menu button method calls for Red down (`menu_buttons_1D4BC0.md`). Our name: the pause menu's Red down.

- Line 2: load `PauseMenu.confirmMenu` (+0x138, a `ConfirmationMenu`, `dump.cs` lines 53394 to 53450; `ConfirmationMenu` is a BaseMenu, line 17375).
- Lines 3 and 4: a null confirm menu goes to the runtime's null-reference throw (line 12).
- Lines 5 and 6: compare the confirm menu's byte +0x38 with 0. That byte is `BaseMenu.isActive` (`dump.cs` line 44726 on, the field at 0x38). When it is set, return (lines 10 and 11) and do nothing.
- Lines 7 to 9: otherwise jump to the pause menu's Resume `0x23AC90` (`pausemenu_resume_23AC90.md`).

So Red resumes the song only while no confirmation box is up.
