00265ce0: mov    qword ptr [rsp + 8], rbx
00265ce5: push   rdi
00265ce6: sub    rsp, 0x20
00265cea: cmp    byte ptr [rip + 0x3ca790d], 0            ; [0x3f0d5fe] (bss)
00265cf1: mov    rbx, rdx
00265cf4: mov    rdi, rcx
00265cf7: jne    0x180265d0c
00265cf9: lea    rcx, [rip + 0x3a375e8]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
00265d00: call   0x182f609b0
00265d05: mov    byte ptr [rip + 0x3ca78f2], 1            ; [0x3f0d5fe] (bss)
00265d0c: mov    rcx, qword ptr [rip + 0x3a375d5]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
00265d13: mov    edx, 0x100
00265d18: call   0x182f5fc80
00265d1d: lea    rcx, [rdi + 0x68]
00265d21: mov    qword ptr [rdi + 0x68], rax
00265d25: mov    rdx, rax
00265d28: call   0x182f5fc00
00265d2d: mov    rax, qword ptr [rdi + 0x68]
00265d31: test   rax, rax
00265d34: je     0x180265d8c
00265d36: xor    edx, edx
00265d38: xor    ecx, ecx
00265d3a: nop    word ptr [rax + rax]
00265d40: cmp    ecx, dword ptr [rax + 0x18]
00265d43: jge    0x180265d81
00265d45: test   rbx, rbx
00265d48: je     0x180265d8c
00265d4a: mov    eax, edx
00265d4c: and    eax, 0xf
00265d4f: cmp    eax, dword ptr [rbx + 0x18]
00265d52: jae    0x180265d92
00265d54: mov    r8, qword ptr [rdi + 0x68]
00265d58: test   r8, r8
00265d5b: je     0x180265d8c
00265d5d: cmp    edx, dword ptr [r8 + 0x18]
00265d61: jae    0x180265d92
00265d63: movzx  ecx, dl
00265d66: xor    cl, byte ptr [rax + rbx + 0x20]
00265d6a: movsxd rax, edx
00265d6d: inc    edx
00265d6f: mov    byte ptr [rax + r8 + 0x20], cl
00265d74: mov    ecx, edx
00265d76: mov    rax, qword ptr [rdi + 0x68]
00265d7a: test   rax, rax
00265d7d: je     0x180265d8c
00265d7f: jmp    0x180265d40
00265d81: mov    rbx, qword ptr [rsp + 0x30]
00265d86: add    rsp, 0x20
00265d8a: pop    rdi
00265d8b: ret    
00265d8c: call   0x182f60c50
00265d91: int3   
00265d92: call   0x182f60c40
00265d97: int3   
00265d98: int3   
