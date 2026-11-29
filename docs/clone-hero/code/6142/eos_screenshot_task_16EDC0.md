# eos_screenshot_task_16EDC0: capture, save and say "Screenshot Saved" (build 6142)

Listing: `eos_screenshot_task_16EDC0.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 16edc0 600` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: after a wait, the task has the screen's stats object render and save the picture, then shows a "Screenshot Saved" notice whose text names the saved file.

The method is the MoveNext of `EndOfSong`'s async state machine, the nested class the dump names at line 38663 of `dump.cs`. Line 27 takes the `EndOfSong` object from the state machine's +0x18. On the first step (state not 0), lines 36 to 54 start a wait through the UniTask library (class UniTask, line 38; the timing argument is 0xD, line 43, and which moment of the frame that is was not read) and pause when it is not already done; the resumed step (state 0) enters at line 55. Then lines 60 to 67 call `0x253940` on the `EndOfSong`'s stats object (+0xE8, class #1037), passing the screenshot count (+0xA4) and the screenshot camera `_screenshotCamera` (+0x28). That call returns the saved file's path and the texture (lines 68 and 69), and line 76 destroys the texture. Lines 78 to 91 take the localised text for the key "screenshot_saved_body" and replace "%filepath%" in it with the path. Lines 94 to 100 take the localised title for "Screenshot Saved". Lines 101 to 106 show the notice through `NotificationPopups`' static method `0x108660` (`dump.cs` line 30343), with 3.0 in `xmm3` (line 102) for its float parameter, which defaults to 3 and whose name is obfuscated; that it is the display time was not read.

The saver itself is `screenshot_capture_253940.md`.
