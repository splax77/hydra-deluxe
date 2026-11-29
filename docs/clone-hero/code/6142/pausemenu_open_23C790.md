# pausemenu_open_23C790.asm (build 6142, RVA `0x23C790`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x23C790 0x400` (55 lines). It is a public `PauseMenu` method (`dump.cs` line 53594), the one the pause toggle calls when it pauses (`gm_pause_toggle_B9680.asm` lines 157 to 171). Our name: the pause menu's open.

- Lines 4 to 6: call `BaseMenu` method `0x1D66B0` on the menu (body not read).
- Lines 7 to 11: call `SongDetails` method `0x301A10` on `PauseMenu.songDetails` (+0x140).
- Lines 12 to 17: call `CanvasFader` method `0x2FC050` on `PauseMenu.persistantElementsFader` (+0x1B8) with true.
- Lines 18 to 23: call `CanvasFader` method `0x2FC4E0` on `PauseMenu.fader` (+0x1B0) with 0.0 in xmm1.
- Lines 24 to 27: call `BaseMenu` method `0x1D53F0` on the menu with false.
- Lines 28 to 43: walk the array `PauseMenu.seekNavIconObjs` (+0x1C0) and call `GameObject.SetActive` with false on each entry.
- Lines 44 to 48: return. Lines 49 to 52 are the runtime's range and null-reference throws.

The field names are `dump.cs` lines 53394 to 53450. The callees' bodies were not read, so what each call draws is not known. The method reads no press and no Rewired player.
