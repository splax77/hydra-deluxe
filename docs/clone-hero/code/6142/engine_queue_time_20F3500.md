# engine_queue_time_20F3500: the engine adds a time to a list of doubles (build 6142)

Listing: `engine_queue_time_20F3500.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x20F3500 0x200` (60 lines). `baseplayer_update_20A1B0.asm` line 164 calls it with `songTime` and a bool of 0, after the frame update of the frame's single call (the `dil` test at lines 144 to 145 sends loop-run frames past it). The method is a plain instance method on the engine class #8288 (`dump.cs` lists it just before the engine's frame update).

Plain version: given a time, it appends the time to the `List<double>` at the engine's +0x188 unless a count check on that list says it is already there (lines 16 to 24: the list's count at +0x18 compared with a count call). The call at line 40 is the list's `AddWithResize`; lines 46 to 60 are the fast path that writes the time into the list's array when it has room.

What it does not show: how the list at +0x188 relates to the list at +0x180 that `0x20F6FF0` consumes (`docs/audit/drum-lanes/play/f20f6ff0_next_event.asm`), so whether this method is what queues the earlier times that the nested frame updates run at was not read.
