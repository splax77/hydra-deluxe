# Clone Hero 1.0 (build 4045): what happens when a mix event fails to parse

Source: `mix_parse_failure.cs` beside this file: blocks copied unchanged from the same `ilspycmd` 11.0.0.9375
single-file output of 1.0's `Assembly-CSharp.dll` (MD5 `a5e7064d6c770e010a83b83d56d99c31`) that `disco_apply.md` names,
made again 2026-12-14 in session 2a1bdb5f. Lines 1 to 85 are lines 40240 to 40324 (the .chart file reader), lines 87
to 103 are lines 40888 to 40904 (the chart loader), lines 105 to 114 are lines 36675 to 36684 (the song scan's load
check), lines 116 to 118 are lines 36632 to 36634 (the badsongs.txt heading), lines 120 to 128, line 130 and lines 132
to 138 are lines 36207 to 36215, 36290 and 36313 to 36319 (the song scan's loop), and lines 140 to 154 are lines 99063
to 99077 (the .mid loader). Build 4045 has no addresses; the names here are our own.

## Plain version

`mix_readers.cs` has two calls that throw on bad text: `int.Parse` when the difficulty part is not a number, and, in a
.mid, `Substring(0, 5)` when the third part is shorter than 5 characters. Neither reader catches it, so the whole chart
fails to load, not just the marker. A song scan then leaves the chart out of the library. For a .chart, the folder is
listed in badsongs.txt under "corrupt (or broken)" files; for a .mid, the scan records "Encountered exception while
attempting to load" with the folder.

Examples, read from the code and not tried in the game: `E mix_x_drums0d` in a .chart, and `[mix x drums0d]` or
`[mix 3 dr]` in a .mid.

## The lines

.chart: lines 3 and 77 to 81: the whole file read sits in one try, and its catch logs the exception and clears the
chart's loaded flag (line 80). Line 67 is the section call that reaches the E line reader (`chart_mix_text.cs`).
Lines 108 to 113: the scan's load check finds that flag clear, adds the folder to the list that lines 116 to 118 print
under "corrupt (or broken)", and returns false, so the chart is not added.

.mid: lines 144 to 152: the .mid loader catches only the file read, and line 153 reads the tracks, the drum part with
it, outside any catch. Lines 92 to 102: the chart loader calls the .mid loader (line 100) or the .chart reader (line
102) with no catch of its own. Line 102's constructor opens `notes.chart` and reaches the reader at line 1 through
decompile lines 40203 to 40223 and 40106 to 40111, not copied here. Lines 123 to 138: the scan's loop holds the load check (line 128 for a .sng, line 130
for a folder) in a try whose catch (lines 132 to 138) records the message and the exception and goes to the next
folder, so the chart is not added.

Only the song scan was read. Other places that load a chart (lines 87 to 103 are the shared loader) were not followed.
