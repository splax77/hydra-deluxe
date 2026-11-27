003bd710: mov    rax, rsp
003bd713: mov    qword ptr [rax + 8], rcx
003bd717: push   rbx
003bd718: push   rsi
003bd719: push   rdi
003bd71a: push   r12
003bd71c: push   r13
003bd71e: push   r14
003bd720: push   r15
003bd722: sub    rsp, 0x130
003bd729: movaps xmmword ptr [rax - 0x48], xmm6
003bd72d: movaps xmmword ptr [rax - 0x58], xmm7
003bd731: mov    rdi, rcx
003bd734: cmp    byte ptr [rip + 0x3b50cb5], 0            ; [0x3f0e3f0] (bss)
003bd73b: jne    0x1803bd7e4
003bd741: lea    rcx, [rip + 0x390ccd8]                   ; [0x3cca420] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.AwaitUnsafeOnCompleted<TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>, ʲʻʳʶʲʼʸʴʾʲʳ.ˁʸˁʵʽʵʾʹʲʶʼ>()
003bd748: call   0x182f609b0
003bd74d: lea    rcx, [rip + 0x390cfcc]                   ; [0x3cca720] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.SetResult()
003bd754: call   0x182f609b0
003bd759: lea    rcx, [rip + 0x391abf0]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
003bd760: call   0x182f609b0
003bd765: lea    rcx, [rip + 0x3932124]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
003bd76c: call   0x182f609b0
003bd771: lea    rcx, [rip + 0x38fcf40]                   ; [0x3cba6b8] metamethod:Method$System.Runtime.CompilerServices.TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.GetResult()
003bd778: call   0x182f609b0
003bd77d: lea    rcx, [rip + 0x38fcfec]                   ; [0x3cba770] metamethod:Method$System.Runtime.CompilerServices.TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.get_IsCompleted()
003bd784: call   0x182f609b0
003bd789: lea    rcx, [rip + 0x3904598]                   ; [0x3cc1d28] metamethod:Method$System.Threading.Tasks.Task<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.GetAwaiter()
003bd790: call   0x182f609b0
003bd795: lea    rcx, [rip + 0x3950abc]                   ; [0x3d0e258] meta:ʲʻʳʶʲʼʸʴʾʲʳ_TypeInfo
003bd79c: call   0x182f609b0
003bd7a1: lea    rcx, [rip + 0x392cab8]                   ; [0x3cea260] metamethod:Method$System.ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>..ctor()
003bd7a8: call   0x182f609b0
003bd7ad: lea    rcx, [rip + 0x38fd4e4]                   ; [0x3cbac98] str:'TrackHash: '
003bd7b4: call   0x182f609b0
003bd7b9: lea    rcx, [rip + 0x39242f0]                   ; [0x3ce1ab0] str:'SongHash: '
003bd7c0: call   0x182f609b0
003bd7c5: lea    rcx, [rip + 0x3903674]                   ; [0x3cc0e40] str:'Failed to compute leaderboard hashes.'
003bd7cc: call   0x182f609b0
003bd7d1: lea    rcx, [rip + 0x394c8e0]                   ; [0x3d0a0b8] str:'TempoMapHash: '
003bd7d8: call   0x182f609b0
003bd7dd: mov    byte ptr [rip + 0x3b50c0c], 1            ; [0x3f0e3f0] (bss)
003bd7e4: xor    ebx, ebx
003bd7e6: mov    qword ptr [rsp + 0xb8], rbx
003bd7ee: mov    qword ptr [rsp + 0xb0], rbx
003bd7f6: mov    qword ptr [rsp + 0x90], rbx
003bd7fe: mov    qword ptr [rsp + 0x70], rbx
003bd803: mov    dword ptr [rsp + 0xa8], ebx
003bd80a: mov    eax, dword ptr [rdi]
003bd80c: test   eax, eax
003bd80e: jne    0x1803bd82a
003bd810: mov    rax, qword ptr [rdi + 0x50]
003bd814: mov    qword ptr [rsp + 0x70], rax
003bd819: xor    eax, eax
003bd81b: mov    qword ptr [rdi + 0x50], rax
003bd81f: mov    dword ptr [rdi], 0xffffffff
003bd825: jmp    0x1803bda26
003bd82a: mov    rax, qword ptr [rip + 0x393205f]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
003bd831: cmp    dword ptr [rax + 0xe0], 0
003bd838: jne    0x1803bd849
003bd83a: mov    rcx, rax
003bd83d: call   0x182f60cf0
003bd842: mov    rax, qword ptr [rip + 0x3932047]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
003bd849: mov    rax, qword ptr [rax + 0xb8]
003bd850: mov    rcx, qword ptr [rax + 8]
003bd854: test   rcx, rcx
003bd857: je     0x1803bddab
003bd85d: mov    qword ptr [rsp + 0x30], rbx
003bd862: lea    rax, [rsp + 0x90]
003bd86a: mov    qword ptr [rsp + 0x28], rax
003bd86f: lea    rax, [rsp + 0xb0]
003bd877: mov    qword ptr [rsp + 0x20], rax
003bd87c: lea    r9, [rsp + 0xb8]
003bd884: mov    r8, qword ptr [rdi + 0x38]
003bd888: mov    rdx, qword ptr [rdi + 0x30]
003bd88c: call   0x180235ad0                              ; GlobalVariables$$ʺʵʸʸʽʶʾˀʶʺʺ
003bd891: test   al, al
003bd893: je     0x1803bdb6a
003bd899: xor    r8d, r8d
003bd89c: mov    rdx, qword ptr [rsp + 0xb0]
003bd8a4: mov    rcx, qword ptr [rip + 0x394c80d]         ; [0x3d0a0b8] str:'TempoMapHash: '
003bd8ab: call   0x18197f200                              ; System.String$$Concat
003bd8b0: mov    rsi, rax
003bd8b3: mov    rcx, qword ptr [rip + 0x391aa96]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
003bd8ba: cmp    dword ptr [rcx + 0xe0], 0
003bd8c1: jne    0x1803bd8c8
003bd8c3: call   0x182f60cf0
003bd8c8: xor    edx, edx
003bd8ca: mov    rcx, rsi
003bd8cd: call   0x18285fd00                              ; UnityEngine.Debug$$Log
003bd8d2: xor    r8d, r8d
003bd8d5: mov    rdx, qword ptr [rsp + 0x90]
003bd8dd: mov    rcx, qword ptr [rip + 0x38fd3b4]         ; [0x3cbac98] str:'TrackHash: '
003bd8e4: call   0x18197f200                              ; System.String$$Concat
003bd8e9: xor    edx, edx
003bd8eb: mov    rcx, rax
003bd8ee: call   0x18285fd00                              ; UnityEngine.Debug$$Log
003bd8f3: xor    r8d, r8d
003bd8f6: mov    rdx, qword ptr [rsp + 0xb8]
003bd8fe: mov    rcx, qword ptr [rip + 0x39241ab]         ; [0x3ce1ab0] str:'SongHash: '
003bd905: call   0x18197f200                              ; System.String$$Concat
003bd90a: xor    edx, edx
003bd90c: mov    rcx, rax
003bd90f: call   0x18285fd00                              ; UnityEngine.Debug$$Log
003bd914: mov    r12, qword ptr [rdi + 0x40]
003bd918: mov    r13, qword ptr [rsp + 0x90]
003bd920: xor    ecx, ecx
003bd922: call   0x180139dd0                              ; LeaderboardsOnlineManager$$ˀʸʲʼˁʶʹʾʾʲʺ
003bd927: test   rax, rax
003bd92a: je     0x1803bdda6
003bd930: mov    rax, qword ptr [rax + 0x18]
003bd934: mov    qword ptr [rsp + 0xe0], rax
003bd93c: mov    eax, dword ptr [rdi + 0x48]
003bd93f: mov    dword ptr [rsp + 0x188], eax
003bd946: mov    eax, dword ptr [rdi + 0x4c]
003bd949: mov    dword ptr [rsp + 0x180], eax
003bd950: mov    rsi, qword ptr [rdi + 0x38]
003bd954: mov    rcx, qword ptr [rip + 0x39508fd]         ; [0x3d0e258] meta:ʲʻʳʶʲʼʸʴʾʲʳ_TypeInfo
003bd95b: cmp    dword ptr [rcx + 0xe0], 0
003bd962: jne    0x1803bd969
003bd964: call   0x182f60cf0
003bd969: xor    edx, edx
003bd96b: mov    rcx, rsi
003bd96e: call   0x1803b2e30                              ; ʲʻʳʶʲʼʸʴʾʲʳ$$ʾʻʶʻʵʵʳʹʶʾʽ
003bd973: mov    r15, rax
003bd976: xor    edx, edx
003bd978: mov    rcx, qword ptr [rdi + 0x38]
003bd97c: call   0x1803b02b0                              ; ʲʻʳʶʲʼʸʴʾʲʳ$$ʴʽʽʵʻʺʺʷʳʲʿ
003bd981: mov    r14, rax
003bd984: xor    edx, edx
003bd986: mov    rcx, qword ptr [rdi + 0x38]
003bd98a: call   0x1803b3570                              ; ʲʻʳʶʲʼʸʴʾʲʳ$$ʿʵʿʲʹʹʽʶʼʾˀ
003bd98f: mov    rsi, rax
003bd992: xor    edx, edx
003bd994: mov    rcx, qword ptr [rdi + 0x38]
003bd998: call   0x1803b1000                              ; ʲʻʳʶʲʼʸʴʾʲʳ$$ʸʴʻʾʽʻʽʵʿʺʿ
003bd99d: mov    qword ptr [rsp + 0x60], rbx
003bd9a2: mov    qword ptr [rsp + 0x58], r15
003bd9a7: mov    ecx, dword ptr [rsp + 0x180]
003bd9ae: mov    dword ptr [rsp + 0x50], ecx
003bd9b2: mov    ecx, dword ptr [rsp + 0x188]
003bd9b9: mov    dword ptr [rsp + 0x48], ecx
003bd9bd: mov    qword ptr [rsp + 0x40], rsi
003bd9c2: mov    qword ptr [rsp + 0x38], rax
003bd9c7: mov    qword ptr [rsp + 0x30], r14
003bd9cc: mov    rax, qword ptr [rsp + 0xe0]
003bd9d4: mov    qword ptr [rsp + 0x28], rax
003bd9d9: mov    qword ptr [rsp + 0x20], r13
003bd9de: mov    edx, 9
003bd9e3: mov    r9d, 2
003bd9e9: mov    r8d, r9d
003bd9ec: mov    rcx, r12
003bd9ef: call   0x1803b27a0                              ; ʲʻʳʶʲʼʸʴʾʲʳ$$ʼˁʺʵʵˀˁʵʾʽʶ
003bd9f4: test   rax, rax
003bd9f7: je     0x1803bdda1
003bd9fd: mov    rdx, qword ptr [rip + 0x3904324]         ; [0x3cc1d28] metamethod:Method$System.Threading.Tasks.Task<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.GetAwaiter()
003bda04: mov    rcx, rax
003bda07: call   0x180a415e0                              ; System.Threading.Tasks.Task<__Il2CppFullySharedGenericType>$$GetAwaiter
003bda0c: mov    qword ptr [rsp + 0x70], rax
003bda11: mov    rdx, qword ptr [rip + 0x38fcd58]         ; [0x3cba770] metamethod:Method$System.Runtime.CompilerServices.TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.get_IsCompleted()
003bda18: lea    rcx, [rsp + 0x70]
003bda1d: call   0x1809ef900                              ; System.Runtime.CompilerServices.ConfiguredTaskAwaitable.ConfiguredTaskAwaiter<__Il2CppFullySharedGenericType>$$get_IsCompleted
003bda22: test   al, al
003bda24: je     0x1803bda93
003bda26: mov    r8, qword ptr [rip + 0x38fcc8b]          ; [0x3cba6b8] metamethod:Method$System.Runtime.CompilerServices.TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.GetResult()
003bda2d: lea    rdx, [rsp + 0x70]
003bda32: lea    rcx, [rsp + 0xc0]
003bda3a: call   0x1809eeef0                              ; System.Runtime.CompilerServices.ConfiguredTaskAwaitable.ConfiguredTaskAwaiter<Status>$$GetResult
003bda3f: xorps  xmm0, xmm0
003bda42: xor    eax, eax
003bda44: movups xmmword ptr [rsp + 0x78], xmm0
003bda49: mov    qword ptr [rsp + 0x88], rax
003bda51: mov    rax, qword ptr [rip + 0x392c808]         ; [0x3cea260] metamethod:Method$System.ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>..ctor()
003bda58: mov    qword ptr [rsp + 0x20], rax
003bda5d: mov    r9, qword ptr [rsp + 0xd0]
003bda65: movzx  r8d, byte ptr [rsp + 0xc8]
003bda6e: mov    rdx, qword ptr [rsp + 0xc0]
003bda76: lea    rcx, [rsp + 0x78]
003bda7b: call   0x180cfc7a0                              ; System.ValueTuple<object, bool, object>$$.ctor
003bda80: movups xmm6, xmmword ptr [rsp + 0x78]
003bda85: movsd  xmm7, qword ptr [rsp + 0x88]
003bda8e: jmp    0x1803bdc53
003bda93: mov    dword ptr [rdi], ebx
003bda95: mov    rax, qword ptr [rsp + 0x70]
003bda9a: mov    qword ptr [rdi + 0x50], rax
003bda9e: lea    rcx, [rdi + 0x50]
003bdaa2: xor    edx, edx
003bdaa4: call   0x182f5fc00
003bdaa9: mov    rbx, qword ptr [rip + 0x390c970]         ; [0x3cca420] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>.AwaitUnsafeOnCompleted<TaskAwaiter<ValueTuple<ʲʻʳʶʲʼʸʴʾʲʳ.ScoreResponse, bool, string>>, ʲʻʳʶʲʼʸʴʾʲʳ.ˁʸˁʵʽʵʾʹʲʶʼ>()
003bdab0: cmp    qword ptr [rbx + 0x38], 0
003bdab5: jne    0x1803bdabf
003bdab7: mov    rcx, rbx
003bdaba: call   0x182f657d0
003bdabf: cmp    qword ptr [rdi + 8], 0
003bdac4: jne    0x1803bdb04
003bdac6: mov    rax, qword ptr [rbx + 0x38]
003bdaca: mov    rax, qword ptr [rax + 0x10]
003bdace: test   byte ptr [rax + 0x135], 1
003bdad5: jne    0x1803bdadf
003bdad7: mov    rcx, rax
003bdada: call   0x182f65750
003bdadf: cmp    dword ptr [rax + 0xe0], 0
003bdae6: jne    0x1803bdaf0
003bdae8: mov    rcx, rax
003bdaeb: call   0x182f60cf0
003bdaf0: mov    r8, qword ptr [rbx + 0x38]
003bdaf4: mov    r8, qword ptr [r8 + 8]
003bdaf8: lea    rdx, [rdi + 8]
003bdafc: mov    rcx, rdi
003bdaff: call   0x1810f9dc0                              ; Cysharp.Threading.Tasks.CompilerServices.AsyncUniTask<ʲʻʳʶʲʼʸʴʾʲʳ.ˁʸˁʵʽʵʾʹʲʶʼ, ValueTuple<object, bool, object>>$$SetStateMachine
003bdb04: mov    rdi, qword ptr [rdi + 8]
003bdb08: test   rdi, rdi
