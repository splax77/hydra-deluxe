00ff5e90: mov    qword ptr [rsp + 0x10], rdx
00ff5e95: mov    qword ptr [rsp + 8], rcx
00ff5e9a: push   rbx
00ff5e9b: push   rsi
00ff5e9c: push   rdi
00ff5e9d: push   r12
00ff5e9f: push   r14
00ff5ea1: push   r15
00ff5ea3: sub    rsp, 0x118
00ff5eaa: movaps xmmword ptr [rsp + 0x100], xmm6
00ff5eb2: mov    r15, rdx
00ff5eb5: mov    rdi, rcx
00ff5eb8: cmp    byte ptr [rip + 0x2f1ade7], 0            ; [0x3f10ca6] (bss)
00ff5ebf: jne    0x180ff5fa4
00ff5ec5: lea    rcx, [rip + 0x2cd9f2c]                   ; [0x3ccfdf8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<ValueTuple<bool, string>>.GetResult()
00ff5ecc: call   0x182f609b0
00ff5ed1: lea    rcx, [rip + 0x2cd9fe0]                   ; [0x3ccfeb8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<ValueTuple<bool, string>>.get_IsCompleted()
00ff5ed8: call   0x182f609b0
00ff5edd: lea    rcx, [rip + 0x2ccf374]                   ; [0x3cc5258] meta:System.Threading.CancellationTokenSource_TypeInfo
00ff5ee4: call   0x182f609b0
00ff5ee9: lea    rcx, [rip + 0x2ce2460]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00ff5ef0: call   0x182f609b0
00ff5ef5: lea    rcx, [rip + 0x2cb6ca4]                   ; [0x3cacba0] meta:System.Func<UniTask<string>>_TypeInfo
00ff5efc: call   0x182f609b0
00ff5f01: lea    rcx, [rip + 0x2cf9988]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00ff5f08: call   0x182f609b0
00ff5f0d: lea    rcx, [rip + 0x2cbcd54]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00ff5f14: call   0x182f609b0
00ff5f19: lea    rcx, [rip + 0x2d00a80]                   ; [0x3cf69a0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʴʾʶʹʳʷʸˀʳʼʽ()
00ff5f20: call   0x182f609b0
00ff5f25: lea    rcx, [rip + 0x2ca23f4]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00ff5f2c: call   0x182f609b0
00ff5f31: lea    rcx, [rip + 0x2ce2368]                   ; [0x3cd82a0] metamethod:Method$Cysharp.Threading.Tasks.UniTask<ValueTuple<bool, string>>.GetAwaiter()
00ff5f38: call   0x182f609b0
00ff5f3d: lea    rcx, [rip + 0x2cb3b6c]                   ; [0x3ca9ab0] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Create<string>()
00ff5f44: call   0x182f609b0
00ff5f49: lea    rcx, [rip + 0x2cb4798]                   ; [0x3caa6e8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.WhenAny<string>()
00ff5f50: call   0x182f609b0
00ff5f55: lea    rcx, [rip + 0x2cf547c]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
00ff5f5c: call   0x182f609b0
00ff5f61: lea    rcx, [rip + 0x2cf77d8]                   ; [0x3ced740] str:'No valid main player found for leaderboard session'
00ff5f68: call   0x182f609b0
00ff5f6d: lea    rcx, [rip + 0x2cf918c]                   ; [0x3cef100] str:'Starting leaderboard session'
00ff5f74: call   0x182f609b0
00ff5f79: lea    rcx, [rip + 0x2d00650]                   ; [0x3cf65d0] str:'Successfully started leaderboard session with ID: '
00ff5f80: call   0x182f609b0
00ff5f85: lea    rcx, [rip + 0x2cb6614]                   ; [0x3cac5a0] str:'sessionToken'
00ff5f8c: call   0x182f609b0
00ff5f91: lea    rcx, [rip + 0x2cf8928]                   ; [0x3cee8c0] str:'StartSession timed out after 5 seconds'
00ff5f98: call   0x182f609b0
00ff5f9d: mov    byte ptr [rip + 0x2f1ad02], 1            ; [0x3f10ca6] (bss)
00ff5fa4: xor    r12d, r12d
00ff5fa7: mov    esi, r12d
00ff5faa: mov    dword ptr [rsp + 0x80], r12d
00ff5fb2: mov    eax, dword ptr [rdi]
00ff5fb4: mov    dword ptr [rsp + 0x160], eax
00ff5fbb: mov    r14, qword ptr [rdi + 0x18]
00ff5fbf: mov    qword ptr [rsp + 0xb0], r14
00ff5fc7: cmp    dword ptr [rsp + 0x160], r12d
00ff5fcf: je     0x180ff616a
00ff5fd5: mov    rax, qword ptr [r15 + 0x20]
00ff5fd9: test   byte ptr [rax + 0x135], 1
00ff5fe0: jne    0x180ff5fea
00ff5fe2: mov    rcx, rax
00ff5fe5: call   0x182f65750
00ff5fea: mov    rax, qword ptr [rax + 0xc0]
00ff5ff1: mov    rax, qword ptr [rax + 0x10]
00ff5ff5: test   byte ptr [rax + 0x135], 1
00ff5ffc: jne    0x180ff6006
00ff5ffe: mov    rcx, rax
00ff6001: call   0x182f65750
00ff6006: mov    rcx, rax
00ff6009: call   0x182f60c00
00ff600e: mov    rsi, rax
00ff6011: mov    rcx, qword ptr [r15 + 0x20]
00ff6015: test   byte ptr [rcx + 0x135], 1
00ff601c: jne    0x180ff6023
00ff601e: call   0x182f65750
00ff6023: xor    edx, edx
00ff6025: mov    rcx, rsi
00ff6028: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00ff602d: test   rsi, rsi
00ff6030: je     0x180ff67d0
00ff6036: mov    rdx, qword ptr [rdi + 0x18]
00ff603a: mov    qword ptr [rsi + 0x10], rdx
00ff603e: lea    rcx, [rsi + 0x10]
00ff6042: call   0x182f5fc00
00ff6047: mov    rdx, qword ptr [rdi + 0x20]
00ff604b: mov    qword ptr [rsi + 0x20], rdx
00ff604f: lea    rcx, [rsi + 0x20]
00ff6053: call   0x182f5fc00
00ff6058: mov    rdx, qword ptr [rdi + 0x28]
00ff605c: mov    qword ptr [rsi + 0x28], rdx
00ff6060: lea    rcx, [rsi + 0x28]
00ff6064: call   0x182f5fc00
00ff6069: test   r14, r14
00ff606c: je     0x180ff67cb
00ff6072: mov    rcx, qword ptr [r15 + 0x20]
00ff6076: test   byte ptr [rcx + 0x135], 1
00ff607d: jne    0x180ff6084
00ff607f: call   0x182f65750
00ff6084: mov    byte ptr [r14 + 0x28], 0
00ff6089: xor    ecx, ecx
00ff608b: call   0x1800b9db0                              ; GameManager$$ʸʳˁʸʺʳʸʶʻˁʹ
00ff6090: test   rax, rax
00ff6093: je     0x180ff67c6
00ff6099: xor    edx, edx
00ff609b: mov    rcx, rax
00ff609e: call   0x1800b5db0                              ; GameManager$$ʴʻʴʳʲʵʲʾʸʲʾ
00ff60a3: mov    rbx, rax
00ff60a6: mov    rcx, qword ptr [rip + 0x2cbcbbb]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00ff60ad: cmp    dword ptr [rcx + 0xe0], 0
00ff60b4: jne    0x180ff60bb
00ff60b6: call   0x182f60cf0
00ff60bb: xor    r8d, r8d
00ff60be: xor    edx, edx
00ff60c0: mov    rcx, rbx
00ff60c3: call   0x18287fd30                              ; UnityEngine.Object$$op_Equality
00ff60c8: mov    rcx, qword ptr [rip + 0x2ce2281]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00ff60cf: test   al, al
00ff60d1: jne    0x180ff61bf
00ff60d7: cmp    dword ptr [rcx + 0xe0], 0
00ff60de: jne    0x180ff60e5
00ff60e0: call   0x182f60cf0
00ff60e5: xor    edx, edx
00ff60e7: mov    rcx, qword ptr [rip + 0x2cf9012]         ; [0x3cef100] str:'Starting leaderboard session'
00ff60ee: call   0x18285fd00                              ; UnityEngine.Debug$$Log
00ff60f3: mov    rax, qword ptr [rip + 0x2ca2226]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00ff60fa: mov    rcx, qword ptr [rax + 0xb8]
00ff6101: mov    rax, qword ptr [rcx + 0x18]
00ff6105: test   rax, rax
00ff6108: je     0x180ff67c1
00ff610e: mov    eax, dword ptr [rax + 0x10]
00ff6111: mov    dword ptr [rsi + 0x30], eax
00ff6114: mov    rax, qword ptr [rip + 0x2ca2205]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00ff611b: mov    rcx, qword ptr [rax + 0xb8]
00ff6122: mov    rax, qword ptr [rcx + 0x20]
00ff6126: test   rax, rax
00ff6129: je     0x180ff67bb
00ff612f: mov    eax, dword ptr [rax + 0x10]
00ff6132: mov    dword ptr [rsi + 0x34], eax
00ff6135: xor    ecx, ecx
00ff6137: call   0x182887120                              ; UnityEngine.SystemInfo$$GetDeviceUniqueIdentifier
00ff613c: mov    qword ptr [rsi + 0x38], rax
00ff6140: lea    rcx, [rsi + 0x38]
00ff6144: mov    rdx, rax
00ff6147: call   0x182f5fc00
00ff614c: xor    edx, edx
00ff614e: mov    rcx, qword ptr [rip + 0x2cb644b]         ; [0x3cac5a0] str:'sessionToken'
00ff6155: call   0x1828811a0                              ; UnityEngine.PlayerPrefs$$GetString
00ff615a: mov    qword ptr [rsi + 0x18], rax
00ff615e: lea    rcx, [rsi + 0x18]
00ff6162: mov    rdx, rax
00ff6165: call   0x182f5fc00
00ff616a: mov    qword ptr [rsp + 0x40], r12
00ff616f: lea    rax, [rsp + 0x160]
00ff6177: mov    qword ptr [rsp + 0x48], rax
00ff617c: cmp    dword ptr [rsp + 0x160], 0
00ff6184: jne    0x180ff61f7
00ff6186: movups xmm0, xmmword ptr [rdi + 0x38]
00ff618a: movups xmmword ptr [rsp + 0x90], xmm0
00ff6192: movups xmm1, xmmword ptr [rdi + 0x48]
00ff6196: movups xmmword ptr [rsp + 0xa0], xmm1
00ff619e: xorps  xmm0, xmm0
00ff61a1: movups xmmword ptr [rdi + 0x38], xmm0
00ff61a5: movups xmmword ptr [rdi + 0x48], xmm0
00ff61a9: mov    dword ptr [rsp + 0x160], 0xffffffff
00ff61b4: mov    dword ptr [rdi], 0xffffffff
00ff61ba: jmp    0x180ff638c
00ff61bf: cmp    dword ptr [rcx + 0xe0], 0
00ff61c6: jne    0x180ff61cd
00ff61c8: call   0x182f60cf0
00ff61cd: xor    edx, edx
00ff61cf: mov    rcx, qword ptr [rip + 0x2cf756a]         ; [0x3ced740] str:'No valid main player found for leaderboard session'
00ff61d6: call   0x18285f400                              ; UnityEngine.Debug$$LogError
00ff61db: mov    rcx, qword ptr [r15 + 0x20]
00ff61df: test   byte ptr [rcx + 0x135], 1
00ff61e6: jne    0x180ff61ed
00ff61e8: call   0x182f65750
00ff61ed: mov    byte ptr [r14 + 0x18], 0
00ff61f2: jmp    0x180ff6764
00ff61f7: mov    rcx, qword ptr [rip + 0x2ccf05a]         ; [0x3cc5258] meta:System.Threading.CancellationTokenSource_TypeInfo
00ff61fe: call   0x182f60c00
00ff6203: mov    rbx, rax
00ff6206: xor    edx, edx
00ff6208: mov    rcx, rax
00ff620b: call   0x181bbfc90                              ; System.Threading.CancellationTokenSource$$.ctor
00ff6210: mov    qword ptr [rdi + 0x30], rbx
00ff6214: lea    rcx, [rdi + 0x30]
00ff6218: mov    rdx, rbx
00ff621b: call   0x182f5fc00
00ff6220: mov    rcx, qword ptr [rdi + 0x30]
00ff6224: test   rcx, rcx
00ff6227: je     0x180ff67ef
00ff622d: xor    edx, edx
00ff622f: call   0x181bbfe90                              ; System.Threading.CancellationTokenSource$$get_Token
00ff6234: mov    rbx, rax
00ff6237: mov    rcx, qword ptr [rip + 0x2cf519a]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
00ff623e: cmp    dword ptr [rcx + 0xe0], 0
00ff6245: jne    0x180ff624c
00ff6247: call   0x182f60cf0
00ff624c: mov    qword ptr [rsp + 0x30], r12
00ff6251: mov    byte ptr [rsp + 0x28], 0
00ff6256: mov    qword ptr [rsp + 0x20], rbx
00ff625b: mov    r9d, 8
00ff6261: mov    r8b, 1
00ff6264: mov    edx, 0x1388
00ff6269: lea    rcx, [rsp + 0x50]
00ff626e: call   0x18272e770                              ; Cysharp.Threading.Tasks.UniTask$$Delay
00ff6273: movups xmm6, xmmword ptr [rax]
00ff6276: mov    rcx, qword ptr [rip + 0x2cb6923]         ; [0x3cacba0] meta:System.Func<UniTask<string>>_TypeInfo
00ff627d: call   0x182f60c00
00ff6282: mov    rbx, rax
00ff6285: mov    rax, qword ptr [r15 + 0x20]
00ff6289: test   byte ptr [rax + 0x135], 1
00ff6290: jne    0x180ff629a
00ff6292: mov    rcx, rax
00ff6295: call   0x182f65750
00ff629a: mov    r8, qword ptr [rax + 0xc0]
00ff62a1: xor    r9d, r9d
00ff62a4: mov    r8, qword ptr [r8 + 0x30]
00ff62a8: mov    rdx, rsi
00ff62ab: mov    rcx, rbx
00ff62ae: call   0x1816fcf30                              ; System.Func<Status>$$.ctor
00ff62b3: mov    r8, qword ptr [rip + 0x2cb37f6]          ; [0x3ca9ab0] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Create<string>()
00ff62ba: mov    rdx, rbx
00ff62bd: lea    rcx, [rsp + 0x50]
00ff62c2: call   0x180535870                              ; Cysharp.Threading.Tasks.UniTask$$Create<object>
00ff62c7: movups xmm0, xmmword ptr [rsp + 0x50]
00ff62cc: movsd  xmm1, qword ptr [rsp + 0x60]
00ff62d2: movdqa xmmword ptr [rsp + 0x50], xmm6
00ff62d8: movaps xmmword ptr [rsp + 0x90], xmm0
00ff62e0: movsd  qword ptr [rsp + 0xa0], xmm1
00ff62e9: mov    r9, qword ptr [rip + 0x2cb43f8]          ; [0x3caa6e8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.WhenAny<string>()
00ff62f0: lea    r8, [rsp + 0x50]
00ff62f5: lea    rdx, [rsp + 0x90]
00ff62fd: lea    rcx, [rsp + 0xe0]
00ff6305: call   0x18054e300                              ; Cysharp.Threading.Tasks.UniTask$$WhenAny<object>
00ff630a: xorps  xmm0, xmm0
00ff630d: movups xmmword ptr [rsp + 0x50], xmm0
00ff6312: movups xmmword ptr [rsp + 0x60], xmm0
00ff6317: mov    rax, qword ptr [rip + 0x2ce1f82]         ; [0x3cd82a0] metamethod:Method$Cysharp.Threading.Tasks.UniTask<ValueTuple<bool, string>>.GetAwaiter()
00ff631e: mov    rcx, qword ptr [rax + 0x20]
00ff6322: test   byte ptr [rcx + 0x135], 1
00ff6329: jne    0x180ff6330
00ff632b: call   0x182f65750
00ff6330: movups xmm0, xmmword ptr [rsp + 0xe0]
00ff6338: movups xmmword ptr [rsp + 0x50], xmm0
00ff633d: movups xmm1, xmmword ptr [rsp + 0xf0]
00ff6345: movups xmmword ptr [rsp + 0x60], xmm1
00ff634a: xor    edx, edx
00ff634c: lea    rcx, [rsp + 0x50]
00ff6351: call   0x182f5fc00
00ff6356: movups xmm0, xmmword ptr [rsp + 0x50]
00ff635b: movups xmmword ptr [rsp + 0x90], xmm0
00ff6363: movups xmm1, xmmword ptr [rsp + 0x60]
00ff6368: movups xmmword ptr [rsp + 0xa0], xmm1
00ff6370: mov    rdx, qword ptr [rip + 0x2cd9b41]         ; [0x3ccfeb8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<ValueTuple<bool, string>>.get_IsCompleted()
00ff6377: lea    rcx, [rsp + 0x90]
00ff637f: call   0x182d6e210
00ff6384: test   al, al
00ff6386: je     0x180ff6503
00ff638c: mov    r8, qword ptr [rip + 0x2cd9a65]          ; [0x3ccfdf8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<ValueTuple<bool, string>>.GetResult()
00ff6393: lea    rdx, [rsp + 0x90]
00ff639b: lea    rcx, [rsp + 0x50]
00ff63a0: call   0x182d6e120
00ff63a5: cmp    byte ptr [rax], 0
00ff63a8: je     0x180ff64b0
00ff63ae: mov    rcx, qword ptr [rdi + 0x30]
00ff63b2: test   rcx, rcx
00ff63b5: je     0x180ff67e0
00ff63bb: mov    rbx, qword ptr [rax + 8]
00ff63bf: xor    edx, edx
00ff63c1: call   0x181bbe4d0                              ; System.Threading.CancellationTokenSource$$Cancel
00ff63c6: mov    rcx, qword ptr [rdi + 0x30]
00ff63ca: test   rcx, rcx
00ff63cd: je     0x180ff67db
00ff63d3: xor    edx, edx
00ff63d5: call   0x181bbedc0                              ; System.Threading.CancellationTokenSource$$Dispose
00ff63da: test   r14, r14
00ff63dd: je     0x180ff67d6
00ff63e3: mov    rcx, qword ptr [r15 + 0x20]
00ff63e7: test   byte ptr [rcx + 0x135], 1
00ff63ee: jne    0x180ff63f5
00ff63f0: call   0x182f65750
00ff63f5: mov    qword ptr [r14 + 0x20], rbx
00ff63f9: lea    rcx, [r14 + 0x20]
00ff63fd: mov    rdx, rbx
00ff6400: call   0x182f5fc00
00ff6405: mov    rcx, qword ptr [r15 + 0x20]
00ff6409: test   byte ptr [rcx + 0x135], 1
00ff6410: jne    0x180ff6417
00ff6412: call   0x182f65750
00ff6417: mov    byte ptr [r14 + 0x18], 1
00ff641c: mov    rcx, qword ptr [r14 + 0x58]
00ff6420: test   rcx, rcx
00ff6423: je     0x180ff642c
00ff6425: xor    edx, edx
00ff6427: call   0x181bbe4d0                              ; System.Threading.CancellationTokenSource$$Cancel
00ff642c: mov    rcx, qword ptr [r15 + 0x20]
00ff6430: test   byte ptr [rcx + 0x135], 1
00ff6437: jne    0x180ff643e
00ff6439: call   0x182f65750
00ff643e: xor    r8d, r8d
00ff6441: mov    rdx, qword ptr [r14 + 0x20]
00ff6445: mov    rcx, qword ptr [rip + 0x2d00184]         ; [0x3cf65d0] str:'Successfully started leaderboard session with ID: '
00ff644c: call   0x18197f200                              ; System.String$$Concat
00ff6451: mov    rbx, rax
00ff6454: mov    rcx, qword ptr [rip + 0x2ce1ef5]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00ff645b: cmp    dword ptr [rcx + 0xe0], 0
00ff6462: jne    0x180ff6469
00ff6464: call   0x182f60cf0
00ff6469: xor    edx, edx
00ff646b: mov    rcx, rbx
00ff646e: call   0x18285fd00                              ; UnityEngine.Debug$$Log
00ff6473: mov    rax, qword ptr [r15 + 0x20]
00ff6477: test   byte ptr [rax + 0x135], 1
00ff647e: jne    0x180ff6488
00ff6480: mov    rcx, rax
00ff6483: call   0x182f65750
00ff6488: mov    rdx, qword ptr [rax + 0xc0]
00ff648f: mov    rdx, qword ptr [rdx + 0x58]
00ff6493: mov    rcx, r14
00ff6496: call   0x180fd4950                              ; ʶʶʲʼʵˁʻʶʺʵʺ<ʻʹʻʿʿʺʸʹʽʻʻ>$$ʷʺʳʻʸʺʳʶʾʼʾ
00ff649b: mov    qword ptr [rdi + 0x30], r12
00ff649f: lea    rcx, [rdi + 0x30]
00ff64a3: xor    edx, edx
00ff64a5: call   0x182f5fc00
00ff64aa: nop    
00ff64ab: jmp    0x180ff6738
00ff64b0: mov    rcx, qword ptr [rip + 0x2ce1e99]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00ff64b7: cmp    dword ptr [rcx + 0xe0], 0
00ff64be: jne    0x180ff64c5
00ff64c0: call   0x182f60cf0
00ff64c5: xor    edx, edx
00ff64c7: mov    rcx, qword ptr [rip + 0x2cf83f2]         ; [0x3cee8c0] str:'StartSession timed out after 5 seconds'
00ff64ce: call   0x18285fb70                              ; UnityEngine.Debug$$LogWarning
00ff64d3: test   r14, r14
00ff64d6: je     0x180ff67e5
00ff64dc: mov    rcx, qword ptr [r15 + 0x20]
00ff64e0: test   byte ptr [rcx + 0x135], 1
00ff64e7: jne    0x180ff64ee
00ff64e9: call   0x182f65750
00ff64ee: mov    byte ptr [r14 + 0x18], 0
00ff64f3: lea    rcx, [rsp + 0x48]
00ff64f8: call   0x180ff12c0
00ff64fd: nop    
00ff64fe: jmp    0x180ff6764
00ff6503: mov    dword ptr [rsp + 0x160], r12d
00ff650b: mov    dword ptr [rdi], r12d
00ff650e: movups xmm0, xmmword ptr [rsp + 0x90]
00ff6516: movups xmm1, xmmword ptr [rsp + 0xa0]
00ff651e: movups xmmword ptr [rdi + 0x38], xmm0
00ff6522: movups xmmword ptr [rdi + 0x48], xmm1
00ff6526: lea    rcx, [rdi + 0x38]
00ff652a: xor    edx, edx
00ff652c: call   0x182f5fc00
00ff6531: mov    rax, qword ptr [r15 + 0x20]
00ff6535: test   byte ptr [rax + 0x135], 1
00ff653c: jne    0x180ff6546
00ff653e: mov    rcx, rax
00ff6541: call   0x182f65750
00ff6546: mov    rax, qword ptr [rax + 0xc0]
00ff654d: mov    rbx, qword ptr [rax + 0x38]
00ff6551: cmp    qword ptr [rbx + 0x38], 0
00ff6556: jne    0x180ff6573
00ff6558: lea    rcx, [rip + 0x2d10de1]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
00ff655f: call   0x182f609b0
00ff6564: cmp    qword ptr [rbx + 0x38], 0
00ff6569: jne    0x180ff6573
00ff656b: mov    rcx, rbx
00ff656e: call   0x182f657d0
00ff6573: cmp    qword ptr [rdi + 8], 0
00ff6578: jne    0x180ff65b8
00ff657a: mov    rax, qword ptr [rbx + 0x38]
00ff657e: mov    rax, qword ptr [rax + 0x10]
00ff6582: test   byte ptr [rax + 0x135], 1
00ff6589: jne    0x180ff6593
00ff658b: mov    rcx, rax
00ff658e: call   0x182f65750
00ff6593: cmp    dword ptr [rax + 0xe0], 0
00ff659a: jne    0x180ff65a4
00ff659c: mov    rcx, rax
00ff659f: call   0x182f60cf0
00ff65a4: mov    r8, qword ptr [rbx + 0x38]
00ff65a8: mov    r8, qword ptr [r8 + 8]
00ff65ac: lea    rdx, [rdi + 8]
00ff65b0: mov    rcx, rdi
00ff65b3: call   0x1810dff00                              ; Cysharp.Threading.Tasks.CompilerServices.AsyncUniTask<ʶʶʲʼʵˁʻʶʺʵʺ.ʻˀʾʲʼˀʽʶʺˁˀ<ʻʹʻʿʿʺʸʹʽʻʻ>>$$SetStateMachine
00ff65b8: mov    r8, qword ptr [rdi + 8]
00ff65bc: test   r8, r8
00ff65bf: je     0x180ff67ea
00ff65c5: xor    ecx, ecx
00ff65c7: mov    rdx, qword ptr [rip + 0x2d10d72]         ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
00ff65ce: call   0x182c44210
00ff65d3: mov    r8, qword ptr [rbx + 0x38]
00ff65d7: mov    r8, qword ptr [r8 + 0x28]
00ff65db: mov    rdx, rax
00ff65de: lea    rcx, [rsp + 0x90]
00ff65e6: call   0x182c6df30
00ff65eb: nop    
00ff65ec: lea    rcx, [rsp + 0x48]
00ff65f1: call   0x180ff12c0
00ff65f6: nop    
00ff65f7: jmp    0x180ff6775
00ff65fc: mov    rcx, qword ptr [rsp + 0x168]
00ff6604: test   rcx, rcx
00ff6607: je     0x180ff6804
00ff660d: mov    rax, qword ptr [rcx]
00ff6610: mov    rdx, qword ptr [rax + 0x1b0]
00ff6617: call   qword ptr [rax + 0x1a8]
00ff661d: mov    rbx, rax
00ff6620: test   rax, rax
00ff6623: je     0x180ff67ff
00ff6629: mov    r8, qword ptr [rax]
00ff662c: mov    rdx, qword ptr [r8 + 0x190]
00ff6633: mov    rcx, rax
00ff6636: call   qword ptr [r8 + 0x188]
00ff663d: mov    rdi, rax
00ff6640: lea    rcx, [rip + 0x2ccf779]                   ; [0x3cc5dc0] str:'Failed to start session: '
00ff6647: call   0x182f609d0
00ff664c: xor    r8d, r8d
00ff664f: mov    rdx, rdi
00ff6652: mov    rcx, rax
00ff6655: call   0x18197f200                              ; System.String$$Concat
00ff665a: mov    rdi, rax
00ff665d: lea    rcx, [rip + 0x2ce1cec]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00ff6664: call   0x182f609d0
00ff6669: cmp    dword ptr [rax + 0xe0], 0
00ff6670: jne    0x180ff667a
00ff6672: mov    rcx, rax
00ff6675: call   0x182f60cf0
00ff667a: xor    edx, edx
00ff667c: mov    rcx, rdi
00ff667f: call   0x18285f400                              ; UnityEngine.Debug$$LogError
00ff6684: xor    edx, edx
00ff6686: mov    rcx, rbx
00ff6689: call   0x181b7a2e0                              ; System.Exception$$GetType
00ff668e: test   rax, rax
00ff6691: je     0x180ff67fa
00ff6697: mov    r8, qword ptr [rax]
00ff669a: mov    rdx, qword ptr [r8 + 0x1c0]
00ff66a1: mov    rcx, rax
00ff66a4: call   qword ptr [r8 + 0x1b8]
00ff66ab: mov    rdi, rax
00ff66ae: lea    rcx, [rip + 0x2cc0f8b]                   ; [0x3cb7640] str:'Exception type: '
00ff66b5: call   0x182f609d0
00ff66ba: xor    r8d, r8d
00ff66bd: mov    rdx, rdi
00ff66c0: mov    rcx, rax
00ff66c3: call   0x18197f200                              ; System.String$$Concat
00ff66c8: xor    edx, edx
00ff66ca: mov    rcx, rax
00ff66cd: call   0x18285f400                              ; UnityEngine.Debug$$LogError
00ff66d2: lea    rcx, [rip + 0x2cdc4ff]                   ; [0x3cd2bd8] str:'Full exception: {0}'
00ff66d9: call   0x182f609d0
00ff66de: xor    r8d, r8d
00ff66e1: mov    rdx, rbx
00ff66e4: mov    rcx, rax
00ff66e7: call   0x181982590                              ; System.String$$Format
00ff66ec: xor    edx, edx
00ff66ee: mov    rcx, rax
00ff66f1: call   0x18285f400                              ; UnityEngine.Debug$$LogError
00ff66f6: mov    rbx, qword ptr [rsp + 0xb0]
00ff66fe: test   rbx, rbx
00ff6701: je     0x180ff67f5
00ff6707: mov    rax, qword ptr [rsp + 0x158]
00ff670f: mov    rcx, qword ptr [rax + 0x20]
00ff6713: test   byte ptr [rcx + 0x135], 1
00ff671a: jne    0x180ff6721
00ff671c: call   0x182f65750
00ff6721: mov    byte ptr [rbx + 0x18], 0
00ff6725: xor    r12d, r12d
00ff6728: mov    dword ptr [rsp + 0x80], r12d
00ff6730: mov    rdi, qword ptr [rsp + 0x150]
00ff6738: lea    rcx, [rsp + 0x48]
00ff673d: call   0x180ff12c0
00ff6742: jmp    0x180ff6764
00ff6744: lea    rcx, [rsp + 0x48]
00ff6749: call   0x180ff12c0
00ff674e: mov    rcx, qword ptr [rsp + 0x40]
00ff6753: test   rcx, rcx
00ff6756: jne    0x180ff680a
00ff675c: mov    rdi, qword ptr [rsp + 0x150]
00ff6764: mov    dword ptr [rdi], 0xfffffffe
00ff676a: lea    rcx, [rdi + 8]
00ff676e: xor    edx, edx
00ff6770: call   0x1800640a0
00ff6775: movaps xmm6, xmmword ptr [rsp + 0x100]
00ff677d: add    rsp, 0x118
00ff6784: pop    r15
00ff6786: pop    r14
00ff6788: pop    r12
00ff678a: pop    rdi
00ff678b: pop    rsi
00ff678c: pop    rbx
00ff678d: ret    
00ff678e: mov    rcx, qword ptr [rsp + 0x150]
00ff6796: mov    dword ptr [rcx], 0xfffffffe
00ff679c: mov    eax, dword ptr [rsp + 0x80]
00ff67a3: dec    eax
00ff67a5: movsxd rdx, eax
00ff67a8: add    rcx, 8
00ff67ac: xor    r8d, r8d
00ff67af: mov    rdx, qword ptr [rsp + rdx*8 + 0x70]
00ff67b4: call   0x180063fc0
00ff67b9: jmp    0x180ff6775
00ff67bb: call   0x182f60c50
00ff67c0: nop    
00ff67c1: call   0x182f60c50
00ff67c6: call   0x182f60c50
00ff67cb: call   0x182f60c50
00ff67d0: call   0x182f60c50
00ff67d5: nop    
00ff67d6: call   0x182f60c50
00ff67db: call   0x182f60c50
00ff67e0: call   0x182f60c50
00ff67e5: call   0x182f60c50
00ff67ea: call   0x182f60c50
00ff67ef: call   0x182f60c50
00ff67f4: nop    
00ff67f5: call   0x182f60c50
00ff67fa: call   0x182f60c50
00ff67ff: call   0x182f60c50
00ff6804: call   0x182f60c50
00ff6809: nop    
00ff680a: call   0x182f60ce0
00ff680f: int3   
00ff6810: int3   
