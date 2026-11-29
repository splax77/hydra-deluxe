# net_int_compare_90610.asm  (build 6142, RVA 0x90610, a method of class #374 with a scrambled name)
Made with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) on 2026-11-08, session 77057df2 (task CH-UNK-W2c). Method start per dump.cs line 22188.
Lines 1-4: return true when the int at +0xC0 equals the int at +0xC8. dump.cs lines 22150 and 22154 name both as compiler-made backing fields of int properties, with scrambled names. What the two ints mean was not traced.
