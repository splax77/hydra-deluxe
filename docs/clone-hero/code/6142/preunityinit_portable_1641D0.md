# preunityinit_portable_1641D0 (build 6142, RVA `0x1641D0`, GameInit.PreUnityInit; its first 0x1D0 bytes)

Listing: `preunityinit_portable_1641D0.asm` beside this file, made 2026-12-20 (session 3be0cc46) with `ch_facts dis 0x1641D0 0x1D0`. It holds the method's start only, up to just after the store of the portable switch; the method goes on past it. GameInit is TypeDefIndex 708 (dump.cs line 38589), and PreUnityInit is its method at dump.cs line 38598.

Plain version: on Windows, the game is a portable copy when there is no file named `.fullInstall` in its install folder.

Line 43 asks Application.platform, and lines 44 and 45 skip the test unless it is 2, which Unity's RuntimePlatform names WindowsPlayer (dump.cs line 687472). Line 62 takes Application.dataPath, line 65 its parent with Directory.GetParent, and line 71 that folder's full name. Lines 77 to 80 join it with '.fullInstall', and line 83 asks File.Exists. Line 85 keeps the answer, line 91 turns it over, and line 92 stores it in GlobalVariables.isPortable (static +0x10). So isPortable is true exactly when the file is missing.

A byte scan of `GameAssembly.dll` for one-byte stores to +0x10 within 48 bytes of a GlobalVariables load found this store and one more, at `0x1647F9` in another GameInit method (`0x164710`), which runs the same File.Exists test on '.fullInstall' and stores the turned-over answer the same way (read with `ch_facts dis 0x164710`, not kept as a listing); what calls that method was not read. On this machine all three game copies under `C:\Clone Hero` hold an empty `.fullInstall` file.
