# Clone Hero 1.0 (build 4045): what a missed note does to a Star Power phrase and to a solo

Source: `missed_note.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output of
1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Line 1 is line 77081 (the
phrase tracking flag), line 3 is line 77088 (the note cursor), line 5 is line 77126 (the solo score), line 7 is line
77193 (the score), lines 9 to 29 are lines 77395 to 77415 (the window walk's cursor step), lines 31 to 38 are lines 77536
to 77543 (the player's solo end), lines 40 to 47 are lines 77564 to 77571 (the player's solo start), lines 49 to 77 are
lines 77848 to 77876 (the rest of the hit routine), lines 79 to 111 are lines 77969 to 78001 (the phrase strip), lines
113 to 124 are lines 89996 to 90007 (a play note's flags), lines 126 to 139 are lines 90059 to 90072, lines 141 to 144
are lines 90103 to 90106 and lines 146 to 188 are lines 90138 to 90180 (the chord walk), lines 190 to 192 are lines
90190 to 90192 (a note's links to its chord-mates), lines 194 to 207 are lines 90249 to 90262 (a chord's note count),
lines 209 to 213 are lines 90272 to 90276 and lines 215 to 217 are lines 90300 to 90302 (flag getters), lines 219 to
250 are lines 57207 to 57238 (the phrase marking), line 252 is line 57483 and lines 254 to 276 are lines 57549 to 57571
(the sustain marker and its call), lines 278 to 320 are lines 57734 to 57776 (the solo marking), lines 322 to 385 are
lines 57142 to 57205 (the solo list the solo counter reads), lines 387 to 391 are lines 60521 to 60525 (its call),
lines 393 to 405 are lines 60358 to 60370 (`SoloCounter` fields), lines 407 to 458 are lines 60440 to 60491 (the solo's
end and pay), lines 460 to 482 are lines 60678 to 60700 (the solo's hit count) and lines 484 to 499 are lines 60772 to
60787 (the solo's start), lines 501 and 502 are lines 57397 and 57398 (the cutoff), lines 504 to 506 are lines 57415 to
57417 (a note's length, in seconds), line 508 is line 57473 (the note built with it), line 510 is line 98772 (a .mid
note's length), line 512 is line 98884 (the .mid drum note built with it), line 514 is line 45037 and line 516 is line
45066 (the same for a .chart note). Lines 1 to 111 sit in `BasePlayer`, lines 113 to 217 in the play note class, lines 219
to 391 and 501 to 508 in `TrackBuilder` and the solo counter's caller, and lines 393 to 499 in `SoloCounter`. The miss, the streak's end and
the start of the hit routine are in `drum_hits.cs` lines 135 to 249. Build 4045 has no addresses; the names here are
our own.

## Plain version

A miss copies the missed note's own Star Power flag into the player's phrase tracking flag, then ends the streak. When
that flag is set, ending the streak runs the phrase strip. The strip starts at the note cursor, the first note of the
first chord the window walk has not yet seen fully judged. It takes the Star Power flag off every note from there on,
and at the first note carrying the phrase-end flag it takes both flags off that note's whole chord and stops. A phrase
is awarded only on a hit of a note that still carries the phrase-end flag, while the tracking flag is set, and once
every note of that note's chord is hit. So a missed note inside a phrase means that phrase gives no Star Power.

A solo's size N is the number of notes from its first chord to its last; on drums every note counts. A hit inside a
running solo adds one to the solo's hit count h. At the solo's end, a solo with h / N at 60% or more pays
int(h * ((h / N - 0.5) * 2) * 10) * 10, and below 60% pays 0. That amount goes into the player's solo score, which the
score adds.

## The lines

Lines 9 to 29: after the window walk's misses (`drum_hits.cs` lines 61 to 113), the cursor moves on while every note of
the chord at it is hit or missed (lines 13 to 22), by that chord's note count (line 24). The count is lines 194 to 207:
the chord walk from the note, counting every note it yields. The cursor starts at 0 (decompile line 77581, the player's
reset), so it always sits on a chord's first note.

Lines 126 to 188: the chord walk. It is built on a note (lines 181 to 188). Each step first follows the next links
(lines 148 to 157), then, from the start note again, the previous links (lines 158 to 167), and last yields the start
note itself (lines 168 to 172). So it walks the start note's whole chord. The links are lines 190 and 192; the
play-note builder sets them only between notes on one tick (`drum_hits.cs` lines 16 and 26 to 30).

Lines 49 to 77, the rest of the hit routine, whose start (`drum_hits.cs` lines 227 to 249) sets `flag` false when a note
of the hit note's chord is not yet hit (drum_hits.cs lines 231 to 239). A hit on a SOLO_BEGIN note starts the solo when
none runs (lines 49 to 52). While a solo runs, the hit adds one to its count (lines 53 to 55), and a hit on a SOLO_END
note with `flag` still true ends it (lines 56 to 59). Lines 62 to 65: when the tracking flag (line 1) is clear, the hit
note's own Star Power flag sets it. Lines 66 to 75: when the hit note carries STAR_POWER_END (the getter at line 211),
the tracking flag is set and `flag` is true, the phrase is awarded (lines 68 to 73, skipped in one global mode) and the
tracking flag is cleared (line 74).

Lines 79 to 111: the phrase strip. The backward part (lines 81 to 92) runs only when the note at the cursor carries
EXTENDED_SUSTAIN (the getter at line 213, the flag at line 120). It walks back from the note before the cursor and clears
STAR_POWER on each note while that note carries both EXTENDED_SUSTAIN and STAR_POWER (lines 86 to 90). Its loop runs
while the index is above 0 (line 83), so the chart's first note is never reached. The forward part
(lines 93 to 110) walks from the cursor to the end. On the first note with STAR_POWER_END (line 95) it clears STAR_POWER
and STAR_POWER_END on every note of that note's chord (lines 97 to 103) and stops (line 104). Every note before that
one loses STAR_POWER (lines 106 to 109).

Which drum notes carry EXTENDED_SUSTAIN: the play-note builder gives it to a note when the next note it builds is on
the same tick (`drum_hits.cs` line 22, under the tick test at line 16), so every note of a chord but the last. The flam
step gives it to the flammed note and clears it on the copy it inserts straight after (`note_order.cs` lines 124, 126
and 163 to 165). The sustain marker, lines 254 to 276, called for every instrument at line 252, gives it to a note with
a length (line 259) and a later note that starts inside that length, or that has no length and starts no later than the
length's end (the test at line 271, the flags at lines 273 and 274); the note with the length gets it only when such a
later note exists. The test at line 259 reads the note's length in seconds, which the note builder sets from the
chart: a .chart note keeps its whole length (line 504 passes its first test, `!isMIDIChart`, line 514 is the length and
line 516 builds the note), and a .mid note keeps one only when its length in ticks is above int(resolution / 3) (line 501
is the cutoff, line 504's second test; the .mid length is line 510, and line 512 builds the note), else its length is 0.
The note's length in ticks (the last argument at line 508) is always the whole length, and the marker uses it for the
end of the length (line 263) and for the "has no length" test (line 271). So the backward part usually stops at once:
the previous chord's last note has no length, so it lacks EXTENDED_SUSTAIN. It goes further back only when drum notes
before the cursor keep a length.

Lines 219 to 250: the phrase marking. Every note inside a phrase gets STAR_POWER (line 240), and when the next note is
past the phrase's end (line 241) every note of this note's chord gets STAR_POWER_END (lines 243 to 247).

Lines 278 to 320: the solo marking. For each solo it counts the notes from the solo's start tick up to its end tick,
leaving out a SLAVE note except on drums (lines 281 and 290), stores the count (line 308), puts SOLO_BEGIN on every
note of the first counted note's chord (lines 309 to 313) and SOLO_END on every note of the last note's chord (lines 314
to 318). Lines 322 to 385: the list the solo counter reads (its call is line 389) counts again, from the first
SOLO_BEGIN note (lines 346 to 354), every note that is not SLAVE (lines 356 to 359), and closes at a SOLO_END note that
on drums is alone on its tick or has no next link, the last of its chord (line 360). Its count is the solo's N (line
368 or the kept entry at line 377). On drums no note is SLAVE (`drum_hits.md`), so every note counts.

Lines 484 to 499: the solo's start clears the solo's ended flag (line 487), sets the hit count to -1 (line 488), reads N
(line 491) and calls the hit count once (line 493), so the count starts at 0. Lines 460 to 482: the hit count does
nothing once the solo has ended (lines 463 to 466); otherwise it adds one, clamped to 0 and N (line 469), and works out
the percent as int(h / N * 100) (line 470). The player's solo start and end (lines 40 to 47 and 31 to 38) call these and
keep the player's own solo-running flag. Lines 407 to 458: the solo's end sets the ended flag (line 409), and pays
int(h * ((h / N - 0.5) * 2) * 10) * 10 when the percent is 50 or more (lines 411 to 414), else 0 (lines 415 to 418). The ladder then sets it to 0 again
for a percent under 60 (lines 443 to 446). The end-message ladder is lines 419 to 447. Line 452 adds the amount to the player's solo score (line 5), and the
score is the notes' score plus the solo score (line 7).

The miss side, in `drum_hits.cs`: lines 169 to 190 mark the note missed, return at once for a SLAVE note (lines 172 to
175), copy the note's Star Power flag into the tracking flag (line 176) and end the streak (line 177). For a local
player a missed SOLO_END note ends a running solo (lines 180 to 182), and otherwise a missed SOLO_BEGIN note starts the
solo (lines 184 to 186). Lines 135 to 167, the streak's end: when the tracking flag is set it runs the strip and clears
the flag (lines 145 to 149), before the remote-player return at lines 150 to 153.
