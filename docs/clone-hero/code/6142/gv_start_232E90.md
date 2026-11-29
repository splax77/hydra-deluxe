# gv_start_232E90: GlobalVariables.Start sets the screenshot folder (build 6142)

Listing: `gv_start_232E90.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 232e90 1000` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method. Only the screenshot folder is explained here.

Plain version: the screenshot folder is "Screenshots" inside the folder the game's data-folder method returns, the same method the settings loader joins with "settings.ini".

Line 50 is the first-call setup of the string "Screenshots". Line 110 calls `0x307B40`, a static method of the static class #1302 (`dump.cs` line 67884) that takes no argument and returns a folder path. Lines 116 to 119 join that folder with "Screenshots" through Path.Combine, and lines 120 to 123 store the result in `GlobalVariables.screenshotPath` (+0xE8). Lines 125 to 133 do the same with "Replays" for `replayPath` (+0xF0). Line 136 hands the screenshot path to `0x3081C0`, which was not read.

The settings loader calls the same `0x307B40` and joins its result with "settings.ini" (`settings_load_374D50.asm` lines 263 to 272). So the screenshots go to a "Screenshots" folder beside settings.ini. Page 7's IN block on `profiles.ini` names that folder as `Documents\Clone Hero` on Windows; this listing does not show which folder `0x307B40` returns.
