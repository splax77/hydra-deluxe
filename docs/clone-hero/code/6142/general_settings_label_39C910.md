# general_settings_label_39C910: the General settings menu's label-to-setting lookup (build 6142)

Listing: `general_settings_label_39C910.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 39c910 800` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), from the method's first instruction to its last `int3`.

Plain version: the General settings menu hands this method a row's label and gets back the setting that row changes. The row labelled "AutoSave Results Screenshot" changes the setting kept at the settings class's static +0x130, which is the `auto_screenshot` setting.

The method is `GeneralSettingsMenu`'s override at RVA 0x39C910, a protected override (`dump.cs` line 17694): it takes one string and returns a setting object of class #8308. Lines 2 to 51 are the first-call setup that loads the label strings; line 25 is the "AutoSave Results Screenshot" one. Line 55 hashes the label and lines 56 onward branch on the hash. Lines 338 to 353 are the branch for this label: line 338 compares the hash, lines 340 to 345 check the label really is "AutoSave Results Screenshot" with `String.op_Equality`, and lines 346 to 349 return the settings class's (#193) static at +0x130.

The settings loader builds the `auto_screenshot` setting into that same static +0x130 (`settings_load_374D50.asm` lines 2131 to 2141). A byte scan of il2cpp and .text for the label's string slot finds it in three `GeneralSettingsMenu` methods (this one, `0x39BC30` and `0x39CFE0`) and in methods of `BuildHyperlink` (`0x2AACC0`, `0x2AB160`) and `CliGameLauncher` (`0x3978E0`), which were not read. `0x39BC30` (read with chdis on 2026-11-26, not kept) matches the label the same way and reads the same static +0x130.
