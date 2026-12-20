# documents_folder_307B40 (build 6142, RVA `0x307B40`, the game's documents folder method)

Listing: `documents_folder_307B40.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis` (build-cpp/Release/ch_facts.exe). IN-70 first read this method by address.

Plain version: it gives the folder the game keeps its own files in. Normally that is `Documents\Clone Hero`. When the game runs as a portable copy, it is a `PlayerData` folder beside the game.

Line 23 tests GlobalVariables.isPortable, the static bool at +0x10 of GlobalVariables' statics (dump.cs line 55830). When it is false, lines 26 to 38 call Environment.GetFolderPath with folder 5, .NET's SpecialFolder Personal (the Documents folder), and join it with 'Clone Hero'. When it is true, line 24 jumps to line 44, which takes Application.dataPath; line 47 takes its parent with Directory.GetParent, line 53 reads that folder's full name, and lines 59 to 64 join it with 'PlayerData'. `preunityinit_portable_1641D0.asm` says what sets the bool.
