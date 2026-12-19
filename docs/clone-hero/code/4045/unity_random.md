# Clone Hero 1.0 (build 4045): Unity's random generator, which Note Shuffle draws from

Source: two files of the 1.0 install at `C:\Clone Hero\1.0 old\Clone Hero`. `unity_random.cs` beside this file is lines
16 to 32 of `ilspycmd` 11.0.0.9375 output for the type `UnityEngine.Random` in
`Clone Hero_Data\Managed\UnityEngine.CoreModule.dll` (MD5 `6102d21101ab51ad57678b938e31d993`). `unity_random.asm` beside it is the native code
behind those calls, in `UnityPlayer.dll` (MD5 `520a794f173fc7cfd8f39b826c002464`), decoded by hand from the file's
bytes on 2026-12-19 in session e6604113. Ghidra timed out on a file this size, and no disassembler library was
installed, so a scratch script (not kept) printed the bytes.

How the native functions were found: `UnityPlayer.dll` holds a table of 3274 icall names (an icall is a C# method whose
body is native code), with `UnityEngine.Random::InitState` at entry 2071 and `UnityEngine.Random::RandomRangeInt` at
entry 2075. Right before it sits a table of 3274 pointers into the code section. Entry 2071 of that table points at
0xBC490 and entry 2075 at 0xBCAD0. Every other name in the table was not checked against its pointer.

## Plain version

`Random.InitState(seed)` sets four 32-bit numbers: x is the seed, and y, z and w each are the one before times
1812433253 (0x6C078965) plus 1, wrapping at 32 bits. `Random.Range(min, max)` for whole numbers steps them once by
Marsaglia's xorshift128, t = x ^ (x << 11), then x, y, z take y, z, w, and w becomes w ^ (w >> 19) ^ t ^ (t >> 8). It
returns min plus the new w modulo (max - min), as unsigned numbers. So `Random.Range(0, 7)` is the new w mod 7, never 7.
The four numbers live in one global place, shared by every caller.

## The lines

`unity_random.cs` lines 1 to 4: `InitState` is an icall. Lines 10 to 13: `Range(int, int)` calls `RandomRangeInt`, an
icall (lines 15 to 17).

`unity_random.asm` lines 3 to 19: the seeding. Line 6 calls the state getter; lines 7 to 16 store x, y, z and w as the
comments say. Lines 22 to 54: the step. Lines 29 and 30 skip to code the shuffle never reaches (its ranges always have
min below max). Lines 33 to 36 make t, lines 37 to 41 shift the numbers along, lines 42 to 47 build the new w, and line
48 stores it. Line 49 divides as unsigned numbers and line 50 adds min to the remainder. Lines 57 and 58: the getter
returns one global pointer, so the state is the same for every thread.

## Whether the step can get stuck

A scratch script built the step's 128-by-128 matrix over bits from the step itself (lines 33 to 47), checked it
against the step on five random states, and tested its order: the matrix to the power 2^128 - 1 is the identity, and
to the power (2^128 - 1)/p is not, for each prime factor p. A second checked each factor is prime by trial division.
Both outputs are in `unity_period_output.txt` beside this file; the scripts were not kept, because the repo takes no
Python files. So from any non-zero state the step walks every non-zero state before it repeats (NL-92).
