0033a160: push   rbx
0033a162: push   rdi
0033a163: sub    rsp, 0x48
0033a167: cmp    byte ptr [rip + 0x3bd3e57], 0            ; [0x3f0dfc5] (bss)
0033a16e: mov    rdi, rdx
0033a171: mov    rbx, rcx
0033a174: jne    0x18033a189
0033a176: lea    rcx, [rip + 0x3981cdb]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033a17d: call   0x182f609b0
0033a182: mov    byte ptr [rip + 0x3bd3e3c], 1            ; [0x3f0dfc5] (bss)
0033a189: mov    qword ptr [rsp + 0x68], rsi
0033a18e: xor    r8d, r8d
0033a191: mov    rdx, rdi
0033a194: mov    qword ptr [rsp + 0x40], r15
0033a199: mov    rcx, rbx
0033a19c: call   0x180208780                              ; BasePlayer$$ʵˀʼʼʴʻˀʻʹˀʳ
0033a1a1: mov    rax, qword ptr [rbx + 0x120]
0033a1a8: test   rax, rax
0033a1ab: je     0x18033a386
0033a1b1: mov    rsi, qword ptr [rbx + 0x28]
0033a1b5: xor    edx, edx
0033a1b7: mov    rcx, rbx
0033a1ba: cmp    byte ptr [rax + 0x45], dl
0033a1bd: jne    0x18033a1e1
0033a1bf: call   0x180208dd0                              ; BasePlayer$$ʷʴʵʼˁʲʶʾʺʹʻ
0033a1c4: test   rsi, rsi
0033a1c7: je     0x18033a386
0033a1cd: mov    r10, qword ptr [rsi]
0033a1d0: xor    r8d, r8d
0033a1d3: mov    rdx, qword ptr [r10 + 0x1d0]
0033a1da: mov    qword ptr [rsp + 0x20], rdx
0033a1df: jmp    0x18033a201
0033a1e1: call   0x180208dd0                              ; BasePlayer$$ʷʴʵʼˁʲʶʾʺʹʻ
0033a1e6: test   rsi, rsi
0033a1e9: je     0x18033a386
0033a1ef: mov    r10, qword ptr [rsi]
0033a1f2: mov    r8b, 1
0033a1f5: mov    rcx, qword ptr [r10 + 0x1d0]
0033a1fc: mov    qword ptr [rsp + 0x20], rcx
0033a201: movzx  r9d, al
0033a205: mov    rdx, rdi
0033a208: mov    rcx, rsi
0033a20b: call   qword ptr [r10 + 0x1c8]
0033a212: test   rdi, rdi
0033a215: je     0x18033a386
0033a21b: cmp    word ptr [rdi + 0x80], 1
0033a223: jne    0x18033a25b
0033a225: mov    rcx, qword ptr [rbx + 0xb8]
0033a22c: test   rcx, rcx
0033a22f: je     0x18033a386
0033a235: movss  xmm2, dword ptr [rip + 0x2d2a173]        ; [0x30643b0] flt=0.25 i=1048576000
0033a23d: lea    rdx, [rsp + 0x30]
0033a242: xor    r9d, r9d
0033a245: mov    dword ptr [rsp + 0x30], 0
0033a24d: mov    qword ptr [rsp + 0x34], 0x3c8f5c29
0033a256: call   0x1800e49f0                              ; CameraShake$$ˁʾʵˀʲˁʻʼʿʽʼ
0033a25b: mov    esi, dword ptr [rbx + 0x10c]
0033a261: xor    edx, edx
0033a263: mov    qword ptr [rsp + 0x60], rbp
0033a268: mov    rcx, rdi
0033a26b: mov    qword ptr [rsp + 0x70], r14
0033a270: mov    byte ptr [rbx + 0xd0], 0
0033a277: call   0x18214b7c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʸʶʲˁʳʿʺʲʼˁʾ
0033a27c: xor    edx, edx
0033a27e: mov    rcx, rdi
0033a281: movzx  ebp, al
0033a284: call   0x18214b6b0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʲʾʶʷˀʻʽʼʻʾ
0033a289: movzx  r15d, word ptr [rdi + 0x80]
0033a291: xor    edx, edx
0033a293: mov    rcx, rdi
0033a296: movzx  r14d, al
0033a29a: call   0x18214b7e0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʸʽʴʼʷʲʽʸʶʲʸ
0033a29f: mov    rcx, qword ptr [rip + 0x3981bb2]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033a2a6: movzx  edi, al
0033a2a9: cmp    dword ptr [rcx + 0xe0], 0
0033a2b0: jne    0x18033a2b7
0033a2b2: call   0x182f60cf0
0033a2b7: cmp    r15w, 1
0033a2bc: movzx  r8d, r14b
0033a2c0: movzx  edx, bpl
0033a2c4: mov    ecx, esi
0033a2c6: sete   r9b
0033a2ca: xor    r15d, r15d
0033a2cd: mov    qword ptr [rsp + 0x28], r15
0033a2d2: mov    byte ptr [rsp + 0x20], dil
0033a2d7: call   0x180364b10                              ; BassAudioManager$$ʲʳˀʼˀʲʵʸʳʴʹ
0033a2dc: cmp    byte ptr [rip + 0x3bd3ce0], r15b         ; [0x3f0dfc3] (bss)
0033a2e3: mov    edi, eax
0033a2e5: mov    r14, qword ptr [rsp + 0x70]
0033a2ea: mov    rbp, qword ptr [rsp + 0x60]
0033a2ef: jne    0x18033a304
0033a2f1: lea    rcx, [rip + 0x395ed60]                   ; [0x3c99058] meta:ʺʺʸʶʿʵˀʸʲˀʲ_TypeInfo
0033a2f8: call   0x182f609b0
0033a2fd: mov    byte ptr [rip + 0x3bd3cbf], 1            ; [0x3f0dfc3] (bss)
0033a304: mov    rdx, qword ptr [rbx + 0x120]
0033a30b: test   rdx, rdx
0033a30e: je     0x18033a386
0033a310: mov    rax, qword ptr [rip + 0x395ed41]         ; [0x3c99058] meta:ʺʺʸʶʿʵˀʸʲˀʲ_TypeInfo
0033a317: mov    rcx, r15
0033a31a: cmp    qword ptr [rdx], rax
0033a31d: cmove  rcx, rdx
0033a321: test   rcx, rcx
0033a324: je     0x18033a386
0033a326: cmp    byte ptr [rcx + 0xf0], r15b
0033a32d: jne    0x18033a375
0033a32f: mov    rax, qword ptr [rip + 0x3981b22]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033a336: cmp    dword ptr [rax + 0xe0], r15d
0033a33d: jne    0x18033a34e
0033a33f: mov    rcx, rax
0033a342: call   0x182f60cf0
0033a347: mov    rax, qword ptr [rip + 0x3981b0a]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033a34e: mov    rax, qword ptr [rax + 0xb8]
0033a355: mov    rcx, qword ptr [rax + 8]
0033a359: test   rcx, rcx
0033a35c: je     0x18033a386
0033a35e: movss  xmm3, dword ptr [rip + 0x2d29a6a]        ; [0x3063dd0] flt=-1.0 i=3212836864
0033a366: mov    r8b, 1
0033a369: mov    edx, edi
0033a36b: mov    qword ptr [rsp + 0x20], r15
0033a370: call   0x180367f60                              ; BassAudioManager$$ʷʵʸʳʿˀˀʵʷʹˁ
0033a375: mov    r15, qword ptr [rsp + 0x40]
0033a37a: mov    rsi, qword ptr [rsp + 0x68]
0033a37f: add    rsp, 0x48
0033a383: pop    rdi
0033a384: pop    rbx
0033a385: ret    
0033a386: call   0x182f60c50
0033a38b: int3   
0033a38c: int3   
