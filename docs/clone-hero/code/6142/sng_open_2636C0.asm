002636c0: mov    qword ptr [rsp + 0x10], rbx
002636c5: mov    qword ptr [rsp + 0x20], rsi
002636ca: push   rdi
002636cb: push   r12
002636cd: push   r13
002636cf: push   r14
002636d1: push   r15
002636d3: sub    rsp, 0xc0
002636da: mov    r15, rcx
002636dd: cmp    byte ptr [rip + 0x3ca9f12], 0            ; [0x3f0d5f6] (bss)
002636e4: jne    0x180263735
002636e6: lea    rcx, [rip + 0x3a39bfb]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
002636ed: call   0x182f609b0
002636f2: lea    rcx, [rip + 0x3aa63c7]                   ; [0x3d09ac0] metamethod:Method$System.MemoryExtensions.SequenceEqual<byte>()
002636f9: call   0x182f609b0
002636fe: lea    rcx, [rip + 0x3a3dd3b]                   ; [0x3ca1440] metamethod:Method$System.ReadOnlySpan<byte>.op_Implicit()
00263705: call   0x182f609b0
0026370a: lea    rcx, [rip + 0x3a45e4f]                   ; [0x3ca9560] metamethod:Method$System.Span<byte>.op_Implicit()
00263711: call   0x182f609b0
00263716: lea    rcx, [rip + 0x3a9ed2b]                   ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
0026371d: call   0x182f609b0
00263722: lea    rcx, [rip + 0x3a304bf]                   ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
00263729: call   0x182f609b0
0026372e: mov    byte ptr [rip + 0x3ca9ec1], 1            ; [0x3f0d5f6] (bss)
00263735: xorps  xmm0, xmm0
00263738: xor    eax, eax
0026373a: movups xmmword ptr [rsp + 0x90], xmm0
00263742: movups xmmword ptr [rsp + 0xa0], xmm0
0026374a: mov    qword ptr [rsp + 0xb0], rax
00263752: xor    edx, edx
00263754: mov    rcx, r15
00263757: call   0x181b1ab40                              ; System.IO.File$$Exists
0026375c: test   al, al
0026375e: je     0x180263e1a
00263764: mov    rcx, qword ptr [rip + 0x3a3047d]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
0026376b: call   0x182f60c00
00263770: mov    rdi, rax
00263773: cmp    byte ptr [rip + 0x3ca9e8b], 0            ; [0x3f0d605] (bss)
0026377a: jne    0x18026380b
00263780: lea    rcx, [rip + 0x3a39b61]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
00263787: call   0x182f609b0
0026378c: lea    rcx, [rip + 0x3aa579d]                   ; [0x3d08f30] metamethod:Method$System.Collections.Generic.Dictionary<string, byte[]>..ctor()
00263793: call   0x182f609b0
00263798: lea    rcx, [rip + 0x3a2eb91]                   ; [0x3c92330] metamethod:Method$System.Collections.Generic.Dictionary<string, string>..ctor()
0026379f: call   0x182f609b0
002637a4: lea    rcx, [rip + 0x3a3505d]                   ; [0x3c98808] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>..ctor()
002637ab: call   0x182f609b0
002637b0: lea    rcx, [rip + 0x3a3b711]                   ; [0x3c9eec8] meta:System.Collections.Generic.Dictionary<string, string>_TypeInfo
002637b7: call   0x182f609b0
002637bc: lea    rcx, [rip + 0x3a3a1ed]                   ; [0x3c9d9b0] meta:System.Collections.Generic.Dictionary<string, byte[]>_TypeInfo
002637c3: call   0x182f609b0
002637c8: lea    rcx, [rip + 0x3a3c9e1]                   ; [0x3ca01b0] meta:System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>_TypeInfo
002637cf: call   0x182f609b0
002637d4: lea    rcx, [rip + 0x3a6b565]                   ; [0x3cced40] metamethod:Method$System.Collections.Generic.List<ʴʾʴʹʳʼʼʲʸʾʸ>..ctor()
002637db: call   0x182f609b0
002637e0: lea    rcx, [rip + 0x3a43a09]                   ; [0x3ca71f0] metamethod:Method$System.Collections.Generic.List<MemoryMappedViewAccessor>..ctor()
002637e7: call   0x182f609b0
002637ec: lea    rcx, [rip + 0x3a90fdd]                   ; [0x3cf47d0] meta:System.Collections.Generic.List<ʴʾʴʹʳʼʼʲʸʾʸ>_TypeInfo
002637f3: call   0x182f609b0
002637f8: lea    rcx, [rip + 0x3a89411]                   ; [0x3cecc10] meta:System.Collections.Generic.List<MemoryMappedViewAccessor>_TypeInfo
002637ff: call   0x182f609b0
00263804: mov    byte ptr [rip + 0x3ca9dfa], 1            ; [0x3f0d605] (bss)
0026380b: mov    dword ptr [rdi + 0x10], 1
00263812: mov    edx, 0x10
00263817: mov    rcx, qword ptr [rip + 0x3a39aca]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
0026381e: call   0x182f5fc80
00263823: mov    qword ptr [rdi + 0x18], rax
00263827: lea    rcx, [rdi + 0x18]
0026382b: mov    rdx, rax
0026382e: call   0x182f5fc00
00263833: mov    rcx, qword ptr [rip + 0x3a3b68e]         ; [0x3c9eec8] meta:System.Collections.Generic.Dictionary<string, string>_TypeInfo
0026383a: call   0x182f60c00
0026383f: mov    rbx, rax
00263842: mov    rdx, qword ptr [rip + 0x3a2eae7]         ; [0x3c92330] metamethod:Method$System.Collections.Generic.Dictionary<string, string>..ctor()
00263849: mov    rcx, rax
0026384c: call   0x1813f1810                              ; System.Collections.Generic.Dictionary<object, StyleComplexSelector.PseudoStateData>$$.ctor
00263851: mov    qword ptr [rdi + 0x30], rbx
00263855: lea    rcx, [rdi + 0x30]
00263859: mov    rdx, rbx
0026385c: call   0x182f5fc00
00263861: mov    rcx, qword ptr [rip + 0x3a3c948]         ; [0x3ca01b0] meta:System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>_TypeInfo
00263868: call   0x182f60c00
0026386d: mov    rbx, rax
00263870: mov    rdx, qword ptr [rip + 0x3a34f91]         ; [0x3c98808] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>..ctor()
00263877: mov    rcx, rax
0026387a: call   0x1813f1810                              ; System.Collections.Generic.Dictionary<object, StyleComplexSelector.PseudoStateData>$$.ctor
0026387f: mov    qword ptr [rdi + 0x38], rbx
00263883: lea    rcx, [rdi + 0x38]
00263887: mov    rdx, rbx
0026388a: call   0x182f5fc00
0026388f: mov    rcx, qword ptr [rip + 0x3a8937a]         ; [0x3cecc10] meta:System.Collections.Generic.List<MemoryMappedViewAccessor>_TypeInfo
00263896: call   0x182f60c00
0026389b: mov    rbx, rax
0026389e: mov    rdx, qword ptr [rip + 0x3a4394b]         ; [0x3ca71f0] metamethod:Method$System.Collections.Generic.List<MemoryMappedViewAccessor>..ctor()
002638a5: mov    rcx, rax
002638a8: call   0x180706cb0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
002638ad: mov    qword ptr [rdi + 0x58], rbx
002638b1: lea    rcx, [rdi + 0x58]
002638b5: mov    rdx, rbx
002638b8: call   0x182f5fc00
002638bd: mov    rcx, qword ptr [rip + 0x3a90f0c]         ; [0x3cf47d0] meta:System.Collections.Generic.List<ʴʾʴʹʳʼʼʲʸʾʸ>_TypeInfo
002638c4: call   0x182f60c00
002638c9: mov    rbx, rax
002638cc: mov    rdx, qword ptr [rip + 0x3a6b46d]         ; [0x3cced40] metamethod:Method$System.Collections.Generic.List<ʴʾʴʹʳʼʼʲʸʾʸ>..ctor()
002638d3: mov    rcx, rax
002638d6: call   0x180706cb0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
002638db: mov    qword ptr [rdi + 0x60], rbx
002638df: lea    rcx, [rdi + 0x60]
002638e3: mov    rdx, rbx
002638e6: call   0x182f5fc00
002638eb: mov    rcx, qword ptr [rip + 0x3a3a0be]         ; [0x3c9d9b0] meta:System.Collections.Generic.Dictionary<string, byte[]>_TypeInfo
002638f2: call   0x182f60c00
002638f7: mov    rbx, rax
002638fa: mov    rdx, qword ptr [rip + 0x3aa562f]         ; [0x3d08f30] metamethod:Method$System.Collections.Generic.Dictionary<string, byte[]>..ctor()
00263901: mov    rcx, rax
00263904: call   0x1813f1810                              ; System.Collections.Generic.Dictionary<object, StyleComplexSelector.PseudoStateData>$$.ctor
00263909: mov    qword ptr [rdi + 0x70], rbx
0026390d: lea    rcx, [rdi + 0x70]
00263911: mov    rdx, rbx
00263914: call   0x182f5fc00
00263919: xor    edx, edx
0026391b: mov    rcx, rdi
0026391e: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00263923: mov    qword ptr [rdi + 0x20], r15
00263927: lea    rcx, [rdi + 0x20]
0026392b: mov    rdx, r15
0026392e: call   0x182f5fc00
00263933: xorps  xmm0, xmm0
00263936: xor    eax, eax
00263938: movups xmmword ptr [rsp + 0x90], xmm0
00263940: movups xmmword ptr [rsp + 0xa0], xmm0
00263948: mov    qword ptr [rsp + 0xb0], rax
00263950: xor    r13d, r13d
00263953: mov    qword ptr [rsp + 0x30], r13
00263958: mov    dword ptr [rsp + 0x28], 0x10000000
00263960: mov    dword ptr [rsp + 0x20], 1
00263968: mov    r9d, 1
0026396e: mov    r8d, 3
00263974: mov    rdx, r15
00263977: lea    rcx, [rsp + 0x90]
0026397f: call   0x1803a2bf0                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʾʳʷʽʺʻʴʷʵʳʲ
00263984: test   al, al
00263986: je     0x180263f8c
0026398c: mov    qword ptr [rsp + 0x100], r13
00263994: mov    qword ptr [rsp + 0x80], r13
0026399c: lea    rax, [rsp + 0x90]
002639a4: mov    qword ptr [rsp + 0x88], rax
002639ac: xor    edx, edx
002639ae: lea    rcx, [rsp + 0x90]
002639b6: call   0x1803a3790                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʼʵʷʷʺˀʳʳʼʵ
002639bb: mov    r12, rax
002639be: mov    rax, qword ptr [rip + 0x3a30223]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
002639c5: cmp    dword ptr [rax + 0xe0], r13d
002639cc: jne    0x1802639dd
002639ce: mov    rcx, rax
002639d1: call   0x182f60cf0
002639d6: mov    rax, qword ptr [rip + 0x3a3020b]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
002639dd: mov    rax, qword ptr [rax + 0xb8]
002639e4: mov    rdx, qword ptr [rax]
002639e7: test   rdx, rdx
002639ea: je     0x180263f80
002639f0: mov    edx, dword ptr [rdx + 0x18]
002639f3: mov    rcx, qword ptr [rip + 0x3a398ee]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
002639fa: call   0x182f5fc80
002639ff: mov    rbx, rax
00263a02: test   rax, rax
00263a05: je     0x180263f7b
00263a0b: mov    qword ptr [rsp + 0x20], r13
00263a10: mov    r9d, dword ptr [rax + 0x18]
00263a14: xor    r8d, r8d
00263a17: mov    rdx, rax
00263a1a: lea    rcx, [rsp + 0x90]
00263a22: call   0x1803a3710                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʸʲʻʼʽʴʿʹʵʵ
00263a27: mov    rcx, qword ptr [rip + 0x3a301ba]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
00263a2e: mov    rdx, qword ptr [rcx + 0xb8]
00263a35: mov    r8, qword ptr [rip + 0x3a45b24]          ; [0x3ca9560] metamethod:Method$System.Span<byte>.op_Implicit()
00263a3c: mov    rdx, qword ptr [rdx]
00263a3f: lea    rcx, [rsp + 0x48]
00263a44: call   0x18094e510                              ; System.Span<ʼʽʶʿˀʵʶʻʴʽʼ>$$op_Implicit
00263a49: mov    r8, qword ptr [rip + 0x3a3d9f0]          ; [0x3ca1440] metamethod:Method$System.ReadOnlySpan<byte>.op_Implicit()
00263a50: mov    rdx, rbx
00263a53: lea    rcx, [rsp + 0x58]
00263a58: call   0x18094e510                              ; System.Span<ʼʽʶʿˀʵʶʻʴʽʼ>$$op_Implicit
00263a5d: mov    rbx, qword ptr [rip + 0x3aa605c]         ; [0x3d09ac0] metamethod:Method$System.MemoryExtensions.SequenceEqual<byte>()
00263a64: cmp    qword ptr [rbx + 0x38], 0
00263a69: jne    0x180263a73
00263a6b: mov    rcx, rbx
00263a6e: call   0x182f657d0
00263a73: movsxd rsi, dword ptr [rsp + 0x50]
00263a78: mov    r14d, dword ptr [rsp + 0x60]
00263a7d: mov    qword ptr [rsp + 0xf0], r13
00263a85: mov    rdx, qword ptr [rbx + 0x38]
00263a89: mov    rdx, qword ptr [rdx + 0x20]
00263a8d: lea    rcx, [rsp + 0xf0]
00263a95: call   0x180256510                              ; System.MemoryExtensions$$IsTypeComparableAsBytes<__Il2CppFullySharedGenericType>
00263a9a: test   al, al
00263a9c: jne    0x180263b13
00263a9e: cmp    esi, r14d
00263aa1: jne    0x180263f22
00263aa7: mov    rax, qword ptr [rsp + 0x48]
00263aac: mov    qword ptr [rsp + 0x70], rax
00263ab1: mov    dword ptr [rsp + 0x78], esi
00263ab5: mov    eax, dword ptr [rsp + 0x54]
00263ab9: mov    dword ptr [rsp + 0x7c], eax
00263abd: mov    rdx, qword ptr [rbx + 0x38]
00263ac1: mov    rdx, qword ptr [rdx + 0x40]
00263ac5: lea    rcx, [rsp + 0x70]
00263aca: call   0x18010fab0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<ulong>
00263acf: mov    r13, rax
00263ad2: mov    rcx, qword ptr [rsp + 0x58]
00263ad7: mov    qword ptr [rsp + 0x70], rcx
00263adc: mov    dword ptr [rsp + 0x78], r14d
00263ae1: mov    ecx, dword ptr [rsp + 0x64]
00263ae5: mov    dword ptr [rsp + 0x7c], ecx
00263ae9: mov    rdx, qword ptr [rbx + 0x38]
00263aed: mov    rdx, qword ptr [rdx + 0x50]
00263af1: lea    rcx, [rsp + 0x70]
00263af6: call   0x18010fab0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<ulong>
00263afb: mov    r9, qword ptr [rbx + 0x38]
00263aff: mov    r9, qword ptr [r9 + 0x58]
00263b03: mov    r8d, esi
00263b06: mov    rdx, rax
00263b09: mov    rcx, r13
00263b0c: call   0x1804ffb10                              ; System.SpanHelpers$$SequenceEqual<byte>
00263b11: jmp    0x180263b8a
00263b13: cmp    esi, r14d
00263b16: jne    0x180263f22
00263b1c: mov    rax, qword ptr [rsp + 0x48]
00263b21: mov    qword ptr [rsp + 0x70], rax
00263b26: mov    dword ptr [rsp + 0x78], esi
00263b2a: mov    eax, dword ptr [rsp + 0x54]
00263b2e: mov    dword ptr [rsp + 0x7c], eax
00263b32: mov    rdx, qword ptr [rbx + 0x38]
00263b36: mov    rdx, qword ptr [rdx + 0x40]
00263b3a: lea    rcx, [rsp + 0x70]
00263b3f: call   0x18010fab0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<ulong>
00263b44: mov    r13, rax
00263b47: mov    rcx, qword ptr [rsp + 0x58]
00263b4c: mov    qword ptr [rsp + 0x70], rcx
00263b51: mov    dword ptr [rsp + 0x78], r14d
00263b56: mov    ecx, dword ptr [rsp + 0x64]
00263b5a: mov    dword ptr [rsp + 0x7c], ecx
00263b5e: mov    rdx, qword ptr [rbx + 0x38]
00263b62: mov    rdx, qword ptr [rdx + 0x50]
00263b66: lea    rcx, [rsp + 0x70]
00263b6b: call   0x18010fab0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<ulong>
00263b70: mov    r8, rsi
00263b73: imul   r8, qword ptr [rsp + 0xf0]
00263b7c: xor    r9d, r9d
00263b7f: mov    rdx, rax
00263b82: mov    rcx, r13
00263b85: call   0x181b72d30                              ; System.SpanHelpers$$SequenceEqual
00263b8a: test   al, al
00263b8c: je     0x180263f22
00263b92: xor    r14d, r14d
00263b95: mov    dword ptr [rsp + 0xf0], r14d
00263b9d: cmp    byte ptr [rip + 0x3ca9ae9], r14b         ; [0x3f0d68d] (bss)
00263ba4: jne    0x180263bb9
00263ba6: lea    rcx, [rip + 0x3a3973b]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
00263bad: call   0x182f609b0
00263bb2: mov    byte ptr [rip + 0x3ca9ad4], 1            ; [0x3f0d68d] (bss)
00263bb9: mov    rbx, qword ptr [rsp + 0xa0]
00263bc1: test   rbx, rbx
00263bc4: jne    0x180263be2
00263bc6: mov    edx, 8
00263bcb: mov    rcx, qword ptr [rip + 0x3a39716]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
00263bd2: call   0x182f5fc80
00263bd7: mov    rbx, rax
00263bda: mov    qword ptr [rsp + 0xa0], rax
00263be2: mov    qword ptr [rsp + 0x28], r14
00263be7: lea    rax, [rsp + 0xf0]
00263bef: mov    qword ptr [rsp + 0x20], rax
00263bf4: mov    r9d, 4
00263bfa: xor    r8d, r8d
00263bfd: mov    rdx, rbx
00263c00: lea    rcx, [rsp + 0x90]
00263c08: call   0x1803a1a50                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʷʵʳʳʺʼʿʺʶʵʺ
00263c0d: cmp    dword ptr [rsp + 0xf0], 4
00263c15: jne    0x180263eda
00263c1b: test   al, al
00263c1d: je     0x180263eda
00263c23: test   rbx, rbx
00263c26: je     0x180263ed5
00263c2c: cmp    dword ptr [rbx + 0x18], r14d
00263c30: jbe    0x180263e39
00263c36: mov    eax, dword ptr [rbx + 0x20]
00263c39: mov    dword ptr [rdi + 0x10], eax
00263c3c: cmp    eax, 1
00263c3f: jne    0x180263e7c
00263c45: mov    rbx, qword ptr [rdi + 0x18]
00263c49: test   rbx, rbx
00263c4c: je     0x180263e77
00263c52: mov    qword ptr [rsp + 0x20], r14
00263c57: mov    r9d, dword ptr [rbx + 0x18]
00263c5b: xor    r8d, r8d
00263c5e: mov    rdx, rbx
00263c61: lea    rcx, [rsp + 0x90]
00263c69: call   0x1803a3710                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʸʲʻʼʽʴʿʹʵʵ
00263c6e: xor    r8d, r8d
00263c71: mov    rdx, rbx
00263c74: mov    rcx, rdi
00263c77: call   0x180265ce0                              ; ʵʻʾˁʸʶʿʸʸʽʾ$$ʿˀʴʵˁʶʻʴʵˁʽ
00263c7c: xor    edx, edx
00263c7e: lea    rcx, [rsp + 0x90]
00263c86: call   0x1802568e0                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʺʸʲʲˀʹʼʺʴʼʴ
00263c8b: cmp    r12, rax
00263c8e: jb     0x180263dd1
00263c94: movabs rbx, 0x7fffffffffffffff
00263c9e: cmp    rax, rbx
00263ca1: ja     0x180263e3f
00263ca7: mov    edx, eax
00263ca9: mov    rcx, qword ptr [rip + 0x3a39638]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
00263cb0: call   0x182f5fc80
00263cb5: mov    rsi, rax
00263cb8: test   rax, rax
00263cbb: je     0x180263e72
00263cc1: mov    qword ptr [rsp + 0x20], r14
00263cc6: mov    r9d, dword ptr [rax + 0x18]
00263cca: xor    r8d, r8d
00263ccd: mov    rdx, rax
00263cd0: lea    rcx, [rsp + 0x90]
00263cd8: call   0x1803a3710                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʸʲʻʼʽʴʿʹʵʵ
00263cdd: xor    edx, edx
00263cdf: lea    rcx, [rsp + 0x90]
00263ce7: call   0x1802568e0                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʺʸʲʲˀʹʼʺʴʼʴ
00263cec: cmp    r12, rax
00263cef: jb     0x180263db5
00263cf5: cmp    rax, rbx
00263cf8: ja     0x180263e56
00263cfe: mov    edx, eax
00263d00: mov    rcx, qword ptr [rip + 0x3a395e1]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
00263d07: call   0x182f5fc80
00263d0c: mov    rbx, rax
00263d0f: test   rax, rax
00263d12: je     0x180263e6d
00263d18: mov    qword ptr [rsp + 0x20], r14
00263d1d: mov    r9d, dword ptr [rax + 0x18]
00263d21: xor    r8d, r8d
00263d24: mov    rdx, rax
00263d27: lea    rcx, [rsp + 0x90]
00263d2f: call   0x1803a3710                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʸʲʻʼʽʴʿʹʵʵ
00263d34: xor    edx, edx
00263d36: lea    rcx, [rsp + 0x90]
00263d3e: call   0x1802568e0                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʺʸʲʲˀʹʼʺʴʼʴ
00263d43: mov    qword ptr [rdi + 0x40], rax
00263d47: cmp    r12, rax
00263d4a: jb     0x180263d99
00263d4c: mov    rcx, qword ptr [rip + 0x3a2fe95]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
00263d53: cmp    dword ptr [rcx + 0xe0], r14d
00263d5a: jne    0x180263d61
00263d5c: call   0x182f60cf0
00263d61: xor    r8d, r8d
00263d64: mov    rdx, rsi
00263d67: mov    rcx, rdi
00263d6a: call   0x180265120                              ; ʵʻʾˁʸʶʿʸʸʽʾ$$ʼʵʵʸʷʿʸʶʷʼʶ
00263d6f: xor    r9d, r9d
00263d72: mov    r8, r12
00263d75: mov    rdx, rbx
00263d78: mov    rcx, rdi
00263d7b: call   0x180265da0                              ; ʵʻʾˁʸʶʿʸʸʽʾ$$ʿˀʶˀʲʽʺʾʳʿˁ
00263d80: mov    qword ptr [rsp + 0x100], rdi
00263d88: xor    edx, edx
00263d8a: lea    rcx, [rsp + 0x90]
00263d92: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
00263d97: jmp    0x180263e15
00263d99: mov    rdi, r14
00263d9c: mov    qword ptr [rsp + 0x100], r14
00263da4: xor    edx, edx
00263da6: lea    rcx, [rsp + 0x90]
00263dae: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
00263db3: jmp    0x180263e15
00263db5: mov    rdi, r14
00263db8: mov    qword ptr [rsp + 0x100], r14
00263dc0: xor    edx, edx
00263dc2: lea    rcx, [rsp + 0x90]
00263dca: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
00263dcf: jmp    0x180263e15
00263dd1: mov    rdi, r14
00263dd4: mov    qword ptr [rsp + 0x100], r14
00263ddc: xor    edx, edx
00263dde: lea    rcx, [rsp + 0x90]
00263de6: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
00263deb: jmp    0x180263e15
00263ded: xor    edx, edx
00263def: lea    rcx, [rsp + 0x90]
00263df7: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
00263dfc: mov    rcx, qword ptr [rsp + 0x80]
00263e04: test   rcx, rcx
00263e07: jne    0x180263f86
00263e0d: mov    rdi, qword ptr [rsp + 0x100]
00263e15: mov    rax, rdi
00263e18: jmp    0x180263e1c
00263e1a: xor    eax, eax
00263e1c: lea    r11, [rsp + 0xc0]
00263e24: mov    rbx, qword ptr [r11 + 0x38]
00263e28: mov    rsi, qword ptr [r11 + 0x48]
00263e2c: mov    rsp, r11
00263e2f: pop    r15
00263e31: pop    r14
00263e33: pop    r13
00263e35: pop    r12
00263e37: pop    rdi
00263e38: ret    
00263e39: call   0x182f60c40
00263e3e: nop    
00263e3f: mov    rbx, qword ptr [rip + 0x3a9e602]         ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
00263e46: call   0x182f60790
00263e4b: mov    rdx, rbx
00263e4e: mov    rcx, rax
00263e51: call   0x182f60c10
00263e56: mov    rbx, qword ptr [rip + 0x3a9e5eb]         ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
00263e5d: call   0x182f60790
00263e62: mov    rdx, rbx
00263e65: mov    rcx, rax
00263e68: call   0x182f60c10
00263e6d: call   0x182f60c50
00263e72: call   0x182f60c50
00263e77: call   0x182f60c50
00263e7c: lea    rcx, [rip + 0x3a7383d]                   ; [0x3cd76c0] str:'Unsupported SNG file version '
00263e83: call   0x182f609d0
00263e88: xor    r8d, r8d
00263e8b: mov    rdx, r15
00263e8e: mov    rcx, rax
00263e91: call   0x18197f200                              ; System.String$$Concat
00263e96: mov    rdi, rax
00263e99: lea    rcx, [rip + 0x3a4c080]                   ; [0x3caff20] meta:System.NotSupportedException_TypeInfo
00263ea0: call   0x182f609d0
00263ea5: mov    rcx, rax
00263ea8: call   0x182f60c00
00263ead: mov    rbx, rax
00263eb0: xor    r8d, r8d
00263eb3: mov    rdx, rdi
00263eb6: mov    rcx, rax
00263eb9: call   0x181b54490                              ; System.NotSupportedException$$.ctor
00263ebe: lea    rcx, [rip + 0x3a9e583]                   ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
00263ec5: call   0x182f609d0
00263eca: mov    rdx, rax
00263ecd: mov    rcx, rbx
00263ed0: call   0x182f60c10
00263ed5: call   0x182f60c50
00263eda: lea    rcx, [rip + 0x3a8218f]                   ; [0x3ce6070] meta:System.Exception_TypeInfo
00263ee1: call   0x182f609d0
00263ee6: mov    rcx, rax
00263ee9: call   0x182f60c00
00263eee: mov    rbx, rax
00263ef1: lea    rcx, [rip + 0x3a672c8]                   ; [0x3ccb1c0] str:'File read error'
00263ef8: call   0x182f609d0
00263efd: xor    r8d, r8d
00263f00: mov    rdx, rax
00263f03: mov    rcx, rbx
00263f06: call   0x181b92e30                              ; System.Exception$$.ctor
00263f0b: lea    rcx, [rip + 0x3a9c2ae]                   ; [0x3d001c0] metamethod:Method$ʴʸʼʻʺʺˁʻʴʼʷ.ʹʵʸʵʽʺʲʻʾʶʳ()
00263f12: call   0x182f609d0
00263f17: mov    rdx, rax
00263f1a: mov    rcx, rbx
00263f1d: call   0x182f60c10
00263f22: lea    rcx, [rip + 0x3a39207]                   ; [0x3c9d130] str:'Invalid SNG file identifier: '
00263f29: call   0x182f609d0
00263f2e: xor    r8d, r8d
00263f31: mov    rdx, r15
00263f34: mov    rcx, rax
00263f37: call   0x18197f200                              ; System.String$$Concat
00263f3c: mov    rdi, rax
00263f3f: lea    rcx, [rip + 0x3a87eca]                   ; [0x3cebe10] meta:System.FormatException_TypeInfo
00263f46: call   0x182f609d0
00263f4b: mov    rcx, rax
00263f4e: call   0x182f60c00
00263f53: mov    rbx, rax
00263f56: xor    r8d, r8d
00263f59: mov    rdx, rdi
00263f5c: mov    rcx, rax
00263f5f: call   0x181b48a40                              ; System.FormatException$$.ctor
00263f64: lea    rcx, [rip + 0x3a9e4dd]                   ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
00263f6b: call   0x182f609d0
00263f70: mov    rdx, rax
00263f73: mov    rcx, rbx
00263f76: call   0x182f60c10
00263f7b: call   0x182f60c50
00263f80: call   0x182f60c50
00263f85: nop    
00263f86: call   0x182f60ce0
00263f8b: int3   
00263f8c: lea    rcx, [rip + 0x3a5fc6d]                   ; [0x3cc3c00] str:'Failed to open sng file: '
00263f93: call   0x182f609d0
00263f98: mov    rcx, rax
00263f9b: xor    r8d, r8d
00263f9e: mov    rdx, r15
00263fa1: call   0x18197f200                              ; System.String$$Concat
00263fa6: mov    rbx, rax
00263fa9: lea    rcx, [rip + 0x3a820c0]                   ; [0x3ce6070] meta:System.Exception_TypeInfo
00263fb0: call   0x182f609d0
00263fb5: mov    rcx, rax
00263fb8: call   0x182f60c00
00263fbd: mov    rdi, rax
00263fc0: xor    r8d, r8d
00263fc3: mov    rdx, rbx
00263fc6: mov    rcx, rax
00263fc9: call   0x181b92e30                              ; System.Exception$$.ctor
00263fce: lea    rcx, [rip + 0x3a9e473]                   ; [0x3d02448] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʶˁʵʵʷʻʷˀˁʵʹ()
00263fd5: call   0x182f609d0
00263fda: mov    rdx, rax
00263fdd: mov    rcx, rdi
00263fe0: call   0x182f60c10
00263fe5: int3   
00263fe6: int3   
