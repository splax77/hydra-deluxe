# disco_end_search_21597B0 (build 6161, RVA `0x21597B0`, the twin of 6142's `0x21600C0`)

Made 2026-12-14 in session 2a1bdb5f with a capstone script, from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. `disco_apply_2155A00.asm` calls it at line 104 to find the event that ends a disco span.

Lines 60 to 75 are the scan step: line 66 skips an event whose difficulty (+0x18) is not the track's, and line 71 takes an event whose text length (+0x10 of the string) is exactly 6. Any other event moves the index on (line 74) and the scan goes on.

The scout that made this listing compared it with the same helper in 6142 and found the instructions the same apart from moved addresses. That 6142 listing was not kept in the repo.
