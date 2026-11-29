# bass_pause_3681A0.asm (build 6142, RVA `0x3681A0`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x3681A0 0x800` (64 lines). It is `BassAudioManager`'s public void ʷʻʶˀʾʵʸˀʳˀʽ(bool = True) (`dump.cs` line 11993). Our name: pause the song audio.

- Lines 24 and 25: read the stream's position through `0x365F10` and keep it at the manager's +0x90.
- Lines 32 to 42: call the import stub `0x247BA0` on the stream handle at +0x58. That stub's entry-point string is `BASS_ChannelPause` (read from `.rdata` at the address the stub loads); a false result logs "Failed to pause audio".
- Lines 43 to 51: call the stub `0x245C80` (entry point `BASS_ChannelSetPosition`); a false result logs "Failed to set position".
- Lines 52 to 58: when the argument is true, seek back to the kept position through `0x368D10`.
