# bundled_song_folders_308000 (build 6142, RVA `0x308000`, a static method of the class whose folder method is `0x307B40`)

Listing: `bundled_song_folders_308000.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe).

Plain version: it gives the folders the songs that ship with the game are read from. On Windows that is one folder, `songs` inside the game's streaming assets folder.

Line 24 asks Application.platform. Lines 26 and 27 take the second branch only when it is 1, which Unity's RuntimePlatform names OSXPlayer (dump.cs line 687471). Otherwise lines 29 to 50 make a one-entry string array, call `streaming_assets_path_307960.asm` (line 36), join its answer with 'songs' (lines 42 to 45) and store it as the array's only entry (line 50). The OSXPlayer branch, lines 60 to 90, makes two entries: the documents folder of `documents_folder_307B40.asm` joined with '.EncryptedSongs', then the streaming assets folder joined with 'songs'.

The song cache's walk calls this method first (`song_cache_folder_walk_27B7B0.asm` line 129).
