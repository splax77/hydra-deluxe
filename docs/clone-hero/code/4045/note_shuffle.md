# Clone Hero 1.0 (build 4045): how Note Shuffle moves drum notes

Source: `note_shuffle.cs` beside this file: blocks copied unchanged from `ilspycmd` 11.0.0.9375 single-file output of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`),
made again 2026-12-18 in session e6604113. Its line numbers match the output `disco_flip.md` names. Lines 1 to 76 are
lines 57596 to 57671 (the play-data builder's modifier steps), lines 78 to 85 are lines 108270 to 108277 (the modifier
class and its range struct), lines 87 to 108 are lines 108457 to 108478 (the skip mask), lines 110 to 114 are lines
108813 to 108817 (the cymbal fold), lines 116 to 233 are lines 108854 to 108971 (the shuffle, the colour expand and the
draw), lines 235 to 239 are lines 109061 to 109065 (the colour mask), lines 241 to 258 are lines 60913 to 60930 (the
bit walker), lines 260 to 273 are lines 61259 to 61272 (the nth set bit), lines 275 to 289 are lines 61448 to 61462 (the
bit count and the walker's start), lines 291 to 304 are lines 90234 to 90247 (a chord's lane mask), lines 306 to 309 and
311 to 321 are lines 40367 to 40370 and 40430 to 40440 (the song's checksum and its text), and lines 323 to 350 are lines
40778 to 40805 (the chart load's checksum test). The checksum's own code is in `StrikeCore.dll`; `song_hash.md` says
how its listing was made. Build 4045 has no addresses; the names here are our own, mapped in `names-4045.tsv`.

## Plain version

1.0 seeds Unity's random number generator from the song's checksum, the MD5 of the chart file written as 32
upper-case hex characters, by adding up those characters' codes. The seed is the same for every difficulty and for
Drums and Pro Drums, and any change to the file's bytes changes it. Then it walks the notes in order. A kick or 2x kick
stays put. Every other note draws a pad: one of seven on Pro Drums (red, three toms, three cymbals), one of four on
Drums (red and three toms). A pad whose colour is already used, tom and cymbal counting as one colour, is drawn again,
with no limit on how many times. A chord whose original pattern is the same as the one two chords back does not draw:
its first note copies the pad of the same rank from that chord's result. The shuffle writes only the note's lane bits.

These are the same rules 1.1 follows (page 02, NL-42 to NL-49), with a different random generator and seed (NL-40,
NL-41).

## The lines

The builder. Line 3: the instrument is the player's. Line 20: the steps below run for a drums part. Line 22: a step
that takes the force-five-lane setting; line 23: the flam step; lines 25 to 28: the 2x-kick removal (it drops every
note whose lane is 256, line 108769 of the output, not copied here), skipped when modifier bit 2 is set; lines 29 to 32:
a step for a five-lane controller. Lines 33 to 41: on Drums the cymbal fold and the ghost and accent clear
(`disco_flip.md` reads them), on Pro Drums the disco swap. Lines 42 to 45: the shuffle, only with `Modifier.Shuffle`
(0x40). Lines 46 to 61: Mirror, All HOPOs, All Taps and All Strums come after it. Lines 73 to 76: a part that is not
drums calls the same shuffle.

The seed. Lines 118 to 123 add up the characters of the current song's `checksumString`. Lines 311 to 321: that string
is `checksum.ToString()`. Lines 331 to 349: a chart loaded from a file must hash, by `SongHash.ComputeHash` over the
file's bytes, to the stored checksum, or the song needs a rescan. Lines 327 to 330: an encrypted song skips that test;
where its checksum comes from was not read. Line 129 passes the sum to `UnityEngine.Random.InitState`.

The pads. Line 130: drums means Drums or Pro Drums. Lines 148 to 153: the range is 7 on Pro Drums and 4 on Drums. Lines
217 to 233: the draw makes as many distinct bits as the note had (line 163 counts them with the bit count at lines 275
to 284), each `1 << Random.Range(0, range)`. The lane bits are TomRed 1, TomYellow 2, TomBlue 4, TomGreen 8,
CymbalYellow 0x10, CymbalBlue 0x20, CymbalGreen 0x40, KickOrange 0x80 and DoubleKickOrange 0x100 (`disco_flip.cs` lines
107 to 120). So Pro Drums draws from red, the three toms and the three cymbals, and Drums from red and the three toms.
Unity's `Random.Range(int, int)` is its xorshift128 step taken modulo the range, so it never returns its upper bound;
`unity_random.md` reads it from the engine's own code.

The skip. Line 156 takes the skip mask, 384 (0x180, both kicks) for Drums and Pro Drums (lines 102 to 104). Lines 159
to 162: a note holding a kick bit is skipped; a part that is not drums also skips a note with an extended sustain or one
that uses every lane.

The colour block. Lines 182 to 186: on drums the loop draws again while the drawn pad meets the colour mask of
`num6`. Lines 235 to 239: the colour mask folds cymbals onto toms (lines 110 to 114) and then sets both the tom and the
cymbal of every colour (lines 211 to 215). Lines 188 to 201: a note on the same tick as the last one adds its pad to
`num6`; a note on a new tick replaces `num6` with its own pad only after its draw. So a chord's first note is blocked by
the previous chord's pads, and a later note by the pads already drawn in its own chord. The loop has no counter and no
other exit.

The copy. Line 165: the note's chord pattern, the chord's lane mask (lines 291 to 304, the OR of its notes'
lanes) with the kick bits masked off by 0x7F. Lines 196 to 199: on each new tick `num2` takes the previous chord's result, `num4` the previous chord's pattern
and `num3` this chord's. Lines 166 to 179: when `num4` is not zero and equals this note's pattern, the note does not
draw. It finds its own lane's rank in the pattern, walking set bits lowest first (the walker, lines 241 to 258), and
takes the bit of that rank from `num2` (lines 260 to 273). For a chord's first note `num4` and `num2` still hold the
chord two back; for a later note they already hold the chord one back.

The store. Line 206 writes the drawn pad to the note's lane; it is the only store into the note. Line 207 records the
tick.

The first tick. `num5`, the last tick, starts at 0 (line 127). So a first note on tick 0 counts as the same chord as a
note before it: its pad goes into `num6`, and `num3` never takes its pattern. A chord on tick 0 is never a copy source.
