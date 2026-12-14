# Clone Hero 1.0 (build 4045): what the Disco flag does to a note

Source: `disco_flip.cs` beside this file: blocks copied unchanged from the same `ilspycmd` 11.0.0.9375 single-file
output of 1.0's `Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`) that `disco_apply.md` names, made again
2026-12-14 in session 2a1bdb5f. Lines 1 to 43 are lines 57420 to 57462 (the play-note builder's flag step), lines 45 to
85 are lines 57596 to 57636 (the steps run on a drums part), lines 87 to 105 are lines 109019 to 109037 (the swap),
lines 107 to 120 are lines 90022 to 90035 (the lane bits), lines 122 to 126 are lines 90339 to 90343 (the play note's
constructor), and line 128 is line 106425 (the hit sound). Build 4045 has no addresses; the names here are our own.

## Plain version

In 1.0 the Disco flag does two things to a note. It swaps red and yellow, only on Pro Drums: a red tom becomes a yellow
cymbal, and a yellow tom or yellow cymbal becomes a red tom. And on both Drums and Pro Drums it changes which hit sound
the note plays. That is the same swap 1.1 makes (NL-22). Nothing else reads the flag.

## The lines

Lines 5 to 8: a note whose chart note carries Disco gets the play note's DRUMS_DISCO flag. Lines 21 to 43: the sound
class. A Disco yellow cymbal gets the snare class and a Disco red tom the cymbal class; a Disco yellow tom gets none.
Without Disco a red tom gets the snare class, and other notes the tom or cymbal class from two getters not read here.
Line 128: those classes go only to
the hit-sound choice (the decompile reads them in two such calls, lines 106425 and 106945, and nowhere else).

Line 47: the instrument is the player's. Line 64: the steps below run for a drums part. Lines 77 to 85: on any drums
instrument other than Pro Drums the builder runs two other steps; on Pro Drums it runs the swap instead. Lines 91 to
102: for each play note with DRUMS_DISCO, lane bit 1 becomes 16, and lane bit 2 or 16 becomes 1. Lines 110, 111 and
114: bit 1 is TomRed, bit 2 TomYellow and bit 16 (0x10) CymbalYellow. Line 126: the lane word is the constructor's third argument;
the builder passes the chart note's type mapped to those bits (decompile lines 57463 and 57473, with the map at lines
57296 to 57312, not copied here).

DRUMS_DISCO is read in the decompile only on line 91; the chart note's Disco flag only on lines 5 and 21.
