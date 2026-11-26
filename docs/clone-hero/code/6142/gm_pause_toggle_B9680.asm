000b9680: push   rdi
000b9682: push   r15
000b9684: sub    rsp, 0x28
000b9688: cmp    byte ptr [rip + 0x3e52b15], 0            ; [0x3f0c1a4] (bss)
000b968f: mov    r15, rdx
000b9692: mov    rdi, rcx
000b9695: jne    0x1800b970a
000b9697: lea    rcx, [rip + 0x3c027ba]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000b969e: call   0x182f609b0
000b96a3: lea    rcx, [rip + 0x3c0a16e]                   ; [0x3cc3818] meta:CHNetManager_TypeInfo
000b96aa: call   0x182f609b0
000b96af: lea    rcx, [rip + 0x3c0b7ba]                   ; [0x3cc4e70] metamethod:Method$UnityEngine.GameObject.GetComponent<PauseMenu>()
000b96b6: call   0x182f609b0
000b96bb: lea    rcx, [rip + 0x3c361ce]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b96c2: call   0x182f609b0
000b96c7: lea    rcx, [rip + 0x3c44f42]                   ; [0x3cfe610] metamethod:Method$System.Nullable<bool>.GetValueOrDefault()
000b96ce: call   0x182f609b0
000b96d3: lea    rcx, [rip + 0x3c44e7e]                   ; [0x3cfe558] metamethod:Method$System.Nullable<bool>..ctor()
000b96da: call   0x182f609b0
000b96df: lea    rcx, [rip + 0x3c44fea]                   ; [0x3cfe6d0] metamethod:Method$System.Nullable<bool>.get_HasValue()
000b96e6: call   0x182f609b0
000b96eb: lea    rcx, [rip + 0x3bf9576]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b96f2: call   0x182f609b0
000b96f7: lea    rcx, [rip + 0x3c54e4a]                   ; [0x3d0e548] meta:ʲʼʸʳʻʵʹˁʷʶˁ_TypeInfo
000b96fe: call   0x182f609b0
000b9703: mov    byte ptr [rip + 0x3e52a9a], 1            ; [0x3f0c1a4] (bss)
000b970a: cmp    byte ptr [rdi + 0x90], 0
000b9711: mov    qword ptr [rsp + 0x48], rbx
000b9716: mov    qword ptr [rsp + 0x50], rbp
000b971b: mov    qword ptr [rsp + 0x58], rsi
000b9720: mov    qword ptr [rsp + 0x20], r14
000b9725: jne    0x1800b9ac0
000b972b: cmp    byte ptr [rdi + 0x91], 0
000b9732: jne    0x1800b99ae
000b9738: xor    edx, edx
000b973a: mov    rcx, rdi
000b973d: call   0x1800bd520                              ; GameManager$$ʼʴʹʼʸʶʵʾˀʺʶ
000b9742: mov    rax, qword ptr [rip + 0x3c36147]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b9749: cmp    dword ptr [rax + 0xe0], 0
000b9750: jne    0x1800b9761
000b9752: mov    rcx, rax
000b9755: call   0x182f60cf0
000b975a: mov    rax, qword ptr [rip + 0x3c3612f]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b9761: mov    rax, qword ptr [rax + 0xb8]
000b9768: mov    rcx, qword ptr [rax + 8]
000b976c: test   rcx, rcx
000b976f: je     0x1800b9bbd
000b9775: xor    r8d, r8d
000b9778: mov    dl, 1
000b977a: call   0x180234790                              ; GlobalVariables$$ʶʼʴʹʷʴʾʿʴʾʴ
000b977f: mov    rax, qword ptr [rip + 0x3c0a092]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
000b9786: mov    rcx, qword ptr [rax + 0xb8]
000b978d: mov    rcx, qword ptr [rcx]
000b9790: test   rcx, rcx
000b9793: je     0x1800b9bbd
000b9799: xor    edx, edx
000b979b: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
000b97a0: test   al, al
000b97a2: jne    0x1800b9946
000b97a8: mov    rbp, qword ptr [rdi + 0x58]
000b97ac: test   rbp, rbp
000b97af: je     0x1800b9bbd
000b97b5: xor    ebx, ebx
000b97b7: mov    esi, ebx
000b97b9: mov    eax, ebx
000b97bb: nop    dword ptr [rax + rax]
000b97c0: cmp    eax, dword ptr [rbp + 0x18]
000b97c3: jge    0x1800b981d
000b97c5: cmp    esi, dword ptr [rbp + 0x18]
000b97c8: jae    0x1800b9bc3
000b97ce: mov    rcx, qword ptr [rip + 0x3bf9493]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b97d5: movsxd rax, esi
000b97d8: mov    r14, qword ptr [rbp + rax*8 + 0x20]
000b97dd: cmp    dword ptr [rcx + 0xe0], ebx
000b97e3: jne    0x1800b97ea
000b97e5: call   0x182f60cf0
000b97ea: xor    r8d, r8d
000b97ed: xor    edx, edx
000b97ef: mov    rcx, r14
000b97f2: call   0x18287fed0                              ; UnityEngine.Object$$op_Inequality
000b97f7: test   al, al
000b97f9: je     0x1800b9817
000b97fb: test   r14, r14
000b97fe: je     0x1800b9bbd
000b9804: mov    rax, qword ptr [r14]
000b9807: mov    rcx, r14
000b980a: mov    rdx, qword ptr [rax + 0x440]
000b9811: call   qword ptr [rax + 0x438]
000b9817: inc    esi
000b9819: mov    eax, esi
000b981b: jmp    0x1800b97c0
000b981d: mov    rcx, qword ptr [rdi + 0xb0]
000b9824: test   rcx, rcx
000b9827: je     0x1800b9bbd
000b982d: xor    edx, edx
000b982f: call   0x18016c910                              ; ʴʶʺˀˀʺʹʴʿʹʷ$$ˀʽˁˁʸʵʲʻʺʷʻ
000b9834: test   al, al
000b9836: je     0x1800b9874
000b9838: mov    rax, qword ptr [rip + 0x3c02619]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000b983f: cmp    dword ptr [rax + 0xe0], ebx
000b9845: jne    0x1800b9856
000b9847: mov    rcx, rax
000b984a: call   0x182f60cf0
000b984f: mov    rax, qword ptr [rip + 0x3c02602]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
000b9856: mov    rax, qword ptr [rax + 0xb8]
000b985d: mov    rcx, qword ptr [rax + 8]
000b9861: test   rcx, rcx
000b9864: je     0x1800b9bbd
000b986a: xor    r8d, r8d
000b986d: mov    dl, 1
000b986f: call   0x1803681a0                              ; BassAudioManager$$ʷʻʶˀʾʵʸˀʳˀʽ
000b9874: mov    rax, qword ptr [rdi + 0x38]
000b9878: test   rax, rax
000b987b: je     0x1800b9bbd
000b9881: cmp    byte ptr [rax + 0x60], bl
000b9884: je     0x1800b9890
000b9886: xor    edx, edx
000b9888: mov    rcx, rax
000b988b: call   0x180182de0                              ; SongBackground$$ʽʿˁʹʲʴʴʳʾˀʼ
000b9890: xor    edx, edx
000b9892: mov    byte ptr [rdi + 0x90], 1
000b9899: xorps  xmm0, xmm0
000b989c: call   0x182887ce0                              ; UnityEngine.Time$$set_timeScale
000b98a1: cmp    qword ptr [rdi + 0x150], rbx
000b98a8: je     0x1800b98bc
000b98aa: mov    rdx, qword ptr [rdi + 0x150]
000b98b1: xor    r8d, r8d
000b98b4: mov    rcx, rdi
000b98b7: call   0x18287d8f0                              ; UnityEngine.MonoBehaviour$$StopCoroutine
000b98bc: mov    rcx, qword ptr [rip + 0x3c35fcd]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b98c3: cmp    dword ptr [rcx + 0xe0], ebx
000b98c9: jne    0x1800b98d7
000b98cb: call   0x182f60cf0
000b98d0: mov    rcx, qword ptr [rip + 0x3c35fb9]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b98d7: mov    rax, qword ptr [rcx + 0xb8]
000b98de: mov    rdx, qword ptr [rax + 8]
000b98e2: test   rdx, rdx
000b98e5: je     0x1800b9bbd
000b98eb: cmp    dword ptr [rdx + 0x7c], ebx
000b98ee: jne    0x1800b9946
000b98f0: cmp    dword ptr [rcx + 0xe0], ebx
000b98f6: jne    0x1800b9904
000b98f8: call   0x182f60cf0
000b98fd: mov    rcx, qword ptr [rip + 0x3c35f8c]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b9904: mov    rax, qword ptr [rcx + 0xb8]
000b990b: mov    rcx, qword ptr [rax + 8]
000b990f: test   rcx, rcx
000b9912: je     0x1800b9bbd
000b9918: cmp    byte ptr [rcx + 0x72], bl
000b991b: jne    0x1800b9946
000b991d: movsd  xmm1, qword ptr [rdi + 0x70]
000b9922: subsd  xmm1, qword ptr [rdi + 0x118]
000b992a: movsd  xmm0, qword ptr [rip + 0x2faa68e]        ; [0x3063fc0] dbl=20.0 q=0x4034000000000000
000b9932: comisd xmm0, xmm1
000b9936: ja     0x1800b99ca
000b993c: mov    dword ptr [rdi + 0x120], 1
000b9946: mov    rcx, qword ptr [rdi + 0x140]
000b994d: test   rcx, rcx
000b9950: je     0x1800b9bbd
000b9956: mov    rdx, qword ptr [rip + 0x3c0b513]         ; [0x3cc4e70] metamethod:Method$UnityEngine.GameObject.GetComponent<PauseMenu>()
000b995d: call   0x1804a0650                              ; UnityEngine.GameObject$$GetComponent<object>
000b9962: mov    rbx, rax
000b9965: test   rax, rax
000b9968: je     0x1800b9bbd
000b996e: lea    rcx, [rax + 0x20]
000b9972: mov    qword ptr [rax + 0x20], r15
000b9976: mov    rdx, r15
000b9979: call   0x182f5fc00
000b997e: xor    edx, edx
000b9980: mov    rcx, rbx
000b9983: call   0x18023c790                              ; PauseMenu$$ʷʾʿʻʲʶʾʻʳˁʸ
000b9988: mov    rcx, qword ptr [rdi + 0xb0]
000b998f: mov    byte ptr [rdi + 0x90], 1
000b9996: test   rcx, rcx
000b9999: je     0x1800b9bbd
000b999f: xor    edx, edx
000b99a1: call   0x18016c5d0                              ; ʴʶʺˀˀʺʹʴʿʹʷ$$ʽʿʸʷʶʲʶʾʶʸʾ
000b99a6: movsd  qword ptr [rdi + 0x118], xmm0
000b99ae: mov    r14, qword ptr [rsp + 0x20]
000b99b3: mov    rsi, qword ptr [rsp + 0x58]
000b99b8: mov    rbp, qword ptr [rsp + 0x50]
000b99bd: mov    rbx, qword ptr [rsp + 0x48]
000b99c2: add    rsp, 0x28
000b99c6: pop    r15
000b99c8: pop    rdi
000b99c9: ret    
000b99ca: mov    eax, dword ptr [rdi + 0x120]
000b99d0: inc    eax
000b99d2: mov    dword ptr [rdi + 0x120], eax
000b99d8: cmp    eax, 3
000b99db: jle    0x1800b9946
000b99e1: mov    rax, qword ptr [rip + 0x3c35ea8]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b99e8: cmp    dword ptr [rax + 0xe0], ebx
000b99ee: jne    0x1800b99ff
000b99f0: mov    rcx, rax
000b99f3: call   0x182f60cf0
000b99f8: mov    rax, qword ptr [rip + 0x3c35e91]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b99ff: mov    rax, qword ptr [rax + 0xb8]
000b9a06: mov    rcx, qword ptr [rax + 8]
000b9a0a: test   rcx, rcx
000b9a0d: je     0x1800b9bbd
000b9a13: mov    dword ptr [rcx + 0x7c], 3
000b9a1a: mov    rbp, qword ptr [rdi + 0x58]
000b9a1e: test   rbp, rbp
000b9a21: je     0x1800b9bbd
000b9a27: mov    esi, ebx
000b9a29: mov    eax, ebx
000b9a2b: nop    dword ptr [rax + rax]
000b9a30: cmp    eax, dword ptr [rbp + 0x18]
000b9a33: jge    0x1800b9946
000b9a39: cmp    esi, dword ptr [rbp + 0x18]
000b9a3c: jae    0x1800b9bc3
000b9a42: movsxd rax, esi
000b9a45: mov    r14, qword ptr [rbp + rax*8 + 0x20]
000b9a4a: test   r14, r14
000b9a4d: je     0x1800b9ab7
000b9a4f: mov    rax, qword ptr [r14]
000b9a52: mov    rcx, r14
000b9a55: mov    rdx, qword ptr [rax + 0x300]
000b9a5c: call   qword ptr [rax + 0x2f8]
000b9a62: test   rax, rax
000b9a65: je     0x1800b9a9b
000b9a67: mov    rdx, qword ptr [rip + 0x3c54ada]         ; [0x3d0e548] meta:ʲʼʸʳʻʵʹˁʷʶˁ_TypeInfo
000b9a6e: mov    ecx, 8
000b9a73: mov    r8, rax
000b9a76: call   0x182c44210
000b9a7b: mov    r8, qword ptr [rip + 0x3c44ad6]          ; [0x3cfe558] metamethod:Method$System.Nullable<bool>..ctor()
000b9a82: lea    rcx, [rsp + 0x40]
000b9a87: movzx  edx, al
000b9a8a: mov    word ptr [rsp + 0x40], bx
000b9a8f: call   0x1808685f0                              ; System.Data.SqlTypes.SqlByte$$.ctor
000b9a94: movzx  ecx, word ptr [rsp + 0x40]
000b9a99: jmp    0x1800b9a9d
000b9a9b: mov    ecx, ebx
000b9a9d: movzx  eax, cx
000b9aa0: shr    ax, 8
000b9aa4: cmp    al, 1
000b9aa6: sete   dl
000b9aa9: test   cl, dl
000b9aab: je     0x1800b9ab7
000b9aad: xor    edx, edx
000b9aaf: mov    rcx, r14
000b9ab2: call   0x1802083a0                              ; BasePlayer$$ʴʻʳʽʻʼʲʸˁˀʸ
000b9ab7: inc    esi
000b9ab9: mov    eax, esi
000b9abb: jmp    0x1800b9a30
000b9ac0: mov    rax, qword ptr [rip + 0x3c09d51]         ; [0x3cc3818] meta:CHNetManager_TypeInfo
000b9ac7: mov    rcx, qword ptr [rax + 0xb8]
000b9ace: mov    rcx, qword ptr [rcx]
000b9ad1: test   rcx, rcx
000b9ad4: je     0x1800b9bbd
000b9ada: xor    edx, edx
000b9adc: call   0x180145fe0                              ; CHNetManager$$ʵʵʸʿʹʷʹʸʺʷʹ
000b9ae1: test   al, al
000b9ae3: je     0x1800b9aee
000b9ae5: mov    byte ptr [rdi + 0x90], 0
000b9aec: jmp    0x1800b9b15
000b9aee: movss  xmm0, dword ptr [rip + 0x2faa2c6]        ; [0x3063dbc] flt=1.0 i=1065353216
000b9af6: xor    edx, edx
000b9af8: call   0x182887ce0                              ; UnityEngine.Time$$set_timeScale
000b9afd: xor    edx, edx
000b9aff: mov    rcx, rdi
000b9b02: call   0x1800b5d40                              ; GameManager$$ʴʴˀʼʽʻʷʴʸʴʵ
000b9b07: xor    r8d, r8d
000b9b0a: mov    rdx, rax
000b9b0d: mov    rcx, rdi
000b9b10: call   0x18287d480                              ; UnityEngine.MonoBehaviour$$StartCoroutine_Auto
000b9b15: mov    rax, qword ptr [rip + 0x3c35d74]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b9b1c: cmp    dword ptr [rax + 0xe0], 0
000b9b23: jne    0x1800b9b34
000b9b25: mov    rcx, rax
000b9b28: call   0x182f60cf0
000b9b2d: mov    rax, qword ptr [rip + 0x3c35d5c]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
000b9b34: mov    rax, qword ptr [rax + 0xb8]
000b9b3b: mov    rcx, qword ptr [rax + 8]
000b9b3f: test   rcx, rcx
000b9b42: je     0x1800b9bbd
000b9b44: xor    r8d, r8d
000b9b47: xor    edx, edx
000b9b49: call   0x180234790                              ; GlobalVariables$$ʶʼʴʹʷʴʾʿʴʾʴ
000b9b4e: xor    edx, edx
000b9b50: mov    rcx, rdi
000b9b53: call   0x1800b6570                              ; GameManager$$ʶʴʸʹʼʵʸʴʳʻʶ
000b9b58: mov    rsi, qword ptr [rdi + 0x58]
000b9b5c: test   rsi, rsi
000b9b5f: je     0x1800b9bbd
000b9b61: xor    ebx, ebx
000b9b63: mov    eax, ebx
000b9b65: cmp    ebx, dword ptr [rsi + 0x18]
000b9b68: jge    0x1800b99ae
000b9b6e: cmp    ebx, dword ptr [rsi + 0x18]
000b9b71: jae    0x1800b9bc3
000b9b73: mov    rcx, qword ptr [rip + 0x3bf90ee]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b9b7a: movsxd rax, ebx
000b9b7d: cmp    dword ptr [rcx + 0xe0], 0
000b9b84: mov    rdi, qword ptr [rsi + rax*8 + 0x20]
000b9b89: jne    0x1800b9b90
000b9b8b: call   0x182f60cf0
000b9b90: xor    r8d, r8d
000b9b93: xor    edx, edx
000b9b95: mov    rcx, rdi
000b9b98: call   0x18287fed0                              ; UnityEngine.Object$$op_Inequality
000b9b9d: test   al, al
000b9b9f: je     0x1800b9bb9
000b9ba1: test   rdi, rdi
000b9ba4: je     0x1800b9bbd
000b9ba6: mov    rax, qword ptr [rdi]
000b9ba9: mov    rcx, rdi
000b9bac: mov    rdx, qword ptr [rax + 0x3a0]
000b9bb3: call   qword ptr [rax + 0x398]
000b9bb9: inc    ebx
000b9bbb: jmp    0x1800b9b63
000b9bbd: call   0x182f60c50
000b9bc2: int3   
000b9bc3: call   0x182f60c40
000b9bc8: int3   
000b9bc9: int3   
