# play_button_install_3ad75c (launcher 1.0.12, closure at 0x8d831c in _NavRailState._buildBottomSection)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

The builder of a ValueListenableBuilder that _buildBottomSection (0x8d7d90) sets on GameInstallNotifiers.f23, the default install slot (_NavRailState field +0x37 is the GameInstallNotifiers it gets from GetIt in its constructor). Its argument is that slot's value.

Plain version: it picks the install the PLAY button will start. When the default install slot holds an install, that install. When the slot is empty and the enabled installs list (GameInstallNotifiers.f15, see nabled_installs_39827c.md) is not empty, the first install of that list. Otherwise nothing.

- 0x8d8354 to 0x8d837c: the slot's value is null ([R14+0x80]) and the enabled list's length (+0x37, +0xf, value +0x2f, length +0xf) is zero: the choice is null.
- 0x8d8394 to 0x8d83b1: the slot's value is null but the list is not empty: _GrowableList.get:first of the enabled list.
- 0x8d83bb: otherwise the slot's value itself.
- 0x8d83c6: the choice is kept in the new context's first variable, which start_or_stop_3ad878 reads.
