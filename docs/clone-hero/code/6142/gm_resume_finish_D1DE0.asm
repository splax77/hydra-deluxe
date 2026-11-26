000d1de0: mov    qword ptr [rsp + 0x10], rbx
000d1de5: mov    qword ptr [rsp + 0x20], rsi
000d1dea: mov    qword ptr [rsp + 8], rcx
000d1def: push   rdi
000d1df0: sub    rsp, 0x60
000d1df4: movaps xmmword ptr [rsp + 0x50], xmm6
000d1df9: mov    rbx, rcx
000d1dfc: cmp    byte ptr [rip + 0x3e3a3bc], 0            ; [0x3f0c1bf] (bss)
000d1e03: jne    0x1800d1e54
000d1e05: lea    rcx, [rip + 0x3bde854]                   ; [0x3cb0660] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʴʴʾʵʿʻʶʳʳʻʾ>()
000d1e0c: call   0x182f609b0
000d1e11: lea    rcx, [rip + 0x3bea040]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000d1e18: call   0x182f609b0
000d1e1d: lea    rcx, [rip + 0x3bdb1cc]                   ; [0x3cacff0] meta:System.Func<bool>_TypeInfo
000d1e24: call   0x182f609b0
000d1e29: lea    rcx, [rip + 0x3bf0700]                   ; [0x3cc2530] metamethod:Method$GameManager.ʺʵʾˁʵʿʷˁʿʲʼ()
000d1e30: call   0x182f609b0
000d1e35: lea    rcx, [rip + 0x3c1da54]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d1e3c: call   0x182f609b0
000d1e41: lea    rcx, [rip + 0x3c19590]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d1e48: call   0x182f609b0
000d1e4d: mov    byte ptr [rip + 0x3e3a36b], 1            ; [0x3f0c1bf] (bss)
000d1e54: mov    eax, dword ptr [rbx]
000d1e56: mov    rdi, qword ptr [rbx + 0x18]
000d1e5a: test   eax, eax
000d1e5c: jne    0x1800d1f40
000d1e62: movups xmm0, xmmword ptr [rbx + 0x20]
000d1e66: movaps xmmword ptr [rsp + 0x40], xmm0
000d1e6b: xorps  xmm1, xmm1
000d1e6e: movups xmmword ptr [rbx + 0x20], xmm1
000d1e72: mov    dword ptr [rbx], 0xffffffff
000d1e78: xor    edx, edx
000d1e7a: lea    rcx, [rsp + 0x40]
000d1e7f: call   0x180064250
000d1e84: mov    rax, qword ptr [rip + 0x3be9fcd]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000d1e8b: cmp    dword ptr [rax + 0xe0], 0
000d1e92: jne    0x1800d1ea3
000d1e94: mov    rcx, rax
000d1e97: call   0x182f60cf0
000d1e9c: mov    rax, qword ptr [rip + 0x3be9fb5]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000d1ea3: mov    rax, qword ptr [rax + 0xb8]
000d1eaa: mov    rcx, qword ptr [rax + 8]
000d1eae: test   rcx, rcx
000d1eb1: je     0x1800d217e
000d1eb7: xor    r8d, r8d
000d1eba: mov    dl, 1
000d1ebc: call   0x18036b440                              ; BassAudioManager$$ʽʷʲʾʷʽˁʾˁʹʷ
000d1ec1: test   rdi, rdi
000d1ec4: je     0x1800d2179
000d1eca: mov    rax, qword ptr [rdi + 0x38]
000d1ece: test   rax, rax
000d1ed1: je     0x1800d2174
000d1ed7: cmp    byte ptr [rax + 0x29], 0
000d1edb: sete   dl
000d1ede: xor    r8d, r8d
000d1ee1: mov    rcx, rax
000d1ee4: call   0x1801831d0                              ; SongBackground$$ʳʻʾʳˁʲʹʾʼʿʼ
000d1ee9: nop    
000d1eea: mov    dword ptr [rbx], 0xfffffffe
000d1ef0: cmp    byte ptr [rip + 0x3e3a0cf], 0            ; [0x3f0bfc6] (bss)
000d1ef7: jne    0x1800d1f0c
000d1ef9: lea    rcx, [rip + 0x3c35440]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d1f00: call   0x182f609b0
000d1f05: mov    byte ptr [rip + 0x3e3a0ba], 1            ; [0x3f0bfc6] (bss)
000d1f0c: cmp    qword ptr [rbx + 8], 0
000d1f11: je     0x1800d1f28
000d1f13: mov    ecx, 2
000d1f18: mov    r8, qword ptr [rbx + 8]
000d1f1c: mov    rdx, qword ptr [rip + 0x3c3541d]         ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d1f23: call   0x182c42550
000d1f28: mov    rbx, qword ptr [rsp + 0x78]
000d1f2d: mov    rsi, qword ptr [rsp + 0x88]
000d1f35: movaps xmm6, xmmword ptr [rsp + 0x50]
000d1f3a: add    rsp, 0x60
000d1f3e: pop    rdi
000d1f3f: ret    
000d1f40: test   rdi, rdi
000d1f43: je     0x1800d2183
000d1f49: mov    byte ptr [rdi + 0x90], 0
000d1f50: movsd  xmm1, qword ptr [rdi + 0x50]
000d1f55: subsd  xmm1, qword ptr [rip + 0x2f91e63]        ; [0x3063dc0] dbl=1.0 q=0x3ff0000000000000
000d1f5d: movsd  xmm0, qword ptr [rdi + 0x70]
000d1f62: comisd xmm0, xmm1
000d1f66: jb     0x1800d1fa6
000d1f68: mov    rax, qword ptr [rip + 0x3c1d921]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d1f6f: cmp    dword ptr [rax + 0xe0], 0
000d1f76: jne    0x1800d1f87
000d1f78: mov    rcx, rax
000d1f7b: call   0x182f60cf0
000d1f80: mov    rax, qword ptr [rip + 0x3c1d909]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d1f87: mov    rax, qword ptr [rax + 0xb8]
000d1f8e: mov    rcx, qword ptr [rax + 8]
000d1f92: test   rcx, rcx
000d1f95: je     0x1800d216a
000d1f9b: cmp    byte ptr [rcx + 0x72], 0
000d1f9f: jne    0x1800d1fa6
000d1fa1: jmp    0x1800d1eea
000d1fa6: mov    rcx, qword ptr [rip + 0x3bdb043]         ; [0x3cacff0] meta:System.Func<bool>_TypeInfo
000d1fad: call   0x182f60c00
000d1fb2: mov    rsi, rax
000d1fb5: xor    r9d, r9d
000d1fb8: mov    r8, qword ptr [rip + 0x3bf0571]          ; [0x3cc2530] metamethod:Method$GameManager.ʺʵʾˁʵʿʷˁʿʲʼ()
000d1fbf: mov    rdx, rdi
000d1fc2: mov    rcx, rax
000d1fc5: call   0x1808063c0                              ; Unity.Burst.BurstCompiler.BurstCompilerHelper.IsBurstEnabledDelegate$$.ctor
000d1fca: mov    rcx, qword ptr [rip + 0x3c19407]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d1fd1: cmp    dword ptr [rcx + 0xe0], 0
000d1fd8: jne    0x1800d1fdf
000d1fda: call   0x182f60cf0
000d1fdf: xor    r9d, r9d
000d1fe2: mov    qword ptr [rsp + 0x28], r9
000d1fe7: mov    byte ptr [rsp + 0x20], r9b
000d1fec: mov    r8d, 8
000d1ff2: mov    rdx, rsi
000d1ff5: lea    rcx, [rsp + 0x40]
000d1ffa: call   0x182730a40                              ; Cysharp.Threading.Tasks.UniTask$$WaitUntil
000d1fff: movups xmm0, xmmword ptr [rax]
000d2002: movaps xmmword ptr [rsp + 0x40], xmm0
000d2007: xor    edx, edx
000d2009: lea    rcx, [rsp + 0x40]
000d200e: call   0x182f5fc00
000d2013: movaps xmm6, xmmword ptr [rsp + 0x40]
000d2018: movdqa xmmword ptr [rsp + 0x40], xmm6
000d201e: cmp    byte ptr [rip + 0x3e39f9e], 0            ; [0x3f0bfc3] (bss)
000d2025: jne    0x1800d203a
000d2027: lea    rcx, [rip + 0x3c193aa]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d202e: call   0x182f609b0
000d2033: mov    byte ptr [rip + 0x3e39f89], 1            ; [0x3f0bfc3] (bss)
000d203a: mov    rcx, qword ptr [rip + 0x3c19397]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d2041: cmp    dword ptr [rcx + 0xe0], 0
000d2048: jne    0x1800d204f
000d204a: call   0x182f60cf0
000d204f: cmp    byte ptr [rip + 0x3e39f75], 0            ; [0x3f0bfcb] (bss)
000d2056: jne    0x1800d206b
000d2058: lea    rcx, [rip + 0x3c37561]                   ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d205f: call   0x182f609b0
000d2064: mov    byte ptr [rip + 0x3e39f60], 1            ; [0x3f0bfcb] (bss)
000d206b: movq   r8, xmm6
000d2070: test   r8, r8
000d2073: je     0x1800d1e78
000d2079: xor    ecx, ecx
000d207b: pextrw r9d, xmm6, 4
000d2081: mov    rdx, qword ptr [rip + 0x3c37538]         ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d2088: call   0x182c40ac0
000d208d: test   eax, eax
000d208f: jne    0x1800d1e78
000d2095: mov    dword ptr [rbx], eax
000d2097: movups xmmword ptr [rbx + 0x20], xmm6
000d209b: lea    rcx, [rbx + 0x20]
000d209f: xor    edx, edx
000d20a1: call   0x182f5fc00
000d20a6: mov    rdi, qword ptr [rip + 0x3bde5b3]         ; [0x3cb0660] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʴʴʾʵʿʻʶʳʳʻʾ>()
000d20ad: cmp    qword ptr [rdi + 0x38], 0
000d20b2: jne    0x1800d20cf
000d20b4: lea    rcx, [rip + 0x3c35285]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d20bb: call   0x182f609b0
000d20c0: cmp    qword ptr [rdi + 0x38], 0
000d20c5: jne    0x1800d20cf
000d20c7: mov    rcx, rdi
000d20ca: call   0x182f657d0
000d20cf: cmp    qword ptr [rbx + 8], 0
000d20d4: jne    0x1800d2114
000d20d6: mov    rax, qword ptr [rdi + 0x38]
000d20da: mov    rax, qword ptr [rax + 0x10]
000d20de: test   byte ptr [rax + 0x135], 1
000d20e5: jne    0x1800d20ef
000d20e7: mov    rcx, rax
000d20ea: call   0x182f65750
000d20ef: cmp    dword ptr [rax + 0xe0], 0
000d20f6: jne    0x1800d2100
000d20f8: mov    rcx, rax
000d20fb: call   0x182f60cf0
000d2100: mov    r8, qword ptr [rdi + 0x38]
000d2104: mov    r8, qword ptr [r8 + 8]
000d2108: lea    rdx, [rbx + 8]
000d210c: mov    rcx, rbx
000d210f: call   0x1810db030                              ; Cysharp.Threading.Tasks.CompilerServices.AsyncUniTask<GameManager.ʴʴʾʵʿʻʶʳʳʻʾ>$$SetStateMachine
000d2114: mov    r8, qword ptr [rbx + 8]
000d2118: test   r8, r8
000d211b: je     0x1800d216f
000d211d: xor    ecx, ecx
000d211f: mov    rdx, qword ptr [rip + 0x3c3521a]         ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d2126: call   0x182c44210
000d212b: mov    r8, qword ptr [rdi + 0x38]
000d212f: mov    r8, qword ptr [r8 + 0x28]
000d2133: mov    rdx, rax
000d2136: lea    rcx, [rsp + 0x40]
000d213b: call   0x180064310
000d2140: nop    
000d2141: jmp    0x1800d1f28
000d2146: mov    rcx, qword ptr [rsp + 0x70]
000d214b: mov    dword ptr [rcx], 0xfffffffe
000d2151: add    rcx, 8
000d2155: xor    r8d, r8d
000d2158: mov    rdx, qword ptr [rsp + 0x80]
000d2160: call   0x180063fc0
000d2165: jmp    0x1800d1f28
000d216a: call   0x182f60c50
000d216f: call   0x182f60c50
000d2174: call   0x182f60c50
000d2179: call   0x182f60c50
000d217e: call   0x182f60c50
000d2183: call   0x182f60c50
000d2188: int3   
000d2189: int3   
