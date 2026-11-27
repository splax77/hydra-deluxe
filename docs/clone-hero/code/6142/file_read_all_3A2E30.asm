003a2e30: mov    qword ptr [rsp + 0x10], rbx
003a2e35: push   rsi
003a2e36: push   rdi
003a2e37: push   r14
003a2e39: sub    rsp, 0x80
003a2e40: mov    rdi, rdx
003a2e43: mov    rbx, rcx
003a2e46: cmp    byte ptr [rip + 0x3b6b53d], 0            ; [0x3f0e38a] (bss)
003a2e4d: jne    0x1803a2e6e
003a2e4f: lea    rcx, [rip + 0x390c462]                   ; [0x3caf2b8] metamethod:Method$System.Buffers.ArrayPool<byte>.get_Shared()
003a2e56: call   0x182f609b0
003a2e5b: lea    rcx, [rip + 0x3966856]                   ; [0x3d096b8] meta:System.Buffers.ArrayPool<byte>_TypeInfo
003a2e62: call   0x182f609b0
003a2e67: mov    byte ptr [rip + 0x3b6b51c], 1            ; [0x3f0e38a] (bss)
003a2e6e: xor    r14d, r14d
003a2e71: mov    dword ptr [rsp + 0xb8], r14d
003a2e79: xorps  xmm0, xmm0
003a2e7c: xor    eax, eax
003a2e7e: movups xmmword ptr [rsp + 0x58], xmm0
003a2e83: movups xmmword ptr [rsp + 0x68], xmm0
003a2e88: mov    qword ptr [rsp + 0x78], rax
003a2e8d: cmp    byte ptr [rip + 0x3b6b50a], al           ; [0x3f0e39d] (bss)
003a2e93: jne    0x1803a2eb4
003a2e95: lea    rcx, [rip + 0x390691c]                   ; [0x3ca97b8] meta:System.IO.MonoIO_TypeInfo
003a2e9c: call   0x182f609b0
003a2ea1: lea    rcx, [rip + 0x39266b8]                   ; [0x3cc9560] meta:Microsoft.Win32.SafeHandles.SafeFileHandle_TypeInfo
003a2ea8: call   0x182f609b0
003a2ead: mov    byte ptr [rip + 0x3b6b4e9], 1            ; [0x3f0e39d] (bss)
003a2eb4: mov    dword ptr [rsp + 0xa0], r14d
003a2ebc: mov    qword ptr [rsp + 0x70], rbx
003a2ec1: mov    rcx, qword ptr [rip + 0x39068f0]         ; [0x3ca97b8] meta:System.IO.MonoIO_TypeInfo
003a2ec8: cmp    dword ptr [rcx + 0xe0], r14d
003a2ecf: jne    0x1803a2ed6
003a2ed1: call   0x182f60cf0
003a2ed6: mov    qword ptr [rsp + 0x30], r14
003a2edb: lea    rax, [rsp + 0xa0]
003a2ee3: mov    qword ptr [rsp + 0x28], rax
003a2ee8: mov    dword ptr [rsp + 0x20], 0x10000000
003a2ef0: mov    edx, 3
003a2ef5: mov    r9d, 1
003a2efb: mov    r8d, r9d
003a2efe: mov    rcx, rbx
003a2f01: call   0x181958260                              ; System.IO.MonoIO$$Open
003a2f06: mov    rsi, rax
003a2f09: mov    ecx, dword ptr [rsp + 0xa0]
003a2f10: mov    dword ptr [rsp + 0x78], ecx
003a2f14: test   ecx, ecx
003a2f16: jne    0x1803a309c
003a2f1c: mov    rcx, qword ptr [rip + 0x392663d]         ; [0x3cc9560] meta:Microsoft.Win32.SafeHandles.SafeFileHandle_TypeInfo
003a2f23: call   0x182f60c00
003a2f28: mov    rbx, rax
003a2f2b: xor    r9d, r9d
003a2f2e: xor    r8d, r8d
003a2f31: mov    rdx, rsi
003a2f34: mov    rcx, rax
003a2f37: call   0x18197cea0                              ; Microsoft.Win32.SafeHandles.SafeWaitHandle$$.ctor
003a2f3c: mov    qword ptr [rsp + 0x58], rbx
003a2f41: mov    dword ptr [rsp + 0xa0], r14d
003a2f49: mov    qword ptr [rsp + 0x48], r14
003a2f4e: lea    rax, [rsp + 0x58]
003a2f53: mov    qword ptr [rsp + 0x50], rax
003a2f58: xor    edx, edx
003a2f5a: lea    rcx, [rsp + 0x58]
003a2f5f: call   0x1803a3790                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ˁʼʵʷʷʺˀʳʳʼʵ
003a2f64: mov    rbx, rax
003a2f67: cmp    rax, 0x7fffffff
003a2f6d: jg     0x1803a3056
003a2f73: mov    rcx, qword ptr [rip + 0x396673e]         ; [0x3d096b8] meta:System.Buffers.ArrayPool<byte>_TypeInfo
003a2f7a: cmp    dword ptr [rcx + 0xe0], 0
003a2f81: jne    0x1803a2f88
003a2f83: call   0x182f60cf0
003a2f88: mov    rcx, qword ptr [rip + 0x390c329]         ; [0x3caf2b8] metamethod:Method$System.Buffers.ArrayPool<byte>.get_Shared()
003a2f8f: call   0x182c41ec0
003a2f94: test   rax, rax
003a2f97: je     0x1803a30bf
003a2f9d: mov    r9, qword ptr [rax]
003a2fa0: mov    edx, ebx
003a2fa2: mov    r8, qword ptr [r9 + 0x180]
003a2fa9: mov    rcx, rax
003a2fac: call   qword ptr [r9 + 0x178]
003a2fb3: mov    rsi, rax
003a2fb6: mov    r9d, ebx
003a2fb9: mov    qword ptr [rsp + 0x28], r14
003a2fbe: lea    rax, [rsp + 0xb8]
003a2fc6: mov    qword ptr [rsp + 0x20], rax
003a2fcb: xor    r8d, r8d
003a2fce: mov    rdx, rsi
003a2fd1: lea    rcx, [rsp + 0x58]
003a2fd6: call   0x1803a1a50                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʷʵʳʳʺʼʿʺʶʵʺ
003a2fdb: mov    rcx, rdi
003a2fde: test   al, al
003a2fe0: je     0x1803a3034
003a2fe2: movsxd rax, dword ptr [rsp + 0xb8]
003a2fea: cmp    rax, rbx
003a2fed: jne    0x1803a3012
003a2fef: mov    qword ptr [rdi], rsi
003a2ff2: mov    rdx, rsi
003a2ff5: call   0x182f5fc00
003a2ffa: mov    dword ptr [rsp + 0xa0], ebx
003a3001: xor    edx, edx
003a3003: lea    rcx, [rsp + 0x58]
003a3008: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
003a300d: jmp    0x1803a3098
003a3012: mov    qword ptr [rdi], r14
003a3015: xor    edx, edx
003a3017: call   0x182f5fc00
003a301c: mov    ebx, r14d
003a301f: mov    dword ptr [rsp + 0xa0], ebx
003a3026: xor    edx, edx
003a3028: lea    rcx, [rsp + 0x58]
003a302d: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
003a3032: jmp    0x1803a3098
003a3034: mov    qword ptr [rdi], r14
003a3037: xor    edx, edx
003a3039: call   0x182f5fc00
003a303e: mov    ebx, r14d
003a3041: mov    dword ptr [rsp + 0xa0], ebx
003a3048: xor    edx, edx
003a304a: lea    rcx, [rsp + 0x58]
003a304f: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
003a3054: jmp    0x1803a3098
003a3056: mov    qword ptr [rdi], r14
003a3059: xor    edx, edx
003a305b: mov    rcx, rdi
003a305e: call   0x182f5fc00
003a3063: mov    ebx, r14d
003a3066: mov    dword ptr [rsp + 0xa0], ebx
003a306d: xor    edx, edx
003a306f: lea    rcx, [rsp + 0x58]
003a3074: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
003a3079: jmp    0x1803a3098
003a307b: xor    edx, edx
003a307d: lea    rcx, [rsp + 0x58]
003a3082: call   0x1803a0c30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʲʵʵʷʻʻʺʽʶʽˀ
003a3087: mov    rcx, qword ptr [rsp + 0x48]
003a308c: test   rcx, rcx
003a308f: jne    0x1803a30c5
003a3091: mov    ebx, dword ptr [rsp + 0xa0]
003a3098: mov    eax, ebx
003a309a: jmp    0x1803a30ab
003a309c: mov    qword ptr [rdi], r14
003a309f: xor    edx, edx
003a30a1: mov    rcx, rdi
003a30a4: call   0x182f5fc00
003a30a9: xor    eax, eax
003a30ab: mov    rbx, qword ptr [rsp + 0xa8]
003a30b3: add    rsp, 0x80
003a30ba: pop    r14
003a30bc: pop    rdi
003a30bd: pop    rsi
003a30be: ret    
003a30bf: call   0x182f60c50
003a30c4: nop    
003a30c5: call   0x182f60ce0
003a30ca: int3   
003a30cb: int3   
