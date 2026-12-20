# song_list_rebuild_234410 (build 6142, RVA `0x234410`, a GlobalVariables method)

Listing: `song_list_rebuild_234410.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe).

Plain version: it rebuilds the song folder list from the default song folder and the `[directories]` setting.

Line 15 reads GlobalVariables.uniqueSongPaths (+0x98, dump.cs line 55834), line 16 GlobalVariables.defaultSongPath (+0x150), and line 19 the `[directories]` setting at +0x220 of the settings loader's statics. Line 30 jumps to `path_list_build_237C00.asm` with those three. Who calls this method was not read; the byte scan that found it also found the in-game song folder menu, SongPathsManager, reading the same +0x220 setting.
