# calibrator_audio_result_2F9BC0.asm (build 6142, RVA `0x2F9BC0`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0x2F9BC0 to the last byte before the next method in `script.json` (0x2F9DB0), 104 lines. It is a `Calibrator` method with a scrambled name (`dump.cs` line 66759). Our name: the audio result step. `Calibrator.Update` calls it at line 298 of `calibrator_update_2FB0B0.asm`, once the audio step's time has passed the end time at `Calibrator+0x68`.

Plain version: it works out the audio calibration, shows it, saves it to the "audio" setting and moves the screen on to the step after the audio result.

- Line 14: the text "Audio Cal: {0} ms press green to calibrate video, or red to try again!".
- Lines 30 to 32: call the trimmed mean (`latency_trimmed_mean_27A0B0.md`) on the list at `Calibrator+0x48`, the list of beat entries.
- Lines 34 to 50: turn the mean into a float, multiply it by 1000.0 (line 36), round it with the `System.Math` call at 0x183031130 (line 47) and cut it to an int (line 50).
- Lines 51 to 63: format that int into the text and set it on the start text at `Calibrator+0x28`.
- Lines 64 to 67: load the setting held at +0x18 of the static fields of the settings class #193 (its TypeInfo, then +0xB8). `settings_load_374D50.asm` creates that setting with the key "audio" (its .md, lines 359 to 378).
- Lines 68 to 85: work out the trimmed mean again, multiply by 1000.0 (line 83) and round (line 85).
- Lines 86 to 89: cut it to an int and store it through the generic int setter 0xFE5F50 (`int_setting_set_FE5F50.md`).
- Line 95: a call of a static method of class #1122 at 0x28C2E0 (`dump.cs` line 59554), not read.
- Line 98: store 2 in the screen's state at `Calibrator+0x44`. In `Calibrator.Update`'s dispatch (lines 15 to 31 of its listing) state 2 runs the code at 0x2FB3AA, the step after the audio result.

Not read here: 0x28C2E0 at line 95, and what the step at state 2 does with green and red.
