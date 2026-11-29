# bass_resume_36B440.asm (build 6142, RVA `0x36B440`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x36B440 0x800` (53 lines). It is `BassAudioManager`'s public void ʽʷʲʾʷʽˁʾˁʹʷ(bool = True) (`dump.cs` line 11962). Our name: play the song audio.

- Lines 24 and 28: two `BassAudioManager` helpers (`0x36B590`, `0x364CD0`), not read.
- Line 37: call the import stub `0x24DB20`, whose entry-point string is `BASS_ChannelPlay`; a false result logs "Failed to play audio" (lines 43 to 46).
