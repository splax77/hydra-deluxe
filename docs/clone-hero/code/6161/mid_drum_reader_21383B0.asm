021383b0: mov    rax, rsp
021383b3: mov    qword ptr [rax + 8], rbx
021383b7: mov    qword ptr [rax + 0x10], rsi
021383bb: mov    byte ptr [rax + 0x18], r8b
021383bf: push   rdi
021383c0: push   r12
021383c2: push   r13
021383c4: push   r14
021383c6: push   r15
021383c8: sub    rsp, 0x150
021383cf: movaps xmmword ptr [rax - 0x38], xmm6
021383d3: movzx  esi, r8b
021383d7: mov    rbx, rdx
021383da: mov    rdi, rcx
021383dd: cmp    byte ptr [rip + 0x1df8a94], 0            ; [0x3f30e78] (bss)
021383e4: jne    0x1821384f9
021383ea: lea    rcx, [rip + 0x1ba0877]                   ; [0x3cd8c68] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.Dispose()
021383f1: call   0x182f719d0
021383f6: lea    rcx, [rip + 0x1b9ff6b]                   ; [0x3cd8368] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.Dispose()
021383fd: call   0x182f719d0
02138402: lea    rcx, [rip + 0x1ba001f]                   ; [0x3cd8428] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.MoveNext()
02138409: call   0x182f719d0
0213840e: lea    rcx, [rip + 0x1ba0913]                   ; [0x3cd8d28] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.MoveNext()
02138415: call   0x182f719d0
0213841a: lea    rcx, [rip + 0x1ba09c7]                   ; [0x3cd8de8] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.get_Current()
02138421: call   0x182f719d0
02138426: lea    rcx, [rip + 0x1ba00bb]                   ; [0x3cd84e8] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.get_Current()
0213842d: call   0x182f719d0
02138432: lea    rcx, [rip + 0x1bb04ff]                   ; [0x3ce8938] metamethod:Method$System.Collections.Generic.List<ʵʷʳˁʶʺʼʲʵʴʴ>.AddRange()
02138439: call   0x182f719d0
0213843e: lea    rcx, [rip + 0x1bb25f3]                   ; [0x3ceaa38] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.AddRange()
02138445: call   0x182f719d0
0213844a: lea    rcx, [rip + 0x1badf77]                   ; [0x3ce63c8] metamethod:Method$System.Collections.Generic.List<ʲʵʺʹʿʵʹʷʿʲʻ>.AddRange()
02138451: call   0x182f719d0
02138456: lea    rcx, [rip + 0x1baef2b]                   ; [0x3ce7388] metamethod:Method$System.Collections.Generic.List<ʳʷʸʽʳʹʶˁʺʳʿ>.Add()
0213845d: call   0x182f719d0
02138462: lea    rcx, [rip + 0x1bb0a0f]                   ; [0x3ce8e78] metamethod:Method$System.Collections.Generic.List<ʵʸʸʲˁˁʾʶʿʿʷ>.GetEnumerator()
02138469: call   0x182f719d0
0213846e: lea    rcx, [rip + 0x1baf08b]                   ; [0x3ce7500] metamethod:Method$System.Collections.Generic.List<ʳʷʸʽʳʹʶˁʺʳʿ>.GetEnumerator()
02138475: call   0x182f719d0
0213847a: lea    rcx, [rip + 0x1b834ef]                   ; [0x3cbb970] metamethod:Method$System.ReadOnlySpan<ʷʿʽʽʵʻʶʹʼʼʺ>.get_Length()
02138481: call   0x182f719d0
02138486: lea    rcx, [rip + 0x1b744cb]                   ; [0x3cac958] meta:ʶʲʻʾʾʺʴˀʷʼˀ_TypeInfo
0213848d: call   0x182f719d0
02138492: lea    rcx, [rip + 0x1b74c17]                   ; [0x3cad0b0] meta:ʶʹʿʷʸʿʼʵʷʴʾ_TypeInfo
02138499: call   0x182f719d0
0213849e: lea    rcx, [rip + 0x1b76503]                   ; [0x3cae9a8] meta:ʷʿʽʽʵʻʶʹʼʼʺ_TypeInfo
021384a5: call   0x182f719d0
021384aa: lea    rcx, [rip + 0x1b80577]                   ; [0x3cb8a28] meta:ˀˀʴʸʵʷʾʵʻʼʹ_TypeInfo
021384b1: call   0x182f719d0
021384b6: lea    rcx, [rip + 0x1b808db]                   ; [0x3cb8d98] meta:ˁʲʾʸʷʿʶʻʷʵʶ_TypeInfo
021384bd: call   0x182f719d0
021384c2: lea    rcx, [rip + 0x1be0bd7]                   ; [0x3d190a0] str:'[ENABLE_CHART_DYNAMICS]'
021384c9: call   0x182f719d0
021384ce: lea    rcx, [rip + 0x1bca16b]                   ; [0x3d02640] str:'mix'
021384d5: call   0x182f719d0
021384da: lea    rcx, [rip + 0x1b89a77]                   ; [0x3cc1f58] str:'ENABLE_CHART_DYNAMICS'
021384e1: call   0x182f719d0
021384e6: lea    rcx, [rip + 0x1be4f3b]                   ; [0x3d1d428] str:'[mix'
021384ed: call   0x182f719d0
021384f2: mov    byte ptr [rip + 0x1df897f], 1            ; [0x3f30e78] (bss)
021384f9: xorps  xmm0, xmm0
021384fc: movups xmmword ptr [rsp + 0xb8], xmm0
02138504: xorps  xmm1, xmm1
02138507: xor    eax, eax
02138509: movups xmmword ptr [rsp + 0xc8], xmm1
02138511: mov    qword ptr [rsp + 0xd8], rax
02138519: movups xmmword ptr [rsp + 0xe0], xmm0
02138521: mov    qword ptr [rsp + 0xf0], rax
02138529: movups xmmword ptr [rsp + 0xf8], xmm1
02138531: mov    qword ptr [rsp + 0x108], rax
02138539: mov    rcx, qword ptr [rip + 0x1b74418]         ; [0x3cac958] meta:ʶʲʻʾʾʺʴˀʷʼˀ_TypeInfo
02138540: cmp    dword ptr [rcx + 0xe0], eax
02138546: jne    0x18213854d
02138548: call   0x182f71d10
0213854d: xor    ecx, ecx
0213854f: call   0x18213b7a0                              ; ʶʲʻʾʾʺʴˀʷʼˀ$$ʿʷʺˁʲʷʴʸʼʽʵ
02138554: test   al, al
02138556: jne    0x182138dd8
0213855c: mov    rax, qword ptr [rbx]
0213855f: test   rax, rax
02138562: je     0x182138eb0
02138568: mov    r14, qword ptr [rax + 0x30]
0213856c: mov    qword ptr [rsp + 0x48], r14
02138571: test   r14, r14
02138574: je     0x182138eb0
0213857a: movzx  ecx, byte ptr [rax + 0x11]
0213857e: mov    byte ptr [rsp + 0x42], cl
02138582: movzx  eax, byte ptr [rax + 0x10]
02138586: mov    dword ptr [rsp + 0x54], eax
0213858a: mov    byte ptr [rsp + 0x40], al
0213858e: mov    byte ptr [rsp + 0x41], 0
02138593: xor    r9d, r9d
02138596: mov    r8b, 3
02138599: movzx  edx, sil
0213859d: mov    rcx, r14
021385a0: call   0x1820b6480
021385a5: mov    r13, rax
021385a8: mov    qword ptr [rsp + 0xb0], rax
021385b0: test   rdi, rdi
021385b3: je     0x182138eb0
021385b9: mov    r8, qword ptr [rip + 0x1bb08b8]          ; [0x3ce8e78] metamethod:Method$System.Collections.Generic.List<ʵʸʸʲˁˁʾʶʿʿʷ>.GetEnumerator()
021385c0: mov    rdx, rdi
021385c3: lea    rcx, [rsp + 0x90]
021385cb: call   0x18072eb50                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
021385d0: movups xmm0, xmmword ptr [rsp + 0x90]
021385d8: movups xmmword ptr [rsp + 0xc8], xmm0
021385e0: movsd  xmm1, qword ptr [rsp + 0xa0]
021385e9: movsd  qword ptr [rsp + 0xd8], xmm1
021385f2: lea    rbx, [rsp + 0xc8]
021385fa: xor    r15d, r15d
021385fd: mov    qword ptr [rsp + 0x60], r15
02138602: mov    qword ptr [rsp + 0x68], rbx
02138607: jmp    0x182138616
02138609: movzx  esi, byte ptr [rsp + 0x190]
02138611: mov    r14, qword ptr [rsp + 0x48]
02138616: mov    rdx, qword ptr [rip + 0x1ba070b]         ; [0x3cd8d28] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.MoveNext()
0213861d: lea    rcx, [rsp + 0xc8]
02138625: call   0x18150e690                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
0213862a: test   al, al
0213862c: je     0x182138b5a
02138632: mov    r12, qword ptr [rsp + 0xd8]
0213863a: test   r12, r12
0213863d: je     0x182138616
0213863f: mov    rdi, r15
02138642: mov    rax, qword ptr [rip + 0x1b74a67]         ; [0x3cad0b0] meta:ʶʹʿʷʸʿʼʵʷʴʾ_TypeInfo
02138649: cmp    qword ptr [r12], rax
0213864d: cmove  rdi, r12
02138651: test   rdi, rdi
02138654: je     0x1821389e0
0213865a: mov    rax, qword ptr [rdi + 0x30]
0213865e: test   rax, rax
02138661: je     0x182138e88
02138667: mov    r14, qword ptr [rdi + 0x10]
0213866b: mov    qword ptr [rsp + 0x70], r14
02138670: mov    rsi, qword ptr [rax + 0x10]
02138674: cmp    byte ptr [rsp + 0x54], 0
02138679: jne    0x18213869f
0213867b: xor    edx, edx
0213867d: movzx  ecx, byte ptr [rdi + 0x28]
02138681: call   0x1820c6630                              ; ʿʶʻʺʼʾʺʵʴʺʵ$$ʾʵʺˀʺˀʶʺʵʵʶ
02138686: mov    ecx, dword ptr [rsp + 0x54]
0213868a: movzx  ecx, cl
0213868d: test   al, al
0213868f: mov    eax, 1
02138694: cmovne ecx, eax
02138697: mov    dword ptr [rsp + 0x54], ecx
0213869b: mov    byte ptr [rsp + 0x40], cl
0213869f: mov    rdx, rsi
021386a2: sub    rdx, r14
021386a5: mov    qword ptr [rsp + 0x58], rdx
021386aa: movzx  ecx, byte ptr [rdi + 0x28]
021386ae: cmp    cl, 0x74
021386b1: jbe    0x1821387ac
021386b7: cmp    cl, 0x78
021386ba: jne    0x1821386e0
021386bc: test   r13, r13
021386bf: je     0x182138e21
021386c5: mov    qword ptr [rsp + 0x20], r15
021386ca: xor    r9d, r9d
021386cd: mov    r8, rdx
021386d0: mov    rdx, r14
021386d3: mov    rcx, r13
021386d6: call   0x1820e2240
021386db: jmp    0x182138609
021386e0: cmp    cl, 0x7e
021386e3: jne    0x182138751
021386e5: movzx  edi, byte ptr [rdi + 0x29]
021386e9: mov    rcx, qword ptr [rip + 0x1b74268]         ; [0x3cac958] meta:ʶʲʻʾʾʺʴˀʷʼˀ_TypeInfo
021386f0: cmp    dword ptr [rcx + 0xe0], 0
021386f7: jne    0x182138703
021386f9: call   0x182f71d10
021386fe: mov    rdx, qword ptr [rsp + 0x58]
02138703: cmp    dil, 0x33
02138707: jae    0x182138727
02138709: cmp    dil, 0x29
0213870d: jae    0x182138723
0213870f: cmp    dil, 0x1f
02138713: jae    0x18213871f
02138715: cmp    dil, 0x15
02138719: sbb    al, al
0213871b: and    al, 3
0213871d: jmp    0x182138729
0213871f: mov    al, 1
02138721: jmp    0x182138729
02138723: mov    al, 2
02138725: jmp    0x182138729
02138727: mov    al, 3
02138729: test   r13, r13
0213872c: je     0x182138e27
02138732: xor    r9d, r9d
02138735: mov    qword ptr [rsp + 0x28], r15
0213873a: mov    byte ptr [rsp + 0x20], al
0213873e: mov    r8, rdx
02138741: mov    rdx, r14
02138744: mov    rcx, r13
02138747: call   0x1820e2440
0213874c: jmp    0x182138609
02138751: cmp    cl, 0x7f
02138754: jne    0x182138907
0213875a: movzx  edi, byte ptr [rdi + 0x29]
0213875e: mov    rcx, qword ptr [rip + 0x1b741f3]         ; [0x3cac958] meta:ʶʲʻʾʾʺʴˀʷʼˀ_TypeInfo
02138765: cmp    dword ptr [rcx + 0xe0], 0
0213876c: jne    0x182138778
0213876e: call   0x182f71d10
02138773: mov    rdx, qword ptr [rsp + 0x58]
02138778: cmp    dil, 0x33
0213877c: jae    0x18213879c
0213877e: cmp    dil, 0x29
02138782: jae    0x182138798
02138784: cmp    dil, 0x1f
02138788: jae    0x182138794
0213878a: cmp    dil, 0x15
0213878e: sbb    al, al
02138790: and    al, 3
02138792: jmp    0x18213879e
02138794: mov    al, 1
02138796: jmp    0x18213879e
02138798: mov    al, 2
0213879a: jmp    0x18213879e
0213879c: mov    al, 3
0213879e: test   r13, r13
021387a1: je     0x182138e2c
021387a7: mov    r9b, 1
021387aa: jmp    0x182138735
021387ac: cmp    cl, 0x67
021387af: jne    0x1821387d0
021387b1: test   r13, r13
021387b4: je     0x182138e31
021387ba: xor    r9d, r9d
021387bd: mov    r8, rdx
021387c0: mov    rdx, r14
021387c3: mov    rcx, r13
021387c6: call   0x1820e2730
021387cb: jmp    0x182138609
021387d0: lea    eax, [rcx - 0x6d]
021387d3: cmp    eax, 7
021387d6: ja     0x182138907
021387dc: lea    eax, [rcx - 0x6d]
021387df: movsxd rcx, eax
021387e2: lea    r8, [rip - 0x21387e9]                    ; [0x0] (bss)
021387e9: mov    eax, dword ptr [r8 + rcx*4 + 0x2138eb8]
021387f1: add    rax, r8
021387f4: jmp    rax
021387f6: xorps  xmm0, xmm0
021387f9: movups xmmword ptr [rsp + 0x70], xmm0
021387fe: movups xmmword ptr [rsp + 0x80], xmm0
02138806: mov    qword ptr [rsp + 0x30], r15
0213880b: mov    dword ptr [rsp + 0x28], r15d
02138810: mov    byte ptr [rsp + 0x20], 0xff
02138815: mov    r9b, 8
02138818: mov    r8, rsi
0213881b: mov    rdx, r14
0213881e: lea    rcx, [rsp + 0x70]
02138823: call   0x1820c1ea0                              ; ʸʻˁʴʿʶʶʳʸʶʳ$$.ctor
02138828: mov    rcx, qword ptr [rip + 0x1b801f9]         ; [0x3cb8a28] meta:ˀˀʴʸʵʷʾʵʻʼʹ_TypeInfo
0213882f: movups xmm1, xmmword ptr [rsp + 0x80]
02138837: movups xmm0, xmmword ptr [rsp + 0x70]
0213883c: cmp    dword ptr [rcx + 0xe0], 0
02138843: movups xmmword ptr [rsp + 0x120], xmm1
0213884b: movups xmmword ptr [rsp + 0x110], xmm0
02138853: jne    0x18213885a
02138855: call   0x182f71d10
0213885a: xor    r9d, r9d
0213885d: lea    r8, [rsp + 0x110]
02138865: movzx  esi, byte ptr [rsp + 0x190]
0213886d: movzx  edx, sil
02138871: mov    r14, qword ptr [rsp + 0x48]
02138876: mov    rcx, r14
02138879: call   0x182131fd0
0213887e: jmp    0x182138616
02138883: mov    byte ptr [rsp + 0x42], 1
02138888: movzx  ecx, byte ptr [rdi + 0x28]
0213888c: sub    ecx, 0x6e
0213888f: je     0x1821388ad
02138891: sub    ecx, 1
02138894: je     0x1821388a6
02138896: cmp    ecx, 1
02138899: jne    0x182138e36
0213889f: mov    eax, 0x12
021388a4: jmp    0x1821388b2
021388a6: mov    eax, 0x10
021388ab: jmp    0x1821388b2
021388ad: mov    eax, 0xf
021388b2: xorps  xmm0, xmm0
021388b5: movups xmmword ptr [rsp + 0x70], xmm0
021388ba: movups xmmword ptr [rsp + 0x80], xmm0
021388c2: mov    qword ptr [rsp + 0x30], r15
021388c7: mov    dword ptr [rsp + 0x28], eax
021388cb: mov    byte ptr [rsp + 0x20], 0xff
021388d0: mov    r9b, 6
021388d3: mov    r8, rsi
021388d6: mov    rdx, r14
021388d9: lea    rcx, [rsp + 0x70]
021388de: call   0x1820c1ea0                              ; ʸʻˁʴʿʶʶʳʸʶʳ$$.ctor
021388e3: jmp    0x182138828
021388e8: test   r13, r13
021388eb: je     0x182138e7e
021388f1: xor    r9d, r9d
021388f4: mov    r8, rdx
021388f7: mov    rdx, r14
021388fa: mov    rcx, r13
021388fd: call   0x1820e2630
02138902: jmp    0x182138609
02138907: movzx  ecx, byte ptr [rdi + 0x28]
0213890b: xor    edx, edx
0213890d: call   0x1820c6870                              ; ʿʶʻʺʼʾʺʵʴʺʵ$$ʼʴʷʽˀʺʻʹʿʺʲ
02138912: mov    byte ptr [rsp + 0x50], al
02138916: cmp    al, 0xff
02138918: mov    r14, qword ptr [rsp + 0x48]
0213891d: movzx  esi, byte ptr [rsp + 0x190]
02138925: je     0x182138616
0213892b: xor    edx, edx
0213892d: movzx  ecx, byte ptr [rdi + 0x28]
02138931: call   0x1820c6660                              ; ʿʶʻʺʼʾʺʵʴʺʵ$$ʸʴʶʳʻˁʶˀʻʸˀ
02138936: mov    r14d, eax
02138939: test   eax, eax
0213893b: je     0x182138611
02138941: mov    esi, r15d
02138944: movzx  ecx, byte ptr [rdi + 0x28]
02138948: sub    cl, 0x3b
0213894b: cmp    cl, 0x24
0213894e: ja     0x182138965
02138950: movabs rax, 0x1001001001
0213895a: bt     rax, rcx
0213895e: jae    0x182138965
02138960: mov    esi, 8
02138965: cmp    byte ptr [rsp + 0x41], 0
0213896a: je     0x182138982
0213896c: cmp    byte ptr [rdi + 0x29], 1
02138970: je     0x18213897e
02138972: cmp    byte ptr [rdi + 0x29], 0x7f
02138976: jne    0x182138982
02138978: bts    esi, 0xa
0213897c: jmp    0x182138982
0213897e: bts    esi, 9
02138982: cmp    r14d, 0xe
02138986: je     0x182138993
02138988: cmp    r14d, 0xd
0213898c: je     0x182138996
0213898e: or     esi, 0x20
02138991: jmp    0x182138996
02138993: or     esi, 0x10
02138996: xor    r9d, r9d
02138999: movzx  r8d, byte ptr [rsp + 0x50]
0213899f: movzx  edx, byte ptr [rsp + 0x190]
021389a7: mov    rcx, qword ptr [rsp + 0x48]
021389ac: call   0x1820b6480
021389b1: test   rax, rax
021389b4: je     0x182138e83
021389ba: mov    qword ptr [rsp + 0x28], r15
021389bf: mov    dword ptr [rsp + 0x20], esi
021389c3: mov    r9, qword ptr [rsp + 0x58]
021389c8: mov    r8d, r14d
021389cb: mov    rdx, qword ptr [rsp + 0x70]
021389d0: mov    rcx, rax
021389d3: call   0x1820e20e0
021389d8: movzx  esi, byte ptr [rsp + 0x190]
021389e0: mov    rdi, r15
021389e3: mov    rax, qword ptr [rip + 0x1b803ae]         ; [0x3cb8d98] meta:ˁʲʾʸʷʿʶʻʷʵʶ_TypeInfo
021389ea: cmp    qword ptr [r12], rax
021389ee: cmove  rdi, r12
021389f2: test   rdi, rdi
021389f5: je     0x182138611
021389fb: cmp    qword ptr [rdi + 0x20], 0
02138a00: je     0x182138611
02138a06: mov    r14, qword ptr [rdi + 0x20]
02138a0a: xor    r8d, r8d
02138a0d: mov    rdx, qword ptr [rip + 0x1be4a14]         ; [0x3d1d428] str:'[mix'
02138a14: mov    rcx, r14
02138a17: call   0x181994670                              ; System.String$$StartsWith
02138a1c: test   al, al
02138a1e: jne    0x182138a3a
02138a20: xor    r8d, r8d
02138a23: mov    rdx, qword ptr [rip + 0x1bc9c16]         ; [0x3d02640] str:'mix'
02138a2a: mov    rcx, r14
02138a2d: call   0x181994670                              ; System.String$$StartsWith
02138a32: test   al, al
02138a34: je     0x182138b1b
02138a3a: mov    rsi, qword ptr [rdi + 0x20]
02138a3e: cmp    byte ptr [rip + 0x1deb06a], 0            ; [0x3f23aaf] (bss)
02138a45: jne    0x182138a5a
02138a47: lea    rcx, [rip + 0x1b81cda]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
02138a4e: call   0x182f719d0
02138a53: mov    byte ptr [rip + 0x1deb055], 1            ; [0x3f23aaf] (bss)
02138a5a: test   rsi, rsi
02138a5d: je     0x182138a8d
02138a5f: xor    edx, edx
02138a61: mov    rcx, rsi
02138a64: call   0x18198ea30                              ; System.String$$GetRawStringData
02138a69: mov    dword ptr [rsp + 0x9c], r15d
02138a71: mov    qword ptr [rsp + 0x90], rax
02138a79: mov    eax, dword ptr [rsi + 0x10]
02138a7c: mov    dword ptr [rsp + 0x98], eax
02138a83: movaps xmm6, xmmword ptr [rsp + 0x90]
02138a8b: jmp    0x182138a90
02138a8d: xorps  xmm6, xmm6
02138a90: mov    rdi, qword ptr [rdi + 0x10]
02138a94: mov    rcx, qword ptr [rip + 0x1b75f0d]         ; [0x3cae9a8] meta:ʷʿʽʽʵʻʶʹʼʼʺ_TypeInfo
02138a9b: cmp    dword ptr [rcx + 0xe0], 0
02138aa2: jne    0x182138aa9
02138aa4: call   0x182f71d10
02138aa9: movdqa xmmword ptr [rsp + 0x70], xmm6
02138aaf: xor    r9d, r9d
02138ab2: lea    r8, [rsp + 0xe0]
02138aba: mov    rdx, rdi
02138abd: lea    rcx, [rsp + 0x70]
02138ac2: call   0x1821554e0                              ; ʷʿʽʽʵʻʶʹʼʼʺ$$ʴʼʻʹʾʲʼʹʷʸʳ
02138ac7: movzx  esi, byte ptr [rsp + 0x190]
02138acf: test   al, al
02138ad1: je     0x182138b1b
02138ad3: xor    r9d, r9d
02138ad6: movzx  r8d, byte ptr [rsp + 0xe0]
02138adf: movzx  edx, sil
02138ae3: mov    rcx, qword ptr [rsp + 0x48]
02138ae8: call   0x1820b6480
02138aed: test   rax, rax
02138af0: je     0x182138e8d
02138af6: mov    qword ptr [rsp + 0x20], r15
02138afb: mov    r9, qword ptr [rsp + 0xf0]
02138b03: mov    r8, qword ptr [rsp + 0xe8]
02138b0b: movzx  edx, byte ptr [rsp + 0xe0]
02138b13: mov    rcx, rax
02138b16: call   0x1820e2340
02138b1b: xor    r8d, r8d
02138b1e: mov    rdx, qword ptr [rip + 0x1b89433]         ; [0x3cc1f58] str:'ENABLE_CHART_DYNAMICS'
02138b25: mov    rcx, r14
02138b28: call   0x18198d580                              ; System.String$$op_Equality
02138b2d: test   al, al
02138b2f: jne    0x182138b50
02138b31: xor    r8d, r8d
02138b34: mov    rdx, qword ptr [rip + 0x1be0565]         ; [0x3d190a0] str:'[ENABLE_CHART_DYNAMICS]'
02138b3b: mov    rcx, r14
02138b3e: call   0x18198d580                              ; System.String$$op_Equality
02138b43: test   al, al
02138b45: mov    r14, qword ptr [rsp + 0x48]
02138b4a: je     0x182138616
02138b50: mov    byte ptr [rsp + 0x41], 1
02138b55: jmp    0x182138611
02138b5a: mov    rdx, qword ptr [rip + 0x1ba0107]         ; [0x3cd8c68] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.Dispose()
02138b61: mov    rcx, rbx
02138b64: call   0x180006510                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
02138b69: jmp    0x182138bab
02138b6b: mov    rdx, qword ptr [rip + 0x1ba00f6]         ; [0x3cd8c68] metamethod:Method$System.Collections.Generic.List.Enumerator<ʵʸʸʲˁˁʾʶʿʿʷ>.Dispose()
02138b72: mov    rcx, qword ptr [rsp + 0x68]
02138b77: call   0x180006510                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
02138b7c: mov    rcx, qword ptr [rsp + 0x60]
02138b81: test   rcx, rcx
02138b84: jne    0x182138e93
02138b8a: xor    r15d, r15d
02138b8d: mov    r14, qword ptr [rsp + 0x48]
02138b92: movzx  eax, byte ptr [rsp + 0x40]
02138b97: mov    dword ptr [rsp + 0x54], eax
02138b9b: mov    r13, qword ptr [rsp + 0xb0]
02138ba3: movzx  esi, byte ptr [rsp + 0x190]
02138bab: xor    r9d, r9d
02138bae: lea    r8, [rsp + 0xb8]
02138bb6: movzx  edx, sil
02138bba: mov    rcx, r14
02138bbd: call   0x1820b61d0
02138bc2: test   al, al
02138bc4: je     0x182138dff
02138bca: mov    r12, qword ptr [rsp + 0xb8]
02138bd2: mov    qword ptr [rsp + 0x70], r12
02138bd7: mov    r14d, dword ptr [rsp + 0xc0]
02138bdf: mov    dword ptr [rsp + 0x48], r14d
02138be4: mov    esi, r15d
02138be7: mov    dword ptr [rsp + 0x58], esi
02138beb: nop    dword ptr [rax + rax]
02138bf0: cmp    esi, r14d
02138bf3: jge    0x182138d89
02138bf9: jae    0x182138eaa
02138bff: movsxd rax, esi
02138c02: mov    rdi, qword ptr [r12 + rax*8]
02138c06: test   rdi, rdi
02138c09: je     0x182138d82
02138c0f: cmp    rdi, r13
02138c12: je     0x182138d82
02138c18: test   r13, r13
02138c1b: je     0x182138eb0
02138c21: mov    rcx, qword ptr [rdi + 0x78]
02138c25: test   rcx, rcx
02138c28: je     0x182138eb0
02138c2e: mov    r8, qword ptr [rip + 0x1bb1e03]          ; [0x3ceaa38] metamethod:Method$System.Collections.Generic.List<ʸʵʵʾʿˀʺʽʲʾˁ>.AddRange()
02138c35: mov    rdx, qword ptr [r13 + 0x78]
02138c39: call   0x1807853f0                              ; System.Collections.Generic.List<object>$$AddRange
02138c3e: mov    rcx, qword ptr [rdi + 0x70]
02138c42: test   rcx, rcx
02138c45: je     0x182138eb0
02138c4b: mov    r8, qword ptr [rip + 0x1bafce6]          ; [0x3ce8938] metamethod:Method$System.Collections.Generic.List<ʵʷʳˁʶʺʼʲʵʴʴ>.AddRange()
02138c52: mov    rdx, qword ptr [r13 + 0x70]
02138c56: call   0x1807853f0                              ; System.Collections.Generic.List<object>$$AddRange
02138c5b: mov    rcx, qword ptr [rdi + 0x88]
02138c62: test   rcx, rcx
02138c65: je     0x182138eb0
02138c6b: mov    r8, qword ptr [rip + 0x1bad756]          ; [0x3ce63c8] metamethod:Method$System.Collections.Generic.List<ʲʵʺʹʿʵʹʷʿʲʻ>.AddRange()
02138c72: mov    rdx, qword ptr [r13 + 0x88]
02138c79: call   0x1807853f0                              ; System.Collections.Generic.List<object>$$AddRange
02138c7e: mov    rdx, qword ptr [r13 + 0x80]
02138c85: test   rdx, rdx
02138c88: je     0x182138eb0
02138c8e: mov    r8, qword ptr [rip + 0x1bae86b]          ; [0x3ce7500] metamethod:Method$System.Collections.Generic.List<ʳʷʸʽʳʹʶˁʺʳʿ>.GetEnumerator()
02138c95: lea    rcx, [rsp + 0x90]
02138c9d: call   0x18072eb50                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
02138ca2: movups xmm0, xmmword ptr [rsp + 0x90]
02138caa: movups xmmword ptr [rsp + 0xf8], xmm0
02138cb2: movsd  xmm1, qword ptr [rsp + 0xa0]
02138cbb: movsd  qword ptr [rsp + 0x108], xmm1
02138cc4: mov    qword ptr [rsp + 0x60], r15
02138cc9: lea    rbx, [rsp + 0xf8]
02138cd1: mov    qword ptr [rsp + 0x68], rbx
02138cd6: nop    word ptr [rax + rax]
02138ce0: mov    rdx, qword ptr [rip + 0x1b9f741]         ; [0x3cd8428] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.MoveNext()
02138ce7: lea    rcx, [rsp + 0xf8]
02138cef: call   0x18150e690                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
02138cf4: test   al, al
02138cf6: je     0x182138d30
02138cf8: mov    rdx, qword ptr [rsp + 0x108]
02138d00: test   rdx, rdx
02138d03: je     0x182138e9e
02138d09: movzx  eax, byte ptr [rdx + 0x20]
02138d0d: cmp    byte ptr [rdi + 0x59], al
02138d10: jl     0x182138ce0
02138d12: mov    rcx, qword ptr [rdi + 0x80]
02138d19: test   rcx, rcx
02138d1c: je     0x182138e99
02138d22: mov    r8, qword ptr [rip + 0x1bae65f]          ; [0x3ce7388] metamethod:Method$System.Collections.Generic.List<ʳʷʸʽʳʹʶˁʺʳʿ>.Add()
02138d29: call   0x182c5e830
02138d2e: jmp    0x182138ce0
02138d30: mov    rdx, qword ptr [rip + 0x1b9f631]         ; [0x3cd8368] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.Dispose()
02138d37: mov    rcx, rbx
02138d3a: call   0x180006510                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
02138d3f: jmp    0x182138d82
02138d41: mov    rdx, qword ptr [rip + 0x1b9f620]         ; [0x3cd8368] metamethod:Method$System.Collections.Generic.List.Enumerator<ʳʷʸʽʳʹʶˁʺʳʿ>.Dispose()
02138d48: mov    rcx, qword ptr [rsp + 0x68]
02138d4d: call   0x180006510                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
02138d52: mov    rcx, qword ptr [rsp + 0x60]
02138d57: test   rcx, rcx
02138d5a: jne    0x182138ea4
02138d60: xor    r15d, r15d
02138d63: movzx  ebx, byte ptr [rsp + 0x40]
02138d68: mov    dword ptr [rsp + 0x54], ebx
02138d6c: mov    r13, qword ptr [rsp + 0xb0]
02138d74: mov    esi, dword ptr [rsp + 0x58]
02138d78: mov    r14d, dword ptr [rsp + 0x48]
02138d7d: mov    r12, qword ptr [rsp + 0x70]
02138d82: inc    esi
02138d84: jmp    0x182138be7
02138d89: mov    rdi, qword ptr [rsp + 0xb8]
02138d91: mov    ebx, dword ptr [rsp + 0xc0]
02138d98: cmp    r15d, ebx
02138d9b: jge    0x182138dff
02138d9d: nop    dword ptr [rax]
02138da0: jae    0x182138eaa
02138da6: mov    eax, r15d
02138da9: mov    rcx, qword ptr [rdi + rax*8]
02138dad: test   rcx, rcx
02138db0: je     0x182138dce
02138db2: mov    eax, dword ptr [rsp + 0x54]
02138db6: mov    byte ptr [rcx + 0xa1], al
02138dbc: movzx  eax, byte ptr [rsp + 0x42]
02138dc1: mov    byte ptr [rcx + 0xa2], al
02138dc7: xor    edx, edx
02138dc9: call   0x1821550b0                              ; ʷʿʽʽʵʻʶʹʼʼʺ$$ʴʻʳʶʷʷʽʶʼʽʽ
02138dce: inc    r15d
02138dd1: cmp    r15d, ebx
02138dd4: jl     0x182138da0
02138dd6: jmp    0x182138dff
02138dd8: mov    rcx, qword ptr [rip + 0x1b73b79]         ; [0x3cac958] meta:ʶʲʻʾʾʺʴˀʷʼˀ_TypeInfo
02138ddf: cmp    dword ptr [rcx + 0xe0], 0
02138de6: jne    0x182138ded
02138de8: call   0x182f71d10
02138ded: xor    r9d, r9d
02138df0: movzx  r8d, sil
02138df4: mov    rdx, rbx
02138df7: mov    rcx, rdi
02138dfa: call   0x1821374d0                              ; ʶʲʻʾʾʺʴˀʷʼˀ$$ʲʲʴʹʳʹʸʿʴˀʺ
02138dff: lea    r11, [rsp + 0x150]
02138e07: mov    rbx, qword ptr [r11 + 0x30]
02138e0b: mov    rsi, qword ptr [r11 + 0x38]
02138e0f: movaps xmm6, xmmword ptr [r11 - 0x10]
02138e14: mov    rsp, r11
02138e17: pop    r15
02138e19: pop    r14
02138e1b: pop    r13
02138e1d: pop    r12
02138e1f: pop    rdi
02138e20: ret    
02138e21: call   0x182f71c70
02138e26: nop    
02138e27: call   0x182f71c70
02138e2c: call   0x182f71c70
02138e31: call   0x182f71c70
02138e36: lea    rcx, [rip + 0x1b74ef3]                   ; [0x3cadd30] meta:ʷʶʴʳʽʷʿʳʾˁʺ_TypeInfo
02138e3d: call   0x182f719f0
02138e42: mov    rcx, rax
02138e45: call   0x182f71c20
02138e4a: mov    rbx, rax
02138e4d: lea    rcx, [rip + 0x1b88cf4]                   ; [0x3cc1b48] str:'Invalid tom marker note number'
02138e54: call   0x182f719f0
02138e59: xor    r8d, r8d
02138e5c: mov    rdx, rax
02138e5f: mov    rcx, rbx
02138e62: call   0x18216bcc0                              ; ʷʶʴʳʽʷʿʳʾˁʺ$$.ctor
02138e67: lea    rcx, [rip + 0x1be555a]                   ; [0x3d1e3c8] metamethod:Method$ʶʲʻʾʾʺʴˀʷʼˀ.ʵʽʳʷʿʾʴʻʸʿʾ()
02138e6e: call   0x182f719f0
02138e73: mov    rdx, rax
02138e76: mov    rcx, rbx
02138e79: call   0x182f71c30
02138e7e: call   0x182f71c70
02138e83: call   0x182f71c70
02138e88: call   0x182f71c70
02138e8d: call   0x182f71c70
02138e92: nop    
02138e93: call   0x182f71d00
02138e98: nop    
02138e99: call   0x182f71c70
02138e9e: call   0x182f71c70
02138ea3: nop    
02138ea4: call   0x182f71d00
02138ea9: int3   
02138eaa: call   0x182f71c60
02138eaf: int3   
02138eb0: call   0x182f71c70
02138eb5: int3   
02138eb6: nop    
02138eb8: test   byte ptr [rdi - 0x777cfded], 0x13
02138ebf: add    al, byte ptr [rbx - 0x7cfdec78]
02138ec5: mov    byte ptr [rbx], dl
02138ec7: add    al, byte ptr [rdi]
02138ec9: mov    dword ptr [rbx], edx
02138ecb: add    al, byte ptr [rdi]
02138ecd: mov    dword ptr [rbx], edx
02138ecf: add    al, byte ptr [rdi]
02138ed1: mov    dword ptr [rbx], edx
02138ed3: add    ch, al
02138ed5: mov    byte ptr [rbx], dl
02138ed7: add    cl, ah
02138ed9: int3   
02138eda: int3   
