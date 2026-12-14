# note_builder_20B9A80 (build 6161, RVA `0x20B9A80`, the twin of 6142's `0x20D2EA0`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`, with the 6161 dump for names. The 6161 dump gives it the same obfuscated method name and arguments as 6142's note builder `0x20D2EA0` (`dump.cs` line 531663). A scan of the DLL for direct calls finds four callers. Only the Pro Drums gate was read; the rest was not compared with 6142.

Line 11 keeps the player settings (`rdx`) in `r14`, and line 36 reads its first byte, the instrument, into `edi`. Lines 42 to 44 map instrument 9 (Pro Drums) to 6 (Drums) for the track lookup, as 6142's lines 36 to 47 do. Lines 192 to 196: when the instrument byte is 9 the builder calls the Pro Drums step `0x216E820` (`pro_drums_step_216E820.asm`), and otherwise it calls `0x216EAE0`, which carries the same name as 6142's fold `0x20F16E0`. Nothing between lines 36 and 192 writes `edi`.

Plain consequence: the same gate as 6142's lines 245 to 249 (NL-22).
