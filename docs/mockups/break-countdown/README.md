# Break countdown mockup

`preview-countdown.html` is the page the user was shown on 2026-12-16 in session 7da1a307. It draws a countdown over a video of Hydra's own Preview, playing the break in Lunaris from 2:31.429 to 2:47.500 (`testdata/input`, Summer Blast _25 Setlist, Tier 2).

The video, `break.mp4`, is not kept here because it is 4 MB. It was 616 screenshots of the Preview, one every 1/30 s from 149.0 s to 169.5 s, taken with a `hydra_uitest --script` file, with the library hidden, and cut to the song panel. Without it the page still opens, with no picture behind the ring.

The ring's drawing is the `<g id="cd">` group, and what it shows at a moment is the `countdown` function. The rules it follows are Clone Hero's, on page 07 of the Clone Hero reference, IN-123 to IN-126.
