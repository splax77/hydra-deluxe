# path_list_build_237C00 (build 6142, RVA `0x237C00`, a GlobalVariables method)

Listing: `path_list_build_237C00.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe).

Plain version: it fills one folder list from a default folder and a settings list of paths. The default goes first. Each path from the settings is tidied up, skipped when it holds a character a path may not hold or is empty, and added only when the list does not already hold it.

It takes the list to fill (rcx), the default folder (rdx) and the setting (r8). Line 40 clears the list. Lines 45 to 52 lower-case the default and ask Directory.Exists of the lower-cased text; when it exists the lower-cased text is used, otherwise the default as given (the `cmove` at line 52), and the answer is kept in r13 for later. Lines 53 to 75 add that default to the list, with no other test.

Lines 79 to 88 walk the setting's string array, read at +0x20 of the setting. For each entry, lines 99 and 107 replace each `\` (0x5C) and then each `/` (0x2F) with the separator Path keeps. Lines 115 to 139 test the result against Path.GetInvalidPathChars and, when it holds one, go to line 191, which builds the text 'Bad char detected, Skipped ' plus the path for a log line and skips the entry. Lines 142 and 143 skip an empty entry. Line 150 makes the path absolute with Path.GetFullPath. Lines 158 to 168 remove one trailing separator. Lines 170 to 176 lower-case the path when r13 is set, that is when the lower-cased default folder exists. Lines 181 to 183 skip the path when the list already holds it (List.Contains, which compares the strings exactly), and line 187 adds it otherwise.

Song folders and custom content folders both come through this one method: `song_list_rebuild_234410.asm`, `content_list_rebuild_234370.asm` and `gv_default_folders_2344B0.asm` call it.
