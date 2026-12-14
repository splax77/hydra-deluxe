# Clone Hero 1.0 (build 4045): which notes the disco method's tick range holds

Source: `disco_range.cs` beside this file: lines 87492 to 87561 of the same `ilspycmd` 11.0.0.9375 single-file output
of 1.0's `Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`) that `disco_apply.md` names, made again
2026-12-14 in session 2a1bdb5f (the output's MD5 was `b1e701c14ce89cb5ef0f71219b6177af` both times). Lines 1 to 40 are
the range helper that line 39 of `disco_apply.cs` calls, and lines 47 to 70 are the binary search it starts from. Build
4045 has no addresses; the names here are our own.

## Plain version

The disco method asks for the notes from the span's start tick to its end tick minus 1. The helper returns every note
whose tick is at least the first number and at most the second. So a note on the start tick is inside, a note on the
end tick minus 1 is inside, and a note on the end tick is outside. When the end tick equals the start tick, nothing is
inside.

## The lines

Line 3: an empty range (start above end) or an empty note list gives (-1, -1), and the disco loop then runs no note.
Lines 7 and 8: both ends start from a binary search for the tick (lines 47 to 70), which may land on a neighbour. Lines
13 and 20: the low index moves forward past notes before the start, then back while the note before it is still at or
after the start, so it stops on the first note at or after the start. Lines 24 and 32: the high index moves back past
notes after the end, then forward while the next note is still at or before the end, so it stops on the last note at or
before the end. Line 39: the helper returns that low index and the high index plus 1, and `disco_apply.cs` lines 40 and
41 run from the first up to, not including, the second.

The second number is `num5 - 1` on an unsigned tick (`disco_apply.cs` line 39). An end tick of 0 would wrap it to the
largest tick; that needs a span starting at tick 0 whose end event is also at tick 0. No chart with one was looked for.
