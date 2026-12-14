020b9a80: mov    byte ptr [rsp + 0x20], r9b
020b9a85: mov    qword ptr [rsp + 0x18], r8
020b9a8a: mov    qword ptr [rsp + 0x10], rdx
020b9a8f: mov    qword ptr [rsp + 8], rcx
020b9a94: push   rsi
020b9a95: push   rdi
020b9a96: push   r14
020b9a98: sub    rsp, 0x140
020b9a9f: cmp    byte ptr [rip + 0x1e7718c], 0            ; [0x3f30c32] (bss)
020b9aa6: mov    rsi, r8
020b9aa9: mov    r14, rdx
020b9aac: jne    0x1820b9b3d
020b9ab2: lea    rcx, [rip + 0x1c36f5f]                   ; [0x3cf0a18] metamethod:Method$System.Collections.Generic.List<ʾʻʹʶʹʺʸʺʺʶʹ>..ctor()
020b9ab9: call   0x182f719d0
020b9abe: lea    rcx, [rip + 0x1c340f3]                   ; [0x3cedbb8] metamethod:Method$System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>..ctor()
020b9ac5: call   0x182f719d0
020b9aca: lea    rcx, [rip + 0x1c2dd2f]                   ; [0x3ce7800] metamethod:Method$System.Collections.Generic.List<ʴʴʶʺʻˁʻʿʽʵʲ>..ctor()
020b9ad1: call   0x182f719d0
020b9ad6: lea    rcx, [rip + 0x1c3687b]                   ; [0x3cf0358] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Count()
020b9add: call   0x182f719d0
020b9ae2: lea    rcx, [rip + 0x1c2f08f]                   ; [0x3ce8b78] metamethod:Method$System.Collections.Generic.List<ʵʷʳˁʶʺʼʲʵʴʴ>.get_Count()
020b9ae9: call   0x182f719d0
020b9aee: lea    rcx, [rip + 0x1c2cb13]                   ; [0x3ce6608] metamethod:Method$System.Collections.Generic.List<ʲʵʺʹʿʵʹʷʿʲʻ>.get_Count()
020b9af5: call   0x182f719d0
020b9afa: lea    rcx, [rip + 0x1c54c87]                   ; [0x3d0e788] meta:System.Collections.Generic.List<ʾʻʹʶʹʺʸʺʺʶʹ>_TypeInfo
020b9b01: call   0x182f719d0
020b9b06: lea    rcx, [rip + 0x1c5347b]                   ; [0x3d0cf88] meta:System.Collections.Generic.List<ʴʴʶʺʻˁʻʿʽʵʲ>_TypeInfo
020b9b0d: call   0x182f719d0
020b9b12: lea    rcx, [rip + 0x1c545af]                   ; [0x3d0e0c8] meta:System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>_TypeInfo
020b9b19: call   0x182f719d0
020b9b1e: lea    rcx, [rip + 0x1bf6be3]                   ; [0x3cb0708] meta:ʹʷʽʶʶʸʻʿˁʾʵ_TypeInfo
020b9b25: call   0x182f719d0
020b9b2a: lea    rcx, [rip + 0x1c51937]                   ; [0x3d0b468] metamethod:Method$System.Collections.Generic.__ListXTension.AsSpan<ʽʿʸʸʾʶʶʾʶʹʲ>()
020b9b31: call   0x182f719d0
020b9b36: mov    byte ptr [rip + 0x1e770f5], 1            ; [0x3f30c32] (bss)
020b9b3d: movzx  edi, byte ptr [r14]
020b9b41: mov    qword ptr [rsp + 0x138], rbx
020b9b49: mov    qword ptr [rsp + 0x130], rbp
020b9b51: mov    qword ptr [rsp + 0x128], r12
020b9b59: mov    qword ptr [rsp + 0x120], r13
020b9b61: mov    qword ptr [rsp + 0x118], r15
020b9b69: cmp    dil, 9
020b9b6d: mov    edx, 6
020b9b72: cmovne edx, edi
020b9b75: test   rsi, rsi
020b9b78: je     0x1820ba188
020b9b7e: movzx  eax, byte ptr [r14 + 1]
020b9b83: xor    r9d, r9d
020b9b86: movzx  r15d, byte ptr [r14 + 2]
020b9b8b: movzx  r8d, al
020b9b8f: mov    rcx, rsi
020b9b92: mov    byte ptr [rsp + 0xb0], al
020b9b99: call   0x1820b6480
020b9b9e: movzx  r9d, r15b
020b9ba2: mov    qword ptr [rsp + 0xf0], rax
020b9baa: movzx  r8d, dil
020b9bae: mov    qword ptr [rsp + 0x20], 0
020b9bb7: mov    rdx, rax
020b9bba: mov    rcx, rsi
020b9bbd: mov    rbp, rax
020b9bc0: call   0x1820bb710                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʿʹʿʸʹʽʾʻʸʵʵ
020b9bc5: mov    rcx, qword ptr [rip + 0x1bf6b3c]         ; [0x3cb0708] meta:ʹʷʽʶʶʸʻʿˁʾʵ_TypeInfo
020b9bcc: mov    rbx, rax
020b9bcf: mov    qword ptr [rsp + 0x100], rax
020b9bd7: call   0x182f71c20
020b9bdc: xor    edx, edx
020b9bde: mov    qword ptr [rsp + 0xb8], rax
020b9be6: mov    rcx, rax
020b9be9: mov    r12, rax
020b9bec: call   0x182182900                              ; ʹʷʽʶʶʸʻʿˁʾʵ$$.ctor
020b9bf1: test   r12, r12
020b9bf4: je     0x1820ba188
020b9bfa: xor    r8d, r8d
020b9bfd: mov    rdx, rsi
020b9c00: mov    rcx, r12
020b9c03: call   0x182180ff0                              ; ʹʷʽʶʶʸʻʿˁʾʵ$$ʴˀʲʸʷʶˁˀʺʶʲ
020b9c08: test   rbx, rbx
020b9c0b: je     0x1820ba188
020b9c11: xor    r13d, r13d
020b9c14: xor    r12d, r12d
020b9c17: mov    qword ptr [rsp + 0xc8], r13
020b9c1f: mov    qword ptr [rsp + 0xc0], r12
020b9c27: cmp    dword ptr [rbx + 0x18], r12d
020b9c2b: je     0x1820b9eb6
020b9c31: mov    esi, dword ptr [r14 + 4]
020b9c35: cmp    r15b, 1
020b9c39: jne    0x1820b9c4b
020b9c3b: cmp    byte ptr [r14 + 8], r12b
020b9c3f: je     0x1820b9c4b
020b9c41: xor    edx, edx
020b9c43: mov    rcx, rbx
020b9c46: call   0x18216d8e0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʸʼʶʹʽʼʼʹʳʹˀ
020b9c4b: xor    r8d, r8d
020b9c4e: mov    rdx, rbp
020b9c51: mov    rcx, rbx
020b9c54: call   0x1820b7ea0                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʶʳʶʹʷʻʾʹʾʼʶ
020b9c59: mov    qword ptr [rsp + 0xc8], rax
020b9c61: mov    r13, rax
020b9c64: cmp    dil, 6
020b9c68: je     0x1820b9d95
020b9c6e: cmp    dil, 9
020b9c72: je     0x1820b9d95
020b9c78: test   sil, 0x40
020b9c7c: jbe    0x1820b9c8d
020b9c7e: xor    r8d, r8d
020b9c81: movzx  edx, dil
020b9c85: mov    rcx, rbx
020b9c88: call   0x18216e000                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʾʿʺʶʼʵʽʽʻʾʹ
020b9c8d: test   sil, 0x20
020b9c91: jbe    0x1820b9ca2
020b9c93: xor    r8d, r8d
020b9c96: movzx  edx, dil
020b9c9a: mov    rcx, rbx
020b9c9d: call   0x18216ed00                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ˁʽʽʿʺʶʿʷʹʹʲ
020b9ca2: test   esi, 0x40000
020b9ca8: jbe    0x1820b9cb9
020b9caa: xor    r8d, r8d
020b9cad: movzx  edx, r15b
020b9cb1: mov    rcx, rbx
020b9cb4: call   0x18216cb80                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʷʴʽʾʲʻʳʺʷʼʷ
020b9cb9: test   sil, 0x10
020b9cbd: ja     0x1820b9d81
020b9cc3: test   sil, 8
020b9cc7: ja     0x1820b9d6d
020b9ccd: test   sil, 4
020b9cd1: ja     0x1820b9d5c
020b9cd7: test   sil, 2
020b9cdb: ja     0x1820b9d4b
020b9cdd: test   esi, 0x80
020b9ce3: jbe    0x1820b9cf4
020b9ce5: xor    r8d, r8d
020b9ce8: movzx  edx, dil
020b9cec: mov    rcx, rbx
020b9cef: call   0x18216dc70                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʺˁʹʵʵʴʾʽʵʼʼ
020b9cf4: mov    rsi, qword ptr [rsp + 0x170]
020b9cfc: mov    r15, qword ptr [rsp + 0xb8]
020b9d04: cmp    byte ptr [rsp + 0x178], 0
020b9d0c: je     0x1820b9d38
020b9d0e: test   rbp, rbp
020b9d11: je     0x1820ba188
020b9d17: mov    rax, qword ptr [rbp + 0x70]
020b9d1b: test   rax, rax
020b9d1e: je     0x1820ba188
020b9d24: cmp    dword ptr [rax + 0x18], 0
020b9d28: jle    0x1820b9d38
020b9d2a: xor    r8d, r8d
020b9d2d: mov    rdx, rax
020b9d30: mov    rcx, rbx
020b9d33: call   0x1820b9020                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʸʹʵˁʵʼʾʸʾˀʺ
020b9d38: xor    r8d, r8d
020b9d3b: mov    rdx, rbp
020b9d3e: mov    rcx, rbx
020b9d41: call   0x1820b84d0                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʷʴʹʷʷʶˁʷʷʿʸ
020b9d46: jmp    0x1820b9ebe
020b9d4b: xor    r8d, r8d
020b9d4e: movzx  edx, dil
020b9d52: mov    rcx, rbx
020b9d55: call   0x18216ddc0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʻʸʸʷʵʾʾʻʵʵʳ
020b9d5a: jmp    0x1820b9cf4
020b9d5c: xor    r8d, r8d
020b9d5f: movzx  edx, dil
020b9d63: mov    rcx, rbx
020b9d66: call   0x18216ebc0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ˀʶʳʵʾʿʹʿʴʻʳ
020b9d6b: jmp    0x1820b9cf4
020b9d6d: xor    r8d, r8d
020b9d70: movzx  edx, dil
020b9d74: mov    rcx, rbx
020b9d77: call   0x18216d5a0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʸʹʹʷʽʾʺʾʼʻʶ
020b9d7c: jmp    0x1820b9cf4
020b9d81: xor    r8d, r8d
020b9d84: movzx  edx, dil
020b9d88: mov    rcx, rbx
020b9d8b: call   0x18216e940                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʿʷʳʻˁʿʷʺˁʼʵ
020b9d90: jmp    0x1820b9cf4
020b9d95: xor    edx, edx
020b9d97: mov    rcx, rbx
020b9d9a: call   0x18216c810                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʴʻʷʽʺʹʽʲʲʿʾ
020b9d9f: test   sil, 2
020b9da3: ja     0x1820b9db4
020b9da5: xor    r8d, r8d
020b9da8: movzx  edx, dil
020b9dac: mov    rcx, rbx
020b9daf: call   0x18216d310                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʸʸʶʴʲʳʷʻʿʵʿ
020b9db4: cmp    r15b, 3
020b9db8: jne    0x1820b9dc9
020b9dba: xor    r8d, r8d
020b9dbd: movzx  edx, dil
020b9dc1: mov    rcx, rbx
020b9dc4: call   0x18216d6e0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʸʼʴʸʷʺʲʵʻʹʻ
020b9dc9: xor    edx, edx
020b9dcb: mov    rcx, rbx
020b9dce: cmp    dil, 9
020b9dd2: jne    0x1820b9ddb
020b9dd4: call   0x18216e820                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʿʳʲʻʴʷʳˀʳʼʷ
020b9dd9: jmp    0x1820b9def
020b9ddb: call   0x18216eae0                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʿʾʲʽʻʹʺʶˀʹʽ
020b9de0: xor    r8d, r8d
020b9de3: movzx  edx, dil
020b9de7: mov    rcx, rbx
020b9dea: call   0x18216d290                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʷʽʶʽˁʸʻʵʲʴʶ
020b9def: test   sil, 0x40
020b9df3: jbe    0x1820b9e04
020b9df5: xor    r8d, r8d
020b9df8: movzx  edx, dil
020b9dfc: mov    rcx, rbx
020b9dff: call   0x18216e000                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʾʿʺʶʼʵʽʽʻʾʹ
020b9e04: test   sil, 0x20
020b9e08: jbe    0x1820b9e19
020b9e0a: xor    r8d, r8d
020b9e0d: movzx  edx, dil
020b9e11: mov    rcx, rbx
020b9e14: call   0x18216ed00                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ˁʽʽʿʺʶʿʷʹʹʲ
020b9e19: test   sil, 4
020b9e1d: jbe    0x1820b9e2e
020b9e1f: xor    r8d, r8d
020b9e22: movzx  edx, dil
020b9e26: mov    rcx, rbx
020b9e29: call   0x18216e650                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʾˀˁʸʷʹʵʶʳʲʼ
020b9e2e: test   sil, 8
020b9e32: jbe    0x1820b9e43
020b9e34: xor    r8d, r8d
020b9e37: movzx  edx, dil
020b9e3b: mov    rcx, rbx
020b9e3e: call   0x18216da60                              ; ʽʶʸʽʳʼʵʸʺʸʳ$$ʹˀʵʸʿˁʸʶʴˀʲ
020b9e43: test   rbp, rbp
020b9e46: je     0x1820ba188
020b9e4c: mov    rax, qword ptr [rbp + 0x88]
020b9e53: test   rax, rax
020b9e56: je     0x1820ba188
020b9e5c: xor    r9d, r9d
020b9e5f: mov    rcx, rbx
020b9e62: cmp    dword ptr [rax + 0x18], r12d
020b9e66: je     0x1820b9e8b
020b9e68: mov    rsi, qword ptr [rsp + 0x170]
020b9e70: mov    r8, rbp
020b9e73: mov    rdx, rsi
020b9e76: call   0x1820b6b70                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʳʷˁʸʵʾʼʷˀʲˁ
020b9e7b: mov    r12, rax
020b9e7e: mov    qword ptr [rsp + 0xc0], rax
020b9e86: jmp    0x1820b9cfc
020b9e8b: mov    r15, qword ptr [rsp + 0xb8]
020b9e93: mov    rdx, rbp
020b9e96: mov    r8, r15
020b9e99: call   0x1820b9720                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʸˀʽʸʽʳʳʸʼʾʿ
020b9e9e: mov    rsi, qword ptr [rsp + 0x170]
020b9ea6: mov    r12, rax
020b9ea9: mov    qword ptr [rsp + 0xc0], rax
020b9eb1: jmp    0x1820b9d04
020b9eb6: mov    r15, qword ptr [rsp + 0xb8]
020b9ebe: mov    rdi, qword ptr [rip + 0x1c515a3]         ; [0x3d0b468] metamethod:Method$System.Collections.Generic.__ListXTension.AsSpan<ʽʿʸʸʾʶʶʾʶʹʲ>()
020b9ec5: cmp    qword ptr [rdi + 0x38], 0
020b9eca: jne    0x1820b9ed4
020b9ecc: mov    rcx, rdi
020b9ecf: call   0x182f76a90
020b9ed4: mov    r8, qword ptr [rdi + 0x38]
020b9ed8: lea    rcx, [rsp + 0xd8]
020b9ee0: mov    rdx, rbx
020b9ee3: mov    r8, qword ptr [r8 + 8]
020b9ee7: call   0x180473c70                              ; System.Runtime.InteropServices.CollectionMarshal$$AsSpan<object>
020b9eec: cmp    byte ptr [rip + 0x1e76d4a], 0            ; [0x3f30c3d] (bss)
020b9ef3: mov    r14, qword ptr [rsp + 0xd8]
020b9efb: mov    edi, dword ptr [rsp + 0xe0]
020b9f02: jne    0x1820b9f17
020b9f04: lea    rcx, [rip + 0x1c0a85d]                   ; [0x3cc4768] metamethod:Method$System.Span<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Length()
020b9f0b: call   0x182f719d0
020b9f10: mov    byte ptr [rip + 0x1e76d26], 1            ; [0x3f30c3d] (bss)
020b9f17: xor    ecx, ecx
020b9f19: cmp    ecx, edi
020b9f1b: jge    0x1820b9f3c
020b9f1d: nop    dword ptr [rax]
020b9f20: jae    0x1820ba18e
020b9f26: mov    rdx, qword ptr [r14 + rcx*8]
020b9f2a: test   rdx, rdx
020b9f2d: je     0x1820ba188
020b9f33: mov    dword ptr [rdx + 0x20], ecx
020b9f36: inc    ecx
020b9f38: cmp    ecx, edi
020b9f3a: jl     0x1820b9f20
020b9f3c: xor    edx, edx
020b9f3e: mov    rcx, rsi
020b9f41: call   0x1820baa60                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʼʴʷʼʻʵʸʷʵʷˀ
020b9f46: xor    r8d, r8d
020b9f49: mov    qword ptr [rsp + 0xf8], rax
020b9f51: mov    rdx, rbp
020b9f54: mov    rcx, rsi
020b9f57: call   0x1820b9290                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʸʹʸʴʷˁʿʶʾʽʶ
020b9f5c: mov    qword ptr [rsp + 0xd0], rax
020b9f64: mov    rdi, rax
020b9f67: test   rax, rax
020b9f6a: jne    0x1820b9f92
020b9f6c: mov    rcx, qword ptr [rip + 0x1c54155]         ; [0x3d0e0c8] meta:System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>_TypeInfo
020b9f73: call   0x182f71c20
020b9f78: mov    rdx, qword ptr [rip + 0x1c33c39]         ; [0x3cedbb8] metamethod:Method$System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>..ctor()
020b9f7f: mov    rcx, rax
020b9f82: mov    rdi, rax
020b9f85: mov    qword ptr [rsp + 0xd0], rax
020b9f8d: call   0x180719ee0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
020b9f92: test   r13, r13
020b9f95: jne    0x1820b9fba
020b9f97: mov    rcx, qword ptr [rip + 0x1c547ea]         ; [0x3d0e788] meta:System.Collections.Generic.List<ʾʻʹʶʹʺʸʺʺʶʹ>_TypeInfo
020b9f9e: call   0x182f71c20
020b9fa3: mov    rdx, qword ptr [rip + 0x1c36a6e]         ; [0x3cf0a18] metamethod:Method$System.Collections.Generic.List<ʾʻʹʶʹʺʸʺʺʶʹ>..ctor()
020b9faa: mov    rcx, rax
020b9fad: mov    qword ptr [rsp + 0xc8], rax
020b9fb5: call   0x180719ee0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
020b9fba: test   r12, r12
020b9fbd: jne    0x1820b9fe2
020b9fbf: mov    rcx, qword ptr [rip + 0x1c52fc2]         ; [0x3d0cf88] meta:System.Collections.Generic.List<ʴʴʶʺʻˁʻʿʽʵʲ>_TypeInfo
020b9fc6: call   0x182f71c20
020b9fcb: mov    rdx, qword ptr [rip + 0x1c2d82e]         ; [0x3ce7800] metamethod:Method$System.Collections.Generic.List<ʴʴʶʺʻˁʻʿʽʵʲ>..ctor()
020b9fd2: mov    rcx, rax
020b9fd5: mov    qword ptr [rsp + 0xc0], rax
020b9fdd: call   0x180719ee0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
020b9fe2: xor    r8d, r8d
020b9fe5: mov    rdx, rbx
020b9fe8: mov    rcx, rbp
020b9feb: call   0x1820b8ac0                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʸʷʲʵʸʾʾʼʿʼʶ
020b9ff0: mov    r9, r15
020b9ff3: mov    qword ptr [rsp + 0xd8], rax
020b9ffb: mov    r8, rdi
020b9ffe: mov    qword ptr [rsp + 0x20], 0
020ba007: mov    rdx, rbx
020ba00a: mov    rcx, rsi
020ba00d: call   0x1820baf50                              ; ʲʽʶʳʺʹʳˀʾʴʹ$$ʼʽʾˁʼʻʹʷʺˁʻ
020ba012: mov    r13, qword ptr [rsi + 0x70]
020ba016: xor    edx, edx
020ba018: mov    r12, qword ptr [rsi + 0x78]
020ba01c: mov    r8d, 0xa0
020ba022: mov    r15, qword ptr [rsi + 0x98]
020ba029: mov    r14, qword ptr [rsi + 0x80]
020ba030: mov    rbp, qword ptr [rsi + 0x88]
020ba037: mov    rcx, qword ptr [rsp + 0x160]
020ba03f: mov    rsi, qword ptr [rsi + 0x90]
020ba046: mov    qword ptr [rsp + 0xe8], rax
020ba04e: mov    rax, qword ptr [rsp + 0x170]
020ba056: mov    rdi, qword ptr [rax + 0xa0]
020ba05d: movsxd rbx, dword ptr [rax + 0xa8]
020ba064: call   0x18306ff40
020ba069: mov    rax, qword ptr [rsp + 0xb8]
020ba071: mov    rcx, qword ptr [rsp + 0x170]
020ba079: mov    r9, qword ptr [rsp + 0xc0]
020ba081: add    rcx, 0xc8
020ba088: mov    r8, qword ptr [rsp + 0xc8]
020ba090: mov    rdx, qword ptr [rsp + 0x100]
020ba098: mov    qword ptr [rsp + 0xa8], 0
020ba0a4: mov    qword ptr [rsp + 0xa0], rcx
020ba0ac: mov    rcx, qword ptr [rsp + 0x168]
020ba0b4: mov    qword ptr [rsp + 0x98], rbx
020ba0bc: mov    rbx, qword ptr [rsp + 0x160]
020ba0c4: mov    qword ptr [rsp + 0x90], rdi
020ba0cc: mov    qword ptr [rsp + 0x88], rsi
020ba0d4: mov    qword ptr [rsp + 0x80], rbp
020ba0dc: mov    qword ptr [rsp + 0x78], r14
020ba0e1: mov    qword ptr [rsp + 0x70], r15
020ba0e6: mov    qword ptr [rsp + 0x68], r12
020ba0eb: mov    qword ptr [rsp + 0x60], r13
020ba0f0: mov    qword ptr [rsp + 0x58], rax
020ba0f5: mov    rax, qword ptr [rsp + 0xe8]
020ba0fd: mov    qword ptr [rsp + 0x50], rax
020ba102: mov    rax, qword ptr [rsp + 0xf0]
020ba10a: mov    qword ptr [rsp + 0x48], rax
020ba10f: movzx  eax, byte ptr [rsp + 0xb0]
020ba117: mov    byte ptr [rsp + 0x40], al
020ba11b: movzx  eax, byte ptr [rcx]
020ba11e: mov    rcx, rbx
020ba121: mov    byte ptr [rsp + 0x38], al
020ba125: mov    rax, qword ptr [rsp + 0xf8]
020ba12d: mov    qword ptr [rsp + 0x30], rax
020ba132: mov    rax, qword ptr [rsp + 0xd0]
020ba13a: mov    qword ptr [rsp + 0x28], rax
020ba13f: mov    rax, qword ptr [rsp + 0xd8]
020ba147: mov    qword ptr [rsp + 0x20], rax
020ba14c: call   0x1820c0860                              ; ʲʽʶʳʺʹʳˀʾʴʹ.ʸʲʻʼʴʵʺʲʺˀʸ$$.ctor
020ba151: mov    r15, qword ptr [rsp + 0x118]
020ba159: mov    rax, rbx
020ba15c: mov    rbx, qword ptr [rsp + 0x138]
020ba164: mov    r13, qword ptr [rsp + 0x120]
020ba16c: mov    r12, qword ptr [rsp + 0x128]
020ba174: mov    rbp, qword ptr [rsp + 0x130]
020ba17c: add    rsp, 0x140
020ba183: pop    r14
020ba185: pop    rdi
020ba186: pop    rsi
020ba187: ret    
020ba188: call   0x182f71c70
020ba18d: int3   
020ba18e: call   0x182f71c60
020ba193: int3   
020ba194: int3   
