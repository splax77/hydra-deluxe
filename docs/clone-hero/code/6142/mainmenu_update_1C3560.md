# mainmenu_update_1C3560.asm (build 6142, RVA `0x1C3560`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1C3560 0x400` (228 lines; the method goes on past the last line). It is `MainMenu.Update`, the override of BaseMenu slot 47 (`dump.cs` lines 42840 and 42841; the class is TypeDefIndex 788, line 42723). Only lines 1 to 112, the Space key part, were read for this note.

- Lines 34 and 37 to 39: call Unity's Input.GetKeyUp with key code 0x20 and skip to line 112 when it is false. Key code 32 is Unity's Space key (`dump.cs` line 691762). So this is Unity's own key read, on the frame the key is released.
- Lines 40 to 51: skip when the `ColorProfileEditor` test `0xA4590` or the `SongPathsManager` test `0x101220` returns true (bodies not read; by their classes, a colour-profile editor or the song-paths screen is open).
- Lines 52 to 58: skip when `MainMenu.controlMapper` (+0x140, a Rewired `ControlMapper`, line 42723 on) is already open.
- Lines 59 to 65: skip when that ControlMapper component is not enabled.
- Lines 66 to 103: walk a list held by `GlobalVariables`' statics, and for each entry that passes the test `0x337540` make a virtual call (table offset 0x468) on the object at the entry's +0x20. None of these was read.
- Lines 104 to 108: call Rewired's ControlMapper.Open (`0x58640`) on the control mapper.
- Lines 109 to 111: show the mouse cursor (Unity's Cursor.set_visible with true).
