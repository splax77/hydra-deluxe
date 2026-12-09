# guitar_strum_window_FBA900.asm (build 6142, RVA `0xFBA900`)

Made 2026-12-08 with mingw `objdump -d -M intel` on the installed 6142 `GameAssembly.dll` (MD5 106e15e5bf799ea62f916e8ceaf38bc6), RVAs `0xFBA900` to `0xFBA9EF` (58 lines), the start of the method. The scout of session 6ffe6366 read it as the guitar engine's slot 20, the check a strum or press runs against a note; that slot number was not re-read when this listing was made.

Plain words: take a note's time minus a time from the engine, ask the shared per-note window routine for the half-window, and go on only when the difference lies inside it, both edges included.

- Line 44: `xmm6 = [note+0x28]`, the note's time (TM-26 reads the same field on drums).
- Lines 45 to 49: call `0x20F6230` and subtract its result from the note time. The scout read that call as the engine clock; it was not re-read here.
- Lines 50 to 52: call the per-note window routine `0x20F3A90` (TM-19, TM-20), the same one drums use.
- Lines 53 and 54: leave when the half-window is below the difference (`jb`), so a difference equal to the half-window stays in.
- Lines 55 to 57: negate the half-window and leave when the difference is below it, so the early edge is inclusive too.
- Line 58: go on to the fret test (not in this slice).
