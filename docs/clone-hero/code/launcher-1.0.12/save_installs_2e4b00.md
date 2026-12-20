# save_installs_2e4b00 (launcher 1.0.12, GameInstallManager._saveInstalls, 0x80f6c0)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: it writes game_installs.json as a JSON object with three keys: ersion (pool string at 0x80f792; the value is GameInstallManager.f7, which the manager's constructor sets to "20251222"), defaultInstallId (0x80f7ac) and installs (0x80f7fc), stringified with two-space indent (0x80f823, 0x80f831), then loads the file again (0x80f884).

- 0x80f7b7 to 0x80f7f8: defaultInstallId is the default install slot (GameInstallManager.f23 is the GameInstallNotifiers, its +0x17 is the slot, the slot's value is +0x2f) read as the install's id (+0x7), or null when the slot is empty.
