Lines for the next release's notes, gathered as work merges. Fold them into the release text when it ships.

**Batch analysis uses your whole CPU.** A batch now analyzes one song on each thread your CPU has. Until now it used all but one, and 8 at most. With more songs in work at once, a batch also uses more memory while it runs.

**Hydra Deluxe rests when nothing changes.** Until now an open window redrew many times a second, even when you left it alone. Now it redraws only when there is something new to show, so it uses almost no CPU while it sits open.
