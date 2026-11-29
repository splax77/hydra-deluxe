# pausemenu_resume_23AC90.asm (build 6142, RVA `0x23AC90`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x23AC90 0x400` (125 lines). It is `PauseMenu`'s private void ʵʲʴʼʺʻʺʹˀʷʷ() (`dump.cs` lines 53495 and 53496). Our name: the pause menu's Resume. It is the one place found that closes the pause menu and then unpauses the song. Which press or menu item calls it was not read.

The fields it reads are `PauseMenu`'s (`dump.cs` lines 53397 to 53443): `gameManager` (+0x120), `confirmMenu` (+0x138), `songDetails` (+0x140), `fader` (+0x1B0), `persistantElementsFader` (+0x1B8), `WasSettingsChanged` (+0x1C8) and the scrambled bools at +0x1D5, +0x1D6 and +0x1D7.

- Lines 3 to 22: the runtime's one-time setup of the strings and method records it uses.
- Lines 23 and 27: when `WasSettingsChanged` is clear, go to line 73.
- Lines 28 to 36: when the game is connected online (`CHNetManager`'s test `0x145FE0`, IN-98), also go to line 73.
- Lines 37 to 72: otherwise build two callbacks on two other `PauseMenu` methods and call a virtual method of `confirmMenu` with the text "You must restart, settings were changed" and the buttons "Restart" and "Quit" (lines 58 to 66), then return. The song stays paused.
- Lines 73 to 76: set the word at +0x1D6 to 0 (the bools at +0x1D6 and +0x1D7) and set Unity's time scale to 1.0 (the constant at line 73, shown as `flt=1.0`).
- Lines 77 to 82: call `CanvasFader`'s method `0x2FC050` on `persistantElementsFader` with true.
- Lines 83 to 89: call two `BaseMenu` methods on the menu, `0x1D57D0` with no argument and `0x1D55B0` with the string "Resume". Their bodies were not read.
- Lines 90 to 96: when `gameManager`'s `RestartAfterPause` (+0xE8) is set, or the bool at +0x1D5 is set, go to line 119.
- Lines 97 to 117: otherwise call `SongDetails`'s method `0x301990` on `songDetails`, call `CanvasFader`'s `0x2FBB70` on `fader` with 0.0, call `BaseMenu`'s `0x1D53F0` with true, and call the pause toggle `0xB9680` on `gameManager` with a null player and a null method record (lines 112 to 117). The game is paused here, so the toggle takes its unpause branch (`gm_pause_toggle_B9680.md`).
- Lines 119 to 122: the other path calls `PauseMenu` `0x23D960` (`dump.cs` line 53549), which is the restart path; its body was not read.
- Line 123: the runtime's null-reference throw.

`0x2FBB70` was read with chdis for this note only as far as its first lines (no listing kept): it switches the fader's game object on and stores its float argument at the fader's +0x3C, so the call with 0.0 is read as a fade towards 0.0. What `0x1D53F0`, `0x1D55B0`, `0x1D57D0`, `0x2FC050` and `0x301990` do was not read.

The pause toggle's unpause branch (`gm_pause_toggle_B9680.asm` lines 247 to 312) never reads `GameManager.pauseMenu` (+0x140). So the menu's fade and its `BaseMenu` calls happen only here, and a caller that runs the toggle on its own unpauses the song but leaves the menu up.
