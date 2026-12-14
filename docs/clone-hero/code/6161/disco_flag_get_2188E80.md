# disco_flag_get_2188E80 (build 6161, RVA `0x2188E80`, the twin of 6142's `0x214B780`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. The 6161 dump gives it the same obfuscated name as 6142's `0x214B780`. The Pro Drums step calls it for each note (`pro_drums_step_216E820.asm` line 30).

Line 1 tests bit 0x1000 of the note's flags at +0x7C, and line 2 returns true when it is set. 0x1000 is DrumsDisco (`ch-dumps\6161\dump.cs` line 553105, `DrumsDisco = 4096`). It is the same test as 6142's getter (`docs/audit/note-shuffle/scout-flag/note_getters.txt` line 11).
