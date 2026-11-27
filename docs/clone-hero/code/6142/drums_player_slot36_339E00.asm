00339e00: mov    qword ptr [rsp + 8], rbx
00339e05: push   rdi
00339e06: sub    rsp, 0x40
00339e0a: cmp    byte ptr [rip + 0x3bd41af], 0            ; [0x3f0dfc0] (bss)
00339e11: mov    rdi, r8
00339e14: movaps xmmword ptr [rsp + 0x30], xmm6
00339e19: mov    rbx, rcx
00339e1c: movaps xmm6, xmm1
00339e1f: jne    0x180339e34
00339e21: lea    rcx, [rip + 0x399df30]                   ; [0x3cd7d58] metamethod:Method$BasePlayer<ʾʸʸʻʷʸˁʾˁʽʸ>.ʶʿʵʴʷʲʸʺʸʳʸ()
00339e28: call   0x182f609b0
00339e2d: mov    byte ptr [rip + 0x3bd418c], 1            ; [0x3f0dfc0] (bss)
00339e34: cmp    qword ptr [rbx + 0x1f0], 0
00339e3c: je     0x180339e73
00339e3e: mov    rdx, qword ptr [rbx + 0x1f0]
00339e45: mov    r9, rdi
00339e48: mov    rax, qword ptr [rip + 0x399df09]         ; [0x3cd7d58] metamethod:Method$BasePlayer<ʾʸʸʻʷʸˁʾˁʽʸ>.ʶʿʵʴʷʲʸʺʸʳʸ()
00339e4f: movaps xmm2, xmm6
00339e52: mov    rcx, rbx
00339e55: mov    qword ptr [rsp + 0x20], rax
00339e5a: mov    rdx, qword ptr [rdx + 0x60]
00339e5e: call   0x181166be0                              ; BasePlayer<ʾʸʸʻʷʸˁʾˁʽʸ>$$ʶʿʵʴʷʲʸʺʸʳʸ
00339e63: mov    rbx, qword ptr [rsp + 0x50]
00339e68: movaps xmm6, xmmword ptr [rsp + 0x30]
00339e6d: add    rsp, 0x40
00339e71: pop    rdi
00339e72: ret    
00339e73: mov    rbx, qword ptr [rsp + 0x50]
00339e78: xor    al, al
00339e7a: movaps xmm6, xmmword ptr [rsp + 0x30]
00339e7f: mov    qword ptr [rdi], 0
00339e86: add    rsp, 0x40
00339e8a: pop    rdi
00339e8b: ret    
00339e8c: int3   
