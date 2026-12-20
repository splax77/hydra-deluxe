# game_install_from_json_2f1664 (launcher 1.0.12, GameInstall.fromJson, 0x81c224)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: it reads one install object of game_installs.json. Its pool strings, in order: id (0x81c25d), directoryPath (0x81c2c2), xecutablePath (0x81c327), ersion, manifestVersion, lastPlayedDate, ddedDate, manifestDate, 	otalPlaytime, isFromLauncher, disabled (0x81c770) and hasInstalledSongs. AOTopsy's pseudocode of this method stores id in field +0x7, directoryPath in +0xf, xecutablePath in +0x17 and disabled in +0x5f, the offsets the other listings read.
