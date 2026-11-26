# Clone Hero 1.0 (build 4045): the coda, the big rock ending and the in-window flag

Source: `coda_ending.cs` beside this file: lines copied unchanged from `ilspycmd` 11.0.0.9375 output of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`),
decompiled 2026-11-26, session 052a4239 (task BRE-2), with `ilspycmd -p -o <empty folder> <that dll>`. The line numbers
in each section head of the `.cs` file are lines of the per-class files that command writes. Build 4045 has no
addresses; cite a rule as `Game code (4045): Class.Method`. The game's names are scrambled. The names on this page are
our own, given here; the ones not already in `../names-4045.tsv` are not added to it. Line numbers below are lines of
`coda_ending.cs`.

Name key: the chart is `Chart` and a track's data `TrackData`, as in `fill_generator.md`. The coda record is a small
object holding a tick and a name. The ending object is the big rock ending, built once per track. The in-window bool is
the player's flag that says the chart tick is inside the ending.

## Plain version

A big rock ending (BRE) is the free-play stretch at the end of a song, where the player hits anything they like.
In 1.0 the chart marks its start with a coda event.

The two readers find that event differently. The `.mid` reader takes only a text that is exactly `[coda]`, with no
trimming. The `.chart` reader takes only an `E` text that is exactly `coda`. Both store the coda each time they see one,
so a later coda replaces an earlier one: the last one wins.

When a drum track is built, the game looks through its written fills (the ones the chart names) for one that starts on
the coda tick. If it finds one, that fill becomes the ending object: a start second, a length in seconds, a start tick
and a length in ticks. A chart with no written fill on the coda tick has no ending.

Each frame the player sets its in-window flag while the chart tick is inside the ending. While the flag is set, the
drums player skips its per-note audio calls, skips the two methods that handle pads no note took, and calls the drums
stem with a different argument. The renderer draws the ending in the kick's column.

## K1 to K3: the `.mid` coda

K1 (lines 7 to 21) is the `.mid` loader's loop over the file's tracks after the first. Line 19 sends a track whose name
is `events` to the events reader. K2 (lines 24 to 48) is how a track's name is found: the first track-name event,
lower-cased (line 32), kept when it holds `part` or is `t1 gems`, `events` or `beat` (lines 33 to 45).

K3 (lines 51 to 92) is the events reader. It walks every text event of the track (line 53). Line 87 tests the text with
`Equals("[coda]")`: an ordinal, case-sensitive compare on the text as stored, with no trim, so `coda`, `[CODA]` and
`[coda] ` with a space are not a coda. Line 89 stores a new coda record with the event's tick on the chart, with no test
of what was there, so each later `[coda]` replaces the one before. The earlier tests in the same chain are `[section `
with no `_ENDOFSONG` (line 59), `[prc_` (line 71) and `[end]` (line 83); a text that passes one of them is not tested
for the coda.

## K4: the `.chart` coda

Lines 95 to 99 are the `E` line pattern. Line 99 captures as the event text everything between the two quotes, with no
trim. Line 102 is the chart's coda property, the same one K3 writes. Lines 105 to 113 send the `[Events]` section to the
events reader (line 111), and every other section name to a track reader (line 112).

The events reader is lines 116 to 175. Line 165 tests `value == "coda"`, an exact compare, so `[coda]` and ` coda` are
not a coda. Line 167 stores a new coda record with the line's tick, with no test of what was there, so a later coda
wins here too.

A text search of every per-class file the command wrote finds the coda property assigned in only these two places
(K3 line 89 and K4 line 167). So a track-local `E coda` line inside a drum section sets no coda in 1.0.

## K5 and K6: the two objects

K5 (lines 178 to 187) is the coda record: a tick, passed to its base class, and a name (always `"coda"` from K3 and K4).

K6 (lines 190 to 203) is the ending object. Line 192 is a constant 32768, and line 198 is its lane word, also 32768,
the name `../names-4045.tsv` gives `lane` on a chord. Then a start second (line 194), a length in seconds (line 196, the
same member a fill uses for its length in `fill_generator.cs` line 69), a start tick (line 200) and a length in ticks
(line 202).

## K7: where the ending is built

Lines 206 to 217 are the play data the track builder returns. Line 216 holds the ending. Lines 220 to 229 are the end of
the builder (`TrackBuilder.BuildPlayData` in `fill_generator.md`, the method whose drum branch line 22 of
`fill_generator.cs` sits in). Line 227 builds the ending and stores it on the play data. This call sits after the drum
branch closes, so it runs for every instrument; whether a guitar track ever holds written fills was not read.

The builder is lines 232 to 252. With no coda (line 234) it returns nothing (line 251). Otherwise it walks the track's
written fills (line 236, `TrackData.WrittenFills`) and takes the first whose start tick equals the coda tick (line 238).
Its end tick is the start plus the length (line 240). The ending's start second is the written fill's own (line 243),
its length in seconds is the seconds between the start tick and that end tick (line 244, `Chart.SecondsBetween` in
`../names-4045.tsv`), and its start tick and length in ticks are the fill's (lines 245 and 246). So the ending comes from a written fill as the chart wrote it, before any landing: it
does not need a chord. A track with no written fill on the coda tick gets no ending, and a generated fill is never one,
because generated fills are not in this list.

This is the same fill the landing step skips (`fill_generator.cs` line 90): a written fill on the coda tick never
becomes an activation, and it is the ending instead.

## K8: the in-window bool

Lines 255 to 259 are `BasePlayer`'s fields: the ending (line 255), the in-window bool (line 257) and its value on the
last frame (line 259). Lines 262 and 263 are the head of `BasePlayer.Update`, which the drums player's Update calls
first (line 422).

Lines 266 to 278 are in `BasePlayer.Update`. When the player has an ending (line 266), it keeps last frame's value
(line 268), then sets the bool (line 272) while the game manager's chart tick is at or past the ending's start tick and
before the start tick plus the length (line 270), and clears it otherwise (line 276). The chart tick is the one
`song_clock.cs` line 46 makes from song time each frame. Lines 281 to 289 are from player load: the play data from K7
becomes the player's (line 288 copies the ending).

A text search of every per-class file finds the bool's name only in `BasePlayer` and `DrumsPlayer`, so only the
drums player reads it.

## K9: what the bool changes in the drums player

The drums player's methods keep the scrambled names of their 1.1 twins, so `../facts-6142.tsv` names them: the miss
handler here has the name 1.1 gives its drums miss override, the hit handler the name of 1.1's note-hit handler, and the
second leftover method the name of 1.1's overhit method. The press handler has the name of 1.1's press handler.

The miss handler is lines 292 to 327. Line 322 makes an audio call for the note; lines 323 to 326 make a second audio
call with `false` only while the bool is clear. The hit handler is lines 340 to 390; lines 386 to 389 make its second
audio call with `true` only while the bool is clear. What the two audio calls do was not read (BassAudioManager is in
this assembly but its methods were not opened for this listing).

The press handler (head at lines 330 and 331) hands the pad bits it has left over to the two leftover methods: line 334
calls the second and line 337 the first, and line 393 is another caller of the first. The first is lines 396 to 417 and
the second lines 455 to 476. In both, the whole body sits inside `if (!bool)` (lines 398 and 457). Each body can reach
a call at line 413 or 472 and a counter step after it. In 1.1 the method with the second one's name is the overhit
method at 0x20DE9A0 (docs/audit/drum-lanes/play/f20de9a0.asm); that the 1.0 calls break the combo and count an overhit
was not read.

`DrumsPlayer.Update` is lines 420 to 452. While the bool is set it calls the audio manager's stem method for the
Drums stem with `false` and 0.15 (lines 431 to 434), and on the first frame after it clears it calls it once with
`true` (lines 435 to 438). Then comes the poll route (lines 439 to 451). When either of two flags is set, or a count is
0 and a third flag is clear (line 439), only the input dispatch runs (line 441). Else, while the bool is set, the
dispatch runs and then the press handler (lines 445 and 446). Else the press handler runs alone (line 450). What the
three flags and the count in line 439 mean was not read.

## K10: drawing the ending

Line 479 is the drums renderer's list of endings to draw. Lines 482 to 506 and 509 to 530 are its two maps from a lane
word to a column (the first hands over to the second when a flag it tests first is set, lines 484 to 487). In both, 32768 shares column 4 with
128 (lines 501 to 503 and 524 to 526); 128 is a kick bit (`DrumLanes` in `../names-4045.tsv`). Lines 533 to 542 are the
head of the renderer's Update: it adds the player's ending to the list once, when the list is empty (lines 539 to 542).
Lines 545 to 548 hand the list to a draw method. What that draw method draws was not read.
