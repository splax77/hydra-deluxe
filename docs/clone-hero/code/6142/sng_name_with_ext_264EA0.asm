00264ea0: mov    qword ptr [rsp + 0x18], rbp
00264ea5: mov    qword ptr [rsp + 0x20], rdi
00264eaa: push   r14
00264eac: sub    rsp, 0x20
00264eb0: cmp    byte ptr [rip + 0x3ca874d], 0            ; [0x3f0d604] (bss)
00264eb7: mov    rdi, r8
00264eba: mov    rbp, rdx
00264ebd: mov    r14, rcx
00264ec0: jne    0x180264ed5
00264ec2: lea    rcx, [rip + 0x3a33ab7]                   ; [0x3c98980] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>.ContainsKey()
00264ec9: call   0x182f609b0
00264ece: mov    byte ptr [rip + 0x3ca872f], 1            ; [0x3f0d604] (bss)
00264ed5: mov    qword ptr [rsp + 0x30], rbx
00264eda: mov    qword ptr [rsp + 0x38], rsi
00264edf: test   rdi, rdi
00264ee2: je     0x180264f4c
00264ee4: xor    ebx, ebx
00264ee6: xor    eax, eax
00264ee8: cmp    eax, dword ptr [rdi + 0x18]
00264eeb: jge    0x180264f48
00264eed: cmp    ebx, dword ptr [rdi + 0x18]
00264ef0: jae    0x180264f52
00264ef2: movsxd rdx, ebx
00264ef5: xor    r8d, r8d
00264ef8: mov    rcx, rbp
00264efb: mov    rdx, qword ptr [rdi + rdx*8 + 0x20]
00264f00: call   0x18197f200                              ; System.String$$Concat
00264f05: mov    rcx, qword ptr [r14 + 0x38]
00264f09: mov    rsi, rax
00264f0c: test   rcx, rcx
00264f0f: je     0x180264f4c
00264f11: mov    r8, qword ptr [rip + 0x3a33a68]          ; [0x3c98980] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>.ContainsKey()
00264f18: mov    rdx, rax
00264f1b: call   0x1813e0f20                              ; System.Collections.Generic.Dictionary<object, StyleComplexSelector.PseudoStateData>$$ContainsKey
00264f20: test   al, al
00264f22: jne    0x180264f2a
00264f24: inc    ebx
00264f26: mov    eax, ebx
00264f28: jmp    0x180264ee8
00264f2a: mov    rax, rsi
00264f2d: mov    rsi, qword ptr [rsp + 0x38]
00264f32: mov    rbx, qword ptr [rsp + 0x30]
00264f37: mov    rbp, qword ptr [rsp + 0x40]
00264f3c: mov    rdi, qword ptr [rsp + 0x48]
00264f41: add    rsp, 0x20
00264f45: pop    r14
00264f47: ret    
00264f48: xor    eax, eax
00264f4a: jmp    0x180264f2d
00264f4c: call   0x182f60c50
00264f51: int3   
00264f52: call   0x182f60c40
00264f57: int3   
00264f58: int3   
