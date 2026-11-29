# drums_engine_after_input_100E6E0: the step the input update takes when slot 25 answers true (build 6142)

Listing: `drums_engine_after_input_100E6E0.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x100E6E0 0x600` (92 lines). `drums_input_update_100DE20.asm` line 62 calls it (when slot 25 returned true) with the engine and a field of the game manager's object chain.

Plain version: it walks a list kept at the engine's +0x2B8 and, for each entry, reads the engine clock at +0x100 (line 43). It was read for what it writes: it has no store to +0x100 and no call to the engine's frame update.

What it does not show: what the walk is for. Its result is not used by the input update before the jump to the input poll.
