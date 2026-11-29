# eos_update_163BB0: the results screen's per-frame update (build 6142)

Listing: `eos_update_163BB0.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 163bb0 1000` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: every frame the results screen is up, the game walks its players. For each one it takes a screenshot when that player presses the screenshot button, or when `auto_screenshot` is on and no screenshot has been taken on this screen yet. So with the setting on, the first frame that reaches a player takes one screenshot, and later frames do not take another.

The method is `EndOfSong.Update`, RVA 0x163BB0 (`dump.cs` line 38751). Lines 41 to 55 leave the player loop out for the frame when a fade check passes, when the confirmation menu's (+0xA8) byte +0x38 is set, or when the drums options menu (+0xF0) is active and enabled. Lines 64 to 87 walk `GlobalVariables.playerList` (+0x38 of the `GlobalVariables` instance), and lines 85 to 92 skip a player when the first check `0x337540` is false (`globals_any_bot_235A40.md` says what it tests: the player has a Rewired player, or its remote byte is set) or the second check `0x337720` is true (not read). Lines 116 to 170 handle buttons 0, 2, 3 and 4.

Lines 175 to 190 are the screenshot test. Line 176 asks whether the player pressed button 6, and a press jumps straight to the call. Otherwise lines 179 to 183 read the setting at the settings class's (#193) static +0x130, which is `auto_screenshot` (`settings_load_374D50.asm` lines 2131 to 2141), through the on/off getter `0x210BF30` (`setting_bool_get_210BF30.md`). When it is on, line 186 compares the screen's screenshot count at `EndOfSong`'s +0xA4 with `r12d`, which line 71 set to 0. Only when the count is 0 does line 190 call the screenshot method `0x161A90` (`eos_screenshot_161A90.md`), and that method adds one to the count.

The screen's twin of this method, `0x160BA0`, holds the same test (its call to `0x161A90` at 0x160EC4); a byte scan of il2cpp and .text found no direct caller of it, so this listing is the one cited.
