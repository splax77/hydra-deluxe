# screenshot_capture_253940: render the results screen and write the PNG (build 6142)

Listing: `screenshot_capture_253940.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 253940 600` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: the stats object renders the screenshot camera into a 1920 by 1080 picture, encodes it as PNG, and writes it into its screenshot folder as `clonehero-<song name>-<local time>-<count>.png`, with spaces turned into dashes.

The method is class #1037's `ValueTuple<string, Texture2D> ...(int, Camera)` at RVA 0x253940 (`dump.cs` line 54700). Line 11 keeps the int (the screenshot count) in `r13d` and line 12 keeps the stats object in `rbp`. Lines 46 to 61 make a temporary render texture and a texture of 0x780 by 0x438, which is 1920 by 1080. Lines 64 to 125 point the camera at the render texture, update the canvases, render (line 99), read the pixels back (line 112) and release the render texture. Line 154 encodes the picture with `ImageConversion.EncodeToPNG`.

Lines 155 to 179 build the file name: the stats object's DateTime at +0x40 converted to local time and written as "yyyyMMddHHmmss" (lines 161 to 167; the scorestats writer saves the same field as `score_timestamp`, `scorestats_json_252630.asm` lines 162 to 170, and where it is set was not read), then String.Format of "clonehero-{0}-{1}-{2}.png" with the stats object's +0x20 as {0} (line 170), the time as {1} and the count as {2} (line 172). The stats object's +0x20 is the song name: the scorestats writer writes it as `song_name` (`scorestats_json_252630.asm` lines 117 and 118). Line 187 passes the name through `0x20FD890`, which was not read, and lines 190 to 194 replace " " with "-". Lines 197 to 204 join the stats object's +0x60 with the name, and line 213 writes the PNG bytes there with `File.WriteAllBytes`. Lines 214 to 220 return the path and the texture.

The stats object's +0x60 is `GlobalVariables.screenshotPath`, copied in its constructor (`stats_ctor_254830.md`), and that path is the folder "Screenshots" inside the game's data folder (`gv_start_232E90.md`).
