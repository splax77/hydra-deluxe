021554e0: push   rbp
021554e2: push   rbx
021554e3: push   rsi
021554e4: push   rdi
021554e5: push   r12
021554e7: push   r13
021554e9: push   r14
021554eb: push   r15
021554ed: sub    rsp, 0x88
021554f4: lea    rbp, [rsp + 0x30]
021554f9: cmp    byte ptr [rip + 0x1ddba5d], 0            ; [0x3f30f5d] (bss)
02155500: mov    r13, r8
02155503: movaps xmmword ptr [rbp + 0x40], xmm6
02155507: mov    r12, rdx
0215550a: mov    rbx, rcx
0215550d: jne    0x1821555c2
02155513: lea    rcx, [rip + 0x1bccd4e]                   ; [0x3d22268] metamethod:Method$System.MemoryExtensions.IndexOf<char>()
0215551a: call   0x182f719d0
0215551f: lea    rcx, [rip + 0x1bcd55a]                   ; [0x3d22a80] metamethod:Method$System.MemoryExtensions.SequenceEqual<char>()
02155526: call   0x182f719d0
0215552b: lea    rcx, [rip + 0x1bcd6c6]                   ; [0x3d22bf8] metamethod:Method$System.MemoryExtensions.StartsWith<char>()
02155532: call   0x182f719d0
02155537: lea    rcx, [rip + 0x1b65572]                   ; [0x3cbaab0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
0215553e: call   0x182f719d0
02155543: lea    rcx, [rip + 0x1b65616]                   ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
0215554a: call   0x182f719d0
0215554f: lea    rcx, [rip + 0x1b656c2]                   ; [0x3cbac18] metamethod:Method$System.ReadOnlySpan<char>.ToString()
02155556: call   0x182f719d0
0215555b: lea    rcx, [rip + 0x1b65986]                   ; [0x3cbaee8] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
02155562: call   0x182f719d0
02155567: lea    rcx, [rip + 0x1b6d272]                   ; [0x3cc27e0] metamethod:Method$System.Span<char>..ctor()
0215556e: call   0x182f719d0
02155573: lea    rcx, [rip + 0x1b6da46]                   ; [0x3cc2fc0] metamethod:Method$System.Span<char>.get_Length()
0215557a: call   0x182f719d0
0215557f: lea    rcx, [rip + 0x1b6daf2]                   ; [0x3cc3078] metamethod:Method$System.Span<char>.op_Implicit()
02155586: call   0x182f719d0
0215558b: lea    rcx, [rip + 0x1bcf20e]                   ; [0x3d247a0] metamethod:Method$ʷʿʽʽʵʻʶʹʼʼʺ.ʴʼʻʹʾʲʼʹʷʸʳ()
02155592: call   0x182f719d0
02155597: lea    rcx, [rip + 0x1badbfa]                   ; [0x3d03198] metamethod:Method$System.ValueTuple<ˁʹʴʸʸʲʸˁʺʸʸ, string, long>..ctor()
0215559e: call   0x182f719d0
021555a3: lea    rcx, [rip + 0x1bad096]                   ; [0x3d02640] str:'mix'
021555aa: call   0x182f719d0
021555af: lea    rcx, [rip + 0x1bb004a]                   ; [0x3d05600] str:'drums'
021555b6: call   0x182f719d0
021555bb: mov    byte ptr [rip + 0x1ddb99b], 1            ; [0x3f30f5d] (bss)
021555c2: xorps  xmm0, xmm0
021555c5: lea    rdx, [rbp + 0x10]
021555c9: movups xmmword ptr [rbp + 0x30], xmm0
021555cd: xor    eax, eax
021555cf: xor    r15d, r15d
021555d2: movups xmm0, xmmword ptr [rbx]
021555d5: mov    dword ptr [rbp + 0xa0], r15d
021555dc: xor    r8d, r8d
021555df: xorps  xmm1, xmm1
021555e2: lea    rcx, [rbp]
021555e6: movups xmmword ptr [r13], xmm1
021555eb: mov    qword ptr [r13 + 0x10], rax
021555ef: movaps xmmword ptr [rbp + 0x10], xmm0
021555f3: call   0x181b63c90                              ; System.MemoryExtensions$$Trim
021555f8: mov    ebx, dword ptr [rax + 8]
021555fb: mov    rsi, qword ptr [rax]
021555fe: test   ebx, ebx
02155600: jle    0x18215564d
02155602: cmp    word ptr [rsi], 0x5b
02155606: jne    0x18215564d
02155608: lea    edi, [rbx - 1]
0215560b: cmp    edi, ebx
0215560d: jae    0x1821559f7
02155613: movsxd rax, edi
02155616: cmp    word ptr [rsi + rax*2], 0x5d
0215561b: jne    0x182155620
0215561d: lea    edi, [rbx - 2]
02155620: mov    r14, qword ptr [rip + 0x1b65539]         ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
02155627: lea    eax, [rbx - 1]
0215562a: cmp    edi, eax
0215562c: jbe    0x182155635
0215562e: xor    ecx, ecx
02155630: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
02155635: mov    rcx, qword ptr [r14 + 0x20]
02155639: add    rsi, 2
0215563d: test   byte ptr [rcx + 0x135], 1
02155644: jne    0x18215564b
02155646: call   0x182f76a10
0215564b: mov    ebx, edi
0215564d: movsxd r8, ebx
02155650: add    r8, r8
02155653: test   ebx, ebx
02155655: je     0x18215567d
02155657: lea    rax, [r8 + 0xf]
0215565b: cmp    rax, r8
0215565e: ja     0x18215566a
02155660: movabs rax, 0xffffffffffffff0
0215566a: and    rax, 0xfffffffffffffff0
0215566e: call   0x18303d2f0
02155673: sub    rsp, rax
02155676: lea    rdi, [rsp + 0x30]
0215567b: jmp    0x182155680
0215567d: mov    rdi, r15
02155680: xor    edx, edx
02155682: mov    rcx, rdi
02155685: call   0x18306ff40
0215568a: mov    r8d, 0x20
02155690: test   ebx, ebx
02155692: jns    0x182155768
02155698: xor    ecx, ecx
0215569a: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
0215569f: mov    r8, qword ptr [rip + 0x1b6d9d2]          ; [0x3cc3078] metamethod:Method$System.Span<char>.op_Implicit()
021556a6: lea    rdx, [rbp]
021556aa: lea    rcx, [rbp + 0x10]
021556ae: mov    qword ptr [rbp], rdi
021556b2: mov    dword ptr [rbp + 8], ebx
021556b5: mov    dword ptr [rbp + 0xc], r15d
021556b9: call   0x1809d30a0                              ; System.Span<ʻʵʾʵʻʺʼʲʼʶʵ.ˀʶʵʺʴʻʻʼʸʸˀ>$$op_Implicit
021556be: mov    r14, qword ptr [rbp + 0x10]
021556c2: lea    rcx, [rbp + 0x10]
021556c6: mov    eax, dword ptr [rbp + 0x1c]
021556c9: mov    edx, 0x20
021556ce: mov    esi, dword ptr [rbp + 0x18]
021556d1: mov    r8, qword ptr [rip + 0x1bccb90]          ; [0x3d22268] metamethod:Method$System.MemoryExtensions.IndexOf<char>()
021556d8: mov    qword ptr [rbp + 0x10], r14
021556dc: mov    dword ptr [rbp + 0x1c], eax
021556df: mov    dword ptr [rbp + 0x18], esi
021556e2: call   0x182c79c90
021556e7: movsxd rbx, eax
021556ea: cmp    ebx, -1
021556ed: je     0x1821559e0
021556f3: mov    rdi, qword ptr [rip + 0x1b65466]         ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
021556fa: cmp    ebx, esi
021556fc: jbe    0x182155705
021556fe: xor    ecx, ecx
02155700: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
02155705: mov    rcx, qword ptr [rdi + 0x20]
02155709: mov    dword ptr [rbp + 0xc], r15d
0215570d: test   byte ptr [rcx + 0x135], 1
02155714: jne    0x18215571b
02155716: call   0x182f76a10
0215571b: cmp    byte ptr [rip + 0x1dce38d], r15b         ; [0x3f23aaf] (bss)
02155722: mov    rdi, qword ptr [rip + 0x1bacf17]         ; [0x3d02640] str:'mix'
02155729: mov    qword ptr [rbp], r14
0215572d: mov    dword ptr [rbp + 8], ebx
02155730: jne    0x182155745
02155732: lea    rcx, [rip + 0x1b64fef]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
02155739: call   0x182f719d0
0215573e: mov    byte ptr [rip + 0x1dce36a], 1            ; [0x3f23aaf] (bss)
02155745: test   rdi, rdi
02155748: je     0x18215579f
0215574a: xor    edx, edx
0215574c: mov    dword ptr [rbp + 0x1c], r15d
02155750: mov    rcx, rdi
02155753: call   0x18198ea30                              ; System.String$$GetRawStringData
02155758: mov    qword ptr [rbp + 0x10], rax
0215575c: mov    eax, dword ptr [rdi + 0x10]
0215575f: mov    dword ptr [rbp + 0x18], eax
02155762: movaps xmm0, xmmword ptr [rbp + 0x10]
02155766: jmp    0x1821557a2
02155768: mov    ecx, r15d
0215576b: cmp    r15d, ebx
0215576e: jge    0x18215569f
02155774: cmp    ecx, ebx
02155776: jae    0x1821559f7
0215577c: movsxd rax, ecx
0215577f: movzx  edx, word ptr [rsi + rax*2]
02155783: movsxd rax, ecx
02155786: cmp    dx, 0x5f
0215578a: jne    0x182155790
0215578c: movzx  edx, r8w
02155790: inc    ecx
02155792: mov    word ptr [rdi + rax*2], dx
02155796: cmp    ecx, ebx
02155798: jl     0x182155776
0215579a: jmp    0x18215569f
0215579f: xorps  xmm0, xmm0
021557a2: mov    r8, qword ptr [rip + 0x1bcd2d7]          ; [0x3d22a80] metamethod:Method$System.MemoryExtensions.SequenceEqual<char>()
021557a9: lea    rdx, [rbp + 0x10]
021557ad: movdqa xmmword ptr [rbp + 0x10], xmm0
021557b2: lea    rcx, [rbp]
021557b6: movaps xmm0, xmmword ptr [rbp]
021557ba: movdqa xmmword ptr [rbp], xmm0
021557bf: call   0x182c79e20
021557c4: test   al, al
021557c6: je     0x1821559e0
021557cc: mov    rdi, qword ptr [rip + 0x1b652dd]         ; [0x3cbaab0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
021557d3: cmp    ebx, esi
021557d5: jbe    0x1821557de
021557d7: xor    ecx, ecx
021557d9: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
021557de: mov    rcx, qword ptr [rdi + 0x20]
021557e2: lea    r14, [r14 + rbx*2]
021557e6: mov    dword ptr [rbp + 0x1c], r15d
021557ea: test   byte ptr [rcx + 0x135], 1
021557f1: jne    0x1821557f8
021557f3: call   0x182f76a10
021557f8: mov    qword ptr [rbp + 0x10], r14
021557fc: lea    rdx, [rbp + 0x10]
02155800: sub    esi, ebx
02155802: lea    rcx, [rbp]
02155806: mov    dword ptr [rbp + 0x18], esi
02155809: xor    r8d, r8d
0215580c: movaps xmm0, xmmword ptr [rbp + 0x10]
02155810: movdqa xmmword ptr [rbp + 0x10], xmm0
02155815: call   0x181b63b80                              ; System.MemoryExtensions$$TrimStart
0215581a: mov    r8, qword ptr [rip + 0x1bcca47]          ; [0x3d22268] metamethod:Method$System.MemoryExtensions.IndexOf<char>()
02155821: mov    edx, 0x20
02155826: mov    ecx, dword ptr [rax + 0xc]
02155829: mov    r14, qword ptr [rax]
0215582c: mov    edi, dword ptr [rax + 8]
0215582f: mov    dword ptr [rbp + 0x1c], ecx
02155832: lea    rcx, [rbp + 0x10]
02155836: mov    qword ptr [rbp + 0x10], r14
0215583a: mov    dword ptr [rbp + 0x18], edi
0215583d: call   0x182c79c90
02155842: movsxd rbx, eax
02155845: cmp    ebx, -1
02155848: je     0x1821559e0
0215584e: mov    rsi, qword ptr [rip + 0x1b6530b]         ; [0x3cbab60] metamethod:Method$System.ReadOnlySpan<char>.Slice()
02155855: cmp    ebx, edi
02155857: jbe    0x182155860
02155859: xor    ecx, ecx
0215585b: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
02155860: mov    rcx, qword ptr [rsi + 0x20]
02155864: mov    dword ptr [rbp + 0x1c], r15d
02155868: test   byte ptr [rcx + 0x135], 1
0215586f: jne    0x182155876
02155871: call   0x182f76a10
02155876: mov    qword ptr [rbp + 0x10], r14
0215587a: lea    rdx, [rbp + 0xa0]
02155881: mov    dword ptr [rbp + 0x18], ebx
02155884: lea    rcx, [rbp + 0x10]
02155888: movaps xmm0, xmmword ptr [rbp + 0x10]
0215588c: xor    r8d, r8d
0215588f: movdqa xmmword ptr [rbp + 0x10], xmm0
02155894: call   0x181b5f340                              ; System.Int32$$TryParse
02155899: test   al, al
0215589b: je     0x1821559e0
021558a1: mov    ecx, dword ptr [rbp + 0xa0]
021558a7: xor    edx, edx
021558a9: call   0x1820c6840                              ; ʿʶʻʺʼʾʺʵʴʺʵ$$ʻˁˁʿʶʷʴˀʵʻʺ
021558ae: movzx  r15d, al
021558b2: cmp    al, 0xff
021558b4: je     0x1821559e0
021558ba: mov    rsi, qword ptr [rip + 0x1b651ef]         ; [0x3cbaab0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
021558c1: cmp    ebx, edi
021558c3: jbe    0x1821558cc
021558c5: xor    ecx, ecx
021558c7: call   0x181b85af0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
021558cc: mov    rcx, qword ptr [rsi + 0x20]
021558d0: lea    r14, [r14 + rbx*2]
021558d4: mov    dword ptr [rbp + 0x1c], 0
021558db: test   byte ptr [rcx + 0x135], 1
021558e2: jne    0x1821558e9
021558e4: call   0x182f76a10
021558e9: mov    qword ptr [rbp + 0x10], r14
021558ed: lea    rdx, [rbp + 0x10]
021558f1: sub    edi, ebx
021558f3: lea    rcx, [rbp]
021558f7: mov    dword ptr [rbp + 0x18], edi
021558fa: xor    r8d, r8d
021558fd: movaps xmm0, xmmword ptr [rbp + 0x10]
02155901: movdqa xmmword ptr [rbp + 0x10], xmm0
02155906: call   0x181b63b80                              ; System.MemoryExtensions$$TrimStart
0215590b: cmp    byte ptr [rip + 0x1dce19d], 0            ; [0x3f23aaf] (bss)
02155912: mov    rbx, qword ptr [rip + 0x1bafce7]         ; [0x3d05600] str:'drums'
02155919: movups xmm6, xmmword ptr [rax]
0215591c: movdqa xmmword ptr [rbp + 0x30], xmm6
02155921: jne    0x182155936
02155923: lea    rcx, [rip + 0x1b64dfe]                   ; [0x3cba728] metamethod:Method$System.ReadOnlySpan<char>..ctor()
0215592a: call   0x182f719d0
0215592f: mov    byte ptr [rip + 0x1dce179], 1            ; [0x3f23aaf] (bss)
02155936: test   rbx, rbx
02155939: je     0x18215595c
0215593b: xor    edx, edx
0215593d: mov    dword ptr [rbp + 0x1c], 0
02155944: mov    rcx, rbx
02155947: call   0x18198ea30                              ; System.String$$GetRawStringData
0215594c: mov    qword ptr [rbp + 0x10], rax
02155950: mov    eax, dword ptr [rbx + 0x10]
02155953: mov    dword ptr [rbp + 0x18], eax
02155956: movaps xmm0, xmmword ptr [rbp + 0x10]
0215595a: jmp    0x18215595f
0215595c: xorps  xmm0, xmm0
0215595f: mov    r8, qword ptr [rip + 0x1bcd292]          ; [0x3d22bf8] metamethod:Method$System.MemoryExtensions.StartsWith<char>()
02155966: lea    rdx, [rbp + 0x10]
0215596a: lea    rcx, [rbp]
0215596e: movdqa xmmword ptr [rbp + 0x10], xmm0
02155973: movdqa xmmword ptr [rbp], xmm6
02155978: call   0x182c79f60
0215597d: test   al, al
0215597f: je     0x1821559e0
02155981: mov    rdx, qword ptr [rip + 0x1b65290]         ; [0x3cbac18] metamethod:Method$System.ReadOnlySpan<char>.ToString()
02155988: lea    rcx, [rbp + 0x30]
0215598c: call   0x18096c0f0                              ; System.ReadOnlySpan<char>$$ToString
02155991: xor    ecx, ecx
02155993: xorps  xmm0, xmm0
02155996: mov    qword ptr [rbp + 0x20], rcx
0215599a: mov    r9, r12
0215599d: mov    rcx, qword ptr [rip + 0x1bad7f4]         ; [0x3d03198] metamethod:Method$System.ValueTuple<ˁʹʴʸʸʲʸˁʺʸʸ, string, long>..ctor()
021559a4: mov    r8, rax
021559a7: mov    qword ptr [rsp + 0x20], rcx
021559ac: movzx  edx, r15b
021559b0: lea    rcx, [rbp + 0x10]
021559b4: movups xmmword ptr [rbp + 0x10], xmm0
021559b8: call   0x180d15840                              ; System.ValueTuple<SByteEnum, object, long>$$.ctor
021559bd: movups xmm0, xmmword ptr [rbp + 0x10]
021559c1: lea    rcx, [r13 + 8]
021559c5: xor    edx, edx
021559c7: movsd  xmm1, qword ptr [rbp + 0x20]
021559cc: movups xmmword ptr [r13], xmm0
021559d1: movsd  qword ptr [r13 + 0x10], xmm1
021559d7: call   0x182f70bf0
021559dc: mov    al, 1
021559de: jmp    0x1821559e2
021559e0: xor    al, al
021559e2: movaps xmm6, xmmword ptr [rbp + 0x40]
021559e6: lea    rsp, [rbp + 0x58]
021559ea: pop    r15
021559ec: pop    r14
021559ee: pop    r13
021559f0: pop    r12
021559f2: pop    rdi
021559f3: pop    rsi
021559f4: pop    rbx
021559f5: pop    rbp
021559f6: ret    
021559f7: call   0x182f71c60
021559fc: int3   
021559fd: int3   
