# pro_drums_step_216E820 (build 6161, RVA `0x216E820`, the twin of 6142's `0x20F1420`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`, with the 6161 dump for names. It is the note builder's Pro Drums step, the one that swaps red and yellow on disco notes. The 6161 dump gives it the same obfuscated method name and argument as 6142's `0x20F1420` (`dump.cs` line 550927). A scan of the DLL for direct calls finds one caller, the note builder at `0x20B9DD4`.

Lines 19 and 20: keep 0x20 in `esi` and 2 in `ebp`. Lines 22 to 32: for each note, call the getter `0x2188E80` and skip the note when it returns false. That getter (`disco_flag_get_2188E80.asm`) is `test dword ptr [rcx + 0x7c], 0x1000`, and 0x1000 is DrumsDisco (`ch-dumps\6161\dump.cs` line 553105, `DrumsDisco = 4096`). Lines 39 to 48: a lane word (+0x80) of 2 (red) becomes 0x20 (the yellow cymbal). Lines 50 to 60: a lane word of 4 or 0x20 becomes 2. Lines 61 to 63: next note.

The gate is in the builder (`note_builder_20B9A80.asm`). Line 11 keeps the player settings in `r14`, and line 36 reads its first byte, the instrument, into `edi`. Lines 192 to 196: when that byte is 9 (Pro Drums) the builder calls this step, and otherwise it calls `0x216EAE0`, which carries the same name as 6142's fold `0x20F16E0`. Nothing between lines 36 and 192 writes `edi`.

Plain consequence: the same as 6142 (NL-22). Only the registers that hold 2 and 0x20 and the loop's shape differ. The swap still tests only the Disco flag; the step reads no other flag.
