; function 0x2155afa-0x2155efd contains hit 0x2155e97
02155afa: mov    qword ptr [rsp + 0xd8], r13
02155b02: mov    r8, qword ptr [r8 + 8]
02155b06: mov    qword ptr [rsp + 0x90], r14
02155b0e: movaps xmmword ptr [rsp + 0x80], xmm6
02155b16: call   0x473c70
02155b1b: mov    r8, qword ptr [rip + 0x1b6efde]
02155b22: lea    rdx, [rbp - 9]
02155b26: lea    rcx, [rbp - 0x19]
02155b2a: call   0x9d30a0
02155b2f: mov    rax, qword ptr [r15 + 0x90]
02155b36: test   rax, rax
02155b39: je     0x2155ef7
02155b3f: movaps xmm6, xmmword ptr [rbp - 0x19]
02155b43: xor    esi, esi
02155b45: mov    dword ptr [rbp + 0x67], esi
02155b48: xor    ecx, ecx
02155b4a: nop    word ptr [rax + rax]
02155b50: cmp    ecx, dword ptr [rax + 0x18]
02155b53: jge    0x2155ec2
02155b59: mov    rcx, qword ptr [r15 + 0x90]
02155b60: test   rcx, rcx
02155b63: je     0x2155ef7
02155b69: mov    r8, qword ptr [rip + 0x1b91398]
02155b70: mov    edx, esi
02155b72: call   0x739900
02155b77: mov    r13, rax
02155b7a: test   rax, rax
02155b7d: je     0x2155ef7
02155b83: cmp    byte ptr [rip + 0x1dcdf29], 0
02155b8a: mov    rbx, qword ptr [rax + 0x20]
02155b8e: jne    0x2155ba3
02155b90: lea    rcx, [rip + 0x1b64b91]
02155b97: call   0x2f719d0
02155b9c: mov    byte ptr [rip + 0x1dcdf10], 1
02155ba3: test   rbx, rbx
02155ba6: je     0x2155c8b
02155bac: xor    edx, edx
02155bae: mov    rcx, rbx
02155bb1: call   0x198ea30
02155bb6: mov    rdi, rax
02155bb9: mov    eax, dword ptr [rbx + 0x10]
02155bbc: cmp    eax, 6
02155bbf: jle    0x2155c8b
02155bc5: cmp    word ptr [rdi + 0xc], 0x64
02155bca: sete   bl
02155bcd: cmp    eax, 0xd
02155bd0: jl     0x2155c8d
02155bd6: mov    rsi, qword ptr [rip + 0x1b64f83]
02155bdd: add    eax, -6
02155be0: cmp    eax, 7
02155be3: jae    0x2155bec
02155be5: xor    ecx, ecx
02155be7: call   0x1b85af0
02155bec: mov    rcx, qword ptr [rsi + 0x20]
02155bf0: add    rdi, 0xc
02155bf4: mov    dword ptr [rbp - 0x1d], 0
02155bfb: test   byte ptr [rcx + 0x135], 1
02155c02: jne    0x2155c09
02155c04: call   0x2f76a10
02155c09: cmp    byte ptr [rip + 0x1dcde9f], 0
02155c10: mov    qword ptr [rbp - 0x29], rdi
02155c14: mov    rdi, qword ptr [rip + 0x1baa18d]
02155c1b: mov    dword ptr [rbp - 0x21], 7
02155c22: jne    0x2155c37
02155c24: lea    rcx, [rip + 0x1b64afd]
02155c2b: call   0x2f719d0
02155c30: mov    byte ptr [rip + 0x1dcde78], 1
02155c37: test   rdi, rdi
02155c3a: je     0x2155c5d
02155c3c: xor    edx, edx
02155c3e: mov    dword ptr [rbp - 0x2d], 0
02155c45: mov    rcx, rdi
02155c48: call   0x198ea30
02155c4d: mov    qword ptr [rbp - 0x39], rax
02155c51: mov    eax, dword ptr [rdi + 0x10]
02155c54: mov    dword ptr [rbp - 0x31], eax
02155c57: movaps xmm0, xmmword ptr [rbp - 0x39]
02155c5b: jmp    0x2155c60
02155c5d: xorps  xmm0, xmm0
02155c60: mov    r8, qword ptr [rip + 0x1bcce19]
02155c67: lea    rdx, [rbp + 7]
02155c6b: movdqa xmmword ptr [rbp + 7], xmm0
02155c70: lea    rcx, [rbp + 0x17]
02155c74: movaps xmm0, xmmword ptr [rbp - 0x29]
02155c78: movdqa xmmword ptr [rbp + 0x17], xmm0
02155c7d: call   0x2c79e20
02155c82: mov    esi, dword ptr [rbp + 0x67]
02155c85: movzx  r12d, al
02155c89: jmp    0x2155c90
02155c8b: xor    ebx, ebx
02155c8d: xor    r12b, r12b
02155c90: movzx  eax, byte ptr [r15 + 0x59]
02155c95: cmp    byte ptr [r13 + 0x18], al
02155c99: jne    0x2155eaa
02155c9f: test   bl, bl
02155ca1: je     0x2155eaa
02155ca7: mov    r14d, esi
02155caa: nop    word ptr [rax + rax]
02155cb0: movzx  r8d, byte ptr [r15 + 0x59]
02155cb5: xor    r9d, r9d
02155cb8: mov    edx, r14d
02155cbb: mov    rcx, r15
02155cbe: call   0x21597b0
02155cc3: mov    r14d, eax
02155cc6: cmp    eax, -1
02155cc9: je     0x2155de3
02155ccf: mov    rcx, qword ptr [r15 + 0x90]
02155cd6: test   rcx, rcx
02155cd9: je     0x2155ef7
02155cdf: mov    r8, qword ptr [rip + 0x1b91222]
02155ce6: mov    edx, eax
02155ce8: call   0x739900
02155ced: test   rax, rax
02155cf0: je     0x2155ef7
02155cf6: cmp    byte ptr [rip + 0x1dcddb6], 0
02155cfd: mov    rbx, qword ptr [rax + 0x20]
02155d01: jne    0x2155d16
02155d03: lea    rcx, [rip + 0x1b64a1e]
02155d0a: call   0x2f719d0
02155d0f: mov    byte ptr [rip + 0x1dcdd9d], 1
02155d16: test   rbx, rbx
02155d19: je     0x2155d2d
02155d1b: xor    edx, edx
02155d1d: mov    rcx, rbx
02155d20: call   0x198ea30
02155d25: mov    edi, dword ptr [rbx + 0x10]
02155d28: mov    rsi, rax
02155d2b: jmp    0x2155d31
02155d2d: xor    esi, esi
02155d2f: xor    edi, edi
02155d31: cmp    byte ptr [rip + 0x1dcdd77], 0
02155d38: mov    rbx, qword ptr [rip + 0x1baf8c1]
02155d3f: jne    0x2155d54
02155d41: lea    rcx, [rip + 0x1b649e0]
02155d48: call   0x2f719d0
02155d4d: mov    byte ptr [rip + 0x1dcdd5b], 1
02155d54: test   rbx, rbx
02155d57: je     0x2155d7a
02155d59: xor    edx, edx
02155d5b: mov    dword ptr [rbp - 0xd], 0
02155d62: mov    rcx, rbx
02155d65: call   0x198ea30
02155d6a: mov    qword ptr [rbp - 0x19], rax
02155d6e: mov    eax, dword ptr [rbx + 0x10]
02155d71: mov    dword ptr [rbp - 0x11], eax
02155d74: movaps xmm0, xmmword ptr [rbp - 0x19]
02155d78: jmp    0x2155d7d
02155d7a: xorps  xmm0, xmm0
02155d7d: mov    r8, qword ptr [rip + 0x1bcce74]
02155d84: lea    rdx, [rbp + 0x17]
02155d88: lea    rcx, [rbp - 9]
02155d8c: movdqa xmmword ptr [rbp + 0x17], xmm0
02155d91: mov    qword ptr [rbp - 9], rsi
02155d95: mov    dword ptr [rbp - 1], edi
02155d98: mov    dword ptr [rbp + 3], 0
02155d9f: call   0x2c79f60
02155da4: test   al, al
02155da6: je     0x2155cb0
02155dac: cmp    edi, 6
02155daf: jne    0x2155cb0
02155db5: mov    rcx, qword ptr [r15 + 0x90]
02155dbc: test   rcx, rcx
02155dbf: je     0x2155ef7
02155dc5: mov    r8, qword ptr [rip + 0x1b9113c]
02155dcc: mov    edx, r14d
02155dcf: call   0x739900
02155dd4: mov    rbx, qword ptr [r13 + 0x10]
02155dd8: test   rax, rax
02155ddb: je     0x2155de7
02155ddd: mov    r8, qword ptr [rax + 0x10]
02155de1: jmp    0x2155e16
02155de3: mov    rbx, qword ptr [r13 + 0x10]
02155de7: mov    rcx, qword ptr [r15 + 0x60]
02155deb: test   rcx, rcx
02155dee: je     0x2155ef7
02155df4: mov    edx, dword ptr [rcx + 0x18]
02155df7: mov    r8, qword ptr [rip + 0x1b9ab5a]
02155dfe: dec    edx
02155e00: call   0x739900
02155e05: test   rax, rax
02155e08: je     0x2155ef7
02155e0e: mov    r8, qword ptr [rax + 0x10]
02155e12: add    r8, 2
02155e16: cmp    rbx, r8
02155e19: je     0x2155ea7
02155e1f: mov    r9, qword ptr [rip + 0x1b5e822]
02155e26: lea    rcx, [rbp + 0x17]
02155e2a: dec    r8
02155e2d: movdqa xmmword ptr [rbp + 0x17], xmm6
02155e32: mov    rdx, rbx
02155e35: call   0x607830
02155e3a: mov    rbx, rax
02155e3d: cmp    eax, -1
02155e40: je     0x2155ea7
02155e42: mov    rdi, rax
02155e45: shr    rdi, 0x20
02155e49: cmp    edi, -1
02155e4c: je     0x2155ea7
02155e4e: cmp    eax, edi
02155e50: jg     0x2155ea7
02155e52: mov    rcx, qword ptr [r15 + 0x60]
02155e56: test   rcx, rcx
02155e59: je     0x2155ef7
02155e5f: mov    r8, qword ptr [rip + 0x1b9aaf2]
02155e66: mov    edx, ebx
02155e68: call   0x739900
02155e6d: test   rax, rax
02155e70: je     0x2155ef7
02155e76: mov    ecx, dword ptr [rax + 0x20]
02155e79: cmp    ecx, 0xe
02155e7c: je     0x2155e83
02155e7e: cmp    ecx, 0xf
02155e81: jne    0x2155ea1
02155e83: test   r12b, r12b
02155e86: jne    0x2155e97
02155e88: mov    ecx, dword ptr [rax + 0x24]
02155e8b: bts    ecx, 7
02155e8f: and    ecx, 0xffffffbf
02155e92: mov    dword ptr [rax + 0x24], ecx
02155e95: jmp    0x2155ea1
02155e97: test   byte ptr [rax + 0x24], 0x80
02155e9b: jne    0x2155ea1
02155e9d: or     dword ptr [rax + 0x24], 0x40
02155ea1: inc    ebx
02155ea3: cmp    ebx, edi
02155ea5: jle    0x2155e52
02155ea7: mov    esi, dword ptr [rbp + 0x67]
02155eaa: mov    rax, qword ptr [r15 + 0x90]
02155eb1: inc    esi
02155eb3: mov    dword ptr [rbp + 0x67], esi
02155eb6: mov    ecx, esi
02155eb8: test   rax, rax
02155ebb: je     0x2155ef7
02155ebd: jmp    0x2155b50
02155ec2: movaps xmm6, xmmword ptr [rsp + 0x80]
02155eca: mov    r14, qword ptr [rsp + 0x90]
02155ed2: mov    r13, qword ptr [rsp + 0xd8]
02155eda: mov    r12, qword ptr [rsp + 0xd0]
02155ee2: mov    rsi, qword ptr [rsp + 0xc8]
02155eea: add    rsp, 0x98
02155ef1: pop    r15
02155ef3: pop    rdi
02155ef4: pop    rbx
02155ef5: pop    rbp
02155ef6: ret    
02155ef7: call   0x2f71c70
02155efc: int3   
