0100e6e0: mov    qword ptr [rsp + 0x10], rdx
0100e6e5: push   rbx
0100e6e6: push   rsi
0100e6e7: push   rdi
0100e6e8: push   r14
0100e6ea: sub    rsp, 0x98
0100e6f1: movaps xmmword ptr [rsp + 0x80], xmm6
0100e6f9: mov    rdi, rcx
0100e6fc: xorps  xmm0, xmm0
0100e6ff: xor    eax, eax
0100e701: movups xmmword ptr [rsp + 0x50], xmm0
0100e706: mov    qword ptr [rsp + 0x60], rax
0100e70b: mov    rcx, qword ptr [rcx + 0x2b8]
0100e712: test   rcx, rcx
0100e715: je     0x18100e86e
0100e71b: mov    rax, qword ptr [rdx + 0x20]
0100e71f: mov    r8, qword ptr [rax + 0xc0]
0100e726: mov    r8, qword ptr [r8 + 0x50]
0100e72a: mov    rdx, rcx
0100e72d: lea    rcx, [rsp + 0x68]
0100e732: call   0x18071c480                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
0100e737: movups xmm0, xmmword ptr [rsp + 0x68]
0100e73c: movups xmmword ptr [rsp + 0x50], xmm0
0100e741: movsd  xmm1, qword ptr [rsp + 0x78]
0100e747: movsd  qword ptr [rsp + 0x60], xmm1
0100e74d: mov    qword ptr [rsp + 0x68], 0
0100e756: lea    rsi, [rsp + 0x50]
0100e75b: mov    qword ptr [rsp + 0x70], rsi
0100e760: lea    r14, [rsp + 0xc8]
0100e768: mov    qword ptr [rsp + 0x78], r14
0100e76d: nop    dword ptr [rax]
0100e770: mov    rax, qword ptr [rsp + 0xc8]
0100e778: mov    rcx, qword ptr [rax + 0x20]
0100e77c: mov    rdx, qword ptr [rcx + 0xc0]
0100e783: mov    rdx, qword ptr [rdx + 0x78]
0100e787: lea    rcx, [rsp + 0x50]
0100e78c: call   0x1814fb3b0                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
0100e791: test   al, al
0100e793: je     0x18100e806
0100e795: mov    rbx, qword ptr [rsp + 0x60]
0100e79a: test   rbx, rbx
0100e79d: je     0x18100e770
0100e79f: movsd  xmm6, qword ptr [rdi + 0x100]
0100e7a7: movsd  xmm0, qword ptr [rdi + 0x2a4]
0100e7af: movsd  qword ptr [rsp + 0x40], xmm0
0100e7b5: mov    eax, dword ptr [rdi + 0x2ac]
0100e7bb: mov    dword ptr [rsp + 0x48], eax
0100e7bf: mov    rax, qword ptr [rsp + 0xc8]
0100e7c7: mov    rcx, qword ptr [rax + 0x20]
0100e7cb: mov    rax, qword ptr [rcx + 0xc0]
0100e7d2: mov    rax, qword ptr [rax + 0x10]
0100e7d6: test   byte ptr [rax + 0x135], 1
0100e7dd: jne    0x18100e7e7
0100e7df: mov    rcx, rax
0100e7e2: call   0x182f65750
0100e7e7: xor    ecx, ecx
0100e7e9: lea    rdx, [rsp + 0x40]
0100e7ee: mov    qword ptr [rsp + 0x20], rdx
0100e7f3: movaps xmm3, xmm6
0100e7f6: mov    r8, rbx
0100e7f9: mov    rdx, rax
0100e7fc: call   0x182d6e350
0100e801: jmp    0x18100e770
0100e806: mov    rax, qword ptr [r14]
0100e809: mov    rdx, qword ptr [rax + 0x20]
0100e80d: mov    rdx, qword ptr [rdx + 0xc0]
0100e814: mov    rdx, qword ptr [rdx + 0x80]
0100e81b: mov    rcx, rsi
0100e81e: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0100e823: jmp    0x18100e853
0100e825: mov    rax, qword ptr [rsp + 0x78]
0100e82a: mov    rcx, qword ptr [rax]
0100e82d: mov    rax, qword ptr [rcx + 0x20]
0100e831: mov    rdx, qword ptr [rax + 0xc0]
0100e838: mov    rdx, qword ptr [rdx + 0x80]
0100e83f: mov    rcx, qword ptr [rsp + 0x70]
0100e844: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0100e849: mov    rcx, qword ptr [rsp + 0x68]
0100e84e: test   rcx, rcx
0100e851: jne    0x18100e868
0100e853: movaps xmm6, xmmword ptr [rsp + 0x80]
0100e85b: add    rsp, 0x98
0100e862: pop    r14
0100e864: pop    rdi
0100e865: pop    rsi
0100e866: pop    rbx
0100e867: ret    
0100e868: call   0x182f60ce0
0100e86d: int3   
0100e86e: call   0x182f60c50
0100e873: int3   
0100e874: int3   
