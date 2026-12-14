# chart_e_handler_20E3DF0 (build 6161, RVA `0x20E3DF0`, the twin of 6142's `0x213CAF0`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`, with the 6161 dump for names. It handles one `E` line of a .chart track. The 6161 dump gives it the same obfuscated method name and the same arguments as 6142's `0x213CAF0` (`dump.cs` line 541526). A scan of the DLL for direct calls finds one caller, at `0x20E47D1`.

Lines 36 to 43: the first call loads the strings `solo`, `mix`, `soloend` and `[mix`. Lines 64 to 83: walk to the first LF, or a CR followed by LF, so the line ends there. Line 111: MemoryExtensions.Trim on the cut-out line. Lines 113 and 114: in the flag-only pass (`isScanning`, the byte at +0xC of the line state) nothing is recorded.

Lines 117 to 142: does the trimmed text start with `[mix`? Yes goes to line 361. Lines 144 to 168: the same test for `mix`. Lines 170 to 289: the exact `solo` test and the new Solo record. Lines 290 to 360: the exact `soloend` test and the Solo length.

Lines 361 to 372: call the mix parser `0x21554E0` (`mix_parser_21554E0.asm`) with the whole trimmed text and the line's tick; false means exit. Lines 375 to 377: the parsed difficulty byte must equal the track's difficulty byte (+0x59), or the event is dropped. Lines 387 to 416: take a mix-event record from the track's pool (+0x28), fill it with `0x21671D0` (`mix_event_init_21671D0.asm`: tick at +0x10, difficulty at +0x18, text at +0x20), and add it to the track's mix-event list (+0x90).

Plain consequence: the same as 6142 (NL-17, NL-19). The one change is that the record is filled by a helper call instead of three stores in line. A scan for direct calls to the mix parser finds only two callers in 6161: this handler (`0x20E440B`) and the .mid drum reader (`0x2138AC2`, `mid_drum_reader_21383B0.asm`).
