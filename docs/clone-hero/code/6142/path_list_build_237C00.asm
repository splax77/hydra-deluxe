00237c00: push   rsi
00237c02: push   rdi
00237c03: push   r15
00237c05: sub    rsp, 0x30
00237c09: cmp    byte ptr [rip + 0x3cd5988], 0            ; [0x3f0d598] (bss)
00237c10: mov    rsi, r8
00237c13: mov    rdi, rdx
00237c16: mov    r15, rcx
00237c19: jne    0x180237c76
00237c1b: lea    rcx, [rip + 0x3aa072e]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00237c22: call   0x182f609b0
00237c27: lea    rcx, [rip + 0x3a80452]                   ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00237c2e: call   0x182f609b0
00237c33: lea    rcx, [rip + 0x3a80656]                   ; [0x3cb8290] metamethod:Method$System.Collections.Generic.List<string>.Clear()
00237c3a: call   0x182f609b0
00237c3f: lea    rcx, [rip + 0x3a806fa]                   ; [0x3cb8340] metamethod:Method$System.Collections.Generic.List<string>.Contains()
00237c46: call   0x182f609b0
00237c4b: lea    rcx, [rip + 0x3a7f4fe]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237c52: call   0x182f609b0
00237c57: lea    rcx, [rip + 0x3ac75b2]                   ; [0x3cff210] metamethod:Method$ʾʻʶʳʼʶʼʵʺʳʳ<string>.ʴʾʶʹʳʷʸˀʳʼʽ()
00237c5e: call   0x182f609b0
00237c63: lea    rcx, [rip + 0x3a7d4f6]                   ; [0x3cb5160] str:'Bad char detected, Skipped '
00237c6a: call   0x182f609b0
00237c6f: mov    byte ptr [rip + 0x3cd5922], 1            ; [0x3f0d598] (bss)
00237c76: mov    qword ptr [rsp + 0x50], rbx
00237c7b: mov    qword ptr [rsp + 0x58], rbp
00237c80: mov    qword ptr [rsp + 0x60], r12
00237c85: mov    qword ptr [rsp + 0x28], r13
00237c8a: mov    qword ptr [rsp + 0x20], r14
00237c8f: test   r15, r15
00237c92: je     0x180237f82
00237c98: mov    r8d, dword ptr [r15 + 0x18]
00237c9c: inc    dword ptr [r15 + 0x1c]
00237ca0: mov    dword ptr [r15 + 0x18], 0
00237ca8: test   r8d, r8d
00237cab: jle    0x180237cbb
00237cad: mov    rcx, qword ptr [r15 + 0x10]
00237cb1: xor    r9d, r9d
00237cb4: xor    edx, edx
00237cb6: call   0x181b642b0                              ; System.Array$$Clear
00237cbb: test   rdi, rdi
00237cbe: je     0x180237f82
00237cc4: xor    edx, edx
00237cc6: mov    rcx, rdi
00237cc9: call   0x181989310                              ; System.String$$ToLowerInvariant
00237cce: xor    edx, edx
00237cd0: mov    rcx, rax
00237cd3: mov    rbx, rax
00237cd6: call   0x181b12270                              ; System.IO.Directory$$Exists
00237cdb: test   al, al
00237cdd: movzx  r13d, al
00237ce1: cmove  rbx, rdi
00237ce5: mov    rax, qword ptr [rip + 0x3a80394]         ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00237cec: inc    dword ptr [r15 + 0x1c]
00237cf0: mov    r8, qword ptr [r15 + 0x10]
00237cf4: test   r8, r8
00237cf7: je     0x180237f82
00237cfd: movsxd rcx, dword ptr [r15 + 0x18]
00237d01: cmp    ecx, dword ptr [r8 + 0x18]
00237d05: jb     0x180237d23
00237d07: mov    rax, qword ptr [rax + 0x20]
00237d0b: mov    rdx, rbx
00237d0e: mov    rcx, r15
00237d11: mov    r8, qword ptr [rax + 0xc0]
00237d18: mov    r8, qword ptr [r8 + 0x70]
00237d1c: call   0x18076fd70                              ; System.Collections.Generic.List<object>$$AddWithResize
00237d21: jmp    0x180237d49
00237d23: lea    eax, [rcx + 1]
00237d26: mov    dword ptr [r15 + 0x18], eax
00237d2a: cmp    ecx, dword ptr [r8 + 0x18]
00237d2e: jae    0x180237f7c
00237d34: mov    qword ptr [r8 + rcx*8 + 0x20], rbx
00237d39: mov    rdx, rbx
00237d3c: add    r8, 0x20
00237d40: lea    rcx, [r8 + rcx*8]
00237d44: call   0x182f5fc00
00237d49: test   rsi, rsi
00237d4c: je     0x180237f82
00237d52: mov    r12, qword ptr [rsi + 0x20]
00237d56: test   r12, r12
00237d59: je     0x180237f82
00237d5f: xor    r14d, r14d
00237d62: xor    eax, eax
00237d64: cmp    eax, dword ptr [r12 + 0x18]
00237d69: jge    0x180237f5a
00237d6f: cmp    r14d, dword ptr [r12 + 0x18]
00237d74: jae    0x180237f7c
00237d7a: movsxd rax, r14d
00237d7d: mov    rbx, qword ptr [r12 + rax*8 + 0x20]
00237d82: test   rbx, rbx
00237d85: je     0x180237f4f
00237d8b: mov    r8, qword ptr [rip + 0x3a7f3be]          ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237d92: cmp    dword ptr [r8 + 0xe0], 0
00237d9a: jne    0x180237dab
00237d9c: mov    rcx, r8
00237d9f: call   0x182f60cf0
00237da4: mov    r8, qword ptr [rip + 0x3a7f3a5]          ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237dab: mov    r8, qword ptr [r8 + 0xb8]
00237db2: mov    edx, 0x5c
00237db7: xor    r9d, r9d
00237dba: mov    rcx, rbx
00237dbd: movzx  r8d, word ptr [r8 + 0xa]
00237dc2: call   0x181986c10                              ; System.String$$Replace
00237dc7: test   rax, rax
00237dca: je     0x180237f82
00237dd0: mov    rcx, qword ptr [rip + 0x3a7f379]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237dd7: mov    edx, 0x2f
00237ddc: xor    r9d, r9d
00237ddf: mov    r8, qword ptr [rcx + 0xb8]
00237de6: mov    rcx, rax
00237de9: movzx  r8d, word ptr [r8 + 0xa]
00237dee: call   0x181986c10                              ; System.String$$Replace
00237df3: xor    ecx, ecx
00237df5: mov    rsi, rax
00237df8: call   0x181b207d0                              ; System.IO.Path$$GetInvalidPathChars
00237dfd: mov    rdi, rax
00237e00: test   rax, rax
00237e03: je     0x180237f82
00237e09: xor    bpl, bpl
00237e0c: xor    ebx, ebx
00237e0e: nop    
00237e10: cmp    ebx, dword ptr [rdi + 0x18]
00237e13: jge    0x180237e49
00237e15: jae    0x180237f7c
00237e1b: test   rsi, rsi
00237e1e: je     0x180237f82
00237e24: movsxd rdx, ebx
00237e27: xor    r8d, r8d
00237e2a: mov    rcx, rsi
00237e2d: movzx  edx, word ptr [rdi + rdx*2 + 0x20]
00237e32: call   0x18197f870                              ; System.String$$Contains
00237e37: test   al, al
00237e39: movzx  ebp, bpl
00237e3d: mov    ecx, 1
00237e42: cmovne ebp, ecx
00237e45: inc    ebx
00237e47: jmp    0x180237e10
00237e49: test   bpl, bpl
00237e4c: jne    0x180237f1b
00237e52: test   rsi, rsi
00237e55: je     0x180237f82
00237e5b: cmp    dword ptr [rsi + 0x10], 0
00237e5f: jle    0x180237f4f
00237e65: mov    rcx, qword ptr [rip + 0x3a7f2e4]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237e6c: cmp    dword ptr [rcx + 0xe0], 0
00237e73: jne    0x180237e7a
00237e75: call   0x182f60cf0
00237e7a: xor    edx, edx
00237e7c: mov    rcx, rsi
00237e7f: call   0x181b206d0                              ; System.IO.Path$$GetFullPath
00237e84: mov    rbx, rax
00237e87: test   rax, rax
00237e8a: je     0x180237f82
00237e90: mov    edx, dword ptr [rax + 0x10]
00237e93: xor    r8d, r8d
00237e96: dec    edx
00237e98: mov    rcx, rax
00237e9b: call   0x181989cf0                              ; System.String$$get_Chars
00237ea0: mov    rcx, qword ptr [rip + 0x3a7f2a9]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00237ea7: mov    rdx, qword ptr [rcx + 0xb8]
00237eae: cmp    ax, word ptr [rdx + 0xa]
00237eb2: jne    0x180237ecd
00237eb4: mov    edx, dword ptr [rbx + 0x10]
00237eb7: xor    r9d, r9d
00237eba: dec    edx
00237ebc: mov    r8d, 1
00237ec2: mov    rcx, rbx
00237ec5: call   0x1819862e0                              ; System.String$$Remove
00237eca: mov    rbx, rax
00237ecd: test   r13b, r13b
00237ed0: je     0x180237ee8
00237ed2: test   rbx, rbx
00237ed5: je     0x180237f82
00237edb: xor    edx, edx
00237edd: mov    rcx, rbx
00237ee0: call   0x181989310                              ; System.String$$ToLowerInvariant
00237ee5: mov    rbx, rax
00237ee8: mov    r8, qword ptr [rip + 0x3a80451]          ; [0x3cb8340] metamethod:Method$System.Collections.Generic.List<string>.Contains()
00237eef: mov    rdx, rbx
00237ef2: mov    rcx, r15
00237ef5: call   0x180771390                              ; System.Collections.Generic.List<object>$$Contains
00237efa: test   al, al
00237efc: jne    0x180237f4f
00237efe: mov    r8, qword ptr [rip + 0x3a8017b]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00237f05: mov    rdx, rbx
00237f08: mov    rcx, r15
00237f0b: call   0x182c425f0
00237f10: inc    r14d
00237f13: mov    eax, r14d
00237f16: jmp    0x180237d64
00237f1b: mov    rcx, qword ptr [rip + 0x3a7d23e]         ; [0x3cb5160] str:'Bad char detected, Skipped '
00237f22: xor    r8d, r8d
00237f25: mov    rdx, rsi
00237f28: call   0x18197f200                              ; System.String$$Concat
00237f2d: mov    rcx, qword ptr [rip + 0x3aa041c]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00237f34: mov    rbx, rax
00237f37: cmp    dword ptr [rcx + 0xe0], 0
00237f3e: jne    0x180237f45
00237f40: call   0x182f60cf0
00237f45: xor    edx, edx
00237f47: mov    rcx, rbx
00237f4a: call   0x18285fd00                              ; UnityEngine.Debug$$Log
00237f4f: inc    r14d
00237f52: mov    eax, r14d
00237f55: jmp    0x180237d64
00237f5a: mov    r14, qword ptr [rsp + 0x20]
00237f5f: mov    r13, qword ptr [rsp + 0x28]
00237f64: mov    r12, qword ptr [rsp + 0x60]
00237f69: mov    rbp, qword ptr [rsp + 0x58]
00237f6e: mov    rbx, qword ptr [rsp + 0x50]
00237f73: add    rsp, 0x30
00237f77: pop    r15
00237f79: pop    rdi
00237f7a: pop    rsi
00237f7b: ret    
00237f7c: call   0x182f60c40
00237f81: int3   
00237f82: call   0x182f60c50
00237f87: int3   
00237f88: int3   
