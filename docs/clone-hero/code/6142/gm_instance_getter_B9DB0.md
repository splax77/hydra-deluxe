# gm_instance_getter_B9DB0.asm (build 6142, RVA `0xB9DB0`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xB9DB0 0x100` (53 lines). It is `GameManager`'s public static GameManager ʸʳˁʸʺʳʸʶʻˁʹ() (`dump.cs` lines 25413 and 25414). Our name: the instance getter. It returns the one GameManager, and looks for one in the scene when none is stored. Lines 1 to 43 are the getter, which ends at the `ret` on line 43. Lines 44 to 53 are the start of the next method, (it starts at line 44, address b9e80); they were not read.

- Lines 3 to 11: the runtime's one-time setup of the class and method records the getter uses.
- Lines 12 to 14: read the word at +0x0 of `GameManager`'s statics (the class record's +0xB8, then its first word) into rbx.
- Lines 15 to 24: call Unity's `op_Equality` on that word and null. It is true when the word is null, and also when it holds a destroyed object. When it is false, jump to line 38.
- Lines 25 to 37: otherwise call Unity's `FindObjectOfType<GameManager>`, store the result in the statics' first word (line 33) and run the runtime's write barrier on it (line 37).
- Lines 38 to 43: read the statics' first word again and return it.

So a caller gets the stored GameManager when it is alive, and otherwise the scene's first GameManager, which is also stored. If the scene has none, the word is stored as null and the getter returns null.

What this note does not show: whether anything fills the statics' word before the first call. IN-100 says what was and was not searched for that.
