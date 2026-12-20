# play_game_install_3adf98 (launcher 1.0.12, GameProcessManager.playGameInstall, 0x8d8b58)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: it starts the install's game with Process.start (0x8d8c07), whose first argument is the install's +0x17 field, xecutablePath (game_install_from_json_2f1664.md). It records the process in the running-process map, calls GameInstallManager.updateLastPlayedDate for that install, and minimizes the launcher when the preference minimizeLauncherOnGameLaunch (pool string at 0x8d8db8) is on. It reads no default install itself: the install it starts is its argument.
