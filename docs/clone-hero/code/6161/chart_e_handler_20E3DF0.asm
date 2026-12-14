020e3df0: mov    qword ptr [rsp + 0x10], rbx
020e3df5: mov    qword ptr [rsp + 0x20], r9
020e3dfa: push   rbp
020e3dfb: push   rsi
020e3dfc: push   rdi
020e3dfd: push   r12
020e3dff: push   r13
020e3e01: push   r14
020e3e03: push   r15
020e3e05: lea    rbp, [rsp - 0x1f]
020e3e0a: sub    rsp, 0x90
020e3e11: cmp    byte ptr [rip + 0x1e4cfa3], 0            ; [0x3f30dbb] (bss)
020e3e18: mov    rbx, r9
020e3e1b: mov    r13, r8
020e3e1e: mov    r15, rdx
020e3e21: mov    r14, rcx
020e3e24: jne    0x1820e3ecd
020e3e2a: lea    rcx, [rip + 0x1c06f07]                   ; [0x3cead38] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.get_Count()
020e3e31: call   0x182f719d0
020e3e36: lea    rcx, [rip + 0x1c06fbb]                   ; [0x3ceadf8] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.get_Item()
020e3e3d: call   0x182f719d0
020e3e42: lea    rcx, [rip + 0x1c3edaf]                   ; [0x3d22bf8] metamethod:Method$System.MemoryExtensions.StartsWith<char>()
020e3e49: call   0x182f719d0
020e3e4e: lea    rcx, [rip + 0x1bd6d0b]                   ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
020e3e55: call   0x182f719d0
020e3e5a: lea    rcx, [rip + 0x1c284b7]                   ; [0x3d0c318] metamethod:Method$ʳʲʿʵʶʻʽʶˁʷʳ<int>.ʴʸʲʾʹˀʿʳʴʸʷ()
020e3e61: call   0x182f719d0
020e3e66: lea    rcx, [rip + 0x1c2856b]                   ; [0x3d0c3d8] metamethod:Method$ʳʲʿʵʶʻʽʶˁʷʳ<int>.ʵʼʼʺʷˁʼʹʿˁʷ()
020e3e6d: call   0x182f719d0
020e3e72: lea    rcx, [rip + 0x1bc917f]                   ; [0x3cacff8] meta:ʶʸʻʻʷˁʳʳʻʽʴ_TypeInfo
020e3e79: call   0x182f719d0
020e3e7e: lea    rcx, [rip + 0x1bcab23]                   ; [0x3cae9a8] meta:ʷʿʽʽʵʻʶʹʼʼʺ_TypeInfo
020e3e85: call   0x182f719d0
020e3e8a: lea    rcx, [rip + 0x1bcd147]                   ; [0x3cb0fd8] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
020e3e91: call   0x182f719d0
020e3e96: lea    rcx, [rip + 0x1befd9b]                   ; [0x3cd3c38] str:'solo'
020e3e9d: call   0x182f719d0
020e3ea2: lea    rcx, [rip + 0x1c1e797]                   ; [0x3d02640] str:'mix'
020e3ea9: call   0x182f719d0
020e3eae: lea    rcx, [rip + 0x1bf1983]                   ; [0x3cd5838] str:'soloend'
020e3eb5: call   0x182f719d0
020e3eba: lea    rcx, [rip + 0x1c39567]                   ; [0x3d1d428] str:'[mix'
020e3ec1: call   0x182f719d0
020e3ec6: mov    byte ptr [rip + 0x1e4ceee], 1            ; [0x3f30dbb] (bss)
020e3ecd: mov    rcx, qword ptr [rip + 0x1bc9124]         ; [0x3cacff8] meta:ʶʸʻʻʷˁʳʳʻʽʴ_TypeInfo
020e3ed4: xor    eax, eax
020e3ed6: movsxd r12, dword ptr [rbx + 8]
020e3eda: xorps  xmm0, xmm0
020e3edd: mov    rsi, qword ptr [r14]
020e3ee0: mov    ebx, dword ptr [rbx + 8]
020e3ee3: movups xmmword ptr [rbp - 0x11], xmm0
020e3ee7: mov    qword ptr [rbp - 1], rax
020e3eeb: mov    dword ptr [rbp + 0x5f], eax
020e3eee: cmp    dword ptr [rcx + 0xe0], eax
020e3ef4: jne    0x1820e3efb
020e3ef6: call   0x182f71d10
020e3efb: cmp    byte ptr [rip + 0x1e418e0], 0            ; [0x3f257e2] (bss)
020e3f02: mov    edi, dword ptr [r14 + 8]
020e3f06: jne    0x1820e3f1b
020e3f08: lea    rcx, [rip + 0x1bd6fd9]                   ; [0x3cbaee8] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
020e3f0f: call   0x182f719d0
020e3f14: mov    byte ptr [rip + 0x1e418c7], 1            ; [0x3f257e2] (bss)
020e3f1b: movaps xmmword ptr [rsp + 0x80], xmm6
020e3f23: cmp    ebx, edi
020e3f25: jge    0x1820e3f60
020e3f27: cmp    ebx, edi
020e3f29: jae    0x1820e44d5
020e3f2f: movsxd rax, ebx
020e3f32: movzx  edx, word ptr [rsi + rax*2]
020e3f36: cmp    dx, 0xa
020e3f3a: je     0x1820e3f60
020e3f3c: lea    ecx, [rbx + 1]
020e3f3f: cmp    dx, 0xd
020e3f43: jne    0x1820e3f5a
020e3f45: cmp    ecx, edi
020e3f47: jge    0x1820e3f5a
020e3f49: jae    0x1820e44d5
020e3f4f: movsxd rax, ebx
020e3f52: cmp    word ptr [rsi + rax*2 + 2], 0xa
020e3f58: je     0x1820e3f60
020e3f5a: mov    ebx, ecx
020e3f5c: cmp    ecx, edi
020e3f5e: jl     0x1820e3f27
020e3f60: mov    rax, qword ptr [rbp + 0x77]
020e3f64: mov    dword ptr [rax + 8], ebx
020e3f67: sub    ebx, r12d
020e3f6a: mov    rsi, qword ptr [rip + 0x1bd6bef]         ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
020e3f71: cmp    r12d, edi
020e3f74: ja     0x1820e3f7f
020e3f76: mov    eax, edi
020e3f78: sub    eax, r12d
020e3f7b: cmp    ebx, eax
020e3f7d: jbe    0x1820e3f86
020e3f7f: xor    ecx, ecx
020e3f81: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
020e3f86: mov    rax, qword ptr [r14]
020e3f89: mov    rcx, qword ptr [rsi + 0x20]
020e3f8d: lea    rdi, [rax + r12*2]
020e3f91: xor    r12d, r12d
020e3f94: test   byte ptr [rcx + 0x135], 1
020e3f9b: mov    dword ptr [rbp - 0x35], r12d
020e3f9f: jne    0x1820e3fa6
020e3fa1: call   0x182f76a10
020e3fa6: mov    qword ptr [rbp - 0x41], rdi
020e3faa: lea    rdx, [rbp - 0x41]
020e3fae: mov    dword ptr [rbp - 0x39], ebx
020e3fb1: lea    rcx, [rbp - 0x21]
020e3fb5: movaps xmm0, xmmword ptr [rbp - 0x41]
020e3fb9: xor    r8d, r8d
020e3fbc: movdqa xmmword ptr [rbp - 0x41], xmm0
020e3fc1: call   0x181b63c90                              ; System.MemoryExtensions$$Trim
020e3fc6: mov    r14, qword ptr [rbp + 0x77]
020e3fca: cmp    byte ptr [r14 + 0xc], r12b
020e3fce: jne    0x1820e4267
020e3fd4: cmp    byte ptr [rip + 0x1e3fad4], r12b         ; [0x3f23aaf] (bss)
020e3fdb: movups xmm6, xmmword ptr [rax]
020e3fde: mov    rbx, qword ptr [rip + 0x1c39443]         ; [0x3d1d428] str:'[mix'
020e3fe5: movaps xmmword ptr [rbp - 0x21], xmm6
020e3fe9: jne    0x1820e3ffe
020e3feb: lea    rcx, [rip + 0x1bd6736]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
020e3ff2: call   0x182f719d0
020e3ff7: mov    byte ptr [rip + 0x1e3fab1], 1            ; [0x3f23aaf] (bss)
020e3ffe: test   rbx, rbx
020e4001: je     0x1820e4021
020e4003: xor    edx, edx
020e4005: mov    dword ptr [rbp - 0x35], r12d
020e4009: mov    rcx, rbx
020e400c: call   0x18198ea30                              ; System.String$$GetRawStringData
020e4011: mov    qword ptr [rbp - 0x41], rax
020e4015: mov    eax, dword ptr [rbx + 0x10]
020e4018: mov    dword ptr [rbp - 0x39], eax
020e401b: movaps xmm0, xmmword ptr [rbp - 0x41]
020e401f: jmp    0x1820e4024
020e4021: xorps  xmm0, xmm0
020e4024: mov    r8, qword ptr [rip + 0x1c3ebcd]          ; [0x3d22bf8] metamethod:Method$System.MemoryExtensions.StartsWith<char>()
020e402b: lea    rdx, [rbp - 0x41]
020e402f: lea    rcx, [rbp - 0x31]
020e4033: movdqa xmmword ptr [rbp - 0x41], xmm0
020e4038: movdqa xmmword ptr [rbp - 0x31], xmm6
020e403d: call   0x182c79f60
020e4042: test   al, al
020e4044: jne    0x1820e43e3
020e404a: cmp    byte ptr [rip + 0x1e3fa5e], r12b         ; [0x3f23aaf] (bss)
020e4051: mov    rbx, qword ptr [rip + 0x1c1e5e8]         ; [0x3d02640] str:'mix'
020e4058: jne    0x1820e406d
020e405a: lea    rcx, [rip + 0x1bd66c7]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
020e4061: call   0x182f719d0
020e4066: mov    byte ptr [rip + 0x1e3fa42], 1            ; [0x3f23aaf] (bss)
020e406d: test   rbx, rbx
020e4070: je     0x1820e4090
020e4072: xor    edx, edx
020e4074: mov    dword ptr [rbp - 0x35], r12d
020e4078: mov    rcx, rbx
020e407b: call   0x18198ea30                              ; System.String$$GetRawStringData
020e4080: mov    qword ptr [rbp - 0x41], rax
020e4084: mov    eax, dword ptr [rbx + 0x10]
020e4087: mov    dword ptr [rbp - 0x39], eax
020e408a: movaps xmm0, xmmword ptr [rbp - 0x41]
020e408e: jmp    0x1820e4093
020e4090: xorps  xmm0, xmm0
020e4093: mov    r8, qword ptr [rip + 0x1c3eb5e]          ; [0x3d22bf8] metamethod:Method$System.MemoryExtensions.StartsWith<char>()
020e409a: lea    rdx, [rbp - 0x31]
020e409e: lea    rcx, [rbp - 0x41]
020e40a2: movdqa xmmword ptr [rbp - 0x31], xmm0
020e40a7: movdqa xmmword ptr [rbp - 0x41], xmm6
020e40ac: call   0x182c79f60
020e40b1: test   al, al
020e40b3: jne    0x1820e43e3
020e40b9: cmp    byte ptr [rip + 0x1e3f9ef], r12b         ; [0x3f23aaf] (bss)
020e40c0: mov    rdi, qword ptr [rip + 0x1befb71]         ; [0x3cd3c38] str:'solo'
020e40c7: psrldq xmm6, 8
020e40cc: movd   ebx, xmm6
020e40d0: jne    0x1820e40e5
020e40d2: lea    rcx, [rip + 0x1bd664f]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
020e40d9: call   0x182f719d0
020e40de: mov    byte ptr [rip + 0x1e3f9ca], 1            ; [0x3f23aaf] (bss)
020e40e5: test   rdi, rdi
020e40e8: je     0x1820e4108
020e40ea: xor    edx, edx
020e40ec: mov    dword ptr [rbp - 0x35], r12d
020e40f0: mov    rcx, rdi
020e40f3: call   0x18198ea30                              ; System.String$$GetRawStringData
020e40f8: mov    qword ptr [rbp - 0x41], rax
020e40fc: mov    eax, dword ptr [rdi + 0x10]
020e40ff: mov    dword ptr [rbp - 0x39], eax
020e4102: movaps xmm6, xmmword ptr [rbp - 0x41]
020e4106: jmp    0x1820e410b
020e4108: xorps  xmm6, xmm6
020e410b: mov    rcx, qword ptr [rip + 0x1bccec6]         ; [0x3cb0fd8] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
020e4112: movdqa xmm0, xmm6
020e4116: psrldq xmm0, 8
020e411b: movq   rdi, xmm0
020e4120: cmp    dword ptr [rcx + 0xe0], r12d
020e4127: jne    0x1820e412e
020e4129: call   0x182f71d10
020e412e: cmp    byte ptr [rip + 0x1e4ccb0], r12b         ; [0x3f30de5] (bss)
020e4135: jne    0x1820e4156
020e4137: lea    rcx, [rip + 0x1bfadd2]                   ; [0x3cdef10] meta:char_TypeInfo
020e413e: call   0x182f719d0
020e4143: lea    rcx, [rip + 0x1bd6d9e]                   ; [0x3cbaee8] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
020e414a: call   0x182f719d0
020e414f: mov    byte ptr [rip + 0x1e4cc8f], 1            ; [0x3f30de5] (bss)
020e4156: mov    rsi, qword ptr [rbp - 0x21]
020e415a: cmp    ebx, edi
020e415c: jne    0x1820e42b0
020e4162: movq   r8, xmm6
020e4167: mov    edx, r12d
020e416a: cmp    r12d, ebx
020e416d: jge    0x1820e4199
020e416f: nop    
020e4170: cmp    edx, ebx
020e4172: jae    0x1820e44d5
020e4178: cmp    edx, edi
020e417a: jae    0x1820e44d5
020e4180: mov    eax, edx
020e4182: mov    ecx, edx
020e4184: movzx  eax, word ptr [r8 + rax*2]
020e4189: cmp    word ptr [rsi + rcx*2], ax
020e418d: jne    0x1820e42b0
020e4193: inc    edx
020e4195: cmp    edx, ebx
020e4197: jl     0x1820e4172
020e4199: test   r15, r15
020e419c: je     0x1820e44cf
020e41a2: mov    rdx, qword ptr [r15 + 0x78]
020e41a6: test   rdx, rdx
020e41a9: je     0x1820e44cf
020e41af: mov    r8, qword ptr [rip + 0x1c28162]          ; [0x3d0c318] metamethod:Method$ʳʲʿʵʶʻʽʶˁʷʳ<int>.ʴʸʲʾʹˀʿʳʴʸʷ()
020e41b6: lea    rcx, [r14 + 0xe]
020e41ba: mov    edx, dword ptr [rdx + 0x18]
020e41bd: call   0x180fa9aa0                              ; ʳʲʿʵʶʻʽʶˁʷʳ<int>$$ʴʸʲʾʹˀʿʳʴʸʷ
020e41c2: cmp    byte ptr [rip + 0x1e4cc55], r12b         ; [0x3f30e1e] (bss)
020e41c9: jne    0x1820e41ea
020e41cb: lea    rcx, [rip + 0x1c067a6]                   ; [0x3cea978] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.Add()
020e41d2: call   0x182f719d0
020e41d7: lea    rcx, [rip + 0x1c2eae2]                   ; [0x3d12cc0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʸʵʵʾʿˀʺʽʲʾˁ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e41de: call   0x182f719d0
020e41e3: mov    byte ptr [rip + 0x1e4cc34], 1            ; [0x3f30e1e] (bss)
020e41ea: mov    rcx, qword ptr [r15 + 0x40]
020e41ee: test   rcx, rcx
020e41f1: je     0x1820e44cf
020e41f7: mov    rdx, qword ptr [rip + 0x1c2eac2]         ; [0x3d12cc0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʸʵʵʾʿˀʺʽʲʾˁ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e41fe: mov    rbx, qword ptr [r15 + 0x78]
020e4202: call   0x180ff4e40                              ; ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<object>$$ʺʹʽʳʵʼʺʾʾʷʿ
020e4207: test   rax, rax
020e420a: je     0x1820e44cf
020e4210: xor    r9d, r9d
020e4213: xor    r8d, r8d
020e4216: mov    rdx, r13
020e4219: mov    rcx, rax
020e421c: call   0x1820ccc40                              ; ʵʷʳˁʶʺʼʲʵʴʴ$$ʲˀʺʷʲʸʳʶʴʾʳ
020e4221: mov    r9, rax
020e4224: test   rbx, rbx
020e4227: je     0x1820e44cf
020e422d: mov    rax, qword ptr [rip + 0x1c06744]         ; [0x3cea978] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.Add()
020e4234: inc    dword ptr [rbx + 0x1c]
020e4237: mov    rcx, qword ptr [rbx + 0x10]
020e423b: test   rcx, rcx
020e423e: je     0x1820e44cf
020e4244: movsxd rdx, dword ptr [rbx + 0x18]
020e4248: cmp    edx, dword ptr [rcx + 0x18]
020e424b: jb     0x1820e428a
020e424d: mov    rax, qword ptr [rax + 0x20]
020e4251: mov    rdx, r9
020e4254: mov    rcx, rbx
020e4257: mov    r8, qword ptr [rax + 0xc0]
020e425e: mov    r8, qword ptr [r8 + 0x70]
020e4262: call   0x180785510                              ; System.Collections.Generic.List<object>$$AddWithResize
020e4267: movaps xmm6, xmmword ptr [rsp + 0x80]
020e426f: mov    rbx, qword ptr [rsp + 0xd8]
020e4277: add    rsp, 0x90
020e427e: pop    r15
020e4280: pop    r14
020e4282: pop    r13
020e4284: pop    r12
020e4286: pop    rdi
020e4287: pop    rsi
020e4288: pop    rbp
020e4289: ret    
020e428a: lea    eax, [rdx + 1]
020e428d: mov    dword ptr [rbx + 0x18], eax
020e4290: cmp    edx, dword ptr [rcx + 0x18]
020e4293: jae    0x1820e44d5
020e4299: mov    qword ptr [rcx + rdx*8 + 0x20], r9
020e429e: lea    rcx, [rcx + rdx*8]
020e42a2: add    rcx, 0x20
020e42a6: mov    rdx, r9
020e42a9: call   0x182f70bf0
020e42ae: jmp    0x1820e4267
020e42b0: cmp    byte ptr [rip + 0x1e3f7f8], r12b         ; [0x3f23aaf] (bss)
020e42b7: mov    rdi, qword ptr [rip + 0x1bf157a]         ; [0x3cd5838] str:'soloend'
020e42be: jne    0x1820e42d3
020e42c0: lea    rcx, [rip + 0x1bd6461]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
020e42c7: call   0x182f719d0
020e42cc: mov    byte ptr [rip + 0x1e3f7dc], 1            ; [0x3f23aaf] (bss)
020e42d3: test   rdi, rdi
020e42d6: je     0x1820e42f6
020e42d8: xor    edx, edx
020e42da: mov    dword ptr [rbp - 0x35], r12d
020e42de: mov    rcx, rdi
020e42e1: call   0x18198ea30                              ; System.String$$GetRawStringData
020e42e6: mov    qword ptr [rbp - 0x41], rax
020e42ea: mov    eax, dword ptr [rdi + 0x10]
020e42ed: mov    dword ptr [rbp - 0x39], eax
020e42f0: movaps xmm6, xmmword ptr [rbp - 0x41]
020e42f4: jmp    0x1820e42f9
020e42f6: xorps  xmm6, xmm6
020e42f9: mov    rcx, qword ptr [rip + 0x1bcccd8]         ; [0x3cb0fd8] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
020e4300: movdqa xmm0, xmm6
020e4304: psrldq xmm0, 8
020e4309: movq   rdi, xmm0
020e430e: cmp    dword ptr [rcx + 0xe0], r12d
020e4315: jne    0x1820e431c
020e4317: call   0x182f71d10
020e431c: cmp    byte ptr [rip + 0x1e4cac2], r12b         ; [0x3f30de5] (bss)
020e4323: jne    0x1820e4344
020e4325: lea    rcx, [rip + 0x1bfabe4]                   ; [0x3cdef10] meta:char_TypeInfo
020e432c: call   0x182f719d0
020e4331: lea    rcx, [rip + 0x1bd6bb0]                   ; [0x3cbaee8] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
020e4338: call   0x182f719d0
020e433d: mov    byte ptr [rip + 0x1e4caa1], 1            ; [0x3f30de5] (bss)
020e4344: cmp    ebx, edi
020e4346: jne    0x1820e4267
020e434c: movq   r8, xmm6
020e4351: mov    edx, r12d
020e4354: cmp    r12d, ebx
020e4357: jge    0x1820e4389
020e4359: nop    dword ptr [rax]
020e4360: cmp    edx, ebx
020e4362: jae    0x1820e44d5
020e4368: cmp    edx, edi
020e436a: jae    0x1820e44d5
020e4370: mov    eax, edx
020e4372: mov    ecx, edx
020e4374: movzx  eax, word ptr [r8 + rax*2]
020e4379: cmp    word ptr [rsi + rcx*2], ax
020e437d: jne    0x1820e4267
020e4383: inc    edx
020e4385: cmp    edx, ebx
020e4387: jl     0x1820e4362
020e4389: mov    r8, qword ptr [rip + 0x1c28048]          ; [0x3d0c3d8] metamethod:Method$ʳʲʿʵʶʻʽʶˁʷʳ<int>.ʵʼʼʺʷˁʼʹʿˁʷ()
020e4390: lea    rcx, [r14 + 0xe]
020e4394: lea    rdx, [rbp + 0x5f]
020e4398: call   0x180faa470                              ; ʳʲʿʵʶʻʽʶˁʷʳ<int>$$ʵʼʼʺʷˁʼʹʿˁʷ
020e439d: test   al, al
020e439f: je     0x1820e4267
020e43a5: test   r15, r15
020e43a8: je     0x1820e44cf
020e43ae: mov    rcx, qword ptr [r15 + 0x78]
020e43b2: test   rcx, rcx
020e43b5: je     0x1820e44cf
020e43bb: mov    r8, qword ptr [rip + 0x1c06a36]          ; [0x3ceadf8] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.get_Item()
020e43c2: mov    edx, dword ptr [rbp + 0x5f]
020e43c5: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
020e43ca: test   rax, rax
020e43cd: je     0x1820e44cf
020e43d3: sub    r13, qword ptr [rax + 0x10]
020e43d7: inc    r13
020e43da: mov    qword ptr [rax + 0x18], r13
020e43de: jmp    0x1820e4267
020e43e3: mov    rcx, qword ptr [rip + 0x1bca5be]         ; [0x3cae9a8] meta:ʷʿʽʽʵʻʶʹʼʼʺ_TypeInfo
020e43ea: cmp    dword ptr [rcx + 0xe0], r12d
020e43f1: jne    0x1820e43f8
020e43f3: call   0x182f71d10
020e43f8: xor    r9d, r9d
020e43fb: movdqa xmmword ptr [rbp - 0x21], xmm6
020e4400: lea    r8, [rbp - 0x11]
020e4404: mov    rdx, r13
020e4407: lea    rcx, [rbp - 0x21]
020e440b: call   0x1821554e0                              ; ʷʿʽʽʵʻʶʹʼʼʺ$$ʴʼʻʹʾʲʼʹʷʸʳ
020e4410: test   al, al
020e4412: je     0x1820e4267
020e4418: test   r15, r15
020e441b: je     0x1820e44cf
020e4421: movzx  edi, byte ptr [rbp - 0x11]
020e4425: cmp    dil, byte ptr [r15 + 0x59]
020e4429: jne    0x1820e4267
020e442f: cmp    byte ptr [rip + 0x1e4c9e7], r12b         ; [0x3f30e1d] (bss)
020e4436: mov    rsi, qword ptr [rbp - 9]
020e443a: mov    r14, qword ptr [rbp - 1]
020e443e: jne    0x1820e445f
020e4440: lea    rcx, [rip + 0x1c02881]                   ; [0x3ce6cc8] metamethod:Method$System.Collections.Generic.List<ʲˀʿʹʹʻʵʺʴʻʷ>.Add()
020e4447: call   0x182f719d0
020e444c: lea    rcx, [rip + 0x1c2d26d]                   ; [0x3d116c0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʲˀʿʹʹʻʵʺʴʻʷ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e4453: call   0x182f719d0
020e4458: mov    byte ptr [rip + 0x1e4c9be], 1            ; [0x3f30e1d] (bss)
020e445f: mov    rcx, qword ptr [r15 + 0x28]
020e4463: test   rcx, rcx
020e4466: je     0x1820e44cf
020e4468: mov    rdx, qword ptr [rip + 0x1c2d251]         ; [0x3d116c0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʲˀʿʹʹʻʵʺʴʻʷ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e446f: mov    rbx, qword ptr [r15 + 0x90]
020e4476: call   0x180ff4e40                              ; ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<object>$$ʺʹʽʳʵʼʺʾʾʷʿ
020e447b: test   rax, rax
020e447e: je     0x1820e44cf
020e4480: mov    r9, r14
020e4483: mov    qword ptr [rsp + 0x20], r12
020e4488: mov    r8, rsi
020e448b: movzx  edx, dil
020e448f: mov    rcx, rax
020e4492: call   0x1821671d0                              ; ʲˀʿʹʹʻʵʺʴʻʷ$$ʺʹʻʷʹʸʵˁʻʴʺ
020e4497: mov    r9, rax
020e449a: test   rbx, rbx
020e449d: je     0x1820e44cf
020e449f: mov    rax, qword ptr [rip + 0x1c02822]         ; [0x3ce6cc8] metamethod:Method$System.Collections.Generic.List<ʲˀʿʹʹʻʵʺʴʻʷ>.Add()
020e44a6: inc    dword ptr [rbx + 0x1c]
020e44a9: mov    rcx, qword ptr [rbx + 0x10]
020e44ad: test   rcx, rcx
020e44b0: je     0x1820e44cf
020e44b2: movsxd rdx, dword ptr [rbx + 0x18]
020e44b6: cmp    edx, dword ptr [rcx + 0x18]
020e44b9: jae    0x1820e424d
020e44bf: lea    eax, [rdx + 1]
020e44c2: mov    dword ptr [rbx + 0x18], eax
020e44c5: cmp    edx, dword ptr [rcx + 0x18]
020e44c8: jae    0x1820e44d5
020e44ca: jmp    0x1820e4299
020e44cf: call   0x182f71c70
020e44d4: int3   
020e44d5: call   0x182f71c60
020e44da: int3   
020e44db: int3   
