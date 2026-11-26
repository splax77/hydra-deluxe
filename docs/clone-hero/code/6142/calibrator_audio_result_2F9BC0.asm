002f9bc0: push   rbx
002f9bc2: sub    rsp, 0x30
002f9bc6: cmp    byte ptr [rip + 0x3c13efb], 0            ; [0x3f0dac8] (bss)
002f9bcd: mov    rbx, rcx
002f9bd0: jne    0x1802f9c15
002f9bd2: lea    rcx, [rip + 0x3a14b5f]                   ; [0x3d0e738] meta:int_TypeInfo
002f9bd9: call   0x182f609b0
002f9bde: lea    rcx, [rip + 0x39fcfeb]                   ; [0x3cf6bd0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʸʾʵʽʳʾʾʻʷʲʽ()
002f9be5: call   0x182f609b0
002f9bea: lea    rcx, [rip + 0x399e72f]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
002f9bf1: call   0x182f609b0
002f9bf6: lea    rcx, [rip + 0x39a3333]                   ; [0x3c9cf30] meta:ʽˁʹˀʶʻʻˀʻʷʾ_TypeInfo
002f9bfd: call   0x182f609b0
002f9c02: lea    rcx, [rip + 0x39b79bf]                   ; [0x3cb15c8] str:'Audio Cal: {0} ms\npress green to calibrate video, or red to try again!'
002f9c09: call   0x182f609b0
002f9c0e: mov    byte ptr [rip + 0x3c13eb3], 1            ; [0x3f0dac8] (bss)
002f9c15: mov    rcx, qword ptr [rbx + 0x28]
002f9c19: mov    qword ptr [rsp + 0x48], rdi
002f9c1e: movaps xmmword ptr [rsp + 0x20], xmm6
002f9c23: test   rcx, rcx
002f9c26: je     0x1802f9d9b
002f9c2c: xor    edx, edx
002f9c2e: call   0x1828783d0                              ; UnityEngine.Component$$get_gameObject
002f9c33: test   rax, rax
002f9c36: je     0x1802f9d9b
002f9c3c: xor    r8d, r8d
002f9c3f: mov    dl, 1
002f9c41: mov    rcx, rax
002f9c44: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
002f9c49: mov    rcx, qword ptr [rbx + 0x48]
002f9c4d: xor    edx, edx
002f9c4f: call   0x18027a0b0                              ; ʵʾʴʲʷˀʽʸʴʻʽ$$ʾʾʶʵʶˀʶʲʸʵʴ
002f9c54: cmp    byte ptr [rip + 0x3c12256], 0            ; [0x3f0beb1] (bss)
002f9c5b: xorps  xmm6, xmm6
002f9c5e: cvtsd2ss xmm6, xmm0
002f9c62: mulss  xmm6, dword ptr [rip + 0x2d6ac9a]        ; [0x3064904] flt=1000.0 i=1148846080
002f9c6a: jne    0x1802f9c7f
002f9c6c: lea    rcx, [rip + 0x39a8af5]                   ; [0x3ca2768] meta:System.Math_TypeInfo
002f9c73: call   0x182f609b0
002f9c78: mov    byte ptr [rip + 0x3c12232], 1            ; [0x3f0beb1] (bss)
002f9c7f: mov    rcx, qword ptr [rip + 0x39a8ae2]         ; [0x3ca2768] meta:System.Math_TypeInfo
002f9c86: cmp    dword ptr [rcx + 0xe0], 0
002f9c8d: jne    0x1802f9c94
002f9c8f: call   0x182f60cf0
002f9c94: mov    rdi, qword ptr [rbx + 0x28]
002f9c98: cvtps2pd xmm0, xmm6
002f9c9b: call   0x183031130
002f9ca0: mov    rcx, qword ptr [rip + 0x3a14a91]         ; [0x3d0e738] meta:int_TypeInfo
002f9ca7: lea    rdx, [rsp + 0x40]
002f9cac: cvttsd2si eax, xmm0
002f9cb0: mov    dword ptr [rsp + 0x40], eax
002f9cb4: call   0x182f5fbe0
002f9cb9: mov    rcx, qword ptr [rip + 0x39b7908]         ; [0x3cb15c8] str:'Audio Cal: {0} ms\npress green to calibrate video, or red to try again!'
002f9cc0: xor    r8d, r8d
002f9cc3: mov    rdx, rax
002f9cc6: call   0x181982590                              ; System.String$$Format
002f9ccb: test   rdi, rdi
002f9cce: je     0x1802f9d9b
002f9cd4: mov    r9, qword ptr [rdi]
002f9cd7: mov    rdx, rax
002f9cda: mov    rcx, rdi
002f9cdd: mov    r8, qword ptr [r9 + 0x560]
002f9ce4: call   qword ptr [r9 + 0x558]
002f9ceb: mov    rax, qword ptr [rip + 0x399e62e]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
002f9cf2: mov    rcx, qword ptr [rbx + 0x48]
002f9cf6: mov    rdx, qword ptr [rax + 0xb8]
002f9cfd: mov    rdi, qword ptr [rdx + 0x18]
002f9d01: xor    edx, edx
002f9d03: call   0x18027a0b0                              ; ʵʾʴʲʷˀʽʸʴʻʽ$$ʾʾʶʵʶˀʶʲʸʵʴ
002f9d08: cmp    byte ptr [rip + 0x3c121a2], 0            ; [0x3f0beb1] (bss)
002f9d0f: xorps  xmm6, xmm6
002f9d12: cvtsd2ss xmm6, xmm0
002f9d16: jne    0x1802f9d2b
002f9d18: lea    rcx, [rip + 0x39a8a49]                   ; [0x3ca2768] meta:System.Math_TypeInfo
002f9d1f: call   0x182f609b0
002f9d24: mov    byte ptr [rip + 0x3c12186], 1            ; [0x3f0beb1] (bss)
002f9d2b: mov    rcx, qword ptr [rip + 0x39a8a36]         ; [0x3ca2768] meta:System.Math_TypeInfo
002f9d32: cmp    dword ptr [rcx + 0xe0], 0
002f9d39: jne    0x1802f9d40
002f9d3b: call   0x182f60cf0
002f9d40: test   rdi, rdi
002f9d43: je     0x1802f9d9b
002f9d45: mulss  xmm6, dword ptr [rip + 0x2d6abb7]        ; [0x3064904] flt=1000.0 i=1148846080
002f9d4d: cvtps2pd xmm0, xmm6
002f9d50: call   0x183031130
002f9d55: mov    r8, qword ptr [rip + 0x39fce74]          ; [0x3cf6bd0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʸʾʵʽʳʾʾʻʷʲʽ()
002f9d5c: mov    rcx, rdi
002f9d5f: cvttsd2si edx, xmm0
002f9d63: call   0x180fe5f50                              ; ʹʶʿʹʲʳʲʲʼʵʶ<int>$$ʸʾʵʽʳʾʾʻʷʲʽ
002f9d68: mov    rcx, qword ptr [rip + 0x39a31c1]         ; [0x3c9cf30] meta:ʽˁʹˀʶʻʻˀʻʷʾ_TypeInfo
002f9d6f: cmp    dword ptr [rcx + 0xe0], 0
002f9d76: jne    0x1802f9d7d
002f9d78: call   0x182f60cf0
002f9d7d: xor    ecx, ecx
002f9d7f: call   0x18028c2e0                              ; ʽˁʹˀʶʻʻˀʻʷʾ$$ʿʽʶʹˀʷʶʷʽʸʶ
002f9d84: movaps xmm6, xmmword ptr [rsp + 0x20]
002f9d89: mov    rdi, qword ptr [rsp + 0x48]
002f9d8e: mov    dword ptr [rbx + 0x44], 2
002f9d95: add    rsp, 0x30
002f9d99: pop    rbx
002f9d9a: ret    
002f9d9b: call   0x182f60c50
002f9da0: int3   
002f9da1: int3   
