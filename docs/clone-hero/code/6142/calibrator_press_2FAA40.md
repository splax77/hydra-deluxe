# calibrator_press_2FAA40.asm (build 6142, RVA `0x2FAA40`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0x2FAA40 to the last byte before the next method in `script.json` (0x2FABE0), 98 lines. It is a `Calibrator` method with a scrambled name (`dump.cs` line 66768). Our name: the calibration press capture. `Calibrator.Update` calls it on every frame of the audio step and of the video step (`calibrator_update_2FB0B0.asm` lines 291 and 93), right after it stores the step's time, Time.realtimeSinceStartup minus the step's start at `Calibrator+0x38`, at `Calibrator+0x40` (lines 285 to 290 and 86 to 92).

Plain version: when any button is pressed within 1 s of a beat, it marks that beat as pressed, stores the press time on it, and hands the press time minus the beat time to the latency graph.

The list at `Calibrator+0x48` holds entries of class #154 (`dump.cs` line 9932), each with a double at +0x10, a double at +0x18 and a bool at +0x20. This method reads +0x10 as the beat's time and writes the press into +0x18 and +0x20. What builds the list was not read.

- Line 21: load the step's time t from `Calibrator+0x40`.
- Lines 19 to 30: return when the first entry's +0x10, minus 0.5, is above t (the press is more than 0.5 s before the first beat).
- Lines 31 to 46: return when t is above the last entry's +0x10 plus 0.5.
- Line 49: call the `Calibrator` method 0x2F9E70 (`dump.cs` line 66750), which returns one entry. Which entry it picks was not read.
- Lines 59 and 60: return when that entry's +0x20 is already set (the beat was already pressed).
- Lines 61 to 66: return unless the distance between t and the entry's +0x10 is below 1.0 s.
- Lines 67 to 76: return unless `Rewired.Player.GetAnyButtonDown` is true for the Rewired player at +0x18 of the object at `Calibrator+0x58`.
- Lines 79 and 80: set the entry's +0x20 and store t at its +0x18.
- Lines 81 to 89: pass t minus the entry's +0x10 to the `LatencySpreadDisplay` method 0x2D60F0 (`dump.cs` line 62728), the graph at `Calibrator+0x30`.
