00163bb0: push   rdi
00163bb2: sub    rsp, 0x50
00163bb6: cmp    byte ptr [rip + 0x3da8bb9], 0            ; [0x3f0c776] (bss)
00163bbd: mov    rdi, rcx
00163bc0: jne    0x180163c51
00163bc6: lea    rcx, [rip + 0x3b5fc4b]                   ; [0x3cc3818] meta:CHNetManager_TypeInfo
00163bcd: call   0x182f609b0
00163bd2: lea    rcx, [rip + 0x3b32ce7]                   ; [0x3c968c0] metamethod:Method$EndOfSong.ʺʽʴʲʼʳʹʲˀʲʲ()
00163bd9: call   0x182f609b0
00163bde: lea    rcx, [rip + 0x3b844c3]                   ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
00163be5: call   0x182f609b0
00163bea: lea    rcx, [rip + 0x3b8bc9f]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00163bf1: call   0x182f609b0
00163bf6: lea    rcx, [rip + 0x3bab44b]                   ; [0x3d0f048] meta:ʳʷʴʾʾˁʾʻʲʹʺ_TypeInfo
00163bfd: call   0x182f609b0
00163c02: lea    rcx, [rip + 0x3b313af]                   ; [0x3c94fb8] meta:ʶʿʷʳʾʳʶʸʻʵʽ_TypeInfo
00163c09: call   0x182f609b0
00163c0e: lea    rcx, [rip + 0x3b3470b]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00163c15: call   0x182f609b0
00163c1a: lea    rcx, [rip + 0x3b45dff]                   ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
00163c21: call   0x182f609b0
00163c26: lea    rcx, [rip + 0x3b45b33]                   ; [0x3ca9760] str:'Are you sure you want to quit?'
00163c2d: call   0x182f609b0
00163c32: lea    rcx, [rip + 0x3b950bf]                   ; [0x3cf8cf8] str:'Yes'
00163c39: call   0x182f609b0
00163c3e: lea    rcx, [rip + 0x3b84ffb]                   ; [0x3ce8c40] str:'No'
00163c45: call   0x182f609b0
00163c4a: mov    byte ptr [rip + 0x3da8b25], 1            ; [0x3f0c776] (bss)
00163c51: mov    rax, qword ptr [rip + 0x3b84450]         ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
00163c58: mov    qword ptr [rsp + 0x60], rbx
00163c5d: mov    qword ptr [rsp + 0x68], rbp
00163c62: mov    qword ptr [rsp + 0x70], rsi
00163c67: mov    rcx, qword ptr [rax + 0xb8]
00163c6e: mov    qword ptr [rsp + 0x78], r12
00163c73: mov    qword ptr [rsp + 0x48], r14
00163c78: mov    qword ptr [rsp + 0x40], r15
00163c7d: mov    rcx, qword ptr [rcx]
00163c80: test   rcx, rcx
00163c83: je     0x1801641b5
00163c89: xor    edx, edx
00163c8b: call   0x180258820                              ; FadeBehaviour$$ʾʽʻʷʺʺʺʳʴʵʸ
00163c90: test   al, al
00163c92: jne    0x180163f29
00163c98: mov    rax, qword ptr [rdi + 0xa8]
00163c9f: test   rax, rax
00163ca2: je     0x1801641b5
00163ca8: cmp    byte ptr [rax + 0x38], 0
00163cac: jne    0x180163f29
00163cb2: mov    rcx, qword ptr [rdi + 0xf0]
00163cb9: test   rcx, rcx
00163cbc: je     0x1801641b5
00163cc2: xor    edx, edx
00163cc4: call   0x182877cc0                              ; UnityEngine.Behaviour$$get_isActiveAndEnabled
00163cc9: test   al, al
00163ccb: jne    0x180163f29
00163cd1: mov    rax, qword ptr [rip + 0x3b8bbb8]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00163cd8: movzx  r15d, byte ptr [rdi + 0xf8]
00163ce0: movzx  r14d, byte ptr [rdi + 0xf9]
00163ce8: cmp    dword ptr [rax + 0xe0], 0
00163cef: jne    0x180163d00
00163cf1: mov    rcx, rax
00163cf4: call   0x182f60cf0
00163cf9: mov    rax, qword ptr [rip + 0x3b8bb90]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00163d00: mov    rax, qword ptr [rax + 0xb8]
00163d07: mov    rcx, qword ptr [rax + 8]
00163d0b: test   rcx, rcx
00163d0e: je     0x1801641b5
00163d14: mov    rbp, qword ptr [rcx + 0x38]
00163d18: test   rbp, rbp
00163d1b: je     0x1801641b5
00163d21: xor    r12d, r12d
00163d24: mov    esi, r12d
00163d27: mov    eax, r12d
00163d2a: nop    word ptr [rax + rax]
00163d30: cmp    eax, dword ptr [rbp + 0x18]
00163d33: jge    0x180163f4d
00163d39: cmp    esi, dword ptr [rbp + 0x18]
00163d3c: jae    0x1801641bb
00163d42: movsxd rax, esi
00163d45: mov    rbx, qword ptr [rbp + rax*8 + 0x20]
00163d4a: test   rbx, rbx
00163d4d: je     0x1801641b5
00163d53: xor    edx, edx
00163d55: mov    rcx, rbx
00163d58: call   0x180337540                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʳʷʻʿʻʲʿʾʵʷʶ
00163d5d: test   al, al
00163d5f: je     0x180163ef3
00163d65: xor    edx, edx
00163d67: mov    rcx, rbx
00163d6a: call   0x180337720                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʿʹʲʸʻʻʼʵʸʵˀ
00163d6f: test   al, al
00163d71: jne    0x180163ef3
00163d77: lea    rcx, [rdi + 0x100]
00163d7e: mov    qword ptr [rdi + 0x100], rbx
00163d85: mov    rdx, rbx
00163d88: call   0x182f5fc00
00163d8d: cmp    qword ptr [rbx + 0x10], r12
00163d91: je     0x180163dd1
00163d93: mov    rcx, qword ptr [rbx + 0x18]
00163d97: test   rcx, rcx
00163d9a: je     0x1801641b5
00163da0: xor    edx, edx
00163da2: call   0x181f364a0                              ; Rewired.Player$$GetAnyButton
00163da7: test   al, al
00163da9: je     0x180163dd1
00163dab: xor    edx, edx
00163dad: mov    rcx, rbx
00163db0: call   0x180337ce0                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʾˀʴˁʿˁˀʹˀʴʷ
00163db5: mov    rcx, qword ptr [rbx + 0x10]
00163db9: movzx  r15d, al
00163dbd: test   rcx, rcx
00163dc0: je     0x1801641b5
00163dc6: xor    edx, edx
00163dc8: call   0x1800d7f20                              ; ʹʺʿʻʲʹʻʹʹʵʸ$$ʸʴʳʺʿʶʷʾʷʿʿ
00163dcd: movzx  r14d, al
00163dd1: mov    rcx, qword ptr [rbx + 0x18]
00163dd5: test   rcx, rcx
00163dd8: je     0x1801641b5
00163dde: xor    r8d, r8d
00163de1: xor    edx, edx
00163de3: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163de8: test   al, al
00163dea: jne    0x180163e94
00163df0: mov    rcx, qword ptr [rbx + 0x10]
00163df4: test   rcx, rcx
00163df7: je     0x1801641b5
00163dfd: xor    edx, edx
00163dff: call   0x1800d7f20                              ; ʹʺʿʻʲʹʻʹʹʵʸ$$ʸʴʳʺʿʶʷʾʷʿʿ
00163e04: mov    rcx, qword ptr [rbx + 0x18]
00163e08: test   rcx, rcx
00163e0b: je     0x1801641b5
00163e11: xor    r8d, r8d
00163e14: test   al, al
00163e16: jne    0x180163e86
00163e18: mov    edx, 2
00163e1d: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163e22: test   al, al
00163e24: jne    0x180163e7a
00163e26: mov    rcx, qword ptr [rbx + 0x18]
00163e2a: test   rcx, rcx
00163e2d: je     0x1801641b5
00163e33: xor    r8d, r8d
00163e36: mov    edx, 3
00163e3b: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163e40: test   al, al
00163e42: jne    0x180163e6e
00163e44: mov    rcx, qword ptr [rbx + 0x18]
00163e48: test   rcx, rcx
00163e4b: je     0x1801641b5
00163e51: xor    r8d, r8d
00163e54: mov    edx, 4
00163e59: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163e5e: test   al, al
00163e60: je     0x180163e94
00163e62: xor    edx, edx
00163e64: mov    rcx, rdi
00163e67: call   0x18015fda0                              ; EndOfSong$$ʶʹʴʲʴʻʿʷʼʽˁ
00163e6c: jmp    0x180163e94
00163e6e: xor    edx, edx
00163e70: mov    rcx, rdi
00163e73: call   0x18015ffb0                              ; EndOfSong$$ʷʲʺʸʹʿʲˀʾʳʳ
00163e78: jmp    0x180163e94
00163e7a: xor    edx, edx
00163e7c: mov    rcx, rdi
00163e7f: call   0x1801613d0                              ; EndOfSong$$ˀʲˀʽʿʽʲʽʾˁʶ
00163e84: jmp    0x180163e94
00163e86: mov    edx, 4
00163e8b: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163e90: test   al, al
00163e92: jne    0x180163efc
00163e94: mov    rcx, qword ptr [rbx + 0x18]
00163e98: test   rcx, rcx
00163e9b: je     0x1801641b5
00163ea1: xor    r8d, r8d
00163ea4: mov    edx, 6
00163ea9: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163eae: test   al, al
00163eb0: jne    0x180163edb
00163eb2: mov    rax, qword ptr [rip + 0x3b34467]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00163eb9: xor    edx, edx
00163ebb: mov    rcx, qword ptr [rax + 0xb8]
00163ec2: mov    rcx, qword ptr [rcx + 0x130]
00163ec9: call   0x18210bf30                              ; ʽʾʺʼʶʺʻʹʹʵʵ$$ʴˁʺʸʲʶʸʵʹʹʿ
00163ece: test   al, al
00163ed0: je     0x180163ee5
00163ed2: cmp    dword ptr [rdi + 0xa4], r12d
00163ed9: jne    0x180163ee5
00163edb: xor    edx, edx
00163edd: mov    rcx, rdi
00163ee0: call   0x180161a90                              ; EndOfSong$$ˀʻʹʳʵʳʽʷʵˁˁ
00163ee5: mov    byte ptr [rdi + 0xf8], r15b
00163eec: mov    byte ptr [rdi + 0xf9], r14b
00163ef3: inc    esi
00163ef5: mov    eax, esi
00163ef7: jmp    0x180163d30
00163efc: mov    rcx, qword ptr [rdi + 0xf0]
00163f03: test   rcx, rcx
00163f06: je     0x1801641b5
00163f0c: xor    edx, edx
00163f0e: call   0x1828783d0                              ; UnityEngine.Component$$get_gameObject
00163f13: test   rax, rax
00163f16: je     0x1801641b5
00163f1c: xor    r8d, r8d
00163f1f: mov    dl, 1
00163f21: mov    rcx, rax
00163f24: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
00163f29: mov    r15, qword ptr [rsp + 0x40]
00163f2e: mov    r14, qword ptr [rsp + 0x48]
00163f33: mov    r12, qword ptr [rsp + 0x78]
00163f38: mov    rsi, qword ptr [rsp + 0x70]
00163f3d: mov    rbp, qword ptr [rsp + 0x68]
00163f42: mov    rbx, qword ptr [rsp + 0x60]
00163f47: add    rsp, 0x50
00163f4b: pop    rdi
00163f4c: ret    
00163f4d: mov    rax, qword ptr [rip + 0x3b5f8c4]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
00163f54: mov    rcx, qword ptr [rax + 0xb8]
00163f5b: mov    rcx, qword ptr [rcx]
00163f5e: test   rcx, rcx
00163f61: je     0x1801641b5
00163f67: xor    edx, edx
00163f69: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
00163f6e: test   al, al
00163f70: je     0x180164146
00163f76: mov    rax, qword ptr [rip + 0x3bab0cb]         ; [0x3d0f048] meta:ʳʷʴʾʾˁʾʻʲʹʺ_TypeInfo
00163f7d: mov    rcx, qword ptr [rax + 0xb8]
00163f84: mov    rcx, qword ptr [rcx]
00163f87: test   rcx, rcx
00163f8a: je     0x1801641b5
00163f90: xor    edx, edx
00163f92: call   0x18008f9e0                              ; ʳʷʴʾʾˁʾʻʲʹʺ$$ʴˀʺʷʲʹʼʽʽʴʶ
00163f97: test   al, al
00163f99: je     0x18016419b
00163f9f: mov    rax, qword ptr [rip + 0x3b8b8ea]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00163fa6: cmp    dword ptr [rax + 0xe0], r12d
00163fad: jne    0x180163fbe
00163faf: mov    rcx, rax
00163fb2: call   0x182f60cf0
00163fb7: mov    rax, qword ptr [rip + 0x3b8b8d2]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00163fbe: mov    rax, qword ptr [rax + 0xb8]
00163fc5: mov    rax, qword ptr [rax + 8]
00163fc9: test   rax, rax
00163fcc: je     0x1801641b5
00163fd2: mov    rax, qword ptr [rax + 0x40]
00163fd6: test   rax, rax
00163fd9: je     0x1801641b5
00163fdf: mov    rcx, qword ptr [rax + 0x18]
00163fe3: test   rcx, rcx
00163fe6: je     0x1801641b5
00163fec: xor    r8d, r8d
00163fef: mov    edx, 1
00163ff4: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00163ff9: test   al, al
00163ffb: jne    0x1801640d7
00164001: mov    rax, qword ptr [rip + 0x3b5f810]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
00164008: mov    rcx, qword ptr [rax + 0xb8]
0016400f: mov    rcx, qword ptr [rcx]
00164012: test   rcx, rcx
00164015: je     0x1801641b5
0016401b: xor    edx, edx
0016401d: call   0x180146a90                              ; CHNetManager$$ʺˁʸʿʺʸʳʹʼʵʸ
00164022: test   al, al
00164024: je     0x18016419b
0016402a: mov    rax, qword ptr [rip + 0x3b8b85f]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00164031: cmp    dword ptr [rax + 0xe0], r12d
00164038: jne    0x180164049
0016403a: mov    rcx, rax
0016403d: call   0x182f60cf0
00164042: mov    rax, qword ptr [rip + 0x3b8b847]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00164049: mov    rax, qword ptr [rax + 0xb8]
00164050: mov    rax, qword ptr [rax + 8]
00164054: test   rax, rax
00164057: je     0x1801641b5
0016405d: mov    rax, qword ptr [rax + 0x40]
00164061: test   rax, rax
00164064: je     0x1801641b5
0016406a: mov    rcx, qword ptr [rax + 0x18]
0016406e: test   rcx, rcx
00164071: je     0x1801641b5
00164077: xor    r8d, r8d
0016407a: xor    edx, edx
0016407c: call   0x181f39540                              ; Rewired.Player$$GetButtonDown
00164081: test   al, al
00164083: je     0x18016419b
00164089: mov    rax, qword ptr [rip + 0x3baafb8]         ; [0x3d0f048] meta:ʳʷʴʾʾˁʾʻʲʹʺ_TypeInfo
00164090: mov    rcx, qword ptr [rax + 0xb8]
00164097: mov    rbx, qword ptr [rcx]
0016409a: mov    rcx, qword ptr [rip + 0x3b30f17]         ; [0x3c94fb8] meta:ʶʿʷʳʾʳʶʸʻʵʽ_TypeInfo
001640a1: call   0x182f60c00
001640a6: xor    edx, edx
001640a8: mov    rcx, rax
001640ab: mov    rsi, rax
001640ae: call   0x180005570                              ; UnitySourceGeneratedAssemblyMonoScriptTypes_v1$$.ctor
001640b3: test   rbx, rbx
001640b6: je     0x1801641b5
001640bc: xor    r9d, r9d
001640bf: mov    qword ptr [rsp + 0x20], r12
001640c4: mov    r8b, 2
001640c7: mov    rdx, rsi
001640ca: mov    rcx, rbx
001640cd: call   0x1800322b0                              ; ʺʸˁʼˁʶʲʼʻˀʵ$$ˀˁʲʼʽʽʸʺʾʹʺ
001640d2: jmp    0x18016419b
001640d7: mov    rcx, qword ptr [rip + 0x3b45942]         ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
001640de: mov    rbx, qword ptr [rdi + 0xa8]
001640e5: call   0x182f60c00
001640ea: mov    r8, qword ptr [rip + 0x3b327cf]          ; [0x3c968c0] metamethod:Method$EndOfSong.ʺʽʴʲʼʳʹʲˀʲʲ()
001640f1: xor    r9d, r9d
001640f4: mov    rdx, rdi
001640f7: mov    rcx, rax
001640fa: mov    rsi, rax
001640fd: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
00164102: test   rbx, rbx
00164105: je     0x1801641b5
0016410b: mov    rax, qword ptr [rip + 0x3b84b2e]         ; [0x3ce8c40] str:'No'
00164112: mov    ecx, 0x47
00164117: mov    r9, qword ptr [rip + 0x3b94bda]          ; [0x3cf8cf8] str:'Yes'
0016411e: mov    rdx, rbx
00164121: mov    r8, qword ptr [rip + 0x3b45638]          ; [0x3ca9760] str:'Are you sure you want to quit?'
00164128: mov    qword ptr [rsp + 0x38], r12
0016412d: mov    qword ptr [rsp + 0x30], r12
00164132: mov    qword ptr [rsp + 0x28], rsi
00164137: mov    qword ptr [rsp + 0x20], rax
0016413c: call   0x182c456a0
00164141: jmp    0x180163f29
00164146: mov    rsi, qword ptr [rdi + 0xd8]
0016414d: test   rsi, rsi
00164150: je     0x1801641b5
00164152: mov    ebx, r12d
00164155: mov    eax, r12d
00164158: cmp    eax, dword ptr [rsi + 0x18]
0016415b: jge    0x180164180
0016415d: cmp    ebx, dword ptr [rsi + 0x18]
00164160: jae    0x1801641bb
00164162: movsxd rax, ebx
00164165: mov    rcx, qword ptr [rsi + rax*8 + 0x20]
0016416a: test   rcx, rcx
0016416d: je     0x1801641b5
0016416f: xor    edx, edx
00164171: call   0x1801242a0                              ; PlayerStatsBox$$ʸʳʼʹʸʽʾˀʴʼʷ
00164176: test   al, al
00164178: je     0x180164180
0016417a: inc    ebx
0016417c: mov    eax, ebx
0016417e: jmp    0x180164158
00164180: mov    rax, qword ptr [rdi + 0xd8]
00164187: test   rax, rax
0016418a: je     0x1801641b5
0016418c: cmp    ebx, dword ptr [rax + 0x18]
0016418f: jne    0x18016419b
00164191: xor    edx, edx
00164193: mov    rcx, rdi
00164196: call   0x180160650                              ; EndOfSong$$ʹʵʵʽˀʼʺʽʽʷʹ
0016419b: lea    rcx, [rdi + 0x100]
001641a2: mov    qword ptr [rdi + 0x100], r12
001641a9: xor    edx, edx
001641ab: call   0x182f5fc00
001641b0: jmp    0x180163f29
001641b5: call   0x182f60c50
001641ba: int3   
001641bb: call   0x182f60c40
001641c0: int3   
001641c1: int3   
