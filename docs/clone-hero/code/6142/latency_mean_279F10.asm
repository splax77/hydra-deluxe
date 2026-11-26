00279f10: mov    qword ptr [rsp + 0x10], rbx
00279f15: push   rdi
00279f16: sub    rsp, 0x80
00279f1d: movaps xmmword ptr [rsp + 0x70], xmm6
00279f22: movaps xmmword ptr [rsp + 0x60], xmm7
00279f27: mov    rbx, rcx
00279f2a: cmp    byte ptr [rip + 0x3c937d3], 0            ; [0x3f0d704] (bss)
00279f31: jne    0x180279f6a
00279f33: lea    rcx, [rip + 0x3a4812e]                   ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
00279f3a: call   0x182f609b0
00279f3f: lea    rcx, [rip + 0x3a481e2]                   ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
00279f46: call   0x182f609b0
00279f4b: lea    rcx, [rip + 0x3a48296]                   ; [0x3cc21e8] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Current()
00279f52: call   0x182f609b0
00279f57: lea    rcx, [rip + 0x3a5ca42]                   ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
00279f5e: call   0x182f609b0
00279f63: mov    byte ptr [rip + 0x3c9379a], 1            ; [0x3f0d704] (bss)
00279f6a: xorps  xmm0, xmm0
00279f6d: xor    eax, eax
00279f6f: movups xmmword ptr [rsp + 0x40], xmm0
00279f74: mov    qword ptr [rsp + 0x50], rax
00279f79: test   rbx, rbx
00279f7c: je     0x18027a092
00279f82: xorps  xmm7, xmm7
00279f85: xorps  xmm6, xmm6
00279f88: movsd  qword ptr [rsp + 0xa0], xmm6
00279f91: xor    edi, edi
00279f93: mov    dword ptr [rsp + 0x90], edi
00279f9a: mov    r8, qword ptr [rip + 0x3a5c9ff]          ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
00279fa1: mov    rdx, rbx
00279fa4: lea    rcx, [rsp + 0x28]
00279fa9: call   0x18071c480                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
00279fae: movups xmm0, xmmword ptr [rsp + 0x28]
00279fb3: movups xmmword ptr [rsp + 0x40], xmm0
00279fb8: movsd  xmm1, qword ptr [rsp + 0x38]
00279fbe: movsd  qword ptr [rsp + 0x50], xmm1
00279fc4: mov    qword ptr [rsp + 0x28], rdi
00279fc9: lea    rbx, [rsp + 0x40]
00279fce: mov    qword ptr [rsp + 0x30], rbx
00279fd3: mov    rdx, qword ptr [rip + 0x3a4814e]         ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
00279fda: lea    rcx, [rsp + 0x40]
00279fdf: call   0x1814fb3b0                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
00279fe4: test   al, al
00279fe6: je     0x18027a020
00279fe8: mov    rax, qword ptr [rsp + 0x50]
00279fed: test   rax, rax
00279ff0: je     0x18027a098
00279ff6: movsd  xmm0, qword ptr [rax + 0x18]
00279ffb: ucomisd xmm0, xmm7
00279fff: jp     0x18027a003
0027a001: je     0x180279fd3
0027a003: subsd  xmm0, qword ptr [rax + 0x10]
0027a008: addsd  xmm6, xmm0
0027a00c: movsd  qword ptr [rsp + 0xa0], xmm6
0027a015: inc    edi
0027a017: mov    dword ptr [rsp + 0x90], edi
0027a01e: jmp    0x180279fd3
0027a020: mov    rdx, qword ptr [rip + 0x3a48041]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
0027a027: mov    rcx, rbx
0027a02a: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0027a02f: jmp    0x18027a05f
0027a031: mov    rdx, qword ptr [rip + 0x3a48030]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
0027a038: mov    rcx, qword ptr [rsp + 0x30]
0027a03d: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0027a042: mov    rcx, qword ptr [rsp + 0x28]
0027a047: test   rcx, rcx
0027a04a: jne    0x18027a09e
0027a04c: movsd  xmm6, qword ptr [rsp + 0xa0]
0027a055: mov    edi, dword ptr [rsp + 0x90]
0027a05c: xorps  xmm7, xmm7
0027a05f: test   edi, edi
0027a061: je     0x18027a08d
0027a063: movd   xmm0, edi
0027a067: cvtdq2pd xmm0, xmm0
0027a06b: divsd  xmm6, xmm0
0027a06f: movaps xmm0, xmm6
0027a072: mov    rbx, qword ptr [rsp + 0x98]
0027a07a: movaps xmm6, xmmword ptr [rsp + 0x70]
0027a07f: movaps xmm7, xmmword ptr [rsp + 0x60]
0027a084: add    rsp, 0x80
0027a08b: pop    rdi
0027a08c: ret    
0027a08d: movaps xmm0, xmm7
0027a090: jmp    0x18027a072
0027a092: call   0x182f60c50
0027a097: nop    
0027a098: call   0x182f60c50
0027a09d: nop    
0027a09e: call   0x182f60ce0
0027a0a3: int3   
0027a0a4: int3   
