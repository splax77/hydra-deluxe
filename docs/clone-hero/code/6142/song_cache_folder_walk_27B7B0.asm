0027b7b0: mov    qword ptr [rsp + 8], rcx
0027b7b5: push   rbp
0027b7b6: push   rsi
0027b7b7: push   rdi
0027b7b8: push   r12
0027b7ba: push   r13
0027b7bc: push   r14
0027b7be: push   r15
0027b7c0: sub    rsp, 0x240
0027b7c7: lea    rbp, [rsp + 0x20]
0027b7cc: mov    qword ptr [rbp + 0x268], rbx
0027b7d3: movaps xmmword ptr [rbp + 0x210], xmm6
0027b7da: movaps xmmword ptr [rbp + 0x200], xmm7
0027b7e1: mov    r15, rcx
0027b7e4: cmp    byte ptr [rip + 0x3c91f4a], 0            ; [0x3f0d735] (bss)
0027b7eb: jne    0x18027b9b4
0027b7f1: lea    rcx, [rip + 0x3a5cb58]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
0027b7f8: call   0x182f609b0
0027b7fd: lea    rcx, [rip + 0x3a614bc]                   ; [0x3cdccc0] meta:System.IO.DirectoryInfo_TypeInfo
0027b804: call   0x182f609b0
0027b809: lea    rcx, [rip + 0x3a3f330]                   ; [0x3cbab40] metamethod:Method$System.Collections.Generic.List.Enumerator<string>.Dispose()
0027b810: call   0x182f609b0
0027b815: lea    rcx, [rip + 0x3a3f3dc]                   ; [0x3cbabf8] metamethod:Method$System.Collections.Generic.List.Enumerator<string>.MoveNext()
0027b81c: call   0x182f609b0
0027b821: lea    rcx, [rip + 0x3a3f488]                   ; [0x3cbacb0] metamethod:Method$System.Collections.Generic.List.Enumerator<string>.get_Current()
0027b828: call   0x182f609b0
0027b82d: lea    rcx, [rip + 0x3a7405c]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
0027b834: call   0x182f609b0
0027b839: lea    rcx, [rip + 0x3a61410]                   ; [0x3cdcc50] metamethod:Method$System.Collections.Generic.HashSet<string>.Add()
0027b840: call   0x182f609b0
0027b845: lea    rcx, [rip + 0x3a614c4]                   ; [0x3cdcd10] metamethod:Method$System.Collections.Generic.HashSet<string>.Clear()
0027b84c: call   0x182f609b0
0027b851: lea    rcx, [rip + 0x3a82478]                   ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
0027b858: call   0x182f609b0
0027b85d: lea    rcx, [rip + 0x3a54d8c]                   ; [0x3cd05f0] meta:System.Collections.Generic.IEnumerable<string>_TypeInfo
0027b864: call   0x182f609b0
0027b869: lea    rcx, [rip + 0x3a53100]                   ; [0x3cce970] meta:System.Collections.Generic.IEnumerable<FileInfo>_TypeInfo
0027b870: call   0x182f609b0
0027b875: lea    rcx, [rip + 0x3a59794]                   ; [0x3cd5010] meta:System.Collections.Generic.IEnumerator<FileInfo>_TypeInfo
0027b87c: call   0x182f609b0
0027b881: lea    rcx, [rip + 0x3a5b888]                   ; [0x3cd7110] meta:System.Collections.Generic.IEnumerator<string>_TypeInfo
0027b888: call   0x182f609b0
0027b88d: lea    rcx, [rip + 0x3a8396c]                   ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
0027b894: call   0x182f609b0
0027b899: lea    rcx, [rip + 0x3a3cc10]                   ; [0x3cb84b0] metamethod:Method$System.Collections.Generic.List<string>.GetEnumerator()
0027b8a0: call   0x182f609b0
0027b8a5: lea    rcx, [rip + 0x3a8ddac]                   ; [0x3d09658] metamethod:Method$System.MemoryExtensions.LastIndexOf<char>()
0027b8ac: call   0x182f609b0
0027b8b1: lea    rcx, [rip + 0x3a3b898]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
0027b8b8: call   0x182f609b0
0027b8bd: lea    rcx, [rip + 0x3a26064]                   ; [0x3ca1928] metamethod:Method$System.ReadOnlySpan<char>.Slice()
0027b8c4: call   0x182f609b0
0027b8c9: lea    rcx, [rip + 0x3a26110]                   ; [0x3ca19e0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
0027b8d0: call   0x182f609b0
0027b8d5: lea    rcx, [rip + 0x3a261b4]                   ; [0x3ca1a90] metamethod:Method$System.ReadOnlySpan<char>.ToString()
0027b8dc: call   0x182f609b0
0027b8e1: lea    rcx, [rip + 0x3a26478]                   ; [0x3ca1d60] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
0027b8e8: call   0x182f609b0
0027b8ed: lea    rcx, [rip + 0x3a2e2e4]                   ; [0x3ca9bd8] metamethod:Method$System.Span<char>.Slice()
0027b8f4: call   0x182f609b0
0027b8f9: lea    rcx, [rip + 0x3a2e390]                   ; [0x3ca9c90] metamethod:Method$System.Span<char>.ToString()
0027b900: call   0x182f609b0
0027b905: lea    rcx, [rip + 0x3a2ddc4]                   ; [0x3ca96d0] metamethod:Method$System.Span<char>..ctor()
0027b90c: call   0x182f609b0
0027b911: lea    rcx, [rip + 0x3a2e5a0]                   ; [0x3ca9eb8] metamethod:Method$System.Span<char>.get_Length()
0027b918: call   0x182f609b0
0027b91d: lea    rcx, [rip + 0x3a2e64c]                   ; [0x3ca9f70] metamethod:Method$System.Span<char>.op_Implicit()
0027b924: call   0x182f609b0
0027b929: lea    rcx, [rip + 0x3a18950]                   ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
0027b930: call   0x182f609b0
0027b935: lea    rcx, [rip + 0x3a1cf0c]                   ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
0027b93c: call   0x182f609b0
0027b941: lea    rcx, [rip + 0x3a172b8]                   ; [0x3c92c00] metamethod:Method$ʺˀʹʻˀʾʸʻʾʽʺ.ʲʼʲʲʷʺʳʼʺʽʵ()
0027b948: call   0x182f609b0
0027b94d: lea    rcx, [rip + 0x3a1dc2c]                   ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0027b954: call   0x182f609b0
0027b959: lea    rcx, [rip + 0x3a34e10]                   ; [0x3cb0770] str:'Ratio'
0027b960: call   0x182f609b0
0027b965: lea    rcx, [rip + 0x3a334e4]                   ; [0x3caee50] str:'RAM: {0} MBs'
0027b96c: call   0x182f609b0
0027b971: lea    rcx, [rip + 0x3a2a630]                   ; [0x3ca5fa8] str:'saVersion'
0027b978: call   0x182f609b0
0027b97d: lea    rcx, [rip + 0x3a3d70c]                   ; [0x3cb9090] str:'Tom3'
0027b984: call   0x182f609b0
0027b989: lea    rcx, [rip + 0x3a2b748]                   ; [0x3ca70d8] str:'ERROR: These folders either have no valid metadata file (song.ini), or the metadata does not include a valid song name!'
0027b990: call   0x182f609b0
0027b995: lea    rcx, [rip + 0x3a415ec]                   ; [0x3cbcf88] str:'Restart'
0027b99c: call   0x182f609b0
0027b9a1: lea    rcx, [rip + 0x3a82fb0]                   ; [0x3cfe958] str:'Highway Shake'
0027b9a8: call   0x182f609b0
0027b9ad: mov    byte ptr [rip + 0x3c91d81], 1            ; [0x3f0d735] (bss)
0027b9b4: xor    esi, esi
0027b9b6: mov    qword ptr [rbp + 0x48], rsi
0027b9ba: xorps  xmm0, xmm0
0027b9bd: xor    eax, eax
0027b9bf: movups xmmword ptr [rbp + 0xc0], xmm0
0027b9c6: mov    qword ptr [rbp + 0xd0], rax
0027b9cd: mov    qword ptr [rbp + 0x50], rsi
0027b9d1: movups xmmword ptr [rbp + 0x1c0], xmm0
0027b9d8: xorps  xmm1, xmm1
0027b9db: movups xmmword ptr [rbp + 0xa0], xmm1
0027b9e2: mov    dword ptr [rbp + 0x78], esi
0027b9e5: mov    rcx, qword ptr [r15 + 0x90]
0027b9ec: test   rcx, rcx
0027b9ef: je     0x18027c702
0027b9f5: mov    rdx, qword ptr [rip + 0x3a61314]         ; [0x3cdcd10] metamethod:Method$System.Collections.Generic.HashSet<string>.Clear()
0027b9fc: call   0x181743720                              ; System.Collections.Generic.HashSet<ˁʶʾʿʲʵʷʲʼʵʻ>$$Clear
0027ba01: mov    eax, dword ptr [rsp]
0027ba04: sub    rsp, 0xd0
0027ba0b: lea    rbx, [rsp + 0x20]
0027ba10: mov    qword ptr [rbp], rbx
0027ba14: mov    eax, dword ptr [rbx]
0027ba16: mov    qword ptr [rbp + 0x30], rbx
0027ba1a: xor    edx, edx
0027ba1c: mov    r8d, 0xc2
0027ba22: mov    rcx, rbx
0027ba25: call   0x18305d9d0
0027ba2a: xorps  xmm0, xmm0
0027ba2d: movups xmmword ptr [rbp + 0x80], xmm0
0027ba34: xor    ecx, ecx
0027ba36: call   0x181b75520                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
0027ba3b: mov    r14d, dword ptr [rbp + 0x8c]
0027ba42: mov    dword ptr [rbp + 0x9c], r14d
0027ba49: mov    rcx, qword ptr [rip + 0x3a18830]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
0027ba50: cmp    dword ptr [rcx + 0xe0], esi
0027ba56: jne    0x18027ba5d
0027ba58: call   0x182f60cf0
0027ba5d: xor    ecx, ecx
0027ba5f: call   0x180308000                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʻʶʿˁʶʼʻʲʹʺʴ
0027ba64: mov    r13, rax
0027ba67: mov    qword ptr [rbp + 0x278], rax
0027ba6e: nop    
0027ba70: mov    r12d, esi
0027ba73: mov    dword ptr [rbp + 0x270], esi
0027ba79: test   rax, rax
0027ba7c: je     0x18027c702
0027ba82: cmp    r12d, dword ptr [r13 + 0x18]
0027ba86: jge    0x18027bc84
0027ba8c: jae    0x18027c6a5
0027ba92: movsxd rax, r12d
0027ba95: mov    rbx, qword ptr [r13 + rax*8 + 0x20]
0027ba9a: mov    rcx, qword ptr [rip + 0x3a6121f]         ; [0x3cdccc0] meta:System.IO.DirectoryInfo_TypeInfo
0027baa1: call   0x182f60c00
0027baa6: mov    rdi, rax
0027baa9: xor    r8d, r8d
0027baac: mov    rdx, rbx
0027baaf: mov    rcx, rax
0027bab2: call   0x181b119d0                              ; System.IO.DirectoryInfo$$.ctor
0027bab7: test   rdi, rdi
0027baba: je     0x18027c702
0027bac0: mov    r8, qword ptr [rdi]
0027bac3: mov    rdx, qword ptr [r8 + 0x1e0]
0027baca: mov    rcx, rdi
0027bacd: call   qword ptr [r8 + 0x1d8]
0027bad4: test   al, al
0027bad6: je     0x18027bc71
0027badc: xor    edx, edx
0027bade: mov    rcx, rdi
0027bae1: call   0x181b111f0                              ; System.IO.DirectoryInfo$$EnumerateFiles
0027bae6: test   rax, rax
0027bae9: je     0x18027c702
0027baef: xor    ecx, ecx
0027baf1: mov    r8, rax
0027baf4: mov    rdx, qword ptr [rip + 0x3a52e75]         ; [0x3cce970] meta:System.Collections.Generic.IEnumerable<FileInfo>_TypeInfo
0027bafb: call   0x182c44210
0027bb00: mov    qword ptr [rbp + 0x48], rax
0027bb04: mov    qword ptr [rbp + 0x38], rsi
0027bb08: lea    rbx, [rbp + 0x48]
0027bb0c: mov    qword ptr [rbp + 0x40], rbx
0027bb10: mov    r8, qword ptr [rbp + 0x48]
0027bb14: test   r8, r8
0027bb17: je     0x18027c6c0
0027bb1d: xor    ecx, ecx
0027bb1f: mov    rdx, qword ptr [rip + 0x3a836da]         ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
0027bb26: call   0x182c44210
0027bb2b: test   al, al
0027bb2d: je     0x18027bbf5
0027bb33: mov    r8, qword ptr [rbp + 0x48]
0027bb37: test   r8, r8
0027bb3a: je     0x18027c6bb
0027bb40: xor    ecx, ecx
0027bb42: mov    rdx, qword ptr [rip + 0x3a594c7]         ; [0x3cd5010] meta:System.Collections.Generic.IEnumerator<FileInfo>_TypeInfo
0027bb49: call   0x182c44210
0027bb4e: mov    rdi, rax
0027bb51: test   rax, rax
0027bb54: je     0x18027c6b6
0027bb5a: xor    edx, edx
0027bb5c: mov    rcx, rax
0027bb5f: call   0x181b1a1f0                              ; System.IO.FileSystemInfo$$get_Extension
0027bb64: xor    r8d, r8d
0027bb67: mov    rdx, qword ptr [rip + 0x3a4141a]         ; [0x3cbcf88] str:'Restart'
0027bb6e: mov    rcx, rax
0027bb71: call   0x181981570                              ; System.String$$op_Equality
0027bb76: test   al, al
0027bb78: je     0x18027bb10
0027bb7a: mov    rax, qword ptr [rdi]
0027bb7d: mov    rdx, qword ptr [rax + 0x1c0]
0027bb84: mov    rcx, rdi
0027bb87: call   qword ptr [rax + 0x1b8]
0027bb8d: test   rax, rax
0027bb90: je     0x18027c6b1
0027bb96: xor    edx, edx
0027bb98: mov    rcx, rax
0027bb9b: call   0x181989310                              ; System.String$$ToLowerInvariant
0027bba0: mov    rsi, rax
0027bba3: xor    edx, edx
0027bba5: mov    rcx, rax
0027bba8: call   0x181b1ab40                              ; System.IO.File$$Exists
0027bbad: mov    r15, qword ptr [r15 + 0x90]
0027bbb4: test   al, al
0027bbb6: je     0x18027bbce
0027bbb8: mov    rax, qword ptr [rdi]
0027bbbb: mov    rdx, qword ptr [rax + 0x1c0]
0027bbc2: mov    rcx, rdi
0027bbc5: call   qword ptr [rax + 0x1b8]
0027bbcb: mov    rsi, rax
0027bbce: test   r15, r15
0027bbd1: je     0x18027c6ab
0027bbd7: mov    r8, qword ptr [rip + 0x3a61072]          ; [0x3cdcc50] metamethod:Method$System.Collections.Generic.HashSet<string>.Add()
0027bbde: mov    rdx, rsi
0027bbe1: mov    rcx, r15
0027bbe4: call   0x181743600                              ; System.Collections.Generic.HashSet<object>$$Add
0027bbe9: mov    r15, qword ptr [rbp + 0x260]
0027bbf0: jmp    0x18027bb10
0027bbf5: cmp    qword ptr [rbx], 0
0027bbf9: je     0x18027bc0c
0027bbfb: xor    ecx, ecx
0027bbfd: mov    r8, qword ptr [rbx]
0027bc00: mov    rdx, qword ptr [rip + 0x3a820c9]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
0027bc07: call   0x182c42550
0027bc0c: mov    rbx, qword ptr [rbp]
0027bc10: xor    esi, esi
0027bc12: jmp    0x18027bc75
0027bc14: mov    r8, qword ptr [rbp + 0x40]
0027bc18: cmp    qword ptr [r8], 0
0027bc1c: je     0x18027bc2f
0027bc1e: xor    ecx, ecx
0027bc20: mov    r8, qword ptr [r8]
0027bc23: mov    rdx, qword ptr [rip + 0x3a820a6]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
0027bc2a: call   0x182c42550
0027bc2f: mov    rcx, qword ptr [rbp + 0x38]
0027bc33: test   rcx, rcx
0027bc36: jne    0x18027c6c6
0027bc3c: xor    esi, esi
0027bc3e: mov    r14d, dword ptr [rbp + 0x9c]
0027bc45: mov    r13, qword ptr [rbp + 0x278]
0027bc4c: mov    r12d, dword ptr [rbp + 0x270]
0027bc53: mov    rbx, qword ptr [rbp + 0x30]
0027bc57: mov    qword ptr [rbp], rbx
0027bc5b: mov    r15, qword ptr [rbp + 0x260]
0027bc62: inc    r12d
0027bc65: mov    dword ptr [rbp + 0x270], r12d
0027bc6c: jmp    0x18027ba82
0027bc71: mov    rbx, qword ptr [rbp]
0027bc75: inc    r12d
0027bc78: mov    dword ptr [rbp + 0x270], r12d
0027bc7f: jmp    0x18027ba82
0027bc84: mov    rax, qword ptr [rip + 0x3a73c05]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
0027bc8b: cmp    dword ptr [rax + 0xe0], 0
0027bc92: jne    0x18027bca3
0027bc94: mov    rcx, rax
0027bc97: call   0x182f60cf0
0027bc9c: mov    rax, qword ptr [rip + 0x3a73bed]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
0027bca3: mov    rax, qword ptr [rax + 0xb8]
0027bcaa: mov    rcx, qword ptr [rax + 8]
0027bcae: test   rcx, rcx
0027bcb1: je     0x18027c702
0027bcb7: mov    qword ptr [rbp + 0x30], rbx
0027bcbb: mov    r13d, 0xffffff5a
0027bcc1: mov    dword ptr [rbp + 0x278], r13d
0027bcc8: mov    dword ptr [rbp + 8], r13d
0027bccc: mov    rdx, qword ptr [rcx + 0x98]
0027bcd3: test   rdx, rdx
0027bcd6: je     0x18027c702
0027bcdc: mov    r8, qword ptr [rip + 0x3a3c7cd]          ; [0x3cb84b0] metamethod:Method$System.Collections.Generic.List<string>.GetEnumerator()
0027bce3: lea    rcx, [rbp + 0x1a0]
0027bcea: call   0x18071c480                              ; System.Collections.Generic.List<zSDEFvrHcwablfPQnYQrBdwuaKoGb.GWKxPOWIKesulFdKzwlOvEHpfeku>$$GetEnumerator
0027bcef: movups xmm0, xmmword ptr [rbp + 0x1a0]
0027bcf6: movups xmmword ptr [rbp + 0xc0], xmm0
0027bcfd: movsd  xmm1, qword ptr [rbp + 0x1b0]
0027bd05: movsd  qword ptr [rbp + 0xd0], xmm1
0027bd0d: mov    qword ptr [rbp + 0x38], rsi
0027bd11: lea    rax, [rbp + 0xc0]
0027bd18: mov    qword ptr [rbp + 0x40], rax
0027bd1c: nop    dword ptr [rax]
0027bd20: mov    rdx, qword ptr [rip + 0x3a3eed1]         ; [0x3cbabf8] metamethod:Method$System.Collections.Generic.List.Enumerator<string>.MoveNext()
0027bd27: lea    rcx, [rbp + 0xc0]
0027bd2e: call   0x1814fb3b0                              ; System.Collections.Generic.List.Enumerator<object>$$MoveNext
0027bd33: test   al, al
0027bd35: je     0x18027c652
0027bd3b: mov    rbx, qword ptr [rbp + 0xd0]
0027bd42: xor    edx, edx
0027bd44: mov    rcx, rbx
0027bd47: call   0x181b12270                              ; System.IO.Directory$$Exists
0027bd4c: test   al, al
0027bd4e: je     0x18027c588
