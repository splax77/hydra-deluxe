00395850: push   rsi
00395852: push   rdi
00395853: push   r14
00395855: sub    rsp, 0x20
00395859: cmp    byte ptr [rip + 0x3b78b06], 0            ; [0x3f0e366] (bss)
00395860: mov    rdi, r8
00395863: mov    r14, rdx
00395866: mov    rsi, rcx
00395869: jne    0x1803958ba
0039586b: lea    rcx, [rip + 0x39218de]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00395872: call   0x182f609b0
00395877: lea    rcx, [rip + 0x393c77a]                   ; [0x3cd1ff8] meta:SongEntry_TypeInfo
0039587e: call   0x182f609b0
00395883: lea    rcx, [rip + 0x3902fbe]                   ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
0039588a: call   0x182f609b0
0039588f: lea    rcx, [rip + 0x395e132]                   ; [0x3cf39c8] str:'notes.chart'
00395896: call   0x182f609b0
0039589b: lea    rcx, [rip + 0x395aa16]                   ; [0x3cf02b8] str:'.wav|.mp3|.ogg|.opus'
003958a2: call   0x182f609b0
003958a7: lea    rcx, [rip + 0x395e1da]                   ; [0x3cf3a88] str:'notes.mid'
003958ae: call   0x182f609b0
003958b3: mov    byte ptr [rip + 0x3b78aac], 1            ; [0x3f0e366] (bss)
003958ba: xor    edx, edx
003958bc: mov    rcx, r14
003958bf: call   0x181b12270                              ; System.IO.Directory$$Exists
003958c4: test   al, al
003958c6: jne    0x1803958ee
003958c8: mov    dword ptr [rsi + 0xa0], 1
003958d2: xor    edx, edx
003958d4: mov    rcx, rdi
003958d7: mov    qword ptr [rdi], 0
003958de: call   0x182f5fc00
003958e3: xor    al, al
003958e5: add    rsp, 0x20
003958e9: pop    r14
003958eb: pop    rdi
003958ec: pop    rsi
003958ed: ret    
003958ee: mov    rcx, qword ptr [rip + 0x392185b]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
003958f5: mov    qword ptr [rsp + 0x40], rbx
003958fa: mov    qword ptr [rsp + 0x48], rbp
003958ff: mov    qword ptr [rsp + 0x50], r12
00395904: cmp    dword ptr [rcx + 0xe0], 0
0039590b: mov    qword ptr [rsp + 0x58], r15
00395910: jne    0x180395917
00395912: call   0x182f60cf0
00395917: mov    rdx, qword ptr [rip + 0x395e16a]         ; [0x3cf3a88] str:'notes.mid'
0039591e: xor    r8d, r8d
00395921: mov    rcx, r14
00395924: call   0x181b1eee0                              ; System.IO.Path$$Combine
00395929: mov    rdx, qword ptr [rip + 0x395e098]         ; [0x3cf39c8] str:'notes.chart'
00395930: xor    r8d, r8d
00395933: mov    rcx, r14
00395936: mov    r15, rax
00395939: call   0x181b1eee0                              ; System.IO.Path$$Combine
0039593e: mov    rcx, qword ptr [rip + 0x3902f03]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00395945: mov    rbp, rax
00395948: cmp    dword ptr [rcx + 0xe0], 0
0039594f: jne    0x180395956
00395951: call   0x182f60cf0
00395956: mov    rdx, qword ptr [rip + 0x395a95b]         ; [0x3cf02b8] str:'.wav|.mp3|.ogg|.opus'
0039595d: xor    r9d, r9d
00395960: xor    r8d, r8d
00395963: mov    rcx, r14
00395966: call   0x1820fde20                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʻʹʳˀˁʲʹʲʷʸʲ
0039596b: mov    rcx, qword ptr [rip + 0x393c686]         ; [0x3cd1ff8] meta:SongEntry_TypeInfo
00395972: mov    r12, rax
00395975: call   0x182f60c00
0039597a: xor    r9d, r9d
0039597d: mov    r8b, 1
00395980: mov    rdx, r14
00395983: mov    rcx, rax
00395986: mov    rbx, rax
00395989: call   0x18035fc60                              ; SongEntry$$.ctor
0039598e: mov    rdx, rbx
00395991: mov    qword ptr [rdi], rbx
00395994: mov    rcx, rdi
00395997: call   0x182f5fc00
0039599c: xor    edx, edx
0039599e: mov    rcx, r15
003959a1: call   0x181b1ab40                              ; System.IO.File$$Exists
003959a6: mov    rbx, qword ptr [rsp + 0x40]
003959ab: test   al, al
003959ad: jne    0x180395a04
003959af: xor    edx, edx
003959b1: mov    rcx, rbp
003959b4: call   0x181b1ab40                              ; System.IO.File$$Exists
003959b9: test   al, al
003959bb: jne    0x1803959f2
003959bd: mov    dword ptr [rsi + 0xa0], 3
003959c7: xor    edx, edx
003959c9: mov    qword ptr [rdi], 0
003959d0: mov    rcx, rdi
003959d3: call   0x182f5fc00
003959d8: xor    al, al
003959da: mov    r12, qword ptr [rsp + 0x50]
003959df: mov    rbp, qword ptr [rsp + 0x48]
003959e4: mov    r15, qword ptr [rsp + 0x58]
003959e9: add    rsp, 0x20
003959ed: pop    r14
003959ef: pop    rdi
003959f0: pop    rsi
003959f1: ret    
003959f2: mov    rcx, qword ptr [rdi]
003959f5: test   rcx, rcx
003959f8: je     0x180395a93
003959fe: mov    qword ptr [rcx + 0x78], rbp
00395a02: jmp    0x180395a17
00395a04: mov    rcx, qword ptr [rdi]
00395a07: test   rcx, rcx
00395a0a: je     0x180395a93
00395a10: mov    qword ptr [rcx + 0x78], r15
00395a14: mov    rbp, r15
00395a17: add    rcx, 0x78
00395a1b: mov    rdx, rbp
00395a1e: call   0x182f5fc00
00395a23: test   r12, r12
00395a26: je     0x180395a84
00395a28: cmp    qword ptr [r12 + 0x18], 0
00395a2e: je     0x180395a84
00395a30: mov    rcx, qword ptr [rdi]
00395a33: test   rcx, rcx
00395a36: je     0x180395a93
00395a38: xor    edx, edx
00395a3a: call   0x18035b5d0                              ; SongEntry$$ʾʳʺˁʻʾʲʾʻʼʲ
00395a3f: test   al, al
00395a41: jne    0x180395a52
00395a43: mov    dword ptr [rsi + 0xa0], 4
00395a4d: jmp    0x1803959c7
00395a52: mov    rcx, qword ptr [rdi]
00395a55: test   rcx, rcx
00395a58: je     0x180395a93
00395a5a: xor    r8d, r8d
00395a5d: mov    dl, 1
00395a5f: call   0x18035f6e0                              ; SongEntry$$ˀʹʳʸʾʿʺʿʴˀʴ
00395a64: mov    rcx, qword ptr [rdi]
00395a67: test   rcx, rcx
00395a6a: je     0x180395a93
00395a6c: xor    edx, edx
00395a6e: call   0x18035ace0                              ; SongEntry$$ʹʼˁʼʸʵʽʾʵʴʽ
00395a73: mov    dword ptr [rsi + 0xa0], 0
00395a7d: mov    al, 1
00395a7f: jmp    0x1803959da
00395a84: mov    dword ptr [rsi + 0xa0], 2
00395a8e: jmp    0x1803959c7
00395a93: call   0x182f60c50
00395a98: int3   
00395a99: int3   
