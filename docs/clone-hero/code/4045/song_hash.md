# Clone Hero 1.0 (build 4045): the song checksum as text

Source: `song_hash.cs` beside this file: blocks copied unchanged from `ilspycmd` 11.0.0.9375 single-file output of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\StrikeCore.dll` (MD5 `6dfeefad21be0517a408d6691f607389`),
made 2026-12-18 in session e6604113. Lines 1 to 5 are lines 581 to 585 (the struct and its 16 bytes), lines 7 to 14
are lines 629 to 636 (copying 16 bytes in), lines 16 to 35 are lines 648 to 667 (the text form and the hash), and
lines 37 to 49 are lines 3290 to 3302 (the hex digits). The struct's name, `SongHash`, is readable in this build.

## Plain version

A song's checksum is the MD5 of its chart file, 16 bytes. As text it is those bytes as 32 hex digits, two per byte,
high half first, with the letters in upper case. 1.0's Note Shuffle seeds its random generator from that text
(`note_shuffle.md`).

## The lines

Lines 31 to 35: `ComputeHash` runs MD5 over the bytes it is given and stores the result through `SetData` (lines 7 to
14, a 16-byte copy). Lines 16 to 29: `ToString` writes each byte as two characters from `ByteToHexChars`. Lines 48 and
49: the high four bits first, then the low four. Lines 37 to 44: a digit of 10 or more becomes `c - 10 + 65`, that is
`A` to `F`, and a smaller one `c + 48`, that is `0` to `9`.
