# mix_event_add_20E2340 (build 6161, RVA `0x20E2340`, the twin of 6142's `0x213B130`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. The dump does not name it. Its one direct caller is the .mid drum reader, at `mid_drum_reader_21383B0.asm` line 424, which passes the track (`rcx`), the parsed difficulty (`edx`), the text (`r8`) and the tick (`r9`).

Lines 17 to 23: take a mix-event record from the track's pool (+0x28) and get the track's mix-event list (+0x90). Lines 25 to 30: fill the record with `0x21671D0` (`mix_event_init_21671D0.asm`). Lines 31 to 66: add the record to the list (the List.Add fast path, and AddWithResize when full).

`mix_event_init_21671D0.asm` lines 3 to 7 write the difficulty at +0x18, the tick at +0x10 and the text at +0x20. The fifth argument the callers pass (0, at `[rsp + 0x20]`) is not read.

Plain consequence: the same as 6142's `0x213B130`, which writes the same three fields in line (read 2026-12-14 with `ch_facts dis` from the build 6142 `GameAssembly.dll`, `C:\Clone Hero\1.1 june\Clone Hero`; that listing was not kept).
