# Clone Hero 1.0 (build 4045): how a drum chord's notes are linked, hit, missed, counted and paid

Source: `drum_hits.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output of
1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Lines 1 to 13 are lines
11483 to 11495 (whether a chart note shares its tick with another), lines 15 to 33 are lines 57463 to 57481 (the
play-note builder links a chord's notes), line 35 is line 90188, line 37 is line 90198, lines 39 to 49 are lines 90220
to 90230, lines 51 to 57 are lines 90264 to 90270 and line 59 is line 90298 (a play note's fields and flags), lines 61
to 113 are lines 77342 to 77394 (the window walk), lines 115 to 133 are lines 77447 to 77465 (a note's score), lines 135
to 167 are lines 77496 to 77528 (the streak's end), lines 169 to 190 are lines 77616 to 77637 (a miss), lines 192 to 225
are lines 77738 to 77771 (the note total), lines 227 to 249 are lines 77825 to 77847 (a hit's streak), lines 251 to 321
are lines 106532 to 106602 (the drums hit check), lines 323 and 324 are lines 106794 and 106795 (the newly pressed
pads), lines 326 to 376 are lines 106900 to 106950 (the drums hit), lines 378 to 409 are lines 107157 to 107188 (the
drums Update) and lines 411 to 422 are lines 107202 to 107213 (a drum note's value). Lines 61 to 249 sit in
`BasePlayer`, lines 251 to 422 in `DrumsPlayer`, lines 15 to 33 in `TrackBuilder` and lines 35 to 59 in `Chord`. Build
4045 has no addresses; the names here are our own, mapped in `names-4045.tsv`.

## Plain version

On drums, every note of a chord stays its own play note, linked to the others on its tick. In each frame the hit check
walks the chords in the hit window and gives each newly pressed pad to the first note it reaches that has that pad and
is not yet hit or missed. So one press hits one note per pad, and a note on no pad is never hit. Each hit adds one to the streak
and pays the note's pad count times 50, plus 15 on a cymbal, doubled for an accent or ghost hit at its dynamic. A note
whose window passes unhit is missed, and a miss ends the streak. The note total counts every drums note (NL-96).

## The lines

Lines 1 to 13: a chart note "shares its tick" when a neighbour has the same tick, and on Drums or Pro Drums that is
enough (line 8). Lines 15 to 33: for such a note the play-note builder marks the note before it with DISJOINT and
EXTENDED_SUSTAIN (line 22) and marks the new note DISJOINT on drums, DISJOINT, SLAVE and EXTENDED_SUSTAIN on any other
instrument (line 23); a DISJOINT note is linked after the one before it (lines 26 to 29). Line 18's skip is for a GHL
controller only (`flag` is set at decompile line 57399). So on drums every note of a chord is DISJOINT and none is
SLAVE.

Line 35: a note's score override starts at -1. Line 37: the flag that doubles a drum note's value is a plain field.
Lines 39 to 49: a note counts as done when it is hit or missed. Line 51: the chord walk starts from the note. Lines 53
to 57: the CHORD, DISJOINT and SLAVE tests. Line 59: a note is a cymbal when its lane has a bit in 0x70.

Lines 61 to 113: the window walk. A note already done is skipped (lines 87 to 90). When a note's window has passed
(line 91), every note of its chord not yet done is missed (lines 93 to 101). A note whose window is open, on a new
tick, goes into the hit list (lines 104 to 111), one entry per chord.

Lines 115 to 133: a note's score is its override, or the bit count of its lane when the override is -1, times the
value passed in (line 119), added to the score at the current multiplier (line 120). A lane of 0 has a bit count of 0.

Lines 135 to 167: ending the streak sets it to 0 (line 154), unless the player is a remote one (lines 150 to 153).
Lines 169 to 190: a miss marks the note missed (line 171), returns early for a SLAVE note (lines 172 to 175), and
otherwise ends the streak (line 177).

Lines 192 to 225: the results' note total skips only a note that is both DISJOINT and SLAVE (line 213), so on drums it
counts every note.

Lines 227 to 249: a hit adds one to the notes hit and one to the streak (lines 242 and 243).

Lines 251 to 321: the drums hit check. It walks the hit list (line 257) and each chord's notes (lines 264 and 265),
skipping a note already done (lines 268 to 271). A note is hit when a pad newly pressed this frame, and not yet given
to an earlier note this frame, shares a bit with its lane (line 276); that pad is then marked used (line 278) and the
note goes to the hit (line 292). Lines 323 and 324: the newly pressed pads are this frame's pads less last frame's.
Lines 378 to 409: the drums Update runs the hit check (lines 404 and 408).

Lines 326 to 376: the drums hit. A ghost hit below the dynamic threshold, or an accent hit at or above it, sets the
doubling flag (lines 342 to 348 and 354 to 360). The note is marked hit (line 366), the base hit runs (line 368) and the
note is paid (line 369). Lines 411 to 422: a drum note's value is 50, plus 15 on a cymbal (lines 413 to 416), doubled
when the flag is set (lines 417 to 420), passed to the score at lines 115 to 133.
