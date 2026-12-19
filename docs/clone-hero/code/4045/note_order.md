# Clone Hero 1.0 (build 4045): the order of a chord's notes when Note Shuffle walks them

Source: `note_order.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output of
1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Lines 1 to 8 are lines
98767 to 98774 and lines 10 to 45 are lines 98849 to 98884 (the .mid drum reader), lines 47 to 58 are lines 44946 to
44957 (a track's note append), lines 60 to 96 are lines 45033 to 45069 (the .chart note reader), lines 98 to 104 are
lines 57407 to 57413 and lines 106 to 114 are lines 57473 to 57481 (the play-note builder), and lines 116 to 167 are
lines 108531 to 108582 (the flam step). `midi_events.cs` beside it holds blocks of the `ilspycmd` single-file output
of 1.0's `Assembly-CSharp-firstpass.dll`, the MIDI library the .mid reader uses: lines 1 to 33 are lines 163 to 195
(the event list), lines 35 to 59 are lines 1318 to 1342 (reading a track) and lines 61 to 97 are lines 1349 to 1385
(reading one event). Build 4045 has no addresses; the names here are our own.

## Plain version

1.0 never sorts the notes of one chord. A .mid chart's notes reach the shuffle in the order their note-on events sit in
the file, and a .chart's in the order of its `N` lines. A flam's copy goes in right after the note it was copied from.
1.1 sorts them (NL-33, NL-34). The order decides which note of a chord takes which draw (NL-91).

## The lines

`midi_events.cs` lines 35 to 59: a track is read event by event and each is added to the track's event list (line 57).
Lines 20 to 24: adding appends to a plain list. Lines 26 to 33: walking the list returns the events in that order. Lines
61 to 97: reading one event only adds its delta to the running tick (line 68) and stamps it (line 97). Nothing in the
library sorts the list.

`note_order.cs` lines 1 to 5: the .mid drum reader walks that list in order and takes each note-on with an end. Line 45:
it appends each drum note to its difficulty's track. Lines 47 to 58: appending links the note to the last one and adds
it at the end (line 57). Lines 60 to 96: the .chart reader makes one note per `N` line and appends it the same way
(lines 93 and 94). Lines 98 to 104 and 106 to 114: the play-note builder walks the track's notes in that order and adds
each play note at the end of its list (line 112), the list the shuffle walks (`note_shuffle.cs` lines 1 to 76). Lines
116 to 167: the flam step turns a flammed note into the pad above and inserts the copy of the original right after it
(line 165).
