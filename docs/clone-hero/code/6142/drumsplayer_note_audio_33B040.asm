0033b040: push   rbx
0033b042: push   rdi
0033b043: sub    rsp, 0x38
0033b047: cmp    byte ptr [rip + 0x3bd2f7b], 0            ; [0x3f0dfc9] (bss)
0033b04e: mov    rbx, rdx
0033b051: mov    rdi, rcx
0033b054: jne    0x18033b069
0033b056: lea    rcx, [rip + 0x3980dfb]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033b05d: call   0x182f609b0
0033b062: mov    byte ptr [rip + 0x3bd2f60], 1            ; [0x3f0dfc9] (bss)
0033b069: xor    r8d, r8d
0033b06c: mov    qword ptr [rsp + 0x30], r15
0033b071: mov    rdx, rbx
0033b074: mov    rcx, rdi
0033b077: call   0x180208da0                              ; BasePlayer$$ʷʲʽʳʸʷʳʸʸʴʹ
0033b07c: test   rbx, rbx
0033b07f: je     0x18033b1ad
0033b085: mov    qword ptr [rsp + 0x50], rbp
0033b08a: xor    edx, edx
0033b08c: mov    qword ptr [rsp + 0x58], rsi
0033b091: mov    rcx, rbx
0033b094: mov    esi, dword ptr [rdi + 0x10c]
0033b09a: mov    qword ptr [rsp + 0x60], r14
0033b09f: call   0x18214b7c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʸʶʲˁʳʿʺʲʼˁʾ
0033b0a4: xor    edx, edx
0033b0a6: mov    rcx, rbx
0033b0a9: movzx  ebp, al
0033b0ac: call   0x18214b6b0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʲʾʶʷˀʻʽʼʻʾ
0033b0b1: movzx  r15d, word ptr [rbx + 0x80]
0033b0b9: xor    edx, edx
0033b0bb: mov    rcx, rbx
0033b0be: movzx  r14d, al
0033b0c2: call   0x18214b7e0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʸʽʴʼʷʲʽʸʶʲʸ
0033b0c7: mov    rcx, qword ptr [rip + 0x3980d8a]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033b0ce: movzx  ebx, al
0033b0d1: cmp    dword ptr [rcx + 0xe0], 0
0033b0d8: jne    0x18033b0df
0033b0da: call   0x182f60cf0
0033b0df: cmp    r15w, 1
0033b0e4: movzx  r8d, r14b
0033b0e8: movzx  edx, bpl
0033b0ec: mov    ecx, esi
0033b0ee: sete   r9b
0033b0f2: xor    r15d, r15d
0033b0f5: mov    qword ptr [rsp + 0x28], r15
0033b0fa: mov    byte ptr [rsp + 0x20], bl
0033b0fe: call   0x180364b10                              ; BassAudioManager$$ʲʳˀʼˀʲʵʸʳʴʹ
0033b103: cmp    byte ptr [rip + 0x3bd2eb9], r15b         ; [0x3f0dfc3] (bss)
0033b10a: mov    ebx, eax
0033b10c: mov    r14, qword ptr [rsp + 0x60]
0033b111: mov    rsi, qword ptr [rsp + 0x58]
0033b116: mov    rbp, qword ptr [rsp + 0x50]
0033b11b: jne    0x18033b130
0033b11d: lea    rcx, [rip + 0x395df34]                   ; [0x3c99058] meta:ʺʺʸʶʿʵˀʸʲˀʲ_TypeInfo
0033b124: call   0x182f609b0
0033b129: mov    byte ptr [rip + 0x3bd2e93], 1            ; [0x3f0dfc3] (bss)
0033b130: mov    rdx, qword ptr [rdi + 0x120]
0033b137: test   rdx, rdx
0033b13a: je     0x18033b1ad
0033b13c: mov    rax, qword ptr [rip + 0x395df15]         ; [0x3c99058] meta:ʺʺʸʶʿʵˀʸʲˀʲ_TypeInfo
0033b143: mov    rcx, r15
0033b146: cmp    qword ptr [rdx], rax
0033b149: cmove  rcx, rdx
0033b14d: test   rcx, rcx
0033b150: je     0x18033b1ad
0033b152: cmp    byte ptr [rcx + 0xf0], r15b
0033b159: jne    0x18033b1a1
0033b15b: mov    rax, qword ptr [rip + 0x3980cf6]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033b162: cmp    dword ptr [rax + 0xe0], r15d
0033b169: jne    0x18033b17a
0033b16b: mov    rcx, rax
0033b16e: call   0x182f60cf0
0033b173: mov    rax, qword ptr [rip + 0x3980cde]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033b17a: mov    rax, qword ptr [rax + 0xb8]
0033b181: mov    rcx, qword ptr [rax + 8]
0033b185: test   rcx, rcx
0033b188: je     0x18033b1ad
0033b18a: movss  xmm3, dword ptr [rip + 0x2d28c3e]        ; [0x3063dd0] flt=-1.0 i=3212836864
0033b192: xor    r8d, r8d
0033b195: mov    edx, ebx
0033b197: mov    qword ptr [rsp + 0x20], r15
0033b19c: call   0x180367f60                              ; BassAudioManager$$ʷʵʸʳʿˀˀʵʷʹˁ
0033b1a1: mov    r15, qword ptr [rsp + 0x30]
0033b1a6: add    rsp, 0x38
0033b1aa: pop    rdi
0033b1ab: pop    rbx
0033b1ac: ret    
0033b1ad: call   0x182f60c50
0033b1b2: int3   
0033b1b3: int3   
