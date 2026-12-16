# note_ctor_214BF10: the note object's constructor (build 6142)

Listing: `note_ctor_214BF10.asm` beside this file, made 2026-12-16 (session 7da1a307) with Visual Studio's `dumpbin /DISASM:NOBYTES`.

Plain version: it stores a note's start, end and length. It takes the start time (`xmm1`), the end time (`xmm2`), the pad bits (`r9w`), a type word, the start tick and the length in ticks. It stores the end at +0x30 (line 15), the start at +0x28 (line 27), the difference at +0x38 (line 29), the tick at +0x40 and the length at +0x48 and +0x60. The note builder calls it at 0x20D4FE0 (`note_build_20D4BE0.asm`).
