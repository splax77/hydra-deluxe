Hydra Deluxe 3.7.0 scans your library by itself every time it opens, in the background, and shows Stage Tour's gold stars the way the game does. It also adds a break countdown and Stage Tour section names to the Preview, and analyzes faster. Your saved results in Clone Hero and Stage Tour stay current, so there is nothing to analyze again.

**Update from the app.** If you run 2.12.0 or later, the bar at the top of the window offers this release the next time Hydra Deluxe starts; click `Update`. If you run 2.11.0 or 2.11.1 with its update check on, a line under the toolbar offers it once its daily check runs. From 2.10.2 or earlier, download the `-setup.exe` file below and run it.

**The first scan after updating reads every chart once.** This release keeps more of each song's `song.ini` in the library file, so the first scan reads all your charts again instead of skipping the unchanged ones. It takes longer than a usual scan. After that, scans are fast again.

**The library scans itself every time Hydra Deluxe opens.** Songs you added, removed or edited while Hydra Deluxe was closed are picked up without a click. Switching between Clone Hero and Stage Tour doesn't start a scan. If you change songs while Hydra Deluxe is open, click `Scan library` as before.

**A scan runs in the background, with no window.** You can keep browsing and open songs while it runs. A strip under the toolbar shows its progress with a bar, the time so far and an estimate of the time left, and the list changes once, when the scan ends. `Cancel` in the strip stops it and leaves the library as it was. A scan with no problems ends with `Done: N songs found.` for a moment. A scan with problems leaves a strip with a list headed `N problems during the scan:`. While a scan runs, `Scan library` and `Analyze library...` are greyed out, and hovering them says `A scan is running.` The `An older version of Hydra scanned this library.` message is gone.

**A scan deletes the saved results of songs it no longer finds.** Because a scan now runs at every open, a song that is missing from your folders when Hydra Deluxe opens loses its row and its result. If you put it back, it reads `Not analyzed` after the next scan. A song whose file can't be found still shows `Song file not found.` when you open it, until that next scan.

**A scan that changes your songs marks open reports out of date.** When a scan finds a song added, removed, renamed or with a changed chart file, the path report and the dmleaderboards comparison show the strip `Your library changed since this report was built.` A scan that finds the same songs shows no strip.

**Stage Tour shows five stars that turn gold.** In Stage Tour, the Preview's score box shows five stars instead of seven. Once you have all five, its last line counts down to gold, like `gold stars in 4,880`, and when you reach that score all five stars turn gold together. A path that earns gold stars reads `Optimal path · gold stars` in the headline. The Stars tab lists stars 1 to 5 and then a `Gold` row. The search filter `stars:gold` finds the songs whose best path earns gold stars. Clone Hero keeps its seven stars.

**Earned stars are white in both games.** Until now, the Preview filled earned stars in gold. Now they are white, so gold means Stage Tour's gold stars only.

**The Preview counts down long breaks.** During a gap of more than 10 seconds between notes, a countdown on the highway shows the seconds left until the next note, and its ring empties as the gap runs out, as in Clone Hero. The countdown fades out over the last second of that and is gone 2 seconds before the note.

**The Preview shows Stage Tour's sections.** The time box in the Preview now names the section you're in for Stage Tour songs too, like `Section Verse 1A`.

**The Preview's `Showing` list shows every path.** The list now opens tall enough to show all of a song's paths, the best all-0 path included, in Clone Hero and in Stage Tour.

**Analysis is faster.** Hydra Deluxe reads charts and searches for paths faster than before. Analyzing the whole library no longer reads each song's `song.ini` a second time. Scores and paths are the same as in 3.6.4.

**Batch analysis uses your whole CPU.** A batch now analyzes one song on each thread your CPU has. Until now it used all but one, and 8 at most. With more songs in work at once, a batch also uses more memory while it runs.

**Hydra Deluxe rests when nothing changes.** Until now an open window redrew many times a second, even when you left it alone. Now it redraws only when there is something new to show, so it uses almost no CPU while it sits open.

**`Stop` keeps every finished song.** When you stop a batch, Hydra Deluxe now saves every song it has finished analyzing. Until now it could throw away the last few, the ones still waiting to be saved.
