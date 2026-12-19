# Clone Hero 1.0 (build 4045): the drum hit window and when the window walk runs

Source: `drum_window.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output
of 1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Lines 1 to 4 are
lines 77261 to 77264 (the window walk's call in the base Update, which starts at line 77247), lines 6 to 14 are lines
77554 to 77562 (a note's whole window), line 16 is line 77941 (the precision flag, set in the base Awake, which starts
at line 77912), lines 18 to 26 are lines 106496 to 106504 (the drums window formula) and lines 28 to 41 are lines
107269 to 107282 (the drums Awake, which starts at line 107254). Lines 1 to 16 sit in `BasePlayer`, lines 18 to 41 in
`DrumsPlayer`. Build 4045 has no addresses.

Name key for names not yet in `../names-4045.tsv`: the per-note whole window `BasePlayer.NoteWindow`
(`ˀʼʵʾʾˀʸˀʽˀʺ`, line 6); the window formula `BasePlayer.WindowFormula` (`ʹʹʴˁʹʶʲʺʲʲʿ`), overridden by
`DrumsPlayer.WindowFormula` (line 18); the precision flag `BasePlayer.precisionMode` (`ʴʿʽʸʳʿʹˁʹˁʸ`, line 16); the
neighbour-gap flag `BasePlayer.useNoteWindow` (`ʲʳʶʹʶʸʳʾʾʳʶ`, line 29); the back clamp `BasePlayer.windowBack`
(`ʲʾʾʸʶʾʺʺʵʳʼ`) and the front clamp `BasePlayer.windowFront` (`ʿʾʸˁʾˁˀˀʻʻʼ`). `CheckWindow` (`ʹˀʲʺʹʿʾʾʽʴʷ`) is in
`../names-4045.tsv` already and copied in `drum_hits.cs` lines 61 to 113.

## Plain version

On drums, 1.0 gives each note a window from the gaps to the notes either side, the same way 1.1 does. The two
clamped half-gaps are added, turned into milliseconds and put through a formula; the note gets half the result on
each side. With Precision Mode off the formula is 1.1's normal-mode formula, and the clamps are 0.0375 s and 0.085 s.
With Precision Mode on it is a second formula, with clamps of 0.025 s and 0.04 s. In each frame the base Update runs
the window walk, which misses notes whose window has passed, before the drums Update runs the hit check.

## The lines

Lines 1 to 4: the base Update calls `CheckWindow` (line 3) unless a test on lines 1 and 2 stops it.

Lines 6 to 14: a note's whole window. It finds the note's index (line 8) and the notes on either side by tick (lines
9 and 10), clamps each half-gap between the two values passed in (lines 11 and 12, the clamp `ˀʵˁʴʾʶʽʺʼʴʹ` is not
copied), and returns the formula of their sum (line 13).

Line 16: the precision flag is true when the player has the Precision Mode modifier.

Lines 18 to 26: the drums formula. Line 20 turns the summed gap into milliseconds. With the precision flag set,
line 23 returns (13.0 - (-0.04 x - 0.0004 x^2) x 12.4805915) / 1000, which is 13 + 12.4805915 x (0.04 x + 0.0004 x^2)
milliseconds. Otherwise line 25 returns (-20.0 + (0.0110924369747899 x - 2.628539e-05 x^2) x 170.0) / 1000. Both
results are seconds.

Lines 28 to 41: the drums Awake. After the base Awake (line 28) it sets the neighbour-gap flag (line 29). With the
precision flag set, the back clamp is 0.04 s and the front 0.025 s (lines 32 and 33); otherwise 0.085 s and 0.0375 s
(lines 39 and 40). `CheckWindow` passes the front and the back to `NoteWindow` (`drum_hits.cs` line 74) when the
neighbour-gap flag is set (line 72) and gives each side half the whole window (line 75). For a bot or a remote player
(the flag at `drum_hits.cs` line 77, set at lines 78067 and 78075 of the decompile) the early side is 0 and the late
side is the back clamp (lines 79 and 80).
