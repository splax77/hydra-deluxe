00161a90: push   rdi
00161a92: sub    rsp, 0x60
00161a96: cmp    byte ptr [rip + 0x3daacd7], 0            ; [0x3f0c774] (bss)
00161a9d: mov    rdi, rcx
00161aa0: jne    0x180161ab5
00161aa2: lea    rcx, [rip + 0x3b8dde7]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00161aa9: call   0x182f609b0
00161aae: mov    byte ptr [rip + 0x3daacbf], 1            ; [0x3f0c774] (bss)
00161ab5: mov    rcx, qword ptr [rdi + 0xf0]
00161abc: mov    qword ptr [rsp + 0x70], rbx
00161ac1: test   rcx, rcx
00161ac4: je     0x180161c68
00161aca: xor    edx, edx
00161acc: call   0x1828783d0                              ; UnityEngine.Component$$get_gameObject
00161ad1: test   rax, rax
00161ad4: je     0x180161c68
00161ada: xor    r8d, r8d
00161add: xor    edx, edx
00161adf: mov    rcx, rax
00161ae2: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
00161ae7: mov    rcx, qword ptr [rip + 0x3b8dda2]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00161aee: cmp    dword ptr [rcx + 0xe0], 0
00161af5: jne    0x180161b03
00161af7: call   0x182f60cf0
00161afc: mov    rcx, qword ptr [rip + 0x3b8dd8d]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00161b03: mov    rax, qword ptr [rcx + 0xb8]
00161b0a: mov    rdx, qword ptr [rax + 8]
00161b0e: test   rdx, rdx
00161b11: je     0x180161c68
00161b17: cmp    dword ptr [rdx + 0x7c], 0
00161b1b: jne    0x180161c57
00161b21: cmp    dword ptr [rcx + 0xe0], 0
00161b28: jne    0x180161b36
00161b2a: call   0x182f60cf0
00161b2f: mov    rcx, qword ptr [rip + 0x3b8dd5a]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00161b36: mov    rax, qword ptr [rcx + 0xb8]
00161b3d: mov    rcx, qword ptr [rax + 8]
00161b41: test   rcx, rcx
00161b44: je     0x180161c68
00161b4a: xor    edx, edx
00161b4c: call   0x180235a40                              ; GlobalVariables$$ʺʳʾʶʿʳʻˁʶˁʿ
00161b51: test   al, al
00161b53: jne    0x180161c57
00161b59: inc    dword ptr [rdi + 0xa4]
00161b5f: mov    rcx, qword ptr [rdi + 0xd0]
00161b66: test   rcx, rcx
00161b69: je     0x180161c68
00161b6f: xor    r8d, r8d
00161b72: xor    edx, edx
00161b74: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
00161b79: cmp    byte ptr [rip + 0x3daabf3], 0            ; [0x3f0c773] (bss)
00161b80: jne    0x180161b95
00161b82: lea    rcx, [rip + 0x3b4fe3f]                   ; [0x3cb19c8] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.Start<EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ>()
00161b89: call   0x182f609b0
00161b8e: mov    byte ptr [rip + 0x3daabde], 1            ; [0x3f0c773] (bss)
00161b95: xorps  xmm0, xmm0
00161b98: mov    qword ptr [rsp + 0x30], 0
00161ba1: xorps  xmm1, xmm1
00161ba4: lea    rcx, [rsp + 0x38]
00161ba9: xor    edx, edx
00161bab: movdqu xmmword ptr [rsp + 0x48], xmm0
00161bb1: movups xmmword ptr [rsp + 0x38], xmm1
00161bb6: call   0x182f5fc00
00161bbb: mov    rdx, rdi
00161bbe: mov    qword ptr [rsp + 0x48], rdi
00161bc3: lea    rcx, [rsp + 0x48]
00161bc8: call   0x182f5fc00
00161bcd: mov    rbx, qword ptr [rip + 0x3b4fdf4]         ; [0x3cb19c8] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.Start<EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ>()
00161bd4: mov    dword ptr [rsp + 0x30], 0xffffffff
00161bdc: cmp    qword ptr [rbx + 0x38], 0
00161be1: jne    0x180161beb
00161be3: mov    rcx, rbx
00161be6: call   0x182f657d0
00161beb: mov    rdx, qword ptr [rbx + 0x38]
00161bef: lea    rcx, [rsp + 0x30]
00161bf4: mov    rdx, qword ptr [rdx + 0x10]
00161bf8: call   0x18016edc0                              ; EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ$$MoveNext
00161bfd: xor    r8d, r8d
00161c00: lea    rdx, [rsp + 0x38]
00161c05: lea    rcx, [rsp + 0x20]
00161c0a: call   0x1800640f0
00161c0f: xor    edx, edx
00161c11: lea    rcx, [rsp + 0x20]
00161c16: movups xmm0, xmmword ptr [rax]
00161c19: movaps xmmword ptr [rsp + 0x20], xmm0
00161c1e: call   0x18272b3b0                              ; Cysharp.Threading.Tasks.UniTaskExtensions$$Forget
00161c23: mov    rdi, qword ptr [rdi + 0xd8]
00161c2a: test   rdi, rdi
00161c2d: je     0x180161c68
00161c2f: xor    ebx, ebx
00161c31: xor    eax, eax
00161c33: cmp    eax, dword ptr [rdi + 0x18]
00161c36: jge    0x180161c57
00161c38: cmp    ebx, dword ptr [rdi + 0x18]
00161c3b: jae    0x180161c62
00161c3d: movsxd rax, ebx
00161c40: mov    rcx, qword ptr [rdi + rax*8 + 0x20]
00161c45: test   rcx, rcx
00161c48: je     0x180161c68
00161c4a: xor    edx, edx
00161c4c: call   0x180122670                              ; PlayerStatsBox$$ʲˁʵˁˁʸʶˀʲʾʷ
00161c51: inc    ebx
00161c53: mov    eax, ebx
00161c55: jmp    0x180161c33
00161c57: mov    rbx, qword ptr [rsp + 0x70]
00161c5c: add    rsp, 0x60
00161c60: pop    rdi
00161c61: ret    
00161c62: call   0x182f60c40
00161c67: int3   
00161c68: call   0x182f60c50
00161c6d: int3   
00161c6e: int3   
