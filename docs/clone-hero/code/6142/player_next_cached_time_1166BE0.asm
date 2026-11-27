01166be0: mov    qword ptr [rsp + 8], rbx
01166be5: push   rdi
01166be6: sub    rsp, 0x50
01166bea: movaps xmmword ptr [rsp + 0x40], xmm6
01166bef: movaps xmm6, xmm2
01166bf2: mov    rdi, r9
01166bf5: mov    rbx, rcx
01166bf8: test   rdx, rdx
01166bfb: je     0x181166c8e
01166c01: mov    eax, dword ptr [rdx + 0x18]
01166c04: cmp    dword ptr [rcx + 0x84], eax
01166c0a: jge    0x181166c75
01166c0c: mov    rax, qword ptr [rsp + 0x80]
01166c14: mov    r8, qword ptr [rax + 0x20]
01166c18: mov    r9, qword ptr [r8 + 0xc0]
01166c1f: mov    r8d, dword ptr [rcx + 0x84]
01166c26: lea    rcx, [rsp + 0x20]
01166c2b: mov    r9, qword ptr [r9 + 0x60]
01166c2f: call   0x180707d00                              ; System.Collections.Generic.List<ʿʻʾʿʳʷʿʷʼʽʲ.ʽʽʾˀʼʲʿʴʶˀʺ>$$get_Item
01166c34: movsd  xmm0, qword ptr [rsp + 0x30]
01166c3a: comisd xmm6, xmm0
01166c3e: jae    0x181166c59
01166c40: mov    qword ptr [rdi], 0
01166c47: xor    al, al
01166c49: mov    rbx, qword ptr [rsp + 0x60]
01166c4e: movaps xmm6, xmmword ptr [rsp + 0x40]
01166c53: add    rsp, 0x50
01166c57: pop    rdi
01166c58: ret    
01166c59: movsd  qword ptr [rdi], xmm0
01166c5d: mov    al, 1
01166c5f: inc    dword ptr [rbx + 0x84]
01166c65: mov    rbx, qword ptr [rsp + 0x60]
01166c6a: movaps xmm6, xmmword ptr [rsp + 0x40]
01166c6f: add    rsp, 0x50
01166c73: pop    rdi
01166c74: ret    
01166c75: mov    rbx, qword ptr [rsp + 0x60]
01166c7a: xor    al, al
01166c7c: movaps xmm6, xmmword ptr [rsp + 0x40]
01166c81: mov    qword ptr [r9], 0
01166c88: add    rsp, 0x50
01166c8c: pop    rdi
01166c8d: ret    
01166c8e: call   0x182f60c50
01166c93: int3   
01166c94: int3   
