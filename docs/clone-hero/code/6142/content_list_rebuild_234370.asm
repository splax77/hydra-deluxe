00234370: mov    qword ptr [rsp + 8], rbx
00234375: mov    qword ptr [rsp + 0x10], rsi
0023437a: push   rdi
0023437b: sub    rsp, 0x20
0023437f: cmp    byte ptr [rip + 0x3cd9205], 0            ; [0x3f0d58b] (bss)
00234386: mov    rbx, rcx
00234389: jne    0x1802343aa
0023438b: lea    rcx, [rip + 0x3abb4fe]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00234392: call   0x182f609b0
00234397: lea    rcx, [rip + 0x3a63f82]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0023439e: call   0x182f609b0
002343a3: mov    byte ptr [rip + 0x3cd91e1], 1            ; [0x3f0d58b] (bss)
002343aa: mov    rax, qword ptr [rip + 0x3a63f6f]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
002343b1: mov    rcx, qword ptr [rip + 0x3abb4d8]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
002343b8: mov    rdi, qword ptr [rbx + 0xa0]
002343bf: mov    rbx, qword ptr [rbx + 0x158]
002343c6: mov    r8, qword ptr [rax + 0xb8]
002343cd: cmp    dword ptr [rcx + 0xe0], 0
002343d4: mov    rsi, qword ptr [r8 + 0x228]
002343db: jne    0x1802343e2
002343dd: call   0x182f60cf0
002343e2: xor    r9d, r9d
002343e5: mov    r8, rsi
002343e8: mov    rdx, rbx
002343eb: mov    rcx, rdi
002343ee: mov    rbx, qword ptr [rsp + 0x30]
002343f3: mov    rsi, qword ptr [rsp + 0x38]
002343f8: add    rsp, 0x20
002343fc: pop    rdi
002343fd: jmp    0x180237c00                              ; GlobalVariables$$ʿʸʶʺʸʳˁʳˀʽʸ
00234402: int3   
