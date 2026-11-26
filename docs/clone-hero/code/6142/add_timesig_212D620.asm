0212d620: mov    qword ptr [rsp + 0x20], rbp
0212d625: push   rsi
0212d626: push   r14
0212d628: push   r15
0212d62a: sub    rsp, 0x40
0212d62e: cmp    byte ptr [rip + 0x1debf4e], 0            ; [0x3f19583] (bss)
0212d635: mov    r14d, r9d
0212d638: mov    r15d, r8d
0212d63b: mov    rbp, rdx
0212d63e: mov    rsi, rcx
0212d641: jne    0x18212d67a
0212d643: lea    rcx, [rip + 0x1ba1c36]                   ; [0x3ccf280] metamethod:Method$System.Collections.Generic.List<ʵʴʻʵʶʾʵʾʳʵʺ>.Add()
0212d64a: call   0x182f609b0
0212d64f: lea    rcx, [rip + 0x1ba1e6a]                   ; [0x3ccf4c0] metamethod:Method$System.Collections.Generic.List<ʵʴʻʵʶʾʵʾʳʵʺ>.get_Count()
0212d656: call   0x182f609b0
0212d65b: lea    rcx, [rip + 0x1ba1f1e]                   ; [0x3ccf580] metamethod:Method$System.Collections.Generic.List<ʵʴʻʵʶʾʵʾʳʵʺ>.get_Item()
0212d662: call   0x182f609b0
0212d667: lea    rcx, [rip + 0x1bcb7ea]                   ; [0x3cf8e58] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʵʴʻʵʶʾʵʾʳʵʺ>.ʺʹʽʳʵʼʺʾʾʷʿ()
0212d66e: call   0x182f609b0
0212d673: mov    byte ptr [rip + 0x1debf09], 1            ; [0x3f19583] (bss)
0212d67a: mov    qword ptr [rsp + 0x60], rbx
0212d67f: mov    qword ptr [rsp + 0x68], rdi
0212d684: test   r15d, r15d
0212d687: je     0x18212d756
0212d68d: test   r14d, r14d
0212d690: je     0x18212d756
0212d696: mov    rdi, qword ptr [rsi + 0xe8]
0212d69d: test   rdi, rdi
0212d6a0: je     0x18212d7f5
0212d6a6: mov    eax, dword ptr [rdi + 0x18]
0212d6a9: test   eax, eax
0212d6ab: jle    0x18212d6c4
0212d6ad: mov    r8, qword ptr [rip + 0x1ba1ecc]          ; [0x3ccf580] metamethod:Method$System.Collections.Generic.List<ʵʴʻʵʶʾʵʾʳʵʺ>.get_Item()
0212d6b4: lea    edx, [rax - 1]
0212d6b7: mov    rcx, rdi
0212d6ba: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
0212d6bf: mov    rbx, rax
0212d6c2: jmp    0x18212d6ca
0212d6c4: xor    ebx, ebx
0212d6c6: test   eax, eax
0212d6c8: je     0x18212d6d9
0212d6ca: test   rbx, rbx
0212d6cd: je     0x18212d7f5
0212d6d3: cmp    qword ptr [rbx + 0x10], rbp
0212d6d7: je     0x18212d710
0212d6d9: mov    rcx, qword ptr [rsi + 0x18]
0212d6dd: test   rcx, rcx
0212d6e0: je     0x18212d7f5
0212d6e6: mov    rdx, qword ptr [rip + 0x1bcb76b]         ; [0x3cf8e58] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʵʴʻʵʶʾʵʾʳʵʺ>.ʺʹʽʳʵʼʺʾʾʷʿ()
0212d6ed: call   0x180fe7380                              ; ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<object>$$ʺʹʽʳʵʼʺʾʾʷʿ
0212d6f2: mov    r8, qword ptr [rip + 0x1ba1b87]          ; [0x3ccf280] metamethod:Method$System.Collections.Generic.List<ʵʴʻʵʶʾʵʾʳʵʺ>.Add()
0212d6f9: mov    rdx, rax
0212d6fc: mov    rcx, rdi
0212d6ff: mov    rbx, rax
0212d702: call   0x182c425f0
0212d707: test   rbx, rbx
0212d70a: je     0x18212d7f5
0212d710: mov    r9d, r14d
0212d713: mov    qword ptr [rsp + 0x20], 0
0212d71c: mov    r8d, r15d
0212d71f: mov    rdx, rbp
0212d722: mov    rcx, rbx
0212d725: call   0x1820fbf00                              ; ʵʴʻʵʶʾʵʾʳʵʺ$$ʺˀˀʽʻʶʼʼʼʳˁ
0212d72a: xor    r8d, r8d
0212d72d: mov    rdx, rbp
0212d730: mov    rcx, rsi
0212d733: call   0x18212b9c0                              ; ˁʿʺʲʲʹˀʴʾʻʻ$$ʳʻʵˁʺʾʹʸʻʸʿ
0212d738: mov    rdi, qword ptr [rsp + 0x68]
0212d73d: mov    rbp, qword ptr [rsp + 0x78]
0212d742: movsd  qword ptr [rbx + 0x20], xmm0
0212d747: mov    rbx, qword ptr [rsp + 0x60]
0212d74c: add    rsp, 0x40
0212d750: pop    r15
0212d752: pop    r14
0212d754: pop    rsi
0212d755: ret    
0212d756: lea    rcx, [rip + 0x1bbbe7b]                   ; [0x3ce95d8] meta:uint_TypeInfo
0212d75d: mov    dword ptr [rsp + 0x70], r15d
0212d762: call   0x182f609d0
0212d767: mov    rcx, rax
0212d76a: lea    rdx, [rsp + 0x70]
0212d76f: call   0x182f5fbe0
0212d774: lea    rcx, [rip + 0x1bbbe5d]                   ; [0x3ce95d8] meta:uint_TypeInfo
0212d77b: mov    dword ptr [rsp + 0x30], r14d
0212d780: mov    rdi, rax
0212d783: call   0x182f609d0
0212d788: mov    rcx, rax
0212d78b: lea    rdx, [rsp + 0x30]
0212d790: call   0x182f5fbe0
0212d795: lea    rcx, [rip + 0x1b77f9c]                   ; [0x3ca5738] str:'Invalid time signature value: {0}/{1}'
0212d79c: mov    rbx, rax
0212d79f: call   0x182f609d0
0212d7a4: mov    rcx, rax
0212d7a7: xor    r9d, r9d
0212d7aa: mov    r8, rbx
0212d7ad: mov    rdx, rdi
0212d7b0: call   0x181982840                              ; System.String$$Format
0212d7b5: lea    rcx, [rip + 0x1b88d24]                   ; [0x3cb64e0] meta:System.ArgumentException_TypeInfo
0212d7bc: mov    rbx, rax
0212d7bf: call   0x182f609d0
0212d7c4: mov    rcx, rax
0212d7c7: call   0x182f60c00
0212d7cc: xor    r8d, r8d
0212d7cf: mov    rdx, rbx
0212d7d2: mov    rcx, rax
0212d7d5: mov    rdi, rax
0212d7d8: call   0x181a8b6d0                              ; System.ArgumentException$$.ctor
0212d7dd: lea    rcx, [rip + 0x1b72024]                   ; [0x3c9f808] metamethod:Method$ˁʿʺʲʲʹˀʴʾʻʻ.ʼʸʼʴʺʾʵʷʽˁˀ()
0212d7e4: call   0x182f609d0
0212d7e9: mov    rdx, rax
0212d7ec: mov    rcx, rdi
0212d7ef: call   0x182f60c10
0212d7f4: int3   
0212d7f5: call   0x182f60c50
0212d7fa: int3   
0212d7fb: int3   
