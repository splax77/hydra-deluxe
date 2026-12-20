# ini_file_load_2114600 (build 6142, RVA `0x2114600`, the file load of the static ini class #8513)

Listing: `ini_file_load_2114600.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis 2114600 238` (build-cpp/Release/ch_facts.exe), the whole method, up to the `int3` padding after its last call. It takes an ini name in `rdx` (kept in `rdi`) and returns an ini object of class #8646, the class whose text parser is `0x21695E0` (`ini_parse_21695E0.md`).

Plain version: it looks the ini name up in the class's name-to-path dictionary. An unknown name gives null. A known name gets a new, empty ini object. When the path is the text "%internal%", the text comes from a second dictionary. Otherwise, when no file is at the path, the empty object is returned as it is. When the file is there, a delegate the class keeps reads its text, and the parser `0x21695E0` fills the object from that text, one line at a time.

What each line range does:

- Lines 1 to 26: set-up and the one-time loads (the two dictionary methods, the class's TypeInfo, the ini object's TypeInfo, the text "%internal%").
- Lines 27 to 34: `TryGetValue(name)` on the class's static +0x8 dictionary, the name-to-path dictionary `ini_path_lookup_2115760.md` reads; line 28 throws when the dictionary is null. Not found jumps to line 118, which returns null.
- Lines 35 to 40: a new ini object of class #8646 and its constructor `0x216A330`.
- Lines 41 to 46: a path equal to "%internal%" jumps to line 74, which takes the text from the class's static +0x10 dictionary by name (`get_Item`, line 87).
- Lines 47 to 51: `File.Exists(path)`. No file jumps to line 113, which returns the empty object.
- Lines 52 to 73: the class's static +0x20 holds a delegate; line 73 calls it with the path. What that delegate is was not read; its result is the text the parser gets.
- Lines 88 to 110: the text becomes a `ReadOnlySpan<char>` (a null text gives an empty span).
- Line 112: the parser `0x21695E0` fills the new object from the span.
- Lines 113 to 117: return the object.

Who calls the parser: a byte scan of the game's code for direct calls and jumps to `0x21695E0` (`callers.py`, a scratch script of session 3be0cc46, not kept) found 15 sites. This method's line 112 is the only one in the static ini class #8513; the others are in the song.ini loads, `SongEntry`, and three classes not named here. The class's two other text parsers, `0x2168B30` and `0x21654C0`, have no direct caller.

Who registers settings.ini: `settings_load_374D50.asm` lines 262 to 281 join the documents folder (`0x307B40`, `documents_folder_307B40.md`) with "settings.ini" and register that path under the ini name "settings" through `0x2112BF0`. Which of this method's five callers (`0x2112DB0`, `0x21134B0`, `0x21135B0`, `0x2114A80`, and the MoveNext at `0x211AB50`) loads "settings" at start was not traced.
