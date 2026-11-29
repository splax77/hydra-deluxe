# Clone Hero 1.0 (build 4045): the per-lane hit velocity

Source: `lane_velocity.cs` beside this file, five excerpts of `DrumsPlayer` copied unchanged from `ilspycmd` output of
`C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll` (decompiled 2026-11-29, session
e389ad0a-da6c-4916-a236-1a0209b4950e). Build 4045 has no addresses. The names are scrambled; line numbers are lines of
`lane_velocity.cs`.

Plain version: 1.0 keeps one stored velocity per pad. A pad's value is written only when that pad is pressed, and it
is cleared only once, when the drums player is made. So a note hit by another pad's press reads the velocity of the
last time its own pad was pressed. Build 1.1 works the value out again every input read and gives -1 to any pad not
pressed that frame (`../6142/lane_velocity_337E10.md`), so there the same note reads -1.

Lines 3 to 25: the store is a private struct of `DrumsPlayer` with eight ints, one per pad, and a method that sets all
eight to -1.

Lines 28 to 41: `Awake` calls that reset (line 41). It is the only call of it in `DrumsPlayer`, and the struct is a
private field of `DrumsPlayer`, so nothing else clears it.

Lines 43 to 54: the input read for a player that is not the bot. For each pad, the value is written only inside
`if (GetButtonDown(...))`: round((GetAxis - 0.5) * 2 * 127), or -1 when the kit setting's CurrentValue is -1. The
listing shows two of the eight pads; the other six are the same shape.

Lines 56 to 88: the velocity pick returns the stored value for the note's own pad (the note's pad word, compared with
1, 2, 4, 8, 128, 16, 32 and 64), never the pad pressed.

Lines 90 to 127: the hit handler calls that pick and marks a ghost when the value is at least 0 and under the
threshold, an accent when it is at or over it, as build 1.1 does (SC-13).
