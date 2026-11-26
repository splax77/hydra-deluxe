0027a0b0: mov    rax, rsp
0027a0b3: mov    qword ptr [rax + 0x10], rbx
0027a0b7: push   rdi
0027a0b8: sub    rsp, 0xa0
0027a0bf: movaps xmmword ptr [rax - 0x18], xmm6
0027a0c3: movaps xmmword ptr [rax - 0x28], xmm7
0027a0c7: movaps xmmword ptr [rax - 0x38], xmm8
0027a0cc: movaps xmmword ptr [rax - 0x48], xmm9
0027a0d1: mov    rbx, rcx
0027a0d4: cmp    byte ptr [rip + 0x3c93628], 0            ; [0x3f0d703] (bss)
0027a0db: jne    0x18027a114
0027a0dd: lea    rcx, [rip + 0x3a47f84]                   ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
0027a0e4: call   0x182f609b0
0027a0e9: lea    rcx, [rip + 0x3a48038]                   ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
0027a0f0: call   0x182f609b0
0027a0f5: lea    rcx, [rip + 0x3a480ec]                   ; [0x3cc21e8] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Current()
0027a0fc: call   0x182f609b0
0027a101: lea    rcx, [rip + 0x3a5c898]                   ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
0027a108: call   0x182f609b0
0027a10d: mov    byte ptr [rip + 0x3c935ef], 1            ; [0x3f0d703] (bss)
0027a114: xorps  xmm0, xmm0
0027a117: xor    eax, eax
0027a119: movups xmmword ptr [rsp + 0x40], xmm0
0027a11e: mov    qword ptr [rsp + 0x50], rax
0027a123: xor    edx, edx
0027a125: mov    rcx, rbx
0027a128: call   0x180279f10                              ; ʵʾʴʲʷˀʽʸʴʻʽ$$ʷˀʾʸʶʸʷʸʻʲˁ
0027a12d: movaps xmm7, xmm0
0027a130: xor    r8d, r8d
0027a133: movaps xmm1, xmm0
0027a136: mov    rcx, rbx
0027a139: call   0x180279d10                              ; ʵʾʴʲʷˀʽʸʴʻʽ$$ʶʳʽʳʵʴʶʳʶˁʻ
0027a13e: movaps xmm8, xmm0
0027a142: test   rbx, rbx
0027a145: je     0x18027a28b
0027a14b: xorps  xmm9, xmm9
0027a14f: xorps  xmm6, xmm6
0027a152: movsd  qword ptr [rsp + 0xc0], xmm6
0027a15b: xor    edi, edi
0027a15d: mov    dword ptr [rsp + 0xb0], edi
0027a164: mov    r8, qword ptr [rip + 0x3a5c835]          ; [0x3cd69a0] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.GetEnumerator()
0027a16b: mov    rdx, rbx
0027a16e: lea    rcx, [rsp + 0x28]
0027a173: call   0x18071c480                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
0027a178: movups xmm0, xmmword ptr [rsp + 0x28]
0027a17d: movups xmmword ptr [rsp + 0x40], xmm0
0027a182: movsd  xmm1, qword ptr [rsp + 0x38]
0027a188: movsd  qword ptr [rsp + 0x50], xmm1
0027a18e: mov    qword ptr [rsp + 0x28], rdi
0027a193: lea    rbx, [rsp + 0x40]
0027a198: mov    qword ptr [rsp + 0x30], rbx
0027a19d: nop    dword ptr [rax]
0027a1a0: mov    rdx, qword ptr [rip + 0x3a47f81]         ; [0x3cc2128] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.MoveNext()
0027a1a7: lea    rcx, [rsp + 0x40]
0027a1ac: call   0x1814fb3b0                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
0027a1b1: test   al, al
0027a1b3: je     0x18027a20d
0027a1b5: mov    rax, qword ptr [rsp + 0x50]
0027a1ba: test   rax, rax
0027a1bd: je     0x18027a291
0027a1c3: movsd  xmm0, qword ptr [rax + 0x18]
0027a1c8: ucomisd xmm0, xmm9
0027a1cd: jp     0x18027a1d1
0027a1cf: je     0x18027a1a0
0027a1d1: movaps xmm1, xmm0
0027a1d4: subsd  xmm1, qword ptr [rax + 0x10]
0027a1d9: movaps xmm0, xmm7
0027a1dc: subsd  xmm0, xmm8
0027a1e1: comisd xmm1, xmm0
0027a1e5: jb     0x18027a1a0
0027a1e7: movaps xmm0, xmm8
0027a1eb: addsd  xmm0, xmm7
0027a1ef: comisd xmm0, xmm1
0027a1f3: jb     0x18027a1a0
0027a1f5: addsd  xmm6, xmm1
0027a1f9: movsd  qword ptr [rsp + 0xc0], xmm6
0027a202: inc    edi
0027a204: mov    dword ptr [rsp + 0xb0], edi
0027a20b: jmp    0x18027a1a0
0027a20d: mov    rdx, qword ptr [rip + 0x3a47e54]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
0027a214: mov    rcx, rbx
0027a217: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0027a21c: jmp    0x18027a24d
0027a21e: mov    rdx, qword ptr [rip + 0x3a47e43]         ; [0x3cc2068] metamethod:Method$System.Collections.Generic.List.Enumerator<ʽʼˀʾʲʻˀʵʵʺˁ>.Dispose()
0027a225: mov    rcx, qword ptr [rsp + 0x30]
0027a22a: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0027a22f: mov    rcx, qword ptr [rsp + 0x28]
0027a234: test   rcx, rcx
0027a237: jne    0x18027a297
0027a239: movsd  xmm6, qword ptr [rsp + 0xc0]
0027a242: mov    edi, dword ptr [rsp + 0xb0]
0027a249: xorps  xmm9, xmm9
0027a24d: test   edi, edi
0027a24f: je     0x18027a285
0027a251: movd   xmm1, edi
0027a255: cvtdq2pd xmm1, xmm1
0027a259: divsd  xmm6, xmm1
0027a25d: movaps xmm0, xmm6
0027a260: lea    r11, [rsp + 0xa0]
0027a268: mov    rbx, qword ptr [r11 + 0x18]
0027a26c: movaps xmm6, xmmword ptr [r11 - 0x10]
0027a271: movaps xmm7, xmmword ptr [r11 - 0x20]
0027a276: movaps xmm8, xmmword ptr [r11 - 0x30]
0027a27b: movaps xmm9, xmmword ptr [r11 - 0x40]
0027a280: mov    rsp, r11
0027a283: pop    rdi
0027a284: ret    
0027a285: movaps xmm0, xmm9
0027a289: jmp    0x18027a260
0027a28b: call   0x182f60c50
0027a290: nop    
0027a291: call   0x182f60c50
0027a296: nop    
0027a297: call   0x182f60ce0
0027a29c: int3   
0027a29d: int3   
