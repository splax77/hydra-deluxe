# Clone Hero 1.0 (build 4045): how the game makes and places drum fills

Source: `fill_generator.cs` beside this file. Its F1 to F5 are copied unchanged from
`ilspycmd` output of `C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll`
(decompiled 2026-10-30, session b02ab3e6-76ac-4735-8576-04b87f32bb8d). Build 4045 is a Mono
build, so there are no addresses; a rule is cited as `Game code (4045): Class.Method`. The game's names
are scrambled, so every name below is our own readable name; `../names-4045.tsv` maps each one to the
scrambled name that `fill_generator.cs` uses. Line numbers are lines of `fill_generator.cs`. A banner comment
at the head of each method gives its line range in the full decompiled file.

Name key (role, readable name): the chord list of a drum track is a list of chord objects
`Chord`; a fill is an object `DrumFill` (start time, length in seconds, start tick, length in ticks,
and a "still on" flag); a written fill (one the chart file names) is `WrittenFill` (start tick, length in
ticks); the tempo map is `BeatGrid`; the chart is `Chart`; the per-track data is `TrackData`.

## Where the choice is made (lines 8 to 29)

Lines 9 to 19 are the head of `TrackBuilder.BuildPlayData`, the method that builds a drum track's play data.
Line 22 is the whole choice. If the track has no written fills at all (`WrittenFills.Count == 0`), the game
generates fills with `TrackBuilder.GenerateFills`. If the track has even one written fill, the game places only
the written fills with `TrackBuilder.PlaceWrittenFills` and generates none. The test is on the whole track, not on a
stretch of the song, and not per difficulty beyond what the track holds. This is the 1.0 answer to "does one
written fill stop generated fills".

## F1: the generator, `TrackBuilder.GenerateFills` (lines 32 to 79)

Lines 36 to 39: if the chord list exists and is empty, return an empty list.

Line 41: `num` is one 64th note in ticks, `12 * resolution / 192`, rounded. (`standardResolution` is 192.) At the
usual resolution of 192 that is 12 ticks.

Line 42: the loop walks the tempo map's list of measure lines `measureLines` (built by F5; lines are real-time
seconds) starting at index 1, the second measure line, and normally steps by 4. So the first candidate is the
second measure line, then every fourth line after it.

Lines 44 and 45: for the candidate line `i`, the fill's start time is the point halfway between measure line
`i-1` and measure line `i` (half a measure of real time before the line), and the fill's end time is line `i`.

Lines 46 to 51: find the chord nearest to line `i` (F4), searching from the last accepted chord onward. If no
chord comes back (-1), `i -= 3; continue;` makes the loop's `i += 4` net to `i + 1`: the game tries the very next
measure line instead of skipping four.

Lines 52 to 59: the nearest chord's time must be within 0.25 seconds of the measure line (`num5 > 0.25f`, absolute
difference). If not, the same `i -= 3; continue;` tries the next measure line. The tolerance is real time, not
beats.

Lines 60 to 76: accept the chord. Remember its index so the next search starts there. Pick the chord's
activation note with F3 (the highest drum pad in the chord). If F3 returns a note, set the `DRUM_ACTIVATION`
flag on it (1.0 value 0x100) and add a fill: start time (half a measure before the line), length in seconds
(time of the activation note's tick plus one 64th note, minus the start time), start tick (the start time turned
into a tick), length in ticks (note tick plus the 64th note minus the start tick), flag on. If F3 returns nothing,
no fill is added for this line and the loop still moves on by 4.

Line 78: return the list.

What this means: a generated 1.0 fill covers half a measure of real time up to the chosen chord and runs one
64th note past the chord's activation note. It is not the same shape as the 1.1 generator, which starts the fill
on the measure line (see `docs/adr/0010-legacy-fill-deadline-is-a-cli-only-mode.md`, 2026-10-15 note).

## F2: written fills, `TrackBuilder.PlaceWrittenFills` (lines 82 to 115)

Lines 86 and 87: `num` is `6 * resolution / 192` ticks (a 128th note at 192) and `num2` is `12 * resolution / 192`
ticks (a 64th note).

Lines 88 to 93: for each written fill in the track, skip it when the chart has a "coda" object and the fill starts
on exactly the coda's tick (the object `Coda` is created from an event named "coda" at
line 432 of the `Chart` class's file in the full decompile). That fill is the big rock ending, not a normal fill.

Lines 94 to 96: `num3` is the fill's end tick (start plus length). The method looks for the chord nearest to the end
tick with F4's rule but with limits: it must not lie before the fill's start tick and must not lie after the end
tick plus `num` (the call is `chords.NearestChordInRange(num3, fill.tick, num3 + num)`; its body is F14, lines 755 to 793). If both neighbours of the end tick fall outside the limits
it returns nothing and the fill is dropped. If only one is inside, that one is taken; if both are inside the nearer
wins and a tie goes to the later chord.

Lines 97 to 114: with a chord found, pick its activation note with F3, set the 0x100 flag, and add a fill whose
start is the written fill's start, whose length in seconds runs from the written start to the activation note's
tick plus a 64th note, and whose length in ticks is the note's tick minus the start plus a 64th note. Note that the
fill's length is set by the activation note, not by the length written in the file.

## F3: the activation note, `TrackBuilder.PickActivationNote` (lines 119 to 143)

The chord's lane mask is `LaneMask`. `num & 0x7F` is its pad lanes and `num & 0x180` is its two kick bits. If there
is any pad lane, the target lane is the highest set bit of the pad lanes (`BitMath.HighestSetBit`, the bit
smearing at lines 636 to 644 of the `BitMath` class's file). If there is none and the second argument is true (both callers pass
true), the target is the lowest set kick bit (`LowestSetBit`, `x & ~(x - 1)`, line 377). The method returns the first
note in the chord whose lane equals the target, or nothing. These two helpers are not copied.

## F4: the nearest chord, `ChordListSearch.NearestChord` (lines 146 to 169, helpers 172 to 195)

`FirstAfter` (lines 172 to 182) returns the index of the first chord whose tick is strictly after the target
tick, or 0 (not -1) when there is none. `LastAtOrBefore` (lines 186 to 195), called with its flag true, returns the index
of the last chord whose tick is at or before the target, or -1. `NearestChord` compares the two: with neither it
returns -1; with only one it returns that one; with both, it returns the earlier chord when the later one is farther
from the target than the earlier one is, else the later chord. A chord exactly on the target is the "at or before"
one at distance 0, so it wins. A tie goes to the later chord. The tick field both helpers read is a `uint` (F8).

A target after the last chord takes chord 0. `FirstAfter` returns 0 (line 182), so line 149 starts the reverse search
at index 0, and the walk from index 0 downward (F12) visits only chord 0, which is at or before the target. Both
candidates are chord 0, so chord 0 comes back whatever the type of the subtraction at line 164. The 0.25 s test in F1
then throws it out, unless chord 0 is itself the last chord.

Two consequences the plan had wrong. First, `FirstAfter` never returns -1, so `NearestChord` never returns -1 on a
chord list that is not empty, and F1's miss branch at lines 47 to 51 never runs: only the 0.25 s test at lines 55 to 58
rejects a line. Second, the reverse search at line 150 walks down to index 0. It is not bounded by the last chord F1
used, so it can return a chord before that one.

## F5: the measure lines, `BeatGrid.BuildLines` (lines 199 to 257)

Lines 201 to 206: start at tick 0 and run to the chart's last tick. Lines 207 to 255 walk one beat at a time; the step
is `resolution * 4 / denominator` ticks (line 253). Line 209 reads the time signature at the current tick and line 211
sets `flag` when it is the first beat or the numerator or denominator differs from the previous beat's. Lines 212 to 216:
on a change both counters (the beat within the measure and the beat since the change) restart at 0, so the measure grid
restarts at the first beat of a new time signature. Lines 217 to 220: when the beat within the measure reaches the
numerator it goes back to 0. Line 221: a beat that is first in its measure (or the first after a change) is a measure
start. Lines 223 to 233: the one exception is a numerator of 1 once at least one beat has passed since the change, where
the beat is stored as BEAT_STRONG or BEAT_WEAK instead. Lines 234 to 241: otherwise the beat is stored as MEASURE (line
240); if the previous beat's denominator was above 4 its stored kind is first overwritten with BEAT_WEAK (line 238), which
changes the kinds list only, not the list of measure times. Lines 243 to 250: every other beat is BEAT_STRONG or BEAT_WEAK
(strong when the denominator is 4 or less or the beat count divides evenly by denominator / 4). Each stored beat adds its
time in seconds to a list; a MEASURE also adds that time to the measure-line list `measureLines` that F1 walks (the
class `BeatGrid`, method `AddLine` at full-decompile lines 28 to 36). I read the field holding the numerator as
`numerator` and the denominator as `denominator` from how the step uses them; the chart parser's fields were not traced.

## F6 to F13: the helpers, read 2026-11-21 (session 63088e3d)

F6 (`TrackBuilder.ActivationNoteFor`): F1 and F2 pass false as its first flag, so it calls F3.

F7 (`BitMath.HighestSetBit`, `BitMath.LowestSetBit`): the first smears the bits right and keeps the top one; the
second keeps the bottom one, `x & ~(x - 1)`.

F8 (the lanes): a drum chord's lane bits come from each note's kind (`TrackBuilder.DrumLaneBit`, through
`TrackBuilder.LaneBitsFor`). The bits are TomRed 0x1, TomYellow 0x2, TomBlue 0x4, TomGreen 0x8, CymbalYellow 0x10,
CymbalBlue 0x20, CymbalGreen 0x40, KickOrange 0x80, DoubleKickOrange 0x100. F3's pad mask is 0x7F, so the highest pad
bit ranks every cymbal above every tom. The order F3 picks in is Green cymbal, Blue cymbal, Yellow cymbal, Green tom,
Blue tom, Yellow tom, Red, then the lowest kick bit (kick before 2x kick). A .mid chart's yellow, blue and green notes
are cymbals until tom markers 110 to 112 turn them into toms; a .chart's are toms until cymbal markers 66 to 68 turn
them into cymbals. A chord's tick is a `uint` and its time a `float`, copied from its note when the chord is built.

F9 (the clock): a chart object's second is `Chart.TickToSeconds` of its tick, a float with no rounding: the start
second of the last tempo at or before the tick, plus the ticks since that tempo / timing resolution * 60 / BPM, where
BPM is the stored milli-BPM / 1000. Each measure line's second is the same conversion of its beat's tick (F11).
`Chart.SecondsBetween` is the difference of two such seconds, or 0 when the ticks are equal. `Chart.SecondsToTick`
clamps a negative second to 0, takes the last tempo whose start second is strictly before the given second, and adds
`(uint)Math.Round(seconds since that tempo * BPM / 60 * timing resolution)` to its tick, so a half rounds to even.
The timing resolution is the chart's resolution times the song speed (1 at 100%); the 64th note and the beat step
use the chart's own resolution.

F10 (the last tick): F5 walks to the largest note tick plus sustain length over every track and difficulty of the
chart, plus one beat of the timing resolution, and includes that tick.

F11 (`BeatGrid.AddLine`): every beat adds its second to the beat list; only a MEASURE also adds it to `measureLines`.

F12 (StrikeCore's ranges): the start index is clamped to the list, and a start outside it gives an empty walk. A
forward walk runs from the start to the end; a reverse walk runs from the start down to index 0.

F13 (Unity's Mathf.RoundToInt, from UnityEngine.CoreModule.dll, not the game's code): `(int)Math.Round(f)`, which rounds a half to even. So 1.5 gives 2, 2.5 gives 2 and 0.5
gives 0, and at resolution 24 the 64th note of line 41 is 2 ticks.

## F14: the chord nearest a tick within limits, `ChordListSearch.NearestChordInRange` (lines 754 to 793)

Added 2026-12-19 in session e6604113, copied unchanged from lines 4919 to 4957 of the `ilspycmd` 11.0.0.9375
single-file output that `note_shuffle.md` names. F2 calls it at line 95 with the fill's end tick as the target, the
fill's start tick as the low limit and the end tick plus `RoundToInt(6 * resolution / 192)` as the high limit (line 86;
the 192 is `standardResolution`, declared at line 11286 of that output). Line 757 takes the first chord strictly
after the target (F4's helper at lines 172 to 183) and line 759 the last chord at or before it (lines 186 to 196,
with its same-tick flag true). With neither found it returns nothing (lines 760 to 763); with one found it returns
that one (lines 764 to 771). With both, a chord before the low limit (line 774) or after the high limit (line 775)
is ruled out, and with both ruled out it returns nothing (lines 776 to 779). Otherwise the nearer wins, and a tie
goes to the later chord (lines 788 to 792). F2 then hands the chord to F6 with the kick flag true (line 98).

Limits of this reading: the obfuscator renames every field, so the role names above are my reading of how each is used.
The numbers 12, 6, 192, 0.25 and 4 are literals in live code. The dead twin `DrumsPlayer.UnusedFillCheckTwin` has scrambled
literals (491, 1618, 1219) and is never called anywhere in the four decompiled assemblies (Assembly-CSharp, firstpass, StrikeCore, CHNet.Core; grep of the whole output
found only its definition), so it is not part of any rule.
