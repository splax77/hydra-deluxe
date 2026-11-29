# sng_cctor_266340 (build 6142, RVA 0x266340)
The static constructor of the .sng class, #1068. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Line 10 takes Encoding.ASCII, lines 15 to 17 pass it the string "SNGPKG" through one of its methods, and line 20 stores the byte array that comes back in the class's static field. That array is the tag sng_open_2636C0.md compares a file's first bytes with. Which `Encoding` method the call is (a slot in its method table) was not checked by name; it takes the string and returns a byte array, which is what `GetBytes` does.
