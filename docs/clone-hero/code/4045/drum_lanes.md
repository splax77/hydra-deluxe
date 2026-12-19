# Clone Hero 1.0 (build 4045): how a drum lane is built, which pads it holds, and how a missed note is treated

Source: `drum_lanes.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output of
1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Lines 1 to 11 are lines
50502 to 50512 (the lane object and its pads), lines 13 to 27 are lines 57107 to 57121 (the first-pad picker), lines
29 to 80 are lines 57325 to 57376 (the lane builder), lines 82 to 89 are lines 57587 to 57594 (the picker dispatcher),
lines 91 to 119 are lines 106395 to 106423 (the drums miss), lines 121 to 135 are lines 106432 to 106446 (the lane
join), lines 137 to 145 are lines 106506 to 106514 (the lane reset), line 147 is line 90304 (the activation flag test)
and lines 149 to 159 are lines 77201 to 77211 (whether Star Power can start). Lines 13 to 89 sit in `TrackBuilder`,
lines 91 to 145 in `DrumsPlayer`, line 147 in `Chord` and lines 149 to 159 in `BasePlayer`. Build 4045 has no
addresses. The scrambled names are as the dump writes them; the readable names below are our own, and those not
yet in `../names-4045.tsv` are given here with their scrambled name.

Name key for names not yet in `../names-4045.tsv`: the lane object `DrumLane` (`ʴˁʵʽʽʷʺʻʴˀʸ`) and its pads
`DrumLane.Pads` (`ʿˀʸʻʺʸʳʺʴʻʿ`, line 11); the lane builder `TrackBuilder.BuildLanes` (`ʼʴʲʿʾˁʽʻʹʵʸ`, line 29); the
first-pad picker `TrackBuilder.LanePadNote` (`ʶʺʺʵʻʵʹʾˁʷʾ`, line 13); the drums miss `DrumsPlayer.MissNote`
(`ʳʶˀˁʶʶʽʽʷʼʼ`, line 91), which overrides `BasePlayer.MissNote`; the lane join `DrumsPlayer.JoinLane`
(`ʼʶʵˀʳʳʾʳʹʺʹ`, line 121); the lane reset `DrumsPlayer.ResetLane` (`ʷʷʵʻʹʻʼʻʺʾʼ`, line 137); the open lane's pads
`DrumsPlayer.lanePads` (`ʼʶʻʻʵʷʽˁˁˁʺ`); the activation test `Chord.IsActivation` (`ˁʾʹʾʹʸʸʳʷʹʹ`, line 147); and
`BasePlayer.CanStartStarPower` (`ʿˀʺʶʷˀʲʾʼʺʲ`, line 149). `ActivationNoteFor` (line 82) and `PickActivationNote`
(the method line 88 calls) are in `../names-4045.tsv` already, and `PickActivationNote` is copied as F3 in
`fill_generator.cs` lines 119 to 143.

## Plain version

1.0 builds a song's lanes before Note Shuffle runs. For each lane it finds a first chord and takes that chord's
lowest pad, never the kick; a double lane also finds a later chord and takes its highest pad. Every note inside the
lane on those pads is flagged as a lane note, using the pads as they are before the shuffle. The lane object keeps
two notes and reads their pads each time it is asked, so once the shuffle has moved those notes, the lane's pads are
the shuffled ones.

When a drum note is missed in play, the drums miss can hit it for the player instead: a fill's activation note
when Star Power can start, a note on an open lane's pads within a few grants, a note with the double-lane flag whose
pads the open lane does not hold yet, and a note on the lane's pads within 0.075 s of a lane press. Otherwise a
missed note that is not a kick resets the lane, and the base miss runs, which ends the streak.

## The lines

Line 11: a lane's pads are the first note's lane bits, ORed with the second note's when the lane is double. The
getter reads the two notes' fields each time; it stores no pads of its own. Lines 8 and 10 are the two notes.

Lines 13 to 27: the first-pad picker reads the chord's lane mask (line 15). With its kick flag false, or with no
kick bit in the chord, it keeps the lowest set bit of the pad bits `mask & 0x7F` (line 16); only with the kick flag
true and a kick in the chord does it keep the kick bits. It returns the first note in chord order whose lane equals
that bit (lines 18 to 25), or nothing (line 26). The lowest-set-bit helper is F7 in `fill_generator.cs` (lines 282 to
286, `x & ~(x - 1)`).

Lines 82 to 89: the dispatcher. With its first flag true it calls the first-pad picker (line 86); otherwise it calls
`PickActivationNote` (line 88), which keeps the highest set bit of `mask & 0x7F` (F3, `fill_generator.cs` lines 119 to
143). Both pass on the kick flag, which defaults to false (line 82).

Lines 29 to 80: the lane builder. Line 37 is the cut-off, `RoundToInt(12 * resolution / 192)` ticks. For each parsed
lane, line 40 searches for a note from one tick before the lane's start with the mask 127 (lines 36 and 40), and line
41 takes that note. Line 42 calls the dispatcher with its first flag true and the kick flag left false, so the first
pad is the chord's lowest pad of `mask & 0x7F`. For a double lane (line 44), line 46 searches again from the first
note's tick and index, line 47 takes that note, and line 48 calls the dispatcher with both flags false, so the second
pad is the highest pad of that chord; line 49 ORs it in. Lines 51 to 60 find the last note to scan (the lane's start
plus length plus 1, or the list's last note when that search finds none) and skip the lane when that last note is
the first note itself (lines 57 to 60). Lines 61 to 72 flag every note in that range
whose lane shares a bit with the lit pads: DRUMS_LANE always (line 69), and DRUMS_LANE_DOUBLE too for a double lane
(lines 65 to 68). Line 73 flags the last such note DRUMS_LANE_END. Lines 74 to 80 make the lane object and store, as
its two notes, the note line 41 took and the note line 47 took (lines 78 and 79), not the notes the pickers returned.
The two search methods (`ˁʴʵʺʷʲʲʾʻʿʿ` at lines 40 and 46, and `ˁˁʳʳˁʸʲʾʴʶʹ` at line 51) are not copied, so which note
of a chord the search returns first was not read.

Lines 91 to 119: the drums miss. Lines 93 to 97: when `CanStartStarPower` is true and the note is a fill's
activation note, the note is hit for the player (line 95, the drums `HitNote`) and the miss returns. Lines 98 to 103:
a note that shares a pad with the open lane (`lanePads`) is hit while a grant counter is under 4 for a double lane or
2 for a single one, and the counter goes up. Lines 104 to 110: a note with DRUMS_LANE_DOUBLE, while `lanePads` is not
0, whose lane shares no bit with `lanePads`, joins the lane (line 106), the counter goes up and the note is hit. Lines
111 to 115: a note on the lane's pads within 0.075 s of the last lane press is hit. Lines 116 to 119: otherwise a note
with no kick bit (`lane & 0x180` is 0) resets the lane, and the next line of the decompile (106424, not copied) calls the base miss
(`BasePlayer.MissNote`, `drum_hits.cs` lines 169 to 190), which ends the streak.

A note with no pad has lane 0. For it, the tests at lines 98 and 111 fail, because 0 shares no bit with anything, and
the test at line 104 passes whenever the note carries DRUMS_LANE_DOUBLE and `lanePads` is not 0, because 0 shares no
bit with `lanePads`. Line 116 holds for it too (it has no kick bit).

Lines 121 to 135: the join. When the flag at line 123 is set, the lane is reset first (lines 123 to 126). When the note's lane adds a pad the lane
lacks (line 127), the lane takes the note's double flag (line 129), ORs the note's lane into its pads (lines 131 and
132) and sets its clock field to the song time (line 133). For a note with lane 0 the test at line 127 holds and the OR adds nothing.

Lines 137 to 145: the reset zeroes the lane's pads and its other fields.

Line 147: a note is a fill's activation note when it carries DRUM_ACTIVATION. Lines 149 to 159: Star Power can start
when the flag at line 153 is clear and the meter at line 155 is at least 0.5.
