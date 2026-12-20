# gv_default_folders_2344B0 (build 6142, RVA `0x2344B0`, a GlobalVariables method)

Listing: `gv_default_folders_2344B0.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe). A byte scan of the 1.1 june copy's `GameAssembly.dll` finds the same displacements at the same addresses.

Plain version: this is where the game sets its two default folders, `Songs` and `Custom` inside its own documents folder, makes sure both exist, and then builds the song folder list.

Line 54 calls the folder method `0x307B40`, the one IN-70 reads: the Documents folder joined with "Clone Hero", or a "PlayerData" folder beside the game when a static switch is on. Lines 60 to 65 join that folder with "Songs" and store it in GlobalVariables.defaultSongPath (+0x150, dump.cs line 55859). Lines 68 to 73 join it with "Custom" and store it in GlobalVariables.defaultCustomContentPath (+0x158). Lines 76 to 81 pass each of the two to `0x3081C0`, which calls Directory.Exists and, when that fails, Directory.CreateDirectory (read with `ch_facts dis 0x3081C0`, not kept as a listing). Lines 91 to 102 call the list builder `path_list_build_237C00.asm` with GlobalVariables.uniqueSongPaths (+0x98), the default song folder and the `[directories]` setting the settings loader keeps at +0x220 of its statics (`settings_load_374D50.asm` lines 2285 to 2295).

The rest of the method (from line 103) checks a file with File.Exists, sets the screen resolution and writes the PlayerPrefs key 'triedGraphicsSwitch'; none of it touches the folders.
