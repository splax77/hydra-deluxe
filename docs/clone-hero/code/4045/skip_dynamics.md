# Clone Hero 1.0 (build 4045): what a skipped fill's last note scores

Source: `skip_dynamics.cs` beside this file, three excerpts of `DrumsPlayer` copied unchanged from `ilspycmd -t DrumsPlayer`
output of `C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (decompiled 2026-12-11, session
0a6e5b4f-2f43-4879-b16d-b0f9d7389a8b). The output's line numbers match the ones `coda_ending.cs` and `lane_velocity.cs`
cite for the same methods. Build 4045 has no addresses. The names are scrambled; line numbers are lines of
`skip_dynamics.cs`.

Plain version: in 1.0, both ways of passing over a fill send its last note through the drums hit handler, and that
handler reads the stored velocity of the note's own pad (`lane_velocity.md`). The stored value is from the last time
that pad was pressed. So an accent or ghost on a passed-over fill's last note earns its doubled points when the last
press of its pad was at accent or ghost strength. In 1.1 the same handler reads -1 for a pad not pressed in that input
read, so the note never earns it (page 6, SC-13).

Lines 3 to 9: the miss handler's first branch. When a base-player bool and a bool of the note are both true, the
missed note goes to the hit handler instead of being missed. The bool of the note is the same one line 39 tests
before the activation call, and line 66 tests the base-player bool too. This is the shape of 1.1's fill-end grant
(page 4, FL-31), but what sets either bool was not read in 1.0.

Lines 11 to 81: the press handler. Lines 32 to 35 remember a window note that carries `DRUM_ACTIVATION`, whatever pad
was pressed. Lines 36 to 52 handle a note whose own pad was pressed: when the base-player bool and the note's bool are
both true (and a setting at line 39 is clear) it calls the method at line 41 first, then the hit handler at line 52.
That method carries the scrambled name `code/facts-6142.tsv` gives 1.1's RVA 0x20F5640, which page 5 reads as the
Star Power activation. Lines 66 to 76: when the remembered note was not hit yet (the hit handler sets that bool at
`coda_ending.cs` line 380), the base-player bool is true, a pressed pad took no note, and a fourth bool is true, the
handler hits the remembered note (line 75) without the activation call. That is 1.1's wrong-pad hit (page 5, SP-20).
What the fourth bool means was not read.

Lines 83 to 94: the drums score method. Base points 50, plus 15 when a note bool is true, doubled when the note's
dynamics mark is true. The hit handler sets that mark only for a ghost or accent whose stored velocity falls on its
side of the threshold (`lane_velocity.cs` lines 106 to 124). So the mark is what pays an accent or ghost double in 1.0,
as the DynamicsHit flag does in 1.1 (SC-12).
