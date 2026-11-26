# eos_screenshot_161A90: the results screen takes a screenshot (build 6142)

Listing: `eos_screenshot_161A90.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 161a90 300`, the whole method.

Plain version: this is the one method that takes a results-screen screenshot, for the button and for `auto_screenshot` alike. It does nothing when scoring is switched off or when a player is a bot; otherwise it counts the screenshot, hides the screen's screenshot prompt, and starts the task that captures and saves the picture.

The method is `EndOfSong`'s public method at RVA 0x161A90 (`dump.cs` line 38745). Lines 9 to 20 hide the drums options menu (+0xF0). Lines 22 to 31 return early when `GlobalVariables.scoreDisabled` (+0x7C of the instance) is not 0. Lines 32 to 43 return early when `GlobalVariables`'s method `0x235A40` returns true; that method is the "does any player play as a bot" test (`globals_any_bot_235A40.md`, IN-39 on page 7). Line 44 adds one to the screenshot count at `EndOfSong`'s +0xA4, the count `EndOfSong.Update` tests (`eos_update_163BB0.md`). Lines 45 to 49 hide the `screenshot` GameObject (+0xD0). Lines 50 to 86 start the async task whose MoveNext is `0x16EDC0` (`eos_screenshot_task_16EDC0.md`) and let it run on (UniTaskExtensions.Forget, line 86). Lines 87 to 107 call `0x122670` on each of the screen's stats boxes (+0xD8).
