00208f50: push   rbx
00208f52: push   rbp
00208f53: push   rsi
00208f54: push   rdi
00208f55: sub    rsp, 0x38
00208f59: xor    ebp, ebp
00208f5b: movaps xmmword ptr [rsp + 0x20], xmm6
00208f60: mov    rsi, r8
00208f63: movaps xmm6, xmm1
00208f66: mov    rdi, rcx
00208f69: cmp    qword ptr [rcx + 0x130], rbp
00208f70: je     0x180208fbe
00208f72: mov    rcx, qword ptr [rcx + 0x130]
00208f79: xor    edx, edx
00208f7b: call   0x18214b6d0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʹʶʽʺʽʿʸʶʳʹ
00208f80: test   al, al
00208f82: je     0x180208fbe
00208f84: mov    rcx, qword ptr [rdi + 0x130]
00208f8b: test   rcx, rcx
00208f8e: je     0x180209121
00208f94: mov    ebx, dword ptr [rdi + 0x128]
00208f9a: xor    edx, edx
00208f9c: call   0x18214ba20                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʽˀʺˁʵʸʲʴʺʽʼ
00208fa1: add    eax, ebx
00208fa3: mov    qword ptr [rdi + 0x130], rbp
00208faa: lea    rcx, [rdi + 0x130]
00208fb1: mov    dword ptr [rdi + 0x128], eax
00208fb7: xor    edx, edx
00208fb9: call   0x182f5fc00
00208fbe: mov    rcx, qword ptr [rdi + 0x88]
00208fc5: test   rcx, rcx
00208fc8: je     0x180209121
00208fce: xor    edx, edx
00208fd0: call   0x180337720                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʿʹʲʸʻʻʼʵʸʵˀ
00208fd5: test   al, al
00208fd7: je     0x18020900a
00208fd9: cmp    byte ptr [rdi + 0x111], bpl
00208fe0: jne    0x18020900a
00208fe2: lea    rcx, [rdi + 0x130]
00208fe9: mov    qword ptr [rdi + 0x130], rbp
00208ff0: xor    edx, edx
00208ff2: call   0x182f5fc00
00208ff7: mov    qword ptr [rsi], rbp
00208ffa: xor    al, al
00208ffc: movaps xmm6, xmmword ptr [rsp + 0x20]
00209001: add    rsp, 0x38
00209005: pop    rdi
00209006: pop    rsi
00209007: pop    rbp
00209008: pop    rbx
00209009: ret    
0020900a: mov    rcx, qword ptr [rdi + 0x88]
00209011: xor    edx, edx
00209013: call   0x18013f8b0                              ; ʳʼʽʼˀʴʽʵʵʳʵ$$ˀʵʲʲʻʸʸʽʹʽˁ
00209018: test   al, al
0020901a: jne    0x180209037
0020901c: mov    rcx, qword ptr [rdi + 0x88]
00209023: test   rcx, rcx
00209026: je     0x180209121
0020902c: xor    edx, edx
0020902e: call   0x180337720                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʿʹʲʸʻʻʼʵʸʵˀ
00209033: test   al, al
00209035: je     0x180208ff7
00209037: cmp    byte ptr [rip + 0x3d03ca8], bpl          ; [0x3f0cce6] (bss)
0020903e: jne    0x18020905f
00209040: lea    rcx, [rip + 0x3ace199]                   ; [0x3cd71e0] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Count()
00209047: call   0x182f609b0
0020904c: lea    rcx, [rip + 0x3ace24d]                   ; [0x3cd72a0] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
00209053: call   0x182f609b0
00209058: mov    byte ptr [rip + 0x3d03c87], 1            ; [0x3f0cce6] (bss)
0020905f: mov    rcx, qword ptr [rdi + 0x120]
00209066: test   rcx, rcx
00209069: je     0x180209121
0020906f: xor    edx, edx
00209071: call   0x1820f4f90                              ; TMPro.TMP_Text$$get_styleSheet
00209076: test   rax, rax
00209079: je     0x180209121
0020907f: cmp    dword ptr [rax + 0x18], ebp
00209082: je     0x180208ff7
00209088: mov    rcx, qword ptr [rdi + 0x120]
0020908f: test   rcx, rcx
00209092: je     0x180209121
00209098: mov    ebx, dword ptr [rdi + 0x128]
0020909e: xor    edx, edx
002090a0: call   0x1820f4f90                              ; TMPro.TMP_Text$$get_styleSheet
002090a5: test   rax, rax
002090a8: je     0x180209121
002090aa: cmp    ebx, dword ptr [rax + 0x18]
002090ad: jge    0x180208ff7
002090b3: mov    rcx, qword ptr [rdi + 0x120]
002090ba: test   rcx, rcx
002090bd: je     0x180209121
002090bf: xor    edx, edx
002090c1: call   0x1820f4f90                              ; TMPro.TMP_Text$$get_styleSheet
002090c6: test   rax, rax
002090c9: je     0x180209121
002090cb: mov    r8, qword ptr [rip + 0x3ace1ce]          ; [0x3cd72a0] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
002090d2: mov    rcx, rax
002090d5: mov    edx, dword ptr [rdi + 0x128]
002090db: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
002090e0: mov    rdx, rax
002090e3: test   rax, rax
002090e6: je     0x180208ff7
002090ec: comisd xmm6, xmmword ptr [rax + 0x28]
002090f1: jb     0x180208ff7
002090f7: mov    rax, qword ptr [rax + 0x28]
002090fb: lea    rcx, [rdi + 0x130]
00209102: mov    qword ptr [rsi], rax
00209105: mov    qword ptr [rdi + 0x130], rdx
0020910c: call   0x182f5fc00
00209111: movaps xmm6, xmmword ptr [rsp + 0x20]
00209116: mov    al, 1
00209118: add    rsp, 0x38
0020911c: pop    rdi
0020911d: pop    rsi
0020911e: pop    rbp
0020911f: pop    rbx
00209120: ret    
00209121: call   0x182f60c50
00209126: int3   
00209127: int3   
