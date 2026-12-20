# get_settings_file_3ca62c (launcher 1.0.12, GameInstall.getSettingsFile, 0x8f51ec)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: for an install whose type of install is not portable, the file is settings.ini (pool string at 0x8f536d) in the folder PathManager.getCloneHeroDocumentsDirectory gives. For a portable install, it is <directoryPath>\PlayerData\settings.ini (0x8f5286, 0x8f5295). It returns null when that file does not exist. These paths are read from AOTopsy's pseudocode of the method, not checked against its machine code. The launcher decides portable from the install's stored type, not by looking for .fullInstall.
