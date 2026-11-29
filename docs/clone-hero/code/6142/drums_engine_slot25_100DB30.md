# drums_engine_slot25_100DB30: the base version of the drum engine's slot 25 (build 6142)

Listing: `drums_engine_slot25_100DB30.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x100DB30 0x400` (87 lines). `dump.cs` lines 527324 to 527330 declare slot 25 on `#8253` as `protected virtual bool` and give this RVA for its shared-generic instance. The drums input update calls slot 25 at `drums_input_update_100DE20.asm` line 53, right after the input source filled the inputs record.

Plain version: this is the base class's method. A search of the dump's lines 527300 to 528400 (the `#8253` class and its drum subclass entries) found no override of slot 25, so this is the body that runs. It was read only as far as its call list and its stores: it contains no store to the engine clock at +0x100 and no call to the engine's frame update or its clock mover (calls: 0x18302B960 twice, 0x18305DD90 once, and the il2cpp helper stops).

What it does not show: what it returns or what it computes. Its result decides only whether `0x100E6E0` runs next (`drums_engine_after_input_100E6E0.md`).
