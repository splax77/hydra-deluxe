# Clone Hero 1.0 (build 4045): how the two chart formats read a mix event

Source: `mix_readers.cs` beside this file: lines copied unchanged from the same `ilspycmd` 11.0.0.9375 single-file output
of 1.0's `Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`) that `disco_apply.md` names, made 2026-12-14,
session 2a1bdb5f. Lines 1 to 17 are lines 45104 to 45120 of that output (a .chart text event), lines 19 to 22 are
lines 98896 to 98899 (which .mid text events are kept), and lines 24 to 37 are lines 99046 to 99059 (how a kept .mid
event is read). Build 4045 has no addresses; the names here are our own.

## Plain version

In a .chart, 1.0 takes a text that starts with `mix` or `[mix` and contains `drums`, splits it at underscores only,
and needs exactly three parts: the second is read as a whole number (the difficulty), and the third, with one
trailing `]` dropped, is the marker text. So `mix_3_drums0d` is a marker and `mix 3 drums0d` is not.

In a .mid, 1.0 keeps a text event only when it is longer than 5 characters and starts with `[mix ` (bracket, then a
space). It drops the first and last character, splits at single spaces, and needs exactly three parts: the first
`mix`, the second read as a whole number, and the third starting with `drums`. So `[mix 3 drums0d]` is a marker, and
`mix_3_drums0d` and `[mix  3 drums0d]` (two spaces) are not.

The marker text then goes to the disco method in `disco_apply.md`, which needs only its last character.

## The lines

Line 1: the .chart test. Line 3: the split at `_`. Line 4: three parts. Line 7: `int.Parse` on the second part.
Lines 10 to 12: one trailing `]` dropped. Line 20: the .mid filter, longer than 5 and starting `[mix `. Line 26: the
first and last character dropped and the split at a space. Line 27: three parts. Line 30: `int.Parse` on the second.
Line 33: the third part's first 5 characters are `drums` and the first part is `mix`.

Line 20's `textEvent` comes from the test `item2 is TextEvent` (line 98896 of the same output, the line before line 20's source). `TextEvent` is DryWetMidi's class for meta type 0x01 only: the reader in `Assembly-CSharp-firstpass.dll` builds `TextEvent` for type 1, and a separate class for each of types 2 to 9 (`MarkerEvent` for 6, `LyricEvent` for 5 and so on), so a marker, lyric, cue or copyright meta is never kept. Read 2026-12-14, session 2a1bdb5f.

What happens when `int.Parse` gets text that is not a number, or when the third .mid part is shorter than 5
characters, is in `mix_parse_failure.md`: neither reader catches it, and the whole chart fails to load. How the .chart
text is cut before line 1, and which difficulty a marker reaches, is in `chart_mix_text.md`.
