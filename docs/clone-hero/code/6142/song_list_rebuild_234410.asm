00234410: mov    qword ptr [rsp + 8], rbx
00234415: mov    qword ptr [rsp + 0x10], rsi
0023441a: push   rdi
0023441b: sub    rsp, 0x20
0023441f: cmp    byte ptr [rip + 0x3cd916d], 0            ; [0x3f0d593] (bss)
00234426: mov    rbx, rcx
00234429: jne    0x18023444a
0023442b: lea    rcx, [rip + 0x3abb45e]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00234432: call   0x182f609b0
00234437: lea    rcx, [rip + 0x3a63ee2]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0023443e: call   0x182f609b0
00234443: mov    byte ptr [rip + 0x3cd9149], 1            ; [0x3f0d593] (bss)
0023444a: mov    rax, qword ptr [rip + 0x3a63ecf]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00234451: mov    rcx, qword ptr [rip + 0x3abb438]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00234458: mov    rdi, qword ptr [rbx + 0x98]
0023445f: mov    rbx, qword ptr [rbx + 0x150]
00234466: mov    r8, qword ptr [rax + 0xb8]
0023446d: cmp    dword ptr [rcx + 0xe0], 0
00234474: mov    rsi, qword ptr [r8 + 0x220]
0023447b: jne    0x180234482
0023447d: call   0x182f60cf0
00234482: xor    r9d, r9d
00234485: mov    r8, rsi
00234488: mov    rdx, rbx
0023448b: mov    rcx, rdi
0023448e: mov    rbx, qword ptr [rsp + 0x30]
00234493: mov    rsi, qword ptr [rsp + 0x38]
00234498: add    rsp, 0x20
0023449c: pop    rdi
0023449d: jmp    0x180237c00                              ; GlobalVariables$$ʿʸʶʺʸʳˁʳˀʽʸ
002344a2: int3   
