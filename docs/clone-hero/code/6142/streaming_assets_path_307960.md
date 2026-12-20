# streaming_assets_path_307960 (build 6142, RVA `0x307960`, a static method of the class whose folder method is `0x307B40`)

Listing: `streaming_assets_path_307960.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe).

Plain version: it gives Unity's streaming assets folder, kept after the first call. On Android it gives a folder inside the documents folder instead.

Line 19 asks Application.platform, and lines 21 and 22 branch when it is 11, which Unity's RuntimePlatform names Android (dump.cs line 687485). Otherwise line 28 tests a static field (+0x8) and, when it is empty, line 35 calls Application.streamingAssetsPath and line 44 keeps the answer there; lines 55 to 58 return the kept answer. The Android branch, from line 59, joins the folder of `documents_folder_307B40.asm` (line 70) with 'streamingAssets' (line 89). That Unity's streamingAssetsPath on Windows is the `StreamingAssets` folder inside the game's `_Data` folder is Unity's documented place, not read in code; on this machine each copy's built-in songs sit in `Clone Hero_Data\StreamingAssets\songs`.
