021134b0: push   rbx
021134b2: sub    rsp, 0x30
021134b6: cmp    byte ptr [rip + 0x1e06055], 0            ; [0x3f19512] (bss)
021134bd: mov    rbx, rcx
021134c0: jne    0x1821134e1
021134c2: lea    rcx, [rip + 0x1bd48e7]                   ; [0x3ce7db0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryRemove()
021134c9: call   0x182f609b0
021134ce: lea    rcx, [rip + 0x1bfaa93]                   ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
021134d5: call   0x182f609b0
021134da: mov    byte ptr [rip + 0x1e06031], 1            ; [0x3f19512] (bss)
021134e1: mov    rax, qword ptr [rip + 0x1bfaa80]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
021134e8: mov    qword ptr [rsp + 0x40], 0
021134f1: cmp    dword ptr [rax + 0xe0], 0
021134f8: jne    0x182113509
021134fa: mov    rcx, rax
021134fd: call   0x182f60cf0
02113502: mov    rax, qword ptr [rip + 0x1bfaa5f]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02113509: mov    rax, qword ptr [rax + 0xb8]
02113510: mov    rcx, qword ptr [rax]
02113513: test   rcx, rcx
02113516: je     0x18211359d
0211351c: movups xmm0, xmmword ptr [rbx]
0211351f: mov    r9, qword ptr [rip + 0x1bd488a]          ; [0x3ce7db0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryRemove()
02113526: lea    r8, [rsp + 0x40]
0211352b: lea    rdx, [rsp + 0x20]
02113530: mov    qword ptr [rsp + 0x48], rdi
02113535: movaps xmmword ptr [rsp + 0x20], xmm0
0211353a: call   0x1812fc680                              ; System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, object>$$TryRemove
0211353f: mov    rcx, qword ptr [rbx]
02113542: xor    edx, edx
02113544: call   0x182114600                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ʽʽʵʶʸʹʸʽʼʳʹ
02113549: mov    rdi, rax
0211354c: test   rax, rax
0211354f: je     0x182113592
02113551: mov    rdx, qword ptr [rbx + 8]
02113555: xor    r8d, r8d
02113558: mov    rcx, rax
0211355b: call   0x182167310                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʼʵʻʳʵʷʷʾʷʳʷ
02113560: mov    rcx, qword ptr [rip + 0x1bfaa01]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02113567: cmp    dword ptr [rcx + 0xe0], 0
0211356e: jne    0x182113575
02113570: call   0x182f60cf0
02113575: mov    rcx, qword ptr [rbx]
02113578: xor    edx, edx
0211357a: call   0x182115760                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ˁʹʲʵʽʲʲʸʻʳˀ
0211357f: test   rax, rax
02113582: je     0x182113592
02113584: xor    r8d, r8d
02113587: mov    rdx, rax
0211358a: mov    rcx, rdi
0211358d: call   0x182165c50                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʸʷʽʺʼʻʿʾʸʾʸ
02113592: mov    rdi, qword ptr [rsp + 0x48]
02113597: add    rsp, 0x30
0211359b: pop    rbx
0211359c: ret    
0211359d: call   0x182f60c50
021135a2: int3   
021135a3: int3   
