# songoptions_green_297240.asm (build 6142, RVA `0x297240`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x297240 0x1400` (1067 lines; the method goes on past the last line). It is `SongOptions`' override of BaseMenu slot 31 (`dump.cs` lines 7083 and 7084; the class is TypeDefIndex 112, line 7002, a BaseMenu), so it runs on Green down (`menu_buttons_1D4BC0.md`). Only the "See Online Leaderboard" case was read for this note.

- Lines 868 to 875: one case of a switch on a row's text: when the text equals "See Online Leaderboard", go on; otherwise go back to the switch.
- Lines 876 to 933: get a `SongEntry` and a player object and pass them, with three out-string slots on the stack, to the `GlobalVariables` method `0x235AD0`. Its declaration is `bool (SongEntry, <player class>, out string, out string, out string)` (`dump.cs` lines 55969 and 55970).
- Line 934: the call to `0x235AD0`, at 0x2983C3.
- Lines 935 to 948: when it returns true, join "https://leaderboard-frontend.pages.dev/scores/" with the first out string (String.Concat) and open that address in the browser (`Application.OpenURL`, line 948).

So this caller of `0x235AD0` opens the song's online leaderboard page. It does not start a song.
