Hydra Deluxe 3.6.2 reads a drum chart's disco sections the way Clone Hero does. By default it follows Clone Hero 1.1, and the setting `1.0 fills`, now named `1.0 rules`, switches disco sections to Clone Hero 1.0's reading as well as its fills. Some charts now score differently, so every saved Clone Hero result reads `Stale` after the update; analyze your library once.

**Update from the app.** If you run 2.12.0 or later, the bar at the top of the window offers this release the next time Hydra Deluxe starts; click `Update`. If you run 2.11.0 or 2.11.1 with its update check on, a line under the toolbar offers it once its daily check runs. From 2.10.2 or earlier, download the `-setup.exe` file below and run it.

**Analyze your library once after updating.** Every saved Clone Hero result reads `Stale`. Click `Analyze library...`, or click a song to refresh just that one. Stage Tour results are not affected.

**A `drums0dnoflip` marker no longer ends a disco section.** In a disco section, Pro Drums swaps red and yellow: a red note becomes a yellow cymbal and a yellow note becomes a red tom. Some charts place a `[mix 3 drums0dnoflip]` marker inside a section that is already open. Clone Hero 1.1 keeps the section going past that marker, and Hydra Deluxe stopped the swap there, so its paths for those charts were too low. Periphery's Marigold, at the default settings, goes from 664,700 to 693,980.

**Markers are read as Clone Hero reads them.** A disco marker counts only when Clone Hero 1.1 reads it as one, so a marker with an unusual spelling may now count where it didn't, or the reverse. In a `.mid` chart, a marker counts only when it is written as a plain text event, as in both Clone Hero versions.

**`1.0 rules` follows Clone Hero 1.0 for disco sections too.** The setting was called `1.0 fills` and changed only when drum fills spawn. Under its new name it also reads disco sections as Clone Hero 1.0 does, where a `drums0dnoflip` marker ends the section. Tick it only for runs played on Clone Hero 1.0. With it ticked, a `drums0dnoflip` marker inside an open section ends it, as it did in 3.6.1. The `Dynamics` tab and the Preview follow the setting as well.
