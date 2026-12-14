# Clone Hero 1.0 (build 4045): how mix events become disco flags

Source: `disco_apply.cs` beside this file: lines copied unchanged from `ilspycmd` 11.0.0.9375 single-file output of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`),
decompiled 2026-12-14, session 2a1bdb5f. Lines 1 to 55 are the disco method (lines 56807 to 56861 of that output), and
lines 57 to 67 are its next-event helper (lines 57778 to 57788). The chart builder calls the method only for Drums and
Pro Drums (line 57405 of that output). Build 4045 has no addresses; the names here are our own.

## Plain version

In 1.0 a mix event starts a disco span when its text ends in `d`, and the span ends at the next event of the same
difficulty whose text does not end in `d`. So `drums0dnoflip`, which ends in `p`, ends an open `drums0d` span, the same
way `drums0` does. 1.0 has no no-flip flag, and the text `noflip` appears nowhere in the decompile.

## The lines

Line 10: an event is skipped unless its difficulty is the track's, its last character is `d`, and its tick is not
before the previous span's end. Lines 17 to 31: the end search. The helper (lines 57 to 67) returns the next event
after the current index with the same difficulty; the loop takes the first one whose last character is not `d`.
Lines 32 to 37: the end tick is that event's tick, or the last note's tick plus 2 when there is none. Lines 39 to 53:
every note from the start tick up to the end tick minus 1 whose type is TOM_YELLOW, CYM_YELLOW or TOM_RED gets the
DISCO flag.
