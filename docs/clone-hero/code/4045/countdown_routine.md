# Clone Hero 1.0 (build 4045): the break countdown

Source: `countdown_routine.cs` beside this file: lines copied unchanged from the project output (`ilspycmd -p`, 11.0.0.9375) of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`),
decompiled 2026-12-16, session 7da1a307. Build 4045 has no addresses; the names here are our own.

| Listing lines | From |
|---|---|
| 1 to 75 | `Countdown.cs` 207 to 281, the routine |
| 77 to 87 | `BasePlayer.cs` 258 to 268, the next note |
| 89 to 109 | `BasePlayer.cs` 440 to 460, stepping past played notes |
| 111 | the play note's class, 242: its end |
| 113 to 114 and 116 to 120 | the chart builder, 624 to 625 and 641 to 645: its length |
| 122 to 124 and 126 to 129 | the clock's class, 94 to 96 and 106 to 109 |
| 131 to 132 | `GameManager.cs` 447 to 448, the clock's setup |
| 134 to 145 | the track's class, 349 to 360: adding a note |
| 147 | `BasePlayer.cs` 222, the placeholder last note the player starts with |

## Plain version

The game waits until 0.2 seconds after the last note ends. If the next note is then 10 seconds away or more, it shows the
countdown until just under 2 seconds are left. It decides this once for each next note.

## The lines

Line 8 waits while the clock is before the last note's end plus 0.2. Lines 13 to 17 stop for good when no note is left.
Lines 18 to 21 look once at each new next note and test its start against the clock plus 10. Lines 24 to 26 take the
last note's end and the next note's start as the two ends of the ring. Line 33 casts the seconds left to a whole number,
which rounds down. Lines 34 to 46 write measures or seconds. Line 47 sets the ring's share. Lines 48 to 54 set the
opacity to the seconds left minus 2 once the whole number is 2 or less, and lines 55 to 58 end it at 1 or less.

Lines 89 to 109 step over every note whose whole chord has been hit or missed, and keep the last one stepped over. Its first
gem is the one whose end line 111 gives: start plus length. Lines 113 to 120 set the length: a `.chart` note always gets its
written length, and a `.mid` note only when that is above a third of the resolution.

Line 126 to 129 and 132: the clock follows the audio position divided by the song speed, which line 131 hands it.

Lines 134 to 145 add each note at the end of the track's list, so a chord's first gem is the one written first.

No class but `BeatPulse` itself names `BeatPulse` in the decompile, and the routine sets only the opacity, so nothing pulses.
The text `cutoff` appears nowhere in it.

Line 147: the player starts with a placeholder last note built from 0f, 0f, 0, so before any chord is played the last note ends at 0.
