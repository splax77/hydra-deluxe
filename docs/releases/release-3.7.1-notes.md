Hydra Deluxe 3.7.1 fixes Stage Tour's Preview, whose time, measure and score boxes could stay at zero in 3.7.0. It also scans both your Clone Hero and your Stage Tour libraries each time it opens. Your saved results stay current, so there is nothing to analyze again.

**Update from the app.** If you run 2.12.0 or later, the bar at the top of the window offers this release the next time Hydra Deluxe starts; click `Update`. If you run 2.11.0 or 2.11.1 with its update check on, a line under the toolbar offers it once its daily check runs. From 2.10.2 or earlier, download the `-setup.exe` file below and run it.

**Stage Tour's Preview works on an older library again.** In 3.7.0, a Stage Tour library last scanned by an earlier version lost each song's length when it was read. The Preview then played with a length of zero: the highway and the seek bar moved, but the time box stayed at `0:00.000`, the measure box at `m1.1.0`, and the score at 0. Hydra Deluxe now reads the lengths your library already holds, so the Preview works without a new scan.

**The first scan after updating reads only what changed.** Coming from 3.7.0, the first scan skips every chart that hasn't changed, as usual. Coming from an earlier version, it reads every chart once, as 3.7.0 did.

**Both libraries are scanned when Hydra Deluxe opens.** Until now, the scan at startup covered only the library you opened. Now, once that scan is done, Hydra Deluxe also scans the other game's library. Each scan shows its own progress strip under the toolbar, with its own `Cancel`. The second scan is skipped when it can't run, such as when no Stage Tour install was found or no Clone Hero chart folder is set.

**The Preview says when it can't play a song.** When the Preview can't find a song's length, it now says so and gives the reason, instead of opening with every box stuck at zero.

**The Preview says why a score or sound is missing.** When the score box reads `Score unavailable`, it now shows the reason under it. When Hydra Deluxe finds no audio for a chart, the Preview says so on its own line: `Hydra found no audio for this chart, so the preview is silent.` A `song.ini` the Preview can't read now stops it with the reason. Until now, the Preview took that as no audio delay and could play the song out of step with the notes.
