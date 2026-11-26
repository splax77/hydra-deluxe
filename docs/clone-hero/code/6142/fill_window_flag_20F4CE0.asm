020f4ce0: mov    qword ptr [rsp + 0x10], rbx
020f4ce5: push   rsi
020f4ce6: sub    rsp, 0x20
020f4cea: cmp    byte ptr [rip + 0x1e246c9], 0            ; [0x3f193ba] (bss)
020f4cf1: mov    rbx, rcx
020f4cf4: jne    0x1820f4d15
020f4cf6: lea    rcx, [rip + 0x1be00eb]                   ; [0x3cd4de8] metamethod:Method$System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>.get_Count()
020f4cfd: call   0x182f609b0
020f4d02: lea    rcx, [rip + 0x1be0197]                   ; [0x3cd4ea0] metamethod:Method$System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>.get_Item()
020f4d09: call   0x182f609b0
020f4d0e: mov    byte ptr [rip + 0x1e246a5], 1            ; [0x3f193ba] (bss)
020f4d15: mov    rsi, qword ptr [rbx + 0x1f8]
020f4d1c: test   rsi, rsi
020f4d1f: je     0x1820f4d97
020f4d21: mov    qword ptr [rsp + 0x30], rdi
020f4d26: mov    edi, dword ptr [rbx + 0x294]
020f4d2c: nop    dword ptr [rax]
020f4d30: cmp    edi, dword ptr [rsi + 0x18]
020f4d33: jge    0x1820f4d92
020f4d35: movzx  eax, byte ptr [rbx + 0xf0]
020f4d3c: mov    edx, edi
020f4d3e: mov    byte ptr [rbx + 0xf1], al
020f4d44: mov    rcx, rsi
020f4d47: mov    r8, qword ptr [rip + 0x1be0152]          ; [0x3cd4ea0] metamethod:Method$System.Collections.Generic.List<ʼʶʷʷʴʶʺʽʴʼʽ>.get_Item()
020f4d4e: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
020f4d53: test   rax, rax
020f4d56: je     0x1820f4dc4
020f4d58: mov    rcx, qword ptr [rax + 0x20]
020f4d5c: cmp    qword ptr [rbx + 0x108], rcx
020f4d63: jl     0x1820f4d76
020f4d65: mov    rcx, qword ptr [rax + 0x28]
020f4d69: add    rcx, qword ptr [rax + 0x20]
020f4d6d: cmp    qword ptr [rbx + 0x108], rcx
020f4d74: jl     0x1820f4dad
020f4d76: cmp    byte ptr [rbx + 0xf0], 0
020f4d7d: jne    0x1820f4da2
020f4d7f: mov    rax, qword ptr [rax + 0x20]
020f4d83: cmp    qword ptr [rbx + 0x108], rax
020f4d8a: jge    0x1820f4da9
020f4d8c: mov    dword ptr [rbx + 0x294], edi
020f4d92: mov    rdi, qword ptr [rsp + 0x30]
020f4d97: mov    rbx, qword ptr [rsp + 0x38]
020f4d9c: add    rsp, 0x20
020f4da0: pop    rsi
020f4da1: ret    
020f4da2: mov    byte ptr [rbx + 0xf0], 0
020f4da9: inc    edi
020f4dab: jmp    0x1820f4d30
020f4dad: mov    rdi, qword ptr [rsp + 0x30]
020f4db2: mov    byte ptr [rbx + 0xf0], 1
020f4db9: mov    rbx, qword ptr [rsp + 0x38]
020f4dbe: add    rsp, 0x20
020f4dc2: pop    rsi
020f4dc3: ret    
020f4dc4: call   0x182f60c50
020f4dc9: int3   
020f4dca: int3   
