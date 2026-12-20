00307960: sub    rsp, 0x28
00307964: cmp    byte ptr [rip + 0x3c061d6], 0            ; [0x3f0db41] (bss)
0030796b: jne    0x1803079a4
0030796d: lea    rcx, [rip + 0x39ae664]                   ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
00307974: call   0x182f609b0
00307979: lea    rcx, [rip + 0x39af7d0]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00307980: call   0x182f609b0
00307985: lea    rcx, [rip + 0x398c8f4]                   ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
0030798c: call   0x182f609b0
00307991: lea    rcx, [rip + 0x39c0bf8]                   ; [0x3cc8590] str:'streamingAssets'
00307998: call   0x182f609b0
0030799d: mov    byte ptr [rip + 0x3c0619d], 1            ; [0x3f0db41] (bss)
003079a4: mov    rcx, qword ptr [rip + 0x39ae62d]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
003079ab: cmp    dword ptr [rcx + 0xe0], 0
003079b2: jne    0x1803079b9
003079b4: call   0x182f60cf0
003079b9: xor    ecx, ecx
003079bb: mov    qword ptr [rsp + 0x20], rbx
003079c0: call   0x1828592c0                              ; UnityEngine.Application$$get_platform
003079c5: mov    rcx, qword ptr [rip + 0x398c8b4]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
003079cc: cmp    eax, 0xb
003079cf: je     0x180307a89
003079d5: cmp    dword ptr [rcx + 0xe0], 0
003079dc: jne    0x1803079ea
003079de: call   0x182f60cf0
003079e3: mov    rcx, qword ptr [rip + 0x398c896]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
003079ea: mov    rax, qword ptr [rcx + 0xb8]
003079f1: cmp    qword ptr [rax + 8], 0
003079f6: jne    0x180307a5f
003079f8: mov    rcx, qword ptr [rip + 0x39ae5d9]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
003079ff: cmp    dword ptr [rcx + 0xe0], 0
00307a06: jne    0x180307a0d
00307a08: call   0x182f60cf0
00307a0d: xor    ecx, ecx
00307a0f: call   0x182859350                              ; UnityEngine.Application$$get_streamingAssetsPath
00307a14: mov    rcx, qword ptr [rip + 0x398c865]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a1b: mov    rbx, rax
00307a1e: cmp    dword ptr [rcx + 0xe0], 0
00307a25: jne    0x180307a33
00307a27: call   0x182f60cf0
00307a2c: mov    rcx, qword ptr [rip + 0x398c84d]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a33: mov    rcx, qword ptr [rcx + 0xb8]
00307a3a: mov    rdx, rbx
00307a3d: mov    qword ptr [rcx + 8], rbx
00307a41: mov    rcx, qword ptr [rip + 0x398c838]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a48: mov    rcx, qword ptr [rcx + 0xb8]
00307a4f: add    rcx, 8
00307a53: call   0x182f5fc00
00307a58: mov    rcx, qword ptr [rip + 0x398c821]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a5f: cmp    dword ptr [rcx + 0xe0], 0
00307a66: jne    0x180307a74
00307a68: call   0x182f60cf0
00307a6d: mov    rcx, qword ptr [rip + 0x398c80c]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a74: mov    rax, qword ptr [rcx + 0xb8]
00307a7b: mov    rax, qword ptr [rax + 8]
00307a7f: mov    rbx, qword ptr [rsp + 0x20]
00307a84: add    rsp, 0x28
00307a88: ret    
00307a89: cmp    dword ptr [rcx + 0xe0], 0
00307a90: jne    0x180307a9e
00307a92: call   0x182f60cf0
00307a97: mov    rcx, qword ptr [rip + 0x398c7e2]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307a9e: mov    rax, qword ptr [rcx + 0xb8]
00307aa5: cmp    qword ptr [rax], 0
00307aa9: jne    0x180307aee
00307aab: cmp    dword ptr [rcx + 0xe0], 0
00307ab2: jne    0x180307ab9
00307ab4: call   0x182f60cf0
00307ab9: xor    ecx, ecx
00307abb: call   0x180307b40                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʴˁʿʸʷˁʷʳʴʻʷ
00307ac0: mov    rcx, qword ptr [rip + 0x398c7b9]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307ac7: mov    rdx, qword ptr [rcx + 0xb8]
00307ace: mov    qword ptr [rdx], rax
00307ad1: mov    rdx, rax
00307ad4: mov    rcx, qword ptr [rip + 0x398c7a5]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307adb: mov    rcx, qword ptr [rcx + 0xb8]
00307ae2: call   0x182f5fc00
00307ae7: mov    rcx, qword ptr [rip + 0x398c792]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307aee: cmp    dword ptr [rcx + 0xe0], 0
00307af5: jne    0x180307b03
00307af7: call   0x182f60cf0
00307afc: mov    rcx, qword ptr [rip + 0x398c77d]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00307b03: mov    rax, qword ptr [rcx + 0xb8]
00307b0a: mov    rcx, qword ptr [rip + 0x39af63f]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00307b11: mov    rbx, qword ptr [rax]
00307b14: cmp    dword ptr [rcx + 0xe0], 0
00307b1b: jne    0x180307b22
00307b1d: call   0x182f60cf0
00307b22: mov    rdx, qword ptr [rip + 0x39c0a67]         ; [0x3cc8590] str:'streamingAssets'
00307b29: xor    r8d, r8d
00307b2c: mov    rcx, rbx
00307b2f: mov    rbx, qword ptr [rsp + 0x20]
00307b34: add    rsp, 0x28
00307b38: jmp    0x181b1eee0                              ; System.IO.Path$$Combine
00307b3d: int3   
