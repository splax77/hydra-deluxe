021135b0: mov    qword ptr [rsp + 0x18], rsi
021135b5: push   rdi
021135b6: sub    rsp, 0x30
021135ba: cmp    byte ptr [rip + 0x1e05f5b], 0            ; [0x3f1951c] (bss)
021135c1: mov    rdi, rdx
021135c4: mov    rsi, rcx
021135c7: jne    0x1821135f4
021135c9: lea    rcx, [rip + 0x1bd4720]                   ; [0x3ce7cf0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryAdd()
021135d0: call   0x182f609b0
021135d5: lea    rcx, [rip + 0x1bd47d4]                   ; [0x3ce7db0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryRemove()
021135dc: call   0x182f609b0
021135e1: lea    rcx, [rip + 0x1bfa980]                   ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
021135e8: call   0x182f609b0
021135ed: mov    byte ptr [rip + 0x1e05f28], 1            ; [0x3f1951c] (bss)
021135f4: mov    rax, qword ptr [rip + 0x1bfa96d]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
021135fb: mov    qword ptr [rsp + 0x40], 0
02113604: cmp    dword ptr [rax + 0xe0], 0
0211360b: jne    0x18211361c
0211360d: mov    rcx, rax
02113610: call   0x182f60cf0
02113615: mov    rax, qword ptr [rip + 0x1bfa94c]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
0211361c: mov    rax, qword ptr [rax + 0xb8]
02113623: mov    rcx, qword ptr [rax]
02113626: test   rcx, rcx
02113629: je     0x182113705
0211362f: movups xmm0, xmmword ptr [rsi]
02113632: mov    r9, qword ptr [rip + 0x1bd4777]          ; [0x3ce7db0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryRemove()
02113639: lea    r8, [rsp + 0x40]
0211363e: lea    rdx, [rsp + 0x20]
02113643: movaps xmmword ptr [rsp + 0x20], xmm0
02113648: call   0x1812fc680                              ; System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, object>$$TryRemove
0211364d: mov    rax, qword ptr [rip + 0x1bfa914]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02113654: mov    rcx, qword ptr [rax + 0xb8]
0211365b: mov    rcx, qword ptr [rcx]
0211365e: test   rcx, rcx
02113661: je     0x182113705
02113667: movups xmm0, xmmword ptr [rdi]
0211366a: mov    r9, qword ptr [rip + 0x1bd467f]          ; [0x3ce7cf0] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, ConcurrentBag<ˀʸʲˁʽʴʶʶʷʴʾ>>.TryAdd()
02113671: lea    rdx, [rsp + 0x20]
02113676: mov    r8, qword ptr [rsp + 0x40]
0211367b: movaps xmmword ptr [rsp + 0x20], xmm0
02113680: mov    qword ptr [rsp + 0x48], rbx
02113685: call   0x181315ea0                              ; System.Collections.Concurrent.ConcurrentDictionary<ˁʼʹʿʴʳˀʻʾʶʷ, object>$$TryAdd
0211368a: mov    rcx, qword ptr [rdi]
0211368d: xor    edx, edx
0211368f: call   0x182114600                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ʽʽʵʶʸʹʸʽʼʳʹ
02113694: mov    rbx, rax
02113697: test   rax, rax
0211369a: je     0x1821136f5
0211369c: mov    rdx, qword ptr [rsi + 8]
021136a0: xor    r8d, r8d
021136a3: mov    rcx, rax
021136a6: call   0x182167310                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʼʵʻʳʵʷʷʾʷʳʷ
021136ab: mov    rcx, qword ptr [rip + 0x1bfa8b6]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
021136b2: cmp    dword ptr [rcx + 0xe0], 0
021136b9: jne    0x1821136c0
021136bb: call   0x182f60cf0
021136c0: movups xmm0, xmmword ptr [rdi]
021136c3: xor    r8d, r8d
021136c6: lea    rdx, [rsp + 0x20]
021136cb: mov    rcx, rbx
021136ce: movaps xmmword ptr [rsp + 0x20], xmm0
021136d3: call   0x1821154c0                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ˁʳʹʹʺʾʴˁʿʴˀ
021136d8: mov    rcx, qword ptr [rdi]
021136db: xor    edx, edx
021136dd: call   0x182115760                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ˁʹʲʵʽʲʲʸʻʳˀ
021136e2: test   rax, rax
021136e5: je     0x1821136f5
021136e7: xor    r8d, r8d
021136ea: mov    rdx, rax
021136ed: mov    rcx, rbx
021136f0: call   0x182165c50                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʸʷʽʺʼʻʿʾʸʾʸ
021136f5: mov    rbx, qword ptr [rsp + 0x48]
021136fa: mov    rsi, qword ptr [rsp + 0x50]
021136ff: add    rsp, 0x30
02113703: pop    rdi
02113704: ret    
02113705: call   0x182f60c50
0211370a: int3   
0211370b: int3   
