# Real crops of the game's HUD

Each folder is one stream layout. Every picture is a crop of a real recorded run's frame, at the size it was recorded, cut with `ffmpeg`. No file names a video.

A file's name says what its picture shows, read by eye: `score_<number>.png` is the whole score box showing that number, `disc_<number>.png` is the whole multiplier disc showing that number, and `other_<n>.png` shows no number (a song title, or the disc with no number drawn, which is how the game shows x1). A name ending in `_overlap`, such as `score_<number>_overlap.png`, means the game's art covers part of a digit in that picture.

Beside each picture, `<same name>.ocr.txt` is exactly what `tools/fcvideo/winocr.ps1` printed for that picture scaled 4x with `ffmpeg`'s lanczos filter. The unscaled crops read as nothing. The text reader read no disc crop of either layout.

A layout the tool once failed on gets its own folder here, cut the same way, so the failure stays a test case.
