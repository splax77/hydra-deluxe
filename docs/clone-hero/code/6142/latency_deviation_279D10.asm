00279d10: mov    rax, rsp
00279d13: mov    qword ptr [rax + 0x10], rbx
00279d17: push   rdi
00279d18: sub    rsp, 0x90
00279d1f: movaps xmmword ptr [rax - 0x18], xmm6
00279d23: movaps xmmword ptr [rax - 0x28], xmm7
00279d27: movaps xmmword ptr [rax - 0x38], xmm8
00279d2c: movaps xmm8, xmm1
00279d30: mov    rbx, rcx
00279d33: cmp    byte ptr [rip + 0x3c939c8], 0            ; [0x3f0d702] (bss)
00279d3a: jne    0x180279d7f
00279d3c: lea    rcx, [rip + 0x3a48325]                   ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
00279d43: call   0x182f609b0
00279d48: lea    rcx, [rip + 0x3a483d9]                   ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
00279d4f: call   0x182f609b0
00279d54: lea    rcx, [rip + 0x3a4848d]                   ; [0x3cc21e8] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Current()
00279d5b: call   0x182f609b0
00279d60: lea    rcx, [rip + 0x3a5cc39]                   ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
00279d67: call   0x182f609b0
00279d6c: lea    rcx, [rip + 0x3a289f5]                   ; [0x3ca2768] meta:System.Math_TypeInfo
00279d73: call   0x182f609b0
00279d78: mov    byte ptr [rip + 0x3c93983], 1            ; [0x3f0d702] (bss)
00279d7f: xorps  xmm0, xmm0
00279d82: xor    eax, eax
00279d84: movups xmmword ptr [rsp + 0x40], xmm0
00279d89: mov    qword ptr [rsp + 0x50], rax
00279d8e: test   rbx, rbx
00279d91: je     0x180279ef0
00279d97: xorps  xmm7, xmm7
00279d9a: xorps  xmm6, xmm6
00279d9d: movsd  qword ptr [rsp + 0xb8], xmm6
00279da6: xor    edi, edi
00279da8: mov    dword ptr [rsp + 0xa0], edi
00279daf: mov    r8, qword ptr [rip + 0x3a5cbea]          ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
00279db6: mov    rdx, rbx
00279db9: lea    rcx, [rsp + 0x28]
00279dbe: call   0x18071c480                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
00279dc3: movups xmm0, xmmword ptr [rsp + 0x28]
00279dc8: movups xmmword ptr [rsp + 0x40], xmm0
00279dcd: movsd  xmm1, qword ptr [rsp + 0x38]
00279dd3: movsd  qword ptr [rsp + 0x50], xmm1
00279dd9: mov    qword ptr [rsp + 0x28], rdi
00279dde: lea    rbx, [rsp + 0x40]
00279de3: mov    qword ptr [rsp + 0x30], rbx
00279de8: nop    dword ptr [rax + rax]
00279df0: mov    rdx, qword ptr [rip + 0x3a48331]         ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
00279df7: lea    rcx, [rsp + 0x40]
00279dfc: call   0x1814fb3b0                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
00279e01: test   al, al
00279e03: je     0x180279e46
00279e05: mov    rax, qword ptr [rsp + 0x50]
00279e0a: test   rax, rax
00279e0d: je     0x180279ef6
00279e13: movsd  xmm0, qword ptr [rax + 0x18]
00279e18: ucomisd xmm0, xmm7
00279e1c: jp     0x180279e20
00279e1e: je     0x180279df0
00279e20: subsd  xmm0, qword ptr [rax + 0x10]
00279e25: subsd  xmm0, xmm8
00279e2a: mulsd  xmm0, xmm0
00279e2e: addsd  xmm6, xmm0
00279e32: movsd  qword ptr [rsp + 0xb8], xmm6
00279e3b: inc    edi
00279e3d: mov    dword ptr [rsp + 0xa0], edi
00279e44: jmp    0x180279df0
00279e46: mov    rdx, qword ptr [rip + 0x3a4821b]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
00279e4d: mov    rcx, rbx
00279e50: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00279e55: jmp    0x180279e89
00279e57: mov    rdx, qword ptr [rip + 0x3a4820a]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
00279e5e: mov    rcx, qword ptr [rsp + 0x30]
00279e63: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00279e68: mov    rcx, qword ptr [rsp + 0x28]
00279e6d: test   rcx, rcx
00279e70: jne    0x180279efc
00279e76: movsd  xmm6, qword ptr [rsp + 0xb8]
00279e7f: mov    edi, dword ptr [rsp + 0xa0]
00279e86: xorps  xmm7, xmm7
00279e89: test   edi, edi
00279e8b: je     0x180279eeb
00279e8d: mov    rcx, qword ptr [rip + 0x3a288d4]         ; [0x3ca2768] meta:System.Math_TypeInfo
00279e94: cmp    dword ptr [rcx + 0xe0], 0
00279e9b: jne    0x180279ea2
00279e9d: call   0x182f60cf0
00279ea2: lea    eax, [rdi - 1]
00279ea5: movd   xmm0, eax
00279ea9: cvtdq2pd xmm0, xmm0
00279ead: divsd  xmm6, xmm0
00279eb1: xorps  xmm1, xmm1
00279eb4: ucomisd xmm1, xmm6
00279eb8: ja     0x180279ee1
00279eba: xorps  xmm0, xmm0
00279ebd: sqrtsd xmm0, xmm6
00279ec1: lea    r11, [rsp + 0x90]
00279ec9: mov    rbx, qword ptr [r11 + 0x18]
00279ecd: movaps xmm6, xmmword ptr [r11 - 0x10]
00279ed2: movaps xmm7, xmmword ptr [rsp + 0x70]
00279ed7: movaps xmm8, xmmword ptr [r11 - 0x30]
00279edc: mov    rsp, r11
00279edf: pop    rdi
00279ee0: ret    
00279ee1: movaps xmm0, xmm6
00279ee4: call   0x183031390
00279ee9: jmp    0x180279ec1
00279eeb: movaps xmm0, xmm7
00279eee: jmp    0x180279ec1
00279ef0: call   0x182f60c50
00279ef5: nop    
00279ef6: call   0x182f60c50
00279efb: nop    
00279efc: call   0x182f60ce0
00279f01: int3   
00279f02: int3   
