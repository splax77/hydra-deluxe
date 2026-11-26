0023ac90: push   rbx
0023ac92: sub    rsp, 0x40
0023ac96: cmp    byte ptr [rip + 0x3cd221c], 0            ; [0x3f0ceb9] (bss)
0023ac9d: mov    rbx, rcx
0023aca0: jne    0x18023ad09
0023aca2: lea    rcx, [rip + 0x3a88b6f]                   ; [0x3cc3818] meta:CHNetManager_TypeInfo
0023aca9: call   0x182f609b0
0023acae: lea    rcx, [rip + 0x3a7fceb]                   ; [0x3cba9a0] metamethod:Method$PauseMenu.ʲʴʳʸʴˀʶʽʼʷʶ()
0023acb5: call   0x182f609b0
0023acba: lea    rcx, [rip + 0x3a7ff07]                   ; [0x3cbabc8] metamethod:Method$PauseMenu.ʷʻʸʿʹˁʴˀʴˀʿ()
0023acc1: call   0x182f609b0
0023acc6: lea    rcx, [rip + 0x3a6ed53]                   ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
0023accd: call   0x182f609b0
0023acd2: lea    rcx, [rip + 0x3abf0ff]                   ; [0x3cf9dd8] str:'You must restart, settings were changed'
0023acd9: call   0x182f609b0
0023acde: lea    rcx, [rip + 0x3a73af3]                   ; [0x3cae7d8] str:'Quit'
0023ace5: call   0x182f609b0
0023acea: lea    rcx, [rip + 0x3a82297]                   ; [0x3cbcf88] str:'Restart'
0023acf1: call   0x182f609b0
0023acf6: lea    rcx, [rip + 0x3a82903]                   ; [0x3cbd600] str:'Resume'
0023acfd: call   0x182f609b0
0023ad02: mov    byte ptr [rip + 0x3cd21b0], 1            ; [0x3f0ceb9] (bss)
0023ad09: cmp    byte ptr [rbx + 0x1c8], 0
0023ad10: mov    qword ptr [rsp + 0x50], rbp
0023ad15: mov    qword ptr [rsp + 0x58], rsi
0023ad1a: mov    qword ptr [rsp + 0x60], rdi
0023ad1f: je     0x18023adfc
0023ad25: mov    rax, qword ptr [rip + 0x3a88aec]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
0023ad2c: mov    rcx, qword ptr [rax + 0xb8]
0023ad33: mov    rcx, qword ptr [rcx]
0023ad36: test   rcx, rcx
0023ad39: je     0x18023aec9
0023ad3f: xor    edx, edx
0023ad41: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
0023ad46: test   al, al
0023ad48: jne    0x18023adfc
0023ad4e: mov    rcx, qword ptr [rip + 0x3a6eccb]         ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
0023ad55: mov    rdi, qword ptr [rbx + 0x138]
0023ad5c: call   0x182f60c00
0023ad61: mov    r8, qword ptr [rip + 0x3a7fe60]          ; [0x3cbabc8] metamethod:Method$PauseMenu.ʷʻʸʿʹˁʴˀʴˀʿ()
0023ad68: xor    r9d, r9d
0023ad6b: mov    rdx, rbx
0023ad6e: mov    rcx, rax
0023ad71: mov    rsi, rax
0023ad74: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
0023ad79: mov    rcx, qword ptr [rip + 0x3a6eca0]         ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
0023ad80: call   0x182f60c00
0023ad85: mov    r8, qword ptr [rip + 0x3a7fc14]          ; [0x3cba9a0] metamethod:Method$PauseMenu.ʲʴʳʸʴˀʶʽʼʷʶ()
0023ad8c: xor    r9d, r9d
0023ad8f: mov    rdx, rbx
0023ad92: mov    rcx, rax
0023ad95: mov    rbp, rax
0023ad98: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
0023ad9d: test   rdi, rdi
0023ada0: je     0x18023aec9
0023ada6: mov    r10, qword ptr [rdi]
0023ada9: mov    rcx, rdi
0023adac: mov    r9, qword ptr [rip + 0x3a73a25]          ; [0x3cae7d8] str:'Quit'
0023adb3: mov    r8, qword ptr [rip + 0x3a821ce]          ; [0x3cbcf88] str:'Restart'
0023adba: mov    rdx, qword ptr [r10 + 0x5b0]
0023adc1: mov    qword ptr [rsp + 0x38], rdx
0023adc6: mov    rdx, qword ptr [rip + 0x3abf00b]         ; [0x3cf9dd8] str:'You must restart, settings were changed'
0023adcd: mov    qword ptr [rsp + 0x30], 0
0023add6: mov    qword ptr [rsp + 0x28], rbp
0023addb: mov    qword ptr [rsp + 0x20], rsi
0023ade0: call   qword ptr [r10 + 0x5a8]
0023ade7: mov    rdi, qword ptr [rsp + 0x60]
0023adec: mov    rsi, qword ptr [rsp + 0x58]
0023adf1: mov    rbp, qword ptr [rsp + 0x50]
0023adf6: add    rsp, 0x40
0023adfa: pop    rbx
0023adfb: ret    
0023adfc: movss  xmm0, dword ptr [rip + 0x2e28fb8]        ; [0x3063dbc] flt=1.0 i=1065353216
0023ae04: xor    edx, edx
0023ae06: mov    word ptr [rbx + 0x1d6], 0
0023ae0f: call   0x182887ce0                              ; UnityEngine.Time$$set_timeScale
0023ae14: mov    rcx, qword ptr [rbx + 0x1b8]
0023ae1b: test   rcx, rcx
0023ae1e: je     0x18023aec9
0023ae24: xor    r8d, r8d
0023ae27: mov    dl, 1
0023ae29: call   0x1802fc050                              ; CanvasFader$$ʼʷʳʷʲʻʲʹˀʾʷ
0023ae2e: xor    edx, edx
0023ae30: mov    rcx, rbx
0023ae33: call   0x1801d57d0                              ; BaseMenu$$ʷʹʾʲʳˀʿʻʽʿʼ
0023ae38: mov    rdx, qword ptr [rip + 0x3a827c1]         ; [0x3cbd600] str:'Resume'
0023ae3f: xor    r8d, r8d
0023ae42: mov    rcx, rbx
0023ae45: call   0x1801d55b0                              ; BaseMenu$$ʵʶʸʼʿʿʼʵˀʻˀ
0023ae4a: mov    rax, qword ptr [rbx + 0x120]
0023ae51: test   rax, rax
0023ae54: je     0x18023aec9
0023ae56: cmp    byte ptr [rax + 0xe8], 0
0023ae5d: jne    0x18023aeba
0023ae5f: cmp    byte ptr [rbx + 0x1d5], 0
0023ae66: jne    0x18023aeba
0023ae68: mov    rcx, qword ptr [rbx + 0x140]
0023ae6f: test   rcx, rcx
0023ae72: je     0x18023aec9
0023ae74: xor    edx, edx
0023ae76: call   0x180301990                              ; SongDetails$$ʶʸʻˀʹʳʹʾˀʽʾ
0023ae7b: mov    rcx, qword ptr [rbx + 0x1b0]
0023ae82: test   rcx, rcx
0023ae85: je     0x18023aec9
0023ae87: xor    r8d, r8d
0023ae8a: xorps  xmm1, xmm1
0023ae8d: call   0x1802fbb70                              ; CanvasFader$$ʸʾʸʻˁʿʿʴʼʺʼ
0023ae92: xor    r8d, r8d
0023ae95: mov    dl, 1
0023ae97: mov    rcx, rbx
0023ae9a: call   0x1801d53f0                              ; BaseMenu$$ʴʹʾʷʾʻʿʼʳʵʸ
0023ae9f: mov    rcx, qword ptr [rbx + 0x120]
0023aea6: test   rcx, rcx
0023aea9: je     0x18023aec9
0023aeab: xor    r8d, r8d
0023aeae: xor    edx, edx
0023aeb0: call   0x1800b9680                              ; GameManager$$ʷʻʶˀʾʵʸˀʳˀʽ
0023aeb5: jmp    0x18023ade7
0023aeba: xor    edx, edx
0023aebc: mov    rcx, rbx
0023aebf: call   0x18023d960                              ; PauseMenu$$ʻˀʾʻʽʾʳʷʸʷʲ
0023aec4: jmp    0x18023ade7
0023aec9: call   0x182f60c50
0023aece: int3   
0023aecf: int3   
