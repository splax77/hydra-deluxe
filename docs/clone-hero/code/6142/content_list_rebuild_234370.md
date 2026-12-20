# content_list_rebuild_234370 (build 6142, RVA `0x234370`, a GlobalVariables method)

Listing: `content_list_rebuild_234370.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe).

Plain version: the twin of `song_list_rebuild_234410.asm` for custom content. It rebuilds the custom content folder list from the default custom content folder and the `[custom_content_directories]` setting.

Line 15 reads GlobalVariables.uniqueCustomContentPaths (+0xA0, dump.cs line 55835), line 16 GlobalVariables.defaultCustomContentPath (+0x158), and line 19 the `[custom_content_directories]` setting at +0x228 of the settings loader's statics. Line 30 jumps to `path_list_build_237C00.asm` with those three. Who calls this method was not read.
