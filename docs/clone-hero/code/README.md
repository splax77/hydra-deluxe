# Annotated game code: the index

This page lists every annotated listing of Clone Hero's code that the reference pages cite, so a row's evidence can be found by its address.
A listing is the game's machine code for one function, turned back into readable instructions, one instruction per line.

New listings made for the reference live under `code/6142/` (build 1.1.0.6142) and `code/4045/` (build 1.0.0.4045), and `facts-6142.tsv` and `facts-4045.tsv` beside them are the single home of the game facts the pages cite.

## Listings that stay where they are

The 210 listings below were committed before the reference existed, by the Note Shuffle work under `docs/audit/note-shuffle/` and the drum-lane work under `docs/audit/drum-lanes/`. They stay in those folders, so the links in their own FINDINGS and plans keep working, and this table is the one place that says which file holds which address.

Every one is from build 1.1.0.6142 (`GameAssembly.dll`). They were made with a capstone wrapper (capstone is a disassembler library) whose first copy was not kept. The same wrapper is now committed as `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), and it reproduces them: run on 0x20F0B30, it printed the 69 lines of `lanedraw_20f0b30.asm` exactly (checked 2026-10-30). The date is the day git first added the file. A new listing is made with the C++ disassembler, `ch_facts dis <rva hex> [maxbytes hex]` (`tools/ch_facts/disasm.cpp`, the `ch_facts_dis` library), and `tools/ch_facts/tests/test_disasm.cpp` checks that it prints a kept listing, `add_points_20F5F70.asm`, line for line.

The first column is the function start, read from the listing's own first line. A file that holds several functions lists each start, in the order the file holds them. The role is the name the file was given when it was made. Where the file name carries no role, a row says "see the folder notes": that is the README or FINDINGS in the file's folder, or in `docs/audit/drum-lanes/` for a file under its `play/` folder. Those notes name only some of the functions, so a function they miss has no role on record here. The `scout-strings` folder has no notes, and its rows say so. Several functions were listed twice, once by a reading and once by a second pass that tried to refute it (the `-refute` folders), so one address can have two or three rows. The table was generated from the files, not typed, and its 210 rows match the 210 `.asm` files in the two folders.

| Start | Role | File | Build | Date |
|---|---|---|---|---|
| 0x100EAE0 | generic ctor | [docs/audit/note-shuffle/step0/open34-refute/generic_ctor_100eae0.asm](../../audit/note-shuffle/step0/open34-refute/generic_ctor_100eae0.asm) | 6142 | 2026-10-09 |
| 0x100EAE0 | engine generic ctor | [docs/audit/note-shuffle/step0/open34/engine_generic_ctor_100eae0.asm](../../audit/note-shuffle/step0/open34/engine_generic_ctor_100eae0.asm) | 6142 | 2026-10-09 |
| 0x208870 | baseplayer | [docs/audit/note-shuffle/step0/open34-refute/baseplayer_208870.asm](../../audit/note-shuffle/step0/open34-refute/baseplayer_208870.asm) | 6142 | 2026-10-09 |
| 0x208870 | baseplayer | [docs/audit/note-shuffle/step0/open34/baseplayer_208870.asm](../../audit/note-shuffle/step0/open34/baseplayer_208870.asm) | 6142 | 2026-10-09 |
| 0x20CEB90 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CEB90.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CEB90.asm) | 6142 | 2026-10-09 |
| 0x20CEC60 | midi sink | [docs/audit/note-shuffle/step0/open1-refute/midi_sink_20CEC60.asm](../../audit/note-shuffle/step0/open1-refute/midi_sink_20CEC60.asm) | 6142 | 2026-10-09 |
| 0x20CEC60 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CEC60.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CEC60.asm) | 6142 | 2026-10-09 |
| 0x20CEC60 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20CEC60.asm](../../audit/note-shuffle/step0/open2-refute/f20CEC60.asm) | 6142 | 2026-10-09 |
| 0x20CEC60 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f20cec60.asm](../../audit/note-shuffle/step0/open2/f20cec60.asm) | 6142 | 2026-10-09 |
| 0x20CEDC0 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CEDC0.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CEDC0.asm) | 6142 | 2026-10-09 |
| 0x20CEEC0 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CEEC0.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CEEC0.asm) | 6142 | 2026-10-09 |
| 0x20CF0B0 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CF0B0.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CF0B0.asm) | 6142 | 2026-10-09 |
| 0x20CF1B0 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CF1B0.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CF1B0.asm) | 6142 | 2026-10-09 |
| 0x20CFB80 | sink | [docs/audit/note-shuffle/step0/open1/sink_20CFB80.asm](../../audit/note-shuffle/step0/open1/sink_20CFB80.asm) | 6142 | 2026-10-09 |
| 0x20CFBC0 | midi sink | [docs/audit/note-shuffle/step0/open1/midi_sink_20CFBC0.asm](../../audit/note-shuffle/step0/open1/midi_sink_20CFBC0.asm) | 6142 | 2026-10-09 |
| 0x20CFD40 | sink | [docs/audit/note-shuffle/step0/open1/sink_20CFD40.asm](../../audit/note-shuffle/step0/open1/sink_20CFD40.asm) | 6142 | 2026-10-09 |
| 0x20D12C0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20d12c0.asm](../../audit/drum-lanes/f20d12c0.asm) | 6142 | 2026-10-10 |
| 0x20D2EA0 | build | [docs/audit/note-shuffle/scout-flag/build_20d2ea0.asm](../../audit/note-shuffle/scout-flag/build_20d2ea0.asm) | 6142 | 2026-10-09 |
| 0x20D2EA0 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20D2EA0.asm](../../audit/note-shuffle/scout-strings/f20D2EA0.asm) | 6142 | 2026-10-09 |
| 0x20D2EA0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20D2EA0.asm](../../audit/note-shuffle/step0/open2-refute/f20D2EA0.asm) | 6142 | 2026-10-09 |
| 0x20D2EA0 | build | [docs/audit/note-shuffle/step0/open2/f20d2ea0_build.asm](../../audit/note-shuffle/step0/open2/f20d2ea0_build.asm) | 6142 | 2026-10-09 |
| 0x20D2EA0 | builder | [docs/audit/note-shuffle/step0/open34-refute/builder_20d2ea0.asm](../../audit/note-shuffle/step0/open34-refute/builder_20d2ea0.asm) | 6142 | 2026-10-09 |
| 0x20D2EA0 | builder | [docs/audit/note-shuffle/step0/open34/builder_20d2ea0.asm](../../audit/note-shuffle/step0/open34/builder_20d2ea0.asm) | 6142 | 2026-10-09 |
| 0x20D36A0 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20D36A0.asm](../../audit/note-shuffle/scout-strings/f20D36A0.asm) | 6142 | 2026-10-09 |
| 0x20D36A0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20D36A0.asm](../../audit/note-shuffle/step0/open2-refute/f20D36A0.asm) | 6142 | 2026-10-09 |
| 0x20D36A0 | lanemap | [docs/audit/note-shuffle/step0/open2/f20d36a0_lanemap.asm](../../audit/note-shuffle/step0/open2/f20d36a0_lanemap.asm) | 6142 | 2026-10-09 |
| 0x20D36A0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f20d36a0.asm](../../audit/note-shuffle/step0/open2/f20d36a0.asm) | 6142 | 2026-10-09 |
| 0x20D4BE0 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20D4BE0.asm](../../audit/note-shuffle/scout-strings/f20D4BE0.asm) | 6142 | 2026-10-09 |
| 0x20D4BE0 | build gamenote | [docs/audit/note-shuffle/step0/open1-refute/build_gamenote_20D4BE0.asm](../../audit/note-shuffle/step0/open1-refute/build_gamenote_20D4BE0.asm) | 6142 | 2026-10-09 |
| 0x20D4BE0 | build gamenote | [docs/audit/note-shuffle/step0/open1/build_gamenote_20D4BE0.asm](../../audit/note-shuffle/step0/open1/build_gamenote_20D4BE0.asm) | 6142 | 2026-10-09 |
| 0x20D4BE0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20D4BE0.asm](../../audit/note-shuffle/step0/open2-refute/f20D4BE0.asm) | 6142 | 2026-10-09 |
| 0x20D4BE0 | notelist | [docs/audit/note-shuffle/step0/open2/f20d4be0_notelist.asm](../../audit/note-shuffle/step0/open2/f20d4be0_notelist.asm) | 6142 | 2026-10-09 |
| 0x20D51D0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20d51d0.asm](../../audit/drum-lanes/f20d51d0.asm) | 6142 | 2026-10-10 |
| 0x20D5310 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20d5310.asm](../../audit/drum-lanes/f20d5310.asm) | 6142 | 2026-10-10 |
| 0x20DCAD0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20dcad0.asm](../../audit/drum-lanes/f20dcad0.asm) | 6142 | 2026-10-10 |
| 0x20DDC80 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20ddc80.asm](../../audit/drum-lanes/play/f20ddc80.asm) | 6142 | 2026-10-10 |
| 0x20DDEC0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20ddec0.asm](../../audit/drum-lanes/play/f20ddec0.asm) | 6142 | 2026-10-10 |
| 0x20DE070 | poll input | [docs/audit/drum-lanes/play/f20de070_poll_input.asm](../../audit/drum-lanes/play/f20de070_poll_input.asm) | 6142 | 2026-10-10 |
| 0x20DE420 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20de420.asm](../../audit/drum-lanes/f20de420.asm) | 6142 | 2026-10-10 |
| 0x20DE5B0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20de5b0.asm](../../audit/drum-lanes/play/f20de5b0.asm) | 6142 | 2026-10-10 |
| 0x20DE770 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20de770.asm](../../audit/drum-lanes/f20de770.asm) | 6142 | 2026-10-10 |
| 0x20DE9A0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20de9a0.asm](../../audit/drum-lanes/play/f20de9a0.asm) | 6142 | 2026-10-10 |
| 0x20DEAA0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20deaa0.asm](../../audit/drum-lanes/play/f20deaa0.asm) | 6142 | 2026-10-10 |
| 0x20DEEC0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/play/f20deec0.asm](../../audit/drum-lanes/play/f20deec0.asm) | 6142 | 2026-10-10 |
| 0x20DEEC0 | drum score | [docs/audit/note-shuffle/scout-flag/drum_score_20deec0.asm](../../audit/note-shuffle/scout-flag/drum_score_20deec0.asm) | 6142 | 2026-10-09 |
| 0x20DF680 | drums engine ctor | [docs/audit/note-shuffle/step0/open34-refute/drums_engine_ctor_20df680.asm](../../audit/note-shuffle/step0/open34-refute/drums_engine_ctor_20df680.asm) | 6142 | 2026-10-09 |
| 0x20E1DA0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f20e1da0.asm](../../audit/drum-lanes/f20e1da0.asm) | 6142 | 2026-10-10 |
| 0x20E34F0 | stream class | [docs/audit/note-shuffle/step0/open1-refute/stream_class_20E34F0.asm](../../audit/note-shuffle/step0/open1-refute/stream_class_20E34F0.asm) | 6142 | 2026-10-09 |
| 0x20E34F0, 0x20E3510, 0x20E36F0, 0x20E39A0, 0x20E3C20, 0x20E4040, 0x20E4200, 0x20E45C0, 0x20E49D0, 0x20E4BF0, 0x20E4E90, 0x20E5130, 0x20E53D0, 0x20E5940, 0x20E5BA0, 0x20E5D60, 0x20E5E70, 0x20E6160, 0x20E6680, 0x20E69A0, 0x20E6DD0, 0x20E6EA0 | stream class all | [docs/audit/note-shuffle/step0/open1-refute/stream_class_all.asm](../../audit/note-shuffle/step0/open1-refute/stream_class_all.asm) | 6142 | 2026-10-09 |
| 0x20E45C0 | stream note | [docs/audit/note-shuffle/step0/open1-refute/stream_note_20E45C0.asm](../../audit/note-shuffle/step0/open1-refute/stream_note_20E45C0.asm) | 6142 | 2026-10-09 |
| 0x20E45C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f20e45c0.asm](../../audit/note-shuffle/step0/open2/f20e45c0.asm) | 6142 | 2026-10-09 |
| 0x20E4E90 | stream res | [docs/audit/note-shuffle/step0/open1-refute/stream_res_20E4E90.asm](../../audit/note-shuffle/step0/open1-refute/stream_res_20E4E90.asm) | 6142 | 2026-10-09 |
| 0x20E4E90 | loader | [docs/audit/note-shuffle/step0/open1/loader_20E4E90.asm](../../audit/note-shuffle/step0/open1/loader_20E4E90.asm) | 6142 | 2026-10-09 |
| 0x20E5130 | loader | [docs/audit/note-shuffle/step0/open1/loader_20E5130.asm](../../audit/note-shuffle/step0/open1/loader_20E5130.asm) | 6142 | 2026-10-09 |
| 0x20E53D0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f20e53d0.asm](../../audit/note-shuffle/step0/open2/f20e53d0.asm) | 6142 | 2026-10-09 |
| 0x20E6160 | loader | [docs/audit/note-shuffle/step0/open1/loader_20E6160.asm](../../audit/note-shuffle/step0/open1/loader_20E6160.asm) | 6142 | 2026-10-09 |
| 0x20E69A0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f20e69a0.asm](../../audit/note-shuffle/step0/open2/f20e69a0.asm) | 6142 | 2026-10-09 |
| 0x20E8D30 | struct ctor | [docs/audit/note-shuffle/step0/open34-refute/struct_ctor_20e8d30.asm](../../audit/note-shuffle/step0/open34-refute/struct_ctor_20e8d30.asm) | 6142 | 2026-10-09 |
| 0x20E8D30 | result struct ctor | [docs/audit/note-shuffle/step0/open34/result_struct_ctor_20e8d30.asm](../../audit/note-shuffle/step0/open34/result_struct_ctor_20e8d30.asm) | 6142 | 2026-10-09 |
| 0x20EF450, 0x20EFF60, 0x20F0320, 0x20F1420, 0x20F16E0, 0x20EFEE0 | drum pretransforms | [docs/audit/note-shuffle/scout-flag/drum_pretransforms.asm](../../audit/note-shuffle/scout-flag/drum_pretransforms.asm) | 6142 | 2026-10-09 |
| 0x20EF450, 0x20EFF60, 0x20F16E0, 0x20EFEE0, 0x20F1420 | drum pre | [docs/audit/note-shuffle/scout-strings/drum_pre.asm](../../audit/note-shuffle/scout-strings/drum_pre.asm) | 6142 | 2026-10-09 |
| 0x20EF450 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20EF450.asm](../../audit/note-shuffle/step0/open2-refute/f20EF450.asm) | 6142 | 2026-10-09 |
| 0x20EF450, 0x20EFF60, 0x20F0320, 0x20F1420, 0x20F16E0, 0x20EFEE0 | drum pretransforms | [docs/audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm](../../audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm) | 6142 | 2026-10-09 |
| 0x20EFEE0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20EFEE0.asm](../../audit/note-shuffle/step0/open2-refute/f20EFEE0.asm) | 6142 | 2026-10-09 |
| 0x20EFF60 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20EFF60.asm](../../audit/note-shuffle/step0/open2-refute/f20EFF60.asm) | 6142 | 2026-10-09 |
| 0x20F0320 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20F0320.asm](../../audit/note-shuffle/scout-strings/f20F0320.asm) | 6142 | 2026-10-09 |
| 0x20F0B30 | lambda | [docs/audit/note-shuffle/scout-flag/lambda_20f0b30.asm](../../audit/note-shuffle/scout-flag/lambda_20f0b30.asm) | 6142 | 2026-10-09 |
| 0x20F0B30 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20F0B30.asm](../../audit/note-shuffle/scout-strings/f20F0B30.asm) | 6142 | 2026-10-09 |
| 0x20F0B30 | lanedraw | [docs/audit/note-shuffle/step0/open34-refute/lanedraw_20f0b30.asm](../../audit/note-shuffle/step0/open34-refute/lanedraw_20f0b30.asm) | 6142 | 2026-10-09 |
| 0x20F0B30 | lanedraw | [docs/audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm](../../audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | shuffle | [docs/audit/note-shuffle/scout-flag/shuffle_20f0c30.asm](../../audit/note-shuffle/scout-flag/shuffle_20f0c30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f20F0C30.asm](../../audit/note-shuffle/scout-strings/f20F0C30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | shuffle | [docs/audit/note-shuffle/step0/open1-refute/shuffle_20F0C30.asm](../../audit/note-shuffle/step0/open1-refute/shuffle_20F0C30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20F0C30.asm](../../audit/note-shuffle/step0/open2-refute/f20F0C30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | shuffle | [docs/audit/note-shuffle/step0/open2/f20f0c30_shuffle.asm](../../audit/note-shuffle/step0/open2/f20f0c30_shuffle.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | shuffle | [docs/audit/note-shuffle/step0/open34-refute/shuffle_20f0c30.asm](../../audit/note-shuffle/step0/open34-refute/shuffle_20f0c30.asm) | 6142 | 2026-10-09 |
| 0x20F0C30 | shuffle | [docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm](../../audit/note-shuffle/step0/open34/shuffle_20f0c30.asm) | 6142 | 2026-10-09 |
| 0x20F1420 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20F1420.asm](../../audit/note-shuffle/step0/open2-refute/f20F1420.asm) | 6142 | 2026-10-09 |
| 0x20F16E0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f20F16E0.asm](../../audit/note-shuffle/step0/open2-refute/f20F16E0.asm) | 6142 | 2026-10-09 |
| 0x20F2720 | gm writer | [docs/audit/note-shuffle/step0/open1-refute/gm_writer_20F2720.asm](../../audit/note-shuffle/step0/open1-refute/gm_writer_20F2720.asm) | 6142 | 2026-10-09 |
| 0x20F3610 | base miss | [docs/audit/drum-lanes/play/f20f3610_base_miss.asm](../../audit/drum-lanes/play/f20f3610_base_miss.asm) | 6142 | 2026-10-10 |
| 0x20F43A0 | add event | [docs/audit/drum-lanes/play/f20f43a0_add_event.asm](../../audit/drum-lanes/play/f20f43a0_add_event.asm) | 6142 | 2026-10-10 |
| 0x20F4680 | starbase | [docs/audit/note-shuffle/step0/open34-refute/starbase_20f4680.asm](../../audit/note-shuffle/step0/open34-refute/starbase_20f4680.asm) | 6142 | 2026-10-09 |
| 0x20F4680 | starbase | [docs/audit/note-shuffle/step0/open34/starbase_20f4680.asm](../../audit/note-shuffle/step0/open34/starbase_20f4680.asm) | 6142 | 2026-10-09 |
| 0x20F4950 | step loop | [docs/audit/drum-lanes/play/f20f4950_step_loop.asm](../../audit/drum-lanes/play/f20f4950_step_loop.asm) | 6142 | 2026-10-10 |
| 0x20F4B60 | combo break | [docs/audit/drum-lanes/play/f20f4b60_combo_break.asm](../../audit/drum-lanes/play/f20f4b60_combo_break.asm) | 6142 | 2026-10-10 |
| 0x20F5490 | deactivate sp | [docs/audit/drum-lanes/play/f20f5490_deactivate_sp.asm](../../audit/drum-lanes/play/f20f5490_deactivate_sp.asm) | 6142 | 2026-10-10 |
| 0x20F5540 | slot9 base and activate sp | [docs/audit/drum-lanes/play/f20f5540_slot9_base_and_activate_sp.asm](../../audit/drum-lanes/play/f20f5540_slot9_base_and_activate_sp.asm) | 6142 | 2026-10-10 |
| 0x20F5810 | base update | [docs/audit/drum-lanes/play/f20f5810_base_update.asm](../../audit/drum-lanes/play/f20f5810_base_update.asm) | 6142 | 2026-10-10 |
| 0x20F63F0 | base hit | [docs/audit/drum-lanes/play/f20f63f0_base_hit.asm](../../audit/drum-lanes/play/f20f63f0_base_hit.asm) | 6142 | 2026-10-10 |
| 0x20F6A50 | advance schedule | [docs/audit/drum-lanes/play/f20f6a50_advance_schedule.asm](../../audit/drum-lanes/play/f20f6a50_advance_schedule.asm) | 6142 | 2026-10-10 |
| 0x20F6FF0 | next event | [docs/audit/drum-lanes/play/f20f6ff0_next_event.asm](../../audit/drum-lanes/play/f20f6ff0_next_event.asm) | 6142 | 2026-10-10 |
| 0x20F79E0 | engine ctor | [docs/audit/note-shuffle/step0/open34-refute/engine_ctor_20f79e0.asm](../../audit/note-shuffle/step0/open34-refute/engine_ctor_20f79e0.asm) | 6142 | 2026-10-09 |
| 0x20F79E0 | engine ctor | [docs/audit/note-shuffle/step0/open34/engine_ctor_20f79e0.asm](../../audit/note-shuffle/step0/open34/engine_ctor_20f79e0.asm) | 6142 | 2026-10-09 |
| 0x210D7B0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f210D7B0.asm](../../audit/note-shuffle/step0/open2-refute/f210D7B0.asm) | 6142 | 2026-10-09 |
| 0x210D7B0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f210d7b0.asm](../../audit/note-shuffle/step0/open2/f210d7b0.asm) | 6142 | 2026-10-09 |
| 0x210D9C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f210d9c0.asm](../../audit/note-shuffle/step0/open2/f210d9c0.asm) | 6142 | 2026-10-09 |
| 0x2116390 | lane ctor | [docs/audit/drum-lanes/lane_ctor_2116390.asm](../../audit/drum-lanes/lane_ctor_2116390.asm) | 6142 | 2026-10-10 |
| 0x211AF60 | mthd parse | [docs/audit/note-shuffle/step0/open1-refute/mthd_parse_211AF60.asm](../../audit/note-shuffle/step0/open1-refute/mthd_parse_211AF60.asm) | 6142 | 2026-10-09 |
| 0x212B9C0 | tick to sec | [docs/audit/note-shuffle/step0/open1-refute/tick_to_sec_212B9C0.asm](../../audit/note-shuffle/step0/open1-refute/tick_to_sec_212B9C0.asm) | 6142 | 2026-10-09 |
| 0x212C0B0 | song set res | [docs/audit/note-shuffle/step0/open1-refute/song_set_res_212C0B0.asm](../../audit/note-shuffle/step0/open1-refute/song_set_res_212C0B0.asm) | 6142 | 2026-10-09 |
| 0x212C0B0 | song set resolution | [docs/audit/note-shuffle/step0/open1/song_set_resolution_212C0B0.asm](../../audit/note-shuffle/step0/open1/song_set_resolution_212C0B0.asm) | 6142 | 2026-10-09 |
| 0x212E3D0 | song cctor | [docs/audit/note-shuffle/step0/open1/song_cctor_212E3D0.asm](../../audit/note-shuffle/step0/open1/song_cctor_212E3D0.asm) | 6142 | 2026-10-09 |
| 0x212E990 | song ctor | [docs/audit/note-shuffle/step0/open1/song_ctor_212E990.asm](../../audit/note-shuffle/step0/open1/song_ctor_212E990.asm) | 6142 | 2026-10-09 |
| 0x213AFC0 | chart line parse | [docs/audit/note-shuffle/step0/open1-refute/chart_line_parse_213AFC0.asm](../../audit/note-shuffle/step0/open1-refute/chart_line_parse_213AFC0.asm) | 6142 | 2026-10-09 |
| 0x213AFC0 | chart line parse | [docs/audit/note-shuffle/step0/open1/chart_line_parse_213AFC0.asm](../../audit/note-shuffle/step0/open1/chart_line_parse_213AFC0.asm) | 6142 | 2026-10-09 |
| 0x213D2D0 | trackbuilder dispatch | [docs/audit/note-shuffle/step0/open1-refute/trackbuilder_dispatch_213D2D0.asm](../../audit/note-shuffle/step0/open1-refute/trackbuilder_dispatch_213D2D0.asm) | 6142 | 2026-10-09 |
| 0x213D2D0 | trackbuilder dispatch | [docs/audit/note-shuffle/step0/open1/trackbuilder_dispatch_213D2D0.asm](../../audit/note-shuffle/step0/open1/trackbuilder_dispatch_213D2D0.asm) | 6142 | 2026-10-09 |
| 0x213D2D0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f213d2d0.asm](../../audit/note-shuffle/step0/open2/f213d2d0.asm) | 6142 | 2026-10-09 |
| 0x213D620 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f213D620.asm](../../audit/note-shuffle/scout-strings/f213D620.asm) | 6142 | 2026-10-09 |
| 0x213D620 | trackbuilder addnote | [docs/audit/note-shuffle/step0/open1-refute/trackbuilder_addnote_213D620.asm](../../audit/note-shuffle/step0/open1-refute/trackbuilder_addnote_213D620.asm) | 6142 | 2026-10-09 |
| 0x213D620 | trackbuilder addnote | [docs/audit/note-shuffle/step0/open1/trackbuilder_addnote_213D620.asm](../../audit/note-shuffle/step0/open1/trackbuilder_addnote_213D620.asm) | 6142 | 2026-10-09 |
| 0x213D620 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f213D620.asm](../../audit/note-shuffle/step0/open2-refute/f213D620.asm) | 6142 | 2026-10-09 |
| 0x213D620 | chart N line | [docs/audit/note-shuffle/step0/open2/f213d620_chart_N_line.asm](../../audit/note-shuffle/step0/open2/f213d620_chart_N_line.asm) | 6142 | 2026-10-09 |
| 0x213DD40 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f213dd40.asm](../../audit/note-shuffle/step0/open2/f213dd40.asm) | 6142 | 2026-10-09 |
| 0x213E0C0 | spec | [docs/audit/drum-lanes/spec_213e0c0.asm](../../audit/drum-lanes/spec_213e0c0.asm) | 6142 | 2026-10-10 |
| 0x214B640 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214B640.asm](../../audit/note-shuffle/step0/open2-refute/f214B640.asm) | 6142 | 2026-10-09 |
| 0x214B800 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214B800.asm](../../audit/note-shuffle/step0/open2-refute/f214B800.asm) | 6142 | 2026-10-09 |
| 0x214B850 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214B850.asm](../../audit/note-shuffle/step0/open2-refute/f214B850.asm) | 6142 | 2026-10-09 |
| 0x214BCD0, 0x20FE7E0, 0x20FC610, 0x20FC5F0, 0x20EA810 | helpers | [docs/audit/note-shuffle/scout-flag/helpers.asm](../../audit/note-shuffle/scout-flag/helpers.asm) | 6142 | 2026-10-09 |
| 0x214BCD0, 0x214B840, 0x20FE7E0, 0x20FC610, 0x20FC5F0 | helpers | [docs/audit/note-shuffle/scout-strings/helpers.asm](../../audit/note-shuffle/scout-strings/helpers.asm) | 6142 | 2026-10-09 |
| 0x214BCD0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214BCD0.asm](../../audit/note-shuffle/step0/open2-refute/f214BCD0.asm) | 6142 | 2026-10-09 |
| 0x214BCD0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f214bcd0.asm](../../audit/note-shuffle/step0/open2/f214bcd0.asm) | 6142 | 2026-10-09 |
| 0x214BE30 | cymbal check | [docs/audit/note-shuffle/step0/open34-refute/cymbal_check_214be30.asm](../../audit/note-shuffle/step0/open34-refute/cymbal_check_214be30.asm) | 6142 | 2026-10-09 |
| 0x214BE70 | gamenote clone | [docs/audit/note-shuffle/step0/open1-refute/gamenote_clone_214BE70.asm](../../audit/note-shuffle/step0/open1-refute/gamenote_clone_214BE70.asm) | 6142 | 2026-10-09 |
| 0x214BE70 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214BE70.asm](../../audit/note-shuffle/step0/open2-refute/f214BE70.asm) | 6142 | 2026-10-09 |
| 0x214BE70 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f214be70.asm](../../audit/note-shuffle/step0/open2/f214be70.asm) | 6142 | 2026-10-09 |
| 0x214BF10 | gamenote ctor | [docs/audit/note-shuffle/step0/open1-refute/gamenote_ctor_214BF10.asm](../../audit/note-shuffle/step0/open1-refute/gamenote_ctor_214BF10.asm) | 6142 | 2026-10-09 |
| 0x20DC130 | share of the current beat passed | [code/6142/beat_share_20DC130.asm](6142/beat_share_20DC130.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x20DA860 | last line before an index, up to a kind | [code/6142/line_at_or_before_20DA860.asm](6142/line_at_or_before_20DA860.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x20DB6F0 | first line from an index, up to a kind | [code/6142/line_from_20DB6F0.asm](6142/line_from_20DB6F0.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x214BF10 | gamenote ctor | [docs/audit/note-shuffle/step0/open1/gamenote_ctor_214BF10.asm](../../audit/note-shuffle/step0/open1/gamenote_ctor_214BF10.asm) | 6142 | 2026-10-09 |
| 0x214BF10 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f214bf10.asm](../../audit/note-shuffle/step0/open2/f214bf10.asm) | 6142 | 2026-10-09 |
| 0x214C9E0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214C9E0.asm](../../audit/note-shuffle/step0/open2-refute/f214C9E0.asm) | 6142 | 2026-10-09 |
| 0x214C9E0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f214c9e0.asm](../../audit/note-shuffle/step0/open2/f214c9e0.asm) | 6142 | 2026-10-09 |
| 0x214CEE0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f214cee0.asm](../../audit/note-shuffle/step0/open2/f214cee0.asm) | 6142 | 2026-10-09 |
| 0x214D240 | songnote init | [docs/audit/note-shuffle/step0/open1-refute/songnote_init_214D240.asm](../../audit/note-shuffle/step0/open1-refute/songnote_init_214D240.asm) | 6142 | 2026-10-09 |
| 0x214D240 | songnote init | [docs/audit/note-shuffle/step0/open1/songnote_init_214D240.asm](../../audit/note-shuffle/step0/open1/songnote_init_214D240.asm) | 6142 | 2026-10-09 |
| 0x214D2C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f214D2C0.asm](../../audit/note-shuffle/step0/open2-refute/f214D2C0.asm) | 6142 | 2026-10-09 |
| 0x214D2C0, 0x214DCA0, 0x214D580, 0x214DC90, 0x214C8B0, 0x214C5D0, 0x214CDC0, 0x214C880, 0x214CDB0, 0x20E7880, 0x20E7900, 0x20E78F0 | getters | [docs/audit/note-shuffle/step0/open2/getters.asm](../../audit/note-shuffle/step0/open2/getters.asm) | 6142 | 2026-10-09 |
| 0x214F6D0 | mtrk read | [docs/audit/note-shuffle/step0/open1-refute/mtrk_read_214F6D0.asm](../../audit/note-shuffle/step0/open1-refute/mtrk_read_214F6D0.asm) | 6142 | 2026-10-09 |
| 0x214F6D0 | mtrk read | [docs/audit/note-shuffle/step0/open1/mtrk_read_214F6D0.asm](../../audit/note-shuffle/step0/open1/mtrk_read_214F6D0.asm) | 6142 | 2026-10-09 |
| 0x2150010 | mtrk read event | [docs/audit/note-shuffle/step0/open1/mtrk_read_event_2150010.asm](../../audit/note-shuffle/step0/open1/mtrk_read_event_2150010.asm) | 6142 | 2026-10-09 |
| 0x2150C00 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2150c00.asm](../../audit/note-shuffle/step0/open2/f2150c00.asm) | 6142 | 2026-10-09 |
| 0x2150E60 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2150e60.asm](../../audit/note-shuffle/step0/open2/f2150e60.asm) | 6142 | 2026-10-09 |
| 0x2151650 | chart section dispatch | [docs/audit/note-shuffle/step0/open1/chart_section_dispatch_2151650.asm](../../audit/note-shuffle/step0/open1/chart_section_dispatch_2151650.asm) | 6142 | 2026-10-09 |
| 0x2151650 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2151650.asm](../../audit/note-shuffle/step0/open2/f2151650.asm) | 6142 | 2026-10-09 |
| 0x2151830 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2151830.asm](../../audit/note-shuffle/step0/open2/f2151830.asm) | 6142 | 2026-10-09 |
| 0x2152970 | midi helper | [docs/audit/note-shuffle/step0/open1/midi_helper_2152970.asm](../../audit/note-shuffle/step0/open1/midi_helper_2152970.asm) | 6142 | 2026-10-09 |
| 0x2152B20 | midi helper | [docs/audit/note-shuffle/step0/open1/midi_helper_2152B20.asm](../../audit/note-shuffle/step0/open1/midi_helper_2152B20.asm) | 6142 | 2026-10-09 |
| 0x21544E0 | midi events track | [docs/audit/note-shuffle/step0/open1/midi_events_track_21544E0.asm](../../audit/note-shuffle/step0/open1/midi_events_track_21544E0.asm) | 6142 | 2026-10-09 |
| 0x2155050 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f2155050.asm](../../audit/note-shuffle/step0/open2-refute/f2155050.asm) | 6142 | 2026-10-09 |
| 0x2155050 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2155050.asm](../../audit/note-shuffle/step0/open2/f2155050.asm) | 6142 | 2026-10-09 |
| 0x2155200 | mid reader lane case | [docs/audit/drum-lanes/play/f2155200_mid_reader_lane_case.asm](../../audit/drum-lanes/play/f2155200_mid_reader_lane_case.asm) | 6142 | 2026-10-10 |
| 0x2155C00 | midi reader | [docs/audit/note-shuffle/step0/open1-refute/midi_reader_2155C00.asm](../../audit/note-shuffle/step0/open1-refute/midi_reader_2155C00.asm) | 6142 | 2026-10-09 |
| 0x2155C00 | midi reader | [docs/audit/note-shuffle/step0/open1/midi_reader_2155C00.asm](../../audit/note-shuffle/step0/open1/midi_reader_2155C00.asm) | 6142 | 2026-10-09 |
| 0x2156990 | midi track handler | [docs/audit/note-shuffle/step0/open1-refute/midi_track_handler_2156990.asm](../../audit/note-shuffle/step0/open1-refute/midi_track_handler_2156990.asm) | 6142 | 2026-10-09 |
| 0x2156990 | midi track handler | [docs/audit/note-shuffle/step0/open1/midi_track_handler_2156990.asm](../../audit/note-shuffle/step0/open1/midi_track_handler_2156990.asm) | 6142 | 2026-10-09 |
| 0x2156990 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2156990.asm](../../audit/note-shuffle/step0/open2/f2156990.asm) | 6142 | 2026-10-09 |
| 0x215B8C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215B8C0.asm](../../audit/note-shuffle/step0/open2-refute/f215B8C0.asm) | 6142 | 2026-10-09 |
| 0x215B8C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215b8c0.asm](../../audit/note-shuffle/step0/open2/f215b8c0.asm) | 6142 | 2026-10-09 |
| 0x215BBF0 | chart addnote | [docs/audit/note-shuffle/step0/open1-refute/chart_addnote_215BBF0.asm](../../audit/note-shuffle/step0/open1-refute/chart_addnote_215BBF0.asm) | 6142 | 2026-10-09 |
| 0x215BBF0 | chart addnote | [docs/audit/note-shuffle/step0/open1/chart_addnote_215BBF0.asm](../../audit/note-shuffle/step0/open1/chart_addnote_215BBF0.asm) | 6142 | 2026-10-09 |
| 0x215BBF0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215BBF0.asm](../../audit/note-shuffle/step0/open2-refute/f215BBF0.asm) | 6142 | 2026-10-09 |
| 0x215BBF0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215bbf0.asm](../../audit/note-shuffle/step0/open2/f215bbf0.asm) | 6142 | 2026-10-09 |
| 0x215BE50 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215BE50.asm](../../audit/note-shuffle/step0/open2-refute/f215BE50.asm) | 6142 | 2026-10-09 |
| 0x215BE50 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215be50.asm](../../audit/note-shuffle/step0/open2/f215be50.asm) | 6142 | 2026-10-09 |
| 0x215C040 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215C040.asm](../../audit/note-shuffle/step0/open2-refute/f215C040.asm) | 6142 | 2026-10-09 |
| 0x215C040 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215c040.asm](../../audit/note-shuffle/step0/open2/f215c040.asm) | 6142 | 2026-10-09 |
| 0x215C320 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f215C320.asm](../../audit/note-shuffle/scout-strings/f215C320.asm) | 6142 | 2026-10-09 |
| 0x215C320 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215C320.asm](../../audit/note-shuffle/step0/open2-refute/f215C320.asm) | 6142 | 2026-10-09 |
| 0x215C320 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215c320.asm](../../audit/note-shuffle/step0/open2/f215c320.asm) | 6142 | 2026-10-09 |
| 0x215C560 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215c560.asm](../../audit/note-shuffle/step0/open2/f215c560.asm) | 6142 | 2026-10-09 |
| 0x215CD50 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215CD50.asm](../../audit/note-shuffle/step0/open2-refute/f215CD50.asm) | 6142 | 2026-10-09 |
| 0x215CD50 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215cd50.asm](../../audit/note-shuffle/step0/open2/f215cd50.asm) | 6142 | 2026-10-09 |
| 0x215D450 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215D450.asm](../../audit/note-shuffle/step0/open2-refute/f215D450.asm) | 6142 | 2026-10-09 |
| 0x215D450 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215d450.asm](../../audit/note-shuffle/step0/open2/f215d450.asm) | 6142 | 2026-10-09 |
| 0x215DA70 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f215DA70.asm](../../audit/note-shuffle/scout-strings/f215DA70.asm) | 6142 | 2026-10-09 |
| 0x215DA70 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215DA70.asm](../../audit/note-shuffle/step0/open2-refute/f215DA70.asm) | 6142 | 2026-10-09 |
| 0x215DBD0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215dbd0.asm](../../audit/note-shuffle/step0/open2/f215dbd0.asm) | 6142 | 2026-10-09 |
| 0x215E020 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215E020.asm](../../audit/note-shuffle/step0/open2-refute/f215E020.asm) | 6142 | 2026-10-09 |
| 0x215E020 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215e020.asm](../../audit/note-shuffle/step0/open2/f215e020.asm) | 6142 | 2026-10-09 |
| 0x215E120 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215E120.asm](../../audit/note-shuffle/step0/open2-refute/f215E120.asm) | 6142 | 2026-10-09 |
| 0x215E280 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f215E280.asm](../../audit/note-shuffle/step0/open2-refute/f215E280.asm) | 6142 | 2026-10-09 |
| 0x215E280 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f215e280.asm](../../audit/note-shuffle/step0/open2/f215e280.asm) | 6142 | 2026-10-09 |
| 0x215E4F0 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f215e4f0.asm](../../audit/drum-lanes/f215e4f0.asm) | 6142 | 2026-10-10 |
| 0x215ED20, 0x215E120, 0x215C040, 0x215B8C0 | finish steps | [docs/audit/note-shuffle/scout-strings/finish_steps.asm](../../audit/note-shuffle/scout-strings/finish_steps.asm) | 6142 | 2026-10-09 |
| 0x215ED20, 0x215E120, 0x215C040, 0x215B8C0 | finish steps | [docs/audit/note-shuffle/step0/open2/finish_steps_215ed20_215e120_215c040_215b8c0.asm](../../audit/note-shuffle/step0/open2/finish_steps_215ed20_215e120_215c040_215b8c0.asm) | 6142 | 2026-10-09 |
| 0x215F860 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f215f860.asm](../../audit/drum-lanes/f215f860.asm) | 6142 | 2026-10-10 |
| 0x215FE80 | not named in the file name; its folder has no notes | [docs/audit/note-shuffle/scout-strings/f215FE80.asm](../../audit/note-shuffle/scout-strings/f215FE80.asm) | 6142 | 2026-10-09 |
| 0x2161760 | chart track parser | [docs/audit/note-shuffle/step0/open1/chart_track_parser_2161760.asm](../../audit/note-shuffle/step0/open1/chart_track_parser_2161760.asm) | 6142 | 2026-10-09 |
| 0x2161A80 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f2161A80.asm](../../audit/note-shuffle/step0/open2-refute/f2161A80.asm) | 6142 | 2026-10-09 |
| 0x2161A80 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2161a80.asm](../../audit/note-shuffle/step0/open2/f2161a80.asm) | 6142 | 2026-10-09 |
| 0x2163100 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2163100.asm](../../audit/note-shuffle/step0/open2/f2163100.asm) | 6142 | 2026-10-09 |
| 0x2164100 | chart resolution | [docs/audit/note-shuffle/step0/open1-refute/chart_resolution_2164100.asm](../../audit/note-shuffle/step0/open1-refute/chart_resolution_2164100.asm) | 6142 | 2026-10-09 |
| 0x2164100 | chart resolution | [docs/audit/note-shuffle/step0/open1/chart_resolution_2164100.asm](../../audit/note-shuffle/step0/open1/chart_resolution_2164100.asm) | 6142 | 2026-10-09 |
| 0x2164780 | settings ctor | [docs/audit/note-shuffle/step0/open34/settings_ctor_2164780.asm](../../audit/note-shuffle/step0/open34/settings_ctor_2164780.asm) | 6142 | 2026-10-09 |
| 0x235AD0 | globalvars | [docs/audit/note-shuffle/step0/open34/globalvars_235ad0.asm](../../audit/note-shuffle/step0/open34/globalvars_235ad0.asm) | 6142 | 2026-10-09 |
| 0x2D4D0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f2D4D0.asm](../../audit/note-shuffle/step0/open2-refute/f2D4D0.asm) | 6142 | 2026-10-09 |
| 0x2D4D0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f2d4d0.asm](../../audit/note-shuffle/step0/open2/f2d4d0.asm) | 6142 | 2026-10-09 |
| 0x33C560 | drumsplayer | [docs/audit/note-shuffle/step0/open34-refute/drumsplayer_33c560.asm](../../audit/note-shuffle/step0/open34-refute/drumsplayer_33c560.asm) | 6142 | 2026-10-09 |
| 0x35C110 | songentry settings | [docs/audit/note-shuffle/step0/open1/songentry_settings_35C110.asm](../../audit/note-shuffle/step0/open1/songentry_settings_35C110.asm) | 6142 | 2026-10-09 |
| 0x3BD710 | online movenext | [docs/audit/note-shuffle/step0/open34/online_movenext_3bd710.asm](../../audit/note-shuffle/step0/open34/online_movenext_3bd710.asm) | 6142 | 2026-10-09 |
| 0x5DB0C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2-refute/f5DB0C0.asm](../../audit/note-shuffle/step0/open2-refute/f5DB0C0.asm) | 6142 | 2026-10-09 |
| 0x5DB0C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f5db0c0.asm](../../audit/note-shuffle/step0/open2/f5db0c0.asm) | 6142 | 2026-10-09 |
| 0x5DB4C0 | not named in the file name; see the folder notes | [docs/audit/note-shuffle/step0/open2/f5db4c0.asm](../../audit/note-shuffle/step0/open2/f5db4c0.asm) | 6142 | 2026-10-09 |
| 0x5DE790 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f5de790.asm](../../audit/drum-lanes/f5de790.asm) | 6142 | 2026-10-10 |
| 0x5DEB40 | not named in the file name; see the folder notes | [docs/audit/drum-lanes/f5deb40.asm](../../audit/drum-lanes/f5deb40.asm) | 6142 | 2026-10-10 |
| 0x6D60 | ctor | [docs/audit/note-shuffle/step0/open34-refute/ctor_6d60.asm](../../audit/note-shuffle/step0/open34-refute/ctor_6d60.asm) | 6142 | 2026-10-09 |
| 0xB5220 | gamemanager | [docs/audit/note-shuffle/step0/open34/gamemanager_b5220.asm](../../audit/note-shuffle/step0/open34/gamemanager_b5220.asm) | 6142 | 2026-10-09 |
| 0xBA8B0 | gamemanager | [docs/audit/note-shuffle/step0/open34/gamemanager_ba8b0.asm](../../audit/note-shuffle/step0/open34/gamemanager_ba8b0.asm) | 6142 | 2026-10-09 |
| 0xBD640 | gamemanager | [docs/audit/note-shuffle/step0/open34/gamemanager_bd640.asm](../../audit/note-shuffle/step0/open34/gamemanager_bd640.asm) | 6142 | 2026-10-09 |
| 0xD9EF0 | gamemanager movenext | [docs/audit/note-shuffle/step0/open34/gamemanager_movenext_d9ef0.asm](../../audit/note-shuffle/step0/open34/gamemanager_movenext_d9ef0.asm) | 6142 | 2026-10-09 |

## New listings

The 100 listings below were made for the reference on 2026-10-30, in session b02ab3e6 (the reference build), except nineteen: the cli loader, the player kind, the drums input source, the profile save and the score submit were added on 2026-10-31, in session b15bb484, the lane velocity and the create custom controller were added on 2026-11-06, and the midi register, the midi slot check, the midi pump, the note after lookup and the note before lookup were added on 2026-11-08, in session 6341c618, and the chart loader, the events section, the section loop, the fill init, the two fill skips and the mid events coda were added on 2026-11-08, in session 7b39835b. The ini bool getter, the ini text lookup, the ini parse, the int32 tryparse and the note is kick were added on 2026-11-12, in session c61c1986. The ten screenshot listings (the general settings label, the setting bool ctor, get and ini load, the eos update, the eos screenshot and its task, the screenshot capture, the stats ctor and the gv start) were added on 2026-11-26, in session 80607634. The five resume listings (the gm resume ready test, the clock started test, the net connected test, the gm start movenext and the gm flag158 movenext) were added the same day, in the same session, and so were the gm player slots and the pausemenu resume. The overhit twin, the fill window flag, the drumsplayer update and the two drumsplayer note audio listings were added on 2026-11-26, in session 052a4239. The fifteen pad-read listings (the drums engine after input and slot25, the drums player init and slot36, the engine queue time, the player next cached time, the slot mode test and the eight rewired listings) were added on 2026-11-26, in session 9da321d5. The chord walk get and the chord walk next were added on 2026-11-27, in session 1facfd36. The ten song folder listings (the gv default folders, the path list build, the song list rebuild, the content list rebuild, the song cache folder walk, the path setting load, the bundled song folders, the streaming assets path, the documents folder and the preunityinit portable) were added on 2026-12-20, in session 3be0cc46, with `ch_facts dis`, and the ini file load the same day, in the same session. There are 413 `.asm` files under `code/6142/` and 24 `.cs` files under `code/4045/` (counted 2026-12-20; the table below does not list every one), and each has a `.md` beside it that explains its branches in plain words.

The `.asm` files are from build 1.1.0.6142 (`GameAssembly.dll`), made with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`); a new one is made with `ch_facts dis`. The start is the RVA in the file name, and for every file it matches the address on the listing's first line (or the `; function` line some listings open with). The role is the file name with the RVA taken off. Three file names carry no RVA (the drums input source, the profile save and the score submit, each named for the question it answers); for those the start is the address on the first line.

The `.cs` files are from build 1.0.0.4045 (`Assembly-CSharp.dll`), decompiled with `ilspycmd`. That build's dump has no addresses, so their start column names the file's first method and its lines in the full ilspycmd output instead.

"The decompile" and `ghidra_decompile_all.txt`, on these notes and on the area pages, mean Ghidra's decompile of build 6142's `GameAssembly.dll`, made 2026-09-17, with each function named `FUN_` plus its address. It is not the whole DLL: the file opens with Ghidra's own log lines, and its end says "Decompiled 987 relevant functions", so a function outside those 987 is not in it (checked 2026-12-20, session 3be0cc46). To find which code reads a value, scan the DLL itself, as the song folder listings of 2026-12-20 did: every rip-relative displacement that lands on the value's slot. It is too big for the repo and is not part of the project, so it lives outside it, beside that build's game dump, at `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\ghidra\ghidra_decompile_all.txt`. Its line numbers can be cited from that file.

The table was generated from the files, not typed, except the ten song folder rows of 2026-12-20, which were typed and checked against the files' first lines. One more file, `code/6142/drum_lanes_sp_lines.md`, has no listing of its own: it annotates the Star Power lines of the committed drum-lane listings under `docs/audit/drum-lanes/`.

| Start | Role | File | Build | Tool |
|---|---|---|---|---|
| 0xB9680 | gm pause toggle | [code/6142/gm_pause_toggle_B9680.asm](6142/gm_pause_toggle_B9680.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xB9DB0 | gm instance getter | [code/6142/gm_instance_getter_B9DB0.asm](6142/gm_instance_getter_B9DB0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xB5220 | gm player slots | [code/6142/gm_player_slots_B5220.asm](6142/gm_player_slots_B5220.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x23AC90 | pausemenu resume | [code/6142/pausemenu_resume_23AC90.asm](6142/pausemenu_resume_23AC90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xD1DE0 | gm resume finish | [code/6142/gm_resume_finish_D1DE0.asm](6142/gm_resume_finish_D1DE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3681A0 | bass pause | [code/6142/bass_pause_3681A0.asm](6142/bass_pause_3681A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x36B440 | bass resume | [code/6142/bass_resume_36B440.asm](6142/bass_resume_36B440.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x26410 | online settings | [code/6142/online_settings_26410.asm](6142/online_settings_26410.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x142330 | endofsong restore caller | [code/6142/endofsong_restore_caller_142330.asm](6142/endofsong_restore_caller_142330.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x15DF80 | endofsong start speed read | [code/6142/endofsong_start_speed_read_15DF80.asm](6142/endofsong_start_speed_read_15DF80.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x160260 | endofsong speed restore | [code/6142/endofsong_speed_restore_160260.asm](6142/endofsong_speed_restore_160260.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x235340 | ini register caller | [code/6142/ini_register_caller_235340.asm](6142/ini_register_caller_235340.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x252200 | stats song fields | [code/6142/stats_song_fields_252200.asm](6142/stats_song_fields_252200.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x398F00 | cli start | [code/6142/cli_start_398F00.asm](6142/cli_start_398F00.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3A5A20 | replay header write | [code/6142/replay_header_write_3A5A20.asm](6142/replay_header_write_3A5A20.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xFE5B10 | int setting clamp | [code/6142/int_setting_clamp_FE5B10.asm](6142/int_setting_clamp_FE5B10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2114A80 | ini file load | [code/6142/ini_file_load_2114A80.asm](6142/ini_file_load_2114A80.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21159A0 | ini class cctor | [code/6142/ini_class_cctor_21159A0.asm](6142/ini_class_cctor_21159A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215BD50 | add fill | [code/6142/add_fill_215BD50.asm](6142/add_fill_215BD50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215B7C0 | add fill twin | [code/6142/add_fill_twin_215B7C0.asm](6142/add_fill_twin_215B7C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F6EB0 | add note score | [code/6142/add_note_score_20F6EB0.asm](6142/add_note_score_20F6EB0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F5F70 | add points | [code/6142/add_points_20F5F70.asm](6142/add_points_20F5F70.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F6A50 | advance events | [code/6142/advance_events_20F6A50.asm](6142/advance_events_20F6A50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215AFE0 | aes key build | [code/6142/aes_key_build_215AFE0.asm](6142/aes_key_build_215AFE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2C7CE00 | back search | [code/6142/back_search_2C7CE00.asm](6142/back_search_2C7CE00.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F4550 | base frame update | [code/6142/base_frame_update_20F4550.asm](6142/base_frame_update_20F4550.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210C1F0 | cal ms to s | [code/6142/cal_ms_to_s_210C1F0.asm](6142/cal_ms_to_s_210C1F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x213CAF0 | chart e handler | [code/6142/chart_e_handler_213CAF0.asm](6142/chart_e_handler_213CAF0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212E130 | chart length | [code/6142/chart_length_212E130.asm](6142/chart_length_212E130.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2161A80 | chart loader | [code/6142/chart_loader_2161a80.asm](6142/chart_loader_2161a80.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x213D160 | chart modifier decode | [code/6142/chart_modifier_decode_213D160.asm](6142/chart_modifier_decode_213D160.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x213D620 | chart n handler | [code/6142/chart_n_handler_213D620.asm](6142/chart_n_handler_213D620.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x35C980 | chart song metadata | [code/6142/chart_song_metadata_35C980.asm](6142/chart_song_metadata_35C980.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3968D0 | cli loader | [code/6142/cli_loader_3968D0.asm](6142/cli_loader_3968D0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16C9A0 | clock ctor | [code/6142/clock_ctor_16C9A0.asm](6142/clock_ctor_16C9A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16C480 | clock raw minus audio | [code/6142/clock_raw_minus_audio_16C480.asm](6142/clock_raw_minus_audio_16C480.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16C490 | clock raw plus video | [code/6142/clock_raw_plus_video_16C490.asm](6142/clock_raw_plus_video_16C490.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16C650 | clock tick | [code/6142/clock_tick_16C650.asm](6142/clock_tick_16C650.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1EE9800 | create custom controller | [code/6142/create_custom_controller_1EE9800.asm](6142/create_custom_controller_1EE9800.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1EF1A0 | delay seconds | [code/6142/delay_seconds_1EF1A0.asm](6142/delay_seconds_1EF1A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215CD50 | disco apply | [code/6142/disco_apply_215CD50.asm](6142/disco_apply_215CD50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214B850 | double kick test | [code/6142/double_kick_test_214B850.asm](6142/double_kick_test_214B850.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x33A880 | drums input source | [code/6142/drums_input_source.asm](6142/drums_input_source.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x100E6E0 | drums engine after input | [code/6142/drums_engine_after_input_100E6E0.asm](6142/drums_engine_after_input_100E6E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x100DB30 | drums engine slot25 | [code/6142/drums_engine_slot25_100DB30.asm](6142/drums_engine_slot25_100DB30.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x33C380 | drums player init | [code/6142/drums_player_init_33C380.asm](6142/drums_player_init_33C380.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x339E00 | drums player slot36 | [code/6142/drums_player_slot36_339E00.asm](6142/drums_player_slot36_339E00.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F3500 | engine queue time | [code/6142/engine_queue_time_20F3500.asm](6142/engine_queue_time_20F3500.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1166BE0 | player next cached time | [code/6142/player_next_cached_time_1166BE0.asm](6142/player_next_cached_time_1166BE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1ED2970 | rewired action down compute | [code/6142/rewired_action_down_compute_1ED2970.asm](6142/rewired_action_down_compute_1ED2970.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1ECFF20 | rewired action down state | [code/6142/rewired_action_down_state_1ECFF20.asm](6142/rewired_action_down_state_1ECFF20.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1ED12B0 | rewired action held state | [code/6142/rewired_action_held_state_1ED12B0.asm](6142/rewired_action_held_state_1ED12B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1EE8D40 | rewired action lookup | [code/6142/rewired_action_lookup_1EE8D40.asm](6142/rewired_action_lookup_1EE8D40.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1F3B730 | rewired getbutton | [code/6142/rewired_getbutton_1F3B730.asm](6142/rewired_getbutton_1F3B730.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1F39540 | rewired getbuttondown | [code/6142/rewired_getbuttondown_1F39540.asm](6142/rewired_getbuttondown_1F39540.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1EEB1F0 | rewired manager update | [code/6142/rewired_manager_update_1EEB1F0.asm](6142/rewired_manager_update_1EEB1F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1F6E430 | rewired update | [code/6142/rewired_update_1F6E430.asm](6142/rewired_update_1F6E430.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x337920 | slot mode test | [code/6142/slot_mode_test_337920.asm](6142/slot_mode_test_337920.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212C7E0 | end event usable | [code/6142/end_event_usable_212C7E0.asm](6142/end_event_usable_212C7E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DF680 | engine ctor | [code/6142/engine_ctor_20DF680.asm](6142/engine_ctor_20DF680.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F79E0 | engine ctor | [code/6142/engine_ctor_20F79E0.asm](6142/engine_ctor_20F79E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2151830 | events section | [code/6142/events_section_2151830.asm](6142/events_section_2151830.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20E49D0 | fill cache caller | [code/6142/fill_cache_caller_20E49D0.asm](6142/fill_cache_caller_20E49D0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DDB70 | fill deadline | [code/6142/fill_deadline_20DDB70.asm](6142/fill_deadline_20DDB70.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D2B30 | fill generator | [code/6142/fill_generator_20D2B30.asm](6142/fill_generator_20D2B30.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20FB9A0 | fill init | [code/6142/fill_init_20FB9A0.asm](6142/fill_init_20FB9A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215F610 | fill skip before | [code/6142/fill_skip_before_215F610.asm](6142/fill_skip_before_215F610.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215DA70 | fill skip from coda | [code/6142/fill_skip_from_coda_215DA70.asm](6142/fill_skip_from_coda_215DA70.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20CFF60 | fill to activation | [code/6142/fill_to_activation_20CFF60.asm](6142/fill_to_activation_20CFF60.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2C7CF70 | first after search | [code/6142/first_after_search_2C7CF70.asm](6142/first_after_search_2C7CF70.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F16E0 | fold | [code/6142/fold_20F16E0.asm](6142/fold_20F16E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xB41A0 | gm awake | [code/6142/gm_awake_B41A0.asm](6142/gm_awake_B41A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212B9C0 | tick to time | [code/6142/tick_to_time_212B9C0.asm](6142/tick_to_time_212B9C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212BCC0 | time to tick | [code/6142/time_to_tick_212BCC0.asm](6142/time_to_tick_212BCC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212CBF0 | add tempo | [code/6142/add_tempo_212CBF0.asm](6142/add_tempo_212CBF0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D4BE0 | note build | [code/6142/note_build_20D4BE0.asm](6142/note_build_20D4BE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214BF10 | note ctor | [code/6142/note_ctor_214BF10.asm](6142/note_ctor_214BF10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x115BB30 | guitar length check | [code/6142/guitar_length_check_115BB30.asm](6142/guitar_length_check_115BB30.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xD8D80 | gm load coroutine | [code/6142/gm_load_coroutine_D8D80.asm](6142/gm_load_coroutine_D8D80.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20CF2B0 | grid add line | [code/6142/grid_add_line_20CF2B0.asm](6142/grid_add_line_20CF2B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DACA0 | grid restart | [code/6142/grid_restart_20DACA0.asm](6142/grid_restart_20DACA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F7210 | half gap clamp | [code/6142/half_gap_clamp_20F7210.asm](6142/half_gap_clamp_20F7210.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214EFD0 | header decode | [code/6142/header_decode_214EFD0.asm](6142/header_decode_214EFD0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214F0A0 | header encode | [code/6142/header_encode_214F0A0.asm](6142/header_encode_214F0A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DDDA0 | hit window formula | [code/6142/hit_window_formula_20DDDA0.asm](6142/hit_window_formula_20DDDA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xFC40D0 | guitar ctor precision | [code/6142/guitar_ctor_precision_FC40D0.asm](6142/guitar_ctor_precision_FC40D0.asm) | 6142 | mingw objdump, 2026-12-08 |
| 0xFAD440 | guitar window formula | [code/6142/guitar_window_formula_FAD440.asm](6142/guitar_window_formula_FAD440.asm) | 6142 | mingw objdump, 2026-12-08 |
| 0xFBA900 | guitar strum window | [code/6142/guitar_strum_window_FBA900.asm](6142/guitar_strum_window_FBA900.asm) | 6142 | mingw objdump, 2026-12-08 |
| 0x21647A0 | ini int getter | [code/6142/ini_int_getter_21647A0.asm](6142/ini_int_getter_21647A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1EFC60 | ini song reader | [code/6142/ini_song_reader_1EFC60.asm](6142/ini_song_reader_1EFC60.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1D4480 | ini bool getter | [code/6142/ini_bool_getter_1D4480.asm](6142/ini_bool_getter_1D4480.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1BD150 | ini text lookup | [code/6142/ini_text_lookup_1BD150.asm](6142/ini_text_lookup_1BD150.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21695E0 | ini parse | [code/6142/ini_parse_21695E0.asm](6142/ini_parse_21695E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1B4F710 | int32 tryparse | [code/6142/int32_tryparse_1B4F710.asm](6142/int32_tryparse_1B4F710.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214C8A0 | note is kick | [code/6142/note_is_kick_214C8A0.asm](6142/note_is_kick_214C8A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2642C0 | sng bool getter | [code/6142/sng_bool_getter_2642C0.asm](6142/sng_bool_getter_2642C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215D450 | five lane convert | [code/6142/five_lane_convert_215D450.asm](6142/five_lane_convert_215D450.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214DB20 | chord find type | [code/6142/chord_find_type_214DB20.asm](6142/chord_find_type_214DB20.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215B8C0 | kick merge | [code/6142/kick_merge_215B8C0.asm](6142/kick_merge_215B8C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x337E10 | lane velocity | [code/6142/lane_velocity_337E10.asm](6142/lane_velocity_337E10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2155050 | mid drum reader | [code/6142/mid_drum_reader_2155050.asm](6142/mid_drum_reader_2155050.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21544E0 | mid events coda | [code/6142/mid_events_coda_21544E0.asm](6142/mid_events_coda_21544E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20CEDC0 | mid fill reader | [code/6142/mid_fill_reader_20CEDC0.asm](6142/mid_fill_reader_20CEDC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21E420 | midi pump | [code/6142/midi_pump_21E420.asm](6142/midi_pump_21E420.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21CDE0 | midi register | [code/6142/midi_register_21CDE0.asm](6142/midi_register_21CDE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21F790 | midi slot check | [code/6142/midi_slot_check_21F790.asm](6142/midi_slot_check_21F790.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210D990 | mix digit map | [code/6142/mix_digit_map_210D990.asm](6142/mix_digit_map_210D990.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x215C750 | mix parser | [code/6142/mix_parser_215C750.asm](6142/mix_parser_215C750.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F52E0 | multiplier from streak | [code/6142/multiplier_from_streak_20F52E0.asm](6142/multiplier_from_streak_20F52E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x5DE030 | nearest chord | [code/6142/nearest_chord_5DE030.asm](6142/nearest_chord_5DE030.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x5DDB50 | nearest chord loop | [code/6142/nearest_chord_loop_5DDB50.asm](6142/nearest_chord_loop_5DDB50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x5DD8D0 | note after lookup | [code/6142/note_after_lookup_5DD8D0.asm](6142/note_after_lookup_5DD8D0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x5DDED0 | note before lookup | [code/6142/note_before_lookup_5DDED0.asm](6142/note_before_lookup_5DDED0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D2EA0 | note builder | [code/6142/note_builder_20D2EA0.asm](6142/note_builder_20D2EA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DE770 | note hit dynamics | [code/6142/note_hit_dynamics_20DE770.asm](6142/note_hit_dynamics_20DE770.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214BB50 | note is activation | [code/6142/note_is_activation_214BB50.asm](6142/note_is_activation_214BB50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DEEC0 | note score add | [code/6142/note_score_add_20DEEC0.asm](6142/note_score_add_20DEEC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F3A90 | note window | [code/6142/note_window_20F3A90.asm](6142/note_window_20F3A90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210D9C0 | pitch difficulty map | [code/6142/pitch_difficulty_map_210D9C0.asm](6142/pitch_difficulty_map_210D9C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20EFEE0 | plain drums | [code/6142/plain_drums_20EFEE0.asm](6142/plain_drums_20EFEE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x11676A0 | player kind | [code/6142/player_kind_11676A0.asm](6142/player_kind_11676A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1C9CA0 | profile save | [code/6142/profile_save.asm](6142/profile_save.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1144C0 | score submit | [code/6142/score_submit.asm](6142/score_submit.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x252630 | scorestats json | [code/6142/scorestats_json_252630.asm](6142/scorestats_json_252630.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x15DC20 | scorestats writer | [code/6142/scorestats_writer_15DC20.asm](6142/scorestats_writer_15DC20.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2150C00 | section loop | [code/6142/section_loop_2150c00.asm](6142/section_loop_2150c00.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2116210 | setting base ctor | [code/6142/setting_base_ctor_2116210.asm](6142/setting_base_ctor_2116210.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210C470 | setting int ctor | [code/6142/setting_int_ctor_210C470.asm](6142/setting_int_ctor_210C470.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x374D50 | settings load | [code/6142/settings_load_374D50.asm](6142/settings_load_374D50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D18F0 | solo flags | [code/6142/solo_flags_20D18F0.asm](6142/solo_flags_20D18F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x358850 | song ini loader | [code/6142/song_ini_loader_358850.asm](6142/song_ini_loader_358850.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F5640 | sp activate | [code/6142/sp_activate_20F5640.asm](6142/sp_activate_20F5640.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F3750 | sp current tick | [code/6142/sp_current_tick_20F3750.asm](6142/sp_current_tick_20F3750.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F5490 | sp deactivate | [code/6142/sp_deactivate_20F5490.asm](6142/sp_deactivate_20F5490.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F63B0 | sp end check | [code/6142/sp_end_check_20F63B0.asm](6142/sp_end_check_20F63B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F37E0 | sp end time | [code/6142/sp_end_time_20F37E0.asm](6142/sp_end_time_20F37E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F4FA0 | sp gain | [code/6142/sp_gain_20F4FA0.asm](6142/sp_gain_20F4FA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D0330 | sp phrase advance | [code/6142/sp_phrase_advance_20D0330.asm](6142/sp_phrase_advance_20D0330.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D2440 | sp phrase assign | [code/6142/sp_phrase_assign_20D2440.asm](6142/sp_phrase_assign_20D2440.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F6800 | sp update | [code/6142/sp_update_20F6800.asm](6142/sp_update_20F6800.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210C090 | speed ratio | [code/6142/speed_ratio_210C090.asm](6142/speed_ratio_210C090.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F4680 | star base | [code/6142/star_base_20F4680.asm](6142/star_base_20F4680.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210DD00 | star count | [code/6142/star_count_210DD00.asm](6142/star_count_210DD00.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2DF7F0 | star progress update | [code/6142/star_progress_update_2DF7F0.asm](6142/star_progress_update_2DF7F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214C320 | star table cctor | [code/6142/star_table_cctor_214C320.asm](6142/star_table_cctor_214C320.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20CFD40 | track lookup | [code/6142/track_lookup_20CFD40.asm](6142/track_lookup_20CFD40.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20EFF60 | two x kick drop | [code/6142/two_x_kick_drop_20EFF60.asm](6142/two_x_kick_drop_20EFF60.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x39C910 | general settings label | [code/6142/general_settings_label_39C910.asm](6142/general_settings_label_39C910.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210C430 | setting bool ctor | [code/6142/setting_bool_ctor_210C430.asm](6142/setting_bool_ctor_210C430.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x210BF30 | setting bool get | [code/6142/setting_bool_get_210BF30.asm](6142/setting_bool_get_210BF30.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2115D10 | setting ini load | [code/6142/setting_ini_load_2115D10.asm](6142/setting_ini_load_2115D10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x163BB0 | eos update | [code/6142/eos_update_163BB0.asm](6142/eos_update_163BB0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x161A90 | eos screenshot | [code/6142/eos_screenshot_161A90.asm](6142/eos_screenshot_161A90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16EDC0 | eos screenshot task | [code/6142/eos_screenshot_task_16EDC0.asm](6142/eos_screenshot_task_16EDC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x253940 | screenshot capture | [code/6142/screenshot_capture_253940.asm](6142/screenshot_capture_253940.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x254830 | stats ctor | [code/6142/stats_ctor_254830.asm](6142/stats_ctor_254830.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x232E90 | gv start | [code/6142/gv_start_232E90.asm](6142/gv_start_232E90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xBC4B0 | gm resume ready | [code/6142/gm_resume_ready_BC4B0.asm](6142/gm_resume_ready_BC4B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x16C910 | clock started | [code/6142/clock_started_16C910.asm](6142/clock_started_16C910.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x145FE0 | net connected | [code/6142/net_connected_145FE0.asm](6142/net_connected_145FE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xD2190 | gm start movenext | [code/6142/gm_start_movenext_D2190.asm](6142/gm_start_movenext_D2190.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xD7150 | gm flag158 movenext | [code/6142/gm_flag158_movenext_D7150.asm](6142/gm_flag158_movenext_D7150.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20DE680 | overhit twin | [code/6142/overhit_twin_20DE680.asm](6142/overhit_twin_20DE680.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F4CE0 | fill window flag | [code/6142/fill_window_flag_20F4CE0.asm](6142/fill_window_flag_20F4CE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x33CC90 | drumsplayer update | [code/6142/drumsplayer_update_33CC90.asm](6142/drumsplayer_update_33CC90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x33A160 | drumsplayer note audio | [code/6142/drumsplayer_note_audio_33A160.asm](6142/drumsplayer_note_audio_33A160.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x33B040 | drumsplayer note audio | [code/6142/drumsplayer_note_audio_33B040.asm](6142/drumsplayer_note_audio_33B040.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20F0320 | listed by mistake, not the 2x-kick drop: it rewrites each note's `+0x80` type word (4 becomes 8, or 2 when the chord's lane pattern holds bit 8 or 0x40; 0x40 becomes 0x80, or 0x20 when that pattern holds bit 0x10 or 0x80; the pattern is the OR of the chord's notes' `+0x80` words, read through 0x214BCD0, NL-73). The note builder calls it only when a byte of its second argument equals 3 (`note_builder_20D2EA0.asm` lines 50 and 237 to 242); what that byte means is Unknown. NL-37 cites its note | [code/6142/two_x_kick_drop_20F0320.asm](6142/two_x_kick_drop_20F0320.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| first method: the fill generator's caller, lines 823 to 833 of its class's file in the ilspycmd output | the 1.0 fill generator, where written fills land, and the helpers they use | [code/4045/fill_generator.cs](4045/fill_generator.cs) | 4045 | ilspycmd |
| first method: the Star Power half-meter trigger, lines 870 to 877 of DrumsPlayer.cs in the ilspycmd output | the 1.0 fill deadline, when a fill is thrown away (three methods) | [code/4045/fill_deadline.cs](4045/fill_deadline.cs) | 4045 | ilspycmd |
| first method: the fill deadline's caller, lines 872 to 875 of DrumsPlayer.cs in the ilspycmd output | the 1.0 song clock, its speed divisor, and the Star Power drain and gain | [code/4045/song_clock.cs](4045/song_clock.cs) | 4045 | ilspycmd |
| first method: the .mid loader's track loop, lines 444 to 458 of its class's file in the ilspycmd output | the 1.0 coda readers, the big rock ending object, the in-window flag and what it changes in the drums player and renderer | [code/4045/coda_ending.cs](4045/coda_ending.cs) | 4045 | ilspycmd |
| first method: lines 56807 to 56861 of the single-file ilspycmd output | the 1.0 disco method and its next-event helper (NL-83) | [code/4045/disco_apply.cs](4045/disco_apply.cs) | 4045 | ilspycmd |
| first method: lines 45104 to 45120 of the single-file ilspycmd output | the 1.0 .chart and .mid mix-event readers (NL-84) | [code/4045/mix_readers.cs](4045/mix_readers.cs) | 4045 | ilspycmd |
| first method: lines 87492 to 87561 of the single-file ilspycmd output | the 1.0 tick-range helper the disco method uses, and its binary search (NL-83) | [code/4045/disco_range.cs](4045/disco_range.cs) | 4045 | ilspycmd |
| first block: lines 57420 to 57462 of the single-file ilspycmd output | what the 1.0 Disco flag does to a play note, and the Pro Drums gate on the red and yellow swap (NL-83) | [code/4045/disco_flip.cs](4045/disco_flip.cs) | 4045 | ilspycmd |
| first block: lines 44669 to 44695 of the single-file ilspycmd output | how 1.0 cuts a .chart E line's text, and how a .chart marker's number meets its section's difficulty (NL-84) | [code/4045/chart_mix_text.cs](4045/chart_mix_text.cs) | 4045 | ilspycmd |
| first block: lines 40240 to 40324 of the single-file ilspycmd output | where a 1.0 chart load catches a mix event that fails to parse, and what the song scan does then (NL-84) | [code/4045/mix_parse_failure.cs](4045/mix_parse_failure.cs) | 4045 | ilspycmd |
| first block: lines 207 to 281 of `Countdown.cs` in the ilspycmd project output | when build 1.0 shows its countdown, and what it shows (IN-127) | [code/4045/countdown_routine.cs](4045/countdown_routine.cs) | 4045 | ilspycmd |
| first block: lines 57596 to 57671 of the single-file ilspycmd output | the 1.0 Note Shuffle: where the builder calls it, its seed, draw, colour block and copy, and the song checksum it seeds from (NL-85 to NL-89) | [code/4045/note_shuffle.cs](4045/note_shuffle.cs) | 4045 | ilspycmd |
| first block: lines 581 to 585 of the single-file ilspycmd output of `StrikeCore.dll` | the 1.0 song checksum as MD5 and as upper-case hex text (NL-85) | [code/4045/song_hash.cs](4045/song_hash.cs) | 4045 | ilspycmd |
| lines 16 to 32 of the ilspycmd output for `UnityEngine.Random` in `UnityEngine.CoreModule.dll` | the C# side of Unity's generator in 1.0: `Range(int, int)` calls the native `RandomRangeInt` (NL-90) | [code/4045/unity_random.cs](4045/unity_random.cs) | 4045 | ilspycmd |
| 0xBC490 in 1.0's `UnityPlayer.dll` | Unity's `InitState` and `RandomRangeInt`, and their shared state getter (NL-90) | [code/4045/unity_random.asm](4045/unity_random.asm) | 4045 | bytes decoded by hand, session e6604113 |
| first block: lines 98767 to 98774 of the single-file ilspycmd output | the 1.0 note order a chord's notes reach the shuffle in: the .mid and .chart readers, the note append, the play-note builder and the flam step (NL-91) | [code/4045/note_order.cs](4045/note_order.cs) | 4045 | ilspycmd |
| first block: lines 163 to 195 of the single-file ilspycmd output of `Assembly-CSharp-firstpass.dll` | the MIDI library 1.0's .mid reader uses: its event list keeps file order (NL-91) | [code/4045/midi_events.cs](4045/midi_events.cs) | 4045 | ilspycmd |
| first block: lines 41053 to 41056 of the single-file ilspycmd output | the 1.0 encrypted .sng song, its version check and the checksum its metadata stores (NL-93) | [code/4045/encrypted_song.cs](4045/encrypted_song.cs) | 4045 | ilspycmd |
| none: the output of two scratch scripts, not kept | the order of Unity's generator step, from the step in `unity_random.asm` (NL-92) | [code/4045/unity_period_output.txt](4045/unity_period_output.txt) | 4045 | Python, session e6604113 |
| first block: lines 11483 to 11495 of the single-file ilspycmd output | how 1.0 links a drum chord's notes, hits each with one pad press, misses, counts and pays them (NL-96) | [code/4045/drum_hits.cs](4045/drum_hits.cs) | 4045 | ilspycmd |
| first block: line 77081 of the single-file ilspycmd output | what a missed note does in 1.0: the phrase strip, the solo's size and its bonus, and a drum note's length (SP-56, SP-57, SC-44, SC-45, NL-99) | [code/4045/missed_note.cs](4045/missed_note.cs) | 4045 | ilspycmd |
| first block: lines 50502 to 50512 of the single-file ilspycmd output | how 1.0 builds a drum lane and reads its pads, and how its drums miss treats a lane note or an activation note (NL-96, NL-98) | [code/4045/drum_lanes.cs](4045/drum_lanes.cs) | 4045 | ilspycmd |
| first block: lines 77261 to 77264 of the single-file ilspycmd output | the 1.0 drum hit window and when its window walk runs (TM-78) | [code/4045/drum_window.cs](4045/drum_window.cs) | 4045 | ilspycmd |
| 0x2155A00 | disco apply, the November build's twin of 0x215CD50 (body from 0x2155AFA) | [code/6161/disco_apply_2155A00.asm](6161/disco_apply_2155A00.asm) | 6161 | a capstone script in session 2a1bdb5f's scratch folder, not kept |
| 0x21554E0 | mix parser, the November build's twin of 0x215C750 | [code/6161/mix_parser_21554E0.asm](6161/mix_parser_21554E0.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x20C6840 | mix digit map, the November build's twin of 0x210D990 | [code/6161/mix_digit_map_20C6840.asm](6161/mix_digit_map_20C6840.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x21597B0 | disco end search, the November build's twin of 0x21600C0 | [code/6161/disco_end_search_21597B0.asm](6161/disco_end_search_21597B0.asm) | 6161 | a capstone script in session 2a1bdb5f's scratch folder, not kept |
| 0x20E3DF0 | chart E handler, the November build's twin of 0x213CAF0 | [code/6161/chart_e_handler_20E3DF0.asm](6161/chart_e_handler_20E3DF0.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x21383B0 | mid drum reader, the November build's twin of 0x2155050 | [code/6161/mid_drum_reader_21383B0.asm](6161/mid_drum_reader_21383B0.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x20E2340 | mix event add, the November build's twin of 0x213B130 | [code/6161/mix_event_add_20E2340.asm](6161/mix_event_add_20E2340.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x21671D0 | mix event init, the record fill both 6161 readers call | [code/6161/mix_event_init_21671D0.asm](6161/mix_event_init_21671D0.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x20B6480 | track lookup, the November build's twin of 0x20CFD40 | [code/6161/track_lookup_20B6480.asm](6161/track_lookup_20B6480.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x253FF0 | track index, the sum 6142's track lookup does in line | [code/6161/track_index_253FF0.asm](6161/track_index_253FF0.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x20B9A80 | note builder, the November build's twin of 0x20D2EA0 | [code/6161/note_builder_20B9A80.asm](6161/note_builder_20B9A80.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x216E820 | Pro Drums step (the disco swap), the November build's twin of 0x20F1420 | [code/6161/pro_drums_step_216E820.asm](6161/pro_drums_step_216E820.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x2188E80 | disco flag getter, the November build's twin of 0x214B780 | [code/6161/disco_flag_get_2188E80.asm](6161/disco_flag_get_2188E80.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x607830 | tick range search, the November build's twin of 0x5FAD90 | [code/6161/tick_range_search_607830.asm](6161/tick_range_search_607830.asm) | 6161 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x212D620 | add timesig | [code/6142/add_timesig_212D620.asm](6142/add_timesig_212D620.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x209A70 | baseplayer slot42 | [code/6142/baseplayer_slot42_209A70.asm](6142/baseplayer_slot42_209A70.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2F9BC0 | calibrator audio result | [code/6142/calibrator_audio_result_2F9BC0.asm](6142/calibrator_audio_result_2F9BC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2FAA40 | calibrator press | [code/6142/calibrator_press_2FAA40.asm](6142/calibrator_press_2FAA40.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1313F0 | chart bytes cached | [code/6142/chart_bytes_cached_1313F0.asm](6142/chart_bytes_cached_1313F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2B2DE0 | drum note sprite fill | [code/6142/drum_note_sprite_fill_2B2DE0.asm](6142/drum_note_sprite_fill_2B2DE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20D36A0 | drum pad mask | [code/6142/drum_pad_mask_20D36A0.asm](6142/drum_pad_mask_20D36A0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3A2E30 | file read all | [code/6142/file_read_all_3A2E30.asm](6142/file_read_all_3A2E30.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21134B0 | ini lookup then write | [code/6142/ini_lookup_then_write_21134B0.asm](6142/ini_lookup_then_write_21134B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x21135B0 | ini lookup then write | [code/6142/ini_lookup_then_write_21135B0.asm](6142/ini_lookup_then_write_21135B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x208F50 | input event time | [code/6142/input_event_time_208F50.asm](6142/input_event_time_208F50.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2C44210 | interface call | [code/6142/interface_call_2C44210.asm](6142/interface_call_2C44210.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x279D10 | latency deviation | [code/6142/latency_deviation_279D10.asm](6142/latency_deviation_279D10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x279F10 | latency mean | [code/6142/latency_mean_279F10.asm](6142/latency_mean_279F10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x27A0B0 | latency trimmed mean | [code/6142/latency_trimmed_mean_27A0B0.asm](6142/latency_trimmed_mean_27A0B0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3BD710 | leaderboard hash movenext | [code/6142/leaderboard_hash_movenext_3BD710.asm](6142/leaderboard_hash_movenext_3BD710.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1C3560 | mainmenu update | [code/6142/mainmenu_update_1C3560.asm](6142/mainmenu_update_1C3560.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214DE80 | modifier name | [code/6142/modifier_name_214DE80.asm](6142/modifier_name_214DE80.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214BCC0 | note child test | [code/6142/note_child_test_214BCC0.asm](6142/note_child_test_214BCC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20FC5F0 | pad bits current | [code/6142/pad_bits_current_20FC5F0.asm](6142/pad_bits_current_20FC5F0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20FC610 | pad bits next | [code/6142/pad_bits_next_20FC610.asm](6142/pad_bits_next_20FC610.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20FE7E0 | pad bits start | [code/6142/pad_bits_start_20FE7E0.asm](6142/pad_bits_start_20FE7E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x23B0E0 | pausemenu green down | [code/6142/pausemenu_green_down_23B0E0.asm](6142/pausemenu_green_down_23B0E0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x23C790 | pausemenu open | [code/6142/pausemenu_open_23C790.asm](6142/pausemenu_open_23C790.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x23AC60 | pausemenu red down | [code/6142/pausemenu_red_down_23AC60.asm](6142/pausemenu_red_down_23AC60.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x333620 | psm mods filter | [code/6142/psm_mods_filter_333620.asm](6142/psm_mods_filter_333620.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0xFF5E90 | session start movenext | [code/6142/session_start_movenext_FF5E90.asm](6142/session_start_movenext_FF5E90.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x266340 | sng cctor | [code/6142/sng_cctor_266340.asm](6142/sng_cctor_266340.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x265DA0 | sng file table | [code/6142/sng_file_table_265DA0.asm](6142/sng_file_table_265DA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x264EA0 | sng name with ext | [code/6142/sng_name_with_ext_264EA0.asm](6142/sng_name_with_ext_264EA0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2636C0 | sng open | [code/6142/sng_open_2636C0.asm](6142/sng_open_2636C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x262100 | sng read file | [code/6142/sng_read_file_262100.asm](6142/sng_read_file_262100.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x265CE0 | sng xor table | [code/6142/sng_xor_table_265CE0.asm](6142/sng_xor_table_265CE0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2A1810 | solo counter movenext | [code/6142/solo_counter_movenext_2A1810.asm](6142/solo_counter_movenext_2A1810.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x395850 | song folder scan | [code/6142/song_folder_scan_395850.asm](6142/song_folder_scan_395850.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1F1250 | song mask set | [code/6142/song_mask_set_1F1250.asm](6142/song_mask_set_1F1250.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x212CED0 | song resolution set | [code/6142/song_resolution_set_212CED0.asm](6142/song_resolution_set_212CED0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x3607D0 | songentry is midi chart | [code/6142/songentry_is_midi_chart_3607D0.asm](6142/songentry_is_midi_chart_3607D0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x28AEC0 | songfolder cctor | [code/6142/songfolder_cctor_28AEC0.asm](6142/songfolder_cctor_28AEC0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x282C10 | songfolder scan | [code/6142/songfolder_scan_282C10.asm](6142/songfolder_scan_282C10.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x297240 | songoptions green | [code/6142/songoptions_green_297240.asm](6142/songoptions_green_297240.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x20FE510 | span equals case | [code/6142/span_equals_case_20FE510.asm](6142/span_equals_case_20FE510.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x1CF270 | srb song info | [code/6142/srb_song_info_1CF270.asm](6142/srb_song_info_1CF270.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x214B9C0 | chord walk get | [code/6142/chord_walk_get_214B9C0.asm](6142/chord_walk_get_214B9C0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2141DF0 | chord walk next | [code/6142/chord_walk_next_2141DF0.asm](6142/chord_walk_next_2141DF0.asm) | 6142 | `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) |
| 0x2344B0 | gv default folders | [code/6142/gv_default_folders_2344B0.asm](6142/gv_default_folders_2344B0.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x237C00 | path list build | [code/6142/path_list_build_237C00.asm](6142/path_list_build_237C00.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x234410 | song list rebuild | [code/6142/song_list_rebuild_234410.asm](6142/song_list_rebuild_234410.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x234370 | content list rebuild | [code/6142/content_list_rebuild_234370.asm](6142/content_list_rebuild_234370.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x27B7B0 | song cache folder walk (the first 0x5A4 bytes) | [code/6142/song_cache_folder_walk_27B7B0.asm](6142/song_cache_folder_walk_27B7B0.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x21533E0 | path setting load | [code/6142/path_setting_load_21533E0.asm](6142/path_setting_load_21533E0.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x308000 | bundled song folders | [code/6142/bundled_song_folders_308000.asm](6142/bundled_song_folders_308000.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x307960 | streaming assets path | [code/6142/streaming_assets_path_307960.asm](6142/streaming_assets_path_307960.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x307B40 | documents folder | [code/6142/documents_folder_307B40.asm](6142/documents_folder_307B40.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x1641D0 | preunityinit portable (the first 0x1D0 bytes) | [code/6142/preunityinit_portable_1641D0.asm](6142/preunityinit_portable_1641D0.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x2114600 | ini file load | [code/6142/ini_file_load_2114600.asm](6142/ini_file_load_2114600.asm) | 6142 | `ch_facts dis` (build-cpp/Release/ch_facts.exe) |
| 0x20D4440 | break list build | [code/6142/break_list_build_20D4440.asm](6142/break_list_build_20D4440.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x20F32E0 | break trigger | [code/6142/break_trigger_20F32E0.asm](6142/break_trigger_20F32E0.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x196610 | countdown update | [code/6142/countdown_update_196610.asm](6142/countdown_update_196610.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x195100 | countdown show | [code/6142/countdown_show_195100.asm](6142/countdown_show_195100.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x196A90 | countdown constructor | [code/6142/countdown_ctor_196A90.asm](6142/countdown_ctor_196A90.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x20DA350 | measure lines up to a time | [code/6142/measure_lines_up_to_20DA350.asm](6142/measure_lines_up_to_20DA350.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x20DC060 | measure lines passed | [code/6142/measure_lines_passed_20DC060.asm](6142/measure_lines_passed_20DC060.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |
| 0x214BF10 | note constructor | [code/6142/note_ctor_214BF10.asm](6142/note_ctor_214BF10.asm) | 6142 | `dumpbin /DISASM:NOBYTES`, session 7da1a307 |

## The launcher

`code/launcher-1.0.12/` holds eleven listings of the Clone Hero Launcher 1.0.12+28, a Flutter program separate from the game: its logic is Dart compiled to x64 code in `C:\Program Files\Clone Hero Launcher\data\app.so` (Dart 3.11, MD5 `F7E57931A13ECCE486E8E1463D5100A0`), with no function names in the file. They were read on 2026-12-20, in session 3be0cc46, with AOTopsy v2.0.0 (github.com/BroNils/aotopsy, BSD-3), which rebuilds the Dart snapshot's function names, object pool and per-function disassembly without a Dart runtime. AOTopsy refuses a Windows snapshot: its target check (`internal/snapshot/snapshot.go` at v2.0.0, `targetFeaturesCompatible`) accepts only the OS words "android" and "linux" in the snapshot's features text. So it was run on a copy of `app.so` in which the two features strings `x64 windows no-compressed-pointers` read `x64 linux   no-compressed-pointers`, the same length, so no other byte moves (10 bytes changed). The user ran AOTopsy (`aotopsy.exe <copy of app.so> --out <folder> --decompile`), because it is a program from a small personal repository; the output stayed outside the repo. Each listing is AOTopsy's asm for one function, and its `.md` names the object pool strings AOTopsy's `string_refs.jsonl` gives at its addresses. That Dart code compiled for Windows reads the same as for Linux, apart from calls into the operating system, is how the copy was read; nine of the eleven listings were checked by hand against the machine code they cite; the field-to-key mapping of `game_install_from_json_2f1664` and the paths of `get_settings_file_3ca62c` rest on AOTopsy's pseudocode of those methods.

| Address | Function | Listing |
|---|---|---|
| 0x8d831c | the PLAY button's install (closure in `_NavRailState._buildBottomSection`) | [code/launcher-1.0.12/play_button_install_3ad75c.asm](launcher-1.0.12/play_button_install_3ad75c.asm) |
| 0x8d8438 | start or stop button (closure) | [code/launcher-1.0.12/start_or_stop_3ad878.asm](launcher-1.0.12/start_or_stop_3ad878.asm) |
| 0x8d8b1c | start button press (closure in `_buildStartButton`) | [code/launcher-1.0.12/start_button_press_3adf5c.asm](launcher-1.0.12/start_button_press_3adf5c.asm) |
| 0x8d8b58 | `GameProcessManager.playGameInstall` | [code/launcher-1.0.12/play_game_install_3adf98.asm](launcher-1.0.12/play_game_install_3adf98.asm) |
| 0x80f6c0 | `GameInstallManager._saveInstalls` | [code/launcher-1.0.12/save_installs_2e4b00.asm](launcher-1.0.12/save_installs_2e4b00.asm) |
| 0x80f8c4 | `GameInstallManager._loadInstalls` | [code/launcher-1.0.12/load_installs_2e4d04.asm](launcher-1.0.12/load_installs_2e4d04.asm) |
| 0x81ce94 | default id match (closure in `_loadInstalls`) | [code/launcher-1.0.12/default_id_match_2f22d4.asm](launcher-1.0.12/default_id_match_2f22d4.asm) |
| 0x81ce80 | enabled filter (closure in `_loadInstalls`) | [code/launcher-1.0.12/enabled_filter_2f22c0.asm](launcher-1.0.12/enabled_filter_2f22c0.asm) |
| 0x8c2e3c | `GameInstallManager.get:enabledInstalls` | [code/launcher-1.0.12/enabled_installs_39827c.asm](launcher-1.0.12/enabled_installs_39827c.asm) |
| 0x81c224 | `GameInstall.fromJson` | [code/launcher-1.0.12/game_install_from_json_2f1664.asm](launcher-1.0.12/game_install_from_json_2f1664.asm) |
| 0x8f51ec | `GameInstall.getSettingsFile` | [code/launcher-1.0.12/get_settings_file_3ca62c.asm](launcher-1.0.12/get_settings_file_3ca62c.asm) |
