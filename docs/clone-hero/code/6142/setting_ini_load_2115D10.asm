02115d10: push   rbx
02115d12: push   rsi
02115d13: push   r14
02115d15: sub    rsp, 0x30
02115d19: cmp    byte ptr [rip + 0x1e0375c], 0            ; [0x3f1947c] (bss)
02115d20: mov    r14, r8
02115d23: mov    rsi, rdx
02115d26: mov    rbx, rcx
02115d29: jne    0x182115d3e
02115d2b: lea    rcx, [rip + 0x1be0e9e]                   ; [0x3cf6bd0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʸʾʵʽʳʾʾʻʷʲʽ()
02115d32: call   0x182f609b0
02115d37: mov    byte ptr [rip + 0x1e0373e], 1            ; [0x3f1947c] (bss)
02115d3e: test   rsi, rsi
02115d41: je     0x182115ddd
02115d47: mov    r8, qword ptr [rbx + 0x28]
02115d4b: xor    r9d, r9d
02115d4e: mov    qword ptr [rsp + 0x60], rbp
02115d53: mov    rdx, r14
02115d56: mov    rcx, rsi
02115d59: mov    qword ptr [rsp + 0x68], rdi
02115d5e: call   0x1801bd500
02115d63: mov    r8, qword ptr [rbx + 0x28]
02115d67: lea    r9, [rsp + 0x58]
02115d6c: mov    ebp, dword ptr [rbx + 0x1c]
02115d6f: movzx  edi, al
02115d72: xor    eax, eax
02115d74: mov    rdx, r14
02115d77: mov    rcx, rsi
02115d7a: mov    qword ptr [rsp + 0x58], rax
02115d7f: mov    dword ptr [rsp + 0x50], eax
02115d83: mov    qword ptr [rsp + 0x20], rax
02115d88: call   0x1801bd150
02115d8d: test   al, al
02115d8f: je     0x182115dab
02115d91: mov    rcx, qword ptr [rsp + 0x58]
02115d96: lea    rdx, [rsp + 0x50]
02115d9b: xor    r8d, r8d
02115d9e: call   0x181b4f710                              ; System.Int32$$TryParse
02115da3: test   al, al
02115da5: je     0x182115dab
02115da7: mov    ebp, dword ptr [rsp + 0x50]
02115dab: mov    r8, qword ptr [rip + 0x1be0e1e]          ; [0x3cf6bd0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʸʾʵʽʳʾʾʻʷʲʽ()
02115db2: mov    edx, ebp
02115db4: mov    rcx, rbx
02115db7: call   0x180fe5f50                              ; ʹʶʿʹʲʳʲʲʼʵʶ<int>$$ʸʾʵʽʳʾʾʻʷʲʽ
02115dbc: mov    ecx, dword ptr [rbx + 0x10]
02115dbf: xor    dil, 1
02115dc3: mov    rbp, qword ptr [rsp + 0x60]
02115dc8: movzx  eax, dil
02115dcc: mov    rdi, qword ptr [rsp + 0x68]
02115dd1: mov    dword ptr [rbx + 0x20], ecx
02115dd4: add    rsp, 0x30
02115dd8: pop    r14
02115dda: pop    rsi
02115ddb: pop    rbx
02115ddc: ret    
02115ddd: call   0x182f60c50
02115de2: int3   
02115de3: int3   
