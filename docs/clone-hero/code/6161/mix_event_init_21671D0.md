# mix_event_init_21671D0 (build 6161, RVA `0x21671D0`)

Made 2026-12-14 in session 2a1bdb5f with `ch_facts dis` (`build-cpp/Release/ch_facts.exe`) from the build 6161 `GameAssembly.dll` named in `disco_apply_2155A00.md`. It fills a mix-event record, and both readers call it: the .chart E handler at `chart_e_handler_20E3DF0.asm` line 400, and the .mid add helper at `mix_event_add_20E2340.asm` line 30.

Line 3 writes the difficulty (`dl`) at +0x18, line 5 the tick (`r9`) at +0x10, and line 7 the text (`r8`) at +0x20; line 9 is the write barrier for the text. It returns the record. It reads nothing else.

6142 has no such helper: its readers write the same three fields in line (`../6142/chart_e_handler_213CAF0.asm` lines 355 to 358).
