000d2190: mov    qword ptr [rsp + 8], rcx
000d2195: push   rbx
000d2196: push   rsi
000d2197: push   rdi
000d2198: push   r14
000d219a: push   r15
000d219c: sub    rsp, 0x90
000d21a3: movaps xmmword ptr [rsp + 0x80], xmm6
000d21ab: mov    rdi, rcx
000d21ae: mov    qword ptr [rsp + 0x20], rcx
000d21b3: cmp    byte ptr [rip + 0x3e3a007], 0            ; [0x3f0c1c1] (bss)
000d21ba: jne    0x1800d22cf
000d21c0: lea    rcx, [rip + 0x3c31869]                   ; [0x3d03a30] meta:System.Action<ControllerStatusChangedEventArgs>_TypeInfo
000d21c7: call   0x182f609b0
000d21cc: lea    rcx, [rip + 0x3be099d]                   ; [0x3cb2b70] meta:System.Action_TypeInfo
000d21d3: call   0x182f609b0
000d21d8: lea    rcx, [rip + 0x3be4909]                   ; [0x3cb6ae8] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<YieldAwaitable.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d21df: call   0x182f609b0
000d21e4: lea    rcx, [rip + 0x3be3fad]                   ; [0x3cb6198] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter<bool>, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d21eb: call   0x182f609b0
000d21f0: lea    rcx, [rip + 0x3be4781]                   ; [0x3cb6978] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d21f7: call   0x182f609b0
000d21fc: lea    rcx, [rip + 0x3bfe4f5]                   ; [0x3cd06f8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<bool>.GetResult()
000d2203: call   0x182f609b0
000d2208: lea    rcx, [rip + 0x3bfe5a9]                   ; [0x3cd07b8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<bool>.get_IsCompleted()
000d220f: call   0x182f609b0
000d2214: lea    rcx, [rip + 0x3bf15fd]                   ; [0x3cc3818] meta:CHNetManager_TypeInfo
000d221b: call   0x182f609b0
000d2220: lea    rcx, [rip + 0x3c051c1]                   ; [0x3cd73e8] metamethod:Method$UnityEngine.Component.GetComponent<NoteAnimator>()
000d2227: call   0x182f609b0
000d222c: lea    rcx, [rip + 0x3bd89f5]                   ; [0x3caac28] metamethod:Method$Cysharp.Threading.Tasks.EnumeratorAsyncExtensions.GetAwaiter<IEnumerator>()
000d2233: call   0x182f609b0
000d2238: lea    rcx, [rip + 0x3c15e69]                   ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
000d223f: call   0x182f609b0
000d2244: lea    rcx, [rip + 0x3bf00a5]                   ; [0x3cc22f0] metamethod:Method$GameManager.ʲʷʹʸˀʴʾʿʵʻʽ()
000d224b: call   0x182f609b0
000d2250: lea    rcx, [rip + 0x3bf0159]                   ; [0x3cc23b0] metamethod:Method$GameManager.ʶʿʳʲʵʻʾʶʴˁʲ()
000d2257: call   0x182f609b0
000d225c: lea    rcx, [rip + 0x3c1d62d]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2263: call   0x182f609b0
000d2268: lea    rcx, [rip + 0x3be09f9]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000d226f: call   0x182f609b0
000d2274: lea    rcx, [rip + 0x3beddad]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
000d227b: call   0x182f609b0
000d2280: lea    rcx, [rip + 0x3bf6799]                   ; [0x3cc8a20] meta:SLInputManager_TypeInfo
000d2287: call   0x182f609b0
000d228c: lea    rcx, [rip + 0x3c3cdb5]                   ; [0x3d0f048] meta:ʳʷʴʾʾˁʾʻʲʹʺ_TypeInfo
000d2293: call   0x182f609b0
000d2298: lea    rcx, [rip + 0x3bc6081]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
000d229f: call   0x182f609b0
000d22a4: lea    rcx, [rip + 0x3c06bf5]                   ; [0x3cd8ea0] metamethod:Method$Cysharp.Threading.Tasks.UniTask<bool>.GetAwaiter()
000d22ab: call   0x182f609b0
000d22b0: lea    rcx, [rip + 0x3c19121]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d22b7: call   0x182f609b0
000d22bc: lea    rcx, [rip + 0x3bf976d]                   ; [0x3ccba30] str:'Main Menu'
000d22c3: call   0x182f609b0
000d22c8: mov    byte ptr [rip + 0x3e39ef2], 1            ; [0x3f0c1c1] (bss)
000d22cf: xorps  xmm0, xmm0
000d22d2: movups xmmword ptr [rsp + 0x50], xmm0
000d22d7: xor    r15d, r15d
000d22da: mov    dword ptr [rsp + 0xd0], r15d
000d22e2: mov    dword ptr [rsp + 0xd8], r15d
000d22ea: movups xmmword ptr [rsp + 0x40], xmm0
000d22ef: mov    dword ptr [rsp + 0x68], r15d
000d22f4: mov    ecx, dword ptr [rdi]
000d22f6: mov    rbx, qword ptr [rdi + 0x28]
000d22fa: test   ecx, ecx
000d22fc: je     0x1800d2529
000d2302: sub    ecx, 1
000d2305: je     0x1800d250f
000d230b: cmp    ecx, 1
000d230e: je     0x1800d24f2
000d2314: test   rbx, rbx
000d2317: je     0x1800d2bf1
000d231d: mov    byte ptr [rbx + 0x90], 1
000d2324: mov    rcx, qword ptr [rip + 0x3c31705]         ; [0x3d03a30] meta:System.Action<ControllerStatusChangedEventArgs>_TypeInfo
000d232b: call   0x182f60c00
000d2330: mov    rsi, rax
000d2333: xor    r9d, r9d
000d2336: mov    r8, qword ptr [rip + 0x3bf0073]          ; [0x3cc23b0] metamethod:Method$GameManager.ʶʿʳʲʵʻʾʶʴˁʲ()
000d233d: mov    rdx, rbx
000d2340: mov    rcx, rax
000d2343: call   0x18170c500                              ; UnityEngine.Windows.WebCam.VideoCapture.OnVideoCaptureResourceCreatedCallback$$.ctor
000d2348: mov    rcx, qword ptr [rip + 0x3bedcd9]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
000d234f: cmp    dword ptr [rcx + 0xe0], r15d
000d2356: jne    0x1800d235d
000d2358: call   0x182f60cf0
000d235d: xor    edx, edx
000d235f: mov    rcx, rsi
000d2362: call   0x181f700d0                              ; Rewired.ReInput$$add_ControllerPreDisconnectEvent
000d2367: mov    rax, qword ptr [rip + 0x3bf66b2]         ; [0x3cc8a20] meta:SLInputManager_TypeInfo
000d236e: mov    rcx, qword ptr [rax + 0xb8]
000d2375: mov    r14, qword ptr [rcx]
000d2378: mov    rcx, qword ptr [rip + 0x3be07f1]         ; [0x3cb2b70] meta:System.Action_TypeInfo
000d237f: call   0x182f60c00
000d2384: mov    rsi, rax
000d2387: xor    r9d, r9d
000d238a: mov    r8, qword ptr [rip + 0x3beff5f]          ; [0x3cc22f0] metamethod:Method$GameManager.ʲʷʹʸˀʴʾʿʵʻʽ()
000d2391: mov    rdx, rbx
000d2394: mov    rcx, rax
000d2397: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
000d239c: xor    r8d, r8d
000d239f: mov    rdx, rsi
000d23a2: mov    rcx, r14
000d23a5: call   0x181ba6e40                              ; System.Delegate$$Combine
000d23aa: mov    r8, rax
000d23ad: mov    rdx, r15
000d23b0: test   rax, rax
000d23b3: jne    0x1800d23c8
000d23b5: mov    rax, qword ptr [rip + 0x3bf6664]         ; [0x3cc8a20] meta:SLInputManager_TypeInfo
000d23bc: mov    rcx, qword ptr [rax + 0xb8]
000d23c3: mov    qword ptr [rcx], r15
000d23c6: jmp    0x1800d240a
000d23c8: mov    rax, qword ptr [rip + 0x3be07a1]         ; [0x3cb2b70] meta:System.Action_TypeInfo
000d23cf: cmp    qword ptr [r8], rax
000d23d2: cmove  rdx, r8
000d23d6: test   rdx, rdx
000d23d9: je     0x1800d2be6
000d23df: mov    rax, qword ptr [rip + 0x3bf663a]         ; [0x3cc8a20] meta:SLInputManager_TypeInfo
000d23e6: mov    rcx, qword ptr [rax + 0xb8]
000d23ed: mov    qword ptr [rcx], rdx
000d23f0: mov    rax, qword ptr [rip + 0x3be0779]         ; [0x3cb2b70] meta:System.Action_TypeInfo
000d23f7: mov    rdx, r15
000d23fa: cmp    qword ptr [r8], rax
000d23fd: cmove  rdx, r8
000d2401: test   rdx, rdx
000d2404: je     0x1800d2bdb
000d240a: mov    rcx, qword ptr [rip + 0x3bf660f]         ; [0x3cc8a20] meta:SLInputManager_TypeInfo
000d2411: mov    rcx, qword ptr [rcx + 0xb8]
000d2418: call   0x182f5fc00
000d241d: xor    edx, edx
000d241f: mov    rcx, rbx
000d2422: call   0x1800bf3a0                              ; GameManager$$ʾʳʸʴʻʳʾʴʺˀʺ
000d2427: mov    r8, qword ptr [rip + 0x3bd87fa]          ; [0x3caac28] metamethod:Method$Cysharp.Threading.Tasks.EnumeratorAsyncExtensions.GetAwaiter<IEnumerator>()
000d242e: mov    rdx, rax
000d2431: lea    rcx, [rsp + 0x70]
000d2436: call   0x18048fd30                              ; Cysharp.Threading.Tasks.EnumeratorAsyncExtensions$$GetAwaiter<object>
000d243b: movaps xmm0, xmmword ptr [rsp + 0x70]
000d2440: movdqa xmmword ptr [rsp + 0x50], xmm0
000d2446: cmp    byte ptr [rip + 0x3e39b76], 0            ; [0x3f0bfc3] (bss)
000d244d: jne    0x1800d2462
000d244f: lea    rcx, [rip + 0x3c18f82]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d2456: call   0x182f609b0
000d245b: mov    byte ptr [rip + 0x3e39b61], 1            ; [0x3f0bfc3] (bss)
000d2462: mov    rcx, qword ptr [rip + 0x3c18f6f]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d2469: cmp    dword ptr [rcx + 0xe0], 0
000d2470: jne    0x1800d2477
000d2472: call   0x182f60cf0
000d2477: cmp    byte ptr [rip + 0x3e39b4d], 0            ; [0x3f0bfcb] (bss)
000d247e: jne    0x1800d2493
000d2480: lea    rcx, [rip + 0x3c37139]                   ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d2487: call   0x182f609b0
000d248c: mov    byte ptr [rip + 0x3e39b38], 1            ; [0x3f0bfcb] (bss)
000d2493: mov    r8, qword ptr [rsp + 0x50]
000d2498: test   r8, r8
000d249b: je     0x1800d253f
000d24a1: xor    ecx, ecx
000d24a3: movzx  r9d, word ptr [rsp + 0x58]
000d24a9: mov    rdx, qword ptr [rip + 0x3c37110]         ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d24b0: call   0x182c40ac0
000d24b5: test   eax, eax
000d24b7: jne    0x1800d253f
000d24bd: mov    dword ptr [rdi], r15d
000d24c0: movaps xmm0, xmmword ptr [rsp + 0x50]
000d24c5: movups xmmword ptr [rdi + 0x30], xmm0
000d24c9: lea    rcx, [rdi + 0x30]
000d24cd: xor    edx, edx
000d24cf: call   0x182f5fc00
000d24d4: lea    rcx, [rdi + 8]
000d24d8: mov    r9, qword ptr [rip + 0x3be4499]          ; [0x3cb6978] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d24df: mov    r8, rdi
000d24e2: lea    rdx, [rsp + 0x50]
000d24e7: call   0x18045a890                              ; System.Runtime.CompilerServices.AsyncVoidMethodBuilder$$AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>
000d24ec: nop    
000d24ed: jmp    0x1800d2b95
000d24f2: movups xmm1, xmmword ptr [rdi + 0x48]
000d24f6: movaps xmmword ptr [rsp + 0x40], xmm1
000d24fb: movups xmmword ptr [rdi + 0x48], xmm0
000d24ff: mov    dword ptr [rdi], 0xffffffff
000d2505: movq   rsi, xmm1
000d250a: jmp    0x1800d27ef
000d250f: mov    eax, dword ptr [rdi + 0x40]
000d2512: mov    dword ptr [rsp + 0xd0], eax
000d2519: xor    eax, eax
000d251b: mov    dword ptr [rdi + 0x40], eax
000d251e: mov    dword ptr [rdi], 0xffffffff
000d2524: jmp    0x1800d25ba
000d2529: movups xmm0, xmmword ptr [rdi + 0x30]
000d252d: movups xmmword ptr [rsp + 0x50], xmm0
000d2532: xorps  xmm1, xmm1
000d2535: movups xmmword ptr [rdi + 0x30], xmm1
000d2539: mov    dword ptr [rdi], 0xffffffff
000d253f: xor    edx, edx
000d2541: lea    rcx, [rsp + 0x50]
000d2546: call   0x180064250
000d254b: test   rbx, rbx
000d254e: je     0x1800d2c5a
000d2554: cmp    byte ptr [rbx + 0xc1], 0
000d255b: jne    0x1800d25fc
000d2561: cmp    byte ptr [rbx + 0xc2], 0
000d2568: jne    0x1800d25fc
000d256e: mov    rcx, qword ptr [rip + 0x3c18e63]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d2575: cmp    dword ptr [rcx + 0xe0], 0
000d257c: jne    0x1800d2583
000d257e: call   0x182f60cf0
000d2583: xor    ecx, ecx
000d2585: call   0x180102030                              ; System.Runtime.CompilerServices.Unsafe$$SizeOf<ulong>
000d258a: mov    dword ptr [rsp + 0xd8], eax
000d2591: xor    edx, edx
000d2593: lea    rcx, [rsp + 0xd8]
000d259b: call   0x180153bd0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<uint>
000d25a0: mov    dword ptr [rsp + 0xd0], eax
000d25a7: xor    edx, edx
000d25a9: lea    rcx, [rsp + 0xd0]
000d25b1: call   0x180006d40                              ; System.Threading.Channels.ChannelWriter<__Il2CppFullySharedGenericType>$$TryComplete
000d25b6: test   al, al
000d25b8: je     0x1800d25cb
000d25ba: xor    edx, edx
000d25bc: lea    rcx, [rsp + 0xd0]
000d25c4: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
000d25c9: jmp    0x1800d254b
000d25cb: mov    dword ptr [rdi], 1
000d25d1: mov    eax, dword ptr [rsp + 0xd0]
000d25d8: mov    dword ptr [rdi + 0x40], eax
000d25db: lea    rcx, [rdi + 8]
000d25df: mov    r9, qword ptr [rip + 0x3be4502]          ; [0x3cb6ae8] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<YieldAwaitable.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d25e6: mov    r8, rdi
000d25e9: lea    rdx, [rsp + 0xd0]
000d25f1: call   0x18045a210                              ; System.Runtime.CompilerServices.AsyncVoidMethodBuilder$$AwaitUnsafeOnCompleted<YieldAwaitable.Awaiter, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>
000d25f6: nop    
000d25f7: jmp    0x1800d2b95
000d25fc: mov    rax, qword ptr [rip + 0x3c1d28d]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2603: cmp    dword ptr [rax + 0xe0], 0
000d260a: jne    0x1800d261b
000d260c: mov    rcx, rax
000d260f: call   0x182f60cf0
000d2614: mov    rax, qword ptr [rip + 0x3c1d275]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d261b: mov    rax, qword ptr [rax + 0xb8]
000d2622: mov    rax, qword ptr [rax + 8]
000d2626: test   rax, rax
000d2629: je     0x1800d2c55
000d262f: mov    rax, qword ptr [rax + 0x30]
000d2633: test   rax, rax
000d2636: je     0x1800d2c50
000d263c: mov    byte ptr [rax + 0x50], 0
000d2640: cmp    byte ptr [rbx + 0xc2], 0
000d2647: jne    0x1800d2add
000d264d: mov    rcx, qword ptr [rip + 0x3c1d23c]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2654: cmp    dword ptr [rcx + 0xe0], 0
000d265b: jne    0x1800d2669
000d265d: call   0x182f60cf0
000d2662: mov    rcx, qword ptr [rip + 0x3c1d227]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2669: mov    rax, qword ptr [rcx + 0xb8]
000d2670: mov    rdx, qword ptr [rax + 8]
000d2674: test   rdx, rdx
000d2677: je     0x1800d2c37
000d267d: cmp    byte ptr [rdx + 0x72], 0
000d2681: jne    0x1800d28b6
000d2687: cmp    dword ptr [rcx + 0xe0], 0
000d268e: jne    0x1800d269c
000d2690: call   0x182f60cf0
000d2695: mov    rcx, qword ptr [rip + 0x3c1d1f4]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d269c: mov    rax, qword ptr [rcx + 0xb8]
000d26a3: mov    rcx, qword ptr [rax + 8]
000d26a7: test   rcx, rcx
000d26aa: je     0x1800d2bfb
000d26b0: xor    edx, edx
000d26b2: call   0x180235a40                              ; GlobalVariables$$ʺʳʾʶʿʳʻˁʶˁʿ
000d26b7: test   al, al
000d26b9: jne    0x1800d28b6
000d26bf: xor    ecx, ecx
000d26c1: call   0x180139ad0                              ; LeaderboardsOnlineManager$$ʿʲʳˀʶʿʷʻʵˀʳ
000d26c6: test   al, al
000d26c8: je     0x1800d28b6
000d26ce: xor    ecx, ecx
000d26d0: call   0x1801398b0                              ; LeaderboardsOnlineManager$$ʽʵʳʸʵʹʵʳˁʼʼ
000d26d5: test   al, al
000d26d7: je     0x1800d28b6
000d26dd: xor    r8d, r8d
000d26e0: mov    rdx, rbx
000d26e3: lea    rcx, [rsp + 0x70]
000d26e8: call   0x1800c0170                              ; GameManager$$ʿˁʵʹˁʹʸʵʸʴʳ
000d26ed: movups xmm6, xmmword ptr [rax]
000d26f0: xorps  xmm0, xmm0
000d26f3: movups xmmword ptr [rsp + 0x70], xmm0
000d26f8: mov    rax, qword ptr [rip + 0x3c067a1]         ; [0x3cd8ea0] metamethod:Method$Cysharp.Threading.Tasks.UniTask<bool>.GetAwaiter()
000d26ff: mov    rcx, qword ptr [rax + 0x20]
000d2703: test   byte ptr [rcx + 0x135], 1
000d270a: jne    0x1800d2711
000d270c: call   0x182f65750
000d2711: movdqa xmmword ptr [rsp + 0x70], xmm6
000d2717: xor    edx, edx
000d2719: lea    rcx, [rsp + 0x70]
000d271e: call   0x182f5fc00
000d2723: movaps xmm0, xmmword ptr [rsp + 0x70]
000d2728: movdqa xmmword ptr [rsp + 0x40], xmm0
000d272e: mov    rax, qword ptr [rip + 0x3bfe083]         ; [0x3cd07b8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<bool>.get_IsCompleted()
000d2735: mov    rax, qword ptr [rax + 0x20]
000d2739: test   byte ptr [rax + 0x135], 1
000d2740: jne    0x1800d274a
000d2742: mov    rcx, rax
000d2745: call   0x182f65750
000d274a: mov    rsi, qword ptr [rsp + 0x40]
000d274f: test   rsi, rsi
000d2752: je     0x1800d289d
000d2758: movzx  r14d, word ptr [rsp + 0x4a]
000d275e: mov    rax, qword ptr [rax + 0xc0]
000d2765: mov    rcx, qword ptr [rax + 0x18]
000d2769: mov    rax, qword ptr [rcx + 0x20]
000d276d: test   byte ptr [rax + 0x135], 1
000d2774: jne    0x1800d277e
000d2776: mov    rcx, rax
000d2779: call   0x182f65750
000d277e: mov    rax, qword ptr [rax + 0xc0]
000d2785: mov    rax, qword ptr [rax + 8]
000d2789: test   byte ptr [rax + 0x135], 1
000d2790: jne    0x1800d279a
000d2792: mov    rcx, rax
000d2795: call   0x182f65750
000d279a: mov    ecx, 1
000d279f: movzx  r9d, r14w
000d27a3: mov    r8, rsi
000d27a6: mov    rdx, rax
000d27a9: call   0x182c40ac0
000d27ae: test   eax, eax
000d27b0: jne    0x1800d27ea
000d27b2: mov    dword ptr [rdi], 2
000d27b8: movaps xmm0, xmmword ptr [rsp + 0x40]
000d27bd: movups xmmword ptr [rdi + 0x48], xmm0
000d27c1: lea    rcx, [rdi + 0x48]
000d27c5: xor    edx, edx
000d27c7: call   0x182f5fc00
000d27cc: lea    rcx, [rdi + 8]
000d27d0: mov    r9, qword ptr [rip + 0x3be39c1]          ; [0x3cb6198] metamethod:Method$System.Runtime.CompilerServices.AsyncVoidMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter<bool>, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>()
000d27d7: mov    r8, rdi
000d27da: lea    rdx, [rsp + 0x40]
000d27df: call   0x18045a450                              ; System.Runtime.CompilerServices.AsyncVoidMethodBuilder$$AwaitUnsafeOnCompleted<UniTask.Awaiter<bool>, GameManager.ʴʾʺʴʼʿʷʻʼʺʴ>
000d27e4: nop    
000d27e5: jmp    0x1800d2b95
000d27ea: mov    rsi, qword ptr [rsp + 0x40]
000d27ef: test   rsi, rsi
000d27f2: je     0x1800d289d
000d27f8: movzx  r14d, word ptr [rsp + 0x4a]
000d27fe: mov    rax, qword ptr [rip + 0x3bfdef3]         ; [0x3cd06f8] metamethod:Method$Cysharp.Threading.Tasks.UniTask.Awaiter<bool>.GetResult()
000d2805: mov    rax, qword ptr [rax + 0x20]
000d2809: test   byte ptr [rax + 0x135], 1
000d2810: jne    0x1800d281a
000d2812: mov    rcx, rax
000d2815: call   0x182f65750
000d281a: mov    rax, qword ptr [rax + 0xc0]
000d2821: mov    rdx, qword ptr [rax + 0x28]
000d2825: test   byte ptr [rdx + 0x135], 1
000d282c: jne    0x1800d2839
000d282e: mov    rcx, rdx
000d2831: call   0x182f65750
000d2836: mov    rdx, rax
000d2839: mov    r10, qword ptr [rsi]
000d283c: movzx  r8d, word ptr [r10 + 0x12e]
000d2844: cmp    r15w, r8w
000d2848: jae    0x1800d2869
000d284a: mov    ecx, r15d
000d284d: mov    r9, qword ptr [r10 + 0xb0]
000d2854: movzx  eax, cx
000d2857: add    rax, rax
000d285a: cmp    qword ptr [r9 + rax*8], rdx
000d285e: je     0x1800d2883
000d2860: inc    cx
000d2863: cmp    cx, r8w
000d2867: jb     0x1800d2854
000d2869: xor    r8d, r8d
000d286c: mov    rcx, rsi
000d286f: call   0x182f65070
000d2874: mov    r8, qword ptr [rax + 8]
000d2878: movzx  edx, r14w
000d287c: mov    rcx, rsi
000d287f: call   qword ptr [rax]
000d2881: jmp    0x1800d28a2
000d2883: movzx  ecx, cx
000d2886: add    rcx, rcx
000d2889: movsxd rax, dword ptr [r9 + rcx*8 + 8]
000d288e: shl    rax, 4
000d2892: add    rax, 0x138
000d2898: add    rax, r10
000d289b: jmp    0x1800d2874
000d289d: movzx  eax, byte ptr [rsp + 0x48]
000d28a2: test   al, al
000d28a4: je     0x1800d28b1
000d28a6: test   rbx, rbx
000d28a9: je     0x1800d2bf6
000d28af: jmp    0x1800d28b6
000d28b1: jmp    0x1800d2b84
000d28b6: mov    rsi, qword ptr [rbx + 0x98]
000d28bd: mov    rax, qword ptr [rip + 0x3bc5a5c]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
000d28c4: mov    rcx, qword ptr [rax + 0xb8]
000d28cb: xor    edx, edx
000d28cd: mov    rcx, qword ptr [rcx + 0x170]
000d28d4: call   0x18210bf30                              ; ʽʾʺʼʶʺʻʹʹʵʵ$$ʴˁʺʸʲʶʸʵʹʹʿ
000d28d9: test   rsi, rsi
000d28dc: je     0x1800d2c32
000d28e2: xor    r8d, r8d
000d28e5: movzx  edx, al
000d28e8: mov    rcx, rsi
000d28eb: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
000d28f0: mov    rdx, qword ptr [rip + 0x3c04af1]         ; [0x3cd73e8] metamethod:Method$UnityEngine.Component.GetComponent<NoteAnimator>()
000d28f7: mov    rcx, rbx
000d28fa: call   0x1804674a0                              ; UnityEngine.Component$$GetComponent<object>
000d28ff: mov    qword ptr [rbx + 0x20], rax
000d2903: lea    rcx, [rbx + 0x20]
000d2907: mov    rdx, rax
000d290a: call   0x182f5fc00
000d290f: mov    rcx, qword ptr [rip + 0x3c1cf7a]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2916: cmp    dword ptr [rcx + 0xe0], 0
000d291d: jne    0x1800d292b
000d291f: call   0x182f60cf0
000d2924: mov    rcx, qword ptr [rip + 0x3c1cf65]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d292b: mov    rax, qword ptr [rcx + 0xb8]
000d2932: mov    rdx, qword ptr [rax + 8]
000d2936: test   rdx, rdx
000d2939: je     0x1800d2c2d
000d293f: cmp    byte ptr [rdx + 0x72], 0
000d2943: jne    0x1800d2987
000d2945: cmp    dword ptr [rcx + 0xe0], 0
000d294c: jne    0x1800d295a
000d294e: call   0x182f60cf0
000d2953: mov    rcx, qword ptr [rip + 0x3c1cf36]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d295a: mov    rax, qword ptr [rcx + 0xb8]
000d2961: mov    rdx, qword ptr [rax + 8]
000d2965: test   rdx, rdx
000d2968: je     0x1800d2c05
000d296e: cmp    byte ptr [rdx + 0x72], 0
000d2972: jne    0x1800d29a5
000d2974: mov    rax, qword ptr [rbx + 0x38]
000d2978: test   rax, rax
000d297b: je     0x1800d2c00
000d2981: cmp    byte ptr [rax + 0x29], 0
000d2985: je     0x1800d29a5
000d2987: mov    rcx, qword ptr [rbx + 0x38]
000d298b: test   rcx, rcx
000d298e: je     0x1800d2c28
000d2994: xor    r8d, r8d
000d2997: mov    dl, 1
000d2999: call   0x1801831d0                              ; SongBackground$$ʳʻʾʳˁʲʹʾʼʿʼ
000d299e: mov    rcx, qword ptr [rip + 0x3c1ceeb]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d29a5: cmp    dword ptr [rcx + 0xe0], 0
000d29ac: jne    0x1800d29ba
000d29ae: call   0x182f60cf0
000d29b3: mov    rcx, qword ptr [rip + 0x3c1ced6]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d29ba: mov    rax, qword ptr [rcx + 0xb8]
000d29c1: mov    rcx, qword ptr [rax + 8]
000d29c5: test   rcx, rcx
000d29c8: je     0x1800d2c23
000d29ce: cmp    byte ptr [rcx + 0x72], 0
000d29d2: jne    0x1800d2a5c
000d29d8: mov    rax, qword ptr [rip + 0x3bf0e39]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
000d29df: mov    rcx, qword ptr [rax + 0xb8]
000d29e6: mov    rcx, qword ptr [rcx]
000d29e9: test   rcx, rcx
000d29ec: je     0x1800d2c0f
000d29f2: xor    edx, edx
000d29f4: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
000d29f9: test   al, al
000d29fb: jne    0x1800d2a21
000d29fd: xor    r8d, r8d
000d2a00: mov    rdx, rbx
000d2a03: lea    rcx, [rsp + 0x70]
000d2a08: call   0x1800bf1f0                              ; GameManager$$ʽʼʴʹˀʾʲʼʼʲʵ
000d2a0d: movups xmm0, xmmword ptr [rax]
000d2a10: movaps xmmword ptr [rsp + 0x70], xmm0
000d2a15: xor    edx, edx
000d2a17: lea    rcx, [rsp + 0x70]
000d2a1c: call   0x18272b3b0                              ; Cysharp.Threading.Tasks.UniTaskExtensions$$Forget
000d2a21: mov    rcx, qword ptr [rbx + 0x148]
000d2a28: test   rcx, rcx
000d2a2b: je     0x1800d2c0a
000d2a31: xor    edx, edx
000d2a33: call   0x1828783d0                              ; UnityEngine.Component$$get_gameObject
000d2a38: mov    rsi, rax
000d2a3b: mov    rcx, qword ptr [rip + 0x3be0226]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000d2a42: cmp    dword ptr [rcx + 0xe0], 0
000d2a49: jne    0x1800d2a50
000d2a4b: call   0x182f60cf0
000d2a50: xor    edx, edx
000d2a52: mov    rcx, rsi
000d2a55: call   0x18287e660                              ; UnityEngine.Object$$Destroy
000d2a5a: jmp    0x1800d2a90
000d2a5c: mov    rcx, qword ptr [rbx + 0x148]
000d2a63: test   rcx, rcx
000d2a66: je     0x1800d2c1e
000d2a6c: xor    edx, edx
000d2a6e: call   0x1828783d0                              ; UnityEngine.Component$$get_gameObject
000d2a73: test   rax, rax
000d2a76: je     0x1800d2c19
000d2a7c: xor    r8d, r8d
000d2a7f: mov    dl, 1
000d2a81: mov    rcx, rax
000d2a84: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
000d2a89: mov    byte ptr [rbx + 0x158], 1
000d2a90: mov    rax, qword ptr [rip + 0x3c1cdf9]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2a97: cmp    dword ptr [rax + 0xe0], 0
000d2a9e: jne    0x1800d2aaf
000d2aa0: mov    rcx, rax
000d2aa3: call   0x182f60cf0
000d2aa8: mov    rax, qword ptr [rip + 0x3c1cde1]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2aaf: mov    rax, qword ptr [rax + 0xb8]
000d2ab6: mov    rcx, qword ptr [rax + 8]
000d2aba: test   rcx, rcx
000d2abd: je     0x1800d2c14
000d2ac3: xor    r8d, r8d
000d2ac6: xor    edx, edx
000d2ac8: call   0x180234790                              ; GlobalVariables$$ʶʼʴʹʷʴʾʿʴʾʴ
000d2acd: xor    edx, edx
000d2acf: mov    rcx, rbx
000d2ad2: call   0x1800ba0c0                              ; GameManager$$ʸʻˀʸʻʹʷʵʽʲʹ
000d2ad7: nop    
000d2ad8: jmp    0x1800d2b84
000d2add: mov    rax, qword ptr [rip + 0x3bf0d34]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
000d2ae4: mov    rcx, qword ptr [rax + 0xb8]
000d2aeb: mov    rcx, qword ptr [rcx]
000d2aee: test   rcx, rcx
000d2af1: je     0x1800d2c4b
000d2af7: xor    edx, edx
000d2af9: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
000d2afe: test   al, al
000d2b00: je     0x1800d2b23
000d2b02: mov    rax, qword ptr [rip + 0x3c3c53f]         ; [0x3d0f048] meta:ʳʷʴʾʾˁʾʻʲʹʺ_TypeInfo
000d2b09: mov    rcx, qword ptr [rax + 0xb8]
000d2b10: mov    rcx, qword ptr [rcx]
000d2b13: test   rcx, rcx
000d2b16: je     0x1800d2c3c
000d2b1c: xor    edx, edx
000d2b1e: call   0x180092b20                              ; ʳʷʴʾʾˁʾʻʲʹʺ$$ˁʹʲˁʼʲʸʼʿʹʾ
000d2b23: mov    rax, qword ptr [rip + 0x3c1cd66]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2b2a: cmp    dword ptr [rax + 0xe0], 0
000d2b31: jne    0x1800d2b42
000d2b33: mov    rcx, rax
000d2b36: call   0x182f60cf0
000d2b3b: mov    rax, qword ptr [rip + 0x3c1cd4e]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000d2b42: mov    rax, qword ptr [rax + 0xb8]
000d2b49: mov    rcx, qword ptr [rax + 8]
000d2b4d: test   rcx, rcx
000d2b50: je     0x1800d2c46
000d2b56: mov    byte ptr [rcx + 0x77], 1
000d2b5a: mov    rax, qword ptr [rip + 0x3c15547]         ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
000d2b61: mov    rcx, qword ptr [rax + 0xb8]
000d2b68: mov    rcx, qword ptr [rcx]
000d2b6b: test   rcx, rcx
000d2b6e: je     0x1800d2c41
000d2b74: xor    r8d, r8d
000d2b77: mov    rdx, qword ptr [rip + 0x3bf8eb2]         ; [0x3ccba30] str:'Main Menu'
000d2b7e: call   0x1802583f0                              ; FadeBehaviour$$ʻʲʿʴʺʳˁʷʶʵʾ
000d2b83: nop    
000d2b84: mov    dword ptr [rdi], 0xfffffffe
000d2b8a: lea    rcx, [rdi + 8]
000d2b8e: xor    edx, edx
000d2b90: call   0x181a36470                              ; System.Runtime.CompilerServices.AsyncVoidMethodBuilder$$SetResult
000d2b95: movaps xmm6, xmmword ptr [rsp + 0x80]
000d2b9d: add    rsp, 0x90
000d2ba4: pop    r15
000d2ba6: pop    r14
000d2ba8: pop    rdi
000d2ba9: pop    rsi
000d2baa: pop    rbx
000d2bab: ret    
000d2bac: mov    rax, qword ptr [rsp + 0x20]
000d2bb1: mov    dword ptr [rax], 0xfffffffe
000d2bb7: mov    eax, dword ptr [rsp + 0x68]
000d2bbb: dec    eax
000d2bbd: movsxd rdx, eax
000d2bc0: mov    rcx, qword ptr [rsp + 0xc0]
000d2bc8: add    rcx, 8
000d2bcc: xor    r8d, r8d
000d2bcf: mov    rdx, qword ptr [rsp + rdx*8 + 0x60]
000d2bd4: call   0x181a36350                              ; System.Runtime.CompilerServices.AsyncVoidMethodBuilder$$SetException
000d2bd9: jmp    0x1800d2b95
000d2bdb: mov    rdx, rax
000d2bde: mov    rcx, r8
000d2be1: call   0x182f5fc40
000d2be6: mov    rdx, rax
000d2be9: mov    rcx, r8
000d2bec: call   0x182f5fc40
000d2bf1: call   0x182f60c50
000d2bf6: call   0x182f60c50
000d2bfb: call   0x182f60c50
000d2c00: call   0x182f60c50
000d2c05: call   0x182f60c50
000d2c0a: call   0x182f60c50
000d2c0f: call   0x182f60c50
000d2c14: call   0x182f60c50
000d2c19: call   0x182f60c50
000d2c1e: call   0x182f60c50
000d2c23: call   0x182f60c50
000d2c28: call   0x182f60c50
000d2c2d: call   0x182f60c50
000d2c32: call   0x182f60c50
000d2c37: call   0x182f60c50
000d2c3c: call   0x182f60c50
000d2c41: call   0x182f60c50
000d2c46: call   0x182f60c50
000d2c4b: call   0x182f60c50
000d2c50: call   0x182f60c50
000d2c55: call   0x182f60c50
000d2c5a: call   0x182f60c50
000d2c5f: int3   
000d2c60: int3   
