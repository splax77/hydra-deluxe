# leaderboard_hash_movenext_3BD710.asm (build 6142, RVA `0x3BD710`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x3BD710 0x400` (212 lines). It is the `MoveNext` of an async state machine (`dump.cs` lines 19032 and 19033; the struct is TypeDefIndex 303, line 19017). Our name: the leaderboard hash coroutine.

- Lines 34 to 41: the runtime's one-time setup loads the texts "TrackHash: ", "SongHash: ", "Failed to compute leaderboard hashes." and "TempoMapHash: ".
- Line 76: the call to the `GlobalVariables` method `0x235AD0` (at 0x3BD88C), the same method `SongOptions`' leaderboard case calls (`songoptions_green_297240.md`).
- Lines 81 to 100: after the call, build texts from "TempoMapHash: ", "TrackHash: " and "SongHash: ".

So this caller uses `0x235AD0`'s three out strings as the leaderboard's tempo-map, track and song hashes. The rest of the state machine was not read.
