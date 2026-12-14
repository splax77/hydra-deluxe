# mix_parser_21554E0 (build 6161, RVA `0x21554E0`, the twin of 6142's `0x215C750`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`, with the 6161 dump for names. It decides whether a text is a mix event, and returns its difficulty and the text from `drums` on.

Line 64: a leading `[` is dropped, and line 70: a trailing `]` with it. Line 102 loads a space and line 164 swaps each underscore for it. Line 179: the first word must equal `mix` (SequenceEqual). Line 232: the next word goes through `Int32.TryParse`, and line 239: the difficulty map (`mix_digit_map_20C6840.asm`) returns 0xFF for anything outside 0 to 3, which rejects the text. Line 286: the rest must start with `drums`.

Plain consequence: the same rule as 6142 (NL-18). Only the registers and the helpers' addresses differ. The library helpers (Trim, TrimStart, TryParse, IndexOf, SequenceEqual, StartsWith) were named from the dump and not read.
