# ini_lookup_then_write_21134B0.asm (build 6142, RVA `0x21134B0`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x21134B0 0x180` (58 lines). It is a method of the settings class whose save method is `ini_save_2112DB0.asm`. Our name: the first lookup-then-write.

- Lines 28 to 38: read a concurrent dictionary, call `0x2114600` and, when that gives an object, call `0x2167310` on it (bodies not read).
- Line 45: call the path lookup `0x2115760` (`ini_path_lookup_2115760.md`), which turns an ini name into a file path through the name-to-path dictionary.
- Lines 46 and 47: when the lookup gives no path, skip the write.
- Line 51: otherwise call the document writer `0x2165C50` with that path.

So this method writes a file only for an ini name that has a registered path.
