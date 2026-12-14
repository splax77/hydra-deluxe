# Clone Hero 1.0 (build 4045): how a .chart E line's text is cut, and which difficulty a marker reaches

Source: `chart_mix_text.cs` beside this file: blocks copied unchanged from the same `ilspycmd` 11.0.0.9375 single-file
output of 1.0's `Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`) that `disco_apply.md` names, made again
2026-12-14 in session 2a1bdb5f. Lines 1 to 27 are lines 44669 to 44695 (one track line), lines 29 to 45 are lines 44960
to 44976 (the tick reader), lines 47 to 61 are lines 45089 to 45103 (the E line's text, just before line 1 of
`mix_readers.cs`), lines 63 to 67 are lines 44697 to 44701 (where a mix event is stored), lines 69 to 82 are lines 44931
to 44944 (the track's constructor), lines 84 to 94 are lines 57575 to 57585 (difficulty to number) and lines 96 to 106
are lines 57023 to 57033 (number to difficulty). Build 4045 has no addresses; the names here are our own.

## Plain version

In a .chart track section, 1.0 reads a line as a tick, then skips exactly five characters (` = E `), and takes the
rest of the line up to the first carriage return or line feed as the text. Nothing is trimmed or unquoted before the
`mix` test, so a leading space, a quote mark or a trailing space stays in the text.

Each drum section is its own track with its own difficulty. A mix event is stored on the track of the section it sits
in, with the number it names. The disco method then uses only the events whose number equals that track's own number
(Easy 0, Medium 1, Hard 2, Expert 3). So a .chart marker counts only in the section of the difficulty it names; one
that names another difficulty, or a number outside 0 to 3, does nothing.

## The lines

Line 3: the tick. Line 10: five characters skipped. Line 11: the character two back, the `E`, picks the event kind,
and lines 19 and 20 send an E line to the text reader. Lines 34 to 42: the tick reader takes digits and stops at the
first other character. Lines 49 to 61: the text runs from there to the first `\n` or `\r`.

Line 66: a mix event goes on this track's own event list. Line 81: the track keeps the difficulty it was made for.
Lines 88 to 92: that difficulty becomes the number the disco method compares (`disco_apply.cs` lines 4 and 10).
`mix_readers.cs` line 8 calls the number-to-difficulty map (lines 100 to 104 here) and drops its result, so in a .chart
the number never picks a track. In a .mid it does (`mix_readers.cs` line 35): a number outside 0 to 3 goes to the
Expert track, where it still does not equal 3, so it does nothing there either.

The number itself is read by `int.Parse` (`mix_readers.cs` lines 7 and 30). Microsoft's documentation for
`Int32.Parse(String)` says it takes the form `[ws][sign]digits[ws]`, so `03`, `+3` and ` 3 ` read as 3.
