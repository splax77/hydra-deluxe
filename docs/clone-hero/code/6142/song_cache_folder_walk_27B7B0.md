# song_cache_folder_walk_27B7B0 (build 6142, RVA `0x27B7B0`, a method of the song cache class #1136; part of it)

Listing: `song_cache_folder_walk_27B7B0.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis 0x27B7B0 0x5A4`. It holds the method's first 0x5A4 bytes only, up to the first folder test; the method goes on past them.

Plain version: the song cache walks the game's song folder list, folder by folder, and asks whether each one exists.

Line 129 first calls `bundled_song_folders_308000.asm`, the folders of the songs that ship with the game, and lines 137 and 138 loop over that array before the method reaches the song folder list. Class #1136 is the class whose folder scan CR-01 cites (`songfolder_scan_282C10.asm`, dump.cs line 60030). Lines 258 to 265 read the GlobalVariables instance from its static field (+0x8 of the statics). Line 272 reads that instance's uniqueSongPaths (+0x98, dump.cs line 55834), the list `song_list_rebuild_234410.asm` and `gv_default_folders_2344B0.asm` fill. Lines 275 to 288 take its enumerator and step it, and line 294 calls Directory.Exists on each folder, with line 296 branching on the answer. What the method does with an existing folder lies past the end of this listing and was not read.

A byte scan of `GameAssembly.dll` for code that loads GlobalVariables and then reads +0x98 or +0xA0 within 48 bytes found this method reading +0x98 and no method of class #1136 reading +0xA0, uniqueCustomContentPaths. The scan sees only direct reads.
