# ini_lookup_then_write_21135B0.asm (build 6142, RVA `0x21135B0`)

Made 2026-11-26, session 246b2b4c, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x21135B0 0x180` (80 lines). It is a method of the same settings class as `ini_lookup_then_write_21134B0.asm`. Our name: the second lookup-then-write.

- Lines 31 to 57: read and update a concurrent dictionary, call `0x2114600` and, when that gives an object, `0x2167310` (bodies not read).
- Line 63: call `0x21154C0` (body not read).
- Line 66: call the path lookup `0x2115760` (`ini_path_lookup_2115760.md`).
- Lines 67 and 68: when the lookup gives no path, skip the write.
- Line 72: otherwise call the document writer `0x2165C50` with that path.

So, like the first one, this method writes a file only for an ini name that has a registered path.
