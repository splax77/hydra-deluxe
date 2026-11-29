# session_start_movenext_FF5E90.asm (build 6142, RVA `0xFF5E90`)

Made 2026-11-26, session 246b2b4c, with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) from `C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll`, from 0xFF5E90 to the last byte before the next method in `script.json` (0xFF6820), 529 lines. It is one generic copy of `MoveNext` of the state machine struct #265 (`dump.cs` lines 16575 to 16596), whose fields are the state, the builder, its owner, `chartData`, `songHash` and a cancellation source. It is the state machine of the slot-10 method of class #268 that takes the chart bytes and the song hash (`dump.cs` lines 16864 to 16866). The lambda of the closure class #252 is named `<StartSession>b__0` (`dump.cs` line 16006), which is where the name StartSession comes from. Our name: the leaderboard session start.

Plain version: it logs "Starting leaderboard session" and fills a closure with the session token, the chart, the song hash, both calibrations and the hardware id. That closure's class names the two calibration fields audioCalibration and videoCalibration.

- Lines 41 to 49: first-call setup of the strings "No valid main player found for leaderboard session", "Starting leaderboard session", "Successfully started leaderboard session with ID: ", "sessionToken" and "StartSession timed out after 5 seconds".
- Lines 73 and 74: allocate a new object and keep it in rsi.
- Lines 84 to 93: copy the state machine's owner into its +0x10, `chartData` into its +0x20 and `songHash` into its +0x28.
- Lines 126 and 127: log "Starting leaderboard session".
- Lines 128 to 134: read the int at +0x10 of the setting at +0x18 of the settings class #193's statics (the "audio" setting, `settings_load_374D50.md` lines 359 to 378) into the closure's +0x30.
- Lines 135 to 141: read the int of the setting at +0x20 (the "video" setting, the same .md, lines 379 to 399) into the closure's +0x34.
- Lines 142 to 147: store `UnityEngine.SystemInfo.GetDeviceUniqueIdentifier` at +0x38.
- Lines 148 to 154: store `UnityEngine.PlayerPrefs.GetString("sessionToken")` at +0x18.

Which class the object at line 74 is: the closure class #252 lists its fields in the order the owner, `sessionToken`, `chartData`, `songHash`, `audioCalibration`, `videoCalibration`, `hardwareId` (`dump.cs` lines 15996 to 16002). Laid out in that order they sit at +0x10, +0x18, +0x20, +0x28, +0x30, +0x34 and +0x38, which are exactly the stores above. The dump gives these generic fields no offsets of their own, so the match is by layout. The interface `ISongSessionService` (#1050) takes `StartSongSession(sessionToken, chartData, songHash, int audioCalibration, int videoCalibration, hardwareId)` (`dump.cs` line 56046).

Not read: the closure's lambda (its generic copies start at 0x100A270, `dump.cs` lines 16008 to 16020), which makes the call itself, so that it passes those fields unchanged to `StartSongSession` is not shown here.
