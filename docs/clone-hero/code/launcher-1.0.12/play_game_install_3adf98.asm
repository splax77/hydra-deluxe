0x8d8b58: PUSH RBP
0x8d8b59: MOV RBP, RSP
0x8d8b5c: SUB RSP, 0xe0
0x8d8b63: MOV RAX, [R14+0x80]
0x8d8b6a: MOV [RBP-0x8], RAX
0x8d8b6e: MOV [RBP+0xffffff60], RDI
0x8d8b75: MOV [RBP+0xffffff58], RSI
0x8d8b7c: MOV RAX, [R10+0x1f]
0x8d8b80: SUB RAX, 0x4
0x8d8b84: CMP RAX, 0x2
0x8d8b88: JL .+13  ; -> 0x8d8b9b
0x8d8b8e: MOV RCX, [RBP+4*RAX+0x8]
0x8d8b93: MOV RAX, RCX
0x8d8b96: JMP .+7  ; -> 0x8d8ba2
0x8d8b9b: MOV RAX, [R15+0x7a17]
0x8d8ba2: MOV [RBP+0xffffff68], RAX
0x8d8ba9: CMP RSP, [R14+0x48]
0x8d8bad: JBE .+641  ; -> 0x8d8e34
0x8d8bb3: MOV R10L, 0x2
0x8d8bb9: CALL .+1891630  ; -> AllocateContext
0x8d8bbe: MOV RCX, RAX
0x8d8bc1: MOV RDI, [RBP+0xffffff60]
0x8d8bc8: MOV [RBP+0xffffff50], RCX
0x8d8bcf: MOV [RCX+0x17], RDI
0x8d8bd3: MOV RAX, [RBP+0xffffff58]
0x8d8bda: MOV [RCX+0x1f], RAX
0x8d8bde: MOV RAX, [R15+0x11f7]
0x8d8be5: CALL .-3733954  ; -> InitAsync
0x8d8bea: MOV RAX, [RBP+0xffffff60]
0x8d8bf1: MOV RDX, [RBP+0xffffff50]
0x8d8bf8: MOV RCX, [RDX+0x1f]
0x8d8bfc: MOV RDI, [RCX+0x17]
0x8d8c00: MOV RSI, [RBP+0xffffff68]
0x8d8c07: CALL .+2212  ; -> Process.start_3ae8f0
0x8d8c0c: MOV RCX, RAX
0x8d8c0f: MOV [RBP+0xffffff58], RCX
0x8d8c16: CALL .-3734579  ; -> Await
0x8d8c1b: MOV RSP, RBP
0x8d8c1e: POP RBP
0x8d8c1f: RET
0x8d8c20: MOV RDI, [RBP+0xffffff60]
0x8d8c27: MOV [RBP+0xffffff40], RAX
0x8d8c2e: MOV RCX, [RDI+0xf]
0x8d8c32: MOV [RBP+0xffffff48], RCX
0x8d8c39: MOV RBX, [RCX+0x2f]
0x8d8c3d: MOV [RBP+0xffffff58], RBX
0x8d8c44: MOV RDX, [R15+0x1a817]
0x8d8c4b: CALL .-3711444  ; -> new _Set@3099033_23ebc
0x8d8c50: MOV RCX, RAX
0x8d8c53: MOV RAX, [R15+0xc8f]
0x8d8c5a: MOV [RBP+0xffffff38], RCX
0x8d8c61: MOV [RCX+0x2f], RAX
0x8d8c65: MOV [RCX+0xf], 0x0
0x8d8c6d: MOV RAX, [R15+0xc97]
0x8d8c74: MOV [RCX+0x17], RAX
0x8d8c78: MOV [RCX+0x1f], 0x0
0x8d8c80: MOV [RCX+0x27], 0x0
0x8d8c88: MOV RDX, [R15+0x3917]
0x8d8c8f: CALL .-3423068  ; -> new MapEntry_6a578
0x8d8c94: MOV RDX, [RBP+0xffffff50]
0x8d8c9b: MOV RCX, [RDX+0x1f]
0x8d8c9f: MOV RBX, [RCX+0x7]
0x8d8ca3: MOV [RAX+0xf], RBX
0x8d8ca7: MOV RCX, [RBP+0xffffff40]
0x8d8cae: MOV [RAX+0x17], RCX
0x8d8cb2: MOV RDI, [RBP+0xffffff38]
0x8d8cb9: MOV RSI, RAX
0x8d8cbc: CALL .+846815  ; -> __Set&_HashVMBase&SetMixin&_HashBase&_OperatorEqualsAndHashCode&_LinkedHashSetMixin@3099033.add_47cce0
0x8d8cc1: MOV RDI, [RBP+0xffffff58]
0x8d8cc8: MOV RSI, [RBP+0xffffff38]
0x8d8ccf: CALL .-3073024  ; -> __Map&_HashVMBase&MapMixin@3099033.addEntries_bfd14
0x8d8cd4: MOV RSI, [RBP+0xffffff58]
0x8d8cdb: MOV RDI, [R15+0x3917]
0x8d8ce2: CALL .-3088231  ; -> new LinkedHashMap.from_bc1c0
0x8d8ce7: MOV RDI, [RBP+0xffffff48]
0x8d8cee: MOV RSI, RAX
0x8d8cf1: MOV [RBP+0xffffff48], RAX
0x8d8cf8: CALL .-3614649  ; -> ValueNotifier.set:value_3b984
0x8d8cfd: MOV RDI, [RBP+0xffffff40]
0x8d8d04: CALL .+1871  ; -> _ProcessImpl@16069316.get:exitCode_3ae898
0x8d8d09: MOV RDX, [RBP+0xffffff50]
0x8d8d10: MOV RBX, [R15+0x1a81f]
0x8d8d17: MOV [RBP+0xffffff48], RAX
0x8d8d1e: CALL .+1892129  ; -> AllocateClosure
0x8d8d23: MOV R11, [R15+0x12cf]
0x8d8d2a: MOV [RSP+Reg(0)+0x10], R11
0x8d8d2f: MOV R11, [RBP+0xffffff48]
0x8d8d36: MOV [RSP+Reg(0)+0x8], R11
0x8d8d3b: MOV [RSP+Reg(0)], RAX
0x8d8d3f: MOV R10, [R15+0x3f]
0x8d8d43: CALL .+1559348  ; -> _Future@5048458.then_52acbc
0x8d8d48: MOV RAX, [RBP+0xffffff60]
0x8d8d4f: MOV RDI, [RAX+0x7]
0x8d8d53: MOV RCX, [RBP+0xffffff50]
0x8d8d5a: MOV RDX, [RCX+0x1f]
0x8d8d5e: MOV RSI, [RDX+0x7]
0x8d8d62: CALL .+1045  ; -> GameInstallManager.updateLastPlayedDate_3ae5bc
0x8d8d67: MOV RAX, [R14+0x70]
0x8d8d6b: MOV RAX, [RAX+0x16d0]
0x8d8d72: CMP RAX, [R14+0x88]
0x8d8d79: JNE .+12  ; -> 0x8d8d8b
0x8d8d7f: MOV RDX, [R15+0x3657]
0x8d8d86: CALL .+1888521  ; -> InitLateFinalStaticField
0x8d8d8b: MOV R11, [R15+0x36bf]
0x8d8d92: MOV [RSP+Reg(0)+0x8], R11
0x8d8d97: MOV [RSP+Reg(0)], RAX
0x8d8d9b: MOV R10, [R15+0x98f]
0x8d8da2: CALL .-775791  ; -> _GetItImplementation@658396718.call_2f0b78
0x8d8da7: MOV RDI, [RAX+0x7]
0x8d8dab: CMP RDI, [R14+0x88]
0x8d8db2: JE .+136  ; -> 0x8d8e40
0x8d8db8: MOV RSI, [R15+0x16347]
0x8d8dbf: CALL .-747296  ; -> SharedPreferences.getBool_2f7ae4
0x8d8dc4: CMP RAX, [R14+0x80]
0x8d8dcb: JE .+87  ; -> 0x8d8e28
0x8d8dd1: TEST AL, 0x10
0x8d8dd3: JNE .+79  ; -> 0x8d8e28
0x8d8dd9: MOV RAX, [R14+0x70]
0x8d8ddd: MOV RAX, [RAX+0x15e8]
0x8d8de4: CMP RAX, [R14+0x88]
0x8d8deb: JNE .+12  ; -> 0x8d8dfd
0x8d8df1: MOV RDX, [R15+0x266f]
0x8d8df8: CALL .+1888407  ; -> InitLateFinalStaticField
0x8d8dfd: MOV RDI, RAX
0x8d8e00: CALL .+759  ; -> WindowManager.minimize_3ae53c
0x8d8e05: JMP .+30  ; -> 0x8d8e28
0x8d8e0a: LEA RSP, [RBP+0xffffff20]
0x8d8e11: MOV RCX, [RBP+0xffffff50]
0x8d8e18: MOV RSI, [RCX+0x1f]
0x8d8e1c: MOV RDI, [RBP+0xffffff60]
0x8d8e23: CALL .+128  ; -> GameProcessManager.stopGameInstall_3ae2e8
0x8d8e28: MOV RAX, [R14+0x80]
0x8d8e2f: JMP .-3735784  ; -> ReturnAsyncNotFuture
0x8d8e34: CALL [R14+0x238]
0x8d8e3b: JMP .-653  ; -> 0x8d8bb3
0x8d8e40: MOV RSI, [R15+0xfe2f]
0x8d8e47: CALL .+1897548  ; -> LateInitializationErrorSharedWithoutFPURegs
